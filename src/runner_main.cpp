#include "labbench/experiment_runner.hpp"

#include <iostream>
#include <stdexcept>
#include <string>

namespace {

void print_usage(const char *argv0) {
  std::cout << "Usage: " << argv0 << " [options]\n"
            << "\nOptions:\n"
            << "  --host HOST             Instrument host (default: 127.0.0.1)\n"
            << "  --port PORT             Instrument TCP port (default: 5025)\n"
            << "  --config PATH           Device config key/value file\n"
            << "  --experiment PATH       Experiment recipe file\n"
            << "  --output-root PATH      Run output directory (default: runs)\n"
            << "  --db PATH               SQLite metadata database (default: labbench.sqlite)\n"
            << "  --help                  Show this message\n";
}

} // namespace

int main(int argc, char **argv) {
  labbench::RunnerOptions options;

  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    auto next = [&]() -> std::string {
      if (i + 1 >= argc) {
        throw std::runtime_error("missing value for " + arg);
      }
      return argv[++i];
    };

    if (arg == "--host") {
      options.host = next();
    } else if (arg == "--port") {
      options.port = next();
    } else if (arg == "--config") {
      options.config_path = next();
    } else if (arg == "--experiment") {
      options.experiment_path = next();
    } else if (arg == "--output-root") {
      options.output_root = next();
    } else if (arg == "--db") {
      options.database_path = next();
    } else if (arg == "--help" || arg == "-h") {
      print_usage(argv[0]);
      return 0;
    } else {
      throw std::runtime_error("unknown argument: " + arg);
    }
  }

  try {
    labbench::ExperimentRunner runner(options);
    const auto result = runner.run();
    std::cout << "Run complete: " << result.run_id << '\n'
              << "  samples: " << result.samples_written << '\n'
              << "  csv: " << result.measurement_csv << '\n'
              << "  config hash: " << result.config_hash << '\n';
    if (!result.diff_summary.empty()) {
      std::cout << "  config drift detected; see " << (result.run_dir / "config.diff") << '\n';
    }
  } catch (const std::exception &ex) {
    std::cerr << "labbench_runner: " << ex.what() << '\n';
    return 1;
  }

  return 0;
}

