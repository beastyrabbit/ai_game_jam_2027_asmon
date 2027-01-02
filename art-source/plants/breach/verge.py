"""Small-scale edge growth. Batch blades by pigment."""

import numpy as np
from numpy import cos, sin

from breach.common import R, ground, height, material, mesh, rng, rock, sc
from breach.road import edge, grit, lichen, moss, slope, stone
from breach.tracks import clearance

grass = material("Segge", (0.167, 0.206, 0.042), 0.58, trans=0.46, scale=92)
dry = material("Halme", (0.31, 0.229, 0.093), 0.7, trans=0.28, scale=56)
batch = {m: ([], []) for m in [grass, dry, moss, lichen]}


def blade(p, h, w, m):
    a = R(0, 6.28)
    d = np.array([cos(a), sin(a), 0])
    b = np.array([-d[1], d[0], 0])
    vs, fs = batch[m]
    k = len(vs)
    lean = R(0.18, 1.19)
    for t in (0, 0.28, 0.59, 0.79, 1):
        q = p + d * h * lean * t * t + (0, 0, h * (1.28 * t - 0.44 * t**3))
        r = b * w * (1.08 - t)
        vs.extend((q - r, q + r))
        if t:
            fs.append((k, k + 1, k + 3, k + 2))
            k += 2


for i in range(310):
    y = R(-3.85, 3.8)
    x = R(0.34, 3.81) if i % 2 else edge(y) + R(0.09, 0.47)
    if x < 0.26 and abs(y + 0.75) < 0.92:
        continue
    h = R(0.055, 0.36)
    for _ in range(22):
        a, b = x + R(-0.095, 0.095), y + R(-0.095, 0.095)
        blade(
            np.array([a, b, ground(a, b) - 0.008]),
            h * R(0.38, 1.13) * (0.045 + 0.955 * clearance(a, b)),
            R(0.003, 0.012) * (0.15 + 0.85 * clearance(a, b)),
            rng.choice([grass, grass, dry]),
        )
for ob in list(sc.objects):
    if ob.name.split(".")[0] not in ("Moos", "Flechten"):
        continue
    for _ in range(18):
        vec = np.array([R(-1, 1), R(-1, 1), R(-0.28, 1)])
        vec /= np.linalg.norm(vec)
        p = np.array(ob.location) + np.array(ob.rotation_euler.to_matrix()) @ (
            vec * np.array(ob.scale) * 0.86
        )
        blade(p, R(0.005, 0.022), R(0.0011, 0.005), rng.choice([grass, moss, lichen]))
for m, (vs, fs) in batch.items():
    mesh("Saum", vs, fs, m)
# Small shards of the edge have fallen onto the concrete as well.
for i in range(430):
    y = R(-3.94, 3.94)
    x = edge(y) - rng.expovariate(4.8)
    if x < -3.97:
        continue
    j = int((y + 4) // 2)
    r = R(0.003, 0.032)
    rock(
        (x, y, slope(x, y, j) + height("Platten", x / 8 + 0.5, y / 8 + 0.5) + r * 0.14),
        (r, 0.68 * r, 0.45 * r),
        rng.choice([stone, grit]),
    )
