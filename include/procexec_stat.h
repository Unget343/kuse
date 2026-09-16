#pragma once

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <future>
#include <map>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <vector>

class ProcExec;

// States exposed by the process-status interface.
enum class ProcessState : std::uint8_t
{
    Sleep,
    Running,
    Stopped,
    Zombie
};

// Result codes returned by process-state write operations.
enum class ProcWriteResult : std::uint8_t
{
    Success,
    InvalidPid,
    InvalidData,
    ProcessNotFound,
    PermissionDenied,
    InvalidState,
    Busy,
    InternalError
};

// Read-only process metadata returned to callers and authorization callbacks.
struct ProcessEntry
{
    short int pid;
    ProcessState state;
    std::uint64_t identity;
    bool reserved;
};

// Binary payload accepted by the data-based write API.  The magic, version,
// and size fields allow malformed or incompatible payloads to be rejected.
struct ProcessStatePayload
{
    static constexpr std::uint32_t kMagic = 0x50535431U;
    static constexpr std::uint16_t kVersion = 1;

    std::uint32_t magic = kMagic;
    std::uint16_t version = kVersion;
    std::uint16_t size = sizeof(ProcessStatePayload);
    ProcessState state = ProcessState::Sleep;
};

class ProcessStateManager
{
public:
    // The target entry is a read-only snapshot that remains valid for the
    // complete authorization call.  Returning false rejects the transition.
    using Authorizer = std::function<bool(
        const ProcessEntry& process,
        ProcessState newState,
        std::uint64_t callerIdentity)>;

    using Logger = std::function<void(ProcWriteResult result, short int pid)>;
    using ValidateData = std::function<bool(const void*, std::size_t)>;

    // Compatibility aliases for the older callback API.  The legacy callback
    // receives the target PID and identity, but not callerIdentity.
    using Authorize = std::function<bool(short int, std::uint64_t, ProcessState)>;
    using Log = Logger;

    // The manager either uses buffers owned by ProcExec or creates private
    // in-memory buffers for the callback-only API.
    explicit ProcessStateManager(ProcExec& process,
                                 Authorizer authorizer = {},
                                 Logger logger = {},
                                 ValidateData validateData = {});

    ProcessStateManager(ProcExec& process,
                        Authorize authorize,
                        Logger logger = {},
                        ValidateData validateData = {});

    explicit ProcessStateManager(Authorizer authorizer,
                                 Logger logger = {},
                                 ValidateData validateData = {});

    ProcessStateManager(Authorize authorize,
                        Logger logger = {},
                        ValidateData validateData = {});

    ~ProcessStateManager();

    ProcessStateManager(const ProcessStateManager&) = delete;
    ProcessStateManager& operator=(const ProcessStateManager&) = delete;

    bool registerProcess(short int pid, std::uint64_t identity,
                         bool reserved = false,
                         ProcessState initial = ProcessState::Sleep,
                         const std::string& name = {});
                         
    bool unregisterProcess(short int pid);

    // Main state-transition API.  Requests are validated, authorized, and then
    // applied atomically with respect to other state operations.
    ProcWriteResult proc_write_stat(short int pid,
                                    ProcessState newState,
                                    std::uint64_t callerIdentity);

    ProcWriteResult proc_write_stat(short int pid,
                                    void* data,
                                    std::uint64_t callerIdentity);

    // Transitional overloads preserve source compatibility with the old API;
    // they use callerIdentity == 0.  New code should use the overloads above.
    ProcWriteResult proc_write_stat(short int pid, void* data);
    ProcWriteResult proc_write_stat(short int pid, const ProcessState& state);

    bool getProcess(short int pid, ProcessEntry& entry) const;

private:
    // ProcExec-compatible storage: rows contain process names and status data.
    using ProcessBuffer = std::vector<std::vector<std::string>>;

    struct Metadata
    {
        std::uint64_t identity;
        bool reserved;
    };

    using Request = std::packaged_task<ProcWriteResult()>;

    // Validation and conversion helpers used by the public write paths.
    static bool validPid(short int pid);
    static bool validState(ProcessState state);
    static char stateToChar(ProcessState state);
    static bool charToState(char value, ProcessState& state);
    static Authorizer adaptLegacyAuthorizer(Authorize authorize);

    // Decode a validated binary payload into a state value.
    bool decodePayload(const void* data, ProcessState& state) const;
    // Queue a request for serialized execution, or execute it directly when
    // called by the worker thread to avoid self-deadlock.
    ProcWriteResult submit(short int pid, ProcessState state,
                           std::uint64_t callerIdentity);
    // Perform lookup, authorization, mutation, and result reporting.
    ProcWriteResult apply(short int pid, ProcessState state,
                          std::uint64_t callerIdentity);
    // Consume queued requests until destruction signals the worker to stop.
    void workerLoop();
    // Notify the logger while preserving the original operation result.
    ProcWriteResult report(ProcWriteResult result, short int pid) const noexcept;

    ProcessBuffer& procBuffer() noexcept;
    const ProcessBuffer& procBuffer() const noexcept;
    ProcessBuffer& kernelBuffer() noexcept;
    const ProcessBuffer& kernelBuffer() const noexcept;

    static constexpr std::size_t kMaxRequests = 256;
    ProcExec* process_ = nullptr;
    ProcessBuffer owned_proc_buffer_;
    ProcessBuffer owned_kernel_buffer_;
    Authorizer authorizer_;
    Logger logger_;
    ValidateData validateData_;

    // State operations, including authorization and mutation, are serialized
    // under mutex_. An Authorizer must therefore not recursively call methods
    // that acquire this lock, especially proc_write_stat.
    mutable std::mutex mutex_;
    std::map<short int, Metadata> metadata_;

    std::mutex queue_mutex_;
    std::condition_variable condition_;
    std::queue<Request> requests_;
    bool stopping_ = false;
    std::thread::id worker_id_;
    std::thread worker_;

    // Logging occurs after the state lock is released. This mutex serializes
    // logger calls without coupling them to process-state mutation.
    mutable std::recursive_mutex logger_mutex_;
};
