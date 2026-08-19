// This library is part of the Kuse project (a component of VoidR)
//  and is designed for trissering and interacting with system capabilities.
#pragma once

#include <vector>
#include "pkernel.h"
#include "../driver/reborn/reborn.h"
using namespace std;

 class ProcExec
{
    PKernel* _pkernel = nullptr;
    reborn::Socket<reborn::Request>* _socket = nullptr;
    private:
        // privallage request for LPE
        virtual inline int __request() = 0;
        virtual int __kprivaillage() = 0;

    protected:
        // A simple monitoring function that allows you to track partition mounts in RFS 
        void* __stmount(char* _path, char _argc) __attribute__((section(".kernel")));
        vector<vector<string>> proc_buffer; // buffer for userspace 

        vector<vector<string>> kernel_buffer;

    private:
        int _uid;
        int _pid;
        char _stat;
        
    public:
        ProcExec(int uid, int pid, char stat, string name) 
        : _uid(uid), _pid(pid), _stat(stat) 
        {
            proc_buffer.push_back({to_string(uid),
                                    to_string(pid),
                                    string(1, stat),
                                    name});
        }

        vector<vector<string>> getProcBuffer() const noexcept
        { return proc_buffer; }

        vector<vector<string>> getKernelBuffer() const noexcept __attribute__((section(".kernel")))
        { return kernel_buffer; }

        virtual int requestPrivilege() = 0;
        virtual ~ProcExec() = default;
};