"""One worn ground marking, projected on the floor only. Top edge is Blender north."""

from pathlib import Path

import numpy as np
from PIL import Image


def paint():
    rng = np.random.default_rng(77)
    y, x = np.mgrid[0:1024, 0:1024]
    x, y = (x - 511.5) / 32, (511.5 - y) / 32
    r = np.hypot(x, y)
    a = np.arctan2(y, x)
    gap = np.zeros_like(r, dtype=bool)
    lane = gap.copy()
    for phi in (0, 60, 180, 232, 270):
        u = r * np.cos(a - np.radians(phi))
        v = abs(r * np.sin(a - np.radians(phi)))
        gap |= (u > 7) & (v < 2.32)
        lane |= (u > 10.23) & (u < 15.71) & (abs(v - 2.27) < 0.072)
    mask = (
        lane
        | ((abs(r - 10.49) < 0.07) & ~gap)
        | ((abs(r - 6.24) < 0.07) & (abs(np.cos(2 * a)) > 0.19))
        | ((abs(r - 6.47) < 0.043) & (np.sin(a * 50) > -0.51))
    )
    wear = np.asarray(Image.fromarray(rng.random((253, 253)).astype("float32")).resize((1024, 1024)))
    pixels = np.where(mask, np.clip((wear * 0.6 + rng.random(x.shape) * 0.4 - 0.17) * 1.61, 0, 0.92), 0)
    out = Path(__file__).resolve().parents[1] / "export/world/quartier"
    out.mkdir(exist_ok=True)
    Image.fromarray((pixels * 255).astype("uint8")).save(out / "Weg.png")


if __name__ == "__main__":
    paint()
