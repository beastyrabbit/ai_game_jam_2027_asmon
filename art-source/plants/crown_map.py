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
    t = (v - 0.127 * x**1.4 - 0.024 * x * np.sign(u) + 0.019 * field(5, 6)) * (
        8.4 + k * 0.8
    )
    vein = np.exp(-((np.sin(t * np.pi) / 0.115) ** 2)) * (1 - x**3)
    fine = np.exp(-((np.sin((t * 4 + 0.3 * field(8, 20)) * np.pi) / 0.21) ** 2))
    dry = np.clip(
        (v + 0.042 * patch + 0.021 * speck + 0.065 * x - (0.85 + 0.092 * k)) * 28, 0, 1
    )
    col = colour(shade) * (
        1
        + 0.09 * patch
        + 0.043 * speck
        + 0.028 * fine
        + 0.052 * field(12, 14)
        - 0.19 * x**6
    )
    col = (
        col * (1 - dry)
        + colour([156, 91, 39]) * (1 + 0.18 * patch + 0.08 * speck) * dry
    )
    lanes.append(col + colour([87, 72, 25]) * (rib + 0.48 * vein))
# Match the grain of the trunk on the smaller branches.
detail = Path(__file__).resolve().parents[1] / "export/plants/detail"
wood = np.asarray(
    Image.open(detail / "T_Rinde_Farbe.png").resize((256, n), Image.Resampling.LANCZOS)
)[::-1].transpose(2, 0, 1)
image = np.concatenate([wood, *lanes], axis=2).transpose(1, 2, 0)[::-1]
Image.fromarray(np.clip(image, 0, 255).astype("uint8")).save(
    Path(__file__).resolve().parents[1] / "export/plants/detail/T_Krone.png"
)
