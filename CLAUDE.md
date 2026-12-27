# Van hub: instructions for Claude (and other coding agents)

One ESP32-S3 in a campervan (Mercedes Sprinter) reads Victron, Renogy and Xiaomi devices over Bluetooth,
shows them on its own web page (`http://van-hub.local`) and can log to a Google Sheet. The owner is not a programmer:
explain in plain words, one step at a time, and say whether something works rather than which commit it is in.

## Files
| File | What |
|---|---|
| `firmware/van_hub/van_hub.ino` | start-up, Wi-Fi, web server, updates |
| `firmware/van_hub/decode.h` | pure decoders (no Arduino code): Victron, Xiaomi/ATC/pvvx/BTHome, Renogy Modbus |
| `firmware/van_hub/ble.h` | scanning, device list (stored on the board), Renogy visits, history rows |
| `firmware/van_hub/web.h`, `console.h` | web pages, USB console |
| `firmware/van_hub/ui.cpp`, `ui.h` | **the screen's pages**: colours at the top, one function per page, no hardware calls |
| `firmware/van_hub/screen.h` | display, buttons, touch of the T-Display S3; which values the pages get |
| `assets/make_art.py` | draws the pictures and makes the fonts and icons (`art.cpp`, `fonts.cpp`, `icons.h` are generated) |
| `sim/` | `sim/run.sh` renders every screen page to `sim/out/sheet.png` |
| `queue.h`, `uploader.h`, `certs.h`, `apps-script/Code.gs` | offline queue → Google Sheet |
| `tests/` | decoder tests on a computer, `tests/run.sh` |
| `docs/roadmap.md` | what is next: OBD, Webasto. Read before starting either |
| `docs/boiler.md` | Truma boiler status display: measurements, wiring plan, limits |

## Boards
`tdisplay` = LilyGO T-Display S3 (screen, 16 MB). `supermini` = ESP32-S3 Super Mini (no screen, 4 MB). Every tool takes the board name first.
The flash layout comes from `firmware/partitions-16mb.csv` or `-4mb.csv`; `build.sh` copies the right one. Never install one board's file on the other.

## Changing the screen
1. Edit `ui.cpp`, run `sim/run.sh`, **look at `sim/out/sheet.png`** and show it to the owner before flashing. The owner is a designer: offer choices, not code.
2. 320 x 170 pixels. Unknown values show as a dash, never as a guess; sample values always carry the SAMPLE mark.
3. On the board: `http://van-hub.local/screen.bmp` is a screenshot. Console: `page 1`..`page 5`, `samples`, `turn`, `snow`.

## Build, flash, check
`tools/setup.sh` once, `tools/build.sh tdisplay`, then `tools/ota.sh tdisplay`, or the browser at `/update`. A slow computer can use Google
Colab instead: `tools/colab_build.py`. USB (`tools/flash-usb.sh`) only for the first flash or recovery. Keep esp32 core **3.3.11** and NimBLE-Arduino **2.3.9**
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
5. **Never change a flash layout for a Wi-Fi update.** Limits: supermini 1,769,472 bytes, tdisplay 3,145,728 bytes (`build.sh` checks).
6. Bump `FW_VERSION` in `base.h` with every change. New decoder → a test with a real or published sample.
7. New firmware runs on trial for 60 s and rolls back by itself if it crashes or restarts in that time
   (`verifyRollbackLater`). After an update wait for "new firmware accepted" in `/log`, then check `/data.json`.
8. Do not flash while driving. Never claim a device type works before it has been seen working on the real device:
   see the table in the README.
