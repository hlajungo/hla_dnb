#pragma once
#include <arpa/inet.h>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <format>
#include <iostream>
#include <netinet/in.h>
#include <string>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

namespace hla_dnb::ludii {

class Ludii_client {
private:
  int ludii_port_;
  int reply_port_{-1};
  int reply_fd_{-1};
  std::string host_{"127.0.0.1"};

  static bool send_all(int fd, const void* data, size_t len) {
    const auto* ptr= static_cast<const uint8_t*>(data);
    size_t sent= 0;
    while(sent < len) {
      ssize_t n= ::send(fd, ptr + sent, len - sent, MSG_NOSIGNAL);
      if(n <= 0) {
        if(n < 0 && errno == EINTR) continue;
        return false;
      }
      sent+= static_cast<size_t>(n);
    }
    return true;
  }

  static bool recv_all(int fd, void* data, size_t len) {
    auto* ptr= static_cast<uint8_t*>(data);
    size_t received= 0;
    while(received < len) {
      ssize_t n= ::recv(fd, ptr + received, len - received, 0);
      if(n <= 0) {
        if(n < 0 && errno == EINTR) continue;
        return false;
      }
      received+= static_cast<size_t>(n);
    }
    return true;
  }

  static void set_recv_timeout(int fd, int seconds) {
    struct timeval tv{};
    tv.tv_sec= seconds;
    tv.tv_usec= 0;
    ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
  }

public:
  explicit Ludii_client(int ludii_port): ludii_port_(ludii_port) {}

  ~Ludii_client() {
    if(reply_fd_ >= 0) {
      ::close(reply_fd_);
      reply_fd_= -1;
    }
  }

  Ludii_client(const Ludii_client&)= delete;
  Ludii_client& operator=(const Ludii_client&)= delete;

  bool init_reply_listener(int min_port= 5001, int max_port= 9999) {
    for(int port= min_port; port <= max_port; ++port) {
      int fd= ::socket(AF_INET, SOCK_STREAM, 0);
      if(fd < 0) continue;

      int opt= 1;
      ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

      struct sockaddr_in addr{};
      addr.sin_family= AF_INET;
      addr.sin_addr.s_addr= htonl(INADDR_ANY);
      addr.sin_port= htons(static_cast<uint16_t>(port));

      if(::bind(fd, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) == 0 &&
          ::listen(fd, 16) == 0) {
        set_recv_timeout(fd, 5);
        reply_fd_= fd;
        reply_port_= port;
        return true;
      }
      ::close(fd);
    }
    std::cerr << "[Ludii_client] Failed to bind any reply port in [" << min_port << ", "
              << max_port << "]\n";
    return false;
  }

  int get_reply_port() const { return reply_port_; }

  std::string send_command(const std::string& cmd) {
    if(reply_fd_ < 0 || reply_port_ < 1000 || reply_port_ > 9999) {
      std::cerr << "[Ludii_client] Reply listener not initialized.\n";
      return {};
    }

    const std::string payload= std::format("{:04d} {}", reply_port_, cmd);
    if(payload.size() > 65535) {
      std::cerr << "[Ludii_client] Payload exceeds UTF-16BE length limit.\n";
      return {};
    }

    int req_fd= ::socket(AF_INET, SOCK_STREAM, 0);
    if(req_fd < 0) {
      std::cerr << "[Ludii_client] Failed to create request socket.\n";
      return {};
    }

    struct sockaddr_in srv_addr{};
    srv_addr.sin_family= AF_INET;
    srv_addr.sin_port= htons(static_cast<uint16_t>(ludii_port_));
    if(::inet_pton(AF_INET, host_.c_str(), &srv_addr.sin_addr) <= 0) {
      ::close(req_fd);
      return {};
    }

    if(::connect(req_fd, reinterpret_cast<struct sockaddr*>(&srv_addr),
           sizeof(srv_addr)) < 0) {
      ::close(req_fd);
      return {};
    }

    const uint16_t net_len= htons(static_cast<uint16_t>(payload.size()));
    const bool ok= send_all(req_fd, &net_len, sizeof(net_len)) &&
                   send_all(req_fd, payload.data(), payload.size());
    ::close(req_fd);
    if(!ok) {
      std::cerr << "[Ludii_client] Failed to send command: " << cmd << "\n";
      return {};
    }

    int conn_fd= ::accept(reply_fd_, nullptr, nullptr);
    if(conn_fd < 0) {
      std::cerr << "[Ludii_client] Timeout or error waiting for Ludii reply.\n";
      return {};
    }
    set_recv_timeout(conn_fd, 5);

    uint16_t reply_net_len= 0;
    if(!recv_all(conn_fd, &reply_net_len, sizeof(reply_net_len))) {
      ::close(conn_fd);
      std::cerr << "[Ludii_client] Failed to read reply length.\n";
      return {};
    }

    const uint16_t reply_len= ntohs(reply_net_len);
    std::string reply(reply_len, '\0');
    if(reply_len > 0 && !recv_all(conn_fd, reply.data(), reply_len)) {
      ::close(conn_fd);
      std::cerr << "[Ludii_client] Failed to read reply payload.\n";
      return {};
    }

    ::close(conn_fd);
    return reply;
  }
};

} // namespace hla_dnb::ludii
