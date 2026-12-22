#!/bin/bash
# tools/build.sh  -> build/van_hub/van_hub.ino.bin (runs the decoder tests first when g++ is available)
set -euo pipefail
cd "$(dirname "$0")/.."; source tools/boards.sh
if command -v g++ >/dev/null && [ -z "${SKIP_TESTS:-}" ]; then tests/run.sh; fi
arduino-cli compile --fqbn "$FQBN" --output-dir build/van_hub firmware/van_hub
S=$(wc -c < "$BIN")
echo "$BIN: $S of $APP_MAX bytes"
[ "$S" -le "$APP_MAX" ] || { echo "TOO BIG for the app slot: do not flash"; exit 1; }
