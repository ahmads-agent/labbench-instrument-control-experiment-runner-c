#pragma once

#include <string>

namespace labbench {

class ScpiClient {
public:
  ScpiClient(std::string host, std::string port, int timeout_ms = 2000);
  ~ScpiClient();

  ScpiClient(const ScpiClient &) = delete;
  ScpiClient &operator=(const ScpiClient &) = delete;

  void connect_to_device();
  void send_command(const std::string &command);
  std::string query(const std::string &command);
  void close();

private:
  std::string read_line();

  std::string host_;
  std::string port_;
  int timeout_ms_;
  int socket_fd_{-1};
};

} // namespace labbench

