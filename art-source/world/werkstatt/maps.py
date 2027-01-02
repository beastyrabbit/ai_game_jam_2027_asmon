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
        if not wall:
            # Distinct chisel edge, rough exposed core, rare bright inclusions.
            grit = noise(N, 851)
            seam = sat((0.007 + weather * 0.091 - joint) * 840)
            chip = sat((0.022 + weather * 0.79 - dist) * 670)
            opening = sat((0.007 + weather * 0.207 - dist) * 800)
            h = d * relief * (1 - 0.56 * walk) - 0.012 * seam
            h += chip * (d * 0.002 + grit * 0.00173 - 0.011) - 0.026 * opening
        stain = sat(0.7 - joint * 3 + weather * 13) + sat(1 - v * 1.7)
        if wall:
            # The thin render delaminates farther back than the broken aggregate.
            grit = noise(N, 790)
            rim = sat((0.059 + weather * 1.21 - dist + 0.002 * grit) * 340)
            chip = sat((0.022 + weather - dist) * 570)
            opening = sat((0.007 + weather * 0.35 - dist) * 900)
            h = d * relief - 0.014 * seam - 0.012 * rim - 0.019 * chip - 0.036 * opening
            h += rim * (d * 0.002 + 0.0009 * grit) + chip * 0.003 * grit
            stain += sat(1.3 - np.abs(u - 4.57) * 1.95) * np.exp(-(((v - 1.6) / 0.6) ** 2)) * 1.5
            scale = (1 - 0.12 * stain - 0.18 * seam) * (
                1 - 0.18 * rim - 0.083 * chip
            ) + 0.045 * grit * rim
        else:
            scale = 1 - 0.16 * stain - 0.24 * chip - 0.28 * opening - 0.3 * seam
        # Aggregate is part of the exposed substrate, never a separate pebble cloud.
        aggregate = sat((noise(N, 465) - 1.44) * 2.4) * chip * (1 - opening)
        h += aggregate * 0.0016
        scale += aggregate * 0.127
        colour = (0.43 * tint + 0.57)[:, :, None] * (
            [0.75, 0.71, 0.61] if wall else [0.54, 0.525, 0.48]
        ) * scale[:, :, None] + (colour - lum[:, :, None]) * 0.42
        rough = 0.84 + gloss * 0.10 - 0.19 * walk - 0.09 * stain
    elif key == "Wood":
        # Unique 2.8 m map. Coordinates correspond to the actual wood and fixture positions.
        y, x = np.mgrid[:N, :N] / N
        x, y = x * span - 2.65, (1 - y) * span

        def spot(a, b, s, t):
            return np.exp(-(((x - a) / s) ** 2) - ((y - b) / t) ** 2)

        oil = sat(
            spot(-2.044, 0.51, 0.245, 0.21) * 1.25
            + spot(-0.245, 0.77, 0.111, 0.16)
            + spot(-1.51, 0.737, 0.09, 0.08)
            + 0.15 * noise(N, 61)
            - 0.09
        )
        wear = sat(
            spot(-1.178, 0.34, 0.853, 0.103)
            + spot(-1.42, 0.593, 0.382, 0.128) * 0.52
            + noise(N, 23) * 0.04
        )
        cuts = np.zeros((N, N), "uint8")
        for _ in range(336):
            a, b = rng.normal((-1.37, 0.52), (0.36, 0.111))
            off = rng.normal(0, 0.068, 2)
            cv.line(
                cuts,
                (round((a + 2.65) * N / span), round(N - b * N / span)),
                (round((a + off[0] + 2.65) * N / span), round(N - (b + off[1]) * N / span)),
                int(rng.integers(61, 251)),
                1,
                cv.LINE_AA,
            )
        nick = cuts.astype("float32") / 255
        colour = colour * (1.12 - 0.56 * oil + 0.21 * wear)[:, :, None] + nick[:, :, None] * [
            0.28,
            0.21,
            0.115,
        ]
        rough -= oil * 0.24 + 0.09 * wear
        h -= nick * 0.0016
    elif key == "Petition":
        from letters import ink

        mark = ink(N)
        colour = (0.903 + 0.024 * d - 0.88 * mark + 0.016 * noise(N, 24))[:, :, None] * [
            1,
            0.942,
            0.811,
        ]
        rough = 0.835 + 0.08 * gloss
    elif key == "Smoke":
        v, u = np.mgrid[:N, :N] / N
        x, z = 1.621 + (u - 0.5) * 1.6, (1 - v) * 1.6 + 0.95
        trail = np.zeros_like(z)
        for j in range(7):
            a = 1.621 - 0.609 + j * 0.2
            trail += np.exp(
                -(((x - a - 0.022 * np.sin(9 * z + j)) / 0.061) ** 2)
                - ((z - 1.54 - 0.09 * np.sin(j)) / 0.29) ** 2
            )
        soot = sat(
            (0.87 * trail + noise(N, 25) * 0.153 + noise(N, 195) * 0.084) * sat((z - 1.26) * 7)
        )
        colour = (0.42 + 0.18 * tint - 0.45 * soot)[:, :, None] * [0.43, 0.471, 0.414]
        rough = 0.54 + 0.397 * soot
    elif key == "Casting":
        y, x = np.mgrid[:N, :N] / N
        x, y = x * span - 2.244, (1 - y) * span + 1
        edge = (
            np.exp(-(((y - 1.318) / 0.02) ** 2))
            + np.exp(-(((abs(x + 2.044) - 0.117) / 0.026) ** 2)) * 0.74
        )
        scale = noise(N, 53) * 0.21 + noise(N, 201) * 0.17 + noise(N, 420) * 0.12
        loss = sat((edge * 0.52 + scale + 0.18 * d - 0.845) * 7)
        h += noise(N, 641) * 0.00019 - loss * 0.00049
        colour = (0.8 + 0.2 * tint[:, :, None]) * [0.485, 0.101, 0.048] * (
            1 - loss[:, :, None]
        ) + loss[:, :, None] * (0.31 + 0.16 * tint[:, :, None]) * [1, 0.965, 0.91]
        rough = 0.68 + 0.067 * d - 0.21 * loss
        save("Casting_M", resize(np.repeat(loss[:, :, None], 3, axis=2), n) * 223)
    elif key == "Machined":
        # Fine milling tracks. Avoid the broad oxidation of the forged tools.
        track = noise(N, N) * 0.24 + resize(rng.standard_normal((N, 5), dtype="float32"), N)
        scuff = sat(noise(N, 33) * 0.23 + noise(N, 157) * 0.085)
        h = relief * (0.52 * d + track * 0.68)
        colour = (0.63 + 0.043 * track + 0.027 * d - scuff * 0.105)[:, :, None] * [1, 0.989, 0.951]
        rough = 0.407 + 0.053 * track + 0.15 * scuff
    elif key == "Forged":
        scratch = np.zeros((N, N), "uint8")
        for i in range(267):
            start = rng.integers(0, N, 2)
            cv.line(
                scratch,
                start,
                start + rng.integers(-74, 75, 2),
                int(rng.integers(45, 241)),
                1,
                cv.LINE_AA,
            )
        scratch = scratch.astype("float32") / 255
        oil = sat(noise(N, 9) * 0.35 + 0.3 * noise(N, 34) - 0.185)
        colour = (0.625 * tint + 0.265 - 0.34 * oil + 0.49 * scratch)[:, :, None] * [
            0.58,
            0.567,
            0.527,
        ]
        rough = 0.545 + 0.08 * d - 0.24 * oil - 0.28 * scratch
        h -= scratch * 0.00011
    elif key in ("Fabric", "Wipe"):
        colour = (0.34 + 0.31 * tint[:, :, None]) * np.array([0.84, 0.85, 0.82])
        rough += 0.21
        if key == "Wipe":
            stain = sat(0.37 + noise(N, 6) * 0.46 + noise(N, 72) * 0.084 + d * 0.048)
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
        dist = abs(x - 0.103 + noise(N, 33) * 0.0019)
        burn = np.exp(-((dist / 0.023) ** 2))
        rust = sat((0.87 - tint) * 1.83 + run * 0.85 + noise(N, 23) * 0.103)
        colour = (0.52 + 0.48 * tint[:, :, None]) * [0.49, 0.534, 0.514]
        colour = colour * (1 - rust[:, :, None]) + rust[:, :, None] * [0.532, 0.259, 0.109]
        colour *= 1 - burn[:, :, None] * [0.61, 0.51, 0.125]
        colour *= 1 - np.exp(-(((dist - 0.026) / 0.009) ** 2))[:, :, None] * [0.041, 0.19, 0.41]
        rough += 0.19 * rust - 0.17 * burn
    else:
        # Neutral channel for different alloys, coatings, paper and wax.
        k = 0.16 if key == "Steel" else 0.105
        colour = np.repeat((0.76 * (1 - k + k * tint))[:, :, None], 3, axis=2)
        if key == "Steel":
            rust = sat((0.5 - tint) * 1.17)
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
    ("Wood", "wood_table_worn", 1024, 2.8, 0.00043),
    ("Steel", "rusty_metal_02", 1024, 1.24, 0.00026),
    ("Fabric", "denim_fabric_04", 512, 0.3, 0.00024),
    ("Patch", "rusty_metal_02", 1024, 1.0, 0.00036),
    ("Wipe", "denim_fabric_04", 512, 0.6, 0.00017),
    ("Casting", "rusty_metal_02", 512, 0.4, 0.00023),
    ("Forged", "rusty_metal_02", 512, 0.42, 0.000065),
    ("Petition", "denim_fabric_04", 1024, 1, 0.000011),
    ("Smoke", "rusty_metal_02", 512, 1.6, 0.000119),
    ("Machined", "rusty_metal_02", 256, 0.103, 0.000019),
    ("Grain", "rusty_metal_02", 512, 0.26, 0.000034),
]:
    if row[0] == "Patch":
        rng = np.random.default_rng(42)
    data[row[0]] = bake(*row)
(out / "maps.json").write_text(json.dumps(data, indent=2))
