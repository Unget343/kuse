#include "../include/pkernel.h"
#include "../include/procexec.h"
#include "../module/output.h"

#if _GNUC_
#pragma GCC optimize("O2")
#pragma interface
#endif

int main(int argc, char *argv[])
{    
    output("InitK", 0, "Loaded init process...");

    PKernel* kernel = nullptr;
    output("InitK", 0, "Loading kernel...");
    if (!kernel) 
    {
        output("InitK", -1, "Failed to create kernel");
        return -1;
    }

    ProcExec* proc_exec = nullptr;
    output("InitK", 0, "Creating root process...");
    if (!proc_exec)
    {
        output("InitK", -1, "It is not possible to create a kernel process");
        return -1;
    }
    
    #if defined(_ANDROID_) 
        output("InitK", 0, "Including Android components...");
        output("InitK", 0, "Integrating VoidR components for Android...");
        #define __VOIDR__
    #elif defined(__linux__)
        output("InitK", 0, "Inluding Linux/Unix components...");
    #else
        output("InitK", 0, "An unknown platform, Reborn IPC server disconnections");
    #endif

    return kernel != nullptr ? kernel->initk(argc, argv) : -1;
}