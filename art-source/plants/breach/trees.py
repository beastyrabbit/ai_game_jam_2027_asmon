from math import pi

import numpy as np
from numpy import cos, exp, sin

from breach.common import R, grid, ground, height, material, patch, rng, rock, rod, xyz
from breach.road import lichen, moss, stone

bark = material("Borke", (1.23, 1.14, 1.06), baked=True, scale=12)
cap = material(
    "Schichtpilz", (0.46, 0.19, 0.057), 0.54, scale=87, bump=0.00072, trans=0.16
)
rimcap = material(
    "Porensaum", (0.85, 0.61, 0.32), 0.73, scale=261, bump=0.00036, trans=0.21
)
pore = material("Lamellen", (0.42, 0.27, 0.12), 0.8, scale=180)
tx, ty = 1.84, 1.16


def skin(a, z):
    return (
        0.46
        + 0.078 * cos(7 * a + 0.74 * z)
        + 0.039 * sin(12 * a - 0.68 * z)
        + (0.29 + 0.14 * cos(a * 5 + z)) * exp(-1.69 * z)
        + 0.072 * sin(3 * a + z)
        + 0.022 * sin(a * 22 + z * 2.7)
    )


def trunk(a, z):
    u = a / (2 * pi)
    v = (z + 0.16) / 3.35
    r = skin(a, z) + 1.55 * height("Borke", u % 1, v % 1)
    return xyz(tx + r * cos(a) + 0.045 * z, ty + r * sin(a), z)


u, v = grid(864, 780)
patch("Stamm", trunk(u * 2 * pi, v * 4.8 - 0.16), bark, u, v * 4.8 / 3.35)
# Buttresses flatten under load. Their terminal roots run below the sampled soil.
for j in range(10):
    a = j * 2 * pi / 10
    length = R(1.05, 1.84)
    u, t = grid(116, 260)
    angle = a + 0.16 * sin(t * 6 + j)
    sweep = t * length + 0.31
    x = tx + cos(angle) * sweep
    y = ty + sin(angle) * sweep
    theta = (u - 0.5) * pi * 1.35
    r = (0.235 + 0.028 * sin(6 * theta + 11 * t) + 0.98 * height("Borke", u, t)) * (
        1 - t
    ) ** 0.81
    z = 0.052 + 0.98 * exp(-5.3 * t) + 0.084 * sin(9 * t + j) - 0.19 * t
    patch(
        "Brettwurzel",
        xyz(
            x - sin(angle) * sin(theta) * r,
            y + cos(angle) * sin(theta) * r,
            z + cos(theta) * r * (1.97 - t),
        ),
        bark,
        u,
        t,
        reverse=True,
    )
for j in range(110):
    a = R(2.6, 6.1)
    z = R(0.28, 1.86)
    if sin(6 * a + z * 5) < 0.2:
        continue
    for _ in range(10):
        aa, zz = a + R(-0.12, 0.12), z + R(-0.066, 0.066)
        p = trunk(aa, zz)
        r = R(0.004, 0.033)
        o = rock(p, (r * 0.33, r, r * R(0.31, 1.4)), rng.choice([lichen, moss, lichen]))
        # A scalloped thallus follows the relief and lifts only at its margin.
        u0, t0 = grid(40, 8)
        ang = u0 * 2 * pi
        spread = t0 * r * (1 + 0.19 * sin(ang * 7 + zz * 13) + 0.09 * sin(ang * 17))
        aa1 = aa + spread * cos(ang) / skin(aa, zz)
        zz1 = zz + spread * sin(ang)
        vv = (
            trunk(aa1, zz1)
            + xyz(cos(aa1), sin(aa1), 0)
            * (0.0019 + 0.0014 * sin(ang * 9) * t0 + 0.003 * t0**3)[..., None]
        )
        patch("Thallus", vv, lichen, u0, t0, reverse=True)
        o.scale = (r * 0.095, r * 0.29, r * 0.22)
        o.rotation_euler = (0, 0, aa)
for j in range(21):
    a = R(3.21, 4.52)
    z = R(0.36, 1.29)
    rootpoint = trunk(a, z)
    size = R(0.055, 0.185)
    u, t = grid(90, 36)
    angle = (u - 0.5) * 3.95
    radius = size * (
        1
        + 0.075 * sin(9 * angle + j)
        + 0.046 * sin(22 * angle)
        + 0.024 * cos(43 * angle)
    )
    for side in (-1, 1):
        reach = t * radius
        z1 = (
            0.036 * t
            + 0.011 * cos(5 * angle) * t
            + 0.005 * sin(t * 15 + angle) * t
            + 0.0013 * sin(38 * t + angle * 4) * t
            + 0.00064 * sin(73 * angle) * t
        )
        if side < 0:
            z1 -= size * 0.26 * (1 - t) + 0.003 * sin(angle * 75) * t
        patch(
            "Fächer",
            rootpoint + xyz(reach * cos(angle + a), reach * sin(angle + a), z1),
            cap if side == 1 else pore,
            u,
            t,
            reverse=side == 1,
        )
    pts = rootpoint + xyz(
        reach[-1] * cos(angle[-1] + a), reach[-1] * sin(angle[-1] + a), z1[-1]
    )
    rod("Saum", pts, 0.00155, rimcap, 5)
# Woody litter follows ground contact along each joint.
for i in range(92):
    x = R(0.32, 3.8)
    y = R(-3.8, 3.8)
    a = R(0, 6.28)
    l = R(0.09, 0.68)
    pts = []
    for t in np.linspace(0, 1, 16):
        xx = x + t * l * cos(a)
        yy = y + t * l * sin(a) + 0.023 * sin(7 * t)
        pts.append((xx, yy, ground(xx, yy) + 0.015, 1 - 0.58 * t))
    rod("Reisig", pts, R(0.004, 0.023), stone if i % 21 == 0 else pore, 6)
