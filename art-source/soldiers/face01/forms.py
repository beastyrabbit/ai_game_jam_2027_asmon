"""Original adult head study. +X looks forward. Coordinates in centimetres."""

import numpy as np
from numpy import pi, sin, cos, exp, sqrt, abs
from meshkit import interp
import kit


def xyz(*a):
    return np.stack(np.broadcast_arrays(*a), -1)


def unit(x):
    return x / np.maximum(np.linalg.norm(x, axis=-1, keepdims=True), 1e-8)


def g(x, w):
    return exp(-((x / w) ** 2))


def mix(a, b, t):
    t = np.clip(t, 0, 1)[..., None]
    return a * (1 - t) + np.asarray(b) * t


def grid(n, m):
    return np.meshgrid(np.linspace(0, 1, n + 1), np.linspace(0, 1, m + 1))


class Parts:
    def __init__(self):
        self.items = []

    def add(self, p, color, close=False, reverse=False, neck=0):
        self.items.append((p, np.broadcast_to(color, p.shape), close, reverse, neck))

    def stroke(self, curve, r, color, n=6):
        d = unit(np.gradient(curve, axis=0))
        v = unit(np.cross(d, [1, 0, 0]))
        if np.min(np.linalg.norm(v, axis=1)) < 0.5:
            v = unit(np.cross(d, [0, 1, 0]))
        w = np.cross(d, v)
        t = np.linspace(0, 2 * pi, n + 1)[None, :, None]
        p = (
            curve[:, None]
            + (v[:, None] * cos(t) + w[:, None] * sin(t))
            * np.broadcast_to(r, (len(d),))[:, None, None]
        )
        self.add(p, color, True)


