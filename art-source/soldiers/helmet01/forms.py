"""Centimetres, X forward. Each closed sweep has an explicit, rounded return at its rim."""

from math import pi
from dataclasses import dataclass
import numpy as np
from meshkit import interp as spline


def interp(rows, v):
    return spline(rows, v.ravel()).reshape(*v.shape, -1)


CERAMIC, STEEL, RUBBER, OXIDE, RIM, GLASS, CLOTH, LEATHER = range(8)


def unit(x):
    return x / np.maximum(np.linalg.norm(x, axis=-1, keepdims=True), 1e-10)


def xyz(x, y, z):
    return np.stack(np.broadcast_arrays(x, y, z), -1)


def frame(p):
    u = np.gradient(p, axis=1)
    u[:, 0] = u[:, -1] = (p[:, 1] - p[:, -2]) * 0.5
    v = np.gradient(p, axis=0)
    return unit(u), unit(v), unit(np.cross(u, v))


def circle(t, n=2):
    a, b = np.cos(t), np.sin(t)
    r = (abs(a) ** n + abs(b) ** n) ** (-1 / n)
    return a * r, b * r


def bell(d, w):
    return np.exp(-np.square(d / w))


def cut(d, w):
    return np.clip(0.5 - d / w, 0, 1)


@dataclass
class Patch:
    key: str
    tile: int
    rect: tuple
    steps: tuple
    surface: object
    detail: object = None
    pair: bool = False

    def grid(self, w, h):
        u, v = np.meshgrid(np.linspace(0, 1, w), np.linspace(0, 1, h))
        p = self.surface(u, v)
        assert np.max(abs(p[:, 0] - p[:, -1])) < 1e-5, self.key
        return p, u, v


def lathe(rows, power=2, dip=0, bow=0, skew=0, tuck=0):
    # z, longitudinal centre, length radius, width radius
    def shape(u, v):
        t = (2 * u - 1) * pi
        t = t - skew * np.sin(t)
        z, c, l, w = interp(rows, v).transpose(2, 0, 1)
        a, b = circle(t, power)
        # Tuck the visor behind the ear seals so it never glints through the nape.
        w -= tuck * cut(c + a * l + 0.75, 4.0)
        return xyz(
            c + a * l + 0.58 * np.maximum(-a, 0) ** 3, b * w, z - dip * ((1 - a) / 2) ** 2 - bow * (1 - a * a)
        )

    return shape


def fitting(center, axis, rows, power=2, aspect=1, tilt=0):
    # Sweep around a local axis. Rows run from the embedded back to the front centre.
    k = unit(np.array(axis, dtype=float))
    s = unit(np.cross([0, 0, 1], k))
    t = np.cross(k, s)

    def shape(u, v):
        x, r = interp(rows, v).transpose(2, 0, 1)
        a, b = circle(2 * pi * u, power)
        return (
            center
            + (x + tilt * r * b)[..., None] * k
            + (r * a)[..., None] * s
            + (r * aspect * b)[..., None] * t
        )

    return shape


def dome(u, v):
    # The peak sweeps lower around the rear. A gentler transition above the visor.
    t = (u * 2 - 1) * pi
    t -= 0.31 * np.sin(t)
    a, b = circle(t, 2.24)
    z, c, l, w = interp(
        [
            (180.28, 1.48, 16.7, 13.55),
            (180.55, 1.5, 17.42, 14.18),
            (181.1, 1.52, 17.45, 14.22),
            (183, 1.45, 16.59, 14.02),
            (185.55, 1.18, 15.01, 13.41),
            (188.2, 0.72, 13.23, 12.27),
            (190.65, 0.24, 10.84, 10.55),
            (192.52, -0.22, 7.77, 7.92),
            (193.58, -0.54, 4.24, 4.55),
            (193.98, -0.63, 0.10, 0.10),
        ],
        v,
    ).transpose(2, 0, 1)
    z -= 1.85 * (1 - a) ** 2 * (l / 17) ** 2
    ridge = cut(abs(b * w) - (5.06 + 0.106 * (c + a * l) + 0.55 * np.tanh((z - 184) * 0.76)), 1.02)
    ridge *= cut(7 - (c + a * l), 4) * cut(180.5 - z, 1.05)
    return xyz(
        c + a * l + 0.44 * np.maximum(-a, 0) ** 3 * (l / 17) ** 2 + 0.41 * ridge, b * w, z + 0.28 * ridge
    )


