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
        # A cupped lobe on a tangent plane, anchored at the bark sample.
        u0, t0 = grid(42, 12)
        ang = (u0 - 0.5) * 3.95 + aa * 14 + zz * 23
        spread = t0 * r * (1 + 0.12 * cos(ang * 3 + aa) + 0.054 * sin(ang * 8 + zz))
        lift = r * (0.12 * t0 + 0.29 * t0**3 + 0.08 * t0**2 * sin(ang * 5 + zz * 8))
        vv = (
            p
            + xyz(-sin(aa), cos(aa), 0) * (spread * cos(ang))[..., None]
            + xyz(cos(aa), sin(aa), 0) * lift[..., None]
            + xyz(0, 0, spread * sin(ang))
        )
        patch("Thallus", vv, lichen, u0, t0, reverse=True)
        rod("Lappensaum", vv[-1], r * 0.026, moss, 4)
        o.scale = (r * 0.095, r * 0.29, r * 0.22)
        o.rotation_euler = (0, 0, aa)
for j in range(21):
    a = R(3.21, 4.52)
    z = R(0.36, 1.29)
    rootpoint = trunk(a, z)
    size = R(0.055, 0.185)
    u, t = grid(264, 52)
    angle = (u - 0.5) * (3.45 + 0.45 * sin(j))
    radius = size * (
        1
        + 0.077 * sin(6 * angle + j)
        + 0.035 * sin(12 * angle - j)
        + 0.011 * cos(28 * angle + j)
    )
    reach = t * radius
    fold = angle + 0.045 * sin(t * 4 + angle * 3 + j)
    z1 = (
        size
        * t
        * (
            0.28
            + 0.11 * cos(4 * angle + j)
            + 0.025 * sin(14 * t + angle)
            + 0.014 * sin(32 * t + angle * 4)
            + 0.04 * t**4 * sin(11 * angle)
        )
    )

    def surface(z, rootpoint=rootpoint, reach=reach, angle=angle, a=a):
        return rootpoint + xyz(reach * cos(angle + a), reach * sin(angle + a), z)

    top = surface(z1)
    ribs = (0.5 + 0.5 * cos(fold * 54)) ** 3
    bottom = surface(
        z1 - size * (0.28 * (1 - t) ** 1.3 + 0.065 * ribs * sin(pi * t) ** 2)
    )
    patch("Fächer", top, cap, u, t, reverse=True)
    patch("Lamellen", bottom, pore, u, t)
    rod(
        "Saum",
        [
            (*pt, 1 + 0.46 * sin(8 * q + j) + 0.13 * cos(22 * q))
            for pt, q in zip(top[-1], angle[-1])
        ],
        size * 0.010,
        rimcap,
        8,
    )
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
