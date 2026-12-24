"""
Whiff — bathroom odour + CO2 purifier enclosure. Parametric CAD v3 (120 mm 12 V fan, grooved shell, front display panel) (all units mm).
    pip install trimesh manifold3d numpy shapely
    python3 whiff_cad.py
Stack, bottom to top (front 134 x ~222 mm, 65 mm deep):
  01 base (55)            MKR WiFi 1010 + stripboard + INA260; OLED window on the LEFT side; 3 status LEDs + button front;
                          removable back plate (DC jack + QR) held by 4 screws.
  02 sensor chamber (35)  CO2 + VOC sensors in their own sealed chamber with side/front vents (room air, no fan draught).
  03 filter + fan (128)   front ribs -> carbon filter drawer (slides out the right side) -> 120 mm 12 V fan -> back exhaust.
  04 cap (4 visible)
Modules stack with a stepped plug: each upper module's 3 mm floor drops into a rebate in the module below.
Fan wires run down a sealed tube in the back-right corner of the sensor chamber.
"""
import os
import math, numpy as np, trimesh
from trimesh.creation import box, cylinder, extrude_polygon
from shapely.geometry import box as sbox, Polygon, Point
from shapely.ops import unary_union

# ---------------- PARAMETERS ----------------
W, D = 134.0, 65.0            # footprint (x = width, y = depth, front face at y = 0) - v2: sized for a 120 mm fan
R = 5.5                       # vertical corner CHAMFER (max ~(W - FAN)/2 - 1.5, or the fan's corners hit the back corners)
GROOVE_W, GROOVE_P, GROOVE_D = 1.2, 2.4, 0.7   # vertical groove texture: width, pitch, depth
SEAM_BAND = 4.0               # smooth band left at the top of each lower module (the joint rim is thin there)
WALL = 2.4
PLUG = 3.0                    # stepped joint height
FLOOR_T = 1.6                 # module floor (printed on the bed, inside the plug ring)
JOINT_CLEAR = 0.2
RIM = 1.4                     # wall left at the top rebate of a lower module
H_BASE, H_CHAMBER, H_TOP, H_CAP = 55.0, 35.0, 128.0, 4.0   # visible heights
# fan (80 x 80 x 25, 5 V; MEASURE yours)
FAN, FAN_T, FAN_HOLE_SP, FAN_SCREW = 120.0, 25.0, 105.0, 4.4   # sourcing map 12 V 120x120x25 (MEASURE hole spacing)
# carbon filter drawer
DRAWER_Y0, DRAWER_Y1 = 17.5, 31.5        # v4: drawer moved back to make room for the sculpted front panel
# v4 sculpted perforated front panel (see front_panel.py)
PANEL_X0 = 7.0                           # panel spans x PANEL_X0 .. W - PANEL_X0 inside the tower
PANEL_Z0 = PLUG + 0.5                    # panel bottom (tower coords)
PANEL_H = 124.0
WIN_INSET = 6.0                          # front window = panel minus this all round
WIN_R = 10.0
PAD_T = 10.0                              # carbon pad thickness
# front panel parts (base)
OLED_WIN = (25.0, 14.0)                   # 0.96" SSD1306 viewing window
OLED_PEG_SP = (23.5, 23.8)                # module mounting-hole spacing (MEASURE)
OLED_X, OLED_Z = 36.0, 32.0               # v3: OLED on the smooth front display panel, left
LED_Z, LED_SLOT = 38.0, (9.0, 3.0)        # pill-shaped LED windows (LED behind, hot-glue diffuser)
PIX = 1000.0 / 144                        # WS2812 strip pitch (144/m)
LED_CX = W - 42.0
LED_X = (LED_CX - 3 * PIX, LED_CX, LED_CX + 3 * PIX)   # a 7-pixel piece of the Skydom strip; light pixels 0, 3 and 6
BTN_X, BTN_Z, BTN_HOLE = W - 42.0, 20.0, 12.4              # 12 mm panel-mount momentary button, SHORT body (<14 mm deep)
# back plate
BACK_OPEN = (24.0, W - 24.0, 13.0, 41.0)      # x0, x1, z0, z1 access opening
BACK_RABBET = (10.0, W - 10.0, 4.0, 50.0)
BACK_T = 1.8
BACK_SCREWS = [(14.5, 8.0), (W - 14.5, 8.0), (14.5, 46.0), (W - 14.5, 46.0)]
DC_JACK_HOLE = 11.2                       # panel-mount 5.5 x 2.1 DC jack, threaded body (MEASURE the thread, usually 11-12 mm)
USE_USBC = False
# stripboard
STRIP = (100.0, 36.0); STRIP_HOLES = (94.0, 30.0); STANDOFF_H = 6.0   # stripboard (MKR + INA260 soldered on)
ENGRAVE = 0.6
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out", "")
# ------------------------------------------

