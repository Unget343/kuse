#pragma once
#include "../reborn/reborn.h"
#include <vector>
#include <string>
#include <cctype>
#include <climits>

using namespace std;

class LPEblock 
{
    reborn::Socket<reborn::Request>* _proc_sock = nullptr;
    reborn::Socket<reborn::Request>* _kernel_sock = nullptr;
    private:
        vector<vector<string>> proc_buffer;
        vector<string> waitingbuffer;
        vector<vector<string>> kernel_buffer;

    protected:
        // <uid:pid:next_pid>
        bool checkRequest(const string& str)
        {
            size_t pos = str.find('<');

            if (pos == string::npos) return false;

            pos++;

            int nums[3];

            for (int i = 0; i < 3; i++)
            {
                if (pos >= str.length() || !isdigit(str[pos])) return false;

                int num = 0;

                while (pos < str.length() && isdigit(str[pos]))
                {
                    num = num * 10 + (str[pos] - '0');
                    pos++;
                }

                if (num > 100000 && num >= INT_MAX) return false;

                nums[i] = num;

                if (i < 2)
                {
                    if (pos >= str.length() || str[pos] != ';') return false;
                    pos++;
                }
            }

            if (pos >= str.length() || str[pos] != '>') return false;
            
            waitingbuffer.push_back(to_string(nums[1])); // pid
            waitingbuffer.push_back(to_string(nums[2])); // next pid
            
            return true;
        }


    public:
        LPEblock() : _proc_sock(new reborn::Socket<reborn::Request>("/tmp/proc-block.sock")),
                    _kernel_sock(new reborn::Socket<reborn::Request>("/tmp/kernel-block.sock")) 
        {
            string str_request(_proc_sock->getAnswer());
            _proc_sock->initBinder("Kuse LPE Host");
            
            if (checkRequest(str_request) == true) 
            {
                proc_buffer.push_back(waitingbuffer);
                waitingbuffer.clear();
            }
        }

        ~LPEblock() {}
};