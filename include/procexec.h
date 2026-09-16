// This library is part of the Kuse project (a component of VoidR)
//  and is designed for trissering and interacting with system capabilities.
#pragma once

#include <string>
#include <vector>
#include <cstring>
#include "pkernel.h"
#include "../driver/reborn/reborn.h"
#include "../module/output.h"
#include <memory>
using namespace std;

class ProcExec : private PKernel
{
    friend class ProcessStateManager;
    std::unique_ptr<reborn::Socket<reborn::Request>> _socket;
    protected:
        // A simple monitoring function that allows you to track partition mounts in RFS 
        vector<vector<string>> proc_buffer; // buffer for userspace 

        vector<vector<string>> kernel_buffer;

        bool waitForLPE()
        {
            if (!_socket)
                return false;

            _socket->processRequests();
            const char* answer = _socket->getAnswer();
            return answer != nullptr && strcmp(answer, "ACCEPT_OK") == 0;
        }

        bool provide(ProcExec* _proc, bool kernelspace, string param)
        {
            (void)kernelspace;
            if (!_proc || !_socket)
                return false;

            string request = to_string(_proc->_pid) + ";" +
                             to_string(_proc->_uid) + ";" + param;
            if (request.size() > 4096)
                return false;

            if (_socket->sendRequest(request.c_str()) != SocketStat::OK)
                return false;

            return waitForLPE();
        }
    
    private:
        int _uid;
        int _pid;
        char _stat;
        
    public:
        ProcExec(int uid, int pid, char stat, string name) 
        : _uid(uid), _pid(pid), _stat(stat),
          _socket(std::make_unique<reborn::Socket<reborn::Request>>("/tmp/proc-block.sock"))
        {
            switch(pid)
            {
                case 10000:
                case 1000:
                case 100:
                    provide(this, false, "user_srv");
                    break;
                case 10:
                    if (provide(this, true, "srv"))
                    {
                        kernel_buffer.push_back({to_string(uid),
                                    to_string(pid),
                                    string(1, stat),
                                    name});
                    }
                    break;
                case 0:
                    if (provide(this, true, "root") == true)
                    {
                        kernel_buffer.push_back({to_string(uid),
                                    to_string(pid),
                                    string(1, stat),
                                    name});
                    }
                    break;
                
                default:
                    output("ProcExec", 8230, "Unknown range of PID values");
            }

            proc_buffer.push_back({to_string(uid),
                                    to_string(pid),
                                    string(1, stat),
                                    name});
        }

        vector<vector<string>> getProcBuffer() const noexcept
        { return proc_buffer; }

        vector<vector<string>> getKernelBuffer() const noexcept __attribute__((section(".kernel")))
        {
            if (!_socket || _socket->sendRequest("ROOTBUF") != SocketStat::OK)
                return {};
            _socket->processRequests();

            return _socket->getLastStatus() == SocketStat::OK ? kernel_buffer 
                                                              : vector<vector<string>>{};
        }

        virtual int requestPrivilege() = 0;
        virtual ~ProcExec() = default;
};