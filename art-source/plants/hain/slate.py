"""Periodic mineral grain and chipped seams. Build with Python, NumPy and Pillow."""

from pathlib import Path
import numpy as np
from PIL import Image

rng = np.random.default_rng(7633)
y, x = np.mgrid[:512, :512] / 512


def noise(n):
    field = rng.normal(size=(n, n))
    a, b = x * n, y * n
    u, v = a.astype(int), b.astype(int)
    a -= u
    b -= v
    return sum(
        field[(v + j) % n, (u + i) % n] * (a if i else 1 - a) * (b if j else 1 - b)
        for i in range(2)
        for j in range(2)
    )


grain = noise(64) * 0.34 + noise(156) * 0.46 + noise(512) * 0.49
layer = noise(7) + noise(15) * 0.52 + noise(37) * 0.21
vein = np.exp(-np.abs(layer + 0.14 * grain) * 17)
tone = np.clip(
    141 + grain * 21 + layer * 11 - vein * 34 + np.maximum(0, grain - 1.08) * 47,
    36,
    231,
)
Image.fromarray(tone.astype("uint8")).convert("RGB").save(
    Path(__file__).resolve().parents[2] / "export/plants/hain/T_Wegstein.png"
)
