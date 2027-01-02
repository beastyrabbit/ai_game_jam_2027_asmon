"""Tileable nest bark. One shared sheet, with relief and local moisture in the control map."""

from pathlib import Path

import numpy as np
from PIL import Image

N = 512
dst = Path(__file__).resolve().parents[2] / "export/world/fotos"


def smooth(x):
    t = np.clip(x, 0, 1)
    return t * t * (3 - 2 * t)


def noise(rng, u, v, n, m):
    grid = rng.random((m, n))
    x, y = u * n, v * m
    i, j = np.floor(x).astype(int), np.floor(y).astype(int)
    a, b = smooth(x - i), smooth(y - j)

    def row(k):
        return grid[k % m, i % n] * (1 - a) + grid[k % m, (i + 1) % n] * a

    return row(j) * (1 - b) + row(j + 1) * b


def scales(rng, u, v, n, m):
    # Warped distance to the first two cells, as in the team's tree bark.
    u, v = u * n, v * m
    i, j = np.floor(u).astype(int), np.floor(v).astype(int)
    seeds = rng.uniform(0.13, 0.87, (m, n, 2))
    first, second = np.full_like(u, 9.0), np.full_like(u, 9.0)
    for a in range(-1, 2):
        for b in range(-1, 2):
            x, y = i + a, j + b
            seed = seeds[y % m, x % n]
            d = (x + seed[:, :, 0] - u) ** 2 + (y + seed[:, :, 1] - v) ** 2
            first, second = (
                np.minimum(first, d),
                np.minimum(second, np.maximum(first, d)),
            )
    return np.sqrt(second) - np.sqrt(first)


def make():
    rng = np.random.default_rng(437)
    y, x = (np.indices((N, N)) + 0.5) / N

    def field(n, m):
        return noise(rng, x, y, n, m) - 0.5

    grain = field(131, 39)
    dust = field(282, 233)
    u = x + 0.073 * field(5, 4) + 0.029 * field(11, 8) + 0.007 * field(28, 39) + 0.003 * dust
    v = y + 0.024 * field(7, 5) + 0.008 * field(22, 17) + 0.004 * grain
    knot, scar = 0, 0
    for px, py, w, h in [
        (0.23, 0.24, 0.078, 0.069),
        (0.64, 0.73, 0.051, 0.044),
        (0.84, 0.36, 0.041, 0.027),
    ]:
        dx = ((x - px + 0.5) % 1 - 0.5) / w
        dy = ((v - py + 0.5) % 1 - 0.5) / h
        r = np.hypot(dx + 0.14 * dy, dy)
        u -= 0.72 * w * dx * np.exp(-0.49 * r * r)
        knot += np.exp(-2 * r * r) * (0.29 * np.cos(23 * r + grain) - 0.2)
        scar += np.exp(-5 * r * r)
    edge = scales(rng, u, v, 18, 6)
    plate = smooth((edge - 0.012) / 0.17)
    lip = plate * (1 - smooth((edge - 0.11) / 0.19))
    deep = noise(rng, u, v, 36, 7)
    strands = noise(rng, u, v, 102, 13)
    hair = noise(rng, u + 0.002 * grain, v, 213, 43)
    split = smooth((0.38 - strands) / 0.18) * smooth((deep - 0.3) / 0.38)
    wet = smooth((field(7, 6) + 0.18 * grain - 0.08) / 0.28)
    height = (
        0.07
        + 0.30 * plate
        + 0.16 * lip
        + 0.17 * deep
        + 0.12 * strands
        + 0.11 * hair
        - 0.21 * split
        + knot
        + 0.085 * dust
    )
    rough = 0.86 - 0.33 * wet - 0.07 * height + 0.10 * dust
    value = 0.22 + 1.12 * height + 0.22 * grain + 0.22 * dust - 0.28 * scar - 0.14 * wet
    color = np.stack([119 * value + 17 * lip, 97 * value + 9 * wet, 86 * value + 13 * wet], axis=-1)
    control = np.stack([height, rough, np.zeros_like(x)], axis=-1) * 255
    for key, data in [("C", color), ("H", control)]:
        Image.fromarray(np.clip(data, 0, 255).astype("uint8")).save(dst / (key + "_Borke.png"), optimize=True)


if __name__ == "__main__":
    make()
