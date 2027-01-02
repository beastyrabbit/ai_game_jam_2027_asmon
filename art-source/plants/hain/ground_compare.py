"""CPU reference of Boden.hlsl. Same 16 by 10 m as ground_view.py, no lighting."""

import numpy as np
from pathlib import Path
import sys
from PIL import Image

cache = Path(sys.argv[1])
sys.path.insert(0, str(cache / "art-source/world"))
import terrain

root = Path(__file__).resolve().parents[3]
yy, xx = np.indices((640, 1024), dtype=np.float32) + 0.5
x, y = -4500 + xx * 1.5625, -11200 - yy * 1.5625


def mask(name):
    t = np.asarray(terrain.raster(name), np.float32) / 255
    a, b = (x + 22000) / 200, (32000 - y) / 200
    i, j = np.floor(a).astype(int), np.floor(b).astype(int)
    a, b = a - i, b - j
    return (
        (1 - np.maximum(a, b)) * t[j, i]
        + np.minimum(a, b) * t[j + 1, i + 1]
        + np.maximum(a - b, 0) * t[j, i + 1]
        + np.maximum(b - a, 0) * t[j + 1, i]
    )


def noise(k):
    def hash2(a, b):
        u, v, w = a * 0.1031 % 1, b * 0.103 % 1, a * 0.0973 % 1
        d = u * (v + 33.33) + v * (w + 33.33) + w * (u + 33.33)
        return ((u + d + v + d) * (w + d)) % 1

    a, b = x / k, y / k
    i, j = np.floor(a), np.floor(b)
    a, b = a - i, b - j
    a, b = a * a * (3 - 2 * a), b * b * (3 - 2 * b)
    return ((1 - a) * hash2(i, j) + a * hash2(i + 1, j)) * (1 - b) + (
        (1 - a) * hash2(i, j + 1) + a * hash2(i + 1, j + 1)
    ) * b


def srgb(a):
    return np.uint8(
        np.clip(
            np.where(
                a < 0.0031308, 12.92 * a, 1.055 * np.maximum(a, 0) ** (1 / 2.4) - 0.055
            ),
            0,
            1,
        )
        * 255
        + 0.5
    )


def sample(file, size, u=0, v=0):
    im = Image.open(file).convert("RGB")
    # Box-filter to a footprint close to the orthographic pixel.
    edge = round(size / 1.5625)
    im = np.asarray(im.resize((edge, edge), Image.Resampling.BOX), np.float32) / 255
    im = np.where(im <= 0.04045, im / 12.92, ((im + 0.055) / 1.055) ** 2.4)
    a, b = (x + u) * edge / size - 0.5, (-y + v) * edge / size - 0.5
    i, j = np.floor(a).astype(int) % edge, np.floor(b).astype(int) % edge
    return mix(
        mix(im[j, i], im[j, (i + 1) % edge], a % 1),
        mix(im[(j + 1) % edge, i], im[(j + 1) % edge, (i + 1) % edge], a % 1),
        b % 1,
    )


def mix(a, b, t):
    return a + (b - a) * t[..., None]


def sat(x):
    return np.clip(x, 0, 1)


mud, cover, litter, path, bank = map(mask, terrain.MASKS)
floor = sample(cache / "forest_floor_diff.jpg", 164)
drift = 0.645 + 0.31 * (noise(840) - 0.5) + 0.106 * (noise(172) - 0.5)


def ground(low):
    grain = (
        0.725 if low else 0.725 + 0.36 * (noise(143) - 0.5) + 0.162 * (noise(22) - 0.5)
    )
    peat = sat((mud + path + 0.17 * grain - 0.08) / (0.86 + 0.3 * litter))
    damp = sat((mud + bank + 0.51 * path - 0.04) / 0.94)
    earth = mix(floor * (0.84, 0.63, 0.46), floor * (0.42, 0.32, 0.28), peat)
    moss = np.maximum(
        cover * (1 - 0.38 * sat((grain - 0.35) / 0.56)),
        (1 - 0.72 * sat((grain - 0.48) / 0.48)) * sat((0.74 - path) / 0.69),
    )
    moss *= 0.09 + 0.91 * sat((drift + cover * 0.11 - 0.61) / 0.18)
    u, v = (drift - 0.645) * 36, (grain - 0.725) * 36
    green = sample(cache / "moss_diff.jpg", 72, u, v) * (0.6615, 0.7722, 0.1782)
    gravel = sat((0.61 - drift) / 0.13) * sat((0.8 - path) / 0.74)
    leaf = floor if low else sample(cache / "forest_floor_diff.jpg", 93, v, u)
    rock = (
        floor * 1.25
        if low
        else sample(root / "art-source/export/plants/hain/T_Wegstein.png", 172, -u, -v)
    )
    n = drift - 0.145 if low else 0.5 + 0.36 * (noise(435) - 0.5)
    earth = mix(
        earth, leaf * (0.99, 0.77, 0.47), sat((litter * 0.31 + n - 0.48) / 0.23)
    )
    earth = mix(earth, rock * (0.46, 0.41, 0.35), gravel)
    rgb = mix(earth, green, moss)
    shade = sat(((mask("height") * 255 - 24000) / 10 - 1600) / 1000) * (
        0.96 - 0.49 * sat((drift - 0.49) / 0.23)
    )
    rgb = mix(rgb, rgb * (0.18, 0.35, 0.29), shade)
    rgb = mix(rgb, rgb * (0.48, 0.55, 0.57), damp)
    f = sat((path - 0.42) / 0.54)
    return Image.fromarray(
        srgb(mix(rgb, floor * (0.54, 0.35, 0.20), 0.66 * f * f * (3 - 2 * f)))
    )


panel = Image.new("RGB", (3088, 640), (18, 16, 15))
for i, im in enumerate([Image.open(cache / "ground.png"), ground(False), ground(True)]):
    panel.paste(im, (1032 * i, 0))
panel.save(root / "_bmad-output/pflanzen/bilder/Bodenmaterial.webp", quality=96)
