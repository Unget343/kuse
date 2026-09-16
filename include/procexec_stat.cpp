#include "procexec_stat.h"
#include "procexec.h"

#include <cstring>
#include <exception>
#include <limits>
#include <utility>

namespace
{
constexpr std::size_t kPidField = 1;
constexpr std::size_t kStateField = 2;

bool readPid(const std::vector<std::string>& entry, short int& pid)
{
    if (entry.size() <= kPidField || entry[kPidField].empty())
        return false;

    try
    {
        const int value = std::stoi(entry[kPidField]);
        if (value <= 0 || value > std::numeric_limits<short int>::max())
            return false;

        pid = static_cast<short int>(value);
        return true;
    }
    catch (...)
    {
        return false;
    }
}

std::uint64_t readIdentity(const std::vector<std::string>& entry)
{
    if (entry.empty() || entry[0].empty())
        return 0;

    try
    {
        return std::stoull(entry[0]);
    }
    catch (...)
    {
        return 0;
    }
}

std::vector<std::string>* findEntry(std::vector<std::vector<std::string>>& buffer,
                                    short int pid)
{
    for (auto& entry : buffer)
    {
        short int entryPid = 0;
        if (readPid(entry, entryPid) && entryPid == pid)
            return &entry;
    }
    return nullptr;
}

const std::vector<std::string>* findEntry(
    const std::vector<std::vector<std::string>>& buffer, short int pid)
{
    for (const auto& entry : buffer)
    {
        short int entryPid = 0;
        if (readPid(entry, entryPid) && entryPid == pid)
            return &entry;
    }
    return nullptr;
}

bool readState(const std::vector<std::string>& entry, ProcessState& state)
{
    if (entry.size() <= kStateField || entry[kStateField].empty())
        return false;

    switch (entry[kStateField][0])
    {
        case 'S': state = ProcessState::Sleep; return true;
        case 'R': state = ProcessState::Running; return true;
        case 'T': state = ProcessState::Stopped; return true;
        case 'Z': state = ProcessState::Zombie; return true;
        default: return false;
    }
}

} // namespace

ProcessStateManager::ProcessStateManager(ProcExec& process,
                                         Authorizer authorizer,
                                         Logger logger,
                                         ValidateData validateData)
    : process_(&process),
      authorizer_(std::move(authorizer)),
      logger_(std::move(logger)),
      validateData_(std::move(validateData)),
      worker_([this] { workerLoop(); })
{
    worker_id_ = worker_.get_id();
}

ProcessStateManager::ProcessStateManager(ProcExec& process,
                                         Authorize authorize,
                                         Logger logger,
                                         ValidateData validateData)
    : ProcessStateManager(process,
                          adaptLegacyAuthorizer(std::move(authorize)),
                          std::move(logger),
                          std::move(validateData))
{
}

ProcessStateManager::ProcessStateManager(Authorizer authorizer,
                                         Logger logger,
                                         ValidateData validateData)
    : authorizer_(std::move(authorizer)),
      logger_(std::move(logger)),
      validateData_(std::move(validateData)),
      worker_([this] { workerLoop(); })
{
    worker_id_ = worker_.get_id();
}

ProcessStateManager::ProcessStateManager(Authorize authorize,
                                         Logger logger,
                                         ValidateData validateData)
    : ProcessStateManager(adaptLegacyAuthorizer(std::move(authorize)),
                          std::move(logger),
                          std::move(validateData))
{
}

ProcessStateManager::~ProcessStateManager()
{
    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        stopping_ = true;
    }
    condition_.notify_all();

    if (worker_.joinable())
        worker_.join();
}

bool ProcessStateManager::registerProcess(short int pid, std::uint64_t identity,
                                          bool reserved, ProcessState initial,
                                          const std::string& name)
{
    if (!validPid(pid) || !validState(initial))
        return false;

    std::lock_guard<std::mutex> lock(mutex_);
    ProcessBuffer& kernel = kernelBuffer();
    ProcessBuffer& process = procBuffer();
    if (findEntry(kernel, pid) || findEntry(process, pid))
        return false;

    const std::size_t kernelSize = kernel.size();
    const std::size_t processSize = process.size();
    const std::string state(1, stateToChar(initial));

    try
    {
        kernel.push_back({"0", std::to_string(pid), state, name});
        process.push_back({"0", std::to_string(pid), state, name});
        metadata_.emplace(pid, Metadata{identity, reserved});
    }
    catch (...)
    {
        kernel.resize(kernelSize);
        process.resize(processSize);
        metadata_.erase(pid);
        return false;
    }

    return true;
}

