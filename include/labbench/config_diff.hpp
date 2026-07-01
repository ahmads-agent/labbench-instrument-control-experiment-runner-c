#pragma once

#include "labbench/config.hpp"

#include <string>

namespace labbench {

std::string diff_configs(const KeyValueFile &previous, const KeyValueFile &current);

} // namespace labbench

