from math import pi

import numpy as np
from numpy import cos, exp, sin

from breach.common import R, grid, ground, height, material, patch, rng, rock, rod, xyz
from breach.road import edge

foliage = [
    material(k, baked=True, scale=37, trans=t)
    for k, t in zip(
        ("Faltenblatt", "Lanzette", "Nessel", "Huelle"), (0.53, 0.44, 0.49, 0.96)
    )
]
foliage[3].node_tree.nodes["Principled BSDF"].inputs[
    "Specular IOR Level"
].default_value = 0.16
vein = material("Leitgefäß", (0.23, 0.27, 0.078), 0.53, trans=0.28, scale=91)
stalk = material("Bast", (0.096, 0.14, 0.037), 0.55, scale=141)
husk = material("Trockenrand", (0.22, 0.094, 0.027), 0.77, scale=76)
skinsoil = material(
    "Wurzelballen", (0.57, 0.51, 0.43), 0.83, scan="brown_mud_rocks_01", bump=0.016
)


def leaf(p, angle, L, w, rise, k, detail):
    u, t = grid(*((68, 124) if detail else (12, 23)))
    q = 2 * u - 1
    d = xyz(cos(angle), sin(angle), 0)
    b = xyz(-d[1], d[0], 0)
    phase = R(0, 6.28)
    curl = R(0.13, 0.41)
    edge = abs(q) ** 5
    width = w * (0.014 + sin(pi * t ** (1.37 if k == 0 else 0.83)).clip(0) ** 0.68)
    width *= 1 + (0.043 if k != 2 else 0.21) * sin(t * 57 + phase) * t
    if k == 0:
        width *= 1 - 0.32 * exp(-(((t - 0.72) / 0.082) ** 2))
    if k == 1:
        width *= 1 - 0.66 * exp(-(((t - 0.88) / 0.037) ** 2))
    outward = L * (t - 0.53 * curl * t**6)
    bend = rise * (t + 0.36 * sin(t * pi)) - L * curl * t**5
    if k == 1:
        bend += L * 0.32 * sin(3.3 * t) * t
    twist = sin(phase + t * 4) * 0.69
    across = q * width * (1 - 0.18 * edge)
    folded = width * (
        edge * (0.25 + 0.17 * sin(t * 34 + phase))
        + 0.17 * abs(q)
        + 0.071 * sin(14 * q + t) * t
    )
    pos = (
        p
        + outward[..., None] * d
        + (across * cos(twist) - folded * sin(twist) + w * 0.23 * sin(5 * t) * t)[
            ..., None
        ]
        * b
    )
    pos[:, :, 2] += (
        bend
        + across * sin(twist)
        + folded * cos(twist)
        + height(["Faltenblatt", "Lanzette", "Nessel"][k], u, t)
    )
    mask = np.ones(t.shape, bool)
    if detail:
        for i in range(9 if k == 0 else 4):
            a, c = rng.choice((-1, 1)) * R(0.36, 1.02), R(0.25, 0.91)
            mask &= ((q - a) / R(0.036, 0.16)) ** 2 + (
                (t - c) / R(0.008, 0.04)
            ) ** 2 > 1 + 0.18 * sin(199 * t + q * 33)
    blade = patch("Spreite", pos, foliage[k], u, t, mask, reverse=True)
    mid = u.shape[1] // 2
    if detail:
        mod = blade.modifiers.new("Blatthaut", "SOLIDIFY")
        mod.thickness = 0.00053
        mod.offset = -1
        rod(
            "Blattnerv",
            [
                (*point, 1.025 - 0.98 * j / (len(t) - 1))
                for j, point in enumerate(pos[:, mid])
            ],
            0.0032,
            vein,
            6,
        )
        for side in (-1, 1):
            for i in range(7):
                path = []
                for f in np.linspace(0, 1, 16):
                    l = int(mid * (1 + side * 0.89 * f))
                    j = int(
                        (0.13 + i * 0.096 + 0.159 * f + 0.036 * f * f) * (len(t) - 1)
                    )
                    if not mask[j, l]:
                        break
                    path.append((*pos[j, l], 1.1 - 0.94 * f))
                if len(path) > 2:
                    rod("Nebenader", path, 0.0009, vein, 4)
        if k == 2:
            rod("Saum", pos[:, 0], 0.00081, husk, 5)
    return pos


