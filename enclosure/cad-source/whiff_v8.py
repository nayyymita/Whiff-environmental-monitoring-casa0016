"""
Whiff v8 - v7 + wire passage between the blocks, shorter carbon drawer, 0.8 mm hall-sensor pockets under the seat, OLED window plug.
Whiff v7 - v6 + dot-matrix display (3x MAX7219 8x8, stacked) behind a dotted upper front. Lower block = v6 (unchanged). Beamlink-inspired: two stacked blocks, each with one big smooth chamfer face on an opposite front corner,
fine vertical ribs everywhere else, and a glowing light bar along each chamfer edge:
    upper block: ORANGE bar = smell (VOC)      lower block: YELLOW bar = CO2
Printed HORIZONTALLY: each block is an open-backed shell printed lying on its front face (ribs on the bed, no supports).
One back plate closes both blocks, ties them together, and carries the fan, DC jack and QR (print it flat, QR side up).

Air path:  lower front ribs (intake, room air) -> CO2 + VOC sensors -> up through a slot -> horizontal carbon pad
           (drawer slides out of the upper block's RIGHT side) -> upper block -> 120 mm fan on the back plate -> out the back.
Electronics: lower block, below an internal shelf (MKR + stripboard + INA260 + buck). OLED + button on the lower chamfer face.

All mm.  x = width (0 left), y = depth (0 front), z = up.  Run:  python3 whiff_v5.py
"""
import os
import math, numpy as np, trimesh
from shapely.geometry import Polygon, box as sbox
from whiff_cad import ext, blk, cyl, U, Dif

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out_v8", "")
# ---------------- PARAMETERS ----------------
W, DSH = 150.0, 72.0          # width; shell depth (the back plate adds BACK_T)   v6: bigger for the breadboard bay
BACK_T = 2.4
H_L, H_U = 110.0, 137.0       # lower / upper block heights (total 247: back plate still fits the 250 mm bed)
C = 38.0                      # chamfer size (the smooth face)
WALL = 2.4
G_W, G_P, G_D = 1.2, 2.4, 0.7 # rib grooves: width, pitch, depth
FAN, FAN_HOLE_SP, FAN_SCREW, FAN_T = 120.0, 105.0, 4.4, 25.0
FAN_ZC = 68.0                 # fan centre height inside the upper block (fan z 8..128)
SHELF_Z = 38.0                # lower block: electronics bay below this shelf (breadboard + MKR need ~24 mm)
SLOT = (C + 6, 6.0, W - 10, 38.0)        # air slot between the blocks (x0, y0, x1, y1), clipped to both shells
DRAWER = dict(y0=WALL + 0.4, y1=41.0, z0=WALL, z1=WALL + 14.0, x0=67.0)      # v8: shorter carbon drawer (starts at x 67, was 40)
WIRE_HOLE = (45.0, 10.0, 63.0, 34.0)   # v8: wire + LED-strip passage in the upper floor, over the left end of the lower block's air slot
POCKET_W, POCKET_L, MEMBRANE = 8.0, 14.0, 0.8   # v8: hall-sensor pockets under the seat; plastic left above them (mm)
LIGHT_W = 3.0                 # light-bar slot width
LIGHT_L0 = W - C - 7 - 3.0     # lower bar: slot start along the front (just left of the chamfer edge)
LIGHT_U0 = 7.0                # upper bar: slot start measured from the chamfer edge
OLED_WIN, BTN_HOLE = (25.0, 14.0), 12.4
JACK_Z = 27.0                 # DC jack height (above the MOSFET board)
OLED_Z = 70.0                 # bottom of the OLED window on the lower chamfer face
# ---- token seat (top of the upper block) ----
SEAT_C = (W - 46.0, 34.0)     # centre (x, y)
SEAT_R, SEAT_DEPTH = 20.4, 3.0   # D-shaped recess the token base sits in
SEAT_FLAT = 16.0              # the D's flat edge, this far in front of the centre
WIN_R = 10.0                  # light window through the top (white disc glued in)
BOSS_T = 4.0                  # extra thickness under the seat
MAG_OFF = 15.0                # token magnet offset: flower = left (-x), bird = right (+x)
REED_L, REED_W, REED_D = 18.0, 3.2, 1.8   # reed channels in the boss underside
TOKEN_T = 3.0                 # token base thickness (sits flush)
# ---- dot-matrix display (upper front) ----
MX_X0, MX_Z0 = 90.0, 22.0     # bottom-left corner of the 32 x 96 matrix area on the upper front (x, z)
MX_W, MX_H, MX_N = 32.0, 96.0, 3  # three 8x8 matrices stacked, 4 mm dot pitch
DOT_P, DOT_HOLE, DOT_DIMPLE, DIMPLE_DEPTH = 4.0, 2.6, 2.4, 1.0
DOT_X_MIN, DOT_Z_MIN, DOT_Z_MAX = 54.0, 6.0, 131.0   # dotted area on the upper front (clear of the orange bar)
MX_POCKET = 0.8               # locating recess for the matrices on the inside face

