"""Close-up of Spare 01. Profiles in centimetres, +X forward, +Z up."""

import numpy as np
from forms import unit, xyz, circle
from meshkit import interp

TAU = np.pi * 2
SHELL = "SK_Spare_A01_Helmet"
parts = {SHELL: (0, 0, 0)}
surfaces = []
part = SHELL


def mount(key, p=(0, 0, 0)):
    global part
    part = key
    parts[key] = p


def add(key, mat, p, reverse=False, mark=False):
    if reverse:
        p = p[:, ::-1]
    assert np.isfinite(p).all()
    surfaces.append((part, key, mat, p, mark))


def loop(n=64, power=2, bevel=None):
    a = TAU * np.arange(n + 1) / n
    if bevel is None:
        return np.stack(circle(a, power), -1)
    # Flat faces, clipped corners and a small radius at each change of direction.
    x, y = np.cos(a), np.sin(a)
    k = 1 / np.maximum.reduce([abs(x), abs(y), (abs(x) + abs(y)) / (2 - bevel)])
    q = np.stack((x * k, y * k), -1)[:-1]
    q = 0.64 * q + 0.18 * (np.roll(q, -1, 0) + np.roll(q, 1, 0))
    return np.vstack((q, q[0]))


def barrel(key, mat, c, axis, rows, shape=None, aspect=1, tilt=0):
    k = unit(np.array(axis, float))
    s = unit(np.cross([0, 0, 1], k))
    t = np.cross(k, s)
    if shape is None:
        shape = loop(32)
    a, b = shape.T
    z, r = np.array(rows).T[:, :, None, None]
    p = (
        c
        + k * (z + tilt * r * b[:, None])
        + r * (a[:, None] * s + b[:, None] * aspect * t)
    )
    add(key, mat, p)
    return p


def bolt(c, axis, r, large=False):
    k = unit(np.array(axis, float))
    c = np.array(c)
    barrel(
        "washer",
        "Rubber",
        c,
        k,
        np.array([[-0.48, 1.05], [0, 1.08], [0.1, 1.02], [0.13, 0.77], [0.05, 0.74]])
        * r,
        loop(20),
    )
    if large:
        barrel(
            "rim",
            "Brass",
            c,
            k,
            np.array(
                [[0.09, 0.92], [0.17, 0.92], [0.22, 0.86], [0.22, 0.69], [0.14, 0.66]]
            )
            * r,
            loop(24),
        )
        r *= 0.81
    rows = (
        np.array(
            [
                [0.02, 0.86],
                [0.15, 0.88],
                [0.23, 0.80],
                [0.24, 0.71],
                [0.25, 0.48],
                [0.21, 0.38],
                [0.063, 0.37],
                [0.045, 0.006],
            ]
        )
        * r
    )
    p = barrel("socket", "Steel", c, k, rows, loop(18))
    # Three samples per flat give the hexagonal tool recess a rolled entry.
    a = TAU * np.arange(19) / 18
    f = np.cos(np.pi / 6) / np.cos((a % (np.pi / 3)) - np.pi / 6)
    for i in range(4, len(rows)):
        center = c + k * rows[i, 0]
        p[i] = center + (p[i] - center) * f[:, None]


def ring(key, mat, rows, power=2.5, dip=0, bevel=None, n=88):
    a, b = loop(n, power, bevel).T
    z, c, l, w = np.array(rows).T[:, :, None]
    p = xyz(c + l * a, w * b, z - dip * ((1 - a) / 2) ** 2)
    add(key, mat, p)
    return p


# Measured transverse stations for the ceramic shell and the overlying service panel.
stations = [
    (179.94, 1.73, 16.9, 13.50),
    (180.11, 1.76, 17.22, 13.78),
    (180.48, 1.77, 17.3, 13.93),
    (181.14, 1.75, 17.05, 13.96),
    (181.56, 1.76, 16.85, 13.91),
    (184.9, 1.34, 15.00, 13.45),
    (185.48, 1.23, 14.58, 13.30),
    (189.28, 0.25, 11.86, 11.92),
    (189.79, 0.15, 11.32, 11.56),
    (192.38, -0.56, 8.35, 8.84),
    (192.65, -0.61, 7.77, 8.23),
    (193.19, -0.66, 5.08, 5.83),
    (193.42, -0.70, 2.1, 2.31),
    (193.45, -0.70, 0.03, 0.03),
]


