#pragma once

#include <chrono>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace labbench {

std::string trim(std::string_view value);
std::vector<std::string> split(std::string_view value, char delimiter);
std::string to_upper(std::string value);
std::string read_file(const std::filesystem::path &path);
void write_file(const std::filesystem::path &path, std::string_view text);
void ensure_directory(const std::filesystem::path &path);
std::string utc_timestamp();
std::string utc_timestamp_compact();
std::string fnv1a_hex(std::string_view text);
std::string sanitize_id(std::string_view value);
std::string csv_escape(std::string_view value);

} // namespace labbench

