"""Field bench, workholding and repair of a bearing housing."""

import itertools
from math import cos, sin, tau


def rack(p):
    markings(p)
    B = p.box
    for x in (-2.425, -0.075):
        for y in (0.469, 1.219):
            B("Paint", (x, y, 0.489), (0.131, 0.133, 0.955), 0.009)
            B("Rim", (x, y, 0.025), (0.202, 0.208, 0.063), 0.008)
            B("Steel", (x, y, 0.165), (0.14, 0.141, 0.201), 0.009)
            for z in (0.206, 0.85, 0.905):
                p.bolt(x, y - 0.07, z, 0.017)
        B("Paint", (x, 0.835, 0.226), (0.1, 0.891, 0.09))
        B("Paint", (x, 1.258, 1.59), (0.07, 0.08, 1.17))
    B("Paint", (-1.25, 1.247, 1.768), (2.317, 0.107, 0.743), 0.021)
    for z in (1.43, 2.1):
        B("Rim", (-1.25, 1.182, z), (2.32, 0.014, 0.025))
        for i in range(10):
            p.bolt(-2.358 + i * 0.246, 1.167, z, 0.009)
    for i in range(22):
        B("Black", (-2.31 + i * 0.101, 1.191, 1.549), (0.055, 0.007, 0.012))
    B("Paint", (-1.25, 0.84, 0.869), (2.492, 0.821, 0.161), 0.011)
    B("Rim", (-1.25, 0.419, 0.923), (2.5, 0.027, 0.039))
    B("Steel", (-1.25, 0.856, 0.233), (2.39, 0.793, 0.048))
    for j in range(4):
        B("Wood", (-1.25, 0.461 + j * 0.257, 0.994), (2.654, 0.253, 0.132), 0.009)
    for x in (-2.465, -0.035):
        B("Steel", (x, 0.844, 1.005), (0.058, 1.044, 0.121))
        for y in (0.402, 0.824, 1.283):
            p.rod("Tool", (x, y, 1.06), (x, y, 1.07), 0.016, 6)
    for i in range(3):
        x = -2.004 + i * 0.754
        B("Paint", (x, 0.695, 0.664), (0.723, 0.547, 0.243), 0.012)
        for j in range(2):
            z = 0.611 + j * 0.114
            B("Enamel", (x, 0.41, z), (0.698, 0.028, 0.106), 0.012)
            B("Black", (x, 0.392, z), (0.245, 0.014, 0.054))
            p.pipe(
                "Tool",
                [
                    (x - 0.093, 0.388, z),
                    (x - 0.093, 0.359, z - 0.008),
                    (x + 0.093, 0.359, z - 0.008),
                    (x + 0.093, 0.388, z),
                ],
                0.011,
            )
            B("Paper", (x + 0.241, 0.392, z), (0.091, 0.003, 0.035))
            for k in range(i + j + 1):
                B("Black", (x + 0.21 + k * 0.014, 0.39, z), (0.007, 0.002, 0.023))
    for i in range(2):
        x = -2.04 + 0.76 * i
        B("Black", (x, 0.819, 0.387), (0.667, 0.571, 0.251), 0.024)
        B("Steel", (x, 0.816, 0.486), (0.686, 0.581, 0.064), 0.011)
        for a in (-1, 1):
            B("Rim", (x + 0.237 * a, 0.522, 0.455), (0.046, 0.036, 0.096))
        B("Brass", (x, 0.524, 0.387), (0.183, 0.017, 0.041))
    for i in range(5):
        x = -1.98 + 0.347 * i
        B("Steel", (x, 1.073, 1.16), (0.336, 0.278, 0.199), 0.009)
        B("Paint", (x, 0.927, 1.166), (0.321, 0.024, 0.165))
        B("Rim", (x, 0.893, 1.203), (0.161, 0.056, 0.021))
        for j in range(1 + i):
            B("Ivory", (x - 0.049 + j * 0.019, 0.912, 1.146), (0.009, 0.005, 0.029))
    for i in range(7):
        x = -2.21 + i * 0.173
        p.rod("Brass", (x, 1.204, 1.987), (x, 1.115, 1.987), 0.012)
        if i != 3:
            length = 0.347 - 0.021 * i
            wrench(
                p,
                x,
                1.145,
                1.987 - (0.020 * length / 0.32 - 0.012),
                length,
                lean=(0.013, -0.024, 0.246, 0, -0.038, 0.014, 0.026)[i],
                alloy=("Patina", "Forged", "Oilsteel")[i % 3],
            )
    # The missing wrench is at the workpiece. A second peg supports the inclined one.
    p.rod("Brass", (-1.841, 1.204, 1.839), (-1.841, 1.122, 1.839), 0.011)
    for j in range(4):
        x = -0.865 + 0.135 * j
        tip = (1.486, 1.574, 1.523, 1.626)[j]
        radius = (0.0075, 0.005, 0.0065, 0.0048)[j]
        p.rod("Milled", (x, 1.127, tip + 0.026), (x, 1.127, 1.854), radius, 22)
        if j in (0, 2):
            rows = []
            for dz, w, d in (
                (0, 1.25, 0.112),
                (0.004, 1.27, 0.14),
                (0.019, 1.16, 0.52),
                (0.028, 0.99, 0.84),
                (0.031, 0.88, 0.92),
            ):
                rows.append(
                    [
                        (x + a * w * radius, 1.127 + b * d * radius, tip + dz)
                        for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))
                    ]
                )
            p.sweep("Burnished", rows)
        else:
            rows = []
            for dz, outer, inner in (
                (0, 0.17, 0.13),
                (0.006, 0.68, 0.28),
                (0.013, 1, 0.43),
                (0.019, 1, 0.8),
                (0.027, 1, 0.98),
            ):
                row = []
                for k in range(16):
                    theta = (k + 0.5) * tau / 16
                    r = radius * (outer if k % 4 in (0, 3) else inner)
                    row.append((x + r * cos(theta), 1.127 + r * sin(theta), tip + dz))
                rows.append(row)
            p.sweep("Burnished", rows)
        flange = (0.03, 0.024, 0.027, 0.023)[j]
        p.ring("Milled", (x, 1.127, 1.826), flange, 0.012, 0.008, "z", 26)
        p.pipe(
            "Red" if j < 2 else "Black",
            [(x, 1.127, z) for z in (1.824, 1.836, 1.859, 1.942, 1.958)],
            [0.024, 0.029, 0.021, 0.028, 0.019],
        )
        p.ring("Rim", (x, 1.127, 1.846), 0.027, 0.007, 0.006, "z", 18)
        p.ring("Brass", (x, 1.127, 1.943), 0.0285, 0.006, 0.007, "z", 18)
        if p.lod < 2:
            for a in range(6):
                t = a * tau / 6
                p.rod(
                    "Black",
                    (x + 0.021 * cos(t), 1.127 + 0.021 * sin(t), 1.865),
                    (x + 0.026 * cos(t), 1.127 + 0.026 * sin(t), 1.932),
                    0.0029,
                    8,
                )
    B("Steel", (-0.663, 1.128, 1.808), (0.649, 0.154, 0.034))


