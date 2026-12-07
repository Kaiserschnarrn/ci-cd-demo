#!/usr/bin/env bash
#
# Local fallback for the live demo.  Runs the same stages as the pipeline
# without GitHub, so the board still does something if the network or the
# self-hosted runner misbehaves.
#
# Usage:
#   ./scripts/demo_local.sh

set -euo pipefail

cd "$(dirname "$0")/.."

if [ -x ".venv/bin/pio" ]; then
    PIO=".venv/bin/pio"
    PYTHON=".venv/bin/python"
else
    PIO="pio"
    PYTHON="python3"
fi

echo "== 1/4  unit tests on the host =============================="
"$PIO" test -e native

echo
echo "== 2/4  build the Uno firmware =============================="
"$PIO" run -e uno

echo
echo "== 3/4  flash the board ====================================="
"$PIO" run -e uno -t upload

echo
echo "== 4/4  hardware-in-the-loop smoke test ====================="
"$PYTHON" scripts/hil_test.py --timeout 30
