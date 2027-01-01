"""Orisune. The same seed, outline and order of subdivisions as the core map."""

from itertools import pairwise
from math import floor
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

SHORES = [
    [
        [31, 117],
        [96, 53],
        [159, 87],
        [229, 50],
        [279, 82],
        [327, 103],
        [354, 167],
        [280, 193],
        [268, 260],
        [235, 279],
        [210, 231],
        [167, 213],
        [147, 171],
        [78, 167],
    ],
    [
        [280, 278],
        [341, 239],
        [397, 286],
        [357, 334],
        [365, 397],
        [298, 465],
        [270, 416],
        [253, 342],
        [225, 317],
    ],
    [
        [434, 131],
        [478, 87],
        [568, 113],
        [642, 63],
        [748, 79],
        [786, 120],
        [895, 129],
        [910, 190],
        [814, 179],
        [778, 212],
        [713, 237],
        [685, 295],
        [626, 240],
        [602, 178],
        [561, 213],
        [495, 180],
        [490, 149],
    ],
    [
        [532, 326],
        [565, 301],
        [619, 333],
        [662, 395],
        [594, 458],
        [529, 415],
        [477, 420],
        [446, 375],
    ],
    [
        [758, 347],
        [820, 284],
        [881, 327],
        [931, 390],
        [903, 452],
        [844, 422],
        [802, 441],
        [799, 399],
    ],
    [[107, 311], [152, 286], [166, 305], [134, 335], [89, 341]],
    [[377, 87], [417, 59], [442, 77], [413, 104]],
    [[706, 368], [727, 358], [736, 401], [708, 396]],
]
DEST = Path(__file__).resolve().parents[2] / "export/world/passage"


def polygons():
    seed = 73

    def segment(a, b, n):
        nonlocal seed
        if n == 0:
            yield a
            return
        seed = (seed * 1664525 + 1013904223) % 2**32
        f = (seed / 2**32 - 0.5) * 0.71
        x, y = a
        u, v = b
        m = (
            floor((x + u) / 2 + (v - y) * f + 0.5),
            floor((y + v) / 2 - (u - x) * f + 0.5),
        )
        yield from segment(a, m, n - 1)
        yield from segment(m, b, n - 1)

    for coast in SHORES:
        yield [
            point for a, b in pairwise(coast + coast[:1]) for point in segment(a, b, 3)
        ]


def build():
    land = Image.new("L", (1920, 1080))
    draw = ImageDraw.Draw(land)
    for poly in polygons():
        draw.polygon([(2 * x, 2 * y) for x, y in poly], fill=255)
    land = land.resize((960, 540), Image.Resampling.LANCZOS)
    mask = np.array(land, dtype="f") / 255
    rng = np.random.default_rng(551)

    def noise(n):
        return np.asarray(
            Image.fromarray(rng.normal(size=(n, 2 * n)).astype("f")).resize(land.size)
        )

    h = sum(noise(k) * (0.63**i) for i, k in enumerate([8, 24, 52, 94, 180, 422]))
    shelf = np.asarray(land.filter(ImageFilter.GaussianBlur(10)), dtype="f") / 255
    water = (
        np.array([19, 49, 66])
        + shelf[:, :, None] * [47, 123, 118]
        + h[:, :, None] * [5, 9, 13]
    )
    soil = np.array([79, 112, 86]) + np.clip(h[:, :, None] + 0.75, 0, 2.4) * [
        42,
        24,
        10,
    ]
    rock = np.clip(h - 1.6, 0, 1)[:, :, None]
    soil = soil * (1 - rock) + rock * [225, 219, 177]
    color = water * (1 - mask[:, :, None]) + soil * mask[:, :, None]
    seaice = np.clip((np.abs(np.arange(540)[:, None] - 270) - 222 + 6 * h) / 30, 0, 1)[
        :, :, None
    ]
    color = color * (1 - seaice) + seaice * [181, 209, 204]
    DEST.mkdir(exist_ok=True)
    Image.fromarray(np.uint8(np.clip(color, 0, 255))).save(
        DEST / "Orisune_C.png", compress_level=9
    )


if __name__ == "__main__":
    build()
