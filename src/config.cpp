#include "labbench/config.hpp"

#include "labbench/util.hpp"

#include <algorithm>
#include <charconv>
#include <stdexcept>

namespace labbench {
namespace {

std::vector<double> parse_doubles(const std::string &value) {
  std::vector<double> result;
  for (const auto &token : split(value, ',')) {
    const auto trimmed = trim(token);
    if (trimmed.empty()) {
      continue;
    }
    std::size_t consumed = 0;
    const double parsed = std::stod(trimmed, &consumed);
    if (consumed != trimmed.size()) {
      throw std::runtime_error("invalid floating point value in sweep: " + trimmed);
    }
    result.push_back(parsed);
  }
  if (result.empty()) {
    throw std::runtime_error("experiment sweep_values must contain at least one value");
  }
  return result;
}

int parse_int(const KeyValueFile &file, std::string_view key, int fallback) {
  auto value = file.get(key);
  if (!value) {
    return fallback;
  }
  const auto trimmed = trim(*value);
  int parsed = 0;
  const char *begin = trimmed.data();
  const char *end = trimmed.data() + trimmed.size();
  auto [ptr, ec] = std::from_chars(begin, end, parsed);
  if (ec != std::errc{} || ptr != end) {
    throw std::runtime_error("invalid integer for " + std::string(key) + ": " + trimmed);
  }
  return parsed;
}

} // namespace

std::optional<std::string> KeyValueFile::get(std::string_view key) const {
  for (const auto &[entry_key, entry_value] : entries) {
    if (entry_key == key) {
      return entry_value;
    }
  }
  return std::nullopt;
}

std::string KeyValueFile::sorted_canonical_text() const {
  std::vector<std::pair<std::string, std::string>> sorted = entries;
  std::sort(sorted.begin(), sorted.end(),
            [](const auto &lhs, const auto &rhs) { return lhs.first < rhs.first; });

  std::string canonical;
  for (const auto &[key, value] : sorted) {
    canonical += key;
    canonical += '=';
    canonical += value;
    canonical += '\n';
  }
  return canonical;
}

KeyValueFile parse_key_value_text(std::string text, std::filesystem::path source) {
  KeyValueFile file;
  file.path = std::move(source);
  file.raw_text = std::move(text);

  std::string section;
  std::size_t line_number = 0;
  for (const auto &raw_line : split(file.raw_text, '\n')) {
    ++line_number;
    auto line = trim(raw_line);
    if (line.empty() || line.starts_with('#') || line.starts_with(';')) {
      continue;
    }

    if (line.front() == '[' && line.back() == ']') {
      section = trim(std::string_view(line).substr(1, line.size() - 2));
      continue;
    }

    const auto separator = line.find('=');
    if (separator == std::string::npos) {
      throw std::runtime_error("expected key=value in " + file.path.string() + " at line " +
                               std::to_string(line_number));
    }

    auto key = trim(std::string_view(line).substr(0, separator));
    auto value = trim(std::string_view(line).substr(separator + 1));
    if (key.empty()) {
      throw std::runtime_error("empty key in " + file.path.string() + " at line " +
                               std::to_string(line_number));
    }
    if (!section.empty() && key.front() != ':' && key.front() != '*') {
      key = section + "." + key;
    }
    file.entries.emplace_back(std::move(key), std::move(value));
  }

  return file;
}

KeyValueFile load_key_value_file(const std::filesystem::path &path) {
  return parse_key_value_text(read_file(path), path);
}

ExperimentSpec load_experiment_spec(const std::filesystem::path &path) {
  const auto file = load_key_value_file(path);
  ExperimentSpec spec;

  if (auto value = file.get("experiment.name")) {
    spec.name = *value;
  } else if (auto value = file.get("name")) {
    spec.name = *value;
  }

  if (auto value = file.get("sweep.command")) {
    spec.sweep_command = *value;
  } else if (auto value = file.get("sweep_command")) {
    spec.sweep_command = *value;
  }

  if (auto value = file.get("sweep.values")) {
    spec.sweep_values = parse_doubles(*value);
  } else if (auto value = file.get("sweep_values")) {
    spec.sweep_values = parse_doubles(*value);
  } else {
    throw std::runtime_error("experiment requires sweep.values");
  }

  if (auto value = file.get("measurement.query")) {
    spec.measure_query = *value;
  } else if (auto value = file.get("measure_query")) {
    spec.measure_query = *value;
  }

  spec.settle_ms = parse_int(file, "timing.settle_ms", spec.settle_ms);
  spec.samples_per_point = parse_int(file, "timing.samples_per_point", spec.samples_per_point);
  spec.sample_interval_ms = parse_int(file, "timing.sample_interval_ms", spec.sample_interval_ms);

  if (spec.settle_ms < 0 || spec.samples_per_point < 1 || spec.sample_interval_ms < 0) {
    throw std::runtime_error("experiment timing values are out of range");
  }

  return spec;
}

} // namespace labbench