COL_R, PILOT_R = 3.5, 1.25
ENGRAVE = 0.6
# --------------------------------------------

def lower_poly():   # chamfer at front-RIGHT
    return Polygon([(0, 0), (W - C, 0), (W, C), (W, DSH), (0, DSH)])
def upper_poly():   # chamfer at front-LEFT
    return Polygon([(C, 0), (W, 0), (W, DSH), (0, DSH), (0, C)])

def inner(poly):
    i = poly.buffer(-WALL, join_style=2, mitre_limit=5)
    return i.union(sbox(WALL, DSH - WALL - 2, W - WALL, DSH + 2))       # open back

def face_prism(poly_sz, P0, P1, depth, out=1.0):
    """extrude a shape drawn on a vertical face (s along P0->P1, z up) into the wall, `depth` deep"""
    if poly_sz.geom_type == "MultiPolygon":
        return trimesh.util.concatenate([face_prism(g, P0, P1, depth, out) for g in poly_sz.geoms])
    (x0, y0), (x1, y1) = P0, P1
    L = math.hypot(x1 - x0, y1 - y0); ux, uy = (x1 - x0) / L, (y1 - y0) / L
    nx, ny = uy, -ux                                     # outward normal for a CCW outline
    m = trimesh.creation.extrude_polygon(poly_sz, depth + out)
    M = np.eye(4); M[:3, 0] = [ux, uy, 0]; M[:3, 1] = [0, 0, 1]; M[:3, 2] = [-nx, -ny, 0]
    M[:3, 3] = [x0 + nx * out, y0 + ny * out, 0]
    m.apply_transform(M); m.fix_normals()
    return m

def ribs(P0, P1, z0, z1, margin=4.0, every=1, offset=0, depth=G_D, width=G_W):
    L = math.hypot(P1[0] - P0[0], P1[1] - P0[1])
    ss = np.arange(margin, L - margin + 1e-6, G_P)[offset::every]
    return trimesh.util.concatenate([face_prism(sbox(s - width / 2, z0, s + width / 2, z1), P0, P1, depth) for s in ss])

def text_poly(txt, size):
    from matplotlib.textpath import TextPath
    from matplotlib.font_manager import FontProperties
    tp = TextPath((0, 0), txt, size=size, prop=FontProperties(family="DejaVu Sans", weight="light"))
    polys = [Polygon(p) for p in tp.to_polygons() if len(p) > 2]
    polys.sort(key=lambda p: -p.area)
    out = None
    for p in polys:
        if not p.is_valid: p = p.buffer(0)
        if out is None: out = p
        elif out.contains(p): out = out.difference(p)
        else: out = out.union(p)
    return out

