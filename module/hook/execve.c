#include "execve.h"
#include "../../include/pkernel.h"
#include "../../include/procexec.h"
#if __has_include("../../include/pkernel.h")
PKernel *kern = nullptr;
ProcExec *proc = nullptr;
#   define __EXPORT(...) __attribute__((visibility("default"))) __VA_ARGS__
#endif

__EXPORT(int) kexecve(const char* path,
                      char* const argv[],
                      char* const env[]);