#include "reborn.h"
#include <cstdio>

using namespace reborn;

/* Processing requests and storing them in a buffer of a maximum size,
 then forwarding them to other components for processing */

template<>
SocketStat Socket<Request>::enqueueRequest(const string& request)
{
    if (request.empty() || request.size() > kMaxRequestSize)
        return ERR;

    lock_guard<std::mutex> lock(m_mutex);
    if (buffer.size() >= kMaxBufferRequests)
        return ERR;

    buffer.emplace_back(request);
    return OK;
}

/* passing a request to another component */
template<>
bool Socket<Request>::forwardTo(const Request& request)
{ 
    return !request.payload.empty(); 
}

/* Processing the following requests from the buffer */
template<>
SocketStat Socket<Request>::processNextRequest()
{
    if (buffer.empty())
        return UNDEFINED;

    Request& next = buffer.front();
    if (next.status != WAITING)
        return ERR;

    bool processed = forwardTo(next);
    next.status = processed ? OK : ERR;
    last_status = next.status;
    answer = processed ? "OK" : "ERR";

    buffer.erase(buffer.begin());
    return last_status;
}

template<>
SocketStat Socket<Request>::setSocketPath(const char* _path)
{
    if (!_path || *_path == '\0')
        return ERR;

    lock_guard<std::mutex> lock(m_mutex);
    socket_path = _path;
    return OK;
}

template<>
SocketStat Socket<Request>::sendRequest(const char* request)
{
    if (!request || *request == '\0') 
        return ERR;
        
    return enqueueRequest(string(request));
}

template<>
SocketStat Socket<Request>::processRequests()
{
    SocketStat status = ERR;
    while (true)
    {
        lock_guard<std::mutex> lock(m_mutex);
        if (buffer.empty())
            break;
        status = processNextRequest();
    }

    return status;
}

template<>
SocketStat Socket<Request>::close() noexcept
{
#   ifdef __REB_TEST__
        if (server_fd != -1)
        {
            ::close(server_fd);
            server_fd = -1;
        }
        if (client_fd != -1)
        {
            ::close(client_fd);
            client_fd = -1;
        }
        return OK;
#   else
        if (binder)
        {
            AIBinder_decStrong(binder);
            binder = nullptr;
        }
        return OK;
#   endif
}

#ifndef __REB_TEST__


namespace {
    class RebornBinderServer
    {
    public:
        static binder_status_t onTransact(
            AIBinder* binder,
            transaction_code_t code,
            const AParcel* data,
            AParcel* reply
        )
        {
            RebornBinderServer* server = static_cast<RebornBinderServer*>(
                AIBinder_getUserData(binder)
            );
            if (!server)
                return STATUS_UNKNOWN_ERROR;

            return server->handleTransaction(code, data, reply);
        }

        binder_status_t handleTransaction(
            transaction_code_t code,
            const AParcel* data,
            AParcel* reply
        )
        {
            switch (code)
            {
                case 1: {
                    // Пример: сложение двух целых чисел
                    int32_t val1 = 0, val2 = 0;
                    AParcel_readInt32(data, &val1);
                    AParcel_readInt32(data, &val2);
                    int32_t result = val1 + val2;
                    AParcel_writeInt32(reply, result);
                    return STATUS_OK;
                }
                case 2: {
                    // Пример: конкатенация строк
                    const char* str1 = nullptr;
                    const char* str2 = nullptr;
                    AParcel_readCString(data, &str1);
                    AParcel_readCString(data, &str2);
                    
                    if (str1 && str2)
                    {
                        static char buffer[256];
                        snprintf(buffer, sizeof(buffer), "%s%s", str1, str2);
                        AParcel_writeCString(reply, buffer);
                        return STATUS_OK;
                    }
                    return STATUS_BAD_VALUE;
                }
                default:
                    return STATUS_UNKNOWN_TRANSACTION;
            }
        }
    };
}

#endif

/**
 * Инициализация Binder сервера (Android версия)
 */
template<>
SocketStat Socket<Request>::initBinder(const char* serviceName)
{
#   ifdef __REB_TEST__
        return OK; // Тестовый режим не требует Binder
#   else
        if (!serviceName)
            return ERR;

        // Создаем новый Binder сервер
        auto* server = new RebornBinderServer();
        
        // Создаем IBinder с пользовательскими данными
        AIBinder* newBinder = AIBinder_new(
            RebornBinderServer::onTransact,
            server
        );
        
        if (!newBinder)
        {
            delete server;
            return ERR;
        }

        // Регистрируем сервис в Service Manager
        binder_status_t status = AServiceManager_addService(
            newBinder,
            serviceName
        );
        
        if (status != STATUS_OK)
        {
            AIBinder_decStrong(newBinder);
            delete server;
            return ERR;
        }

        binder = newBinder;
        last_status = OK;
        answer = "Binder service registered";
        
        return OK;
#   endif
}