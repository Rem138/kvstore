#include <csignal>
#include <cstdint>
#include <iostream>
#include <string>

#include "aof.hpp"
#include "server.hpp"
#include "store.hpp"

namespace {

kv::TcpServer* g_server = nullptr;

void handle_signal(int) {
    if (g_server) {
        g_server->stop();
    }
}

void print_usage(const char* prog) {
    std::cout << "Usage: " << prog << " [--host 127.0.0.1] [--port 6380] [--aof data.aof | --no-aof]\n";
}

}  // namespace

int main(int argc, char* argv[]) {
    std::string host = "127.0.0.1";
    std::uint16_t port = 6380;
    std::string aof_path = "kvstore.aof";

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            print_usage(argv[0]);
            return 0;
        } else if (arg == "--host" && i + 1 < argc) {
            host = argv[++i];
        } else if (arg == "--port" && i + 1 < argc) {
            port = static_cast<std::uint16_t>(std::stoi(argv[++i]));
        } else if (arg == "--aof" && i + 1 < argc) {
            aof_path = argv[++i];
        } else if (arg == "--no-aof") {
            aof_path.clear();
        } else {
            std::cerr << "Unknown option: " << arg << '\n';
            print_usage(argv[0]);
            return 1;
        }
    }

    kv::Store store;
    kv::AofLog aof(aof_path);
    if (!aof_path.empty()) {
        std::size_t loaded = aof.load(store);
        if (loaded > 0) {
            std::cout << "replayed " << loaded << " operations from " << aof_path << '\n';
        }
    }

    kv::TcpServer server(store, aof_path.empty() ? nullptr : &aof, host, port);
    g_server = &server;
    std::signal(SIGINT, handle_signal);
    std::signal(SIGTERM, handle_signal);

    return server.run() ? 0 : 1;
}
