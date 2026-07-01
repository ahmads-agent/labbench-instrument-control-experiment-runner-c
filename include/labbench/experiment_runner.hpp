#pragma once

#include <filesystem>
#include <string>

namespace labbench {

struct RunnerOptions {
  std::string host{"127.0.0.1"};
  std::string port{"5025"};
  std::filesystem::path config_path{"configs/device.ini"};
  std::filesystem::path experiment_path{"experiments/voltage_sweep.ini"};
  std::filesystem::path output_root{"runs"};
  std::filesystem::path database_path{"labbench.sqlite"};
};

struct RunResult {
  std::string run_id;
  std::filesystem::path run_dir;
  std::filesystem::path measurement_csv;
  std::string config_hash;
  std::string diff_summary;
  std::size_t samples_written{0};
};

class ExperimentRunner {
public:
  explicit ExperimentRunner(RunnerOptions options);
  RunResult run();

private:
  RunnerOptions options_;
};

} // namespace labbench

