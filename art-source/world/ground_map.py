"""Build the metre-based height and surface fields for the five paths in core.py."""

import itertools
import json
import struct
import sys
import zlib
from pathlib import Path

import numpy as np
from numpy import cos, hypot, sin
from terrain import EAST, MASKS, NORTH, ROOT, SOUTH, STEP, WEST, image_name

ROUTES = {
    "arrival": (8, [(-38, 230), (-38, 88)]),
    "road": (8, [(-38, 136), (-130, 173), (-171, 253)]),
    "bridge": (6, [(-38, 136), (-88, 201), (-171, 253)]),
    "mire": (
        5,
        [
            (0, -66),
            (-40, -132),
            (-12, -214),
            (-69, -275),
            (-36, -350),
            (2, -420),
            (85, -460),
        ],
    ),
    "hill": (6, [(66, 0), (152, -28)]),
}
# centre, radii, surface level, depth, extra meander
POOLS = [
    (92, -340, 70, 37, -16, 1.35, 2.1),
    (34, -196, 3, 33, -10.65, 0.32, 5),
    (-96, -225, 3, 22, -12.1, 0.38, 4),
    (109, -253, 4, 9, -12.75, 0.42, 1.8),
    (-111, -365, 5, 11, -14.3, 0.32, 1),
    (67, -122, 3, 10, -5.7, 0.35, 1.2),
]
X, Y = np.meshgrid(
    np.arange(WEST, EAST + 1, STEP, dtype=float),
    np.arange(NORTH, SOUTH - 1, -STEP, dtype=float),
)


def smooth(x):
    t = np.clip(x, 0, 1)
    return t * t * (3 - 2 * t)


def mix(a, b, t):
    return a + (b - a) * t


def distance(x, y, points):
    d = np.inf
    for (a, b), (c, e) in itertools.pairwise(points):
        dx, dy = c - a, e - b
        t = np.clip(((x - a) * dx + (y - b) * dy) / (dx * dx + dy * dy), 0, 1)
        d = np.minimum(d, hypot(x - a - dx * t, y - b - dy * t))
    return d


def png(name, values, bits):
    def chunk(key, b):
        return (
            struct.pack(">I", len(b)) + key + b + struct.pack(">I", zlib.crc32(key + b))
        )

    h, w = values.shape
    header = struct.pack(">IIBBBBB", w, h, bits, 0, 0, 0, 0)
    assert values.min() >= 0 and values.max() < 2**bits
    data = b"".join(
        b"\0" + row.tobytes() for row in values.astype(">u2" if bits == 16 else "u1")
    )
    (ROOT / image_name(name)).write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", header)
        + chunk(b"IDAT", zlib.compress(data, 9))
        + chunk(b"IEND", b"")
    )


def roots(items):
    result = np.zeros_like(X)
    for r in items:
        if "original" not in r:
            continue
        x, y, _ = r["cm"]
        x, y = x / 100, -y / 100
        i, j = round((x - WEST) / STEP), round((NORTH - y) / STEP)
        s = np.s_[j - 5 : j + 6, i - 5 : i + 6]
        d = hypot(X[s] - x, Y[s] - y)
        k = r["scale"][2]
        result[s] = np.maximum(
            result[s], (0.17 + 0.16 * k) * smooth((4 + 3 * k - d) / 4)
        )
    return result


def noise(span, seed):
    """Irregular catchments, sampled in metres, independent of plant order."""
    a, b = (X - WEST) / span, (NORTH - Y) / span
    i, j = a.astype(int), b.astype(int)
    f = np.random.default_rng(seed).uniform(-1, 1, (j.max() + 2, i.max() + 2))
    t = smooth(a - i)
    return mix(
        mix(f[j, i], f[j, i + 1], t),
        mix(f[j + 1, i], f[j + 1, i + 1], t),
        smooth(b - j),
    )


def escarpments(items, x, y, fine):
    # Offset the drainage divide before cutting the steep faces into it.
    u = x + 7 * noise(31, 14) + 1.8 * fine
    v = y + 10 * noise(38, 19) + 1.3 * noise(8, 29)
    basin = noise(54, 7) + 0.53 * noise(24, 33) + 0.14 * fine
    z = 2.25 * basin + 3.9 * smooth((basin + 0.14) / 0.49) - 0.95
    # Strike, half span, rise. Broad shelves alternate with narrow broken
    # outcrops and low cuts either side of the road to the dead tree.
    for spine, radius, rise in (
        ([(-185, 133), (-145, 153), (-103, 148)], 17, 7.5),
        ([(-129, 188), (-116, 196), (-95, 183)], 12, 5.7),
        ([(-180, 214), (-160, 202)], 13, -4.7),
        ([(-121, 251), (-70, 265), (-40, 285)], 29, 6.1),
        ([(98, 14), (115, 3), (150, -8)], 17, 7.8),
        ([(94, -43), (123, -35)], 15, -4.9),
        ([(-162, -102), (-84, -104), (-39, -91)], 22, 7.6),
        ([(9, -112), (44, -94), (106, -83)], 17, 6.2),
        ([(-58, -150), (-28, -147), (7, -155)], 13, 7.3),
        ([(-149, -179), (-91, -198), (-46, -186)], 21, -4.3),
        ([(79, -175), (110, -158), (175, -171)], 31, 7.9),
        ([(-27, -229), (-5, -251), (42, -244)], 18, 6.8),
        ([(-156, -285), (-82, -253), (-61, -236)], 19, 7.4),
        ([(-35, -272), (-17, -302)], 16, -4.8),
        ([(-130, -351), (-86, -329), (-67, -343)], 24, 5.9),
        ([(-12, -363), (15, -398)], 14, 6.5),
        ([(-76, -427), (7, -454)], 21, 7.4),
        ([(60, -419), (113, -408), (176, -421)], 14, 5.8),
    ):
        d = distance(u, v, spine) / radius
        z = mix(z, rise + 0.74 * basin, smooth((1.2 - d) / 0.94))
    # Root collars and short earth banks under the larger stands.
    collars = roots(items)
    return np.clip(z + 0.37 * fine + 3.1 * collars, -5.7, 8.6)


