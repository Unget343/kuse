#include "pkernel.h"
#include <chrono>
#include <iostream>
using namespace std;

[[noreturn]] int PKernel::kernel_critical_free()
{
    static const auto start_time = chrono::steady_clock::now();

    if (this->_isExec(this) || this->is_init)
    {
        const auto elapsed_ms = chrono::duration<double, milli>(
            chrono::steady_clock::now() - start_time).count();

        // We iterate only through the rows of the matrix
        for (size_t i = 0; i < k_argc.size(); ++i)
        {
            // Validation: We check that the string actually contains at least 2 elements
            if (k_argc[i].size() >= 2)
            {
                // k_argc[i][0] is always the argument, and k_argc[i][1] is its value
                if (k_argc[i][0] == "__no_send_request" &&
                    k_argc[i][1] == "true")
                {
                    this->stop_reason = "The kernel was stopped; error code -1";
                    cerr << "[ " << elapsed_ms << ' ' << this->stop_reason;
                }
                else if (k_argc[i][0] == "__no_send_request" &&
                        k_argc[i][1] == "false")
                {
                    socket->sendRequest("SIGCRIT");
                    this->is_init = false;
                    this->stop_reason = "The kernel was stopped; error code -1";
                    
                    cerr << "[ " << elapsed_ms << ' ' << this->stop_reason;
                }
            }
        }
    }
}

[[noreturn]] int PKernel::kernel_safe_free(void* __arg)
{
    static const auto start_time = chrono::steady_clock::now();

    if (this->_isExec(this) || this->is_init)
    {
        const auto elapsed_ms = chrono::duration<double, milli>(
            chrono::steady_clock::now() - start_time).count();

        // We iterate only through the rows of the matrix
        for (size_t i = 0; i < k_argc.size(); ++i)
        {
            // Validation: We check that the string actually contains at least 2 elements
            if (k_argc[i].size() >= 2)
            {
                if (k_argc[i][0] == "__no_send_request" &&
                    k_argc[i][1] == "true") socket->sendRequest("SIGNULL");
            }
        }
    }
    this->is_init = false;
}