# WHIFF - bathroom smell & CO2 monitoring system


![Hero photo of the finished device](docs/images/hero.jpg)

A small device that can be placed on the countertop in the bathroom, that helps suck the stale air and regulate CO2 level in the bathroom.

## Why I built it
My shift from India to UK has been very smooth except for the ventilation, and bathroom smell gets trapped in. Hence, I am making this device that will help tackle that problem. 

## How it works
Whiff waits quietly. When it knows someone is in the bathroom and the air suddenly smells, it switches on a fan that pulls the smelly air through a carbon filter, which traps the smell. When the air is back to normal, it switches off.

![System diagram](docs/diagrams/system.jpeg)

## Hardware
| Part | Purpose | Source |
|---|---|---|
| Smell sensor (SGP30) | Nose | Notices when the air suddenly changes. It can't tell what the smell is, only that there's more of it. |
| CO₂ sensor (SCD30/40) | A sense of "someone's breathing in here" | People breathe out CO₂, so it rises when someone is in the room. It also reads humidity and temperature for the web page |
| Arduino MKR WiFi 1010 | Brain | Decides: someone here and a smell spike means clean. |
| Fan + carbon filter | Lungs| The fan pulls air in, and the carbon traps the smelly molecules. |
| Light | Face | Shows what it's doing: waiting, cleaning, or "change my filter". |
| Button | Signal | Tap = clean now. Hold = ignore smells for 30 minutes (when you're using cleaning spray). |
| WiFi + QR code | Diary | Sends readings to a web page you open by scanning the code on the back. |



### Circuit
[Schematic image + one line on any tricky part of the wiring.]

![Schematic](docs/diagrams/schematic.png)

## Enclosure
[Design intent, influences you credit, materials, print settings, what you changed between versions.]

## Software
- `firmware/` – [what the main sketch does]
- `dashboard/` – [what the live page shows; link to it]
- `tests/` – bring-up sketches used to check each part on its own

### Libraries
| Library | Version |
|---|---|
| [name] | [x.y.z] |

## How to rebuild it
1. [Step]
2. [Step]

## Results
[Your experiment: method, chart, what the numbers show. Power reading from the USB meter.]

## Limitations and next steps
[Honest weaknesses and what you'd do next.]

## AI use
See [AI-USE.md](AI-USE.md).

## References
[Harvard style.]