def wrench(p, x, y, z, length, angle=None, lean=0, alloy="Patina"):
    """Drop-forged handle, round outside, six true flats in the box end."""
    k = length / 0.32

    def pos(a, b, c):
        if angle is None:
            return (
                x + (a * cos(lean) + b * sin(lean)) * k,
                y + c * k,
                z + (a * sin(lean) - b * cos(lean)) * k,
            )
        return (
            x + (b * cos(angle) - a * sin(angle)) * k,
            y + (b * sin(angle) + a * cos(angle)) * k,
            z + c * k,
        )

    rows = []
    n = (36, 24, 12, 72)[p.lod]
    for i in range(n):
        t = tau * i / n
        bore = 0.020 / cos((t + tau / 12) % (tau / 6) - tau / 12)
        rows.append(
            [
                pos(r * cos(t), r * sin(t), d)
                for r, d in (
                    (bore, -0.009),
                    (bore + 0.002, -0.011),
                    (0.034, -0.011),
                    (0.037, -0.008),
                    (0.037, 0.008),
                    (0.034, 0.011),
                    (bore + 0.002, 0.011),
                    (bore, 0.009),
                )
            ]
        )
    first = len(p.m)
    p.sweep(alloy, rows, True)
    for j in range(first, len(p.m), 8):
        for slot in (0, 5, 6, 7):
            p.m[j + slot] = "Tool"
    rows = []
    for b, w in ((0.028, 0.019), (0.057, 0.014), (0.159, 0.012), (0.244, 0.014), (0.265, 0.021)):
        rows.append(
            [
                pos(a, b, c)
                for a, c in (
                    (-w, -0.005),
                    (-w + 0.002, -0.008),
                    (w - 0.002, -0.008),
                    (w, -0.005),
                    (w, 0.005),
                    (w - 0.002, 0.008),
                    (-w + 0.002, 0.008),
                    (-w, 0.005),
                )
            ]
        )
    p.sweep(alloy, rows)
    for side in (-1, 1):
        p.sweep(
            "Oilsteel",
            [
                [
                    pos(a, b, side * d)
                    for a, d in ((-w, 0.0077), (w, 0.0077), (w, 0.0083), (-w, 0.0083))
                ]
                for b, w in ((0.056, 0.003), (0.06, 0.007), (0.231, 0.007), (0.235, 0.003))
            ],
        )
    # Tapered open end with parallel flats and a relieved throat.
    jaw = [
        (-0.014, 0.249),
        (-0.019, 0.253),
        (-0.027, 0.257),
        (-0.034, 0.264),
        (-0.038, 0.271),
        (-0.04, 0.283),
        (-0.039, 0.292),
        (-0.036, 0.302),
        (-0.033, 0.307),
        (-0.027, 0.314),
        (-0.023, 0.315),
        (-0.022, 0.313),
        (-0.018, 0.297),
        (-0.014, 0.281),
        (-0.011, 0.278),
        (-0.005, 0.277),
        (0.016, 0.2825),
        (0.023, 0.2865),
        (0.0248, 0.2907),
        (0.0208, 0.3067),
        (0.0168, 0.3227),
        (0.019, 0.325),
        (0.024, 0.324),
        (0.034, 0.318),
        (0.041, 0.31),
        (0.045, 0.30),
        (0.046, 0.289),
        (0.043, 0.278),
        (0.037, 0.268),
        (0.027, 0.259),
        (0.019, 0.254),
        (0.014, 0.249),
    ]
    first = len(p.m)
    p.sweep(
        alloy,
        [
            [pos(a * s, 0.289 + (b - 0.289) * s, c) for a, b in jaw]
            for c, s in ((-0.011, 0.94), (-0.009, 1), (0.009, 1), (0.011, 0.94))
        ],
    )
    for i in (0, 1, 2):
        for j in range(10, 22):
            p.m[first + i * len(jaw) + j] = "Tool"
    if p.lod < 2:
        # Forge stamp in millimetres on the exposed side of the web.
        depth = -0.00846 if angle is None else 0.00846
        segments = {
            "0": "abcdef",
            "1": "bc",
            "2": "abdeg",
            "3": "abcdg",
            "4": "bcfg",
            "5": "acdfg",
            "6": "acdefg",
            "7": "abc",
            "8": "abcdefg",
            "9": "abcdfg",
        }
        lines = [
            ((-1, 1), (1, 1)),
            ((1, 1), (1, 0)),
            ((1, 0), (1, -1)),
            ((1, -1), (-1, -1)),
            ((-1, -1), (-1, 0)),
            ((-1, 0), (-1, 1)),
            ((-1, 0), (1, 0)),
        ]
        for i, digit in enumerate(str(round(40 * k))):
            for segment in segments[digit]:
                a, b = lines[ord(segment) - 97]

                def stamp(pt, i=i):
                    u, v = pt
                    return pos((i - 0.5) * 0.006 + u * 0.002, 0.082 - 0.005 * v, depth)

                p.rod("Milled", stamp(a), stamp(b), 0.00047, 6)