def build(items):
    x, y = X, Y
    ramp = np.clip((y - 88) * 8 / 102, 0, 8)
    mire = np.interp(
        -y, [82, 132, 214, 275, 350, 420, 460], [-0.025, -5, -11, -13, -14, -13, -12]
    )
    north = np.interp(y, [88, 150.48, 173, 201, 253, 320], [0, 4.9, 6, 8, 10, 13])
    hill = np.clip((x - 82) / 70, 0, 1.6) * 8 * smooth((115 - abs(y + 20)) / 75)
    base = np.where(y > 88, north, mire) + hill
    grain = noise(4, 17)
    wash = noise(19, 21) + 0.24 * grain
    fine = noise(9, 41)
    channels = smooth((0.31 - abs(wash)) / 0.31) * smooth((-y - 80) / 60)
    relief = escarpments(items, x, y, fine) - 0.24 * channels
    road = np.minimum.reduce([distance(x, y, p) - w / 2 for w, p in ROUTES.values()])
    # Keep one full triangle beyond the walking width on the road grade.
    z = base + mix(0.035 - 0.012 * grain, relief, smooth((road - 3) / (9 + 3 * fine)))
    z = mix(z, -12, smooth((43 - hypot(x - 85, y + 460)) / 17))
    bank = np.zeros_like(x)
    for a, b, rx, ry, level, depth, wave in POOLS:
        q = y - b
        d = (hypot((x - a - wave * sin(q * 0.22)) / rx, q / ry) - 1) * min(rx, ry)
        if rx > 20:
            d += 1.3 * sin(x * 0.13 + y * 0.22) + 0.72 * cos(y * 0.36 - x * 0.2)
        basin = level + np.clip(d * 0.19, -depth, 0.68)
        z = mix(z, basin, smooth((12 - d) / 10))
        # Keep dry gullies below water level behind a continuous earth bank.
        z = mix(z, np.maximum(z, basin), smooth((17 - d) / 9))
        bank = np.maximum(bank, smooth((4 - abs(d)) / 3))
    # Keep the low view from the terrace through to the far lake. Leave
    # broken shoulders either side of the sight line instead of a trench.
    axis = 92 * (-y - 21) / 319
    limit = 25.65 - 41.65 * (-y - 21) / 319 - 1.4
    z = mix(
        z,
        np.minimum(z, limit + 0.035 * (x - axis) ** 2),
        smooth((y + 322) / 17) * smooth((-y - 140) / 40),
    )
    # Existing architecture owns all walking and collision surfaces in these rectangles.
    for dx, dy, target in [
        (np.maximum(-90 - x, x - 66), np.maximum(-66 - y, y - 88), -0.025),
        (abs(x) - 12, np.maximum(-82 - y, y + 66), -0.025),
        (np.maximum(66 - x, x - 82), abs(y) - 10, -0.025),
        (abs(x + 38) - 36, np.maximum(88 - y, y - 230), ramp),
    ]:
        z = mix(
            z, target, smooth((15 - hypot(np.maximum(0, dx), np.maximum(0, dy))) / 15)
        )
    # Keep the north foundation flush to the outside of the wall.
    z[(y == 88) & (x >= -90) & (x <= 66) & ((x < -74) | (x > -2))] = -0.025
    # Eroded rim. Its steep inner band continues around all four corners.
    edge = np.minimum.reduce([x - WEST, EAST - x, y - SOUTH, NORTH - y])
    # Uneven ridges with broad saddles. Blend the underlying grade
    # across the steep band to keep gullies inside the boundary.
    spur = noise(71, 23)
    lip = 12.6 + 4.9 * spur + 1.4 * wash
    shoulder = smooth((39 + 14 * wash - edge) / 25)
    z = mix(z, np.minimum(16, base + 2.7 * fine + 7 * spur), shoulder)
    crest = np.minimum(z + lip + 3.7 * smooth((fine + 0.6) / 1.3), 39.5)
    z = mix(z, crest, smooth((13 - edge) / 7))

    path = smooth((1.5 - road + 0.28 * grain) / 2.3)
    mud = np.clip(
        0.24
        + 0.23 * wash
        + 0.13 * grain
        + 0.39 * channels
        + 0.22 * smooth((-y - 80) / 110),
        0.06,
        0.9,
    )
    moss = np.clip(0.5 + 0.32 * cos(0.09 * x + 0.06 * y) + 0.16 * grain, 0.03, 0.91)
    free = (1 - bank) * (1 - path)
    weights = [
        free * mud,
        free * (1 - mud) * moss,
        free * (1 - mud) * (1 - moss),
        path * (1 - bank),
        bank,
    ]
    ROOT.mkdir(exist_ok=True, parents=True)
    png("height", np.rint(z * 1000) + 24000, 16)
    total = np.zeros_like(x)
    for k, m in zip(MASKS, weights, strict=True):
        png(k, np.rint((total + m) * 255) - np.rint(total * 255), 8)
        total += m
    print("elevation", z.min(), z.max(), "grid", z.shape)


if __name__ == "__main__":
    build(json.loads(Path(sys.argv[1]).read_text())["instances"])
