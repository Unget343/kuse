# Kuse - Kernel FUSE

Kuse is a virtual interface that provides functions for intercepting system calls and accessing kernel features.
It is a hybrid kernel that runs within the userspace of other Android-based operating systems. Its primary function is to intercept kernel functions (which require root privileges) and redirect them to the necessary infrastructure (in this case, VoidR). Additionally, it provides the ability to integrate modules and drivers.

## Process-state callbacks

`ProcessStateManager` separates state changes from authorization policy. Supply an
`Authorizer` and, optionally, a `Logger` when constructing the manager:

```cpp
ProcessStateManager manager{
    [](const ProcessEntry& process, ProcessState newState,
       std::uint64_t callerIdentity) {
        return process.pid == 42 && newState == ProcessState::Running &&
               callerIdentity == 1000;
    },
    [](ProcWriteResult result, short int pid) {
        // Observe the completed operation.
    }};

manager.registerProcess(42, 2000);
manager.proc_write_stat(42, ProcessState::Running, 1000);
```

The manager serializes lookup, authorization, and mutation, so an authorizer
receives a stable, read-only `ProcessEntry`. Authorizers are invoked one at a
time and must not call manager methods recursively. Logging happens after the
state lock is released; logger calls are also serialized and logger exceptions
are ignored so they cannot change an operation result.

An empty `Logger` is supported. An empty `Authorizer` safely rejects a request
with `ProcWriteResult::InternalError`. The former `Authorize(pid,
targetIdentity, state)` callback and two-argument write overloads remain as
transitional adapters; new code should pass `callerIdentity` explicitly.