def bolt(d, h, ink, r=0.56):
    # Recess, turned washer, convex screw and dark drive.
    h += -0.105 * bell(d - r, 0.095) + 0.052 * cut(d - r + 0.12, 0.14) - 0.117 * cut(d - r * 0.43, 0.08)
    ink[:] = np.maximum(ink, cut(d - r - 0.04, 0.08) * 0.9)


def crown(p, u, v, h, ink):
    x, y, z = p.transpose(2, 0, 1)
    side = abs(y)
    # A machined central strip sweeps over the dome. Double weather seal along its sides.
    d = side - (5.06 + 0.106 * x + 0.55 * np.tanh((z - 184) * 0.76))
    gate = cut(-x - 11.9, 0.7)
    h += gate * (
        0.20 * cut(d, 0.44) * cut(z - 192, 0.85) - 0.18 * bell(d, 0.175) - 0.05 * bell(d - 0.54, 0.09)
    )
    ink += gate * (0.9 * bell(d, 0.185) + 0.45 * bell(d - 0.54, 0.1))
    # Split the outer shells above each ear. Small inspection plate at the crown.
    seam = x - 4.1 - 0.58 * (z - 185) + 1.2 * np.tanh((z - 188) * 1.5)
    on = cut(6.7 - side, 0.6)
    h -= 0.145 * on * bell(seam, 0.19)
    ink += 0.87 * on * bell(seam, 0.2)
    d = np.maximum.reduce([abs(x + 0.4) - 5.25, side - 3.54, (abs(x + 0.4) + side - 7.72) * 0.75])
    top = cut(191 - z, 0.8)
    h += top * (-0.13 * bell(d, 0.16))
    ink += 0.79 * top * bell(d, 0.18)
    # Recessed longitudinal vents at the rear.
    for i in range(4):
        slot = np.hypot(np.maximum(side - 3.35 + 0.2 * i, 0), z - 178 - i * 1.35)
        q = cut(slot - 0.32, 0.18) * cut(x + 7, 1)
        h -= 0.23 * q
        ink += q
    bolt(np.hypot(x + 6.3, side - 7.4), h, ink, 0.47)
    # Shallow impact dent, rolled lip. Keep the opposite temple intact.
    impact = np.hypot(x - 9.4, (y + 8.9) * 1.22)
    h += -0.19 * bell(impact, 0.85) + 0.041 * bell(impact - 1.08, 0.32)


def lower(p, u, v, h, ink):
    x, y, z = p.transpose(2, 0, 1)
    s = abs(y)
    front = cut(10 - x, 1.5)
    d = s - 4.74 - 0.32 * (z - 168)
    h += front * (0.28 * cut(d, 0.45) - 0.116 * bell(d, 0.16))
    ink += front * 0.88 * bell(d, 0.18)
    # Slots on the cheek plates with individual chamfered lips.
    for i in range(3):
        q = np.hypot(
            (s - 6.15 - 0.89 * i - 0.21 * (z - 168)) * 1.28, np.maximum(abs(z - 168.6) - 1.04 + 0.18 * i, 0)
        )
        h += front * (-0.24 * cut(q - 0.33, 0.18) + 0.045 * bell(q - 0.45, 0.11))
        ink += front * cut(q - 0.35, 0.16)
    bolt(np.hypot((z - 170.13), s - 3.55) + np.maximum(11 - x, 0), h, ink, 0.44)


def liner(p, u, v, h, ink):
    phase = 2 * pi * u
    fold = 2 * pi * (v * 3.1 + 0.2 * np.sin(phase * 6) + 0.14 * np.sin(phase * 3))
    h += 0.074 * np.sin(fold) - 0.06 * bell(np.cos(phase * 4), 0.15)
    ink += 0.55 * bell(np.cos(phase * 4), 0.11)


def stitch(p, u, v, h, ink):
    for line in (0.27, 0.73):
        d = abs(v - line)
        h -= 0.048 * bell(d, 0.08)
        loops = bell(d, 0.055) * cut(np.cos(2 * pi * u * 78) - 0.24, 0.5)
        h += 0.084 * loops
        ink += 0.45 * bell(d, 0.07) - 0.36 * loops


def flange(p, u, v, h, ink):
    # U goes around the filter, V crosses its rolled edge to the recessed hub.
    ring = bell(v - 0.68, 0.025)
    h -= 0.074 * ring
    ink += ring
    bolt(np.hypot((v - 0.552) * 8, np.sin(4 * pi * u) * 1.94), h, ink, 0.38)


