"""Generate metric relief masters, then sample the fields for game materials."""

import json
import sys
from pathlib import Path

import cv2 as cv
import numpy as np

cv.setNumThreads(2)
base = Path(sys.argv[1])
out = base / "spiel"
high = base / "hoch"
for p in (out, high):
    p.mkdir(exist_ok=True, parents=True)
rng = np.random.default_rng(411)


def sat(x):
    return np.clip(x, 0, 1)


def save(name, x):
    cv.imwrite(
        str(out / (name + ".png")),
        np.clip(x[..., [2, 1, 0, 3] if x.shape[-1] == 4 else [2, 1, 0]], 0, 255).astype("uint8"),
    )


def resize(x, n):
    return cv.resize(x, (n, n), interpolation=cv.INTER_AREA if n < x.shape[0] else cv.INTER_CUBIC)


def blur(x, s):
    return cv.GaussianBlur(x, (0, 0), s)


def noise(n, k):
    return resize(rng.standard_normal((k, k), dtype="float32"), n)


def scan(name, n, f):
    return (
        resize(
            cv.imread(str(base / "scans" / f"{name}_{f}.jpg"), 1 if f == "Diffuse" else 0), n
        ).astype("float32")
        / 255
    )


def fractures(n, wall):
    lines = np.zeros((n, n), "uint8")

    def split(a, b, depth=7):
        a, b = np.array(a), np.array(b)
        if not depth:
            return [a, b]
        mid = (a + b) * 0.5 + rng.normal(0, 0.098, 2) * np.linalg.norm(a - b)
        return split(a, mid, depth - 1)[:-1] + split(mid, b, depth - 1)

    def crack(a, b, w):
        pts = np.int32(np.array(split(a, b)) * n)
        cv.polylines(lines, [pts], False, 255, w)
        for t in (24, 87):
            cv.polylines(
                lines,
                [np.int32(split(pts[t], pts[t] + rng.normal(0, n * 0.047, 2), 5))],
                False,
                255,
                1,
            )

    if wall:
        crack((0.53, 0.61), (0.27, 0), 6)
        crack((0.53, 0.61), (0.503, 1), 4)
        crack((0.53, 0.61), (0.67, 0.42), 3)
        pts = [
            [0.481, 0.52],
            [0.502, 0.455],
            [0.536, 0.502],
            [0.551, 0.55],
            [0.51, 0.694],
            [0.498, 0.566],
        ]
        border = [pt for a, b in zip(pts, pts[1:] + pts[:1]) for pt in split(a, b, 5)]
        cv.fillPoly(lines, [np.int32(np.array(border) * n)], 255)
    else:
        crack((0, 0.63), (0.65, 0.77), 4)
        crack((0.56, 0.75), (0.84, 1), 5)
        crack((0.56, 0.75), (0.72, 0.5), 2)
    return cv.distanceTransform(255 - lines, cv.DIST_L2, 5) * 6 / n


