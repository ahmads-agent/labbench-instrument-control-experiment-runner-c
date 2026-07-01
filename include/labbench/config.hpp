#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace labbench {

struct KeyValueFile {
  std::filesystem::path path;
  std::string raw_text;
  std::vector<std::pair<std::string, std::string>> entries;

  std::optional<std::string> get(std::string_view key) const;
  std::string sorted_canonical_text() const;
};

struct ExperimentSpec {
  std::string name{"experiment"};
  std::string sweep_command{":SOUR:VOLT"};
  std::vector<double> sweep_values;
  std::string measure_query{":MEAS:VOLT?"};
  int settle_ms{100};
  int samples_per_point{3};
  int sample_interval_ms{100};
};

KeyValueFile parse_key_value_text(std::string text, std::filesystem::path source = {});
KeyValueFile load_key_value_file(const std::filesystem::path &path);
ExperimentSpec load_experiment_spec(const std::filesystem::path &path);

} // namespace labbench

