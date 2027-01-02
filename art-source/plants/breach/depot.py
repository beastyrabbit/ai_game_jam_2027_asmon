from math import pi

import numpy as np
from numpy import cos, exp, sin

from breach.common import R, grid, material, patch, rock, rod, xyz
from breach.plants import husk
from breach.road import rust

cement = material(
    "Sichtbeton", (1.13, 1.08, 0.96), 0.78, scan="chipped_concrete", bump=0.016
)
cloth = material("Jute", (1, 1, 1), baked=True, scale=37)
rubber = material("Kautschuk", (0.025, 0.027, 0.024), 0.34, scale=43)
reel = material("Zink", (0.19, 0.21, 0.17), 0.45, 0.78, scale=107)
ochre = material("Warnlack", (0.76, 0.352, 0.039), 0.44, 0.22, scale=83)
paint = material("Schablone", (0.76, 0.71, 0.49), 0.59, scale=130)
ink = material("Bitumen", (0.025, 0.027, 0.024), 0.72, scale=59)


# Tapered concrete barricade. Local axes follow the impact angle.
def world(x, y, z):
    return xyz(
        -1.28 + 0.956 * x + 0.292 * y,
        1.85 - 0.292 * x + 0.956 * y,
        0.038 + z - 0.019 * x,
    )


u, v = grid(410, 144)
z = v * 0.85
profile = np.interp(z, [0, 0.14, 0.41, 0.81, 0.85], [0.298, 0.287, 0.135, 0.11, 0.08])
x = (u - 0.5) * 2.87
wear = (
    0.0018 * sin(128 * x + 19 * z) * cos(93 * z)
    + 0.0014 * cos(115 * x - 43 * z)
    + 0.0011 * sin(513 * x + 43 * z) * cos(337 * z)
)
chip = exp(-(((x - 0.86) / 0.31) ** 2) - ((z - 0.84) / 0.052) ** 2) * (
    0.05 + 0.032 * sin(58 * x) + wear * 2
)
for sign in (-1, 1):
    p = world(x, sign * (profile + wear - chip), z - chip)
    patch("Leitwand", p, cement, u, v, reverse=sign > 0)
    if sign < 0:
        front = p
        baseband = (v > 0.51) & (v < 0.87) & (abs(x) < 1.32) & (wear > -0.0031)
        for test, m in [
            (baseband, ink),
            (baseband & (((x + z * 0.75) % 0.38) < 0.19) & (wear < 0.0027), ochre),
        ]:
            patch(
                "Warnfeld",
                p + xyz(-0.002, -(0.005 if m == ochre else 0.003), 0),
                m,
                u,
                v,
                test,
            )
    else:
        back = p
for strip in (
    np.stack((front[-1], back[-1])),
    np.stack((front[:, 0], back[:, 0])),
    np.stack((back[:, -1], front[:, -1])),
):
    patch("Betonstirn", strip, cement, *grid(strip.shape[1] - 1, 1))
for side in (-1, 1):
    rod(
        "Hebeöse",
        [
            world(side * 0.84 + 0.072 * cos(t), 0, 0.831 + 0.096 * sin(t))
            for t in np.linspace(0, pi, 38)
        ],
        0.011,
        rust,
    )
    for z in (0.12, 0.36, 0.78):
        rock(
            world(
                side * 1.14,
                -np.interp(z, [0, 0.14, 0.41, 0.81], [0.298, 0.287, 0.135, 0.11]),
                z,
            ),
            (0.025, 0.015, 0.025),
            rust,
        )
# Sand settles away from the seam. Two courses with staggered joints.
for i in range(7):
    top = i >= 4
    a = R(-0.38, 0.21)
    u, v = grid(122, 63)
    q = u * 2 * pi
    l = (v - 0.5) * pi

    def soft(x):
        return np.sign(x) * abs(x) ** 0.48

    squeeze = (0.95 + 0.065 * sin(i * 7.42 + 3 * q)) - 0.089 * cos(
        25 * q + 4 * v
    ) * abs(2 * v - 1) ** 3
    x = 0.348 * soft(cos(q) * cos(l)) * squeeze
    y = 0.206 * soft(sin(q) * cos(l)) * squeeze
    z = (
        0.145 * soft(sin(l))
        + 0.021 * sin(17 * x + 7 * y + i)
        + 0.007 * sin(71 * y + 16 * x)
        + x * 0.078 * sin(i * 2.7)
    )
    p = xyz(
        -3.26 + (i % 4) * 0.595 + 0.29 * top + x * cos(a) - y * sin(a),
        1.25 - i % 4 * 0.19 + 0.055 * sin(i * 4) + x * sin(a) + y * cos(a),
        0.186 + z + 0.203 * top,
    )
    patch("Sandsack", p, cloth, u, v)
    rod("Keder", p[32], 0.005, husk, 6)
    for j in range(0, 120, 3):
        rod(
            "Stich",
            [p[31, j], p[32, j] + xyz(0.003, 0.003, 0.004), p[33, j + 1]],
            0.0018,
            paint,
            4,
        )
