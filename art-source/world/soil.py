"""Separate soil type from water retention. R/G/B = wetness, rock, grass."""

import numpy as np
from ground_map import X, Y, smooth
from PIL import Image
from terrain import ROOT, STEP, image_name, raster


def bake():
    z = (np.array(raster("height"), float) - 24000) / 1000
    mud, bank, trail = [np.asarray(raster(k)) / 255 for k in ("mud", "bank", "path")]
    slope = np.hypot(*np.gradient(z, STEP))
    pad = np.pad(z, 3, mode="edge")
    neighbours = np.mean(
        [
            pad[3 + j : 3 + j + len(z), 3 + i : 3 + i + z.shape[1]]
            for i, j in [
                (0, 3),
                (0, -3),
                (3, 0),
                (-3, 0),
                (2, 2),
                (-2, -2),
                (-2, 2),
                (2, -2),
            ]
        ],
        axis=0,
    )
    hollow = smooth((neighbours - z - 0.045) / 0.21) * smooth((0.18 - slope) / 0.13)
    wet = np.maximum(bank, hollow * mud * (1 - trail))
    seam = np.sin(0.41 * X + 0.18 * Y + 0.9 * np.cos(0.21 * Y))
    high = smooth((slope - 0.14) / 0.4)
    patch = np.clip(
        0.53
        + 0.21 * seam
        + 0.2 * np.sin(X / 7 - Y / 9)
        + 0.17 * np.cos(X / 2.5 + Y / 6),
        0,
        1,
    )
    rock = smooth((slope - 0.32 + patch * 0.24) / 0.78) * (1 - bank) * (1 - trail)
    grass = (
        (0.39 + 0.61 * patch)
        * (0.29 + 0.71 * high)
        * (1 - rock)
        * (1 - trail)
        * (1 - wet)
        * (1 - bank)
    )
    pixels = np.rint(np.stack([wet, rock, grass], axis=2) * 255).astype("uint8")
    assert not pixels[:, :, 0][(slope >= 0.18) & (bank == 0)].any()
    assert not pixels[:, :, 0][(neighbours <= z) & (bank == 0)].any()
    Image.fromarray(pixels).save(ROOT / image_name("cover"), compress_level=9)
    print("wet, rock, grass > 50%", (pixels > 127).sum(axis=(0, 1)))


if __name__ == "__main__":
    bake()