bool ProcessStateManager::unregisterProcess(short int pid)
{
    if (!validPid(pid))
        return false;

    std::lock_guard<std::mutex> lock(mutex_);
    ProcessBuffer& kernelBufferRef = kernelBuffer();
    ProcessBuffer& procBufferRef = procBuffer();
    auto* kernel = findEntry(kernelBufferRef, pid);
    auto* process = findEntry(procBufferRef, pid);
    if (!kernel || !process)
        return false;

    const auto kernelIndex = static_cast<ProcessBuffer::size_type>(
        kernel - kernelBufferRef.data());
    const auto processIndex = static_cast<ProcessBuffer::size_type>(
        process - procBufferRef.data());
    kernelBufferRef.erase(
        kernelBufferRef.begin() + static_cast<ProcessBuffer::difference_type>(kernelIndex));
    procBufferRef.erase(
        procBufferRef.begin() + static_cast<ProcessBuffer::difference_type>(processIndex));
    metadata_.erase(pid);
    return true;
}

ProcWriteResult ProcessStateManager::proc_write_stat(short int pid,
                                                     ProcessState newState,
                                                     std::uint64_t callerIdentity)
{
    if (!validPid(pid))
        return report(ProcWriteResult::InvalidPid, pid);
    if (!validState(newState))
        return report(ProcWriteResult::InvalidState, pid);

    return report(submit(pid, newState, callerIdentity), pid);
}

ProcWriteResult ProcessStateManager::proc_write_stat(short int pid,
                                                     void* data,
                                                     std::uint64_t callerIdentity)
{
    if (!validPid(pid))
        return report(ProcWriteResult::InvalidPid, pid);

    ProcessState state;
    if (!decodePayload(data, state))
        return report(ProcWriteResult::InvalidData, pid);

    return report(submit(pid, state, callerIdentity), pid);
}

ProcWriteResult ProcessStateManager::proc_write_stat(short int pid, void* data)
{
    return proc_write_stat(pid, data, 0);
}

ProcWriteResult ProcessStateManager::proc_write_stat(short int pid,
                                                     const ProcessState& state)
{
    return proc_write_stat(pid, state, 0);
}

bool ProcessStateManager::getProcess(short int pid, ProcessEntry& entry) const
{
    if (!validPid(pid))
        return false;

    std::lock_guard<std::mutex> lock(mutex_);
    const auto* process = findEntry(procBuffer(), pid);
    if (!process)
        return false;

    ProcessState state;
    if (!readState(*process, state))
        return false;

    const auto metadata = metadata_.find(pid);
    entry = ProcessEntry{pid, state, metadata == metadata_.end() ? readIdentity(*process)
                                                                  : metadata->second.identity,
                         metadata != metadata_.end() && metadata->second.reserved};
    return true;
}

bool ProcessStateManager::validPid(short int pid)
{
    return pid > 0;
}

bool ProcessStateManager::validState(ProcessState state)
{
    switch (state)
    {
        case ProcessState::Sleep:
        case ProcessState::Running:
        case ProcessState::Stopped:
        case ProcessState::Zombie:
            return true;
    }
    return false;
}

char ProcessStateManager::stateToChar(ProcessState state)
{
    switch (state)
    {
        case ProcessState::Sleep: return 'S';
        case ProcessState::Running: return 'R';
        case ProcessState::Stopped: return 'T';
        case ProcessState::Zombie: return 'Z';
    }
    return '\0';
}

bool ProcessStateManager::charToState(char value, ProcessState& state)
{
    switch (value)
    {
        case 'S': state = ProcessState::Sleep; return true;
        case 'R': state = ProcessState::Running; return true;
        case 'T': state = ProcessState::Stopped; return true;
        case 'Z': state = ProcessState::Zombie; return true;
        default: return false;
    }
}

ProcessStateManager::Authorizer ProcessStateManager::adaptLegacyAuthorizer(
    Authorize authorize)
{
    // Adapt the legacy callback to the newer authorizer interface. If no
    // callback was supplied, return an empty authorizer.
    if (!authorize)
        return {};

    // Own the callback in the returned lambda. Legacy callbacks do not use
    // the generation value, so only the process data and new state are passed.
    return [authorize = std::move(authorize)](const ProcessEntry& process,
                                               ProcessState newState,
                                               std::uint64_t) 
    {
        return authorize(process.pid, process.identity, newState);
    };
}

bool ProcessStateManager::decodePayload(const void* data, ProcessState& state) const
{
    try
    {
        if (!data || (validateData_ &&
            !validateData_(data, sizeof(ProcessStatePayload))))
            return false;

        ProcessStatePayload payload;
        std::memcpy(&payload, data, sizeof(payload));
        if (payload.magic != ProcessStatePayload::kMagic ||
            payload.version != ProcessStatePayload::kVersion ||
            payload.size != sizeof(ProcessStatePayload) ||
            !validState(payload.state)) return false;

        state = payload.state;
        return true;
    }
    catch (...)
    {
        return false;
    }
}

