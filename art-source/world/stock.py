"""Small tileable materials for the world. RGB controls store height, roughness and metal."""

import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

rng = np.random.default_rng(411)
n = 1024
u = (np.arange(n, dtype="f") + 0.5) / n
x, y = u[None, :], u[:, None]
out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)


def noise(w, h=None):
    h = h or w
    grid = rng.standard_normal((h, w), dtype="f")
    padded = Image.fromarray(np.pad(grid, 2, mode="wrap"))
    return np.asarray(padded.resize((n, n), Image.Resampling.BICUBIC, box=(2, 2, w + 2, h + 2)))


def store(name, rgb, height, rough, metal=0, size=512):
    for prefix, data in [("C", rgb), ("H", (height, rough, metal))]:
        a = np.stack(np.broadcast_arrays(*data), axis=-1)
        im = Image.fromarray(np.rint(np.clip(a, 0, 1) * 255).astype("uint8"))
        im.resize((size, size), Image.Resampling.LANCZOS).save(out / (prefix + "_" + name + ".png"))


def sat(v):
    return np.clip(v, 0, 1)


grain = noise(n)
fleck = noise(187) * 0.47 + noise(492) * 0.29 + grain * 0.24
patch = noise(7) * 0.4 + noise(19) * 0.36 + noise(42) * 0.19 + fleck * 0.31
# Wavy growth rings split around compressed knots along the long axis.
flow = x + 0.007 * noise(10, 4) + 0.003 * noise(27, 8)
knot = 0
for a, b, r in [
    (0.135, 0.181, 0.019),
    (0.31, 0.77, 0.026),
    (0.873, 0.612, 0.015),
    (0.538, 0.421, 0.012),
    (0.742, 0.318, 0.017),
]:
    dx = (x - a + 0.5) % 1 - 0.5
    dy = (y - b + 0.5) % 1 - 0.5
    d = np.hypot(dx, dy * 0.54) / r
    flow -= dx * np.exp(-d * d * 0.42) * 0.97
    knot += np.exp(-d * d * 0.71) * (0.72 + 0.24 * np.cos(23 * d))
ring = 2 * np.pi * (flow * 56 + noise(26, 3) * 0.51)
fibres = noise(531, 16) * 0.51 + noise(992, 73) * 0.29 + noise(220, 9) * 0.2
lines = sat((np.cos(ring) - 0.5) * 2)
marks = Image.new("L", (n, n))
draw = ImageDraw.Draw(marks)
for _ in range(225):
    a, b = rng.integers(80, n - 80, 2)
    draw.line((a, b, a + rng.normal(0, 22), b + rng.normal(0, 26)), int(rng.integers(40, 200)), 1)
for a, b in [(389, 320), (641, 721), (793, 184)]:
    draw.arc((a - 34, b - 34, a + 34, b + 34), 17, 279, 100, 2)
cut = np.asarray(marks, dtype="f") / 255
l = (
    0.52
    + 0.074 * patch
    + 0.055 * noise(57, 4)
    + 0.08 * fibres
    - 0.067 * lines
    + 0.027 * grain
    - 0.26 * knot
    + 0.18 * cut
)
store(
    "Bohle",
    (l, l * 0.677 + cut * 0.17, l * 0.423 + cut * 0.21),
    0.55 + 0.18 * fibres - 0.11 * lines - 0.21 * cut - 0.12 * knot + 0.04 * grain,
    0.735 + 0.052 * patch + 0.061 * fibres + 0.09 * cut,
    size=1024,
)
# Fired enamel. Sparse pinholes, a small roll in the glaze and mineral speckling.
pit = sat((noise(348) - 2.01) * 2.1)
l = 0.865 + patch * 0.026 + fleck * 0.028 - pit * 0.43
store(
    "Emaille",
    (l, l * 0.942, l * 0.805),
    0.51 + 0.044 * patch + 0.022 * grain - 0.29 * pit,
    0.54 + 0.041 * patch + 0.19 * pit,
)
# Worn boot leather with fine creases and seams of darkened grain.
fold = sat(1 - abs(noise(39) + 0.077 * fleck) * 5)
l = 0.343 + 0.079 * patch + 0.057 * fleck - 0.082 * fold
store(
    "Leder",
    (l, l * 0.661, l * 0.426),
    0.52 + 0.16 * fleck - 0.24 * fold,
    0.755 + 0.067 * patch + 0.054 * fold,
)
# Molded gaskets, paper fibres and the powdery bloom on wax are non-metallic.
rub = 0.148 + 0.019 * patch + 0.022 * grain + 0.008 * np.sin(2 * np.pi * y * 53)
store(
    "Dichtung",
    (rub * 0.94, rub * 0.967, rub),
    0.5 + 0.11 * grain + 0.028 * np.cos(2 * np.pi * y * 53),
    0.847 + 0.063 * fleck,
    size=256,
)
pulp = noise(91, 421) * 0.36 + fleck * 0.63
p = 0.814 + 0.064 * patch + 0.044 * pulp
store("Faserpapier", (p, p * 0.933, p * 0.783), 0.54 + 0.13 * pulp, 0.873 + 0.048 * fleck, size=256)
wax = 0.782 + 0.057 * patch + 0.009 * grain
store(
    "Talg",
    (wax, wax * 0.916, wax * 0.734),
    0.51 + 0.04 * patch + 0.016 * grain,
    0.714 + 0.028 * patch,
    size=256,
)
# Layered shell growth and branching vascular tissue for the nest.
seam = noise(19, 8) + noise(42, 19) * 0.23 + fleck * 0.046
vein = sat(1 - abs(seam) * 5.3)
band = np.sin(2 * np.pi * (y * 19 + noise(4, 8) * 0.49 + noise(8) * 0.38))
b = 0.59 + 0.071 * patch + 0.048 * band + 0.024 * fleck - 0.052 * vein
store(
    "Chitin",
    (b, b * 0.84, b * 0.64),
    0.5 + 0.11 * band + 0.07 * patch - 0.09 * vein + 0.044 * fleck,
    0.66 + 0.083 * patch + 0.036 * band,
)
v = 0.526 + 0.086 * patch + 0.052 * fleck
store(
    "Gewebe",
    (v + 0.055 * vein, v * 0.785 - 0.104 * vein, v * 0.674 - 0.11 * vein),
    0.48 + 0.165 * vein + 0.106 * patch + 0.04 * fleck,
    0.55 + 0.067 * patch - 0.065 * vein,
)
# Fine mineral pores and oxides in old structural bronze.
patina = sat(0.09 + patch * 0.5 + fleck * 0.16)
a = 0.57 + 0.056 * patch + 0.041 * fleck
store(
    "Bronze",
    (a - 0.26 * patina, a * 0.716 + 0.094 * patina, a * 0.41 + 0.14 * patina),
    0.52 + 0.095 * fleck + 0.075 * patina,
    0.661 + 0.143 * patina + fleck * 0.055,
    0.72 * (1 - patina),
)
