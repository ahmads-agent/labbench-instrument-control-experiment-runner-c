#!/usr/bin/env python3
"""Build-time smoke test for the C++ runner against the emulator."""

from __future__ import annotations

import argparse
import csv
import shutil
import socket
import sqlite3
import subprocess
import sys
import time
from pathlib import Path


def wait_for_port(host: str, port: int, timeout: float = 5.0) -> None:
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        try:
            with socket.create_connection((host, port), timeout=0.2):
                return
        except OSError:
            time.sleep(0.05)
    raise TimeoutError(f"emulator did not open {host}:{port}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, default=Path("build"))
    parser.add_argument("--port", type=int, default=5525)
    args = parser.parse_args()

    out_dir = Path("runs_smoke")
    db_path = Path("labbench_smoke.sqlite")
    shutil.rmtree(out_dir, ignore_errors=True)
    db_path.unlink(missing_ok=True)

    emulator = subprocess.Popen(
        [str(args.build_dir / "labbench_emulator"), "--port", str(args.port)],
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
    )
    try:
        wait_for_port("127.0.0.1", args.port)
        runner = subprocess.run(
            [
                str(args.build_dir / "labbench_runner"),
                "--port",
                str(args.port),
                "--output-root",
                str(out_dir),
                "--db",
                str(db_path),
            ],
            check=True,
            text=True,
            capture_output=True,
        )
        print(runner.stdout)

        run_dirs = sorted(out_dir.iterdir())
        assert len(run_dirs) == 1, f"expected one run dir, found {run_dirs}"
        rows = list(csv.DictReader((run_dirs[0] / "measurements.csv").open()))
        assert len(rows) == 20, f"expected 20 samples, found {len(rows)}"
        assert (run_dirs[0] / "device_config.ini").exists()
        assert (run_dirs[0] / "config.diff").read_text().startswith("No configuration drift")

        with sqlite3.connect(db_path) as con:
            count = con.execute("SELECT count(*) FROM runs").fetchone()[0]
            assert count == 1, f"expected one SQLite run row, found {count}"

        print("smoke passed")
        return 0
    finally:
        emulator.terminate()
        try:
            emulator.wait(timeout=2)
        except subprocess.TimeoutExpired:
            emulator.kill()


if __name__ == "__main__":
    sys.exit(main())