def dome():
    t = np.linspace(0, 1, 40)
    z, c, l, w = interp(stations, t, mode="linear").T[:, :, None]
    a, b = loop(104, 2.82).T
    x = c + l * a
    y = w * b
    z = z - 7.3 * ((1 - a) / 2) ** 2 * (l / 17.3) ** 2
    # Pressed fold over each temple, sheltered beneath the raised central bridge.
    seam = x - 4.1 - 0.58 * (z - 185) + 1.2 * np.tanh((z - 188) * 1.5)
    d = np.exp(-((seam / 0.41) ** 2)) * np.clip((abs(y) - 6.3) * 2, 0, 1)
    add("shell", "Ceramic", xyz(x, y - 0.22 * b * d, z - 0.08 * d), mark=True)
    # Crown strip follows the shell, with a returned edge and a continuous dark seal.
    zz, cc, ll, ww = interp(stations, np.linspace(0, 10 / 13, 31), mode="linear").T
    for pad, mat in [(True, "Rubber"), (False, "Ceramic")]:
        width = np.interp(
            zz, [179.9, 184.8, 186, 189.5, 192.65], [8.44, 6.34, 6.19, 7.14, 5.96]
        )
        edge = np.array(
            [
                -1,
                -0.999,
                -0.99,
                -0.969,
                -0.91,
                -0.77,
                -0.54,
                -0.27,
                0,
                0.27,
                0.54,
                0.77,
                0.91,
                0.969,
                0.99,
                0.999,
                1,
            ]
        )
        y = (width[:, None] + 0.085 * pad) * edge
        a = (1 - abs(y / ww[:, None]) ** 2.82) ** (1 / 2.82)
        x = cc[:, None] + ll[:, None] * a
        z = zz[:, None] - 7.3 * ((1 - a) / 2) ** 2 * (ll[:, None] / 17.3) ** 2
        n = unit(
            np.cross(
                np.gradient(xyz(x, y, z), axis=1), np.gradient(xyz(x, y, z), axis=0)
            )
        )
        amount = np.interp(
            abs(edge),
            [0, 0.77, 0.91, 0.969, 0.99, 0.999, 1],
            [0.6, 0.6, 0.54, 0.47, 0.39, 0.25, -0.16],
        )
        depth = amount[None, :] - 0.22 * pad
        panel = xyz(x, y, z) + depth[..., None] * n
        # Both ends plunge into the lip and top plate.
        panel[0, :, 2] -= 0.18
        panel[-1, :, 2] += 0.13
        add("bridge" + mat, mat, panel)
    # Bonded support under the removable crown access cover.
    ring(
        "lid base",
        "Ceramic",
        [
            (191.49, -0.62, 7.78, 6.99),
            (192.52, -0.62, 7.92, 6.87),
            (193.02, -0.62, 7.52, 6.58),
            (193.07, -0.62, 7.04, 6.2),
        ],
        bevel=0.35,
    )
    ring(
        "lid gasket",
        "Rubber",
        [
            (191.63, -0.63, 7.54, 6.7),
            (192.87, -0.63, 7.65, 6.67),
            (193.38, -0.63, 7.53, 6.58),
            (193.43, -0.63, 5.64, 4.62),
        ],
        bevel=0.34,
    )
    ring(
        "lid",
        "Paint",
        [
            (193.24, -0.63, 7.44, 6.53),
            (193.44, -0.63, 7.47, 6.55),
            (193.67, -0.63, 7.25, 6.29),
            (193.84, -0.63, 6.66, 5.79),
            (193.94, -0.63, 6.35, 5.52),
            (193.98, -0.63, 5.84, 5.12),
            (194.03, -0.63, 0.02, 0.02),
        ],
        bevel=0.34,
    )
    for sign in (-1, 1):
        for x in (-5.53, 4.2):
            bolt((x, sign * 4.41, 193.99), (0.05, sign * 0.02, 1), 0.43)
    # Seat hardware on the exact polygon surface, never on a flat projection.
    from mathutils.bvhtree import BVHTree

    for key, fixings in [
        ("bridgeCeramic", [(4.46, 182.27, 0.33), (4.1, 187.31, 0.29)]),
        ("shell", [(7.94, 185.11, 0.94), (9.46, 181.85, 0.32)]),
    ]:
        p = next(s[3] for s in surfaces if s[1] == key)
        w = p.shape[1]
        tree = BVHTree.FromPolygons(
            p.reshape(-1, 3).tolist(),
            [
                (i, i + 1, i + 1 + w, i + w)
                for i in range(w * (len(p) - 1))
                if i % w != w - 1
            ],
        )
        for y, z, r in fixings:
            for sign in [-1, 1]:
                point, n, _, _ = tree.ray_cast((24, sign * y, z), (-1, 0, 0))
                assert point
                bolt(point, n, r, r > 0.8)


