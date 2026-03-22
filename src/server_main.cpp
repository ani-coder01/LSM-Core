#include "../include/kvstore/StorageEngine.h"
#include "../include/kvstore/TCPServer.h"
#include <iostream>
#include <string>
#include <csignal>
#include <atomic>

std::atomic<bool> g_quit = false;

void signal_handler(int signal) {
    if (signal == SIGINT) {
        std::cout << "\nCaught SIGINT. Shutting down...\n";
        g_quit = true;
    }
}

int main(int argc, char** argv) {
    std::string db_path = "./kv_data";
    std::string port = "8080";

    if (argc >= 2) {
        db_path = argv[1];
    }
    if (argc >= 3) {
        port = argv[2];
    }

    std::cout << "Starting Key-Value Server. Database Path: " << db_path << " Port: " << port << "\n";

    try {
        kvstore::StorageEngine storage(db_path);
        kvstore::TCPServer server(port, &storage);

        server.Start();

        std::signal(SIGINT, signal_handler);

        // Wait until interrupted
        while (!g_quit) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }

        server.Stop();
        std::cout << "Server shutdown successfully.\n";

    } catch (const std::exception& e) {
        std::cerr << "Fatal Error: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
