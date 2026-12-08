#!/usr/bin/env python3
"""Send a MODE command to the board (useful before the live demo).

Putting the LED into a different state first makes the HIL flash visible:
the audience sees OFF/SOLID -> blinking after the job.

Usage:
    python scripts/set_mode.py OFF
    python scripts/set_mode.py SOLID
    python scripts/set_mode.py BLINK
"""

from __future__ import annotations

import argparse
import sys
import time

try:
    import serial
except ImportError:  # pragma: no cover
    print("pyserial is missing: python -m pip install -r requirements.txt")
    raise SystemExit(2)

from hil_test import find_port


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("mode", choices=["BLINK", "SOLID", "OFF"])
    parser.add_argument("--port", help="serial port (auto-detected by default)")
    parser.add_argument("--baud", type=int, default=115200)
    args = parser.parse_args()

    port = args.port or find_port()
    with serial.Serial(port, args.baud, timeout=1.0) as device:
        # Opening the port resets the Uno; wait for the boot banner.
        time.sleep(2.0)
        device.reset_input_buffer()
        device.write(f"MODE {args.mode}\n".encode("ascii"))
        device.flush()
        deadline = time.monotonic() + 3.0
        while time.monotonic() < deadline:
            line = device.readline().decode("utf-8", errors="replace").strip()
            if line:
                print(line)
            if line.startswith("OK mode=") or line.startswith("ERR "):
                return 0 if line.startswith("OK ") else 1
    print(f"no response from {port}", file=sys.stderr)
    return 1


if __name__ == "__main__":
    sys.exit(main())
