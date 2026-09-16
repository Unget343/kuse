/* ase wait a few minutes and try again. Part of the Kuse(VoidR) project 
This library requirement for use IPC server in the VoidR infrostructure
*/

#pragma once
#define __VOIDR_TEST__

#include <cstdint>
#include <vector>
#include <cstring>
#include <string>
#include <unistd.h>
#include <mutex>

#ifdef __VOIDR_TEST__
#   define __REB_TEST__ 1
#   include <sys/socket.h>
#   include <sys/stat.h>
#   include <sys/un.h>
using namespace std;
#else 
#   include <android/binder_ibinder.h>
#   include <android/binder_parcel.h>
#   include <android/binder_status.h>
#   include <android/binder_manager.h>
using namespace std;
#endif

#if __has_include(<cstdint>)
typedef uint8_t     u8;
typedef uint16_t    u16;
typedef uint32_t    u32;
#endif

enum SocketStat
{
    OK = 0,
    ERR = -1,
    WAITING = 1,
    UNDEFINED = -2
};

namespace reborn
{

    struct Request
    {
        string payload;
        SocketStat status;

        Request(const string& data)
            : payload(data)
            , status(WAITING) {}
    };

    template<typename _SOCKET>
    class Socket
    {
        private:
            std::string socket_path;
            vector<Request> buffer;
            static constexpr size_t kMaxBufferRequests = 10;
            static constexpr size_t kMaxRequestSize = 4096;
            mutable std::mutex m_mutex;
            
#           ifdef __REB_TEST__
                int server_fd = -1;
                int client_fd = -1;
                ssize_t bytes = 0;
#           else
                AIBinder* binder = nullptr;
#           endif

            SocketStat last_status = UNDEFINED;
            std::string answer = "UNDEFINED";

            SocketStat enqueueRequest(const string& request);
            
            SocketStat processNextRequest();

        protected: 
        
#           ifndef __REB_TEST__
                /**
                 * Binder transaction handler
                 * @param code - command code
                 * @param data - input data
                 * @param reply - output data
                 * @param flags - transaction flags
                 */

                virtual binder_status_t onTransact(
                    u32 code,
                    const AParcel* data,
                    AParcel* reply,
                    u32 flags
                ) {
                    switch (code)
                    {
                        case 1: {
                            int32_t val1 = 0, val2 = 0;
                            AParcel_readInt32(data, &val1);
                            AParcel_readInt32(data, &val2);
                            int32_t result = val1 + val2;
                            AParcel_writeInt32(reply, result);
                            return STATUS_OK;
                        }
                        default:
                            return STATUS_UNKNOWN_TRANSACTION;
                    }
                }
#           endif

        public:
            Socket(const char* _path) 
                : socket_path(_path ? _path : "")
            {
                buffer.reserve(kMaxBufferRequests);
#               ifdef __REB_TEST__
                    server_fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
                    if (server_fd == -1)
                        perror("[Kuse]: Reborn: cannot starting IPC Socket");
#               endif
            }

            Socket(const Socket&) = delete;
            Socket& operator=(const Socket&) = delete;

            /**
             * Initialize the Binder server
             * @param serviceName - the service name in Binder
             * @return SocketStat - the initialization status
             */

            SocketStat initBinder(const char* serviceName);

            /**
             * Send a request for processing
             * @param request - request string
             * @return SocketStat operation status
             */

            SocketStat sendRequest(const char* request);

            /**
             * Process all requests from the buffer
             * @return SocketStat: the status of the last operation
             */

            SocketStat processRequests();

            SocketStat setSocketPath(const char* _path);

            SocketStat getLastStatus() const
            { return last_status; }

            const char* getAnswer() const
            { return answer.c_str(); }
            
            bool forwardTo(const Request& request);
            
            SocketStat close() noexcept;

            ~Socket()
            { close(); }
        };
} // reborn
