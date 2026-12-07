#!/usr/bin/env python3
"""Hardware-in-the-loop smoke test for the BlinkOps firmware.

The board is expected to be flashed already.  The script talks to the serial
console and verifies the real device, not a mock:

  - the firmware boots and reports a version
  - it answers PING
  - the mode can be changed over the wire and the LED state follows
  - STATUS? returns a machine-readable line

Usage:
    python scripts/hil_test.py                 # auto-detect port
    python scripts/hil_test.py --port /dev/cu.usbmodem1101
    python scripts/hil_test.py --expect-version v1.0.0
"""

from __future__ import annotations

import argparse
import glob
import re
import sys
import time
from typing import Callable

try:
    import serial
    from serial.tools import list_ports
except ImportError:  # pragma: no cover - friendly message for local users
    print("pyserial is missing: python -m pip install -r requirements.txt")
    raise SystemExit(2)


def find_port() -> str:
    explicit = sorted(
        glob.glob("/dev/cu.usbmodem*")
        + glob.glob("/dev/cu.usbserial*")
        + glob.glob("/dev/tty.usbserial*")
        + glob.glob("/dev/ttyACM*")
        + glob.glob("/dev/ttyUSB*")
    )
    if explicit:
        return explicit[0]

    candidates = [
        p.device
        for p in list_ports.comports()
        if (p.vid in (0x2341, 0x2A03, 0x1A86, 0x10C4, 0x0403))
    ]
    if candidates:
        return candidates[0]

    raise SystemExit(
        "No Arduino-like serial port found. Pass --port, e.g. "
        "--port /dev/cu.usbmodem1101"
    )


class Device:
    def __init__(self, port: str, baud: int, timeout_s: float) -> None:
        self.ser = serial.Serial(port, baud, timeout=0.25)
        self.deadline_s = timeout_s
        self.lines: list[str] = []

    def close(self) -> None:
        self.ser.close()

    def send(self, command: str) -> None:
        print(f"  -> {command}")
        self.ser.write((command + "\n").encode("ascii"))
        self.ser.flush()

    def wait_for(self, predicate: Callable[[str], bool], what: str) -> str:
        deadline = time.monotonic() + self.deadline_s
        while time.monotonic() < deadline:
            raw = self.ser.readline()
            if not raw:
                continue
            line = raw.decode("utf-8", errors="replace").strip()
            if not line:
                continue
            self.lines.append(line)
            print(f"  <- {line}")
            if predicate(line):
                return line
        raise AssertionError(
            f"timed out after {self.deadline_s:.0f}s waiting for {what}"
        )

    def command(self, command: str, expected_prefix: str) -> str:
        self.send(command)
        return self.wait_for(
            lambda line: line.startswith(expected_prefix),
            f"response starting with {expected_prefix!r}",
        )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", help="serial port (auto-detected by default)")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--timeout", type=float, default=20.0)
    parser.add_argument("--expect-version", help="fail unless this version boots")
    args = parser.parse_args()

    port = args.port or find_port()
    print(f"HIL test on {port} @ {args.baud} baud")

    device = Device(port, args.baud, args.timeout)
    try:
        # Opening the port resets an Uno.  Wait for the boot banner.
        boot = device.wait_for(lambda line: line.startswith("BOOT "), "boot banner")
        match = re.search(r"version=(\S+)", boot)
        if not match:
            raise AssertionError(f"boot banner has no version: {boot!r}")
        version = match.group(1)
        if args.expect_version and version != args.expect_version:
            raise AssertionError(
                f"expected version {args.expect_version!r}, got {version!r}"
            )
        device.wait_for(lambda line: line == "READY", "READY")

        device.command("PING", "PONG")

        status = device.command("STATUS?", "STATUS ")
        if "mode=BLINK" not in status:
            raise AssertionError(f"expected BLINK after reset: {status!r}")

        device.command("MODE SOLID", "OK mode=SOLID")
        status = device.command("STATUS?", "STATUS ")
        if "mode=SOLID" not in status or "led=1" not in status:
            raise AssertionError(f"SOLID did not drive the LED: {status!r}")

        device.command("MODE OFF", "OK mode=OFF")
        status = device.command("STATUS?", "STATUS ")
        if "mode=OFF" not in status or "led=0" not in status:
            raise AssertionError(f"OFF did not clear the LED: {status!r}")

        device.command("MODE BLINK", "OK mode=BLINK")
        device.command("MODE DISCO", "ERR ")

        print("\nHIL PASS")
        return 0
    except AssertionError as exc:
        print(f"\nHIL FAIL: {exc}")
        print("Last 10 serial lines:")
        for line in device.lines[-10:]:
            print(f"  {line}")
        return 1
    finally:
        device.close()


if __name__ == "__main__":
    sys.exit(main())
