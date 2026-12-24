# Concept v1 (6–7 December 2026): kept for the design history

This folder holds the first version of Whiff, before the final build. It is not the device that was presented at the crit on 16 December 2026. For that, see the [main README](../../README.md).

| | Concept v1 (this folder) | Final Whiff |
|---|---|---|
| Idea | Notice a smell when someone is in the room, then pull the air through a carbon filter | Clear smells and stale air, but **learn the sprays you like** and keep the fan low for them |
| Sensors | SGP30 (smell), SCD30 (CO₂), optional PIR | SGP40 (VOC index), SCD41 (CO₂, temperature, humidity), INA226 (power), two hall sensors (tokens) |
| Fan | 5 V fan, IRLZ44N MOSFET | 12 V 120 mm fan, DollaTek MOSFET board |
| Interaction | Button (tap = clean now, hold = ignore smells for 30 min) | Magnet tokens on a seat teach a scent; recognised automatically afterwards |
| Output | NeoPixels, web dashboard via QR code | 8 × 24 dot-matrix display, two light bars, MQTT |
| Power | USB-C 5 V | One 12 V adapter, step-down to 5 V for the Arduino |

Contents:
- `README_v1.md`: the original README.
- `schematic_v1.png`, `system_v1.jpeg`: the v1 wiring and logic diagrams. **Not** the final wiring.
- `tests/`: bring-up sketches for the v1 parts (SCD30, SGP30, 5 V fan). The final firmware has its own built-in checks instead; see "Check each part" in the main README.
