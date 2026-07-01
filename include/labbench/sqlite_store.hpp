#pragma once

#include <filesystem>
#include <optional>
#include <string>

struct sqlite3;

namespace labbench {

struct PreviousRun {
  std::string run_id;
  std::string config_text;
};

struct RunRecord {
  std::string run_id;
  std::string started_at_utc;
  std::string experiment_name;
  std::string config_hash;
  std::string config_text;
  std::string experiment_text;
  std::filesystem::path output_dir;
  std::string diff_from_previous;
};

class SqliteStore {
public:
  explicit SqliteStore(const std::filesystem::path &path);
  ~SqliteStore();

  SqliteStore(const SqliteStore &) = delete;
  SqliteStore &operator=(const SqliteStore &) = delete;

  void initialize();
  std::optional<PreviousRun> latest_run() const;
  void insert_run(const RunRecord &record);

private:
  void exec(const std::string &sql) const;

  sqlite3 *db_{nullptr};
};

} // namespace labbench

