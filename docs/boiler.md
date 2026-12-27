# Truma boiler: status display (hand-over, 2026-12-27)

**State:** panel plug measured, pins soldered to the Super Mini. No resistors fitted, nothing connected to the boiler, no software written yet.

## Goal
Show on / off / fault and the running time on the hub's page. **Read only: never switch the boiler.**

## Measured at the panel's plug (volts against battery minus)
| Wire | Off | 50 | 70 | 70 + red lamp | Meaning |
|---|---|---|---|---|---|
| grey | 13.14 | - | 13.04 | 13.13 | 12 V feed from the boiler, always live |
| yellow | 0.07 | 13.02 | 12.68 | 12.85 | boiler on |
| green | 0.07 | 10.28 | 12.47 | 12.55 | follows the temperature choice; how it is driven at 50 is unknown |
| brown | 0.07 | 0 | 0 | 12.80 | red fault lamp |
| white | 0.07 | -0.05 | 0.05 | 0 | ground (continuity test agrees) |

## Wiring (planned, not tested)
- yellow - 100k - **GPIO4**, and GPIO4 - 20k - GND
- brown - 100k - **GPIO5**, and GPIO5 - 20k - GND
- white - GND of the Super Mini
- 13 V becomes about 2.2 V, 15 V about 2.5 V. Never connect yellow, brown, green or grey to a pin directly.
- The resistors sit close to the board; the 100k ends go to the boiler wires. Do not cut the boiler's wires.
- Leave grey and green unconnected. Do not power the board from grey: Truma allows no other consumer on that line.

Order: boiler off, USB unplugged, build the dividers, check with the ohm meter. Before joining white to GND, measure between them with both sides
powered: it must be about 0 V. Before joining GPIO4/5, measure the divider's middle point: at most 2.6 V with the boiler switched on.

## Software (to do)
- Read both pins with the ADC (`analogReadMilliVolts`), not as digital inputs: 2.2 V is not a safe digital "high". Pin voltage x 6 = wire voltage.
- Above 7 V = on, below 4 V = off, in between = keep the last state. Accept a change after 3 seconds.
- States: off, on, fault (yellow and brown on). Not connected and off look the same, so the feature is an option in Settings, off by default.
- Show state and running time on Overview and in `/data.json`; warning after a time she can set (60 minutes to begin with); a history row on every change.
- Optional: `pinMode(..., INPUT)` only. These pins must never be outputs.

## Why there is no switching
It is a gas burner. Truma's manual (B 10 / B 14) forbids supplying it through a timer or a regularly switched circuit, because that can reset the
over-temperature lock. It must not run without water, with the flue cover fitted or while refuelling, which nobody can check from a phone. An automatic
"off" is unsafe as well: when the hub restarts or loses power, the boiler would light again by itself. Never block its air or flue for a test.
