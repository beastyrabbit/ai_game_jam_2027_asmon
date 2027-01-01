"""Polar bracket atlas. The underside runs to v=.4, the lip to .5, then the cap."""

from pathlib import Path
import numpy as np
from PIL import Image

dest = Path(__file__).resolve().parents[1] / "export/plants/detail"
rng = np.random.default_rng(321)
h, w = 384, 768
v, u = np.mgrid[:h, :w]
v = 1 - (v + 0.5) / h
a = (u + 0.5) / w * 2 * np.pi


def noise(n, m):
    src = rng.normal(size=(n, m)).astype("f")
    padded = np.pad(src, ((0, 0), (1, 1)), mode="wrap")
    k = w // m
    return np.array(
        Image.fromarray(padded).resize((w + 2 * k, h), Image.Resampling.BICUBIC)
    )[:, k:-k]


fine = noise(h, w)
fibres = noise(36, 384)
age = noise(16, 24)
s = v + 0.008 * age + 0.006 * np.sin(7 * a + 22 * v) + 0.002 * noise(95, 96)
bands = 0.5 + 0.5 * np.cos(134 * s + 2.3 * np.sin(35 * s) + 0.17 * fibres)
edge = np.clip(1 - abs(s - 0.448) * 13, 0, 1)
fade = np.clip((s - 0.46) * 2, 0, 1)
grain = 0.032 * fine + 0.052 * fibres + 0.064 * age
brown = (
    np.array([0.76, 0.39, 0.15]) * (1 - fade[..., None])
    + np.array([0.28, 0.116, 0.07]) * fade[..., None]
)
top = brown * (0.63 + 0.48 * bands + grain)[..., None]
pore = np.clip((noise(132, 384) - 0.38) * 1.6, 0, 1)
gill = (0.5 + 0.5 * np.cos(96 * a + 0.46 * np.sin(18 * a) + 0.24 * fibres)) ** 4
base = (
    np.array([0.84, 0.646, 0.414])
    * (0.87 + 0.09 * age + 0.06 * fine - 0.37 * pore - 0.32 * gill)[..., None]
)
under = v < 0.41
colour = np.where(under[..., None], base, top)
colour = colour * (1 - edge[..., None]) + np.array([0.99, 0.84, 0.57]) * edge[
    ..., None
] * (1 + grain[..., None])
height = (
    np.where(under, 0.62 - 0.33 * pore - 0.25 * gill, 0.31 + 0.34 * bands + 0.085 * age)
    + 0.12 * edge
    + 0.037 * fine
)
rough = (
    np.where(under, 0.86, 0.54 + 0.21 * fade - 0.17 * bands)
    + 0.055 * fibres
    + 0.043 * fine
)


def save(name, data):
    Image.fromarray(np.round(np.clip(data, 0, 1) * 255).astype("uint8")).save(
        dest / (name + ".png"), optimize=True
    )


save("T_Pilz_Farbe", colour)
save("T_Pilz_Relief", np.stack([height, rough, 0.59 + 0.52 * height], axis=-1))