def jaw():
    ring(
        "jaw",
        "Ceramic",
        [
            (165.2, 3.8, 11.79, 9.3),
            (165.26, 3.9, 12.88, 10.06),
            (165.52, 4, 13.38, 10.44),
            (166.16, 4, 13.83, 10.75),
            (170.72, 4, 14.63, 12.76),
            (171.37, 4, 14.63, 12.82),
            (171.61, 4, 14.46, 12.69),
            (171.7, 4, 13.79, 12.09),
        ],
        bevel=0.47,
        dip=-1.24,
    )
    ring(
        "underlay",
        "Weave",
        [
            (164.63, 0, 8.44, 8.52),
            (164.71, 1.43, 10.99, 9.81),
            (164.84, 3.54, 12.58, 10.05),
            (165.21, 3.78, 12.96, 10.17),
            (165.52, 3.9, 13.07, 10.23),
        ],
        bevel=0.47,
        dip=-1.24,
    )
    ring(
        "cuff",
        "Hide",
        [
            (164.12, 0, 7.53, 7.55),
            (164.24, 0.1, 9.40, 9.45),
            (164.51, 0.2, 10.05, 10.05),
            (164.8, 0.26, 10.34, 10.26),
            (165.24, 0.3, 10.46, 10.35),
            (165.82, 0.33, 10.52, 10.42),
            (166.2, 0.31, 10.6, 10.5),
            (166.4, 0.28, 10.44, 10.3),
        ],
        2.3,
        -1.2,
    )
    ring(
        "hood",
        "Weave",
        [
            (164.67, 0, 8.27, 8.5),
            (165.36, 0.1, 10.77, 10.55),
            (168, -0.6, 12.2, 11.85),
            (175, -0.36, 12.48, 12.31),
            (183, -0.3, 11.99, 11.5),
        ],
        2.24,
    )
    # Padded edge beneath the chin, with separate leather piping and thread.
    for offset, mat, r in [
        (0, "Weave", 0.54),
        (-0.39, "Hide", 0.17),
        (0.38, "Hide", 0.16),
    ]:
        a, b = loop(88, bevel=0.47).T
        ang = np.linspace(0, TAU, 11)[:, None]
        p = xyz(
            3.75 + (12.85 + r * np.cos(ang)) * a,
            (10.13 + r * np.cos(ang)) * b,
            165.21 + offset + r * np.sin(ang) + 1.23 * ((1 - a) / 2) ** 2,
        )
        add("piping" + str(offset), mat, p)
    for i in range(45):
        a, b = loop(144, bevel=0.47)[i - 22]
        p = (3.75 + 13.41 * a, 10.69 * b, 165.19 + 1.23 * ((1 - a) / 2) ** 2)
        dx, dy = (
            loop(144, bevel=0.47)[(i - 21) % 144]
            - loop(144, bevel=0.47)[(i - 23) % 144]
        )
        barrel(
            "thread",
            "Hide",
            p,
            (dx * 13, dy * 10, 0),
            [(-0.21, 0.019), (-0.15, 0.064), (0.15, 0.064), (0.21, 0.019)],
            loop(6),
        )
    ring(
        "nape",
        "Paint",
        [
            (165.85, -0.45, 10.8, 10.4),
            (166.09, -0.58, 11.62, 11.25),
            (166.42, -0.63, 12.09, 11.67),
            (170.74, -0.65, 13.03, 12.53),
            (171.48, -0.64, 13.05, 12.54),
            (171.75, -0.6, 12.94, 12.47),
            (171.81, -0.6, 12.55, 12.17),
        ],
        bevel=0.46,
        dip=-0.65,
    )
    ring(
        "rear gasket",
        "Rubber",
        [
            (171.26, -0.46, 12.55, 12.47),
            (172.37, -0.43, 13.06, 12.73),
            (173, -0.41, 13.1, 12.82),
            (180, -0.4, 12.81, 12.89),
        ],
        2.7,
        -0.52,
    )
    ring(
        "seal",
        "Rubber",
        [
            (171.03, 3.4, 14.08, 12.89),
            (171.4, 3.4, 15.22, 13.31),
            (171.61, 3.4, 15.47, 13.45),
            (172.11, 3.4, 15.41, 13.44),
            (172.21, 3.4, 15.26, 13.4),
            (172.28, 3.4, 14.45, 13.1),
        ],
        2.85,
        -0.98,
    )
    ring(
        "trim",
        "Steel",
        [
            (171.32, 3.4, 15.17, 13.27),
            (171.46, 3.4, 15.49, 13.5),
            (171.68, 3.4, 15.53, 13.52),
            (171.79, 3.4, 15.4, 13.47),
        ],
        2.85,
        -0.98,
    )
    ring(
        "bill",
        "Paint",
        [
            (179.21, 1.84, 16.83, 13.54),
            (179.41, 1.84, 17.69, 14.03),
            (179.61, 1.84, 17.81, 14.08),
            (179.98, 1.84, 17.81, 14.08),
            (180.16, 1.84, 17.63, 14.03),
            (180.26, 1.84, 16.89, 13.44),
        ],
        2.82,
        7.08,
    )
    ring(
        "hem",
        "Steel",
        [
            (179.31, 1.84, 17.46, 13.91),
            (179.43, 1.84, 17.76, 14.07),
            (179.53, 1.84, 17.84, 14.14),
            (179.61, 1.84, 17.78, 14.06),
        ],
        2.82,
        7.08,
    )
    ring(
        "bill seal",
        "Rubber",
        [
            (178.89, 1.84, 16.03, 13.39),
            (178.93, 1.84, 17.02, 13.67),
            (179.14, 1.84, 17.46, 13.94),
            (179.42, 1.84, 17.52, 13.95),
            (179.5, 1.84, 17.04, 13.6),
        ],
        2.82,
        7.08,
    )
    for i in range(3):
        barrel(
            "back vent",
            "Steel",
            (-15.27 + i * 0.34, 0, 176.27 + i * 1.52),
            (-1, 0, 0.24),
            [
                (-2.13, 3.62),
                (-0.24, 3.74),
                (0.07, 3.62),
                (0.13, 3.38),
                (0.12, 3.03),
                (-0.07, 2.91),
                (-0.09, 0.04),
            ],
            loop(32, bevel=0.27),
            0.154,
        )
        barrel(
            "back mesh",
            "Rubber",
            (-15.27 + i * 0.34, 0, 176.27 + i * 1.52),
            (-1, 0, 0.24),
            [(-0.21, 2.88), (-0.045, 2.93), (-0.025, 0.01)],
            loop(32, bevel=0.27),
            0.154,
        )
    mount("SM_H01_Visor", (1.74, 0, 176.1))
    # A continuous 3.2 mm lens returns on the inside. The visor ends sit inside the pivots.
    a, b = circle(np.linspace(-1.72, 1.72, 121), 2.75)
    for key, mat, offset in [("shade", "Rubber", -0.78), ("glass", "Visor", 0)]:
        r = np.array(
            [
                (171.26, 14.22),
                (171.54, 14.81),
                (172.14, 15.04),
                (173.28, 15.26),
                (175.14, 15.4),
                (176.48, 15.41),
                (178.43, 15.25),
                (179.67, 14.95),
                (180.41, 14.52),
            ]
        )
        z, l = r.T[:, :, None]
        p = xyz(
            3 + (l + offset) * a,
            (13.15 + (l - 15) * 0.63 + offset) * b,
            z + 0.64 * (1 - a * a),
        )
        if mat == "Visor":
            normal = unit(np.cross(np.gradient(p, axis=1), np.gradient(p, axis=0)))
            inner = p - 0.32 * normal
            assert np.allclose(np.linalg.norm(inner - p, axis=-1), 0.32)
            p = np.concatenate((p, inner[::-1], p[:1]))
        add(key, mat, p)
    mount("SM_H01_Chin", (18.52, 0, 168.61))
    for mat, x, r in [("Rubber", 18.81, 5.74), ("Ceramic", 19.1, 5.46)]:
        p = barrel(
            "chin" + mat,
            mat,
            (x, 0, 168.49),
            (1, 0, -0.17),
            [
                (-2, r * 0.92),
                (-0.14, r),
                (0.16, r),
                (0.43, r - 0.19),
                (0.76, r - 0.71),
                (0.81, r - 0.86),
                (0.84, 0.015),
            ],
            loop(64, bevel=0.31),
            0.59,
        )
        h = p[..., 2] - 168
        p[..., 1] *= 1 + 0.054 * h
        p[..., 0] -= 0.12 * abs(p[..., 1])
        p[..., 2] += np.maximum(
            0, np.minimum(0.97, 2.19 - abs(p[..., 1]) * 0.78)
        ) * np.clip(-h * 0.56, 0, 1)
    barrel(
        "breath valve",
        "Rubber",
        (19.02, 0, 166.23),
        (1, 0, -0.17),
        [(-2.87, 2.52), (-0.07, 2.53), (0.17, 2.17), (0.21, 1.94), (0.22, 0.04)],
        loop(36, bevel=0.39),
        0.52,
    )
    for sign in [-1, 1]:
        bolt((19.97, sign * 3.58, 170.06), (1, sign * 0.14, -0.17), 0.37)
        for i in range(2):
            c = (17.26, sign * 7.43, 168.11 + i * 0.87)
            barrel(
                "exhaust",
                "Rubber",
                c,
                (1, sign * 0.84, -0.19),
                [
                    (-0.93, 1.34),
                    (0.26, 1.41),
                    (0.39, 1.28),
                    (0.41, 1.02),
                    (0.31, 0.91),
                    (0.28, 0.03),
                ],
                loop(20, bevel=0.29),
                0.245,
            )