def rosette(x, y, s, k, detail):
    p = np.array((x, y, float(ground(x, y)) - 0.035))
    for j in range((9, 13, 7)[k] if detail else 6):
        a = j * 2.399 + x + y
        length = R(0.31, 0.75) * s
        rise = R(0.34, 0.95) * s
        if k == 1:
            length *= 0.57
        if k == 2:
            rise *= 0.56
        leaf(
            p, a, length, (0.139, 0.048, 0.095)[k] * R(0.62, 1.18) * s, rise, k, detail
        )
    if detail:
        for j in range(19):
            a = j * 2.4
            rod(
                "Faser",
                [
                    p
                    + xyz(
                        0.041 * cos(a + t * 1.6) * t,
                        0.05 * sin(a + t * 1.1) * t,
                        0.21 * s * t,
                    )
                    for t in np.linspace(0, 1, 15)
                ],
                R(0.001, 0.006),
                stalk,
                4,
            )
        for i in range(46):
            a = i * 2.4
            r = R(0.009, 0.058)
            rock(
                p + xyz(0.079 * sin(a), 0.079 * cos(a), 0.035),
                (r, r, r * 0.75),
                skinsoil,
            )
    if k != 1:
        return
    for j in range(3 if detail else 1):
        a = 2.1 * j + y

        def arch(t, a=a):
            return p + xyz(
                0.35 * s * t * t * cos(a),
                0.35 * s * t * t * sin(a),
                s * (1.46 * t - 0.35 * t**5),
            )

        rod(
            "Fruchtschaft",
            [(*arch(t), 1 - 0.58 * t) for t in np.linspace(0, 1, 48)],
            0.013 * s,
            stalk,
            12,
        )
        for i in range(5):
            phase = i * 1.257
            rod(
                "Bündel",
                [
                    arch(t)
                    + xyz(cos(phase + t * 5), sin(phase + t * 5), 0)
                    * 0.013
                    * s
                    * (1 - 0.58 * t)
                    for t in np.linspace(0, 1, 48)
                ],
                0.0014,
                vein,
                4,
            )
        for idx in range(3):
            start = arch(1 - 0.065 * idx)
            u, t = grid(104, 96)
            phase = idx * 2.1 + a
            opening = (0.15 + 0.12 * cos(phase)) * np.sqrt(
                np.maximum(0, 1 - ((t - 0.59) / 0.32) ** 2)
            )
            ang = pi + 0.72 * t + opening + 2 * (pi - opening) * u
            r = (
                0.055
                * s
                * (1 + 0.21 * sin(phase))
                * (0.019 + sin(pi * t).clip(0) ** (0.72 + 0.16 * cos(phase)))
                * (0.91 + 0.102 * cos(7 * ang - 3 * t) + 0.035 * sin(13 * ang + phase))
            )
            direction = phase + 0.21 * sin(t * 3 + phase)
            pod = start + xyz(
                r * cos(ang) + 0.121 * s * t * cos(direction),
                r * sin(ang) + 0.121 * s * t * sin(direction),
                -(0.21 + 0.037 * cos(phase)) * s * t + 0.042 * s * sin(t * pi),
            )
            shell = patch("Spaltkapsel", pod, foliage[3], u, t, reverse=True)
            shell.modifiers.new("Membran", "SOLIDIFY").thickness = 0.00031
            for i in (0, 15, 30, 45, 60, 75, 90, -1):
                rod("Kapselgrat", pod[:, i], 0.00054, vein, 4)
            direction = direction[-1, 0]
            rod(
                "Griffel",
                [
                    pod[-1, 0]
                    + xyz(
                        0.066 * t * cos(direction + t),
                        0.066 * t * sin(direction + t),
                        -0.093 * t + 0.042 * t * t,
                    )
                    for t in np.linspace(0, 1, 14)
                ],
                0.0015,
                husk,
                4,
            )


for entry in [
    (1.04, -0.83, 1.08, 0),
    (1.54, -0.27, 1.21, 1),
    (0.62, 0.67, 0.87, 2),
    (0.81, 1.44, 0.85, 1),
    (2.47, -1.34, 0.83, 2),
    (1.48, -2.14, 0.86, 1),
    (0.84, 2.38, 1.1, 0),
]:
    rosette(*entry, True)
for _ in range(43):
    x = R(1.38, 3.8)
    y = R(-3.7, 3.8)
    rosette(x, y, R(0.35, 1.16), rng.randrange(3), False)
# Fallen, twisted leaves with a woody petiole.
for _ in range(380):
    x = R(0.14, 3.86)
    y = R(-3.91, 3.91)
    if x < edge(y) or (x < 1.38 and rng.random() < 0.57):
        continue
    a = R(0, 6.28)
    u, t = grid(6, 11)
    l = R(0.067, 0.25)
    w = (u - 0.5) * l * 0.43 * sin(pi * t)
    xx = x + l * t * cos(a) - w * sin(a)
    yy = y + l * t * sin(a) + w * cos(a)
    zz = ground(xx, yy) + 0.005 + 0.014 * sin(t * pi) + abs(w) * 0.37
    patch("Falllaub", xyz(xx, yy, zz), rng.choice([husk, husk, foliage[2]]), u, t)
