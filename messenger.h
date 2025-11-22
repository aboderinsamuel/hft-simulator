#ifndef MESSENGER_H
#define MESSENGER_H

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#define SOCKET int
#define INVALID_SOCKET -1
#define SOCKET_ERROR -1
#define closesocket close
#endif

#include <cstring>
#include <string>
#include <functional>
#include <thread>
#include <atomic>

class TCPMessenger {
private:
    SOCKET listen_sock_;
    SOCKET client_sock_;
    std::atomic<bool> running_;
    std::thread server_thread_;
    std::function<void(const char*, int)> msg_callback_;

    void init_winsock() {
#ifdef _WIN32
        WSADATA wsa_data;
        WSAStartup(MAKEWORD(2, 2), &wsa_data);
#endif
    }

    void cleanup_winsock() {
#ifdef _WIN32
        WSACleanup();
#endif
    }

    void server_loop() {
        char buffer[4096];
        while (running_) {
            int bytes = recv(client_sock_, buffer, sizeof(buffer) - 1, 0);
            if (bytes > 0 && msg_callback_) {
                buffer[bytes] = '\0';
                msg_callback_(buffer, bytes);
            } else if (bytes <= 0) {
                break;
            }
        }
    }

public:
    TCPMessenger() : listen_sock_(INVALID_SOCKET), client_sock_(INVALID_SOCKET), running_(false) {
        init_winsock();
    }

    ~TCPMessenger() {
        stop();
        cleanup_winsock();
    }

    bool start_server(int port, std::function<void(const char*, int)> callback) {
        msg_callback_ = callback;

        listen_sock_ = socket(AF_INET, SOCK_STREAM, 0);
        if (listen_sock_ == INVALID_SOCKET) return false;

        sockaddr_in server_addr{};
        server_addr.sin_family = AF_INET;
        server_addr.sin_addr.s_addr = INADDR_ANY;
        server_addr.sin_port = htons(port);

        if (bind(listen_sock_, (sockaddr*)&server_addr, sizeof(server_addr)) == SOCKET_ERROR) {
            closesocket(listen_sock_);
            return false;
        }

        if (listen(listen_sock_, 1) == SOCKET_ERROR) {
            closesocket(listen_sock_);
            return false;
        }

        client_sock_ = accept(listen_sock_, nullptr, nullptr);
        if (client_sock_ == INVALID_SOCKET) {
            closesocket(listen_sock_);
            return false;
        }

        running_ = true;
        server_thread_ = std::thread(&TCPMessenger::server_loop, this);
        return true;
    }

    bool connect(const char* host, int port) {
        client_sock_ = socket(AF_INET, SOCK_STREAM, 0);
        if (client_sock_ == INVALID_SOCKET) return false;

        sockaddr_in server_addr{};
        server_addr.sin_family = AF_INET;
        server_addr.sin_port = htons(port);
        inet_pton(AF_INET, host, &server_addr.sin_addr);

        if (::connect(client_sock_, (sockaddr*)&server_addr, sizeof(server_addr)) == SOCKET_ERROR) {
            closesocket(client_sock_);
            return false;
        }
        return true;
    }

    bool send_message(const char* msg, int len) {
        if (client_sock_ == INVALID_SOCKET) return false;
        return send(client_sock_, msg, len, 0) != SOCKET_ERROR;
    }

    void stop() {
        running_ = false;
        if (client_sock_ != INVALID_SOCKET) {
            closesocket(client_sock_);
            client_sock_ = INVALID_SOCKET;
        }
        if (listen_sock_ != INVALID_SOCKET) {
            closesocket(listen_sock_);
            listen_sock_ = INVALID_SOCKET;
        }
        if (server_thread_.joinable()) {
            server_thread_.join();
        }
    }
};

class UDPMessenger {
private:
    SOCKET sock_;
    sockaddr_in recv_addr_;

    void init_winsock() {
#ifdef _WIN32
        WSADATA wsa_data;
        WSAStartup(MAKEWORD(2, 2), &wsa_data);
#endif
    }

    void cleanup_winsock() {
#ifdef _WIN32
        WSACleanup();
#endif
    }

public:
    UDPMessenger() : sock_(INVALID_SOCKET) {
        init_winsock();
    }

    ~UDPMessenger() {
        close_socket();
        cleanup_winsock();
    }

    bool create_socket(int port = 0) {
        sock_ = socket(AF_INET, SOCK_DGRAM, 0);
        if (sock_ == INVALID_SOCKET) return false;

        if (port > 0) {
            sockaddr_in bind_addr{};
            bind_addr.sin_family = AF_INET;
            bind_addr.sin_addr.s_addr = INADDR_ANY;
            bind_addr.sin_port = htons(port);

            if (bind(sock_, (sockaddr*)&bind_addr, sizeof(bind_addr)) == SOCKET_ERROR) {
                closesocket(sock_);
                sock_ = INVALID_SOCKET;
                return false;
            }
        }
        return true;
    }

    bool send_to(const char* host, int port, const char* msg, int len) {
        if (sock_ == INVALID_SOCKET) return false;

        sockaddr_in dest_addr{};
        dest_addr.sin_family = AF_INET;
        dest_addr.sin_port = htons(port);
        inet_pton(AF_INET, host, &dest_addr.sin_addr);

        return sendto(sock_, msg, len, 0, (sockaddr*)&dest_addr, sizeof(dest_addr)) != SOCKET_ERROR;
    }

    int receive_from(char* buffer, int buffer_size) {
        if (sock_ == INVALID_SOCKET) return -1;

        socklen_t addr_len = sizeof(recv_addr_);
        return recvfrom(sock_, buffer, buffer_size, 0, (sockaddr*)&recv_addr_, &addr_len);
    }

    void close_socket() {
        if (sock_ != INVALID_SOCKET) {
            closesocket(sock_);
            sock_ = INVALID_SOCKET;
        }
    }
};

#endif
