# LabBench: Instrument Control & Experiment Runner

LabBench is a small Linux-oriented instrumentation project that drives lab devices over a text-based SCPI-style TCP protocol. It includes a C++ experiment runner, a C++ device emulator, SQLite run metadata, asynchronous CSV measurement streaming, config snapshots, automatic config drift diffs, and a Python replay harness for recorded SCPI sessions.

## What It Demonstrates

- C++20 control service that connects to instruments over TCP and issues SCPI-style commands.
- Parameterized experiment sequencing from simple `ini` recipes.
- Non-blocking measurement persistence through a background CSV writer.
- SQLite metadata tracking for run IDs, timestamps, experiment recipes, exact device config text, config hashes, and run-to-run drift summaries.
- Custom emulator for local validation without physical lab hardware.
- Python harness that replays recorded SCPI sessions against the emulator and checks expected responses.

## Build

```bash
cmake -S . -B build
cmake --build build
```

Dependencies:

- C++20 compiler
- CMake 3.20+
- SQLite development library
- Python 3.10+ for replay/smoke scripts

## Replay A Recorded SCPI Session

```bash
python3 scripts/replay_harness.py \
  --emulator build/labbench_emulator \
  --recording recordings/voltage_sweep.scpi.jsonl
```

The harness starts the emulator, replays each command in the JSONL recording, and validates prefixes, substrings, and numeric tolerances for query responses.

## Run A Demo Experiment

Terminal 1:

```bash
./build/labbench_emulator --port 5025
```

Terminal 2:

```bash
./build/labbench_runner \
  --host 127.0.0.1 \
  --port 5025 \
  --config configs/device.ini \
  --experiment experiments/voltage_sweep.ini \
  --output-root runs \
  --db labbench.sqlite
```

Each run creates:

- `runs/<run_id>/measurements.csv`
- `runs/<run_id>/device_config.ini`
- `runs/<run_id>/experiment.ini`
- `runs/<run_id>/config.diff`
- a row in `labbench.sqlite`

## Smoke Test

```bash
python3 tests/smoke_runner.py --build-dir build
```

## Example Resume Bullet

Built a C++ control service that drives instruments over a text-based SCPI-style TCP protocol, validated against a custom device emulator, sequencing parameterized experiments and streaming time-series measurements to disk without blocking on I/O. Versioned the exact device configuration used for each run, auto-diffed configurations across runs to surface unintended parameter drift, and wrote a Python harness that replays recorded SCPI sessions for regression testing.