def bake(key, name, n, span, relief):
    print(key, flush=True)
    N = 2 * n
    d = scan(name, N, "Displacement")
    d = (d - d.mean()) / (d.std() + 0.0001)
    h = d * relief
    colour = scan(name, N, "Diffuse")[:, :, ::-1]
    gloss = scan(name, N, "Rough")
    lum = colour.mean(2)
    tint = np.clip(lum / lum.mean(), 0.2, 1.8)
    rough = 0.67 + (gloss - gloss.mean()) * 0.55
    if key in ["Wall", "Floor"]:
        wall = key == "Wall"
        u, v = np.meshgrid(
            np.arange(N, dtype="float32") * 6 / N, np.arange(N, dtype="float32") * 6 / N
        )
        v = 6 - v
        # Hollowed joints, relief flaking around a jagged split and worn walking line.
        a = np.abs((u + (0 if wall else (v // 1.2 % 2) * 0.75) + 0.75) % 1.5 - 0.75)
        b = np.abs((v + 0.6) % 1.2 - 0.6)
        joint = np.minimum(a, b)
        dist = fractures(N, wall)
        weather = noise(N, 95) * 0.009 + noise(N, 390) * 0.005 + d * 0.003
        chip = sat(1 - (dist - weather) / 0.034)
        seam = sat(1 - (joint - 0.002 - weather * 0.26) / 0.016)
        opening = sat(1 - (dist - weather * 0.17) / 0.009)
        walk = 0 if wall else np.exp(-(((v - 3.85) / 0.64) ** 2)) * sat(joint * 6)
        h = h * (1 - 0.63 * walk) - 0.018 * seam - 0.023 * chip - 0.029 * opening + chip * d * 0.003
        stain = sat(0.7 - joint * 3 + weather * 13) + sat(1 - v * 1.7)
        if wall:
            stain += sat(1.3 - np.abs(u - 4.57) * 1.95) * np.exp(-(((v - 1.6) / 0.6) ** 2)) * 1.5
        scale = 1 - 0.16 * stain - 0.24 * chip - 0.28 * opening - 0.3 * seam
        colour = (0.43 * tint + 0.57)[:, :, None] * (
            [0.75, 0.71, 0.61] if wall else [0.54, 0.525, 0.48]
        ) * scale[:, :, None] + (colour - lum[:, :, None]) * 0.42
        rough = 0.84 + gloss * 0.10 - 0.19 * walk - 0.09 * stain
    elif key == "Wood":
        colour = colour * 1.21
        y, x = np.mgrid[:N, :N] / N
        oil = sat(1.6 - ((x - 0.32) ** 2 + (y - 0.53) ** 2) * 95 + noise(N, 60) * 0.26)
        colour *= 1 - 0.48 * oil[:, :, None]
        rough -= oil * 0.18
    elif key in ("Fabric", "Wipe"):
        colour = (0.34 + 0.31 * tint[:, :, None]) * np.array([0.84, 0.85, 0.82])
        rough += 0.21
        if key == "Wipe":
            stain = sat(0.27 + noise(N, 6) * 0.31 + noise(N, 72) * 0.084 + d * 0.048)
            colour *= 1 - stain[:, :, None] * [0.63, 0.69, 0.78]
            rough -= 0.21 * stain
    elif key == "Patch":
        # Heat tint at weld and oxide running down from the eight washers.
        y, x = np.mgrid[:N, :N] / N
        x, y = x * span - 0.4, (1 - y) * span + 1.93
        run = np.zeros_like(x)
        for cx in (-0.210, 0.058, 0.148, 0.416):
            for cy in (2.125, 2.715):
                s = cy - y
                run += (
                    np.exp(-(((x - cx - 0.003 * np.sin(s * 40)) / 0.019) ** 2))
                    * sat(1 - s * 4)
                    * sat(s * 37 + 1)
                )
        burn = np.exp(-(((x - 0.103) / 0.044) ** 2))
        rust = sat((0.87 - tint) * 1.83 + run * 0.85 + noise(N, 23) * 0.103)
        colour = (0.52 + 0.48 * tint[:, :, None]) * [0.49, 0.534, 0.514]
        colour = colour * (1 - rust[:, :, None]) + rust[:, :, None] * [0.532, 0.259, 0.109]
        colour *= 1 - burn[:, :, None] * [0.48, 0.46, 0.153]
        rough += 0.19 * rust - 0.17 * burn
    else:
        # Neutral channel for different alloys, coatings, paper and wax.
        k = 0.31 if key == "Steel" else 0.125
        colour = np.repeat((0.76 * (1 - k + k * tint))[:, :, None], 3, axis=2)
        if key == "Steel":
            rust = sat((0.67 - tint) * 1.48)
            colour *= 1 - rust[:, :, None] * [0.23, 0.51, 0.69]
        rough -= 0.08
        if key == "Grain":
            h += noise(N, 390) * 0.000062
            colour *= 1 + noise(N, 402)[:, :, None] * 0.056
    h = h.astype("float32")
    np.save(high / (key + ".npy"), h)
    # Derivatives of the high surface, in metres. Image rows grow toward -V.
    x = cv.Sobel(h, cv.CV_32F, 1, 0) * N / (8 * span)
    y = cv.Sobel(h, cv.CV_32F, 0, 1) * N / (8 * span)
    vec = resize(np.dstack((-x, -y, np.ones_like(h))), n)
    normal = vec / np.linalg.norm(vec, axis=2, keepdims=True)
    diff = (h - blur(h, 2.1)) / relief
    cavity = (h - blur(h, 7)) / relief
    channels = np.dstack(
        (sat(1 + 0.26 * cavity), sat(0.5 + 0.32 * diff), sat(0.56 + 0.085 * h / relief), sat(rough))
    )
    save(key + "_C", resize(colour.astype("float32"), n) * 255)
    save(key + "_DX", 127.5 + 127.5 * normal)
    save(key + "_ACTR", resize(channels, n) * 255)
    return {"size": n, "metres": span, "relief": relief}


data = {}
for row in [
    ("Wall", "chipped_concrete", 2048, 6, 0.0019),
    ("Floor", "concrete_floor_damaged_01", 2048, 6, 0.0015),
    ("Wood", "wood_table_worn", 1024, 1.52, 0.00043),
    ("Steel", "rusty_metal_02", 1024, 1.24, 0.00026),
    ("Fabric", "denim_fabric_04", 512, 0.3, 0.00024),
    ("Patch", "rusty_metal_02", 1024, 1.0, 0.00036),
    ("Wipe", "denim_fabric_04", 512, 0.452, 0.00017),
    ("Grain", "rusty_metal_02", 512, 0.26, 0.000034),
]:
    if row[0] == "Patch":
        rng = np.random.default_rng(42)
    data[row[0]] = bake(*row)
(out / "maps.json").write_text(json.dumps(data, indent=2))
