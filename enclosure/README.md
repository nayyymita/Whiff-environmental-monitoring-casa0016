# Whiff enclosure

Two stacked 3D-printed blocks closed by one back plate, and two laser-cut acrylic scent tokens.

![Assembled and exploded views](preview_assembly.png)

![Enclosure parts](preview_v8_parts.png)

## 3D-printed parts (`stl/`)
| File | What it is | Print |
|---|---|---|
| `01_lower_block_FRONT_DOWN.stl` | Lower block: Arduino, breadboard, step-down, MOSFET board, sensors; yellow (CO₂) light bar on its chamfer | Front face on the bed, open back up, no supports |
| `02_upper_block_FRONT_DOWN_v8.stl` | Upper block: dotted front over the 8 × 24 dot-matrix display, orange (smell) light bar, token seat with 0.8 mm hall-sensor pockets, wire passage to the lower block | Front face on the bed, no supports |
| `04_back_plate.stl` | Closes both blocks, holds the 120 mm fan and the 12 V socket | Flat |
| `03_carbon_drawer_v8_short.stl` | Optional carbon-pad drawer | Flat |
| `05_diffuser_lower_YELLOW.stl`, `06_diffuser_upper_ORANGE.stl` | Light-bar diffusers | Flat, white or natural |
| `10_oled_window_plug.stl` | Fills the old OLED window (no OLED is fitted) | Flat; glue in |

PLA was used for the prototype. For a damp bathroom, PETG would last better.

## Laser-cut acrylic (`laser-cut/`)
`Whiff_acrylic_3mm.pdf` and `Whiff_acrylic_2mm.pdf` (use the one that matches your sheet). Each token is a cube of six panels, plus a round foot that hides its magnet. The sheets also hold the light-bar backings and optional slot fillers. Red lines are cuts; the logos and words are engraved.

![Laser-cut layout](laser-cut/preview_3mm.png)

## Regenerating the parts (`cad-source/`)
The parts are parametric Python models. Change a number, run the script, and new files appear in an `out…` folder next to it.

```bash
pip install numpy trimesh shapely manifold3d mapbox-earcut matplotlib
cd enclosure/cad-source
python3 whiff_v8.py     # upper block, back plate, carbon drawer, OLED plug   -> out_v8/
python3 whiff_v7.py     # lower block and diffusers (also an older upper block, superseded by v8) -> out_v7/
python3 acrylic.py      # laser-cut token panels -> out_acrylic/
```

`whiff_cad.py` holds the shared helpers. `bird_sleek.py` is only needed for the 3D-printed bird token in `whiff_v7.py`; the final tokens were laser-cut instead.

## Design influences
The stacked, ribbed blocks with a chamfered light edge follow product enclosures such as Beamlink. The perforated front draws on the *Shift* concept microphone by Gray Dawdy.
