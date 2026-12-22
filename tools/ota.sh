#!/bin/bash
# Update over Wi-Fi:  tools/ota.sh van-hub.local   (asks for the admin password; or set HUB_PW)
# Without tools: browser -> http://van-hub.local/update, choose build/van_hub/van_hub.ino.bin
set -euo pipefail
cd "$(dirname "$0")/.."; source tools/boards.sh
HOST=${1:-van-hub.local}
[ -n "${HUB_PW:-}" ] || read -rsp "admin password: " HUB_PW
R=$(printf 'user = "admin:%s"\n' "$HUB_PW" | curl -sS -K - -F "fw=@$BIN" -m 240 "http://$HOST/update")
case "$R" in *"Update installed"*) echo "installed, restarting" ;; *) echo "FAILED (wrong password, or see http://$HOST/log)"; exit 1 ;; esac
