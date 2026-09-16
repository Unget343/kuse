// This library is part of the Kuse project (a component of VoidR)
//  and is designed for trissering and interacting with system capabilities.

/* Signal names 
SIGINIT - signal to initialize the kernel process
SIGEND - signal to terminate the kernel process
SIGDOWN - signal to shut down the kernel process
INITERR - signal indicating an error during kernel initialization
SIGCRIT - signal indicating a critical error in the kernel process
SIGNULL - signal indicating a null operation or no action required
*/

#pragma once
 
#include <vector>
#include <string>
#include <memory>
#include <limits>
#include <algorithm>
#include "../driver/reborn/reborn.h"
#include "../module/output.h"
using namespace std;

class PKernel
{
    // pointer to the Reborn socket for IPC communication
    std::unique_ptr<reborn::Socket<reborn::Request>> socket;
    
    protected:
        // space for kernel modules
        vector<void*> kmodules;
        
        // kernel arguments 
        vector<vector<string>> k_argc;
        // stored argc count
        size_t argc = 0;

    private:
        // pointer to the execution process
        vector<void*> m_processes_userspace; 
        vector<void*> m_processes_kernelspace; 
        
        bool is_init = false;

    public:
        // constructor without startup arguments; arguments can be added later via init
        PKernel() 
        : socket(std::make_unique<reborn::Socket<reborn::Request>>("/tmp/kuse-block.sock"))
        {
            socket->sendRequest("SIGINIT");

            if (socket->getAnswer() == string("INITERR"))
                socket->sendRequest("SIGDOWN");
        }   

        // static method to free the kernel process and clear the process lists
        virtual int kernel_critical_free() __attribute__((section(".kernel"))) = 0;

        // static method to free the kernel process and clear the process lists safely
        virtual int kernel_safe_free(void* __arg) __attribute__((section(".kernel"))) = 0;

        virtual ~PKernel()
        {
            if (socket)
                socket->sendRequest("SIGEND");
        }

        // initialization function for the kernel, called with command line arguments
        int initk(int input_argc, char *argv[])
        {
            // Store the command line arguments in a vector of strings
            output("Kuse", 0, "reading the received arguments...");
            vector<string> args;
            if (argv != nullptr && input_argc > 0)
            {
                for (int i = 0; i < input_argc; ++i)
                {
                    if (!argv[i])
                        break;
                    args.emplace_back(argv[i]);
                }
            }

            // Store the arguments in the kernel's argument list and set the argc count
            k_argc.push_back(args);
            this->argc = std::min(
                args.size(), static_cast<size_t>(std::numeric_limits<unsigned char>::max()));

            if (!args.empty())
                PKernel_Init(args[0].c_str());
            
            // Enter a loop to process requests from the Reborn socket until the kernel is no longer initialized
            while (this->is_init)
            {
                if (!socket || socket->processRequests() == SocketStat::ERR)
                {
                    output("Kuse", -16500, "Error in IPC communication with Reborn socket.");
                    break;
                }
                if (socket->getLastStatus() == SocketStat::ERR)
                {
                    output("Kuse", -16500, "Error in IPC communication with Reborn socket.");
                    break;
                }
            }

            return 0;
        }

        bool _isExec(PKernel *kern) noexcept 
        { return kern == NULL ? this->is_init : kern->is_init; }

        size_t _getArgc() const noexcept
        { return this->argc; }

    protected:
       // initialization function for the kernel, called with command line arguments
        int PKernel_Init(const char* __arg) __attribute__((section(".kernel")))
        {
            if (!is_init)
            {            
               // set argc based on whether an argument string was provided
                argc = __arg ? 1 : 0;
               // register the pointer to the user space process in the userspace table
                m_processes_userspace.push_back((void*)__arg);
               // register the pointer to the kernel space process in the kernelspace table
                m_processes_kernelspace.push_back(this);

                is_init = true;
                   if (socket)
                       socket->sendRequest("SIGINIT");
            }
            return 0;
        }
}; // Kernel process execution