def vise(p):
    x = -2.044
    # Bolted edge protector in front of the wooden top.
    p.box("Rim", (x, 0.296, 1.038), (0.392, 0.078, 0.041), 0.006)
    for side in (-1, 1):
        p.bolt(x + 0.154 * side, 0.257, 1.037, 0.011)
    B = p.box
    for z, r, h, mat in [
        (1.06, 0.169, 0.019, "Oilsteel"),
        (1.079, 0.153, 0.031, "Casting"),
        (1.11, 0.129, 0.009, "Scuff"),
    ]:
        p.rod(mat, (x, 0.512, z), (x, 0.512, z + h), r, 48)
    for a in range(4):
        t = tau * (a + 0.5) / 4
        u, v = x + 0.146 * cos(t), 0.512 + 0.146 * sin(t)
        p.rod("Casting", (u, v, 1.062), (u, v, 1.094), 0.039, 20)
        p.ring("Rim", (u, v, 1.098), 0.026, 0.015, 0.008)
        p.rod("Patina", (u, v, 1.098), (u, v, 1.121), 0.019, 6)

    # Flared casting, sliding dovetail and replaceable clamping inserts.
    def cast(y, profile):
        rows = []
        import numpy as np

        profile = np.array(profile)
        if p.lod != 2:
            for _ in range(2 if p.lod in (0, -1) else 1):
                left = 0.75 * profile[:-1] + 0.25 * profile[1:]
                right = 0.25 * profile[:-1] + 0.75 * profile[1:]
                profile = np.vstack(
                    (profile[0], np.stack((left, right), axis=1).reshape(-1, 4), profile[-1])
                )
        count = (52, 32, 20, 80)[p.lod]
        for z, a, b, dy in profile:
            row = []
            for j in range(count):
                t = tau * j / count
                u, v = cos(t), sin(t)
                row.append(
                    (
                        x + a * u / max(0.0001, abs(u)) ** 0.61,
                        y + dy + b * v / max(0.0001, abs(v)) ** 0.61,
                        z,
                    )
                )
            rows.append(row)
        p.sweep("Casting", rows)

    cast(
        0.517,
        [
            (1.115, 0.11, 0.099, 0),
            (1.136, 0.119, 0.118, 0),
            (1.162, 0.097, 0.128, 0.006),
            (1.216, 0.094, 0.141, 0.018),
            (1.251, 0.084, 0.133, 0.022),
            (1.264, 0.078, 0.115, 0.019),
        ],
    )
    B("Patina", (x, 0.639, 1.26), (0.143, 0.148, 0.029), 0.008)
    B("Slide", (x, 0.35, 1.201), (0.146, 0.331, 0.091), 0.012)
    for side in (-1, 1):
        B("Tool", (x + side * 0.073, 0.351, 1.217), (0.004, 0.295, 0.018), 0.001)
    for y, sgn in ((0.287, 1), (0.483, -1)):
        cast(
            y,
            [
                (1.161, 0.058, 0.043, 0),
                (1.19, 0.079, 0.065, -sgn * 0.013),
                (1.226, 0.078, 0.064, -sgn * 0.012),
                (1.262, 0.085, 0.044, 0),
                (1.278, 0.113, 0.048, 0),
                (1.303, 0.139, 0.058, 0),
                (1.319, 0.144, 0.054, 0),
                (1.34, 0.138, 0.047, 0.004 * sgn),
                (1.344, 0.13, 0.042, 0.005 * sgn),
            ],
        )
        B("Milled", (x, y + sgn * 0.058, 1.345), (0.279, 0.021, 0.047), 0.0035)
        for side in (-1, 1):
            p.bolt(x + side * 0.099, y - 0.054, 1.319, 0.009)
        if p.lod < 2:
            for j in range(58):
                u = x - 0.132 + 0.0046 * j
                for d in (-1, 1):
                    p.rod(
                        "Rim",
                        (u - 0.003 * d, y + sgn * 0.0687, 1.326),
                        (u + 0.003 * d, y + sgn * 0.0687, 1.365),
                        0.00071,
                        6,
                    )
    # Screw and thrust collar. Keep the cross bar free of the bench edge.
    p.rod("Slide", (x, 0.09, 1.204), (x, 0.485, 1.204), 0.025, 28)
    if p.lod < 2:
        p.pipe(
            "Milled",
            [
                (x + 0.025 * cos(t * 0.45), 0.143 + t * 0.00051, 1.204 + 0.025 * sin(t * 0.45))
                for t in range(122)
            ],
            0.0026,
            7,
        )
    p.pipe(
        "Burnished",
        [(x, y, 1.204) for y in (0.072, 0.075, 0.081, 0.093, 0.122, 0.133, 0.141, 0.145)],
        [0.018, 0.027, 0.039, 0.043, 0.043, 0.037, 0.031, 0.026],
        32,
    )
    for y, r, h, mat in (
        (0.067, 0.017, 0.007, "Rim"),
        (0.056, 0.012, 0.013, "Tool"),
        (0.196, 0.041, 0.016, "Brass"),
        (0.211, 0.051, 0.021, "Forged"),
    ):
        p.rod(mat, (x, y, 1.204), (x, y + h, 1.204), r, 6 if h == 0.013 else 28)
    p.ring("Tool", (x, 0.082, 1.204), 0.04, 0.004, 0.004, "y", 32)

    def bar(t):
        return (x + t * 0.577, 0.106, 1.204 + t * 0.817)

    p.rod("Burnished", bar(-0.23), bar(0.128), 0.0095, 28)
    for t, d in ((-0.23, -1), (0.128, 1)):
        profile = [(-0.006, 0.0094), (-0.003, 0.0098), (-0.001, 0.011), (0, 0.012)]
        for j in range(15):
            angle = -0.78 + j * 2.29 / 14
            profile.append((0.012 + 0.016 * sin(angle), 0.016 * cos(angle)))
        p.pipe("Milled", [bar(t + d * a) for a, r in profile], [r for a, r in profile], 40)
    p.ring("Brass", (x, 0.385, 1.429), 0.106, 0.037, 0.058, "y")
    p.ring("Tool", (x, 0.385, 1.429), 0.077, 0.009, 0.064, "y")
    p.ring("Rim", (x, 0.355, 1.429), 0.104, 0.0018, 0.003, "y", 56)
    p.ring("Gold", (x, 0.355, 1.429), 0.081, 0.002, 0.003, "y", 56)
    for i in range(6):
        t = tau * i / 6
        p.ring(
            "Tool", (x + 0.09 * cos(t), 0.354, 1.429 + 0.09 * sin(t)), 0.008, 0.0026, 0.004, "y", 18
        )
        p.rod(
            "Black",
            (x + 0.09 * cos(t), 0.354, 1.429 + 0.09 * sin(t)),
            (x + 0.09 * cos(t), 0.36, 1.429 + 0.09 * sin(t)),
            0.006,
        )
    if p.lod < 2:
        # Broken ribbon chips and small fragments in the sweep under the jaws.
        for i in range(58 if p.lod != 1 else 24):
            u, v = x + p.r.uniform(0.15, 0.353), p.r.uniform(0.36, 0.572)
            tilt = p.r.uniform(0, tau)
            r = p.r.uniform(0.001, 0.006)
            bend = p.r.uniform(0.9, 7.5)
            step = p.r.uniform(0.0004, 0.0016)
            width = p.r.uniform(0.0007, 0.0019)
            rows = []
            for k in range(10):
                a = bend * k / 9
                row = []
                for du, dr in ((-width, 0), (width, 0), (width, 0.00033), (-width, 0.00033)):
                    dx, dy = du + step * a, (r + dr) * sin(a)
                    row.append(
                        (
                            u + dx * cos(tilt) - dy * sin(tilt),
                            v + dx * sin(tilt) + dy * cos(tilt),
                            1.06035 + r - (r + dr) * cos(a),
                        )
                    )
                rows.append(row)
            p.sweep(p.r.choice(["Brass", "Patina", "Slide", "Milled"]), rows)