def dot_grid():
    """4 mm dot grid lined up with the LED matrix. Over the LEDs the holes go right through; elsewhere they are
    1 mm deep dimples, so unfiltered air can't sneak in to the fan."""
    xs0 = MX_X0 + DOT_P / 2; zs0 = MX_Z0 + DOT_P / 2
    xs = [x for x in np.arange(xs0 - DOT_P * 40, W, DOT_P) if DOT_X_MIN <= x <= W - 4.5]
    zs = [z for z in np.arange(zs0 - DOT_P * 40, H_U, DOT_P) if DOT_Z_MIN <= z <= DOT_Z_MAX]
    out = []
    for x in xs:
        for z in zs:
            inside = MX_X0 < x < MX_X0 + MX_W and MX_Z0 < z < MX_Z0 + MX_H
            if inside: out.append(cyl(DOT_HOLE / 2, 8, x, 1.0, z, axis="y", n=20))
            else:      out.append(cyl(DOT_DIMPLE / 2, 2 * DIMPLE_DEPTH, x, 0.0, z, axis="y", n=20))
    return out

def seat_poly(off=0.0, local=False):
    """D shape: circle with a flat on the front side. off<0 shrinks (token clearance)."""
    cx, cy = (0.0, 0.0) if local else SEAT_C
    from shapely.geometry import Point
    c = Point(cx, cy).buffer(SEAT_R + off, resolution=96)
    return c.intersection(sbox(cx - 50, cy - SEAT_FLAT - off, cx + 50, cy + 50))

def token_base(kind):
    """kind 'flower' -> magnet on the left, 'bird' -> magnet on the right (as seen from the front)."""
    base = ext(seat_poly(-0.4, local=True), TOKEN_T)
    sx = -1 if kind == "flower" else 1
    return Dif(base, [cyl(3.2, 2.2 + 1, sx * MAG_OFF, 0, -1)])     # 6x2 magnet pocket from underneath (glue it)

def flower_token():
    from trimesh.creation import revolve
    stem = cyl(2.2, 17.0, 0, 0, TOKEN_T - 0.5)
    prof = [(0, 0), (2.2, 0), (6.0, 4.0), (8.5, 9.0), (9.0, 14.0), (8.2, 18.0), (0, 18.0)]
    from shapely.geometry import Polygon as SP
    from shapely.geometry.polygon import orient
    pts = list(orient(SP(prof), 1.0).exterior.coords)[:-1]
    bud = revolve(np.array(pts), sections=96); bud.fix_normals()
    z0 = TOKEN_T + 15.5; bud.apply_translation([0, 0, z0])
    notches = []
    for k in range(3):                                                   # three petal tips
        tri = Polygon([(-3.6, 18.5), (3.6, 18.5), (0, 12.5)])
        m = trimesh.creation.extrude_polygon(tri, 24); m.apply_translation([0, 0, -12])
        M = trimesh.transformations.rotation_matrix(math.pi / 2, [1, 0, 0]); m.apply_transform(M)   # triangle in x-z plane
        m.apply_transform(trimesh.transformations.rotation_matrix(k * 2 * math.pi / 3 + math.pi / 6, [0, 0, 1]))
        m.apply_translation([0, 0, z0]); notches.append(m)
    bud = Dif(bud, notches)
    leaf2d = Polygon([(1.5, 0), (6, 3), (10, 8.5), (9, 10), (5, 7.5), (1.5, 4)])
    leaf = trimesh.creation.extrude_polygon(leaf2d, 1.6)
    leaf.apply_transform(trimesh.transformations.rotation_matrix(math.pi / 2, [1, 0, 0]))
    leaf.apply_translation([0, 0.8, TOKEN_T + 4.0])
    return U([token_base("flower"), stem, bud, leaf])

def bird_token():
    import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    from bird_sleek import bird
    b = bird(scale=1.0, mag_d=0.4, mag_t=0.1); b.apply_scale(1.25)
    b.apply_transform(trimesh.transformations.rotation_matrix(math.pi, [0, 0, 1]))   # beak faces the front (the D's flat)
    c = b.bounds.mean(axis=0); b.apply_translation([-c[0], -c[1], TOKEN_T - 0.4 - b.bounds[0][2]])
    return U([token_base("bird"), b])

def window_disc():
    """white PLA plug for the light window; glue it in flush with the seat floor"""
    return cyl(WIN_R - 0.15, BOSS_T + WALL - SEAT_DEPTH, 0, 0, 0)

