// #include "procexec.h"
// #include "procexec_stat.h"

// #include <atomic>
// #include <condition_variable>
// #include <cstdint>
// #include <exception>
// #include <iostream>
// #include <mutex>
// #include <stdexcept>
// #include <thread>
// #include <type_traits>
// #include <utility>
// #include <vector>

// namespace
// {

// using ExpectedAuthorizer = std::function<bool(
//     const ProcessEntry&, ProcessState, std::uint64_t)>;
// using ExpectedLogger = std::function<void(ProcWriteResult, short int)>;

// static_assert(std::is_same_v<ProcessStateManager::Authorizer, ExpectedAuthorizer>);
// static_assert(std::is_same_v<ProcessStateManager::Logger, ExpectedLogger>);
// static_assert(std::is_same_v<
//     decltype(std::declval<ProcessStateManager&>().proc_write_stat(
//         short{}, ProcessState::Running, std::uint64_t{})),
//     ProcWriteResult>);

// struct LogEvent
// {
//     ProcWriteResult result;
//     short int pid;
// };

// class TestProcess final : public ProcExec
// {
// public:
//     TestProcess()
//         : ProcExec(1000, 10, 'S', "source-process")
//     {
//     }

//     int requestPrivilege() override
//     {
//         return 0;
//     }

//     int kernel_critical_free() override
//     {
//         return 0;
//     }

//     int kernel_safe_free(void*) override
//     {
//         return 0;
//     }
// };

// [[noreturn]] void fail(const char* expression, const char* file, int line)
// {
//     throw std::runtime_error(std::string(file) + ':' + std::to_string(line) +
//                              ": check failed: " + expression);
// }

// #define CHECK(expression) \
//     do \
//     { \
//         if (!(expression)) \
//             fail(#expression, __FILE__, __LINE__); \
//     } while (false)

// ProcessEntry processAt(ProcessStateManager& manager, short int pid)
// {
//     ProcessEntry entry{};
//     CHECK(manager.getProcess(pid, entry));
//     return entry;
// }

// void testAllowAndCallbackArguments()
// {
//     std::vector<LogEvent> events;
//     bool receivedExpectedArguments = false;

//     ProcessStateManager::Authorizer authorizer =
//         [&receivedExpectedArguments](const ProcessEntry& process,
//                                      ProcessState newState,
//                                      std::uint64_t callerIdentity) {
//             receivedExpectedArguments = process.pid == 42 &&
//                                         process.state == ProcessState::Sleep &&
//                                         process.identity == 2000 &&
//                                         !process.reserved &&
//                                         newState == ProcessState::Running &&
//                                         callerIdentity == 1000;
//             return receivedExpectedArguments;
//         };

//     ProcessStateManager::Logger logger =
//         [&events](ProcWriteResult result, short int pid) {
//             events.push_back({result, pid});
//         };

//     ProcessStateManager manager{std::move(authorizer), std::move(logger)};
//     CHECK(manager.registerProcess(42, 2000, false, ProcessState::Sleep, "worker"));

//     CHECK(manager.proc_write_stat(42, ProcessState::Running, 1000) ==
//           ProcWriteResult::Success);
//     CHECK(receivedExpectedArguments);
//     CHECK(processAt(manager, 42).state == ProcessState::Running);
//     CHECK(events.size() == 1);
//     CHECK(events.front().result == ProcWriteResult::Success);
//     CHECK(events.front().pid == 42);
// }

// void testProcExecBackedConstructor()
// {
//     TestProcess process;
//     bool authorizerCalled = false;

//     ProcessStateManager manager{
//         process,
//         [&authorizerCalled](const ProcessEntry& entry, ProcessState newState,
//                             std::uint64_t callerIdentity) {
//             authorizerCalled = entry.pid == 41 && entry.identity == 1500 &&
//                                newState == ProcessState::Running &&
//                                callerIdentity == 1000;
//             return authorizerCalled;
//         }};
//     CHECK(manager.registerProcess(41, 1500));
//     CHECK(manager.proc_write_stat(41, ProcessState::Running, 1000) ==
//           ProcWriteResult::Success);
//     CHECK(authorizerCalled);
//     CHECK(processAt(manager, 41).state == ProcessState::Running);
// }