def drive(p, u, v, h, ink):
    h += 0.025 * np.sin(6 * pi * u) * bell(v - 0.5, 0.2)


def seal(p, u, v, h, ink):
    h += 0.024 * np.cos(v * 10 * pi)
    ink += 0.24 * bell(v - 0.5, 0.07)


def rear(p, u, v, h, ink):
    x, y, z = p.transpose(2, 0, 1)
    d = np.maximum(abs(y) - 5, abs(z - 169.13) - 1.9)
    q = cut(x + 6, 1)
    h += q * (0.08 * cut(d, 0.31) - 0.135 * bell(d, 0.17))
    ink += q * 0.9 * bell(d, 0.23)
    for i in range(-3, 4):
        slot = np.hypot(y - i * 0.94, np.maximum(abs(z - 169.24) - 0.58, 0))
        h -= q * 0.145 * bell(slot, 0.2)
        ink += q * 0.96 * bell(slot, 0.22)


def canister(p, u, v, h, ink):
    x, y, z = p.transpose(2, 0, 1)
    side = cut(y + 14.2, 0.25)
    frame = np.maximum(abs(x - 8.98) - 2.89, abs(z - 169.53) - 1.91)
    ink += 0.93 * side * bell(frame, 0.146)
    h -= 0.133 * side * bell(frame, 0.173)
    for i in range(-1, 2):
        d = np.hypot(x - 8.97 - i * 1.34 - 0.28 * (z - 169.53), np.maximum(abs(z - 169.53) - 0.82, 0))
        q = side * cut(d - 0.34, 0.21)
        h -= 0.115 * q
        ink += 0.93 * q