def columns(spec, h):
    """back-plate screw columns running front->back; spec = [(x, z, y_start)]"""
    out = []
    for x, z, ys in spec:
        c = cyl(COL_R, DSH - ys, x, ys, z, axis="y")       # cylinder along y, from ys to DSH
        c.apply_translation([0, (DSH - ys) / 2, 0]); out.append(c)
    return out

def pilots(spec):
    return [cyl(PILOT_R, 14, x, DSH - 6, z, axis="y") for x, z, _ in spec]

COL_L = [(6.4, 6.4, 0), (W - 6.4, 6.4, 0), (6.4, H_L - 6.4, 0), (W - 6.4, H_L - 6.4, 0)]
COL_U = [(6.4, 6.4, 0), (W - 6.4, 6.4, 42.5), (6.4, H_U - 6.4, 0), (W - 6.4, H_U - 6.4, 0)]

def slot_poly():
    s = sbox(*SLOT)
    return s.intersection(inner(lower_poly()).buffer(-1.5)).intersection(inner(upper_poly()).buffer(-1.5))

# ================= LOWER BLOCK =================
def lower():
    P = lower_poly()
    body = U([Dif(ext(P, H_L), [ext(inner(P), H_L - 2 * WALL, WALL)])]
             + [ext(inner(P), 2.0, SHELF_Z - 2.0)]                       # electronics shelf
             + columns(COL_L, H_L))
    body = trimesh.boolean.intersection([body, ext(P, H_L)], engine="manifold")
    cuts = [ext(slot_poly(), WALL + 2, H_L - WALL - 1)]                  # air up to the filter
    cuts.append(cyl(6, 4, 12, DSH - 12, SHELF_Z - 3))                     # wire hole in the shelf
    cuts.append(blk(LIGHT_W + 12, 5.0, 4, LIGHT_L0 - 6, WALL - 0.1, SHELF_Z - 3))   # notch so the light strip passes the shelf
    front0, front1 = (0, 0), (W - C, 0)
    cuts.append(ribs(front0, front1, 0, H_L, margin=4, ))                # front ribs
    cuts.append(ribs(front0, front1, SHELF_Z + 8, H_L - 9, margin=5, every=2, offset=1, depth=WALL + 2))  # intake
    cuts.append(ribs((0, DSH), (0, 0), 0, H_L))                           # left side ribs
    # YELLOW light bar: slot just left of the chamfer edge
    cuts.append(face_prism(sbox(LIGHT_L0, 8, LIGHT_L0 + LIGHT_W, H_L - 8), front0, front1, WALL + 2))
    # OLED + button on the smooth chamfer face
    ch0, ch1 = (W - C, 0), (W, C); Lc = math.hypot(C, C)
    cuts.append(face_prism(sbox(Lc / 2 - OLED_WIN[0] / 2, OLED_Z, Lc / 2 + OLED_WIN[0] / 2, OLED_Z + OLED_WIN[1]), ch0, ch1, WALL + 2))
    cuts += pilots(COL_L)
    return Dif(body, cuts)

