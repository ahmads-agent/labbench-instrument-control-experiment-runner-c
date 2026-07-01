#include "labbench/config_diff.hpp"

#include <map>
#include <sstream>

namespace labbench {
namespace {

std::map<std::string, std::string> to_map(const KeyValueFile &file) {
  std::map<std::string, std::string> values;
  for (const auto &[key, value] : file.entries) {
    values[key] = value;
  }
  return values;
}

} // namespace

std::string diff_configs(const KeyValueFile &previous, const KeyValueFile &current) {
  const auto before = to_map(previous);
  const auto after = to_map(current);
  std::ostringstream diff;
  bool changed = false;

  for (const auto &[key, previous_value] : before) {
    auto found = after.find(key);
    if (found == after.end()) {
      diff << "- " << key << " = " << previous_value << '\n';
      changed = true;
    } else if (found->second != previous_value) {
      diff << "- " << key << " = " << previous_value << '\n';
      diff << "+ " << key << " = " << found->second << '\n';
      changed = true;
    }
  }

  for (const auto &[key, current_value] : after) {
    if (!before.contains(key)) {
      diff << "+ " << key << " = " << current_value << '\n';
      changed = true;
    }
  }

  return changed ? diff.str() : std::string{};
}

} // namespace labbench