def work(p):
    B = p.box
    wrench(p, -1.59, 0.465, 1.07, 0.284, 0.32)
    wrench(p, -1.108, 0.826, 1.069, 0.24, -0.29, alloy="Forged")
    p.ring("Rim", (-1.513, 0.734, 1.081), 0.103, 0.026, 0.042)
    for i in range(8):
        t = tau * i / 8
        u, v = -1.513 + 0.09 * cos(t), 0.734 + 0.09 * sin(t)
        p.rod("Tool", (u, v, 1.102), (u, v, 1.113), 0.009, 6)
    for j in range(5):
        u, v = -1.363 + j * 0.042, 0.793 + 0.015 * sin(j)
        p.ring("Brass", (u, v, 1.068), 0.018, 0.008, 0.016, "z", 6)
    x, y = -0.785, 0.515
    p.pipe(
        "Wood",
        [(x + t, y + 0.44 * t, 1.086) for t in (0, 0.021, 0.179, 0.245, 0.37)],
        [0.021, 0.025, 0.014, 0.018, 0.02],
        16,
    )
    B("Tool", (x + 0.329, y + 0.145, 1.093), (0.063, 0.169, 0.065), 0.011, 0.414)
    p.rod("Tool", (x + 0.36, y + 0.078, 1.093), (x + 0.381, y + 0.029, 1.093), 0.033, 24)
    for sign in (-1, 1):
        p.pipe(
            "Rim",
            [
                (x + 0.305 + sign * 0.012, y + 0.207, 1.093),
                (x + 0.28 + sign * 0.014, y + 0.269, 1.09),
                (x + 0.26 + sign * 0.017, y + 0.3, 1.068),
            ],
            [0.016, 0.013, 0.008],
        )
    x, y = -0.214, 0.81
    p.pipe(
        "Red",
        [(x, y, z) for z in (1.06, 1.076, 1.187, 1.207, 1.23)],
        [0.078, 0.084, 0.084, 0.071, 0.032],
        32,
    )
    for z, r in ((1.071, 0.086), (1.188, 0.086), (1.23, 0.041)):
        p.ring("Rim", (x, y, z), r, 0.008, 0.014)
    ts = [i / 23 for i in range(24)]
    spout = [(x - 0.147 * u * u, y, 1.229 + 0.262 * u - 0.066 * u * u) for u in ts]
    p.pipe("Brass", spout, [0.004 + 0.017 * (1 - u) ** 3 for u in ts], 20)
    p.pipe("Milled", spout[-3:], 0.0047, 20)
    p.rod("Black", spout[-1], (x - 0.1476, y, 1.4253), 0.0025)
    p.pipe(
        "Red",
        [(x + 0.058, y, 1.19), (x + 0.123, y, 1.19), (x + 0.129, y, 1.121), (x + 0.068, y, 1.097)],
        0.009,
    )
    for j in range(8):
        r = 0.034 if not j else p.r.uniform(0.003, 0.015)
        u, v = (
            (-0.29, 0.552)
            if not j
            else (-0.29 + p.r.uniform(-0.056, 0.087), 0.55 + p.r.uniform(-0.041, 0.09))
        )
        p.rod("Oil", (u, v, 1.06), (u, v, 1.061 + j * 0.00005), r, 18)


