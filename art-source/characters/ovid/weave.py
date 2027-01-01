"""One repeating jacquard. R = satin motif, G = interlaced threads, B = worn areas."""

from math import cos, pi, sin
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

N = 1024
S = 2
tile = Image.new("L", (S * N,) * 2)
pen = ImageDraw.Draw(tile)


def curve(points, n=48):
    a, b, c, d = np.asarray(points)
    t = np.linspace(0, 1, n)[:, None]
    return (
        a * (1 - t) ** 3 + 3 * b * t * (1 - t) ** 2 + 3 * c * t * t * (1 - t) + d * t**3
    )


def stroke(points, thickness, color=240):
    path = np.array(points, dtype=float)
    for dx in (-1, 1):
        for dy in (-1, 0, 1):
            coords = (path * (dx, 1) + (512 - dx * offset, N * dy)) * S
            pen.line(
                list(map(tuple, coords)),
                fill=color,
                width=round(thickness * S),
                joint="curve",
            )


def leaf(points, w):
    line = curve(points)
    t = np.linspace(0, 1, len(line))
    x, y = np.gradient(line, axis=0).T
    v = np.stack((-y, x), axis=-1) / np.hypot(x, y)[:, None]
    v *= (np.sin(pi * t) ** 0.78 * (0.66 + 0.7 * t) * w)[:, None]
    for dx in (-1, 1):
        for dy in (-1, 0, 1):
            coords = (
                np.vstack((line + v, (line - v)[::-1])) * (dx, 1)
                + (512 - dx * offset, N * dy)
            ) * S
            pen.polygon(list(map(tuple, coords)), fill=227)
    stroke(line[:40], 6, 13)
    stroke(line[4:29], 2, 252)


for offset in (0, 512):

    def motif(path, offset=offset):
        return [(x, y + offset) for x, y in path]

    for d, w in ((0, 11), (17, 4)):
        stroke(
            curve(motif([(0, 38 + d), (65, 221 + d), (395, 197 + d), (420, 514)])), w
        )
        stroke(
            curve(motif([(420, 514), (398, 831 - d), (90, 794 - d), (0, 1062 - d)])), w
        )
    leaf(motif([(0, 816), (26, 671), (0, 568), (0, 299)]), 31)
    for i in range(3):
        y = 831 - i * 110
        h = 236 - i * 33
        leaf(
            motif(
                [
                    (3, y),
                    (40, y - h * 0.52),
                    (217 - i * 35, y - h * 0.59),
                    (204 - i * 36, y - h),
                ]
            ),
            46 - i * 6,
        )
    stroke(curve(motif([(7, 918), (63, 771), (343, 842), (359, 515)])), 9)
    stroke(curve(motif([(358, 515), (360, 226), (91, 282), (114, 462)])), 13)
    stroke(curve(motif([(114, 462), (130, 556), (271, 516), (242, 436)])), 13)
    leaf(motif([(241, 440), (224, 376), (156, 415), (179, 454)]), 23)
    leaf(motif([(344, 604), (297, 499), (333, 410), (285, 375)]), 30)
    for i in range(5):
        a = i * pi / 5 + 0.3
        stroke(
            motif([(88 * sin(a), 253 + 88 * cos(a)), (90 * sin(a), 255 + 90 * cos(a))]),
            14,
        )
    stroke(motif([(0, 122), (75, 226), (0, 327)]), 9)

    for i in range(3):
        leaf(
            motif(
                [
                    (248 + i * 41, 687 - i * 43),
                    (170 + i * 58, 650 - i * 25),
                    (288 + i * 26, 573 - i * 24),
                    (273 + i * 44, 501 - i * 20),
                ]
            ),
            16 + i * 3,
        )
    for i in range(3):
        leaf(
            motif(
                [
                    (116, 348),
                    (59 + i * 22, 307),
                    (65 + i * 20, 239),
                    (104 + 40 * i, 243 - i * 15),
                ]
            ),
            12 + i * 3,
        )
    stroke(curve(motif([(0, 71), (85, 267), (432, 206), (453, 528)])), 7)
    stroke(curve(motif([(453, 528), (401, 770), (166, 881), (0, 973)])), 7)

pattern = tile.resize((N, N), Image.Resampling.LANCZOS).filter(
    ImageFilter.GaussianBlur(2.4)
)
rng = np.random.default_rng(411)
y, x = np.indices((N, N), dtype=np.float32)


def noise(n):
    field = rng.normal(size=(n, n)).astype(np.float32)
    return np.asarray(
        Image.fromarray(np.tile(field, (3, 3))).resize(
            (3 * N, 3 * N), Image.Resampling.BICUBIC
        )
    )[N : 2 * N, N : 2 * N]


a = (x + noise(24) * 0.46) / 8
b = (y + noise(27) * 0.35) / 8
over = np.sin(pi * a) * np.sin(pi * b)
threads = (
    127
    + 76 * over
    + 18 * np.sin(pi * 2 * (a + b))
    + 13 * noise(236)
    + rng.normal(0, 11, x.shape)
)
wear = (
    100
    + 22 * noise(6)
    + 14 * noise(28)
    + 11 * noise(69)
    + 35 * np.maximum(0, noise(128) - 1.3)
)
control = np.dstack((np.asarray(pattern), threads, wear))
Image.fromarray(np.clip(control, 0, 255).astype("uint8")).save(
    Path(__file__).with_name("Jacquard.png"), optimize=True
)

# Herringbone couching with chain stitches, twisted selvage and raised knots.
v, u = np.mgrid[0:256, 0:512] / np.array([256, 512])[:, None, None]
d = np.abs(v - 0.5)
chevron = 2 * np.pi * (u * 4 + 1.25 * d)
thread = np.cos(2 * np.pi * (u * 32 + 10 * d) + 0.46 * np.cos(chevron))
chain = np.exp(-(((np.cos(chevron) - 0.27) / 0.34) ** 2))
knot = np.exp(-(((d - 0.30) / 0.035) ** 2)) * (0.5 + 0.5 * np.cos(2 * np.pi * u * 17))
rib = np.exp(-(((d - 0.412) / 0.052) ** 2))
edge = d > 0.356
h = np.where(
    edge,
    0.28 + 0.46 * rib + 0.16 * np.sin(2 * np.pi * (39 * u + v * 5)),
    0.29 + 0.27 * chain + 0.14 * thread + 0.45 * knot,
)
h += rng.normal(0, 0.028, h.shape)
Image.fromarray(np.uint8(255 * np.clip(h, 0, 1))).save(
    Path(__file__).with_name("Galloon.png")
)