# ================= UPPER BLOCK =================
def upper():
    P = upper_poly()
    body = U([Dif(ext(P, H_U), [ext(inner(P), H_U - 2 * WALL, WALL)])] + columns(COL_U, H_U))
    d = DRAWER
    body = U([body, blk(2.0, d["y1"] - d["y0"], d["z1"] - d["z0"], d["x0"] - 2.0, d["y0"], d["z0"])])   # drawer stop
    cx, cy = SEAT_C
    boss = blk(2 * (SEAT_R + 4), cy + SEAT_R + 4 - WALL, BOSS_T + 0.5, cx - SEAT_R - 4, WALL - 0.2, H_U - WALL - BOSS_T)
    body = U([body, boss])                                                # thick pad under the seat (ledge off the front wall)
    body = trimesh.boolean.intersection([body, ext(P, H_U)], engine="manifold")
    filt = slot_poly().intersection(sbox(d['x0'] + 3.0, -10, W, DSH))     # air in from below, only under the drawer
    wire = sbox(*WIRE_HOLE).buffer(-3.0).buffer(3.0)                      # rounded wire passage (plug with Blu Tack after wiring)
    cuts = [ext(filt, WALL + 2, -1), ext(wire, WALL + 2, -1)]
    cuts.append(ext(seat_poly(0.0), SEAT_DEPTH + 1, H_U - SEAT_DEPTH))    # D-shaped token seat
    cuts.append(cyl(WIN_R, BOSS_T + WALL + 2, cx, cy, H_U - WALL - BOSS_T - 1))   # light window
    zr = H_U - WALL - BOSS_T                                               # underside of the boss
    top = H_U - SEAT_DEPTH - MEMBRANE                                      # pocket ceiling: MEMBRANE mm below the seat floor
    boss_back = cy + SEAT_R + 4
    for sx in (-1, 1):                                                     # hall-sensor pockets (flower/my perfume left, bird/air freshener right)
        px = cx + sx * MAG_OFF
        cuts.append(blk(POCKET_W, POCKET_L, top - (zr - 1), px - POCKET_W / 2, cy - POCKET_L / 2, zr - 1))
        cuts.append(blk(6.0, boss_back + 1 - (cy + POCKET_L / 2 - 0.5), 2.4 + 1, px - 3.0, cy + POCKET_L / 2 - 0.5, zr - 1))   # lead groove to the back
    cuts.append(blk(WALL + 2, d["y1"] - d["y0"] + 0.6, d["z1"] - d["z0"] + 0.6, W - WALL - 1, d["y0"] - 0.3, d["z0"]))  # drawer slot (right side)
    f0, f1 = (C, 0), (W, 0)
    cuts += dot_grid()                                                    # dotted front: blind dimples + through-holes over the LEDs
    cuts.append(blk(MX_W + 0.6, MX_POCKET + 0.2, MX_H + 0.6, MX_X0 - 0.3, WALL - MX_POCKET, MX_Z0 - 0.3))   # matrix locating recess
    cuts.append(ribs((W, 0), (W, DSH), d["z1"] + 4, H_U))                 # right side ribs (above the drawer)
    # ORANGE light bar: slot just right of the chamfer edge
    cuts.append(face_prism(sbox(LIGHT_U0, DRAWER['z1'] + 4, LIGHT_U0 + LIGHT_W, H_U - 10), f0, f1, WALL + 2))   # starts above the drawer
    # engraved name on the smooth chamfer face, reading upwards
    try:
        tp = text_poly("whiff", 9.0)
        from shapely.affinity import rotate, translate
        tp = rotate(tp, 90, origin=(0, 0))
        b = tp.bounds; Lc = math.hypot(C, C)
        tp = translate(tp, Lc / 2 - (b[0] + b[2]) / 2, H_U * 0.55 - (b[1] + b[3]) / 2)
        cuts.append(face_prism(tp, (0, C), (C, 0), ENGRAVE))
    except Exception as e:
        print("text engraving skipped:", e)
    cuts += pilots(COL_U)
    return Dif(body, cuts)

def drawer():
    """horizontal carbon-pad tray; slides in from the right. Printed as modelled (flat)."""
    d = DRAWER
    L = W - d["x0"] - 0.3; Dd = d["y1"] - d["y0"] - 0.5; Hh = d["z1"] - d["z0"] - 0.5
    frame = Dif(blk(L, Dd, Hh, 0, 0, 0), [blk(L - 6, Dd - 6, Hh + 2, 3, 3, -1)])
    bars = [blk(1.6, Dd, 1.6, x, 0, 0) for x in np.linspace(3 + (L - 6) / 5, 3 + 4 * (L - 6) / 5, 4)]
    endp = blk(WALL, Dd, Hh, L - WALL, 0, 0)
    m = U([frame, endp] + bars)
    # ribs on the end plate, lined up with the side ribs above it
    ys = np.arange(4, DSH - 4 + 1e-6, G_P) - (d["y0"] + 0.25)
    g = [blk(G_D + 1, G_W, Hh - 2, L - G_D, y - G_W / 2, 1) for y in ys if 0.8 < y < Dd - 0.8]
    notch = cyl(5, Hh + 2, L - 6, Dd / 2, -1)
    return Dif(m, g + [notch])

