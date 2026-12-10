#include "server.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <cstring>
#include <iostream>
#include <thread>

#include "protocol.hpp"

namespace kv {

TcpServer::TcpServer(Store& store, AofLog* aof, std::string host, std::uint16_t port)
    : store_(store), aof_(aof), host_(std::move(host)), port_(port) {}

TcpServer::~TcpServer() {
    stop();
}

void TcpServer::stop() {
    running_.store(false);
    if (listen_fd_ >= 0) {
        ::shutdown(listen_fd_, SHUT_RDWR);
        ::close(listen_fd_);
        listen_fd_ = -1;
    }
}

void TcpServer::janitor_loop() {
    while (running_.load()) {
        for (int i = 0; i < 10 && running_.load(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        if (running_.load()) {
            store_.purge_expired();
        }
    }
}

void TcpServer::handle_client(int client_fd) {
    std::string buffer;
    char chunk[1024];

    while (running_.load()) {
        ssize_t n = ::recv(client_fd, chunk, sizeof(chunk), 0);
        if (n <= 0) {
            break;
        }
        buffer.append(chunk, static_cast<std::size_t>(n));

        std::size_t pos = 0;
        while ((pos = buffer.find('\n')) != std::string::npos) {
            std::string line = buffer.substr(0, pos);
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            buffer.erase(0, pos + 1);

            CommandResult res = execute_command(line, store_, aof_);
            if (!res.response.empty()) {
                std::size_t total = 0;
                while (total < res.response.size()) {
                    ssize_t sent = ::send(
                        client_fd,
                        res.response.data() + total,
                        res.response.size() - total,
                        0);
                    if (sent <= 0) {
                        ::close(client_fd);
                        return;
                    }
                    total += static_cast<std::size_t>(sent);
                }
            }
            if (res.close_connection) {
                ::close(client_fd);
                return;
            }
        }
    }

    ::close(client_fd);
}

bool TcpServer::run() {
    listen_fd_ = ::socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd_ < 0) {
        std::cerr << "socket() failed\n";
        return false;
    }

    int opt = 1;
    ::setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port_);
    if (::inet_pton(AF_INET, host_.c_str(), &addr.sin_addr) <= 0) {
        std::cerr << "invalid host address: " << host_ << '\n';
        stop();
        return false;
    }

    if (::bind(listen_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        std::cerr << "bind() failed on " << host_ << ":" << port_ << '\n';
        stop();
        return false;
    }

    if (::listen(listen_fd_, 64) < 0) {
        std::cerr << "listen() failed\n";
        stop();
        return false;
    }

    running_.store(true);
    std::thread janitor(&TcpServer::janitor_loop, this);

    std::cout << "kvstore listening on " << host_ << ":" << port_ << std::endl;

    while (running_.load()) {
        sockaddr_in client_addr{};
        socklen_t client_len = sizeof(client_addr);
        int client_fd = ::accept(listen_fd_, reinterpret_cast<sockaddr*>(&client_addr), &client_len);
        if (client_fd < 0) {
            if (!running_.load()) {
                break;
            }
            continue;
        }
        std::thread(&TcpServer::handle_client, this, client_fd).detach();
    }

    if (janitor.joinable()) {
        janitor.join();
    }
    return true;
}

}  // namespace kv