def fittings(sign):
    side = "R" if sign < 0 else "L"
    ear = (1.74, 11.6 * sign, 176.1)
    axis = (0, sign, 0)
    mount("SM_H01_Pivot_" + side, ear)
    barrel(
        "ear seal",
        "Rubber",
        ear,
        axis,
        [(-1.76, 4.76), (0.4, 5.25), (1.74, 5.19), (2.56, 4.88), (2.62, 4.16)],
        loop(48, bevel=0.43),
    )
    barrel(
        "ear",
        "Ceramic",
        ear,
        axis,
        [
            (1.9, 4.84),
            (2.36, 5.02),
            (2.68, 4.96),
            (3.86, 4.05),
            (4, 3.8),
            (4.03, 3.5),
            (4.02, 2.4),
            (3.94, 2.21),
            (3.69, 2.14),
        ],
        loop(56, bevel=0.43),
        1.01,
    )
    barrel(
        "pivot",
        "Steel",
        ear,
        axis,
        [
            (3.42, 2.54),
            (4, 2.54),
            (4.11, 2.42),
            (4.14, 2.16),
            (4.24, 2.1),
            (4.26, 1.9),
            (4.1, 1.75),
            (4.09, 0.01),
        ],
        loop(36),
    )
    bolt((1.74, 15.77 * sign, 176.1), axis, 1.34, True)
    for d in (-1, 1):
        bolt((1.74 + d * 2.39, 15.6 * sign, 176.1 + d * 2.27), axis, 0.37)
    c = np.array([6.65, sign * 12.22, 169.69])
    k = unit(np.array([1.0, sign * 0.155, -0.045]))
    up = np.cross(k, unit(np.cross([0, 0, 1], k)))
    across = unit(np.cross([0, 0, 1], k))
    mount("SM_H01_Filter_" + side, tuple(c))
    shape = loop(48, bevel=0.32)
    barrel(
        "filter",
        "Paint",
        c,
        k,
        [
            (-6.59, 0.01),
            (-6.67, 2.54),
            (-6.64, 2.92),
            (-6.39, 3.28),
            (-5.9, 3.57),
            (-5.45, 3.59),
            (4.16, 3.64),
            (4.46, 3.56),
            (4.58, 3.14),
            (4.61, 0.02),
        ],
        shape,
        0.93,
    )
    barrel(
        "strap",
        "Steel",
        c,
        k,
        [
            (-3.56, 3.45),
            (-3.47, 3.67),
            (-3.31, 3.74),
            (-2.2, 3.74),
            (-2.02, 3.68),
            (-1.96, 3.51),
        ],
        shape,
        0.94,
    )
    barrel(
        "filter seal",
        "Rubber",
        c,
        k,
        [
            (4.15, 3.09),
            (4.28, 3.68),
            (4.40, 3.71),
            (4.59, 3.74),
            (4.85, 3.71),
            (4.98, 3.11),
        ],
        shape,
        0.93,
    )
    barrel(
        "lock",
        "Steel",
        c,
        k,
        [(4.52, 3.55), (4.59, 3.77), (4.74, 3.79), (4.87, 3.65)],
        shape,
        0.94,
    )
    barrel(
        "cap",
        "Ceramic",
        c,
        k,
        [
            (4.73, 3.29),
            (4.84, 3.74),
            (4.97, 3.85),
            (6.69, 3.85),
            (6.91, 3.76),
            (7.63, 3.13),
            (7.71, 2.94),
            (7.76, 2.59),
            (7.69, 2.4),
            (7.1, 2.31),
        ],
        shape,
        0.93,
    )
    barrel(
        "intake",
        "Steel",
        c,
        k,
        [
            (6.63, 2.67),
            (7.58, 2.54),
            (7.76, 2.46),
            (7.78, 2.24),
            (7.64, 2.11),
            (7.14, 1.93),
            (6.98, 1.91),
            (6.96, 0.02),
        ],
        loop(40, 2.62),
    )
    barrel(
        "intake lip",
        "Brass",
        c,
        k,
        [(7.2, 2), (7.31, 2.04), (7.33, 1.93), (7.14, 1.88)],
        loop(36, 2.56),
    )
    barrel("foam", "Rubber", c, k, [(6.96, 1.93), (7.02, 1.9), (7.05, 0.02)], loop(32))
    for i in range(-3, 4):
        half = 1.98 - 0.064 * i * i
        barrel(
            "louver",
            "Steel",
            c + k * 7.28 + up * 0.48 * i,
            across,
            [(-half, 0.09), (-half + 0.08, 0.131), (half - 0.08, 0.131), (half, 0.094)],
            loop(8, 3),
            0.84,
            0.49,
        )
    for i in (-1, 1):
        bolt(c + k * 5.77 + across * sign * 3.86 + up * i * 1.72, sign * across, 0.35)
    bolt(c - k * 2.81 + across * sign * 3.73, sign * across, 0.46)
    for i in range(3):
        q = c + k * (0.02 + i * 1.23) + across * sign * 3.64
        barrel(
            "fin",
            "Steel",
            q,
            sign * across,
            [
                (-0.22, 0.39),
                (0.03, 0.38),
                (0.106, 0.31),
                (0.12, 0.26),
                (0.018, 0.21),
                (0.015, 0.01),
            ],
            loop(20, bevel=0.44),
            3.22,
            0.04,
        )


def build():
    dome()
    jaw()
    fittings(-1)
    fittings(1)
    return parts, surfaces
