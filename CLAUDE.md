# Van hub: instructions for Claude (and other coding agents)

One ESP32-S3 Super Mini in a campervan (Mercedes Sprinter) reads Victron, Renogy and Xiaomi devices over Bluetooth,
shows them on its own web page (`http://van-hub.local`) and can log to a Google Sheet. The owner is not a programmer:
explain in plain words, one step at a time, and say whether something works rather than which commit it is in.

## Files
| File | What |
|---|---|
| `firmware/van_hub/van_hub.ino` | start-up, Wi-Fi, web server, updates |
| `firmware/van_hub/decode.h` | pure decoders (no Arduino code): Victron, Xiaomi/ATC/pvvx/BTHome, Renogy Modbus |
| `firmware/van_hub/ble.h` | scanning, device list (stored on the board), Renogy visits, history rows |
| `firmware/van_hub/web.h`, `console.h` | pages, USB console |
| `queue.h`, `uploader.h`, `certs.h`, `apps-script/Code.gs` | offline queue → Google Sheet |
| `tests/` | decoder tests on a computer, `tests/run.sh` |
| `docs/roadmap.md` | what is next: OBD, Webasto. Read before starting either |

## Build, flash, check
`tools/setup.sh` once, `tools/build.sh`, then `tools/ota.sh van-hub.local`, or the browser at `/update`. USB
(`tools/flash-usb.sh`) only for the first flash or recovery. Keep esp32 core **3.3.11** and NimBLE-Arduino **2.3.9**
unless there is a reason to change.
Check: `http://van-hub.local/data.json` (values), `/devices.json` (plus everything heard), `/status.json` (memory,
restarts, `new_fw_on_trial`), `/log`. Login `admin`; ask the owner for the password. USB console 115200 baud: `help`.

## Rules
1. **Read only.** Victron and Xiaomi are only listened to. For Renogy only Modbus function 3 (read) exists
   (`renogyRead`). Do not add writes, settings changes or switching without the owner clearly asking, and never as a side effect.
2. **Heaters and anything that burns, heats or switches mains is a separate, reviewed job:** maximum run time, off on
   power loss or restart, the device's own safety chain untouched, and the owner present for the first test.
3. **OBD stays read-only** when it comes: adapter setup commands, Mode 01 and Mode 03 only. Never clear codes.
4. **No secrets in git:** Wi-Fi passwords, Victron/Xiaomi keys, tokens, the admin password, the Apps Script address,
   Bluetooth addresses, VIN, location. All of these live only on the board. The keys are never sent back by the web page; keep it so.
5. **Never change `partitions.csv` for a Wi-Fi update.** `van_hub.ino.bin` must stay under 1,769,472 bytes.
6. Bump `FW_VERSION` in `base.h` with every change. New decoder → a test with a real or published sample.
7. New firmware runs on trial for 60 s and rolls back by itself if it crashes or restarts in that time
   (`verifyRollbackLater`). After an update wait for "new firmware accepted" in `/log`, then check `/data.json`.
8. Do not flash while driving. Never claim a device type works before it has been seen working on the real device:
   see the table in the README.
