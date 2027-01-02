"""CPU reference of Boden.hlsl. Same cameras as ground_view.py, no lighting."""

import numpy as np
from pathlib import Path
import sys
from PIL import Image

cache = Path(sys.argv[1])
sys.path.insert(0, str(cache / "art-source/world"))
import terrain

root = Path(__file__).resolve().parents[3]


def mask(name, x, y):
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


def noise(x, y, k):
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


def sample(file, u, v):
    # Approximate GPU mip selection from screen derivatives in both views.
    im = np.asarray(Image.open(file).convert("RGB"), np.float32) / 255
    im = np.where(im <= 0.04045, im / 12.92, ((im + 0.055) / 1.055) ** 2.4)
    footprint = np.maximum(
        *[np.hypot(a, b) for a, b in zip(np.gradient(u), np.gradient(v))]
    )
    level = np.maximum(0, np.log2(np.maximum(footprint * len(im), 1)))
    out = np.zeros((*u.shape, 3), np.float32)
    for m in range(12):
        edge = len(im)
        if edge == 1:
            out += im[0, 0] * sat(level - m + 1)[..., None]
            break
        w = sat(1 - abs(level - m))
        take = w > 0
        if take.any():
            a, b = u[take] * edge - 0.5, v[take] * edge - 0.5
            i, j = np.floor(a).astype(int) % edge, np.floor(b).astype(int) % edge
            out[take] += w[take, None] * mix(
                mix(im[j, i], im[j, (i + 1) % edge], a % 1),
                mix(im[(j + 1) % edge, i], im[(j + 1) % edge, (i + 1) % edge], a % 1),
                b % 1,
            )
        im = im.reshape(edge // 2, 2, edge // 2, 2, 3).mean(axis=(1, 3))
    return out


def mix(a, b, t):
    return a + (b - a) * t[..., None]


def sat(x):
    return np.clip(x, 0, 1)


def camera(eye):
    yy, xx = np.indices((640 if eye else 1024, 1024), dtype=np.float32) + 0.5
    if not eye:
        return -3700 + (xx - 512) * 4000 / 1024, -11700 + (512 - yy) * 4000 / 1024
    # Intersect the downhill rays with the local rising terrain.
    t = np.deg2rad(64)
    up = (yy - 320) / 768
    dx, dy, dz = (
        (xx - 512) / 768,
        np.sin(t) - up * np.cos(t),
        np.cos(t) + up * np.sin(t),
    )
    z = terrain.height(-38, -122) * 100 + 160
    lo, hi = 0, 2000
    for _ in range(19):
        d = (lo + hi) * 0.5
        x, y = -3800 + dx * d, -12200 + dy * d
        above = z - dz * d > (mask("height", x, y) * 255 - 24000) / 10
        lo, hi = np.where(above, d, lo), np.where(above, hi, d)
    assert np.max(d) < 1999
    return x.astype("f"), y.astype("f")


def ground(x, y, low):
    mud, cover, litter, path, bank = (mask(key, x, y) for key in terrain.MASKS)
    a, b = x, y
    n = []
    for k in (840, 389, 172, 137, 69, 32, 14):
        a, b = 0.8 * a - 0.6 * b, 0.6 * a + 0.8 * b
        n.append(noise(a, b, k) - 0.5)
    drift = (
        0.645
        + 0.194 * n[0]
        + 0.154 * n[1]
        + 0.137 * n[2]
        + 0.105 * n[4]
        + 0.075 * n[5]
        + 0.046 * n[6]
    )
    grain = 0.725 + 0.29 * n[3] + 0.19 * n[4] + 0.15 * n[5] + 0.135 * n[6]
    u, v = n[2] * 38 + n[4] * 5 + n[1] * 94, n[3] * 38 + n[5] * 5 + n[0] * 130
    bx, by = x - v, -y - u
    file = cache / "forest_floor_diff.jpg"
    floor = mix(
        sample(file, (x + u) / 164, (-y + v) / 164),
        sample(file, (0.8 * bx - 0.6 * by) / 107, (0.6 * bx + 0.8 * by) / 107),
        sat(0.5 + 0.82 * (n[4] - n[3])),
    )
    peat = sat((mud + path + 0.17 * grain - 0.08) / (0.86 + 0.3 * litter))
    damp = sat((mud + bank + 0.51 * path - 0.04) / 0.94)
    earth = mix(floor * (0.84, 0.63, 0.46), floor * (0.42, 0.32, 0.28), peat)
    moss = np.maximum(
        cover * (1 - 0.38 * sat((grain - 0.35) / 0.56)),
        (1 - 0.72 * sat((grain - 0.48) / 0.48)) * sat((0.74 - path) / 0.69),
    )
    moss *= 0.09 + 0.91 * sat((drift + cover * 0.11 - 0.61) / 0.18)
    green = sample(
        cache / "moss_diff.jpg",
        (0.6 * x - 0.8 * y + 1.55 * v) / 72,
        (-0.6 * y - 0.8 * x + 1.55 * u) / 72,
    ) * (
        0.646,
        0.821,
        0.1782,
    )
    footprint = np.maximum(
        *[np.hypot(a, b) for a, b in zip(np.gradient(x), np.gradient(y))]
    )
    green = mix(
        green, np.array([0.214, 0.251, 0.020]), 0.8 * sat((footprint - 0.8) / 2.8)
    )
    gravel = sat((0.61 - drift) / 0.13) * sat((0.8 - path) / 0.74)
    rock = (
        np.mean(floor, axis=2, keepdims=True) * 1.12
        if low
        else sample(
            root / "art-source/export/plants/hain/T_Wegstein.png", bx / 172, by / 172
        )
    )
    n = 0.5 + 0.29 * n[1] + 0.15 * n[3] + 0.09 * n[5]
    earth = mix(
        earth, floor * (0.99, 0.77, 0.47), sat((litter * 0.31 + n - 0.48) / 0.23)
    )
    earth = mix(earth, rock * (0.46, 0.41, 0.35), gravel)
    rgb = mix(earth, green, moss)
    shade = sat(((mask("height", x, y) * 255 - 24000) / 10 - 1600) / 1000) * (
        0.96 - 0.49 * sat((drift - 0.49) / 0.23)
    )
    rgb = mix(rgb, rgb * (0.18, 0.35, 0.29), shade)
    rgb = mix(rgb, rgb * (0.48, 0.55, 0.57), damp)
    f = sat((path - 0.42) / 0.54)
    return Image.fromarray(
        srgb(mix(rgb, floor * (0.54, 0.35, 0.20), 0.37 * f * f * (3 - 2 * f)))
    )


for eye in (False, True):
    x, y = camera(eye)
    ref = Image.open(cache / ("ground-eye.png" if eye else "ground.png"))
    panel = Image.new("RGB", (3088, ref.height), (18, 16, 15))
    for i, im in enumerate([ref, ground(x, y, False), ground(x, y, True)]):
        panel.paste(im, (1032 * i, 0))
    name = "Bodenmaterial-Augenhoehe" if eye else "Bodenmaterial"
    panel.save(root / f"_bmad-output/pflanzen/bilder/{name}.webp", quality=96)
