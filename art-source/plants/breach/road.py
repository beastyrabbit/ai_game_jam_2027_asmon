from math import pi

import numpy as np
from numpy import cos, exp, sin

from breach.common import (
    R,
    grid,
    ground,
    height,
    material,
    mesh,
    patch,
    rng,
    rock,
    rod,
    xyz,
)

soil = material("Boden", baked=True, scale=18)
slab = material("Platten", (1.56, 1.42, 1.27), baked=True, scale=8)
stone = material("Bruch", (1.18, 1.11, 1.04), scan="chipped_concrete", bump=0.027)
grit = material("Kies", (1.52, 1.3, 1.12), scan="gravel_stones", bump=0.008)
rust = material(
    "Armierung", (0.31, 0.24, 0.21), 0.73, 0.34, scan="rusty_metal_02", bump=0.004
)
lichen = material("Flechten", (1.02, 1.34, 0.62), scan="mossy_rock", bump=0.013)
moss = material("Moos", (0.114, 0.162, 0.032), scale=256, bump=0.004)
water = material("Regen", (0.037, 0.061, 0.041), 0.084, scale=15, bump=0.00028)
grit["aggregate"] = stone["aggregate"] = True
bs = water.node_tree.nodes["Principled BSDF"]
bs.inputs["IOR"].default_value = 1.333
bs.inputs["Coat Weight"].default_value = 0.59
bs.inputs["Transmission Weight"].default_value = 0.32
u, v = grid(1250, 1250)
x = 8 * u - 4
y = 8 * v - 4
patch("Fahrspuren", xyz(x, y, ground(x, y)), soil, u, v)


def edge(y):
    return (
        0.14
        + 0.116 * y
        + 0.081 * sin(y * 5)
        + 0.07 * sin(13 * y)
        + 0.036 * sin(y * 42)
        + 0.026 * sin(y * 114)
        + 0.012 * sin(y * 213)
        - 1.44 * exp(-(((y + 0.73) / 0.67) ** 4))
        - 0.33 * exp(-(((y - 1.94) / 0.28) ** 2))
    )


def slope(x, y, j):
    return (
        0.068
        + [0.014, -0.023, 0.008, -0.013][j]
        + [0.019, -0.034, 0.014, -0.018][j] * (x + 0.8)
        + 0.013 * sin(y * 3)
    )


for j in range(4):
    for k in range(2):
        u, v = grid(390, 360)
        y = j * 2 - 3.98 + v * 1.95 + 0.061 * sin(u * 4 + j) * sin(v * pi)
        a = -2.19 + 0.057 * y + 0.022 * sin(14 * y) + 0.012 * sin(112 * y)
        x = -4 + (a + 4 - 0.012) * u if not k else a + 0.014 + (edge(y) - a - 0.014) * u
        y += 0.021 * sin(x * 8.9) + 0.009 * sin(x * 56)
        U = x / 8 + 0.5
        Vv = y / 8 + 0.5
        z = slope(x, y, j) + height("Platten", U, Vv)
        rim = np.minimum(np.minimum(u, 1 - u), np.minimum(v, 1 - v))
        z -= 0.014 * exp(-rim * 75) * (
            0.94 + 0.42 * sin(x * 84 + y * 118)
        ) + 0.006 * exp(-rim * 27) * sin(143 * y + x * 105)
        p = xyz(x, y, z)
        patch("Scholle", p, slab, U, Vv)
        ring = np.concatenate([p[0, :-1], p[:-1, -1], p[-1, :0:-1], p[::-1, 0]])
        s, t = grid(len(ring) - 1, 28)
        a, b, c = ring.T
        rough = (
            0.003 * sin(216 * a + 132 * b + 41 * t)
            + 0.004 * sin(84 * a - 134 * b - 18 * t)
            + 0.002 * sin(844 * b + 71 * t)
        )
        r = rough * sin(pi * t)
        patch(
            "Bruchkante",
            xyz(a + r, b + r * 0.6, c - 0.225 * t + 0.42 * r),
            stone,
            s,
            t,
            reverse=True,
        )
        mesh(
            "Unterseite",
            np.vstack((ring - [0, 0, 0.225], ring.mean(0) - [0, 0, 0.225])),
            [(i + 1, i, len(ring)) for i in range(len(ring) - 1)],
            stone,
            smooth=False,
        )
        if k:
            for _ in range(330):
                a, b, c = rng.choice(p[:, -1])
                h = R(0.003, 0.024)
                rock(
                    (a + 0.0015, b, c - R(0.014, 0.146)),
                    (h * 0.94, h * 1.28, h * 0.73),
                    rng.choice([grit, stone, grit]),
                )
        for _ in range(53):
            a, b, c = rng.choice(p[-1])
            r = R(0.009, 0.049)
            if sin(a * 5 + j) > 0.12:
                rock((a, b + 0.016, c - 0.007), (r, r * 0.75, r * 0.46), moss)
# Flooded break between the torn concrete and the churned shoulder.
u, v = grid(110, 24)
a = u * 2 * pi
patch(
    "Schlagloch",
    xyz(
        -0.67 + v * cos(a) * 0.95,
        -0.74 + 0.78 * v * sin(a),
        -0.061 + 0.00022 * sin(32 * v),
    ),
    water,
    u,
    v,
    reverse=True,
)
for j in range(6):
    y = -1.24 + j * 0.205
    a = float(edge(y)) - 0.14
    length = R(0.29, 0.78)

    def bar(t, a=a, length=length, y=y, j=j):
        return (
            a + length * t,
            y + 0.036 * sin(t * 4 + j),
            -0.002 + 0.036 * sin(t * 4 + j) - 0.135 * t**3,
        )

    rod("Rippenstahl", [bar(t) for t in np.linspace(0, 1, 55)], 0.0105, rust, 12)
    rod(
        "Walzrippen",
        [
            (x, y + 0.0105 * cos(t * length * 387), z + 0.0105 * sin(t * length * 387))
            for t in np.linspace(0, 1, 420)
            for x, y, z in [bar(t)]
        ],
        0.00105,
        rust,
        4,
    )
for i in range(830):
    y = R(-3.9, 3.9)
    x = min(3.9, edge(y) + rng.expovariate(2.6))
    r = 0.009 + 0.115 * rng.random() ** 3
    rock(
        (x, y, ground(x, y) + r * 0.14),
        (r, 0.73 * r, 0.61 * r),
        rng.choice([stone, grit, grit, grit]),
    )
