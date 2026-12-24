# WHIFF – bathroom smell & CO₂ monitoring system

*Work in progress – CASA0016, UCL. Final version due January 2027.*

> Archived: the original README of concept v1 (7 December 2026). It does not describe the final Whiff.

A small device for the bathroom countertop that notices when someone is in the room and the air starts to smell, then pulls the air through a carbon filter to trap the smell.

## Why I built it
My shift from India to UK has been very smooth except for the ventilation, and bathroom smell gets trapped in. Hence, I am making this device that will help tackle that problem.

## How it works
Whiff waits quietly. When it knows someone is in the bathroom and the air suddenly smells, it switches on a fan that pulls the smelly air through a carbon filter, which traps the smell. When the air is back to normal, it switches off.

![System diagram](system_v1.jpeg)

Whiff uses CO₂ only to tell that someone is in the room. It does not remove CO₂ or moisture, and it is not a replacement for an extractor fan.

## Hardware
| Part | Like a… | What it does | Source |
|---|---|---|---|
| Smell sensor (SGP30) | Nose | Notices when the air suddenly changes. It can't tell what the smell is, only that there's more of it. | Lab |
| CO₂ sensor (SCD30/40) | A sense of "someone's breathing in here" | People breathe out CO₂, so it rises when someone is in the room. It also reads humidity and temperature for the web page. | [Lab / bought] |
| Arduino MKR WiFi 1010 | Brain | Decides: someone here and a smell spike means clean. | Own |
| Fan + carbon filter | Lungs | The fan pulls air in, and the carbon traps the smelly molecules. | Bought |
| Light (NeoPixels) | Face | Shows what it's doing: waiting, cleaning, or "change my filter". | Lab |
| Button | Signal | Tap = clean now. Hold = ignore smells for 30 minutes (when you're using cleaning spray). | Lab |
| WiFi + QR code | Diary | Sends readings to a web page you open by scanning the code on the back. | Built into the MKR |

### Circuit

| From | To (MKR WiFi 1010) | Notes |
|---|---|---|
| USB-C 5 V | VIN | Also feeds fan +, NeoPixel 5 V, PIR VCC |
| SCD30 VIN / SGP30 VIN | VCC (3.3 V) | MKR pins are not 5 V tolerant |
| SCD30 + SGP30 SDA / SCL | Pin 11 (SDA) / Pin 12 (SCL) | Shared I²C bus (0x61, 0x58) |
| MOSFET gate | D5 via 220 Ω | 10 kΩ gate-to-GND pull-down; drain → fan −; source → GND |
| Fan | 5 V and MOSFET drain | Flyback diode across the fan, stripe to 5 V |
| NeoPixel DIN | D6 via 300 Ω | 470 µF capacitor across the LED 5 V and GND |
| Button | D7 and GND | `INPUT_PULLUP`, debounced in software |
| PIR OUT (optional) | D8 | PIR powered from 5 V |
| All grounds | GND | Common ground |

![Schematic](schematic_v1.png)

## Enclosure
Whiff is a freestanding two-part column, about 100 × 170 × 55 mm, designed for a bathroom counter:

- **Lattice top (sensor pod):** air flows freely to the smell and CO₂ sensors. A sealed wall separates it from the electronics so board heat and fan exhaust don't affect readings.
- **Ribbed body:** holds the fan, carbon filter and electronics. The ribs are the air intake.
- **Light seam** between the two parts shows what Whiff is doing.
- Rubber feet for stability; optional keyhole slot for wall mounting.

**Design influences:** the *Shift* concept microphone by Gray Dawdy (3D-printed lattice head on a solid base) and stacked, ribbed product enclosures such as Beamlink.

**Fabrication:** designed in Fusion 360, printed in PETG. Ribs at least 1.2 mm thick with 2 mm gaps, printed upright. The lattice is printed with the slicer's gyroid infill (0 walls, 0 top/bottom layers, 15–20% infill).

## Software

| Folder | What it contains |
|---|---|
| `firmware/whiff/` | Main sketch: reads the sensors every 2 s, tracks a smell baseline, detects presence from CO₂ (PIR optional), runs the fan at a speed that follows the size of the smell spike, counts fan minutes for filter life, sets the light colour, handles the button, and publishes to MQTT every 10 s |
| `dashboard/` | Web page (GitHub Pages) that subscribes to the MQTT feed and shows live readings. Opened from the QR code on the device |
| `tests/` | Five bring-up sketches that check each component on its own |

### Libraries
| Library | Version |
|---|---|
| Adafruit SCD30 | [x.y.z] |
| Adafruit SGP30 Sensor | [x.y.z] |
| Adafruit NeoPixel | [x.y.z] |
| WiFiNINA | [x.y.z] |
| ArduinoMqttClient | [x.y.z] |

### Data sent to MQTT
One JSON message every 10 s:

```json
{"tvoc": 120, "co2": 640, "rh": 58.2, "temp": 21.4, "fan": 40, "filter": 72, "state": "cleaning"}
```

The public dashboard shows air readings and filter life only, not whether someone is in the room.

## How to rebuild it
1. Wire the parts as in the Circuit table.
2. Install the libraries listed above in the Arduino IDE.
3. Run the sketches in `tests/` in order and check each one passes.
4. Copy `arduino_secrets_TEMPLATE.h` to `arduino_secrets.h` and add your WiFi and MQTT details.
5. Upload `firmware/whiff/`.
6. Print the enclosure from `enclosure/` and assemble.
7. Open the dashboard link, or scan the QR code.

## Results
**Smell-clearing experiment** (to be completed)
- Method: closed bathroom, 5 drops of hand sanitiser on a cotton pad, time until the smell reading returns to within 10% of its starting level.
- Conditions: (1) Whiff off, (2) fan only, no filter, (3) fan + carbon filter. Three runs each.

| Condition | Run 1 (min) | Run 2 (min) | Run 3 (min) | Average |
|---|---|---|---|---|
| Off | | | | |
| Fan only | | | | |
| Fan + carbon | | | | |

**Power** (USB meter, to be completed)

| State | Current (mA) | Power (W) |
|---|---|---|
| Waiting | | |
| Cleaning (full fan) | | |

## Limitations and next steps
- The smell sensor measures *how much* gas, not *which* gas. Cleaning sprays and air fresheners also trigger it; the hold-button pauses smell detection for 30 minutes.
- CO₂ only shows presence slowly, and less clearly with the door open. A PIR sensor reacts faster.
- Whiff recirculates and filters air. It does not remove CO₂ or moisture, and it does not replace an extractor fan.
- Activated carbon fills up over time and works less well in humid air, so the filter-life counter is an estimate.
- A small fan treats a small volume of air.
- Needs WiFi. University eduroam isn't supported, so demos use a phone hotspot.

## AI use
See [AI-USE.md](../../AI-USE.md).

## References
- Sensirion (2017) *SGP30 Datasheet*. Available at: https://www.mouser.com/pdfdocs/SGP_30Datasheet.pdf
- Vent-Axia (n.d.) *Vent-Axia PureAir Sense*. Available at: https://vent-axia.com/range/vent-axia-pureair-sense
- [Sensirion SCD30 datasheet]
- [Gray Dawdy, *Shift* concept microphone]
