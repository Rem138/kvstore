#pragma once

#include <atomic>
#include <cstdint>
#include <string>

#include "aof.hpp"
#include "store.hpp"

namespace kv {

class TcpServer {
public:
    TcpServer(Store& store, AofLog* aof, std::string host, std::uint16_t port);
    ~TcpServer();

    bool run();
    void stop();

private:
    void handle_client(int client_fd);
    void janitor_loop();

    Store& store_;
    AofLog* aof_;
    std::string host_;
    std::uint16_t port_;
    int listen_fd_ = -1;
    std::atomic<bool> running_{false};
};

}  // namespace kv
