"""Generate one linear coverage, dampness and standing water mask in local tile coordinates."""

import sys
from pathlib import Path

import numpy as np
from PIL import Image


def generate(path):
    rng = np.random.default_rng(855)
    n = 256
    y, x = np.mgrid[0:n, 0:n].astype("f")
    x = (x + 0.5) / n * 4 - 2
    y = 2 - (y + 0.5) / n * 4
    noise = np.zeros_like(x)
    for k, scale in ((8, 0.145), (17, 0.088), (43, 0.067), (119, 0.042), (256, 0.024)):
        plane = Image.fromarray(rng.standard_normal((k, k), dtype="f"))
        noise += np.asarray(plane.resize((n, n), Image.Resampling.BICUBIC)) * scale
    field = (
        np.maximum.reduce(
            [
                r - np.hypot((x - cx) * sx, (y - cy) * sy)
                for cx, cy, r, sx, sy in (
                    (-0.17, 0.13, 0.8, 0.76, 1.3),
                    (0.72, 0.22, 0.52, 0.67, 0.95),
                    (-0.39, -0.33, 0.38, 0.54, 0.87),
                    (0.37, -0.81, 0.16, 1, 1.5),
                    (-1.16, 0.41, 0.13, 0.8, 1.23),
                    (-0.69, 0.99, 0.1, 1, 1),
                )
            ]
        )
        + noise
    )
    alpha = np.clip((field + 0.36) * 4.7, 0, 1) * np.clip((1.94 - np.maximum(abs(x), abs(y))) * 6, 0, 1)
    film = np.clip((field + 0.17) * 2.1, 0, 1)
    pool = np.clip((field - 0.08) * 9, 0, 1)
    # Local X spans a single armour panel. Streaks originate beneath its straps.
    z = y + 2
    grunge = np.clip(0.13 + noise * 0.67, 0, 0.57) + 0.46 * np.exp(-abs(z - 0.47) * 7)
    for sign in (-1, 1):
        edge = 0.883 - sign * x
        grunge += 0.46 * np.exp(-abs(edge) * 11)
        for anchor in (2.76, 0.62):
            for _ in range(9):
                a = rng.uniform(0.015, 0.095)
                d = rng.uniform(0.19, 1.36)
                width = rng.uniform(0.005, 0.019)
                grunge += (
                    rng.uniform(0.13, 0.5)
                    * np.exp(-abs(edge - a + noise * 0.019) / width)
                    * np.clip(1 - (anchor - z) / d, 0, 1)
                    * (z < anchor)
                )
    mask = np.stack((alpha, film, pool, np.clip(grunge, 0, 1)), axis=-1)
    assert not mask[[0, -1], :, 0].any() and not mask[:, [0, -1], 0].any()
    Image.fromarray(np.rint(mask * 255).astype("uint8")).save(path)


if __name__ == "__main__":
    generate(Path(sys.argv[-1]) / "Seep.png")