def rr(w, d, c, off=0.0):
    """chamfered-rectangle outline (45-degree vertical corners), offset by off (off<0 shrinks)"""
    p = Polygon([(c, 0), (w - c, 0), (w, c), (w, d - c), (w - c, d), (c, d), (0, d - c), (0, c)])
    return p.buffer(off, join_style=2, mitre_limit=5.0) if off else p

def grooves(z0, z1, faces=("front", "left", "right"), depth=None, width=None, every=1, offset=0):
    """vertical grooves on the flat faces between z0 and z1 (one mesh of disjoint boxes).
    every/offset pick every n-th groove (used for through-slots that sit in the groove valleys)"""
    d = GROOVE_D if depth is None else depth
    w = GROOVE_W if width is None else width
    out = []
    xs = np.arange(R + 2.4, W - R - 2.4 + 1e-6, GROOVE_P)
    ys = np.arange(R + 2.4, D - R - 2.4 + 1e-6, GROOVE_P)
    if "front" in faces:
        out += [blk(w, d + 1, z1 - z0, x - w / 2, -1, z0) for x in xs[offset::every]]
    if "left" in faces:
        out += [blk(d + 1, w, z1 - z0, -1, y - w / 2, z0) for y in ys[offset::every]]
    if "right" in faces:
        out += [blk(d + 1, w, z1 - z0, W - d, y - w / 2, z0) for y in ys[offset::every]]
    return trimesh.util.concatenate(out)

def ext(poly, h, z=0.0):
    m = extrude_polygon(poly, h); m.apply_translation([0, 0, z]); return m

def blk(sx, sy, sz, x, y, z):        # x,y,z = min corner
    m = box(extents=[sx, sy, sz]); m.apply_translation([x + sx / 2, y + sy / 2, z + sz / 2]); return m

def cyl(r, h, x, y, z=0.0, axis="z", n=48):
    m = cylinder(radius=r, height=h, sections=n)
    if axis == "y": m.apply_transform(trimesh.transformations.rotation_matrix(math.pi / 2, [1, 0, 0]))
    if axis == "x": m.apply_transform(trimesh.transformations.rotation_matrix(math.pi / 2, [0, 1, 0]))
    if axis == "z": m.apply_translation([0, 0, h / 2])
    m.apply_translation([x, y, z]); return m

def U(ms): return trimesh.boolean.union(ms, engine="manifold")
def Dif(a, bs): return trimesh.boolean.difference([a] + list(bs), engine="manifold")

O = rr(W, D, R)
INNER = rr(W, D, R, -WALL)
PLUG_P = rr(W, D, R, -(WALL - RIM) - JOINT_CLEAR)   # plug outline (fits the rebate)
REBATE = rr(W, D, R, -(WALL - RIM))

def shell(h, floor_at_bottom=True, plug=False, rebate_top=True):
    """open-top tube; optional bed floor or stepped plug floor; rebate at the top for the next module"""
    parts = []
    z0 = PLUG if plug else 0.0
    tube = Dif(ext(O, h, z0), [ext(INNER, h + 2, z0 - 1)])
    parts.append(tube)
    if plug:
        parts.append(ext(PLUG_P, FLOOR_T, 0.0))                                   # floor on the bed
        parts.append(Dif(ext(PLUG_P, PLUG + 0.5, 0.0), [ext(PLUG_P.buffer(-2.0), PLUG + 2, -1)]))   # plug ring
    elif floor_at_bottom:
        parts.append(ext(INNER.buffer(0.5), WALL, 0.0))
    m = U(parts)
    if rebate_top:
        m = Dif(m, [ext(REBATE, PLUG + 0.3, z0 + h - PLUG)])
    return m

