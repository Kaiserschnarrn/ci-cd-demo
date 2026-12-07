#!/usr/bin/env python3
"""Turn `pio run -t size` output into a GitHub step summary and a budget gate.

PlatformIO prints something like:

    RAM:   [=         ]   9.1% (used 186 bytes from 2048 bytes)
    Flash: [==        ]  18.4% (used 5926 bytes from 32256 bytes)

The gate keeps a firmware from silently eating the last bytes of flash.  On a
real product the budgets come from the product requirements, not from a
generic 85 % rule.
"""

from __future__ import annotations

import argparse
import os
import re
import sys

ANSI = re.compile(r"\x1b\[[0-9;]*m")
RAM_RE = re.compile(
    r"RAM:\s+\[.*?\]\s+([\d.]+)%\s+\(used\s+(\d+)\s+bytes\s+from\s+(\d+)\s+bytes\)"
)
FLASH_RE = re.compile(
    r"Flash:\s+\[.*?\]\s+([\d.]+)%\s+\(used\s+(\d+)\s+bytes\s+from\s+(\d+)\s+bytes\)"
)


def parse(text: str, pattern: re.Pattern[str]) -> tuple[float, int, int]:
    match = pattern.search(text)
    if not match:
        raise ValueError(f"could not find {pattern.pattern!r} in size output")
    return float(match.group(1)), int(match.group(2)), int(match.group(3))


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--input", required=True, help="captured `pio run -t size` output")
    parser.add_argument("--env", default="uno")
    parser.add_argument("--flash-budget", type=float, default=85.0)
    parser.add_argument("--ram-budget", type=float, default=75.0)
    parser.add_argument("--summary", default=os.environ.get("GITHUB_STEP_SUMMARY"))
    args = parser.parse_args()

    with open(args.input, "r", encoding="utf-8", errors="replace") as handle:
        text = ANSI.sub("", handle.read())

    flash_pct, flash_used, flash_total = parse(text, FLASH_RE)
    ram_pct, ram_used, ram_total = parse(text, RAM_RE)

    mermaid = f"""### Firmware size — `{args.env}`

| Region | Used | Available | Utilisation | Budget |
|--------|------|-----------|-------------|--------|
| Flash  | {flash_used:,} B | {flash_total:,} B | {flash_pct:.1f}% | {args.flash_budget:.0f}% |
| RAM    | {ram_used:,} B | {ram_total:,} B | {ram_pct:.1f}% | {args.ram_budget:.0f}% |

"""
    print(mermaid)
    if args.summary:
        with open(args.summary, "a", encoding="utf-8") as handle:
            handle.write(mermaid)

    failed = False
    if flash_pct > args.flash_budget:
        print(f"FAIL: flash {flash_pct:.1f}% exceeds budget {args.flash_budget:.0f}%")
        failed = True
    if ram_pct > args.ram_budget:
        print(f"FAIL: RAM {ram_pct:.1f}% exceeds budget {args.ram_budget:.0f}%")
        failed = True

    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