def back_plate():
    """one plate for both blocks; fan, exhaust grille, DC jack, QR. Print flat, outside face (QR recess) up."""
    Ht = H_L + H_U
    lp = lower_poly(); up_ = upper_poly()
    plate = blk(W, Ht, BACK_T, 0, 0, 0)          # local: x = width, y = height (z of product), z = thickness
    cuts = []
    fx, fz = W / 2, H_L + FAN_ZC
    for dx in (-FAN_HOLE_SP / 2, FAN_HOLE_SP / 2):
        for dz in (-FAN_HOLE_SP / 2, FAN_HOLE_SP / 2):
            cuts.append(cyl(FAN_SCREW / 2, 10, fx + dx, fz + dz, -1))
    from shapely.geometry import Point
    from shapely.ops import unary_union
    gr = FAN * 0.46
    grille = unary_union([sbox(x - 1.4, fz - gr, x + 1.4, fz + gr) for x in np.arange(fx - gr + 2.4, fx + gr - 2, G_P * 2)])
    grille = grille.intersection(Point(fx, fz).buffer(gr, resolution=64)).difference(Point(fx, fz).buffer(FAN * 0.13))
    cuts.append(trimesh.util.concatenate([ext(g, 10, -1) for g in getattr(grille, "geoms", [grille])]))
    for x, z, _ in COL_L: cuts.append(cyl(1.7, 10, x, z, -1))
    for x, z, _ in COL_U: cuts.append(cyl(1.7, 10, x, H_L + z, -1))
    cuts.append(cyl(5.6, 10, W - 28, JACK_Z, -1))                     # 5.5x2.1 panel DC jack (MEASURE thread)
    cuts.append(blk(20.5, 20.5, 1.6, 24, 10, BACK_T - 0.6))           # QR sticker recess (outside face = top here)
    cuts.append(ext(sbox(14, 16, 30, 24).buffer(2), 10, -1))           # USB cable slot (MKR programming)
    return Dif(plate, cuts)

def oled_plug():
    """v8: closes the old OLED window in the (already printed) lower block. Push the tongue through from INSIDE,
    glue the flange to the inside face; the tongue's outer face ends flush with the chamfer face. Print flange-down."""
    tw, th = OLED_WIN[0] - 0.3, OLED_WIN[1] - 0.3
    fl = 4.0
    return U([blk(tw + 2 * fl, th + 2 * fl, 1.0, 0, 0, 0), blk(tw, th, WALL, fl, fl, 1.0)])

def diffuser(length):
    """white/natural PLA light-bar diffuser: a tongue that sits in the slot + a flange glued inside"""
    return U([blk(LIGHT_W - 0.3, length - 0.4, WALL, 0, 0, 0), blk(LIGHT_W + 8, length + 6, 0.8, -4, -3, WALL)])

if __name__ == "__main__":
    import os; os.makedirs(OUT, exist_ok=True)
    def on_front(m):        # print orientation: front face down on the bed (open back up)
        p = m.copy(); p.apply_transform(trimesh.transformations.rotation_matrix(math.pi / 2, [1, 0, 0]))
        p.apply_translation(-p.bounds[0]); return p
    parts = {"02_upper_block_FRONT_DOWN_v8": on_front(upper()), "03_carbon_drawer_v8_short": drawer(),
             "04_back_plate_unchanged": back_plate(), "10_oled_window_plug": oled_plug()}
    for k, m in parts.items():
        m2 = m.copy(); m2.apply_translation(-m2.bounds[0]); m2.export(OUT + k + ".stl")
        print(f"{k:30s} {np.round(m2.extents,1)}  vol {m2.volume/1000:6.1f} cm3  watertight={m2.is_watertight}")
