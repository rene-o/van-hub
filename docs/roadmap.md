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

## 2. Heating (from photos of the panels, 2026-12-25)
- **Air heater: Webasto**, panel with a display, a knob and a green power light, probably a MultiControl. Model not confirmed: photo of
  the heater's type plate needed. If it speaks W-Bus (one diagnosis wire), start receive-only with a K-line transceiver.
- **Boiler: Truma Boiler** (gas, panel with 50 / off / 70 degrees), not Webasto. No data connection known. Never switch it on from the hub.
  Truma's manual (B 10 / B 14) forbids feeding it through a timer or anything that switches its supply regularly: off and on again resets the
  over-temperature lock. It also must not run empty, with the flue cover fitted, or while refuelling, which nobody can check from a distance.
  **Panel plug, measured 2026-12-27 against battery minus** (volts):

  | Wire | Off | 50 | 70 | 70 + red lamp | Meaning |
  |---|---|---|---|---|---|
  | grey | 13.14 | - | 13.04 | 13.13 | 12 V feed from the boiler, always live |
  | yellow | 0.07 | 13.02 | 12.68 | 12.85 | boiler on |
  | green | 0.07 | 10.28 | 12.47 | 12.55 | temperature choice (how it is driven at 50 is not known yet) |
  | brown | 0.07 | 0 | 0 | 12.80 | red fault lamp, driven by the boiler |
  | white | 0.07 | -0.05 | 0.05 | 0 | ground |

  Plan: read yellow (on) and brown (fault) only, with high-value resistor dividers or optocouplers; never feed anything into these wires and do not take
  power from grey (Truma allows no other consumer on that line). No automatic off through the yellow wire either: when the hub loses power or restarts,
  the boiler would light again by itself.
Rule 2 in `CLAUDE.md` applies.

## 3. Hub with a screen
Built (0.2.0) for the LilyGO T-Display S3. Open: a 3D-printed case. LilyGO publishes the board's measurements (STP/DWG) in its T-Display-S3
repository. Plastic only (metal blocks Bluetooth); openings for the glass, both buttons, USB-C and some air. The van in the picture is white:
`VAN_COLOUR` in `assets/make_art.py`.

## 4. Tanks and inverter
Fresh and grey water have KUS gauges: the hub could read the senders later (sender type and wiring to be checked first).
The inverter has an on/off remote panel: make and model unknown.

## 5. Ideas
Low-battery and freezing alerts to the phone; Home Assistant over MQTT if a Raspberry Pi is ever added.
