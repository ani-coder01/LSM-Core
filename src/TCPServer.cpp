#include "../include/kvstore/TCPServer.h"
#include "../include/kvstore/Protocol.h"
#include <iostream>

#pragma comment(lib, "Ws2_32.lib")

namespace kvstore {

TCPServer::TCPServer(const std::string& port, StorageEngine* storage)
    : port_(port), storage_(storage), listen_socket_(INVALID_SOCKET), running_(false) {
    
    WSADATA wsaData;
    int res = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (res != 0) {
        std::cerr << "WSAStartup failed: " << res << "\n";
        exit(1);
    }
}

TCPServer::~TCPServer() {
    Stop();
    WSACleanup();
}

void TCPServer::Start() {
    struct addrinfo *result = NULL, hints;

    ZeroMemory(&hints, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    hints.ai_flags = AI_PASSIVE;

    int res = getaddrinfo(NULL, port_.c_str(), &hints, &result);
    if (res != 0) {
        std::cerr << "getaddrinfo failed: " << res << "\n";
        WSACleanup();
        exit(1);
    }

    listen_socket_ = socket(result->ai_family, result->ai_socktype, result->ai_protocol);
    if (listen_socket_ == INVALID_SOCKET) {
        std::cerr << "Error at socket(): " << WSAGetLastError() << "\n";
        freeaddrinfo(result);
        WSACleanup();
        exit(1);
    }

    res = bind(listen_socket_, result->ai_addr, (int)result->ai_addrlen);
    if (res == SOCKET_ERROR) {
        std::cerr << "bind failed: " << WSAGetLastError() << "\n";
        freeaddrinfo(result);
        closesocket(listen_socket_);
        WSACleanup();
        exit(1);
    }

    freeaddrinfo(result);

    if (listen(listen_socket_, SOMAXCONN) == SOCKET_ERROR) {
        std::cerr << "listen failed: " << WSAGetLastError() << "\n";
        closesocket(listen_socket_);
        WSACleanup();
        exit(1);
    }

    running_ = true;
    accept_thread_ = std::thread(&TCPServer::AcceptLoop, this);
    std::cout << "KV Server listening on port " << port_ << "...\n";
}

void TCPServer::Stop() {
    running_ = false;
    if (listen_socket_ != INVALID_SOCKET) {
        closesocket(listen_socket_);
        listen_socket_ = INVALID_SOCKET;
    }
    
    if (accept_thread_.joinable()) {
        accept_thread_.join();
    }

    std::lock_guard<std::mutex> lock(threads_mutex_);
    for (auto& t : client_threads_) {
        if (t.joinable()) t.join();
    }
    client_threads_.clear();
}

void TCPServer::AcceptLoop() {
    while (running_) {
        SOCKET client_socket = accept(listen_socket_, NULL, NULL);
        if (client_socket == INVALID_SOCKET) {
            if (running_) {
                std::cerr << "accept failed: " << WSAGetLastError() << "\n";
            }
            continue;
        }

        std::lock_guard<std::mutex> lock(threads_mutex_);
        client_threads_.emplace_back(&TCPServer::HandleClient, this, client_socket);
    }
}

void TCPServer::HandleClient(SOCKET client_socket) {
    while (running_) {
        uint32_t msg_size = 0;
        int bytes_received = recv(client_socket, reinterpret_cast<char*>(&msg_size), 4, 0);
        
        if (bytes_received <= 0) break; // Client disconnected gracefully or error
        if (bytes_received != 4) continue; // Very basic fragment handling
        
        std::vector<uint8_t> payload(msg_size);
        uint32_t total_received = 0;
        while (total_received < msg_size) {
            int to_receive = msg_size - total_received;
            int r = recv(client_socket, reinterpret_cast<char*>(payload.data() + total_received), to_receive, 0);
            if (r <= 0) break;
            total_received += r;
        }
        
        if (total_received != msg_size) break;

        RequestFrame req;
        if (!Protocol::ParseRequest(payload, req)) {
            ResponseFrame err_res{ResponseStatus::Error, "Invalid Protocol Frame"};
            auto err_bytes = Protocol::SerializeResponse(err_res);
            send(client_socket, reinterpret_cast<const char*>(err_bytes.data()), static_cast<int>(err_bytes.size()), 0);
            continue;
        }

        ResponseFrame res;
        if (req.opcode == RequestOpcode::Get) {
            std::string val;
            if (storage_->Get(req.key, val)) {
                res.status = ResponseStatus::Ok;
                res.value = val;
            } else {
                res.status = ResponseStatus::NotFound;
            }
        } 
        else if (req.opcode == RequestOpcode::Put) {
            storage_->Put(req.key, req.value);
            res.status = ResponseStatus::Ok;
        }
        else if (req.opcode == RequestOpcode::Delete) {
            storage_->Delete(req.key);
            res.status = ResponseStatus::Ok;
        }

        auto res_bytes = Protocol::SerializeResponse(res);
        send(client_socket, reinterpret_cast<const char*>(res_bytes.data()), static_cast<int>(res_bytes.size()), 0);
    }

    closesocket(client_socket);
}

} // namespace kvstore