# ================= 01 BASE =================
def base():
    m = shell(H_BASE)
    cuts = []
    # front: OLED window, LED pills, button
    ox, oz = OLED_X, OLED_Z
    cuts.append(blk(OLED_WIN[0], 10, OLED_WIN[1], ox - OLED_WIN[0] / 2, -5, oz - OLED_WIN[1] / 2))
    for x in LED_X:
        cuts.append(_pill(x, LED_Z))
    cuts.append(cyl(BTN_HOLE / 2, 10, BTN_X, 0, BTN_Z, axis="y"))
    cuts.append(grooves(0, H_BASE - SEAM_BAND, faces=("left", "right")))      # front stays smooth = display panel
    # back: rabbet + access opening + screw pilots
    bx0, bx1, bz0, bz1 = BACK_RABBET
    cuts.append(blk(bx1 - bx0, BACK_T + 0.01, bz1 - bz0, bx0, D - BACK_T, bz0))
    ax0, ax1, az0, az1 = BACK_OPEN
    cuts.append(blk(ax1 - ax0, 10, az1 - az0, ax0, D - 6, az0))
    m = Dif(m, cuts)
    adds = []
    for (sx, sz) in BACK_SCREWS:                            # bosses behind the back wall
        b = cyl(3.5, 6, sx, D - BACK_T - 3, sz, axis="y")
        adds.append(b)
    # OLED pegs (heat-stake or glue), stripboard standoffs
    for dx in (-OLED_PEG_SP[0] / 2, OLED_PEG_SP[0] / 2):
        for dz in (-OLED_PEG_SP[1] / 2, OLED_PEG_SP[1] / 2):
            adds.append(cyl(0.9, WALL + 3.5, ox + dx, WALL + 1.7, oz + dz, axis="y"))
    sx0 = (W - STRIP_HOLES[0]) / 2; sy0 = 22.0      # board sits behind the button/OLED, clear of the back bosses
    for i in (0, 1):
        for j in (0, 1):
            adds.append(Dif(cyl(3.0, STANDOFF_H, sx0 + i * STRIP_HOLES[0], sy0 + j * STRIP_HOLES[1], WALL - 0.2),
                            [cyl(1.1, 20, sx0 + i * STRIP_HOLES[0], sy0 + j * STRIP_HOLES[1], 2.0)]))
    m = U([m] + adds)
    pil = [cyl(1.1, 7, sx, D - BACK_T - 2.5, sz, axis="y") for sx, sz in BACK_SCREWS]
    # engrave name on the front, above the OLED
    return Dif(m, pil)

def _pill(x, z):
    w, h = LED_SLOT
    s = sbox(x - w / 2 + h / 2, z - h / 2, x + w / 2 - h / 2, z + h / 2).buffer(h / 2, resolution=12)
    return _xz_prism(s, -5, 10)

def _xz_prism(poly2d_xz, y0, depth):
    """extrude a polygon drawn in (x, z) along +y from y0"""
    if poly2d_xz.geom_type == "MultiPolygon":
        return trimesh.util.concatenate([_xz_prism(g, y0, depth) for g in poly2d_xz.geoms])
    m = extrude_polygon(poly2d_xz, depth)
    m.apply_transform(trimesh.transformations.rotation_matrix(math.pi / 2, [1, 0, 0]))   # (x,a,c)->(x,-c,a)
    m.apply_translation([0, y0 + depth, 0]); return m

def _yz_prism(poly2d_yz, x0, depth):
    """extrude a polygon drawn in (y, z) along +x from x0"""
    m = extrude_polygon(poly2d_yz, depth)                      # coords (y,z) in plane, extrude 'x'
    T = np.array([[0, 0, 1, 0], [1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 0, 1]], float)  # (a,b,c)->(x=c,y=a,z=b)
    m.apply_transform(T); m.apply_translation([x0, 0, 0]); return m

def back_plate():
    bx0, bx1, bz0, bz1 = BACK_RABBET
    w, h = bx1 - bx0 - 0.4, bz1 - bz0 - 0.4
    p = sbox(0, 0, w, h).buffer(-2, resolution=12).buffer(2, resolution=12)
    m = extrude_polygon(p, BACK_T)
    cuts = [cyl(1.7, 5, sx - bx0 - 0.2, sz - bz0 - 0.2, -1) for sx, sz in BACK_SCREWS]
    cuts += [cyl(3.3, 1.2, sx - bx0 - 0.2, sz - bz0 - 0.2, BACK_T - 1.0) for sx, sz in BACK_SCREWS]  # countersink-ish
    jx, jz = w / 2, 0.62 * h
    if USE_USBC:
        cuts.append(blk(12.4, 7.4, 5, jx - 6.2, jz - 3.7, -1))
    else:
        cuts.append(cyl(DC_JACK_HOLE / 2, 5, jx, jz, -1))
    cuts.append(blk(20.5, 20.5, ENGRAVE + 1, jx - 10.25, 6.0, BACK_T - ENGRAVE))   # QR sticker recess
    return Dif(m, cuts)     # printed flat; outside face = top