// void testDeniedReservedProcessIsNotChanged()
// {
//     unsigned int authorizerCalls = 0;
//     std::vector<LogEvent> events;

//     ProcessStateManager manager{
//         [&authorizerCalls](const ProcessEntry& process, ProcessState,
//                             std::uint64_t) {
//             ++authorizerCalls;
//             return !process.reserved;
//         },
//         [&events](ProcWriteResult result, short int pid) {
//             events.push_back({result, pid});
//         }};
//     CHECK(manager.registerProcess(43, 3000, true, ProcessState::Sleep));

//     CHECK(manager.proc_write_stat(43, ProcessState::Stopped, 1000) ==
//           ProcWriteResult::PermissionDenied);
//     CHECK(authorizerCalls == 1);
//     CHECK(processAt(manager, 43).state == ProcessState::Sleep);
//     CHECK(events.size() == 1);
//     CHECK(events.front().result == ProcWriteResult::PermissionDenied);
//     CHECK(events.front().pid == 43);
// }

// void testMissingAndInvalidInputsAreLogged()
// {
//     unsigned int authorizerCalls = 0;
//     std::vector<LogEvent> events;

//     ProcessStateManager manager{
//         [&authorizerCalls](const ProcessEntry&, ProcessState, std::uint64_t) {
//             ++authorizerCalls;
//             return true;
//         },
//         [&events](ProcWriteResult result, short int pid) {
//             events.push_back({result, pid});
//         }};
//     CHECK(manager.registerProcess(44, 4000));

//     CHECK(manager.proc_write_stat(99, ProcessState::Running, 1000) ==
//           ProcWriteResult::ProcessNotFound);
//     CHECK(manager.proc_write_stat(0, ProcessState::Running, 1000) ==
//           ProcWriteResult::InvalidPid);
//     CHECK(manager.proc_write_stat(44, static_cast<ProcessState>(255), 1000) ==
//           ProcWriteResult::InvalidState);
//     CHECK(authorizerCalls == 0);
//     CHECK(processAt(manager, 44).state == ProcessState::Sleep);
//     CHECK(events.size() == 3);
//     CHECK(events[0].result == ProcWriteResult::ProcessNotFound && events[0].pid == 99);
//     CHECK(events[1].result == ProcWriteResult::InvalidPid && events[1].pid == 0);
//     CHECK(events[2].result == ProcWriteResult::InvalidState && events[2].pid == 44);
// }

// void testOptionalCallbacksAndExceptions()
// {
//     ProcessStateManager withoutLogger{
//         [](const ProcessEntry&, ProcessState, std::uint64_t) { return true; }};
//     CHECK(withoutLogger.registerProcess(45, 5000));
//     CHECK(withoutLogger.proc_write_stat(45, ProcessState::Running, 1000) ==
//           ProcWriteResult::Success);
//     CHECK(processAt(withoutLogger, 45).state == ProcessState::Running);

//     std::vector<LogEvent> missingAuthorizerEvents;
//     ProcessStateManager withoutAuthorizer{
//         ProcessStateManager::Authorizer{},
//         [&missingAuthorizerEvents](ProcWriteResult result, short int pid) {
//             missingAuthorizerEvents.push_back({result, pid});
//         }};
//     CHECK(withoutAuthorizer.registerProcess(46, 6000));
//     CHECK(withoutAuthorizer.proc_write_stat(46, ProcessState::Running, 1000) ==
//           ProcWriteResult::InternalError);
//     CHECK(processAt(withoutAuthorizer, 46).state == ProcessState::Sleep);
//     CHECK(missingAuthorizerEvents.size() == 1);
//     CHECK(missingAuthorizerEvents.front().result == ProcWriteResult::InternalError);

