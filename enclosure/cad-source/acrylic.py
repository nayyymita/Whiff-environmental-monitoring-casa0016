"""
Whiff frosted-acrylic laser files (A4, 1:1, mm).
  RED hairline  = cut
  BLACK fill    = engrave (raster)
Parts: two token cubes (flower, bird) with a D-shaped foot plate holding the magnet,
       two light-bar backing strips and two optional slot fillers.
Dimensions come from whiff_v7.py (seat, token base, light slots).
Run: python3 acrylic.py  -> out_acrylic/Whiff_acrylic_2mm.pdf, ..._3mm.pdf, preview PNGs
"""
import os, math
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.path import Path
from matplotlib.patches import PathPatch
from matplotlib.textpath import TextPath
from matplotlib.font_manager import FontProperties
from shapely.geometry import Point, Polygon, box
from shapely.ops import unary_union
from shapely import affinity

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out_acrylic", "")
FONT_B = FontProperties(fname="/usr/share/fonts/truetype/google-fonts/ofl/firasans/FiraSans-Medium.ttf")
FONT_R = FontProperties(fname="/usr/share/fonts/truetype/google-fonts/ofl/firasans/FiraSans-Regular.ttf")
RED, BLACK = (1, 0, 0), (0, 0, 0)
HAIR = 0.01 / 25.4 * 72          # 0.01 mm in points

# ---- from whiff_v7.py ----
TOKEN_R, TOKEN_FLAT = 20.0, 15.6     # D: circle r 20, flat 15.6 mm in front of the centre (seat 20.4 / 16, minus 0.4 clearance)
MAG_OFF, MAG_HOLE_R = 15.0, 3.2      # magnet 6 x 2 mm, 15 mm left (flower) / right (bird) of the centre
CUBE = 40.0                           # cube outside size; the D foot plate is inscribed in its base
LOWER_SLOT, UPPER_SLOT = 94.0, 106.6  # light-bar slot lengths (3.0 mm wide)

def poly_path(geom):
    """shapely (Multi)Polygon -> matplotlib Path (holes included)"""
    verts, codes = [], []
    polys = getattr(geom, "geoms", [geom])
    for p in polys:
        for ring in [p.exterior] + list(p.interiors):
            c = list(ring.coords)
            verts += c; codes += [Path.MOVETO] + [Path.LINETO] * (len(c) - 2) + [Path.CLOSEPOLY]
    return Path(verts, codes)

def text_poly(s, size, font=FONT_B):
    """text -> shapely geometry (mm), origin at its bounding-box centre"""
    tp = TextPath((0, 0), s, size=size, prop=font)
    polys = [Polygon(p) for p in tp.to_polygons() if len(p) >= 3]
    # even-odd: letters' holes (o, e, a ...) are inner rings
    out = None
    for p in sorted(polys, key=lambda q: -q.area):
        p = p.buffer(0)
        if out is None: out = p
        elif out.contains(p.representative_point()): out = out.difference(p)
        else: out = out.union(p)
    b = out.bounds
    return affinity.translate(out, -(b[0] + b[2]) / 2, -(b[1] + b[3]) / 2)

LOGO_FILE = "/mnt/user-data/uploads/50abc3a3-image.png"     # casalogo_bw.png supplied by Namita (white logo on dark)

def logo_poly(height_mm):
    """trace the white parts of the supplied logo into filled vector shapes, centred, height_mm tall"""
    import numpy as np
    from PIL import Image
    from skimage import measure
    a = np.array(Image.open(LOGO_FILE).convert("L"), dtype=float) / 255.0
    a = a[4:-4, 4:-4]                     # drop the thin light frame at the image edge
    ink = np.pad((a > 0.5).astype(float), 2)
    rings = []
    for c in measure.find_contours(ink, 0.5):
        if len(c) < 8: continue
        poly = Polygon([(x, -y) for y, x in c]).buffer(0).simplify(0.4)
        if poly.area > 4: rings.append(poly)
    out = None
    for p in sorted(rings, key=lambda q: -q.area):
        if out is None: out = p
        elif out.contains(p.representative_point()): out = out.difference(p)
        else: out = out.union(p)
    b = out.bounds; k = height_mm / (b[3] - b[1])
    out = affinity.translate(out, -(b[0] + b[2]) / 2, -(b[1] + b[3]) / 2)
    return affinity.scale(out, k, k, origin=(0, 0))