def head(sex, jaw=0, cheeks=0, nose=0):
    model = Parts()
    m = float(sex == "M")
    skin = np.array([0.48, 0.239, 0.151]) * (1 - 0.32 * m)
    # Chin to vault. The front rim is sampled more densely across the features.
    section = [
        (165.75, 7.15, 7.09, 0.04),
        (166.04, 9.12, 5.15, 2.38),
        (166.85, 9.98, 2.36, 4.14),
        (168, 10.05, -2.36, 5.59),
        (169.65, 10.06, -6.85, 6.51),
        (171.8, 9.96, -8.65, 7.38),
        (174.1, 9.73, -9.6, 7.94),
        (176.7, 9.34, -10.55, 8.06),
        (179.2, 9.56, -10.66, 8.01),
        (182, 9.18, -10.1, 7.9),
        (184, 8.35, -9.31, 7.62),
        (186.2, 6.96, -8.22, 6.69),
        (188, 5.13, -6.75, 5.33),
        (189.22, 2.94, -4.58, 3.54),
        (189.84, 1.04, -2.87, 1.86),
        (190, -0.9, -0.94, 0.02),
    ]

    def shape(z):
        f = np.interp(z, *[np.array(section)[:, 0], np.linspace(0, 1, len(section))])
        front, back, width = (
            interp(np.array(section)[:, 1:], f.ravel())
            .reshape(*z.shape, 3)
            .transpose(2, 0, 1)
        )
        low = g(z - 168.6, 3)
        return (
            front + (0.26 * m + 0.24 * jaw) * g(z - 167, 1.8),
            back,
            width
            + low * np.clip((z - 165.75) / 1.4, 0, 1) * (1.04 * m - 0.36 + 0.7 * jaw)
            + 0.24 * cheeks * g(z - 174, 1.7),
        )

    def detail(y, z):
        a = abs(y)
        side = a - 3.24
        mouth = (
            170.04
            - 0.039 * g(a, 0.42)
            + 0.047 * g(a - 0.7, 0.45)
            - 0.016 * (a / 2.7) ** 2
        )
        lip = z - mouth
        eyes = z - 176.8 - 0.07 * side
        eye = g(side, 1.86) * g(eyes, 1.26)
        ridge = g(z - (178.42 + 0.18 * g(a - 4.2, 1.31)), 0.64) * g(a - 3.05, 2.41)
        cheek = g(a - 4.45, 1.7) * g(z - 174.65, 1.44)
        chin = g(a, 2.06) * g(z - 167.22, 1.07)
        muzzle = g(a, 2.64) * g(z - 170.65, 1.78)
        fold = g(a - 2.37 + 0.53 * (z - 171), 0.29) * g(z - 171.29, 1.15)
        taper = np.clip(1 - (a / 2.87) ** 2, 0, 1) ** 0.76
        up = g(lip - 0.27 - 0.07 * g(a - 0.56, 0.32), 0.253) * taper
        down = g(lip + 0.32, 0.318) * taper
        line = g(lip, 0.099) * g(a, 2.29)
        corner = g(a - 2.65, 0.29) * g(lip, 0.25)
        wing = g(a - 1.10 - 0.09 * m, 0.52) * g(z - 172.89, 0.44)
        hole = g(a - 0.855 - 0.09 * m, 0.29) * g(z - 172.7 - 0.16 * (a - 0.92), 0.137)
        bridge = g(y, 0.73 + 0.12 * m + 0.10 * nose) * g(z - 175.34, 2.55)
        tip = g(y, 0.95 + 0.11 * m + 0.16 * nose) * g(z - 173.43, 1.01)
        x = (
            -0.9 * eye
            + (0.42 + 0.23 * m) * ridge
            + (0.44 + 0.30 * cheeks) * cheek
            + 0.37 * chin
            + 0.43 * muzzle
            - 0.12 * fold
            - 0.21 * corner
        )
        x += (
            (1 - 0.18 * m) * (0.49 * up + 0.49 * down)
            - 0.20 * line
            - 0.16 * g(lip + 0.92, 0.32) * g(a, 1.62)
        )
        x += (
            (1.21 + 0.22 * m + 0.22 * nose) * bridge
            + (1.91 + 0.26 * m + 0.46 * nose) * tip
            + 1.05 * wing
            - 0.35 * hole
        )
        x += 0.21 * g(y, 0.31) * g(z - 172.68, 0.56) - 0.12 * g(y, 0.22) * g(
            z - 171.86, 0.51
        )
        x -= 0.49 * g(a - 5.3, 1.48) * g(z - 171.1, 2.13) + 0.18 * g(side, 1.67) * g(
            eyes + 0.95, 0.23
        )
        rgb = (
            skin
            * (
                1
                - 0.31 * eye
                - 0.16 * fold
                - 0.19 * g(eyes + 0.9, 0.45) * g(side, 1.7)
                - 0.14 * corner
            )[..., None]
        )
        rgb = mix(
            rgb, skin * [1.13, 0.77, 0.71], 0.57 * cheek + 0.36 * wing + 0.47 * tip
        )
        rgb = mix(
            rgb, skin * [0.92, 0.47, 0.54], (1.43 * up + 1.32 * down) * (1 - 0.3 * m)
        )
        rgb = mix(rgb, [0.032, 0.006, 0.003], hole * 1.41 + line * 1.37 + corner * 0.45)
        rgb = mix(
            rgb,
            skin * [0.48, 0.6, 0.7],
            m * np.clip((172 - z) / 3, 0, 0.62) * (1 - taper * g(lip, 1)),
        )
        return x, rgb

    def front(y, z):
        f, b, w = shape(z)
        return (
            (b + f) / 2
            + (f - b) / 2 * np.maximum(0, 1 - (y / w) ** 2) ** 0.406
            + detail(y, z)[0]
        )

    theta = np.linspace(-pi, pi, 141)
    theta -= 0.65 * sin(theta)
    z = np.r_[
        np.linspace(165.75, 168.8, 10, endpoint=False),
        np.linspace(168.8, 179.6, 75, endpoint=False),
        np.linspace(179.6, 189.5, 23, endpoint=False),
        189.7,
        189.84,
        189.94,
        190,
    ]
    t, z = np.meshgrid(theta, z)
    f, b, w = shape(z)
    y = w * sin(t)
    relief, rgb = detail(y, z)
    fac = np.clip(3 * cos(t), 0, 1)
    x = (
        (b + f) / 2
        + (f - b) / 2 * np.sign(cos(t)) * abs(cos(t)) ** 0.812
        + relief * fac
    )
    rng = np.random.default_rng(92)
    freckles = (rng.random(z.shape) ** 18) * g(z - 174.8, 1.52) * g(abs(y) - 3.4, 2.1)
    rgb *= (1 - 0.19 * freckles - 0.085 * g(z - 177, 1.08) * g(abs(y) - 3.2, 2))[
        ..., None
    ]
    model.add(xyz(x, y, z), mix(skin, rgb, fac), True)
    _, bone, ring, _, _ = next(kit.seam_rows())
    assert bone == "neck_02"
    seal = np.array(ring)
    neck = np.stack(
        [
            seal,
            seal * [0.93, 0.89, 1] + [-0.16, 0, 1.1],
            seal * [0.87, 0.81, 1] + [-0.55, 0, 3.38],
            seal * [0.9, 0.85, 1] + [-0.9, 0, 6.72],
        ]
    )
    model.add(np.concatenate((neck, neck[:, :1]), 1), skin * 0.78, True, neck=2)
    for s in (-1, 1):
        # Exposed cornea bounded by curved lids, with an iris partly under the upper lid.
        u, v = grid(48, 20)
        k = 2 * u - 1
        a = 3.24 + 1.49 * k
        q = np.maximum(0.00001, 1 - k * k) ** 0.71
        center = 176.79 + 0.108 * k
        top = center + (0.49 - 0.057 * m) * q
        low = center - (0.372 - 0.032 * m) * q
        ze = low * (1 - v) + top * v
        xe = front(a, ze) + 0.09 + 0.325 * q * (0.72 + 0.28 * sin(pi * v))
        r = sqrt((a - 3.135) ** 2 + (ze - 176.89) ** 2)
        rgb = mix(np.array([0.425, 0.369, 0.32]), [0.285, 0.147, 0.114], abs(k) ** 3)
        rgb = mix(rgb, [0.018, 0.027, 0.02], np.clip((0.65 - r) * 35, 0, 1))
        iris = np.array([0.103, 0.196, 0.163] if not m else [0.206, 0.093, 0.028])
        rgb = mix(
            rgb,
            iris
            * (0.85 + 0.22 * sin(29 * np.arctan2(a - 3.135, ze - 176.89)))[..., None],
            (0.564 - r) * 23,
        )
        rgb = mix(rgb, [0.005, 0.003, 0.002], (0.347 - r) * 33)
        rgb *= 1 - 0.60 * v[..., None] ** 3
        rgb = mix(
            rgb,
            [1, 0.92, 0.79],
            1.23 * g(a - 3.135 + 0.185 * s, 0.081) * g(ze - 177.07, 0.079),
        )
        model.add(xyz(xe, a * s, ze), rgb, reverse=s < 0)
        for upper in (False, True):
            edge = top if upper else low
            dz = (0.66 if upper else -0.51) * v * (0.34 + 0.66 * q)
            zl = edge + dz
            xl = (
                front(a, zl)
                + (0.09 + 0.325 * q * 0.72) * (1 - v) ** 1.35
                + 0.077 * sin(v * pi)
                - 0.051 * v
            )
            color = mix(
                skin * (0.77 if upper else 0.92),
                [0.074, 0.029, 0.016] if upper else skin * [0.75, 0.52, 0.52],
                g(v, 0.19),
            )
            model.add(xyz(xl, a * s, zl), color, reverse=(s < 0) == upper)
            if upper:
                model.stroke(
                    xyz(xl[0] + 0.021, s * a[0], zl[0]),
                    0.012 + 0.043 * q[0],
                    [0.022, 0.01, 0.006],
                )
        # Tapered eyebrows broken up by fine, angled hairs.
        for j in range(9):
            b = np.linspace(0, 1, 21)[None, :]
            ay = (
                1.36
                + (4.42 + j * 0.02) * b
                + 0.49 * (j / 9) ** 1.35
                + 0.06 * sin(j * 6.92)
            )
            zb = (
                178.29
                + 0.39 * sin(b * pi)
                - 0.23 * b**4
                + (0.44 + 0.23 * m) * (j / 9 - 0.5) * (1 - b**2)
                - 0.23 * m
                + 0.054 * sin(j * 4.82 + b * 4)
            )
            model.stroke(
                xyz(front(ay, zb) + 0.034, ay * s, zb)[0],
                0.011 + (0.054 + 0.014 * m) * (1 - b[0] ** 2),
                np.array([0.077, 0.036, 0.017]) * (1 + 0.34 * sin(j * 2.7)),
                4,
            )
        # Outer helix and the recessed bowl at the side of the cranium.
        u, v = grid(26, 9)
        a = 2 * pi * u
        v = 0.01 + 0.99 * v
        zz = 175.08 + v * 2.88 * cos(a)
        xx = -0.48 + v * 1.51 * sin(a) - 0.17 * (zz - 175)
        yy = (
            7.65
            + 0.65 * v
            + 0.57 * g(v - 0.8, 0.17)
            + 0.29 * g(v - 0.52 - 0.12 * sin(a), 0.12)
            - 0.23 * g(v - 0.34, 0.28)
            + 0.15 * (zz - 175)
        )
        model.add(xyz(xx, yy * s, zz), mix(skin * 0.53, skin, v), True, s > 0)
    return model


