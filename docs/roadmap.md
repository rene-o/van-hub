# Next steps

## 1. OBD (engine data)
- **Buy a Bluetooth Low Energy adapter.** This board has no classic Bluetooth, so "Bluetooth 3.0" or "Android only" adapters
  cannot work. Avoid Wi-Fi adapters: the board has one Wi-Fi radio and would have to leave the van's network to read the engine.
- **Adapter on hand: AMiO 04732** (ELM327 type). Its manual says Bluetooth 4.0 LE; it shows up as `OBDBLE` (iPhone) or `OBD2`
  (Android, pairing PIN 1234). Not tested yet, neither on the van nor with the hub.
- First check the Sprinter's year and socket: up to 2006 (T1N) may use other protocols or a round 14-pin socket.
- Starting point: the ELM327 code of [sprinter-health](https://github.com/PolishRandom/sprinter-health)
  (`firmware/obd_logger/obd.h`, MIT): keep `elmAllowed()`, the voltage-based probing (does not keep a parked car awake) and
  the minute rows; replace its Wi-Fi link with a NimBLE client. Bench-test with a fake adapter before the van.
- The scan must go on while the adapter is connected; the adapter accepts one client, so provide an off switch for phone apps.

## 2. Webasto heater and boiler
Not started: the exact models and controls are not known yet. Needed: photos of both type plates and of each control panel
(front, back, plug). Depending on that:
- W-Bus (many Air Top / Thermo Top heaters, one diagnosis wire): start receive-only with a K-line transceiver.
- Simple switch input: a relay board such as a Shelly in parallel with the panel, on/off only.
- Newer panels with their own app or bus: check what is documented first.
Rule 2 in `CLAUDE.md` applies.

## 3. Ideas
Low-battery and freezing alerts to the phone; Home Assistant over MQTT if a Raspberry Pi is ever added; water tank levels.
