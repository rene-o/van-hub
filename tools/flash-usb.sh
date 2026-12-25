#!/bin/bash
# First flash or recovery over USB:  tools/flash-usb.sh supermini|tdisplay /dev/ttyACM0   (macOS: /dev/cu.usbmodem…)
# Board not seen? Hold BOOT while plugging in USB, then release. Settings survive.
set -euo pipefail
cd "$(dirname "$0")/.."; source tools/boards.sh; board_settings "${1:?board: supermini or tdisplay}"
arduino-cli upload -p "${2:?serial port}" --fqbn "$FQBN" --input-dir "$OUT" firmware/van_hub