def cloth(p, high):
    import numpy as np

    field = np.load(high / "Drape.npy")
    for _ in range(8):
        a = np.pad(field, ((1, 1), (1, 1), (0, 0)), mode="edge")
        field = 0.36 * field + 0.16 * (a[1:-1, :-2] + a[1:-1, 2:] + a[:-2, 1:-1] + a[2:, 1:-1])
    # Keep the settled folds. Gather the back edge and pull creases toward
    # the hanging load. Ease the cloth over the full width of the rounded lip.
    x, y, z = field.transpose(2, 0, 1)
    back = np.clip((y - 0.375) / 0.24, 0, 1)
    y += back * (0.022 * np.sin(x * 37) + 0.008 * np.sin(71 * x))
    z += back * 0.007 * (1 + np.cos(92 * x + 15 * y)) ** 1.4
    z += np.clip((y - 0.345) * 24, 0, 1) * 0.004 * (1 + np.sin(165 * x + 28 * y))
    y -= np.clip((1.05 - z) * 14, 0, 1) * 0.006 * (1 + np.cos(87 * x - 4 * z))
    stride = (1, 2, 3, 1)[p.lod]
    field = field[::stride, ::stride].copy()
    y, z = field[:, :, 1], field[:, :, 2]
    # Radial clearance about the centre of the bullnose. Larger triangles
    # in distant levels need an extra margin across the corner.
    gap = (0.008, 0.010, 0.015, 0.008)[p.lod]
    u, v = np.maximum(0.345 - y, 0), np.maximum(z - 1.050, 0)
    radius = np.hypot(u, v)
    shift = np.maximum(0.011 + gap - radius, 0) / np.maximum(radius, 1e-8)
    y -= u * shift
    z += v * shift
    z[radius < 1e-8] = 1.06 + gap
    # Give the draped weave thickness along its local normal, including the edge fold.
    norm = np.cross(np.gradient(field, axis=1), np.gradient(field, axis=0))
    norm /= np.linalg.norm(norm, axis=2, keepdims=True)
    top, bottom = field + norm * 0.0011, field - norm * 0.0011
    m, n = field.shape[:2]
    base = len(p.v)
    # Unroll from the hem using measured edge lengths instead of switching
    # mapping planes half way over the table.
    a = np.linalg.norm(np.diff(field, axis=0), axis=2).mean(axis=1)
    b = np.linalg.norm(np.diff(field, axis=1), axis=2).mean(axis=0)
    u, v = np.meshgrid(np.r_[0, b.cumsum()], np.r_[0, a.cumsum()])
    uv = np.stack((u + 0.108, v + 0.025), axis=2).reshape(-1, 2)
    for layer in (top, bottom):
        for i, coord in enumerate(uv):
            p.coords[len(p.v) + i] = coord
        p.v.extend(layer.reshape(-1, 3))

    def face(indices, material="Rag"):
        p.f.append(tuple(base + k for k in indices))
        p.m.append(material)

    for j in range(m - 1):
        for i in range(n - 1):
            k = j * n + i
            quad = (k, k + 1, k + n + 1, k + n)
            face(quad)
            face([h + m * n for h in quad[::-1]])
    border = [
        *range(n),
        *range(2 * n - 1, m * n, n),
        *range(m * n - 2, (m - 1) * n - 1, -1),
        *range((m - 2) * n, 0, -n),
    ]
    for i, k in enumerate(border):
        j = border[i - 1]
        face((j, k, k + n * m, j + n * m), "Hem")
    for edge in (field[:, 0], field[:, -1], field[0], field[-1]):
        p.pipe("Hem", edge, 0.00155, 8)
    if p.lod in (0, -1):
        for edge in (top[:, 1], top[:, -2], top[1], top[-2]):
            for a, b in itertools.pairwise(edge):
                p.rod("Thread", a * 0.9 + b * 0.1, a * 0.22 + b * 0.78, 0.00053, 6)


