# AI use log (CASA0016, GenAI Category 2: assistive)

<!-- Check every row. Edit the last column in your own words, and add anything missing. Dates are approximate. -->

I used Claude (Anthropic) as an assistant throughout this project. The idea, the concept decisions, the choice of parts, the building, wiring, testing and all the test data are mine. The table shows where AI produced material, and how I used and checked it.

| When (2026) | What I asked for | What the AI produced | How I used and checked it |
|---|---|---|---|
| 6–7 Dec | Test sketches for each part of the first concept, and a repo structure | The bring-up sketches now in `archive/concept-v1/tests/`, the `.gitignore` and a secrets template; README headings | Used to set up the repo. The first concept was later replaced. |
| 8–15 Dec | Enclosure CAD from my sketches and references (Beamlink-style stacked blocks, the *Shift* microphone) | Parametric Python models (`enclosure/cad-source/`) and the STLs, versions v3 to v8; the laser-cut token layout | I chose the form, the size and the references, asked for changes after each version, then printed, cut and assembled the parts. |
| 10–15 Dec | Wiring diagrams for my parts | Breadboard wiring diagrams (`docs/diagrams/whiff_wiring_breadboard.png`) | I wired the device from them and reported problems (for example the INA226's faulty OUT− terminal), which led to changes. |
| 10–21 Dec | Firmware for the behaviour I specified: scent tokens, learning and recognition, fan rules, light bars, the dot display and MQTT | `firmware/whiff/whiff.ino` and `config.example.h` | I uploaded and tested every version on my hardware, reported what failed (display, Wi-Fi/MQTT, missing pages) and checked each fix. I set the scent names and ran all the room tests. |
| 14–16 Dec | Help with the crit slides | Slide layouts and wording, using my photos and my test results | I edited the slides and presented them. |
| 23 Dec | A circuit schematic and a logic flowchart (crit feedback asked for both) | `docs/diagrams/whiff_schematic.*` and `whiff_flowchart.*`, drawn from the firmware and wiring | I checked them against my build. |
| 23 Dec | A review of this repo, and the technical README sections | The parts, pins, libraries, commands, MQTT and troubleshooting tables; the folder layout; this log's first draft | I checked them against my build. The "Why I built it" text and all the test data are mine; the AI drafted the results and limitations wording from my notes, and I checked it. |

The written report is my own work; its GenAI statement summarises this log.
