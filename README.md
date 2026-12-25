<p align="center"><img src="docs/images/banner.png" width="100%" alt="Whiff: the bathroom purifier that remembers your scent"></p>

# Whiff: a bathroom air purifier that learns your scents

Whiff runs a fan harder as CO₂ and smells build up, like any smart purifier. But it can also **learn the sprays you like**. Put a token on its seat and spray, and Whiff records how that spray behaves. The next time it sees the same behaviour, it keeps the fan low, so your scent stays in the room.

<p align="center"><a href="docs/media/spray_test.mp4"><img src="docs/images/video_card.png" width="100%" alt="Watch the demo video"></a></p>

**Contents:** [Why I built it](#why-i-built-it) · [What it does](#what-it-does) · [How it works](#how-it-works) · [Hardware](#hardware) · [Circuit](#circuit) · [Enclosure](#enclosure) · [Software](#software) · [How to rebuild it](#how-to-rebuild-it) · [Using Whiff](#using-whiff) · [Data over MQTT](#data-over-mqtt) · [Results](#results) · [Power](#power) · [Limitations and next steps](#limitations-and-next-steps) · [Design history](#design-history) · [AI use](#ai-use) · [References](#references)

| Folder | What it holds |
|---|---|
| [`firmware/whiff/`](firmware/whiff/) | The Arduino sketch (`whiff.ino`) and `config.example.h` |
| [`docs/diagrams/`](docs/diagrams/) | Circuit schematic, logic flowchart, breadboard wiring, display pages |
| [`docs/images/`](docs/images/), [`docs/media/`](docs/media/) | Photos and the spray-test video |
| [`enclosure/`](enclosure/) | STLs to 3D print, laser-cut token files, and the Python CAD source |
| [`archive/concept-v1/`](archive/concept-v1/) | The first concept, kept for the design history |

## Why I built it
My shift from India to UK has been very smooth except for the ventilation, and bathroom smell gets trapped in. Hence, I am making this device that will help tackle that problem.

A purifier that only follows its sensors can't tell a bad smell from a perfume you have just sprayed: both read as "more VOCs", so it blows your scent away too. Whiff tries to tell them apart.

<!-- Add a few lines in your own words: who it is for, and the products you compared it with (see References). -->

## What it does
- **Senses** CO₂, temperature and humidity (SCD41) and a smell index (SGP40, where 100 = this room's normal air).
- **Runs a 12 V fan** faster as the air gets worse: 25% when the air is fine, rising to 100% as smell or CO₂ climbs.
- **Learns a spray.** Put a magnet token on the seat and spray within 2 minutes. The fan stops while Whiff records the spike's *signature*: how fast it rises, how high it peaks, and whether CO₂ and humidity change. The signature is saved to that token in flash memory, so it survives a power cut.
- **Recognises it later**, with no token. A new smell spike is checked for 30 s with the fan paused. If it matches a saved signature, Whiff shows that token's icon and holds the fan at 20% for 2 minutes. An unknown smell is treated as stale air.
- **Shows the air** on an 8 × 24 dot-matrix display (an air picture, CO₂ in ppm, the smell index) and on two light bars (yellow = CO₂, orange = smell, pink = learning or holding your scent).
- **Measures its own power** with an INA226, including the energy saved while it holds your scent.
- **Publishes** everything to MQTT every 10 seconds.

<table>
<tr>
<td align="center"><img src="docs/images/lights_normal.jpg" height="280" alt="Normal: yellow = CO₂, orange = smell"><br><sub>Normal: yellow = CO₂, orange = smell</sub></td>
<td align="center"><img src="docs/images/lights_learning.jpg" height="280" alt="Learning: pink bars and a countdown"><br><sub>Learning: pink bars and a countdown</sub></td>
<td align="center"><img src="docs/images/tokens.jpg" height="280" alt="The two scent tokens: acrylic cubes, magnet in the foot"><br><sub>The two scent tokens: acrylic cubes, magnet in the foot</sub></td>
</tr>
</table>

## How it works
<p align="center"><img src="docs/images/system_card.png" width="100%" alt="Sense, decide, act: sensors, the Arduino, and what it controls"></p>

<p align="center"><img src="docs/diagrams/whiff_flowchart.png" width="70%" alt="Whiff device logic flowchart"><br><sub>Device logic (<a href="docs/diagrams/whiff_flowchart.pdf">PDF</a>)</sub></p>

- **Baseline.** After a 60 s warm-up, Whiff keeps a slowly moving baseline of the smell index (it follows the room over about 2 minutes).
- **Smell jump.** A spike starts when the smell index is at least 15 above baseline *and* has risen at least 12 in the last 10 seconds. Slow drifts are ignored.
- **Signature.** After 30 s, a spike smaller than 30 above baseline is ignored. Otherwise Whiff records four numbers: rise time (seconds to the peak), peak height, ΔCO₂ and Δhumidity. When teaching, each token keeps the average of its last five sprays.
- **Matching.** The new spike is compared with every saved scent. Each difference is divided by a tolerance and the four are added up (below). The nearest scent counts as a match if its distance is below 2.0.
- **Fan.** In normal mode: fan = 25% + 75% × the worse of smell (index 100 → 250) and CO₂ (600 → 1400 ppm). The fan is off while learning, paused while checking a spike, and held at 20% while your scent is recognised.

```
distance = |Δrise| / max(4 s, 50% of the saved rise)
         + |Δpeak| / max(25, 40% of the saved peak)
         + |ΔCO₂|  / 80 ppm
         + |ΔRH|   / 4 %
```

## Hardware
| Qty | Part | Role |
|---|---|---|
| 1 | Arduino MKR WiFi 1010 | Microcontroller, Wi-Fi |
| 1 | Sensirion SCD41 breakout (I²C 0x62) | CO₂, temperature, humidity |
| 1 | Sensirion SGP40 breakout (I²C 0x59) | VOC index ("smell") |
| 1 | INA226 power-monitor module, 10 mΩ (R010) shunt (I²C 0x40) | Measures the whole device's 12 V supply |
| 2 | KY-003 hall-effect sensor modules | Detect which token is on the seat |
| 2 | 6 × 2 mm magnets | One inside each token |
| 1 | 12 V fan, 120 × 120 × 25 mm | Moves the air |
| 1 | DollaTek optocoupled MOSFET driver board (PWM) | Switches the fan's − wire |
| 1 | WS2812B LED strip, 30 LEDs | Two light bars (LEDs 1–12 lower, 19–28 upper) |
| 3 | MAX7219 8 × 8 dot-matrix modules, chained | 8 × 24 dot display |
| 1 | 12 V → 5 V USB step-down converter (Aideepen, 15 W) | Powers the Arduino from the same 12 V plug |
| 1 | 12 V DC adapter and panel socket | Single power input |
| 1 | 220 Ω resistor | In the LED data line |
| — | Breadboard, jumper wires, WAGO lever connector, micro-USB cable | Wiring |
| — | PLA filament; 2 or 3 mm clear acrylic | Enclosure; tokens |

<!-- Optional: add a "Source / price" column with links to where you bought each part. -->

## Circuit
<p align="center"><img src="docs/diagrams/whiff_schematic.png" width="100%" alt="Whiff circuit schematic"><br><sub>Circuit schematic (<a href="docs/diagrams/whiff_schematic.pdf">PDF</a>)</sub></p>

<details>
<summary><b>Breadboard wiring diagram</b> (where each wire goes on the real board)</summary>
<br>
<img src="docs/diagrams/whiff_wiring_breadboard.png" width="100%" alt="Breadboard wiring diagram">
<sub>On my board the INA226's OUT− terminal was faulty, so the wire shown going from OUT− to the MOSFET board's − screw went from INPUT− instead.</sub>
</details>

| MKR WiFi 1010 pin | Connects to | Notes |
|---|---|---|
| D2 | Hall sensor S, left (flower token = "my perfume") | `INPUT_PULLUP`: a magnet pulls it LOW |
| D3 | Hall sensor S, right (bird token = "air freshener") | Same |
| D5 | MOSFET board PWM | Fan speed |
| D7 | 220 Ω → LED strip DIN | The firmware also copies the data to D6 (spare) |
| D8 / D9 / D10 | MAX7219 CS / CLK / DIN | Wires go to module 1's IN side; modules chained OUT → IN |
| D11 (SDA) / D12 (SCL) | SCD41, SGP40, INA226 | One shared I²C bus |
| VCC (3.3 V) | SCD41, SGP40, INA226 VCC, hall sensors + | All sensors run at 3.3 V (MKR pins are not 5 V tolerant) |
| 5V | LED strip 5 V, MAX7219 VCC | Fed from the USB input |
| GND | Everything | One common ground |
| USB socket | Step-down converter's USB output | |

**Power path:** 12 V adapter + → INA226 INPUT+ → shunt → OUT+ → fan red wire, MOSFET board +, step-down input. The fan's black wire goes to the MOSFET board's LOAD/− terminal. All grounds are joined. The step-down's USB output powers the Arduino, and the Arduino's 5V pin powers the LEDs and the display.

## Enclosure
Two stacked, ribbed blocks, inspired by Beamlink-style stacked products. The **upper block** has a perforated front over the dot display, the orange smell bar, and the token seat on top, with the two hall sensors in pockets under the seat. The **lower block** holds the electronics and the yellow CO₂ bar. The 12 V fan and the power socket sit on the back plate. The tokens are laser-cut acrylic cubes.

All print and cut files, print settings and the parametric CAD source are in [`enclosure/`](enclosure/README.md).

## Software
`firmware/whiff/whiff.ino` is a single sketch, organised as a once-a-second loop. The lights refresh 30 times a second and the display twice a second.

**Board:** install *Arduino SAMD Boards (32-bits ARM Cortex-M0+)* in the Arduino IDE Boards Manager, and select *Arduino MKR WiFi 1010*.

**Libraries** (Arduino IDE → Library Manager; accept the dependencies it offers, e.g. Adafruit BusIO):

| Library | Author | Version used |
|---|---|---|
| [WiFiNINA](https://github.com/arduino-libraries/WiFiNINA) | Arduino | 2.1.1 |
| [ArduinoMqttClient](https://github.com/arduino-libraries/ArduinoMqttClient) | Arduino | 0.1.8 |
| [Adafruit NeoPixel](https://github.com/adafruit/Adafruit_NeoPixel) | Adafruit | 1.16.0 |
| [Adafruit GFX Library](https://github.com/adafruit/Adafruit-GFX-Library) | Adafruit | 2.0.1 |
| [Adafruit SSD1306](https://github.com/adafruit/Adafruit_SSD1306) | Adafruit | 2.5.18 (needed to compile; the OLED is optional) |
| [Adafruit SGP40 Sensor](https://github.com/adafruit/Adafruit_SGP40) | Adafruit | 1.1.4 |
| [SparkFun SCD4x Arduino Library](https://github.com/sparkfun/SparkFun_SCD4x_Arduino_Library) | SparkFun | 1.1.2 |
| [INA226](https://github.com/RobTillaart/INA226) | Rob Tillaart | 0.6.6 |
| [FlashStorage](https://github.com/cmaglie/FlashStorage) | cmaglie | 1.0.0 |

<!-- These are the latest releases in December 2026. If your installed versions differ, write yours here. -->

The MAX7219 display needs no library: the sketch drives it directly, with slow signal timing that proved reliable on long jumper wires.

**Main parts of the sketch:**

| Part | What it does |
|---|---|
| Sensor reading | SCD41 every 5 s, SGP40 every second (fed with temperature and humidity for compensation), INA226 power |
| Spike tracker | Baseline, smell-jump test, 30 s measurement, signature |
| Modes | `WARMUP` → `NORMAL` ↔ `TOKEN` (learning) / `RECOGNISED` |
| Fan | PWM on D5 by the rule above; `fan` command to override |
| Lights and display | Two light bars on one strip; three display pages, 3 s each |
| Storage | Scents, LED-bar layout, display orientation and a start counter, in flash (`FlashStorage`) |
| MQTT | JSON every 10 s, and at once when the mode or air state changes |

## How to rebuild it
1. **Print and cut the enclosure** ([`enclosure/`](enclosure/README.md)). Glue a magnet into each token's foot.
2. **Wire it** following the [schematic](docs/diagrams/whiff_schematic.png), the pin table above and the [breadboard diagram](docs/diagrams/whiff_wiring_breadboard.png). Wire with the 12 V adapter unplugged.
3. **Install** the Arduino IDE, the SAMD board package and the libraries listed above.
4. **Make your config file.** In `firmware/whiff/`, copy `config.example.h` to `config.h` and fill in your Wi-Fi network (2.4 GHz; eduroam won't work) and the MQTT broker details. `config.h` is git-ignored, so it never reaches GitHub. To run without Wi-Fi, set `USE_WIFI 0`.
5. **Upload** `firmware/whiff/whiff.ino` over USB from your laptop and open the Serial Monitor at 115200 baud.
6. **Check the start-up** (next section), then plug in the 12 V adapter and connect the step-down's USB output to the Arduino.

### What you should see at power-up
1. Both light bars flash briefly, showing which LEDs belong to which bar.
2. A test pattern on the display: the top row, the left column and one dot in the bottom-right corner.
3. The Serial Monitor lists the I²C devices: `0x40` (INA226), `0x59` (SGP40), `0x62` (SCD41). `0x60` and `0x6B` are chips on the MKR board itself.
4. The fan stops, then runs at full for a moment. The Serial Monitor prints the idle power and what the fan adds.
5. **Warm-up (60 s):** fan at 25%, a blue dot running along the bars. Then Whiff starts normal operation.

### Check each part
| Type | It checks |
|---|---|
| `sensors` | Each sensor answers *and* gives a plausible reading |
| `test` | The dot display and every LED |
| `hall` | Prints a message when a token is placed or lifted |
| `fan 50` (then `fan auto`) | The fan and MOSFET board at a fixed speed |
| `power` | Live voltage, current and power from the INA226 |

## Using Whiff
**Teaching a scent**

1. Wait for warm-up to finish.
2. Put a token on the seat and keep it there. After 1 s the bars breathe pink, the fan stops and the display shows the token's icon with a 2:00 countdown.
3. Spray once, near the device. After 30 s, Whiff saves the signature if the smell rose at least 30 above baseline.
4. When the 2 minutes end, Whiff holds the fan low for your scent. If nothing was learned, the Serial Monitor prints "No spray seen" and Whiff goes back to normal.
5. Teach the same token two or three times: it keeps the average of the last five sprays.

**Afterwards**, just spray. Whiff pauses the fan for 30 s (the smell page blinks and a `?` appears), then either recognises your scent (pink bars, token icon) or treats the smell as stale air and speeds the fan up.

Learned scents survive a power cut. Type `forget` to clear them. Uploading new firmware also clears them.

<table>
<tr>
<td align="center"><img src="docs/images/spraying.jpg" height="300" alt="Spraying near Whiff"><br><sub>Spraying near Whiff</sub></td>
<td align="center"><img src="docs/images/display_co2.jpg" height="300" alt="CO₂ page"><br><sub>CO₂ page</sub></td>
<td align="center"><img src="docs/images/display_smell.jpg" height="300" alt="Smell page (SM)"><br><sub>Smell page (SM)</sub></td>
<td align="center"><img src="docs/images/display_learning.jpg" height="300" alt="Learning: icon and countdown"><br><sub>Learning: icon and countdown</sub></td>
</tr>
</table>

<p align="center"><img src="docs/diagrams/whiff_display_pages.png" width="60%" alt="What each display page shows"></p>

### Serial commands (115200 baud)
| Command | What it does |
|---|---|
| `help` | Lists the commands |
| `status` | Mode, readings, saved scents |
| `sensors` | Checks each sensor and its reading |
| `scan` | Lists the I²C addresses that answer |
| `test` | Dot display and LED test |
| `hall` | Token messages on/off |
| `power` | Power readings on/off |
| `plot` | Values for the Arduino Serial Plotter |
| `log` | Tab-separated log lines (paste into a spreadsheet) |
| `run <name>`, `mark <text>` | Label a test run / add a note to the log |
| `fan 0..100`, `fan auto` | Force the fan speed / return to automatic |
| `forget` | Delete all learned scents |
| `led <n>` | Light one LED, to find its number |
| `bars a b c d` | Set which LEDs form the lower and upper bars (saved) |
| `flip`, `flip lower`, `flip upper` | Turn the display upside down / reverse a bar (saved) |

### Troubleshooting
| Problem | Fix |
|---|---|
| A sensor shows `MISSING` | Check SDA/SCL and 3.3 V; type `scan` |
| Wi-Fi won't connect | Use a 2.4 GHz network or the lab IoT network, not eduroam |
| MQTT won't connect | Check the port (1884 worked on the CASA broker; try 1883) and the login |
| Display is upside down, or bars run the wrong way | `flip`, `flip lower`, `flip upper` |
| A hall sensor flickers at 3.3 V | Power its + from 5 V with a 10 kΩ resistor from S to GND, checking S stays under 3.3 V |
| INA226 reads nothing on its OUT− terminal | On my board OUT− was faulty; all grounds go to INPUT− instead |
| Whiff runs but forgot its scents | You uploaded new firmware; teach them again |

## Data over MQTT
Whiff publishes a retained JSON message to `student/CASA0016/whiff/state` on `mqtt.cetools.org` every 10 seconds, and at once when its mode or air state changes. You can watch it in [MQTT Explorer](https://mqtt-explorer.com/): connect to the broker and open `student/CASA0016/whiff`.

Example message (illustrative values):
```json
{"co2":812,"temp":21.4,"rh":48.2,"smell":104,"fan":31,"power_w":1.60,"power_src":"measured",
 "used_wh":2.415,"saved_wh":0.120,"mode":"normal","air":"fresh","scent":"none","token":"none",
 "starts":14,"uptime_min":95}
```

| Field | Meaning |
|---|---|
| `co2`, `temp`, `rh` | CO₂ (ppm), temperature (°C), relative humidity (%) |
| `smell` | SGP40 VOC index (100 = this room's normal air) |
| `fan` | Fan speed (%) |
| `power_w`, `power_src` | Whole-device power (W); `measured` with the INA226, `estimated` without it |
| `used_wh`, `saved_wh` | Energy used since start-up; energy saved while holding a recognised scent |
| `mode` | `warmup`, `normal`, `token` (learning) or `recognised` |
| `air` | `fresh`, `stale`, `smelly`, `checking`, or `your scent` |
| `scent`, `token` | The recognised scent's name; the token on the seat |
| `starts`, `uptime_min` | How many times Whiff has started; minutes since this start |

<!-- Add a cropped MQTT Explorer screenshot here (make sure no password is visible). -->

## Results
I tested Whiff in our dining room and by a first-floor balcony door, in December 2026.

| Test | What happened |
|---|---|
| Teaching the air freshener (twice) | The smell peaked +74 and +37 above normal air, after 23 s and 12 s: how hard you spray changes the signature |
| Another spray | The smell index rose from 127 to 415 in about 36 s |
| Dining room, CO₂ | About 1,100–1,200 ppm with two people; up to 1,453 ppm with three |
| Dining room, smell | Over 100 when spraying body mist or opening a diffuser; otherwise below about 60 |
| Recognising my scent | Recognised 3 times out of 4. The miss: I had to spray more before it saw the spike |
| After a restart | It still recognised my scent, because signatures are kept in flash |
| Balcony door, outside air | CO₂ 600–750 ppm; smell index 60–80 |
| A friend smoking nearby | CO₂ rose to about 850 ppm; the smell index barely moved (the SGP40 can't see smoke particles) |

<table>
<tr>
<td align="center"><img src="docs/images/test_dining_room.jpg" height="260" alt="Dining room: CO₂"><br><sub>Dining room: CO₂</sub></td>
<td align="center"><img src="docs/images/test_dining_recognised.jpg" height="260" alt="Dining room: scent recognised"><br><sub>Dining room: scent recognised</sub></td>
<td align="center"><img src="docs/images/test_balcony.jpg" height="260" alt="Balcony door"><br><sub>Balcony door</sub></td>
<td align="center"><img src="docs/images/test_balcony_wide.jpg" height="260" alt="Balcony door, wider view"><br><sub>Balcony door, wider view</sub></td>
</tr>
</table>

## Power
The INA226 measures the whole device on the 12 V side: Arduino, sensors, lights, display and fan. At every start-up, Whiff prints its idle power and the extra power of the fan at full speed. The `power` command prints live readings.

| State | Current (mA, at 12 V) | Power (W) |
|---|---|---|
| Idle (fan off, lights on) | *to be measured* | |
| Normal, fan at 25% | *to be measured* | |
| Fan at 100% | *to be measured* | |

<!-- Battery estimate: hours ≈ battery capacity (Wh) ÷ average power (W). For example, a 12 V, 2 Ah pack holds 24 Wh. Use your measured average. -->

## Limitations and next steps
- **What the SGP40 measures.** It reports how a mixture of gases changes, not which gas it is. Whiff recognises a spray only by four features of its spike, and was tested with two scents.
- **Spray strength matters.** One spray peaked twice as high as another, and one miss needed a second spray. More teaching samples, or a wider tolerance, would help.
- **Demo timings.** The holds are 2 minutes for the demo; a real bathroom would need about 15 minutes.
- **No particles.** Smoke barely registers. A PM2.5 sensor would cover it.
- **Not an extractor fan.** Whiff moves and filters air but doesn't remove moisture, so mould still needs a window or an extractor.
- **The build is still a prototype.** It is wired on a breadboard with jumper wires. Next: soldered perfboard or a PCB, with connectors.
- **The display.** Stood upright, the 8 × 24 display splits numbers over lines. Turned to 24 × 8, it could show a whole number on one line.
- **The power sensor.** The INA226 is there to measure the energy used and saved. Without it the firmware still works, and estimates power from the fan's rating.
- **Wi-Fi.** MQTT needs a 2.4 GHz network (no eduroam). Whiff works without Wi-Fi.
- **Still to do:** a test in a real bathroom, more tokens, and a longer hold.

## Design history
Whiff started on 6 December as a different device: an SGP30 and SCD30 box with a carbon filter, a button and a QR-code dashboard. Over the following week it became the token-learning purifier above. The first concept is kept in [`archive/concept-v1/`](archive/concept-v1/README.md).

<!-- Add a sentence or two in your own words on why you changed direction, and what changed after the final crit feedback. -->

## AI use
This project used generative AI in an assistive role (UCL Category 2). What it helped with, and how I checked it, is logged in [AI-USE.md](AI-USE.md).

## References
Arduino (n.d.) *MKR WiFi 1010*. Available at: https://docs.arduino.cc/hardware/mkr-wifi-1010/ (Accessed: 23 December 2026).

Analog Devices (n.d.) *MAX7219: serially interfaced, 8-digit, LED display drivers*. Available at: https://www.analog.com/en/products/max7219.html (Accessed: 23 December 2026).

Sensirion (n.d.) *SCD41: NDIR CO₂ sensor*. Available at: https://sensirion.com/products/catalog/SCD41 (Accessed: 23 December 2026).

Sensirion (n.d.) *SGP40: VOC sensor for indoor air quality*. Available at: https://sensirion.com/products/catalog/SGP40 (Accessed: 23 December 2026).

Texas Instruments (n.d.) *INA226: 36 V, 16-bit, ultra-precise I²C output current/voltage/power monitor with alert*. Available at: https://www.ti.com/product/INA226 (Accessed: 23 December 2026).

Vent-Axia (n.d.) *Vent-Axia PureAir Sense*. Available at: https://vent-axia.com/range/vent-axia-pureair-sense (Accessed: 23 December 2026).

Software libraries are listed, with links, under [Software](#software).