ProcWriteResult ProcessStateManager::submit(short int pid, ProcessState state,
                                            std::uint64_t callerIdentity)
{
    // A recursive proc_write_stat from Authorizer would wait for this same
    // worker. Reject it defensively instead of deadlocking.
    if (std::this_thread::get_id() == worker_id_)
        return ProcWriteResult::InternalError;

    std::future<ProcWriteResult> result;
    {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        if (stopping_)
            return ProcWriteResult::InternalError;
        if (requests_.size() >= kMaxRequests)
            return ProcWriteResult::Busy;

        try
        {
            Request request([this, pid, state, callerIdentity] {
                return apply(pid, state, callerIdentity);
            });

            result = request.get_future();
            requests_.push(std::move(request));
        }
        catch (...)
        {
            return ProcWriteResult::InternalError;
        }
    }

    condition_.notify_one();
    try
    {
        return result.get();
    }
    catch (...)
    {
        return ProcWriteResult::InternalError;
    }
}

ProcWriteResult ProcessStateManager::apply(short int pid, ProcessState state,
                                           std::uint64_t callerIdentity)
{
    try
    {
        // Keep this lock over lookup, authorization, and mutation. It gives
        // Authorizer a stable entry and prevents a concurrent unregister or
        // state change from making the decision stale.
        std::lock_guard<std::mutex> lock(mutex_);
        ProcessBuffer& kernelBufferRef = kernelBuffer();
        ProcessBuffer& procBufferRef = procBuffer();

        auto* kernel = findEntry(kernelBufferRef, pid);
        auto* process = findEntry(procBufferRef, pid);
        
        if (!kernel || !process)
            return ProcWriteResult::ProcessNotFound;

        ProcessState currentProcessState;
        ProcessState currentKernelState;

        if (!readState(*process, currentProcessState) ||
            !readState(*kernel, currentKernelState))
            return ProcWriteResult::InternalError;

        if (!authorizer_)
            return ProcWriteResult::InternalError;

        const auto metadata = metadata_.find(pid);
        const ProcessEntry entry{
            pid,
            currentProcessState,
            metadata == metadata_.end() ? readIdentity(*process) : metadata->second.identity,
            metadata != metadata_.end() && metadata->second.reserved};

        bool authorized = false;
        try
        {
            authorized = authorizer_(entry, state, callerIdentity);
        }
        catch (...)
        {
            return ProcWriteResult::InternalError;
        }

        if (!authorized)
            return ProcWriteResult::PermissionDenied;

        const char stateChar = stateToChar(state);
        if (stateChar == '\0')
            return ProcWriteResult::InvalidState;

        // Construct both replacement strings before changing either buffer.
        // std::string::swap is non-throwing with the standard allocator.
        std::string processState(1, stateChar);
        std::string kernelState(1, stateChar);
        
        processState.swap((*process)[kStateField]);
        kernelState.swap((*kernel)[kStateField]);

        return ProcWriteResult::Success;
    }
    catch (...)
    {
        return ProcWriteResult::InternalError;
    }
}

void ProcessStateManager::workerLoop()
{
    for (;;)
    {
        Request request;
        {
            std::unique_lock<std::mutex> lock(queue_mutex_);
            condition_.wait(lock, [this] { return stopping_ || !requests_.empty(); });
            if (stopping_ && requests_.empty())
                return;

            request = std::move(requests_.front());
            requests_.pop();
        }

        try
        {
            request();
        }
        catch (...)
        {
            // packaged_task normally stores callback exceptions in its future.
            // Keep the worker alive if an implementation exception escapes.
        }
    }
}

ProcWriteResult ProcessStateManager::report(ProcWriteResult result, short int pid) const noexcept
{
    if (!logger_)
        return result;

    try
    {
        std::lock_guard<std::recursive_mutex> lock(logger_mutex_);
        logger_(result, pid);
    }
    catch (...)
    {
        // Logging is observational: a logger failure cannot change the result.
    }
    return result;
}

ProcessStateManager::ProcessBuffer& ProcessStateManager::procBuffer() noexcept
{
    return process_ ? process_->proc_buffer : owned_proc_buffer_;
}

const ProcessStateManager::ProcessBuffer& ProcessStateManager::procBuffer() const noexcept
{
    return process_ ? process_->proc_buffer : owned_proc_buffer_;
}

ProcessStateManager::ProcessBuffer& ProcessStateManager::kernelBuffer() noexcept
{
    return process_ ? process_->kernel_buffer : owned_kernel_buffer_;
}

const ProcessStateManager::ProcessBuffer& ProcessStateManager::kernelBuffer() const noexcept
{
    return process_ ? process_->kernel_buffer : owned_kernel_buffer_;
}
