"""Periodic secondary bark, 62 cm repeat. R lifted edge, G cavity mask, B roughness."""

from pathlib import Path
import numpy as np
from PIL import Image

dest = Path(__file__).resolve().parents[2] / "export/plants/living"
rng = np.random.default_rng(445)
n = 1024
y, x = np.mgrid[:n, :n].astype("f")


def field(w, h):
    data = np.pad(rng.standard_normal((h, w)).astype("f"), 2, mode="wrap")
    a, b = 2 * n // w, 2 * n // h
    return np.asarray(
        Image.fromarray(data).resize((n + 2 * a, n + 2 * b), Image.Resampling.BICUBIC)
    )[b:-b, a:-a]


def cells(w, h):
    u = (x + distort) * w / n
    v = (y + cross) * h / n
    xx = np.floor(u).astype("i")
    yy = np.floor(v).astype("i")
    offsets = rng.uniform(0.09, 0.91, (h, w, 3)).astype("f")
    first = np.full_like(x, 1e3)
    second = first.copy()
    age = first.copy()
    for i in range(-1, 2):
        for j in range(-1, 2):
            ox, oy, a = offsets[(yy + j) % h, (xx + i) % w].transpose(2, 0, 1)
            d = np.sqrt((u - xx - i - ox) ** 2 + (v - yy - j - oy) ** 2)
            age = np.where(d < first, a, age)
            second = np.minimum(second, np.maximum(first, d))
            first = np.minimum(first, d)
    return second - first, age


def clip(v):
    return np.clip(v, 0, 1)


distort = field(8, 4) * 10 + field(64, 32) * 2.1 + field(256, 128) * 0.72
cross = field(16, 16) * 12 + field(128, 64) * 2.7
dist, age = cells(39, 7)
micro, _ = cells(88, 19)
groove = np.exp(-dist * 16) * clip(0.79 + 0.33 * field(16, 16))
lip = np.exp(-(((dist - 0.14) / 0.091) ** 2))
stria = field(256, 16)
pit = clip(-field(512, 512) - 1.4)
split = clip(1 - abs(stria) * 4) * clip(field(64, 64) + 0.22)
h = clip(
    0.43
    + 0.19 * age
    + 0.21 * lip * age
    - 0.38 * groove
    - 0.12 * np.exp(-micro * 12)
    + 0.053 * stria
    - 0.19 * split
    - 0.13 * pit
    + 0.04 * field(512, 256)
)
shade = clip(0.48 + 0.84 * h - 0.37 * groove - 0.18 * split - 0.19 * pit)
rough = clip(0.87 - 0.15 * age + 0.084 * groove + 0.04 * stria)
Image.fromarray(
    np.round(np.stack((h, shade, rough), axis=2) * 255).astype("uint8")
).save(dest / "T_Borke.png")
