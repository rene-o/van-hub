#!/bin/bash
# Update over Wi-Fi:  tools/ota.sh supermini|tdisplay [van-hub.local]   (asks for the admin password; or set HUB_PW)
# Without tools: browser -> http://van-hub.local/update, choose build/<board>/van_hub-<board>.bin
set -euo pipefail
cd "$(dirname "$0")/.."; source tools/boards.sh; board_settings "${1:?board: supermini or tdisplay}"
HOST=${2:-van-hub.local}
[ -n "${HUB_PW:-}" ] || read -rsp "admin password: " HUB_PW
R=$(printf 'user = "admin:%s"\n' "$HUB_PW" | curl -sS -K - -F "fw=@$BIN" -m 240 "http://$HOST/update")
case "$R" in *"Update installed"*) echo "installed, restarting" ;; *) echo "FAILED (wrong password, or see http://$HOST/log)"; exit 1 ;; esac