# ================= 02 SENSOR CHAMBER =================
TUBE = (W - WALL - 15.6, D - WALL - 15.6, 9.6)     # wire tube min corner x, y and outer size (back-right corner)
def chamber():
    h = H_CHAMBER
    m = shell(h, floor_at_bottom=False, plug=True)
    z0 = FLOOR_T                     # floor top
    cuts = []
    # groove texture, and vents = every 2nd groove cut right through (room air in, no fan draught)
    cuts.append(grooves(PLUG, PLUG + h - SEAM_BAND))
    cuts.append(grooves(PLUG + 7, PLUG + h - 9, depth=WALL + 2, every=2, offset=1))
    # cable hole to the base (front-left, seal with hot glue) and wire tube hole (back-right)
    cuts.append(cyl(4.0, 20, 14, 16, -1))
    tx, ty, ts = TUBE
    cuts.append(blk(ts - 3.2, ts - 3.2, 20, tx + 1.6, ty + 1.6, -1))
    m = Dif(m, cuts)
    tube = Dif(blk(ts, ts, PLUG + h - PLUG - z0, tx, ty, z0), [blk(ts - 3.2, ts - 3.2, 100, tx + 1.6, ty + 1.6, -1)])
    # sensor shelf: two rails the breakouts screw/zip-tie to, 8 mm above the floor (air all round)
    rails = [blk(W - 35, 3, 8, 17.5, yy, z0) for yy in (18.0, 38.0)]
    return U([m, tube] + rails)

# ================= 03 FILTER + FAN TOWER =================
def tower():
    h = H_TOP
    m = shell(h, floor_at_bottom=False, plug=True)
    z0 = PLUG                        # drawer/fan level = where the walls start
    top = PLUG + h
    cuts = []
    # groove texture all round; intake = every 2nd front groove cut right through
    cuts.append(grooves(PLUG, top - SEAM_BAND, faces=("left", "right")))
    # v4: front window; the sculpted perforated panel sits right behind it (slid in from the top)
    wx0, wz0 = PANEL_X0 + WIN_INSET, PANEL_Z0 + WIN_INSET
    win = sbox(wx0, wz0, W - wx0, PANEL_Z0 + PANEL_H - WIN_INSET).buffer(-WIN_R).buffer(WIN_R, resolution=16)
    cuts.append(_xz_prism(win, -1, WALL + 2))
    # fan: centre, screws, exhaust grille in the back wall
    fz = z0 + 2 + FAN / 2
    fx = W / 2
    for dx in (-FAN_HOLE_SP / 2, FAN_HOLE_SP / 2):
        for dz in (-FAN_HOLE_SP / 2, FAN_HOLE_SP / 2):
            cuts.append(cyl(FAN_SCREW / 2, 10, fx + dx, D, fz + dz, axis="y"))
    gr = FAN * 0.46
    grille = unary_union([sbox(x - 1.6, fz - gr, x + 1.6, fz + gr) for x in np.arange(fx - gr + 3, fx + gr - 2, 6.4)])
    grille = grille.intersection(Point(fx, fz).buffer(gr, resolution=64)).difference(Point(fx, fz).buffer(FAN * 0.13))
    cuts.append(_xz_prism(grille, D - WALL - 1, WALL + 2))
    # drawer slot in the right wall
    cuts.append(blk(10, DRAWER_Y1 - DRAWER_Y0, top - 4 - z0, W - WALL - 2, DRAWER_Y0, z0))
    # wire hole down to the chamber's tube
    tx, ty, ts = TUBE
    cuts.append(blk(ts - 3.2, ts - 3.2, 20, tx + 1.6, ty + 1.6, -1))
    m = Dif(m, cuts)
    # drawer guides: floor rails + a stop on the left wall
    adds = [blk(W - 2 * WALL, DRAWER_Y1 - DRAWER_Y0, PLUG - FLOOR_T + 0.01, WALL, DRAWER_Y0, FLOOR_T - 0.01),
            blk(W - 2 * WALL, 1.6, 2.0, WALL, DRAWER_Y1, z0),
            blk(2.0, DRAWER_Y1 - DRAWER_Y0, top - 4 - z0, WALL, DRAWER_Y0, z0)]
    # baffle: fan sits flat on the back wall; a shroud wall stops air bypassing round the fan
    sh = rr(W, D, R, -WALL).intersection(sbox(0, DRAWER_Y1 + 6, W, DRAWER_Y1 + 7.6))
    hole = Point(fx, 0).buffer(FAN / 2 - 1)
    baffle = _xz_prism(sbox(WALL, z0, W - WALL, top - PLUG - 0.6).difference(Point(fx, fz).buffer(FAN / 2 - 2, resolution=64)),
                       DRAWER_Y1 + 4, 1.6)
    adds.append(baffle)
    return U([m] + adds)

