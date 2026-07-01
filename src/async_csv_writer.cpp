#include "labbench/async_csv_writer.hpp"

#include <stdexcept>
#include <utility>

namespace labbench {

AsyncCsvWriter::AsyncCsvWriter(const std::filesystem::path &path, std::string header)
    : stream_(path) {
  if (!stream_) {
    throw std::runtime_error("failed to open CSV file: " + path.string());
  }
  stream_ << std::move(header) << '\n';
  worker_ = std::thread(&AsyncCsvWriter::worker_loop, this);
}

AsyncCsvWriter::~AsyncCsvWriter() { close(); }

void AsyncCsvWriter::write_row(std::string row) {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (closed_ || closing_) {
      throw std::runtime_error("cannot write to closed CSV writer");
    }
    pending_.push(std::move(row));
  }
  cv_.notify_one();
}

void AsyncCsvWriter::close() {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (closed_) {
      return;
    }
    closing_ = true;
  }
  cv_.notify_one();
  if (worker_.joinable()) {
    worker_.join();
  }
  stream_.flush();
  closed_ = true;
}

void AsyncCsvWriter::worker_loop() {
  for (;;) {
    std::string row;
    {
      std::unique_lock<std::mutex> lock(mutex_);
      cv_.wait(lock, [&] { return closing_ || !pending_.empty(); });
      if (pending_.empty() && closing_) {
        break;
      }
      row = std::move(pending_.front());
      pending_.pop();
    }
    stream_ << row << '\n';
  }
}

} // namespace labbench

