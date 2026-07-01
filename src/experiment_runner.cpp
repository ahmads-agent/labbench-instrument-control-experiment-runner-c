#include "labbench/experiment_runner.hpp"

#include "labbench/async_csv_writer.hpp"
#include "labbench/config.hpp"
#include "labbench/config_diff.hpp"
#include "labbench/scpi_client.hpp"
#include "labbench/sqlite_store.hpp"
#include "labbench/util.hpp"

#include <chrono>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <thread>

namespace labbench {
namespace {

std::string command_with_value(const std::string &command, const std::string &value) {
  if (value.empty()) {
    return command;
  }
  return command + " " + value;
}

std::string double_to_string(double value) {
  std::ostringstream out;
  out << std::fixed << std::setprecision(6) << value;
  return out.str();
}

double parse_measurement(const std::string &response) {
  try {
    return std::stod(response);
  } catch (const std::exception &) {
    throw std::runtime_error("measurement response was not numeric: " + response);
  }
}

std::string make_run_id(const ExperimentSpec &spec, const std::string &config_hash) {
  return sanitize_id(spec.name) + "-" + utc_timestamp_compact() + "-" + config_hash.substr(0, 8);
}

} // namespace

ExperimentRunner::ExperimentRunner(RunnerOptions options) : options_(std::move(options)) {}

RunResult ExperimentRunner::run() {
  const auto device_config = load_key_value_file(options_.config_path);
  const auto experiment_file = load_key_value_file(options_.experiment_path);
  const auto experiment = load_experiment_spec(options_.experiment_path);
  const auto config_hash = fnv1a_hex(device_config.sorted_canonical_text());
  const auto started_at = utc_timestamp();
  const auto run_id = make_run_id(experiment, config_hash);
  const auto run_dir = options_.output_root / run_id;

  ensure_directory(options_.output_root);
  ensure_directory(run_dir);
  write_file(run_dir / "device_config.ini", device_config.raw_text);
  write_file(run_dir / "experiment.ini", experiment_file.raw_text);

  SqliteStore store(options_.database_path);
  store.initialize();

  std::string diff_summary;
  if (auto previous = store.latest_run()) {
    const auto previous_config = parse_key_value_text(previous->config_text, previous->run_id);
    diff_summary = diff_configs(previous_config, device_config);
  }
  write_file(run_dir / "config.diff",
             diff_summary.empty() ? "No configuration drift from previous run.\n" : diff_summary);

  store.insert_run(RunRecord{run_id,
                             started_at,
                             experiment.name,
                             config_hash,
                             device_config.raw_text,
                             experiment_file.raw_text,
                             run_dir,
                             diff_summary});

  ScpiClient client(options_.host, options_.port);
  client.connect_to_device();
  const auto idn = client.query("*IDN?");
  std::cout << "Connected to " << idn << '\n';

  for (const auto &[command, value] : device_config.entries) {
    client.send_command(command_with_value(command, value));
  }

  const auto measurement_csv = run_dir / "measurements.csv";
  AsyncCsvWriter writer(measurement_csv,
                        "timestamp_utc,step_index,setpoint,measurement,raw_response");

  std::size_t samples_written = 0;
  for (std::size_t step = 0; step < experiment.sweep_values.size(); ++step) {
    const double setpoint = experiment.sweep_values[step];
    client.send_command(command_with_value(experiment.sweep_command, double_to_string(setpoint)));
    std::this_thread::sleep_for(std::chrono::milliseconds(experiment.settle_ms));

    for (int sample = 0; sample < experiment.samples_per_point; ++sample) {
      const auto raw = client.query(experiment.measure_query);
      const double measurement = parse_measurement(raw);
      writer.write_row(utc_timestamp() + "," + std::to_string(step) + "," +
                       double_to_string(setpoint) + "," + double_to_string(measurement) + "," +
                       csv_escape(raw));
      ++samples_written;
      std::this_thread::sleep_for(std::chrono::milliseconds(experiment.sample_interval_ms));
    }
  }

  writer.close();
  client.close();

  return RunResult{run_id, run_dir, measurement_csv, config_hash, diff_summary, samples_written};
}

} // namespace labbench

