#!/bin/bash
# First flash or recovery over USB:  tools/flash-usb.sh /dev/ttyACM0   (macOS: /dev/cu.usbmodem…)
# Board not seen? Hold BOOT while plugging in USB, then release. Settings survive.
set -euo pipefail
cd "$(dirname "$0")/.."; source tools/boards.sh
arduino-cli upload -p "${1:?serial port}" --fqbn "$FQBN" --input-dir build/van_hub firmware/van_hub