def front_panel_local():
    import front_panel as fp
    PW = W - 2 * PANEL_X0
    fz = PLUG + 2 + FAN / 2                       # fan centre height in tower coords
    dent = fp.Dent(uc=PW * 0.53, vc=fz - PANEL_Z0 + 3.0, a=44.0, b=41.0)
    m, n = fp.panel(PW, PANEL_H, dent, window=(WIN_INSET + 1.5, WIN_INSET + 1.5, PW - WIN_INSET - 1.5, PANEL_H - WIN_INSET - 1.5))
    return m, n

def drawer():
    """Carbon pad frame. Printed flat (as modelled). Slides in from the right; end plate sits flush."""
    z_in = (PLUG + H_TOP - 4) - PLUG                # slot height
    L = W - (WALL + 2.0) - 0.2 - (WALL + 2.0)       # frame length; + end plate = left stop to outside face
    T = DRAWER_Y1 - DRAWER_Y0 - 0.5
    Hh = z_in - 0.6
    frame = Dif(blk(L, Hh, T, 0, 0, 0), [blk(L - 6, Hh - 6, T + 2, 3, 3, -1)])
    bars = [blk(2.0, Hh, 1.6, x, 0, 0) for x in np.linspace(3 + (L - 6) / 4, 3 + 3 * (L - 6) / 4, 3)]
    bars += [blk(L, 2.0, 1.6, 0, y, 0) for y in (Hh / 3, 2 * Hh / 3)]
    end = blk(WALL + 2.0, Hh, T, L, 0, 0)                     # fills the side slot (end plate)
    m = U([frame, end] + bars)
    notch = cyl(7, T + 2, L + WALL + 2.0 + 3.5, Hh / 2, -1)  # finger pull
    xo = L + WALL + 2.0
    ys = np.arange(R + 2.4, D - R - 2.4 + 1e-6, GROOVE_P) - (DRAWER_Y0 + 0.25)   # line up with the side grooves
    gz = [blk(GROOVE_D + 1, Hh - 8, GROOVE_W, xo - GROOVE_D, 4, y - GROOVE_W / 2) for y in ys if 0.8 < y < T - 0.8]
    return Dif(m, [notch] + gz)

# ================= 04 CAP =================
def cap():
    m = U([ext(O, H_CAP, 0), ext(PLUG_P, PLUG, -PLUG)])
    m = Dif(m, [ext(rr(W, D, R, -(WALL - RIM) - JOINT_CLEAR - 2.0), PLUG + 0.01, -PLUG - 0.01)])   # hollow plug
    ys = np.arange(R + 2.4, D - R - 2.4 + 1e-6, GROOVE_P)
    m = Dif(m, [trimesh.util.concatenate([blk(W - 2 * R - 4, GROOVE_W, GROOVE_D + 1, R + 2, y - GROOVE_W / 2, H_CAP - GROOVE_D) for y in ys])])
    m.apply_translation([0, 0, PLUG]); return m          # printed upside down

# ---------------- build ----------------
if __name__ == "__main__":
    import os; os.makedirs(OUT, exist_ok=True)
    parts = {"01_base": base(), "01b_back_plate": back_plate(), "02_sensor_chamber": chamber(),
             "03_filter_fan_tower": tower(), "03b_filter_drawer": drawer(), "03c_front_panel_SUPPORTS_BUILDPLATE": __import__("front_panel").to_print(front_panel_local()[0]), "04_cap": cap()}
    for k, m in parts.items():
        m.apply_translation(-m.bounds[0]); m.export(OUT + k + ".stl")
        print(f"{k:24s} {np.round(m.extents,1)} mm  vol {m.volume/1000:6.1f} cm3  watertight={m.is_watertight}")