//     ProcessStateManager throwingLogger{
//         [](const ProcessEntry&, ProcessState, std::uint64_t) { return true; },
//         [](ProcWriteResult, short int) { throw 1; }};
//     CHECK(throwingLogger.registerProcess(47, 7000));
//     CHECK(throwingLogger.proc_write_stat(47, ProcessState::Running, 1000) ==
//           ProcWriteResult::Success);
//     CHECK(processAt(throwingLogger, 47).state == ProcessState::Running);

//     std::vector<LogEvent> throwingAuthorizerEvents;
//     ProcessStateManager throwingAuthorizer{
//         [](const ProcessEntry&, ProcessState, std::uint64_t) -> bool {
//             throw 1;
//         },
//         [&throwingAuthorizerEvents](ProcWriteResult result, short int pid) {
//             throwingAuthorizerEvents.push_back({result, pid});
//         }};
//     CHECK(throwingAuthorizer.registerProcess(48, 8000));
//     CHECK(throwingAuthorizer.proc_write_stat(48, ProcessState::Running, 1000) ==
//           ProcWriteResult::InternalError);
//     CHECK(processAt(throwingAuthorizer, 48).state == ProcessState::Sleep);
//     CHECK(throwingAuthorizerEvents.size() == 1);
//     CHECK(throwingAuthorizerEvents.front().result == ProcWriteResult::InternalError);
// }

// void testCallbacksAreSerializedForConcurrentWrites()
// {
//     constexpr int kThreadCount = 8;
//     constexpr int kWritesPerThread = 8;
//     constexpr int kExpectedWrites = kThreadCount * kWritesPerThread;

//     std::atomic<int> activeAuthorizers{0};
//     std::atomic<int> maximumActiveAuthorizers{0};
//     std::atomic<int> authorizerCalls{0};
//     std::atomic<int> loggerCalls{0};
//     std::atomic<int> failures{0};

//     ProcessStateManager manager{
//         [&activeAuthorizers, &maximumActiveAuthorizers, &authorizerCalls](
//             const ProcessEntry&, ProcessState, std::uint64_t) {
//             const int active = activeAuthorizers.fetch_add(1) + 1;
//             int previousMaximum = maximumActiveAuthorizers.load();
//             while (active > previousMaximum &&
//                    !maximumActiveAuthorizers.compare_exchange_weak(previousMaximum, active))
//             {
//             }
//             std::this_thread::yield();
//             activeAuthorizers.fetch_sub(1);
//             authorizerCalls.fetch_add(1);
//             return true;
//         },
//         [&loggerCalls](ProcWriteResult, short int) { loggerCalls.fetch_add(1); }};
//     CHECK(manager.registerProcess(49, 9000));

//     std::vector<std::thread> writers;
//     writers.reserve(kThreadCount);
//     for (int thread = 0; thread < kThreadCount; ++thread)
//     {
//         writers.emplace_back([&manager, &failures, thread] {
//             for (int write = 0; write < kWritesPerThread; ++write)
//             {
//                 const ProcessState state = (thread + write) % 2 == 0
//                                                ? ProcessState::Running
//                                                : ProcessState::Sleep;
//                 if (manager.proc_write_stat(49, state, 1000) != ProcWriteResult::Success)
//                     failures.fetch_add(1);
//             }
//         });
//     }
//     for (auto& writer : writers)
//         writer.join();

//     CHECK(failures.load() == 0);
//     CHECK(authorizerCalls.load() == kExpectedWrites);
//     CHECK(loggerCalls.load() == kExpectedWrites);
//     CHECK(maximumActiveAuthorizers.load() == 1);
//     const ProcessState finalState = processAt(manager, 49).state;
//     CHECK(finalState == ProcessState::Sleep || finalState == ProcessState::Running);
// }

// void testUnregisterCannotRaceAnAuthorizedTransition()
// {
//     std::mutex gateMutex;
//     std::condition_variable gateCondition;
//     bool authorizerEntered = false;
//     bool allowAuthorizerToFinish = false;

