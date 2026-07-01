#!/usr/bin/env python3
"""Replay recorded SCPI sessions against the LabBench emulator."""

from __future__ import annotations

import argparse
import json
import socket
import subprocess
import sys
import time
from pathlib import Path
from typing import Any


def wait_for_port(host: str, port: int, timeout: float = 5.0) -> None:
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        try:
            with socket.create_connection((host, port), timeout=0.2):
                return
        except OSError:
            time.sleep(0.05)
    raise TimeoutError(f"emulator did not open {host}:{port}")


class ScpiSession:
    def __init__(self, host: str, port: int) -> None:
        self.sock = socket.create_connection((host, port), timeout=2.0)
        self.file = self.sock.makefile("r", encoding="utf-8", newline="\n")

    def close(self) -> None:
        self.file.close()
        self.sock.close()

    def send(self, command: str) -> None:
        self.sock.sendall((command + "\n").encode("utf-8"))

    def read_line(self) -> str:
        line = self.file.readline()
        if line == "":
            raise RuntimeError("device closed the connection")
        return line.strip()


def validate(frame: dict[str, Any], response: str) -> None:
    if "expect_prefix" in frame and not response.startswith(frame["expect_prefix"]):
        raise AssertionError(f"{response!r} does not start with {frame['expect_prefix']!r}")
    if "expect_contains" in frame and frame["expect_contains"] not in response:
        raise AssertionError(f"{response!r} does not contain {frame['expect_contains']!r}")
    if "expect_float_near" in frame:
        observed = float(response)
        expected = float(frame["expect_float_near"])
        tolerance = float(frame.get("tolerance", 0.001))
        if abs(observed - expected) > tolerance:
            raise AssertionError(
                f"{observed:.6f} was not within {tolerance:.6f} of {expected:.6f}"
            )


def replay(recording: Path, host: str, port: int) -> int:
    session = ScpiSession(host, port)
    checked = 0
    try:
        for line_number, raw_line in enumerate(recording.read_text(encoding="utf-8").splitlines(), 1):
            if not raw_line.strip() or raw_line.strip().startswith("#"):
                continue
            frame = json.loads(raw_line)
            command = frame["send"]
            session.send(command)
            if any(key.startswith("expect_") for key in frame):
                response = session.read_line()
                validate(frame, response)
                checked += 1
                print(f"{line_number:03d} {command:<18} -> {response}")
            else:
                print(f"{line_number:03d} {command}")
    finally:
        session.close()
    return checked


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--recording", type=Path, default=Path("recordings/voltage_sweep.scpi.jsonl"))
    parser.add_argument("--emulator", type=Path, default=Path("build/labbench_emulator"))
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=5025)
    parser.add_argument("--reuse-emulator", action="store_true")
    args = parser.parse_args()

    emulator: subprocess.Popen[str] | None = None
    try:
        if not args.reuse_emulator:
            if not args.emulator.exists():
                raise FileNotFoundError(f"emulator binary not found: {args.emulator}")
            emulator = subprocess.Popen(
                [str(args.emulator), "--port", str(args.port)],
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                text=True,
            )
        wait_for_port(args.host, args.port)
        checked = replay(args.recording, args.host, args.port)
        print(f"replay passed: {checked} checked responses")
        return 0
    finally:
        if emulator is not None:
            emulator.terminate()
            try:
                emulator.wait(timeout=2)
            except subprocess.TimeoutExpired:
                emulator.kill()


if __name__ == "__main__":
    sys.exit(main())