def shell():
    parts = []

    def add(*args, **kwargs):
        parts.append(Patch(*args, **kwargs))

    add("Shell", CERAMIC, (0, 0, 512, 148), (64, 19), dome, crown)
    add(
        "Jaw",
        CERAMIC,
        (0, 148, 384, 76),
        (48, 9),
        lathe(
            [
                (165.03, 3.8, 11.86, 9.8),
                (165.22, 3.85, 13.37, 10.6),
                (165.96, 3.95, 13.91, 11.3),
                (167.1, 4.04, 14.37, 11.99),
                (169, 4.06, 14.68, 12.66),
                (170.22, 4.05, 14.8, 12.96),
                (171.18, 4, 14.86, 13.18),
                (171.77, 4, 14.65, 13.05),
                (171.87, 4, 13.8, 12.4),
            ],
            2.26,
            -1.7,
            -0.29,
            0.43,
        ),
        lower,
    )
    add(
        "Lens",
        GLASS,
        (0, 224, 340, 64),
        (48, 5),
        lathe(
            [
                (170.96, 3, 14, 12.65),
                (172, 3.06, 14.68, 13.1),
                (174.4, 3.04, 15.17, 13.49),
                (177.2, 3, 15.25, 13.5),
                (179.93, 2.94, 15.03, 13.47),
                (180.8, 2.85, 14.73, 13.28),
            ],
            2.64,
            0.27,
            -0.67,
            0.24,
            tuck=1.35,
        ),
    )
    add(
        "Brow",
        STEEL,
        (0, 288, 400, 24),
        (48, 5),
        lathe(
            [
                (179.46, 1.48, 16.68, 13.45),
                (179.67, 1.48, 17.59, 14.26),
                (179.89, 1.48, 17.75, 14.42),
                (180.41, 1.48, 17.72, 14.41),
                (180.68, 1.48, 17.55, 14.27),
                (180.74, 1.48, 17.26, 14.02),
            ],
            2.24,
            7.21,
        ),
        seal,
    )
    add(
        "Chin seal",
        RUBBER,
        (0, 312, 380, 20),
        (40, 4),
        lathe(
            [
                (171.23, 3.45, 14.88, 12.79),
                (171.65, 3.45, 15.29, 13.5),
                (172.12, 3.45, 15.26, 13.49),
                (172.46, 3.45, 15.07, 13.29),
                (172.48, 3.45, 14.32, 12.8),
            ],
            2.32,
            -1.07,
            -0.52,
        ),
    )
    add(
        "Hood",
        CLOTH,
        (0, 332, 218, 48),
        (28, 5),
        lathe(
            [
                (164.5, 0, 8.05, 8.22),
                (165.5, -0.51, 10.61, 10.43),
                (168.7, -0.5, 11.7, 11.1),
                (173, -0.5, 11.9, 11.86),
                (178, -0.2, 11.7, 11.73),
                (183, -0.3, 11.47, 11.94),
            ],
            2.19,
        ),
        liner,
    )
    add(
        "Collar",
        LEATHER,
        (0, 380, 218, 28),
        (32, 5),
        lathe(
            [
                (164.16, 0.5, 7.54, 7.64),
                (164.41, 0.4, 9.46, 9.78),
                (164.87, 0.35, 10.16, 10.4),
                (165.8, 0.2, 10.75, 10.6),
                (166.42, 0.15, 10.8, 10.55),
                (166.7, 0, 10.17, 10.08),
            ],
            2.2,
            -1.4,
        ),
        stitch,
    )
    add(
        "Nape",
        CERAMIC,
        (0, 408, 288, 44),
        (32, 5),
        lathe(
            [
                (165.1, -0.4, 10.31, 10.34),
                (165.28, -0.55, 11.83, 11.3),
                (166, -0.74, 12.38, 11.96),
                (170.8, -0.57, 13.39, 12.95),
                (171.53, -0.57, 13.33, 12.92),
                (171.75, -0.56, 12.25, 12.38),
            ],
            2.35,
            -0.66,
        ),
        rear,
    )
    add(
        "Rear gasket",
        RUBBER,
        (0, 452, 288, 24),
        (28, 4),
        lathe(
            [
                (171.3, -0.48, 12.35, 12.19),
                (172.22, -0.46, 12.88, 12.95),
                (172.88, -0.45, 12.98, 13.02),
                (174.93, -0.44, 13.2, 13.1),
                (178.17, -0.41, 13.08, 13.31),
            ],
            2.28,
            -0.43,
        ),
        seal,
    )

    # Identical left and right fittings use the same local UV island.
    def fit(key, tile, rect, n, center, axis, rows, power=2, aspect=1, detail=None):
        add(key, tile, rect, (n, len(rows) - 1), fitting(center, axis, rows, power, aspect), detail, True)

    yaxis = (0, -1, 0)
    ear = (1.74, -11.6, 176.1)
    fit(
        "Headset seal",
        RUBBER,
        (0, 476, 266, 36),
        24,
        ear,
        yaxis,
        [(-1.7, 5.08), (0.52, 5.56), (1.57, 5.42), (2.47, 5.05), (2.62, 4.75)],
        2.62,
    )
    fit(
        "Temple",
        CERAMIC,
        (300, 332, 212, 68),
        32,
        ear,
        yaxis,
        [(1.48, 4.97), (2.36, 5.17), (2.88, 5.08), (3.92, 4.34), (4.13, 3.98), (4.17, 3.13), (3.96, 2.89)],
        2.83,
        0.98,
        flange,
    )
    fit(
        "Hinge",
        STEEL,
        (384, 148, 128, 50),
        28,
        ear,
        yaxis,
        [(3.7, 3.08), (4.1, 3.12), (4.33, 2.94), (4.41, 2.32), (4.25, 2.07), (4.25, 0.04)],
        2,
    )
    fit(
        "Cap",
        RUBBER,
        (384, 198, 128, 26),
        24,
        ear,
        yaxis,
        [(4.16, 1.93), (4.46, 2.02), (4.58, 1.86), (4.64, 0.03)],
    )
    can = (6.65, -12.22, 169.69)
    axis = unit(np.array([1.0, -0.17, -0.045]))
    fit(
        "Canister",
        CERAMIC,
        (300, 400, 212, 74),
        32,
        can,
        axis,
        [
            (-7.07, 1.98),
            (-6.52, 3.1),
            (-5.65, 3.46),
            (-4.3, 3.66),
            (-2.2, 3.7),
            (-0.22, 3.7),
            (1.6, 3.71),
            (3.6, 3.71),
            (5.07, 3.79),
            (6.54, 3.96),
            (7.13, 3.92),
            (7.7, 3.42),
            (7.81, 3.07),
            (7.65, 2.53),
        ],
        3.38,
        0.965,
        canister,
    )
    fit(
        "Joint",
        STEEL,
        (266, 476, 160, 36),
        20,
        can,
        axis,
        [(-2.51, 3.64), (-2.38, 3.85), (-1.64, 3.88), (-1.42, 3.68)],
        3.29,
        0.98,
    )
    fit(
        "Intake",
        STEEL,
        (340, 224, 172, 64),
        28,
        can,
        axis,
        [(7.37, 2.98), (7.84, 2.91), (8.07, 2.67), (8.14, 2.18), (7.96, 1.96), (7.85, 1.89)],
        2.55,
    )
    fit(
        "Grille",
        RUBBER,
        (400, 288, 112, 44),
        20,
        can,
        axis,
        [(7.65, 2.04), (7.89, 2.01), (7.84, 1.7), (7.81, 0.004)],
        2.24,
    )
    fit(
        "Fastener",
        RIM,
        (426, 474, 86, 38),
        20,
        ear,
        yaxis,
        [(4.49, 1.15), (4.68, 1.29), (4.84, 1.16), (4.84, 0.68), (4.59, 0.55), (4.59, 0.025)],
        2.4,
        1,
        drive,
    )
    # A forward chin plate, with a tucked rubber lip and protected side walls.
    add(
        "Chin bezel",
        RUBBER,
        (218, 380, 82, 28),
        (28, 4),
        fitting(
            (18.12, 0, 168.61),
            (1, 0, -0.17),
            [(-2.2, 3.8), (-0.04, 4.08), (0.44, 4.10), (0.72, 3.92), (0.72, 3.64)],
            4,
            0.81,
        ),
    )
    add(
        "Chin guard",
        CERAMIC,
        (218, 332, 82, 48),
        (32, 6),
        fitting(
            (18.12, 0, 168.61),
            (1, 0, -0.17),
            [
                (0.46, 3.83),
                (0.78, 3.89),
                (1.21, 3.61),
                (1.32, 3.36),
                (1.35, 2.56),
                (1.49, 2.39),
                (1.52, 0.003),
            ],
            4,
            0.8,
        ),
    )
    return parts