# Portable field cable drum with a real helical winding and bolted flanges.
center = np.array([-0.62, 0.71, 0.438])


def spool(x, y, z):
    return center + xyz(0.925 * x + 0.38 * y, -0.38 * x + 0.925 * y, z)


def wheel(r1, r2, y, m):
    u, v = grid(104, 1)
    r = r1 + (r2 - r1) * v
    patch(
        "Flansch",
        spool(r * cos(2 * pi * u), y, r * sin(2 * pi * u)),
        m,
        u,
        v,
        reverse=True,
    )


for sign in (-1, 1):
    y = sign * 0.25
    wheel(0.042, 0.347, y, reel)
    wheel(0.076, 0.29, y + sign * 0.003, rust)
    wheel(0.245, 0.325, y + sign * 0.005, ochre)
    for radius in (0.052, 0.332):
        rod(
            "Bördelung",
            [
                spool(radius * cos(a), y, radius * sin(a))
                for a in np.linspace(0, 2 * pi, 104)
            ],
            0.015,
            reel,
        )
    for a in np.arange(6) * pi / 3:
        rock(
            spool(0.118 * cos(a), y + sign * 0.006, 0.118 * sin(a)),
            (0.015, 0.021, 0.015),
            reel,
        )
for radius in (0.227, 0.254, 0.281):
    rod(
        "Leitung",
        [
            spool(
                radius * cos(34 * pi * t), 0.47 * (t - 0.5), radius * sin(34 * pi * t)
            )
            for t in np.linspace(0, 1, 1000)
        ],
        0.014,
        rubber,
        8,
    )
rod(
    "Restkabel",
    [spool(0.276, -0.203, 0.05), spool(0.386, -0.21, -0.255)]
    + [
        (
            -0.39 + 0.142 * sin(8 * t) - 1.51 * t,
            0.39 - 0.45 * t + 0.09 * sin(8 * t),
            0.091 - 0.021 * t - 0.035 * min(1, max(0, (t - 0.79) * 14)),
        )
        for t in np.linspace(0, 1, 84)
    ],
    0.014,
    rubber,
)


# Bent, perforated marker on a twisted support. Pigment lost at the dent.
def signpoint(x, z, d=0):
    return xyz(
        -0.11 + x - 0.17 * z,
        1.61 - 0.27 * x + 0.092 * exp(-((x - 0.23) ** 2 + (z - 1.34) ** 2) / 0.022) + d,
        z + 0.059 * x,
    )


rod(
    "Pfosten",
    [signpoint(0, z, 0.06) for z in np.linspace(-0.14, 1.78, 19)],
    0.033,
    rust,
    12,
)
u, v = grid(176, 134)
x = (u - 0.5) * 0.81
z = 1.48 + (v - 0.5) * 0.58
mask = abs(x) + abs(z - 1.48) < 0.656
for i in range(12):
    mask &= (x - R(0.09, 0.39)) ** 2 + (z - R(1.23, 1.61)) ** 2 > R(0.004, 0.016) ** 2
o = patch("Blech", signpoint(x, z), rust, u, v, mask)
o.modifiers.new("Falz", "SOLIDIFY").thickness = 0.009
intact = (
    mask
    & (abs(x) < 0.387)
    & (abs(z - 1.48) < 0.27)
    & (sin(88 * x + 33 * z) + sin(197 * z - 79 * x) < 1.87)
)
patch("Email", signpoint(x, z, -0.001), ink, u, v, intact)
mark = (abs(z - 1.48) < 0.043) & (abs(x) < 0.284) | (
    (abs(x + 0.247 - abs(z - 1.48)) < 0.055) & (abs(z - 1.48) < 0.172)
)
patch(
    "Umleitung",
    signpoint(x, z, -0.002),
    ochre,
    u,
    v,
    intact & (mark | (abs(x) > 0.369) | (abs(z - 1.48) > 0.252)),
)
for z in (1.29, 1.67):
    rock(signpoint(0, z, -0.008), (0.017, 0.011, 0.017), reel)
