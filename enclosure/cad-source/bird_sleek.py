"""Sleek minimalist bird token (smooth blended body/head/tail/beak), flat belly with a 6x2 mm magnet pocket.
Built as a smooth signed-distance shape + marching cubes. All mm. y = forward (beak), z = up."""
import numpy as np, trimesh, math
from skimage import measure

def ell(P, c, r, pitch=0.0):
    q = P - np.array(c)
    if pitch:
        a = math.radians(pitch); y, z = q[..., 1], q[..., 2]
        q = np.stack([q[..., 0], y * math.cos(a) + z * math.sin(a), -y * math.sin(a) + z * math.cos(a)], -1)
    k = np.linalg.norm(q / np.array(r), axis=-1)
    return (k - 1.0) * min(r)          # approximate distance

def smin(a, b, k):
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0, 1)
    return b * (1 - h) + a * h - k * h * (1 - h)

def bird(scale=1.0, res=0.22, mag_d=6.0, mag_t=2.0):
    xs = np.arange(-9, 9, res); ys = np.arange(-20, 15, res); zs = np.arange(-4, 20, res)
    X, Y, Z = np.meshgrid(xs, ys, zs, indexing="ij"); P = np.stack([X, Y, Z], -1) / scale
    body = ell(P, (0, -1.0, 4.2), (6.0, 8.2, 6.6))
    head = ell(P, (0, 5.0, 11.0), (4.0, 4.6, 4.4))
    tail = ell(P, (0, -9.5, 9.6), (2.8, 7.0, 2.0), pitch=-22)
    beak = ell(P, (0, 9.6, 11.6), (0.9, 2.4, 0.8), pitch=4)
    d = smin(smin(smin(body, head, 3.0), tail, 3.0), beak, 1.2)
    v, f, n, _ = measure.marching_cubes(d, 0.0, spacing=(res, res, res))
    v += np.array([xs[0], ys[0], zs[0]])
    m = trimesh.Trimesh(v, f, process=True); m.merge_vertices(); m.fix_normals()
    trimesh.smoothing.filter_taubin(m, iterations=10)
    cut = trimesh.creation.box(extents=[60, 60, 20]); cut.apply_translation([0, 0, -10])
    m = trimesh.boolean.difference([m, cut], engine="manifold")
    pocket = trimesh.creation.cylinder(radius=mag_d / 2 + 0.2, height=(mag_t + 0.2) * 2, sections=48)
    m = trimesh.boolean.difference([m, pocket], engine="manifold")
    m.apply_translation([0, 0, -m.bounds[0][2]])
    return m

if __name__ == "__main__":
    b = bird()
    b.export("out/12_bird_token_x5.stl")
    print(np.round(b.extents, 1), b.is_watertight, round(b.volume / 1000, 2), "cm3")
    # footprint check
    sec = b.section(plane_origin=[0, 0, 0.3], plane_normal=[0, 0, 1])
    print("belly footprint", np.round(sec.bounds[1] - sec.bounds[0], 1)[:2])