def hardware():
    # Place small lathed fasteners flush against the same surface on each temple.
    from mathutils.bvhtree import BVHTree
    from mathutils import Vector

    patch = shell()[0]
    p, _, _ = patch.grid(201, 101)
    tree = BVHTree.FromPolygons(
        p.reshape(-1, 3).tolist(), [(i, i + 1, i + 202, i + 201) for i in range(201 * 100) if i % 201 != 200]
    )
    parts = []
    for i, (y, z, r) in enumerate([(-4.75, 183.65, 0.53), (-8.88, 184.96, 0.79), (-7.71, 182.27, 0.36)]):
        pos, normal, _, _ = tree.ray_cast(Vector((24, y, z)), Vector((-1, 0, 0)))
        assert pos is not None
        shape = fitting(
            np.array(pos),
            np.array(normal),
            [
                (-0.38, r * 0.91),
                (0.006, r),
                (0.12, r * 0.92),
                (0.145, r * 0.69),
                (0.1, r * 0.48),
                (0.055, r * 0.43),
                (0.05, 0.025),
            ],
            2.3,
        )
        parts.append((shape, STEEL, 12, 6))
    # Steel louvers are real rounded struts. Their ends disappear into the intake ring.
    k = unit(np.array([1.0, -0.17, -0.045]))
    across = unit(np.cross([0, 0, 1], k))
    up = np.cross(k, across)
    can = np.array([6.65, -12.22, 169.69]) + k * 7.99
    for i in range(-2, 3):
        length = 2.06 - 0.078 * i * i
        shape = fitting(
            can + i * 0.597 * up,
            across,
            [(-length, 0.091), (-length + 0.13, 0.158), (length - 0.13, 0.158), (length, 0.091)],
            3.3,
            0.81,
            0.28,
        )
        parts.append((shape, STEEL, 8, 3))
    return parts


def markings(p):
    # Two stencilled digits inside an offset band on the left rear quarter.
    x, y, z = p.transpose(2, 0, 1)
    a = x + 5.33 + 0.18 * (z - 183)
    b = z - 182.7
    side = cut(y + 6, 0.9)
    panel = cut(abs(a) - 3.4, 0.15) * cut(abs(b) - 2.46, 0.17)
    oval = np.maximum(abs(a + 1.09) - 0.91, abs(b) - 1.48)
    digit = cut(oval, 0.12) * cut(-oval - 0.47, 0.1)
    one = np.maximum(
        cut(abs(a - 1.10) - 0.27, 0.11) * cut(abs(b) - 1.48, 0.1),
        cut(abs(b - 1.22) - 0.24, 0.15) * cut(abs(a - 0.83) - 0.51, 0.1),
    )
    bars = cut(abs(a + 4.18) - 0.19, 0.13) * cut(abs(b) - 2.45, 0.14)
    return np.clip(side * (panel * (1 - digit) * (1 - one) + bars), 0, 1)
