#!/bin/bash
# Once per computer (Linux/macOS; Windows: use WSL or the Arduino IDE): arduino-cli, ESP32 core, Bluetooth library
set -euo pipefail
cd "$(dirname "$0")/.."; source tools/boards.sh
command -v arduino-cli >/dev/null || { mkdir -p .bin; curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh | BINDIR=$PWD/.bin sh; }
arduino-cli config init 2>/dev/null || true
arduino-cli config add board_manager.additional_urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index
arduino-cli core install esp32:esp32@3.3.11
arduino-cli lib install NimBLE-Arduino@2.3.9
