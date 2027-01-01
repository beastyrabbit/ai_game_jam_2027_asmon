"""Generate a tileable strip of the sky on Clemency. No catalogues or source images."""

import sys
from pathlib import Path

import numpy as np
from PIL import Image

W, H = 2048, 512


def paint():
    rng = np.random.default_rng(411)
    y, x = np.indices((H, W), dtype=np.float32)
    bearing = x * 360 / W
    elevation = 78 - y * 90 / H

    def noise(u, v, n):
        grid = rng.normal(size=(n + 1, n)).astype(np.float32)
        a = (u * n) % n
        b = (v * n) % n
        i, j = a.astype(int), b.astype(int)
        s, t = a - i, b - j
        s, t = s * s * (3 - 2 * s), t * t * (3 - 2 * t)
        k = (i + 1) % n
        return (grid[j, i] * (1 - s) + grid[j, k] * s) * (1 - t) + (
            grid[j + 1, i] * (1 - s) + grid[j + 1, k] * s
        ) * t

    def field(u, v, n):
        return sum(noise(u, v, n << k) * 0.57**k for k in range(5))

    def band(d, w):
        return np.exp(-((d / w) ** 2))

    def rgb(weight, color):
        return weight[:, :, None] * np.array(color, dtype=np.float32)

    u, v = x / W, y / W
    a = 2 * np.pi * u
    altitude = np.maximum(0, elevation)
    eddies = field(u, v, 13)
    cloud = field(u + eddies * 0.002, v * 3 + np.cos(a * 4) * 0.023 + eddies * 0.005, 19)
    dust = field(u, v, 52)
    # A thin luminous arc with a bifurcated dust lane crosses the southern sky.
    arc = elevation - 26 - 19 * np.sin(a * 2 - 0.6) - 2.4 * eddies
    veil = band(arc, 9) * (0.25 + 0.74 * np.clip(dust * 0.4 + 0.4, 0, 1))
    veil *= 1 - 0.82 * band(arc - 0.9 * dust, 1.6)
    sky = rgb(np.exp(-altitude / 24), (35, 54, 80)) + (6, 11, 28)
    sky += rgb(veil, (39, 38, 63)) + rgb(band(arc + 6, 5) * veil, (36, 27, 16))
    # Neither sun is visible anymore. Their residual colours overlap below the clouds.
    sky += rgb(band(elevation, 6), (83, 37, 28))
    sky += rgb(band(elevation, 12) * band(bearing - 163, 38), (62, 16, 29))
    sky += rgb(band(elevation, 4.1) * band(bearing - 156, 20), (71, 63, 24))
    banks = np.clip(0.28 + cloud * 0.36, 0, 0.86) * band(elevation - 5, 10)
    sky *= 1 - 0.66 * banks[:, :, None]
    sky += rgb(band(cloud - 0.08, 0.18) * band(elevation - 5, 4), (19, 7, 4))
    # Subpixel stars, with a denser population in the arc.
    for i in range(19200):
        px, py = rng.uniform(0, W), rng.uniform(0, H)
        j, k = int(py), int(px)
        if elevation[j, k] < 3 or rng.random() > (0.19 + veil[j, k]) * (1 - banks[j, k]) * np.clip(
            0.76 + dust[j, k] * 0.42, 0.06, 1.25
        ):
            continue
        yy, xx = np.mgrid[-3:4, -3:4]
        r = (xx + k - px) ** 2 + (yy + j - py) ** 2
        q = rng.random() ** 19
        energy = (26 + q * 117) * np.exp(-r / (0.235 + 0.05 * q))
        shade = ((0.79, 0.9, 1), (1, 0.8, 0.61), (0.94, 0.93, 1))[i % 3]
        sky[(j + yy) % H, (k + xx) % W] += energy[:, :, None] * shade
    fade = np.clip(np.minimum(78 - elevation, elevation + 12) / 9, 0, 1)[:, :, None]
    return Image.fromarray(np.clip(sky * fade + (1 - fade) * (8, 12, 27), 0, 255).astype("uint8"))


if __name__ == "__main__":
    folder = Path(sys.argv[1])
    folder.mkdir(exist_ok=True, parents=True)
    paint().save(folder / "Night_C.png", optimize=True)
