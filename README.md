# Van hub

One small board that brings a campervan's devices together on one page. It only reads; it cannot
change anything on your devices.

| Device | How | Status |
|---|---|---|
| Victron with Bluetooth (SmartSolar, SmartShunt/BMV, Orion, Blue Smart charger, MultiPlus with dongle, Battery Protect…) | listens to "Instant readout" | SmartShunt tested live; the others with published samples |
| Xiaomi thermometers (LYWSD03MMC, original or custom firmware) | listens | tested live with the original firmware |
| Renogy controller, DC-DC charger, battery, inverter (BT-1/BT-2 or built-in Bluetooth) | connects for a few seconds each minute | written from public documentation, **not tested on a real device** |
| Renogy smart shunt | connects | experimental |
| OBD adapter, Webasto heater, screen | | planned, see `docs/roadmap.md` |

## Two boards, one firmware
- **LilyGO T-Display S3 (Touch)**: with a 1.9 inch screen. Firmware file `van_hub-tdisplay.bin`.
- **ESP32-S3 Super Mini**: no screen, everything on the web page. Firmware file `van_hub-supermini.bin`.

**The screen** has five pages: the van, battery, sun and charging, climate, the hub itself.
Buttons: short press = previous / next page; hold one = brightness; hold both = turn the picture by 180 degrees. With the touch version you
can also swipe. After 3 minutes it dims to the battery level; from 23:00 to 07:00 it goes dark after 30 seconds. Any press wakes it.
The clock and time zone come from the phone that opens the web page. Your name for the greeting is under Settings.

## First start
1. Power the board from any USB-C supply.
2. On the phone join the Wi-Fi **VanHub-xxxx** and open **http://192.168.4.1**. Login: `admin`. Both passwords are on the screen (with a QR
   code for the Wi-Fi) until the first network is entered; without a screen they are on your note.
3. **Settings:** your van's Wi-Fi (2.4 GHz) and, if you like, your phone hotspot as backup. Save.
4. Join the van's Wi-Fi again and open **http://van-hub.local**. Without any Wi-Fi the hub keeps its own hotspot and still works.

## Add devices
Close VictronConnect and the Renogy app, open **Devices**, press **Add** next to a device.
- **Victron:** in VictronConnect open the device → ⚙ → ⋮ → *Product info* → turn on *Instant readout via Bluetooth* → *Show* → copy
  the **encryption key**. Each device has its own.
- **Xiaomi:** the *bind key*, from the Mi Home account with a "Xiaomi cloud tokens extractor", or put the open pvvx firmware on the
  sensor, then no key is needed.
- **Renogy:** no key. Choose the right type. Several devices on one BT-2: add it once per device with its Modbus ID.
  While the Renogy app is connected the hub cannot read, and the other way round for a few seconds each minute.

## Google Sheet (optional history)
1. New Google Sheet → Extensions → Apps Script → paste `apps-script/Code.gs` → save.
2. Project settings → Script properties → `TOKEN` = a long random text.
3. Deploy → New deployment → Web app; run as **Me**, access **Anyone** → copy the address ending in `/exec`.
4. Hub → Settings: paste both. Tabs *Power*, *Climate* and *Events* appear with the first data. Without internet the hub keeps rows and sends them later.

## Updates
`http://van-hub.local/update` → choose the file for your board (see above). Devices and settings stay. If new firmware fails in its first minute,
the old one comes back by itself. Lost the password? Connect USB, open a serial monitor (115200) and type `pw`.

## Changing things with Claude
Open this folder in Claude Code; it reads `CLAUDE.md` first. Never put passwords or keys into the repository.

## Credits
Built on [van-logger](https://github.com/rene-o/van-logger) and [sprinter-health](https://github.com/PolishRandom/sprinter-health) (MIT).
Data formats: [victron-ble](https://github.com/keshavdv/victron-ble), [xiaomi-ble](https://github.com/Bluetooth-Devices/xiaomi-ble),
[renogy-bt](https://github.com/cyrils/renogy-bt) (register numbers only, no code copied).