def flower_icon(s=1.0):
    petals = unary_union([Point(6.4 * math.cos(a), 6.4 * math.sin(a)).buffer(4.4, resolution=48)
                          for a in [math.radians(90 + k * 60) for k in range(6)]])
    g = petals.difference(Point(0, 0).buffer(3.0, resolution=48)).union(Point(0, 0).buffer(1.9, resolution=48))
    return affinity.scale(g, s, s, origin=(0, 0))

def bird_icon(s=1.0):
    body = affinity.scale(Point(0, 0).buffer(1, resolution=64), 8.5, 5.6)
    head = Point(7.0, 4.2).buffer(4.3, resolution=48)
    beak = Polygon([(10.6, 5.6), (15.0, 4.6), (10.8, 3.0)])
    tail = Polygon([(-6.5, 1.5), (-14.5, 5.5), (-12.0, 0.5), (-14.5, -3.0), (-6.0, -2.0)])
    legs = unary_union([box(-1.6, -9.0, -0.6, -4.8), box(1.6, -9.0, 2.6, -4.8)])
    g = unary_union([body, head, beak, tail, legs])
    eye = Point(8.4, 5.4).buffer(0.95, resolution=24)
    wing = affinity.rotate(affinity.scale(Point(0, 0).buffer(1, resolution=48), 5.6, 2.2), -18).buffer(0)
    wing = affinity.translate(wing, -1.2, 0.6)
    wing_cut = wing.difference(affinity.translate(wing, 0.0, -1.1))      # a thin crescent line for the wing
    g = g.difference(eye).difference(wing_cut)
    b = g.bounds
    g = affinity.translate(g, -(b[0] + b[2]) / 2, -(b[1] + b[3]) / 2)
    return affinity.scale(g, s, s, origin=(0, 0))

def d_plate():
    return Point(0, 0).buffer(TOKEN_R, resolution=128).intersection(box(-30, -TOKEN_FLAT, 30, 30))

class Sheet:
    def __init__(self):
        self.cuts, self.engr, self.labels = [], [], []
    def cut(self, geom, x, y):
        self.cuts.append(affinity.translate(geom, x, y))
    def eng(self, geom, x, y):
        self.engr.append(affinity.translate(geom, x, y))
    def label(self, txt, x, y):
        self.labels.append((txt, x, y))
    def draw(self, path_pdf, path_png=None, w=210, h=297):
        for mode in ("pdf", "png"):
            if mode == "png" and not path_png: continue
            fig = plt.figure(figsize=(w / 25.4, h / 25.4))
            ax = fig.add_axes([0, 0, 1, 1]); ax.set_xlim(0, w); ax.set_ylim(0, h); ax.set_aspect("equal"); ax.axis("off")
            for g in self.engr:
                ax.add_patch(PathPatch(poly_path(g), facecolor=BLACK, edgecolor="none", lw=0))
            for g in self.cuts:
                for p in getattr(g, "geoms", [g]):
                    for ring in [p.exterior] + list(p.interiors):
                        xs, ys = ring.xy
                        ax.plot(xs, ys, color=RED, lw=HAIR if mode == "pdf" else 0.6, solid_joinstyle="miter")
            if mode == "png":
                for txt, x, y in self.labels:
                    ax.text(x, y, txt, fontsize=6.5, color=(0.15, 0.35, 0.75), ha="center", va="top")
                fig.savefig(path_png, dpi=200, facecolor="white")
            else:
                fig.savefig(path_pdf, facecolor="white")
            plt.close(fig)

