#include "labbench/util.hpp"

#include <atomic>
#include <cerrno>
#include <cmath>
#include <cstring>
#include <iostream>
#include <map>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

namespace {

struct DeviceState {
  double voltage_setpoint{0.0};
  bool output_enabled{true};
  std::map<std::string, std::string> settings;
  std::mt19937 rng{42};
  std::normal_distribution<double> noise{0.0, 0.0025};
};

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

bool recv_line(int fd, std::string &line) {
  line.clear();
  char ch = '\0';
  while (true) {
    const ssize_t received = ::recv(fd, &ch, 1, 0);
    if (received == 0) {
      return !line.empty();
    }
    if (received < 0) {
      throw socket_error("receive failed");
    }
    if (ch == '\n') {
      return true;
    }
    if (ch != '\r') {
      line.push_back(ch);
    }
  }
}

std::string format_double(double value) {
  std::ostringstream out;
  out.setf(std::ios::fixed);
  out.precision(6);
  out << value;
  return out.str();
}

std::pair<std::string, std::string> split_command_value(const std::string &line) {
  const auto space = line.find(' ');
  if (space == std::string::npos) {
    return {labbench::to_upper(line), ""};
  }
  return {labbench::to_upper(labbench::trim(std::string_view(line).substr(0, space))),
          labbench::trim(std::string_view(line).substr(space + 1))};
}

std::string handle_query(DeviceState &state, const std::string &command) {
  const auto upper = labbench::to_upper(command);
  if (upper == "*IDN?") {
    return "LabBench,EMU-1000,sim-0001,1.0";
  }
  if (upper == ":MEAS:VOLT?" || upper == ":READ?" || upper == "MEAS:VOLT?") {
    const double baseline = state.output_enabled ? state.voltage_setpoint : 0.0;
    return format_double(baseline + state.noise(state.rng));
  }
  if (upper == ":MEAS:CURR?" || upper == "MEAS:CURR?") {
    const double current = state.output_enabled ? state.voltage_setpoint / 1000.0 : 0.0;
    return format_double(current + state.noise(state.rng) / 1000.0);
  }
  if (upper == ":SYST:CONF?") {
    std::string response;
    for (const auto &[key, value] : state.settings) {
      if (!response.empty()) {
        response += ';';
      }
      response += key + "=" + value;
    }
    return response;
  }
  return "ERR:UNKNOWN_QUERY";
}

void handle_set(DeviceState &state, const std::string &line) {
  const auto [command, value] = split_command_value(line);
  state.settings[command] = value;

  if (command.find("VOLT") != std::string::npos && !value.empty()) {
    state.voltage_setpoint = std::stod(value);
  }
  if (command.find("OUTP") != std::string::npos || command.find("OUTPUT") != std::string::npos) {
    const auto upper_value = labbench::to_upper(value);
    state.output_enabled = !(upper_value == "0" || upper_value == "OFF" || upper_value == "FALSE");
  }
}

void serve_client(int client_fd) {
  DeviceState state;
  std::string line;
  while (recv_line(client_fd, line)) {
    line = labbench::trim(line);
    if (line.empty()) {
      continue;
    }
    if (line.find('?') != std::string::npos) {
      send_all(client_fd, handle_query(state, line) + "\n");
    } else {
      handle_set(state, line);
    }
  }
}

int listen_on(int port) {
  const int server_fd = ::socket(AF_INET, SOCK_STREAM, 0);
  if (server_fd < 0) {
    throw socket_error("socket failed");
  }

  int opt = 1;
  ::setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl(INADDR_ANY);
  address.sin_port = htons(static_cast<uint16_t>(port));

  if (::bind(server_fd, reinterpret_cast<sockaddr *>(&address), sizeof(address)) < 0) {
    throw socket_error("bind failed");
  }
  if (::listen(server_fd, 8) < 0) {
    throw socket_error("listen failed");
  }
  return server_fd;
}

} // namespace

int main(int argc, char **argv) {
  int port = 5025;
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--port") {
      if (i + 1 >= argc) {
        std::cerr << "--port requires a value\n";
        return 2;
      }
      port = std::stoi(argv[++i]);
    } else if (arg == "--help" || arg == "-h") {
      std::cout << "Usage: " << argv[0] << " [--port PORT]\n";
      return 0;
    } else {
      std::cerr << "unknown argument: " << arg << '\n';
      return 2;
    }
  }

  try {
    const int server_fd = listen_on(port);
    std::cout << "LabBench emulator listening on 0.0.0.0:" << port << std::endl;
    for (;;) {
      sockaddr_in client_addr{};
      socklen_t client_len = sizeof(client_addr);
      const int client_fd =
          ::accept(server_fd, reinterpret_cast<sockaddr *>(&client_addr), &client_len);
      if (client_fd < 0) {
        throw socket_error("accept failed");
      }
      serve_client(client_fd);
      ::close(client_fd);
    }
  } catch (const std::exception &ex) {
    std::cerr << "labbench_emulator: " << ex.what() << '\n';
    return 1;
  }
}

