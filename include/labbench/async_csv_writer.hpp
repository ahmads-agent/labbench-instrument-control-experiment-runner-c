#pragma once

#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <queue>
#include <string>
#include <thread>

namespace labbench {

class AsyncCsvWriter {
public:
  AsyncCsvWriter(const std::filesystem::path &path, std::string header);
  ~AsyncCsvWriter();

  AsyncCsvWriter(const AsyncCsvWriter &) = delete;
  AsyncCsvWriter &operator=(const AsyncCsvWriter &) = delete;

  void write_row(std::string row);
  void close();

private:
  void worker_loop();

  std::ofstream stream_;
  std::mutex mutex_;
  std::condition_variable cv_;
  std::queue<std::string> pending_;
  std::thread worker_;
  bool closing_{false};
  bool closed_{false};
};

} // namespace labbench