def build(t):
    S = Sheet()
    inner = CUBE - 2 * t                     # front/back: 40 x inner ; left/right: inner x inner
    gap, m = 5.0, 12.0
    y = 297 - m
    logo = logo_poly(inner - 6.0)
    for kind, scent in (("flower", "my perfume"), ("bird", "room spray")):   # kind only decides the magnet side
        # row A: top, bottom, front, back
        y -= CUBE; x = m
        sq = box(0, 0, CUBE, CUBE)
        S.cut(sq, x, y); S.label(f"{scent}: TOP (plain)", x + CUBE / 2, y - 1); x += CUBE + gap
        S.cut(sq, x, y); S.label(f"{scent}: BOTTOM (plain)", x + CUBE / 2, y - 1); x += CUBE + gap
        fr = box(0, 0, CUBE, inner)
        S.cut(fr, x, y)
        S.eng(text_poly("whiff", 9.5), x + CUBE / 2, y + inner / 2 + 3.2)
        S.eng(text_poly("remembers your scent", 2.9, FONT_R), x + CUBE / 2, y + inner / 2 - 6.0)
        S.label(f"{scent}: FRONT", x + CUBE / 2, y - 1); x += CUBE + gap
        S.cut(fr, x, y)
        S.eng(logo, x + CUBE / 2, y + inner / 2)
        S.label(f"{scent}: BACK (logo)", x + CUBE / 2, y - 1)
        # row B: side with 'place me' + name, plain side, D foot plate
        y -= gap + 4 + inner; x = m
        sd = box(0, 0, inner, inner)
        S.cut(sd, x, y)
        S.eng(text_poly("place me", 5.6), x + inner / 2, y + inner / 2 + 3.0)
        S.eng(text_poly(scent, 3.2, FONT_R), x + inner / 2, y + inner / 2 - 4.8)
        S.label(f"{scent}: SIDE", x + inner / 2, y - 1); x += inner + gap
        S.cut(sd, x, y)
        S.label(f"{scent}: SIDE (plain)", x + inner / 2, y - 1); x += inner + gap
        D = d_plate(); sx = -1 if kind == "flower" else 1
        cx, cy = x + TOKEN_R, y + TOKEN_FLAT
        S.cut(D, cx, cy)
        S.cut(Point(sx * MAG_OFF, 0).buffer(MAG_HOLE_R, resolution=64), cx, cy)
        S.eng(text_poly(scent, 3.4), cx, cy + 9.0)
        S.eng(text_poly("this side up", 2.6, FONT_R), cx, cy + 4.0)
        S.eng(text_poly("flat edge = front", 2.6, FONT_R), cx, cy - 11.5)
        S.label(f"{scent}: FOOT (magnet, hidden)", cx, cy - TOKEN_FLAT - 1)
        y -= gap + 4
    # light bars
    y -= 12
    S.cut(box(0, 0, UPPER_SLOT + 6, 12), m, y); S.label("UPPER bar backing 12 x 112.6 (orange)", m + 56, y - 1)
    y -= 12 + gap + 4
    S.cut(box(0, 0, LOWER_SLOT + 6, 12), m, y); S.label("LOWER bar backing 12 x 100 (yellow)", m + 50, y - 1)
    y -= 2.7 + gap + 4
    S.cut(box(0, 0, UPPER_SLOT - 0.6, 2.7), m, y); S.label("optional UPPER slot filler 2.7 x 106", m + 53, y - 1)
    y -= 2.7 + gap + 4
    S.cut(box(0, 0, LOWER_SLOT - 0.5, 2.7), m, y); S.label("optional LOWER slot filler 2.7 x 93.5", m + 47, y - 1)
    assert y > 8, f"layout overflows the page (y={y})"
    os.makedirs(OUT, exist_ok=True)
    S.draw(OUT + f"Whiff_acrylic_{t}mm.pdf", OUT + f"preview_{t}mm.png")
    return y

if __name__ == "__main__":
    for t in (2, 3):
        print(t, "mm -> lowest y", round(build(t), 1))
