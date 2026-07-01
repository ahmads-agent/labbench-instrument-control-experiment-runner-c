#include "labbench/scpi_client.hpp"

#include "labbench/util.hpp"

#include <cerrno>
#include <cstring>
#include <stdexcept>

#include <netdb.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

namespace labbench {
namespace {

std::runtime_error socket_error(const std::string &context) {
  return std::runtime_error(context + ": " + std::strerror(errno));
}

void send_all(int fd, const std::string &payload) {
  const char *cursor = payload.data();
  std::size_t remaining = payload.size();
  while (remaining > 0) {
    const ssize_t sent = ::send(fd, cursor, remaining, 0);
    if (sent < 0) {
      throw socket_error("send failed");
    }
    cursor += sent;
    remaining -= static_cast<std::size_t>(sent);
  }
}

} // namespace

ScpiClient::ScpiClient(std::string host, std::string port, int timeout_ms)
    : host_(std::move(host)), port_(std::move(port)), timeout_ms_(timeout_ms) {}

ScpiClient::~ScpiClient() { close(); }

void ScpiClient::connect_to_device() {
  addrinfo hints{};
  hints.ai_family = AF_UNSPEC;
  hints.ai_socktype = SOCK_STREAM;

  addrinfo *results = nullptr;
  const int rc = ::getaddrinfo(host_.c_str(), port_.c_str(), &hints, &results);
  if (rc != 0) {
    throw std::runtime_error("getaddrinfo failed: " + std::string(::gai_strerror(rc)));
  }

  for (addrinfo *candidate = results; candidate != nullptr; candidate = candidate->ai_next) {
    socket_fd_ = ::socket(candidate->ai_family, candidate->ai_socktype, candidate->ai_protocol);
    if (socket_fd_ < 0) {
      continue;
    }

    timeval timeout{};
    timeout.tv_sec = timeout_ms_ / 1000;
    timeout.tv_usec = (timeout_ms_ % 1000) * 1000;
    ::setsockopt(socket_fd_, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    ::setsockopt(socket_fd_, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));

    if (::connect(socket_fd_, candidate->ai_addr, candidate->ai_addrlen) == 0) {
      ::freeaddrinfo(results);
      return;
    }
    ::close(socket_fd_);
    socket_fd_ = -1;
  }

  ::freeaddrinfo(results);
  throw socket_error("failed to connect to " + host_ + ":" + port_);
}

void ScpiClient::send_command(const std::string &command) {
  if (socket_fd_ < 0) {
    throw std::runtime_error("SCPI client is not connected");
  }
  send_all(socket_fd_, command + "\n");
}

std::string ScpiClient::query(const std::string &command) {
  send_command(command);
  return read_line();
}

std::string ScpiClient::read_line() {
  std::string line;
  char ch = '\0';
  while (true) {
    const ssize_t received = ::recv(socket_fd_, &ch, 1, 0);
    if (received == 0) {
      throw std::runtime_error("device closed connection");
    }
    if (received < 0) {
      throw socket_error("receive failed");
    }
    if (ch == '\n') {
      break;
    }
    if (ch != '\r') {
      line.push_back(ch);
    }
  }
  return trim(line);
}

void ScpiClient::close() {
  if (socket_fd_ >= 0) {
    ::close(socket_fd_);
    socket_fd_ = -1;
  }
}

} // namespace labbench

