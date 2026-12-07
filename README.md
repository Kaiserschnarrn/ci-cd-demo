# BlinkOps — a CI/CD demo for embedded software

A deliberately small Arduino project whose **pipeline** is the actual point.
It accompanies the breakout talk *CI/CD Pipelines in Embedded Software
Systems* and shows what a modern, GitHub Actions based workflow looks like
for firmware.

The application is simple on purpose: an LED, a button and a serial console.
Everything around it is production-shaped:

- platform-independent logic that is unit-tested **on the host**
- a build matrix for two AVR targets
- static analysis as a merge gate
- flash/RAM budgets that fail the build
- versioned, checksummed release artifacts
- an optional **hardware-in-the-loop** test on a self-hosted runner

```
push / PR ──► unit tests ──► build matrix ──► static analysis ──► CI OK
                                 │
                                 ├──► firmware .hex / .elf artifacts
                                 │
tag v* ──────────────────────────┴──► GitHub Release (version + SHA256)
workflow_dispatch ──► HIL test on self-hosted runner with a real Uno
```

## Hardware

| Signal | Pin | Note |
|--------|-----|------|
| LED | D13 | built-in LED, active high |
| Button | D2 | to GND, internal pull-up, active low |
| Serial | USB | 115200 8N1 |

No external parts are required: the built-in LED and a jumper wire from D2 to
GND are enough. (A real button is nicer for the demo.)

## Quick start

```bash
python3 -m venv .venv && source .venv/bin/activate
pip install -r requirements.txt

pio test -e native        # host-side unit tests, < 1 s
pio run -e uno            # firmware for the Uno
pio run -e nano           # same code, second target
pio run -e uno -t upload  # flash a connected board
pio device monitor        # 115200 baud
```

Serial protocol:

```
PING                  -> PONG
STATUS?               -> STATUS mode=BLINK led=1 uptime_ms=1234 version=dev
MODE BLINK|SOLID|OFF  -> OK mode=SOLID
VERSION?              -> VERSION dev
```

The on-board button cycles `BLINK -> SOLID -> OFF -> BLINK`.

## The pipeline

| Job | Runner | What it proves | Typical time |
|-----|--------|----------------|--------------|
| `unit-tests` | GitHub-hosted | Logic is correct without hardware | < 1 min |
| `build` (matrix: uno, nano) | GitHub-hosted | Firmware compiles for every target | 1–2 min |
| `static-analysis` | GitHub-hosted | cppcheck finds no high-severity defects | < 1 min |
| `hardware-test` | **self-hosted** | The real board boots, answers and drives the LED | 1–2 min |
| `release` | GitHub-hosted | Tagged builds are versioned, checksummed and published | 1–2 min |
| `ci-ok` | GitHub-hosted | One required check for branch protection | seconds |

### Why a self-hosted runner?

GitHub-hosted runners are ephemeral VMs without a USB bus. Anything that needs
a real board, programmer, power supply or measurement equipment has to run on a
machine you control. The `hardware-test` job is therefore restricted to a
runner labelled `arduino` and is triggered manually via **Run workflow**.

Set up such a runner:

1. Repository → **Settings → Actions → Runners → New self-hosted runner**.
2. Install it on the machine with the board attached.
3. Add the label `arduino` (and keep `self-hosted`).
4. Make sure the runner user can access the serial port.
5. Run the workflow with **Run HIL test** enabled.

The HIL job flashes the board with `pio run -e uno -t upload` and then runs
`scripts/hil_test.py`. The script auto-detects common Arduino USB serial
ports, waits for the boot banner, exercises the serial protocol and fails the
job on any mismatch. If the board is missing, the job fails — which is the
correct signal, not a reason to make the test optional in the main pipeline.

### Release process

```bash
git tag v1.0.0
git push origin v1.0.0
```

The release job overwrites `src/fw_version.h` with the tag, builds once,
packages `blinkops-v1.0.0.hex` and `.elf`, writes `SHA256SUMS`, and creates a
GitHub Release. The boot banner then reports `version=v1.0.0`, so a device in
the field can be traced back to a tag and commit.

On an Uno "deployment" means flashing over USB; there is no OTA partition.
The same job shape applies to networked targets, where the release artifact is
signed and pushed to a staged rollout instead of being copied to `dist/`.

## Repository layout

```
.
├── .github/workflows/ci.yml   # the pipeline
├── src/
│   ├── blink_core.{h,cpp}     # pure logic, no Arduino headers
│   ├── main.cpp               # hardware + serial adapter
│   └── fw_version.h           # overwritten by the release job
├── test/test_blink_core/      # Unity tests, native env
├── scripts/
│   ├── hil_test.py            # talks to the real board
│   └── size_report.py         # flash/RAM budget gate + step summary
└── platformio.ini
```

The important boundary is `blink_core`: it has no `#include <Arduino.h>`, so
the same code compiles for AVR and for the host. That is what makes fast unit
tests possible without mocking the whole Arduino API.

## Deliberate simplifications

This is teaching material, not a product template. Before using it for real:

- pin GitHub Actions to commit SHAs, not floating tags
- add branch protection and require the `CI OK` check
- sign release artifacts (Sigstore/cosign) and generate an SBOM
- add coverage reporting and a target-side unit test environment
- replace the generic 85 %/75 % budgets with product requirements
- add a hardware fixture with reset/power control for reliable HIL
- add nightly HIL runs to catch bit-rot in the lab, not just on PRs
