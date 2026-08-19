#include "../include/pkernel.h"
#include "../include/procexec.h"

#if _GNUC_
#pragma GCC optimize("O2")
#endif

int main(int argc, char *argv[])
{    
    PKernel* kernel = nullptr;
    ProcExec* proc_exec = nullptr;

    return kernel != nullptr ? kernel->initk(argc, argv) : -1;
}