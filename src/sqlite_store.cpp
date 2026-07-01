#include "labbench/sqlite_store.hpp"

#include <sqlite3.h>

#include <stdexcept>

namespace labbench {
namespace {

void bind_text(sqlite3_stmt *stmt, int index, const std::string &value) {
  if (sqlite3_bind_text(stmt, index, value.c_str(), static_cast<int>(value.size()),
                        SQLITE_TRANSIENT) != SQLITE_OK) {
    throw std::runtime_error("failed to bind SQLite text parameter");
  }
}

void bind_text(sqlite3_stmt *stmt, int index, const std::filesystem::path &value) {
  bind_text(stmt, index, value.string());
}

} // namespace

SqliteStore::SqliteStore(const std::filesystem::path &path) {
  if (sqlite3_open(path.string().c_str(), &db_) != SQLITE_OK) {
    const std::string message = db_ ? sqlite3_errmsg(db_) : "unknown SQLite open error";
    throw std::runtime_error("failed to open SQLite database: " + message);
  }
}

SqliteStore::~SqliteStore() {
  if (db_ != nullptr) {
    sqlite3_close(db_);
  }
}

void SqliteStore::initialize() {
  exec("PRAGMA journal_mode=WAL;");
  exec("CREATE TABLE IF NOT EXISTS runs ("
       "id INTEGER PRIMARY KEY AUTOINCREMENT,"
       "run_id TEXT NOT NULL UNIQUE,"
       "started_at_utc TEXT NOT NULL,"
       "experiment_name TEXT NOT NULL,"
       "config_hash TEXT NOT NULL,"
       "config_text TEXT NOT NULL,"
       "experiment_text TEXT NOT NULL,"
       "output_dir TEXT NOT NULL,"
       "diff_from_previous TEXT NOT NULL"
       ");");
  exec("CREATE INDEX IF NOT EXISTS idx_runs_started_at ON runs(started_at_utc);");
}

std::optional<PreviousRun> SqliteStore::latest_run() const {
  const char *sql = "SELECT run_id, config_text FROM runs ORDER BY id DESC LIMIT 1;";
  sqlite3_stmt *stmt = nullptr;
  if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) {
    throw std::runtime_error("failed to prepare latest_run query: " + std::string(sqlite3_errmsg(db_)));
  }

  const int rc = sqlite3_step(stmt);
  if (rc == SQLITE_ROW) {
    PreviousRun run{reinterpret_cast<const char *>(sqlite3_column_text(stmt, 0)),
                    reinterpret_cast<const char *>(sqlite3_column_text(stmt, 1))};
    sqlite3_finalize(stmt);
    return run;
  }
  if (rc != SQLITE_DONE) {
    const std::string message = sqlite3_errmsg(db_);
    sqlite3_finalize(stmt);
    throw std::runtime_error("failed to read latest run: " + message);
  }

  sqlite3_finalize(stmt);
  return std::nullopt;
}

void SqliteStore::insert_run(const RunRecord &record) {
  const char *sql =
      "INSERT INTO runs (run_id, started_at_utc, experiment_name, config_hash, config_text, "
      "experiment_text, output_dir, diff_from_previous) VALUES (?, ?, ?, ?, ?, ?, ?, ?);";
  sqlite3_stmt *stmt = nullptr;
  if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) {
    throw std::runtime_error("failed to prepare insert_run statement: " +
                             std::string(sqlite3_errmsg(db_)));
  }

  bind_text(stmt, 1, record.run_id);
  bind_text(stmt, 2, record.started_at_utc);
  bind_text(stmt, 3, record.experiment_name);
  bind_text(stmt, 4, record.config_hash);
  bind_text(stmt, 5, record.config_text);
  bind_text(stmt, 6, record.experiment_text);
  bind_text(stmt, 7, record.output_dir);
  bind_text(stmt, 8, record.diff_from_previous);

  const int rc = sqlite3_step(stmt);
  if (rc != SQLITE_DONE) {
    const std::string message = sqlite3_errmsg(db_);
    sqlite3_finalize(stmt);
    throw std::runtime_error("failed to insert run: " + message);
  }
  sqlite3_finalize(stmt);
}

void SqliteStore::exec(const std::string &sql) const {
  char *error = nullptr;
  if (sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &error) != SQLITE_OK) {
    std::string message = error ? error : "unknown SQLite error";
    sqlite3_free(error);
    throw std::runtime_error("SQLite exec failed: " + message);
  }
}

} // namespace labbench