//     ProcessStateManager manager{
//         [&gateMutex, &gateCondition, &authorizerEntered, &allowAuthorizerToFinish](
//             const ProcessEntry&, ProcessState, std::uint64_t) {
//             std::unique_lock<std::mutex> lock(gateMutex);
//             authorizerEntered = true;
//             gateCondition.notify_all();
//             gateCondition.wait(lock, [&allowAuthorizerToFinish] {
//                 return allowAuthorizerToFinish;
//             });
//             return true;
//         }};
//     CHECK(manager.registerProcess(51, 11000));

//     ProcWriteResult writeResult = ProcWriteResult::InternalError;
//     std::thread writer([&manager, &writeResult] {
//         writeResult = manager.proc_write_stat(51, ProcessState::Running, 1000);
//     });

//     {
//         std::unique_lock<std::mutex> lock(gateMutex);
//         gateCondition.wait(lock, [&authorizerEntered] { return authorizerEntered; });
//     }

//     bool unregisterResult = false;
//     std::thread remover([&manager, &unregisterResult] {
//         unregisterResult = manager.unregisterProcess(51);
//     });

//     {
//         std::lock_guard<std::mutex> lock(gateMutex);
//         allowAuthorizerToFinish = true;
//     }
//     gateCondition.notify_all();

//     writer.join();
//     remover.join();
//     CHECK(writeResult == ProcWriteResult::Success);
//     CHECK(unregisterResult);
//     ProcessEntry entry{};
//     CHECK(!manager.getProcess(51, entry));
// }

// void testLegacyAdapter()
// {
//     ProcessStateManager::Authorize legacyAuthorizer =
//         [](short int pid, std::uint64_t targetIdentity, ProcessState newState) {
//             return pid == 50 && targetIdentity == 10000 &&
//                    newState == ProcessState::Running;
//         };

//     ProcessStateManager manager{std::move(legacyAuthorizer)};
//     CHECK(manager.registerProcess(50, 10000));
//     CHECK(manager.proc_write_stat(50, ProcessState::Running) ==
//           ProcWriteResult::Success);
//     CHECK(processAt(manager, 50).state == ProcessState::Running);
// }

// } // namespace

// int main()
// {
//     try
//     {
//         testAllowAndCallbackArguments();
//         testProcExecBackedConstructor();
//         testDeniedReservedProcessIsNotChanged();
//         testMissingAndInvalidInputsAreLogged();
//         testOptionalCallbacksAndExceptions();
//         testCallbacksAreSerializedForConcurrentWrites();
//         testUnregisterCannotRaceAnAuthorizedTransition();
//         testLegacyAdapter();
//         return 0;
//     }
//     catch (const std::exception& error)
//     {
//         std::cerr << error.what() << '\n';
//         return 1;
//     }
// }

#include "procexec_stat.h"

#include <cstdint>
#include <iostream>
#include <utility>

int main()
{
    // Авторизатор вызывается перед каждым изменением состояния.
    ProcessStateManager::Authorizer authorizer = [](const ProcessEntry& process,
                                                    ProcessState newState,
                                                    std::uint64_t callerIdentity) 
    {
        (void)newState;
        return process.identity == callerIdentity;
    };

    // Логгер получает результат операции и PID.
    ProcessStateManager::Logger logger = [](ProcWriteResult result, short int pid)
    {
        std::cout << "pid=" << pid
                  << ", result=" << static_cast<int>(result) << '\n';
    };

    ProcessStateManager manager{std::move(authorizer), std::move(logger)};

    // Регистрация: PID, identity владельца, reserved, начальное состояние, имя.
    if (!manager.registerProcess(42, 1000, false, ProcessState::Sleep, "worker"))
        return 1;

    // Запрос смены состояния. Последний аргумент — identity вызывающего.
    if (manager.proc_write_stat(42, ProcessState::Running, 1000) !=
        ProcWriteResult::Success)
        return 1;

    ProcessEntry process{};
    if (manager.getProcess(42, process))
        std::cout << "state=" << static_cast<int>(process.state) << '\n';


    return 0;
}