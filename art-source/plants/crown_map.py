"""Original 4-lane atlas: twig, mature, intermediate and fresh leaf. UV origin below."""

from pathlib import Path
import numpy as np
from PIL import Image

rng = np.random.default_rng(312)
n = 512
v, u = np.mgrid[0:1:512j, -1:1:256j]
x = abs(u)


def field(w, h):
    return np.asarray(
        Image.fromarray(rng.normal(size=(h, w)).astype("f")).resize(
            (256, n), Image.Resampling.BICUBIC
        )
    )


def colour(c):
    return np.array(c)[:, None, None]


lanes = []
for k, shade in enumerate([(62, 91, 36), (101, 136, 42), (164, 178, 61)]):
    speck = field(230, 455)
    patch = field(13, 17)
    rib = np.exp(-((u / (0.012 + 0.033 * (1 - v))) ** 2))
    t = (v - 0.127 * x**1.4 - 0.024 * x * np.sign(u) + 0.008 * field(6, 9)) * 10
    vein = np.exp(-((np.sin(t * np.pi) / 0.115) ** 2)) * (1 - x**3)
    fine = np.exp(-((np.sin((t * 4 + 0.3 * field(8, 20)) * np.pi) / 0.21) ** 2))
    dry = np.clip(
        (v + 0.042 * patch + 0.021 * speck + 0.065 * x - (0.85 + 0.092 * k)) * 28, 0, 1
    )
    col = colour(shade) * (
        1
        + 0.09 * patch
        + 0.043 * speck
        + 0.055 * fine
        + 0.09 * np.cos(6.28 * t)
        - 0.19 * x**6
    )
    col = (
        col * (1 - dry)
        + colour([156, 91, 39]) * (1 + 0.18 * patch + 0.08 * speck) * dry
    )
    lanes.append(col + colour([87, 72, 25]) * (rib + 0.48 * vein))
wood = colour([93, 72, 46]) * (
    1 + 0.22 * field(68, 6) + 0.14 * field(180, 300) + 0.13 * field(8, 4)
)
image = np.concatenate([wood, *lanes], axis=2).transpose(1, 2, 0)[::-1]
Image.fromarray(np.clip(image, 0, 255).astype("uint8")).save(
    Path(__file__).resolve().parents[1] / "export/plants/detail/T_Krone.png"
)