def markings(p):
    """Raised stencilled armoury number on the replacement drawer rail."""

    def stamp(code, x, y, z, unit):
        for j, num in enumerate(code):
            for segment in {"P": "abefg", "R": "abefg", "0": "abcdef", "4": "bcfg"}[num]:
                u, v, h = {
                    "a": (0, 1, 1),
                    "b": (0.5, 0.5, 0),
                    "c": (0.5, -0.5, 0),
                    "d": (0, -1, 1),
                    "e": (-0.5, -0.5, 0),
                    "f": (-0.5, 0.5, 0),
                    "g": (0, 0, 1),
                }[segment]
                p.box(
                    "Ivory",
                    (x + (j * 1.52 + u) * unit, y, z + v * unit),
                    ((0.86 if h else 0.21) * unit, 0.0018, (0.21 if h else 0.86) * unit),
                    0.0004,
                )
            if num == "R":
                p.rod(
                    "Ivory",
                    (x + j * 1.52 * unit, y, z),
                    (x + (j * 1.52 + 0.5) * unit, y, z - unit),
                    unit * 0.1,
                    6,
                )

    stamp("PR04", -1.355, 0.428, 0.852, 0.039)
    stamp("04", -2.484, 1.158, 2.833, 0.042)
    for x in (-2.15, -0.624):
        for i in range(8):
            a = x + i * 0.055
            p.sweep(
                "Brass",
                [
                    [(a, y, 0.81), (a + 0.024, y, 0.81), (a + 0.062, y, 0.89), (a + 0.038, y, 0.89)]
                    for y in (0.427, 0.43)
                ],
            )
    # Spring clips on the service-light rail.
    for x in (-2.215, -0.355):
        p.box("Brass", (x, 0.672, 2.29), (0.046, 0.018, 0.114))
        p.bolt(x, 0.663, 2.295, 0.012)