def hair(style, helmet):
    """Swept crown with a short temple fade or gathered, trailing locks."""
    model = Parts()
    long = style == "Long"
    rng = np.random.default_rng(116 + long)
    if helmet:
        # A low liner, coiled under the crown on closed helmets.
        u, v = grid(40, 11)
        a = 2 * pi * u
        h = v * (pi * 0.5 - 0.003)
        wave = 0.12 * sin((14 if long else 21) * a + v * 5)
        model.add(
            xyz(
                -0.3 + (7.53 + wave) * cos(h) * cos(a),
                (7.13 + wave) * cos(h) * sin(a),
                174.6 + 9.94 * sin(h) + 1.4 * cos(a) * cos(h),
            ),
            xyz(0.57 + wave, 0.57 + wave, 0.57 + wave),
            True,
        )
        if long:
            u, v = grid(32, 8)
            a = 2 * pi * u
            b = 2 * pi * v
            model.add(
                xyz(
                    -7.09 + 0.84 * sin(b),
                    (4.11 + 0.87 * cos(b)) * sin(a),
                    176.03 + (2.32 + 0.9 * cos(b)) * cos(a),
                ),
                [0.47] * 3,
                True,
            )
        return model

    def scalp(a, v, add=0):
        # The part travels diagonally across the crown. Roots follow the temple.
        t = a - (1.42 if long else -0.5) * v**1.37 + 0.13 * sin(2 * a + v * 3) * v
        line = np.interp(
            abs((a + pi) % (2 * pi) - pi),
            [0, 0.21, 0.56, 0.82, 1.08, 1.25, 1.42, 1.68, 1.93, 2.2, pi],
            [
                183.04,
                183.37,
                182.74,
                181.6,
                180.8,
                176.1,
                178.32,
                178.49,
                176.52,
                171.53,
                169.05,
            ],
        )
        line += 0.128 * sin(7 * a + 0.7) + 0.095 * cos(23 * a)
        if not long:
            line += 0.64 * g(abs(a) - 0.74, 0.34) + 0.5
        z = line + (190 - line) * sin(v * pi * 0.5)
        rows = np.array(
            [
                [168, 9.96, -5.7, 6.52],
                [171, 9.85, -8.58, 7.63],
                [174, 9.78, -9.6, 8.05],
                [177, 9.49, -10.65, 8.15],
                [180, 9.6, -10.68, 8.1],
                [182, 9.2, -10.12, 7.94],
                [184, 8.38, -9.36, 7.65],
                [186.2, 7, -8.24, 6.76],
                [188, 5.24, -6.8, 5.44],
                [189.22, 3, -4.58, 3.55],
                [189.84, 1.12, -2.91, 1.91],
                [190, -0.9, -0.91, 0.01],
            ]
        )
        f, b, w = [np.interp(z, rows[:, 0], col) for col in rows.T[1:]]
        horiz = np.minimum(1, sqrt(np.maximum(0, (190 - z) / 3)))
        height = (
            (0.64 if long else 0.24)
            + (0.58 if long else 0.71) * g(a + 0.34, 1.18) * sin(pi * v)
            + (0.047 if long else 0.018) * sin(16 * a + v * 3) * (1 - v)
        )
        rise = np.clip(v * 14, 0, 1) * (height + add) - 0.23 * g(v, 0.032)
        x = (f + b) / 2 + ((f - b) / 2 + rise * horiz) * np.sign(cos(t)) * abs(
            cos(t)
        ) ** 0.812
        y = (w + rise * horiz) * sin(t)
        z = z + rise * (1 - horiz * 0.68) + (0.42 if long else 0.28) * v
        return xyz(x, y, z)

    u, v = grid(164, 29)
    a = (2 * u - 1) * pi
    tone = (
        0.46
        + 0.085 * sin(89 * a + sin(11 * a) + v * 3)
        + 0.11 * sin(23 * a + v * 1.6)
        + 0.19 * v
    )
    short_zone = np.clip((abs(a) - 0.65) * 1.8, 0, 1) * np.clip((0.65 - v) * 3, 0, 1)
    if not long:
        tone += short_zone * (0.2 + 0.22 * rng.random(u.shape))
    model.add(scalp(a, v), xyz(tone, tone, tone), True)
    # Partly embedded ribbons with fine ridges. Each root and tip has its own length.
    for j in range(63):
        u, v = grid(8, 15)
        a0 = 2 * pi * (j / 63 - 0.5)
        if not long and abs(a0) > 1.16:
            continue
        t = 0.022 + v * rng.uniform(0.64, 0.975)
        a = (
            a0
            + (u - 0.5) * rng.uniform(0.114, 0.193) * (0.82 + 0.24 * sin(t * pi))
            + 0.013 * sin(t * 9 + j)
        )
        ridge = sin(u * pi) ** 0.66
        lift = (0.212 * ridge - 0.122 + 0.027 * sin(7 * pi * u)) * (sin(v * pi) ** 0.51)
        tone = np.clip(
            (0.31 + 0.46 * ridge + 0.19 * sin(7 * pi * u + j))
            * rng.uniform(0.74, 1.18),
            0,
            1,
        )
        model.add(scalp(a, t, lift), xyz(tone, tone, tone))

    def lock(rows, width, shade, flat=0.48, n=10):
        t = np.linspace(0, 1, 18)
        line = interp(rows, t)
        axis = unit(np.gradient(line, axis=0))
        v = unit(np.cross(axis, [1, 0, 0]))
        w = np.cross(axis, v)
        a = np.linspace(0, 2 * pi, n + 1)[None, :, None]
        r = width * (0.05 + 0.95 * sin(pi * t**0.8) ** 0.5) * (1 - t**9) + 0.012
        p = (
            line[:, None]
            + (cos(a) * v[:, None] + flat * sin(a) * w[:, None]) * r[:, None, None]
        )
        tone = np.clip(
            shade * (0.78 + 0.22 * sin(4 * a + 1.6) + 0.12 * cos(3 * a)), 0.03, 1
        )
        model.add(p, tone, True)

    if long:
        # Side part with broad swept sections and a few fine, escaped wisps.
        for j in range(10):
            h = j / 15
            lock(
                [
                    (6.35 - 1.6 * h, 4.52, 184.96 + 1.16 * h),
                    (8.84 - 1.04 * h, 2.1, 184.35 + 2.99 * h),
                    (9.54 - 1.41 * h + 0.09 * sin(j * 4), -1.7, 182.74 + 4.92 * h),
                    (8.91 - 1.41 * h + 0.09 * sin(j * 4), -4.42, 181.85 + 4.72 * h),
                    (
                        6.47 - 2.21 * h + 0.18 * cos(j),
                        -6.85,
                        180.55 + 4.31 * h + 0.18 * sin(j * 2.35),
                    ),
                    (2.46 - 2.73 * h, -8.91, 179.6 + 3.1 * h),
                    (-2 - 3.08 * h, -8.52, 178.79 + 1.91 * h),
                    (-7.36, -6.4, 173.4 + 3.96 * h),
                ],
                rng.uniform(0.32, 0.69),
                rng.uniform(0.36, 0.97),
                0.67,
            )
        for i in range(22):
            y = (i / 21 - 0.5) * 16
            x = -10.3 + 4.4 * (y / 8) ** 2
            end = 153.7 + 6.9 * (y / 8) ** 2 + rng.uniform(-2.2, 2.2)
            lock(
                [
                    (x + 5.36, y * 0.69, 187.96),
                    (x + 0.95, y * 0.95, 183.98 + 0.65 * sin(i)),
                    (x - 0.75, y * 0.97, 180.42),
                    (x - 0.86, y, 177),
                    (x - 1.42 + 0.45 * sin(i), y * 0.89 + 0.44 * cos(i), 171),
                    (x - 2.85 + 0.72 * cos(i * 2), y * 0.93 + 0.47 * sin(i * 3), 165),
                    (x - 5.86 + 0.83 * sin(i * 2), y * 0.88 + 0.77 * cos(i * 4), 160),
                    (x - 6.64, y * 0.75 + 0.87 * sin(i), end),
                ],
                rng.uniform(1.13, 1.86),
                rng.uniform(0.48, 0.98),
                0.66,
            )
        for s in (-1, 1):
            for j in range(4):
                lock(
                    [
                        (4.86 - j * 0.47, s * 6.45, 183),
                        (4.34 - j * 0.76, s * (7.58 + 0.14 * j), 179),
                        (3.51 - 0.45 * j, s * 8.01, 175.5),
                        (3.96 - j * 0.69, s * 7.82, 171.3),
                        (3.53 - j * 0.51, s * 7.18, 169 - j * 0.63),
                    ],
                    0.19 + j * 0.069,
                    0.81 - 0.12 * j,
                    0.42,
                    7,
                )
    return model
