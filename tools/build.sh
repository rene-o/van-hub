#!/bin/bash
# tools/build.sh supermini|tdisplay  -> build/<board>/van_hub-<board>.bin (runs the decoder tests first when g++ is available)
set -euo pipefail
cd "$(dirname "$0")/.."; source tools/boards.sh; board_settings "${1:?board: supermini or tdisplay}"
if command -v g++ >/dev/null && [ -z "${SKIP_TESTS:-}" ]; then tests/run.sh; fi
cp "firmware/$PART" firmware/van_hub/partitions.csv   # the build takes the flash layout from here
arduino-cli compile --fqbn "$FQBN" ${EXTRA[@]+"${EXTRA[@]}"} --build-path "$PWD/$OUT/work" --output-dir "$OUT" firmware/van_hub
cp "$OUT/van_hub.ino.bin" "$BIN"
S=$(wc -c < "$BIN")
echo "$BIN: $S of $APP_MAX bytes"
[ "$S" -le "$APP_MAX" ] || { echo "TOO BIG for the app slot: do not flash"; exit 1; }
