"""One tile for both costumes. R broadcloth, G herringbone, B basket weave."""

from pathlib import Path

import numpy as np
from PIL import Image

rng = np.random.default_rng(2027)
n = 1024
y, x = np.indices((n, n), dtype=np.float32)


def grain(size):
    src = Image.fromarray(np.tile(rng.normal(size=(size, size)).astype("f"), (3, 3)))
    return np.asarray(src.resize((n * 3, n * 3), Image.Resampling.BICUBIC))[
        n : 2 * n, n : 2 * n
    ]


a = x + grain(22) * 0.95 + grain(65) * 0.32
b = y + grain(31) * 0.92 + grain(65) * 0.43
v = np.pi * b / 4
u = np.pi * a / 4
wool = (
    124
    + 21 * grain(76)
    + 23 * grain(245)
    + 16 * np.cos(2 * u + v)
    + rng.normal(0, 22, x.shape)
)
twill = (
    114
    + 48 * np.cos(np.abs((a / 16) % 8 - 4) * np.pi * 4 + v)
    + 19 * np.sin(2 * u - v)
    + 18 * grain(63)
    + 15 * grain(225)
)
basket = (
    122
    + 72 * np.sin(v * 0.5) * np.sin(u * 0.5)
    + 24 * np.sin(2 * u + v)
    + 19 * grain(196)
)
tile = np.dstack((wool, twill, basket))
Image.fromarray(np.uint8(np.clip(tile, 0, 255))).save(
    Path(__file__).with_name("Service.png"), optimize=True
)
