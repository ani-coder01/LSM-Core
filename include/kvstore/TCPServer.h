#pragma once

#include "StorageEngine.h"
#include <string>
#include <thread>
#include <atomic>
#include <vector>
#include <mutex>

// Exclude rare Windows headers
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winsock2.h>
#include <ws2tcpip.h>

namespace kvstore {

class TCPServer {
public:
    TCPServer(const std::string& port, StorageEngine* storage);
    ~TCPServer();

    void Start();
    void Stop();

private:
    void AcceptLoop();
    void HandleClient(SOCKET client_socket);

    std::string port_;
    StorageEngine* storage_;
    SOCKET listen_socket_;
    std::atomic<bool> running_;
    std::thread accept_thread_;
    
    std::vector<std::thread> client_threads_;
    std::mutex threads_mutex_;
};

} // namespace kvstore
