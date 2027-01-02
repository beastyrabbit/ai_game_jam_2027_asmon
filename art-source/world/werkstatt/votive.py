"""Memorial assembled from a retired bearing and two identity tags."""

from math import cos, sin, tau


def shrine(p):
    B = p.box
    x = 1.621
    for s in (-1, 1):
        a = x + 0.508 * s
        B("Steel", (a, 1.123, 0.51), (0.164, 0.338, 0.995), 0.014)
        B("Rim", (a, 1.072, 0.141), (0.251, 0.475, 0.271), 0.013)
        B("Brass", (a, 1.072, 0.268), (0.254, 0.477, 0.026))
        B("Paint", (a, 1.279, 1.665), (0.24, 0.223, 1.52), 0.021)
        for z in (0.35, 0.785, 1.296, 2.284):
            p.bolt(a, 0.95 if z < 1 else 1.16, z, 0.022)
        rows = []
        for i in range(19):
            u = i / 18
            off = 0.57 + 0.277 * u
            y = 1.257 - 0.031 * sin(u * 15)
            z = 0.392 + abs(u - 0.5) * 0.443
            rows.append(
                [
                    (x + s * off, y, z),
                    (x + s * off, y, 2.49),
                    (x + s * off, y + 0.009, 2.49),
                    (x + s * off, y + 0.009, z),
                ]
            )
        p.sweep("Banner", rows)
        a = x + 0.705 * s
        p.rod("Brass", (a - 0.159, 1.263, 2.49), (a + 0.159, 1.263, 2.49), 0.022)
        for j in (-1, 1):
            p.rod("Steel", (a + j * 0.117, 1.264, 2.49), (a + j * 0.117, 1.54, 2.49), 0.014)
    B("Jade", (x, 1.287, 1.708), (1.142, 0.232, 1.372), 0.06)
    B("Steel", (x, 1.056, 0.933), (1.584, 0.775, 0.162), 0.036)
    B("Brass", (x, 1.055, 1.011), (1.613, 0.797, 0.025))
    B("Black", (x, 1.055, 1.027), (1.549, 0.754, 0.015))
    for j in range(3):
        y = 0.796 + j * 0.219
        z = 1.041 + j * 0.084
        B("Steel", (x, y, z - 0.014 - j * 0.042), (1.476, 0.217, 0.032 + j * 0.084))
        B("Rim", (x, y - 0.101, z + 0.012), (1.476, 0.016, 0.034))
        for i in range(7):
            a = x - 0.609 + i * 0.20 + (0.029 if j == 1 else 0)
            p.ring("Brass", (a, y, z + 0.016), 0.081, 0.012, 0.037, "z", 44)
            candle(p, a, y, z + 0.001, i + 7 * j)
    z = 1.928
    p.rod("Black", (x, 1.072, z), (x, 1.222, z), 0.511, 64)
    for r, w, h, y, mat in [
        (0.555, 0.079, 0.161, 1.098, "Steel"),
        (0.513, 0.021, 0.063, 1.008, "Brass"),
        (0.443, 0.014, 0.078, 1.069, "Gold"),
        (0.407, 0.019, 0.066, 1.079, "Rim"),
    ]:
        p.ring(mat, (x, y, z), r, w, h, "y", 80)
    for i in range(24):
        t = tau * i / 24
        a, b = cos(t), sin(t)
        p.bolt(x + 0.536 * a, 1.016, z + 0.536 * b, 0.012)
        p.rod(
            "Brass",
            (x + 0.341 * a, 1.071, z + 0.341 * b),
            (x + 0.393 * a, 1.071, z + 0.393 * b),
            0.007,
        )
    for s in (-1, 1):
        a = x + 0.115 * s
        B("Brass", (a, 1.049, z), (0.209, 0.047, 0.476), 0.022)
        B("Ivory", (a, 1.018, z), (0.181, 0.019, 0.444), 0.008)
        p.rod("Black", (a, 0.998, z + 0.155), (a, 1.014, z + 0.155), 0.027)
        p.ring("Gold", (a, 1.001, z + 0.155), 0.034, 0.009, 0.014, "y")
        for j in range(3):
            B("Rim", (a, 1.004, z - 0.111 - j * 0.025), (0.101 - j * 0.017, 0.01, 0.008))
        if s > 0:
            pts = [
                (a + u, 0.997, z + v)
                for u, v in (
                    (-0.101, 0.032),
                    (-0.038, -0.014),
                    (-0.016, 0.005),
                    (0.029, -0.049),
                    (0.061, -0.028),
                    (0.101, -0.06),
                )
            ]
            p.pipe("Gold", pts, 0.013)
    for s in (-1, 1):
        for j in range(4):
            a = x + s * (0.618 + 0.145 * (j % 2))
            y = 1.113 - (j % 2) * 0.034
            b = 1.996 - (j // 2) * 0.366 + p.r.uniform(-0.041, 0.051)
            B("Steel", (a, (y + 1.53) / 2, b), (0.022, 1.53 - y, 0.022))
            note(p, a, y, b)


def note(p, x, y, z):
    angle = p.r.uniform(-0.245, 0.245)

    def pt(u, v, d=0):
        return (
            x + u * cos(angle) - v * sin(angle),
            y - 0.64 * v * v - d,
            z + u * sin(angle) + v * cos(angle),
        )

    rows = []
    for j in range(13):
        v = 0.028 - 0.023 * j
        rows.append(
            [pt(u, v, d) for u, d in [(-0.061, 0), (0.061, 0), (0.061, 0.002), (-0.061, 0.002)]]
        )
    p.sweep("Paper", rows)
    p.bolt(x, y - 0.002, z, 0.009)
    if p.lod < 2:
        for i in range(6):
            v = -0.048 - i * 0.027
            pts = [
                pt(-0.046 + j * 0.006, v + p.r.uniform(-0.004, 0.004), 0.003)
                for j in range(p.r.randrange(8, 17))
            ]
            p.pipe("Ink", pts, 0.0011, 6)
        p.rod("Red", pt(0.029, -0.209, 0.002), pt(0.029, -0.209, 0.005), 0.015)


def candle(p, x, y, z, i):
    h = p.r.uniform(0.046, 0.271)
    r = p.r.uniform(0.028, 0.046)
    n = p.count(44)
    rows = []
    for a, b, wave in [
        (r, 0, 0),
        (r, 0.83, 0),
        (r, 0.958, 0.91),
        (r * 0.99, 0.99, 1),
        (r * 0.94, 1, 1),
        (r * 0.77, 1, 1),
        (r * 0.58, 0.96, 0.5),
        (r * 0.22, 0.943, 0),
    ]:
        row = []
        for j in range(n):
            t = tau * j / n
            row.append(
                (
                    x + a * cos(t),
                    y + a * sin(t),
                    z + h * b + wave * 0.006 * (sin(t * 3 + i) + sin(5 * t) * 0.55),
                )
            )
        rows.append(row)
    p.sweep("Wax", rows)
    for j in range(6):
        t = p.r.uniform(0, tau)
        u, v = x + r * cos(t) * 0.953, y + r * sin(t) * 0.953
        end = h * p.r.uniform(0.09, 0.71)
        w = p.r.uniform(0.003, 0.008)
        rows = []
        for f, d in (
            (0.0, 0.22),
            (0.038, 1.05),
            (0.083, 0.78),
            (0.34, 0.49),
            (0.59, 0.61),
            (0.89, 1),
            (1, 0.44),
        ):
            b = end + (0.94 * h - end) * f
            rows.append((u + 0.002 * sin(t + f * 7), v + 0.001 * cos(f * 6), z + b))
        p.pipe("Wax", rows, [w * k for k in (0.19, 1.14, 0.86, 0.49, 0.61, 1.18, 0.52)], 10)
        w = p.r.uniform(0.011, 0.026)
        p.pipe(
            "Wax",
            [(u, v, z), (u, v, z + 0.004), (u, v, z + 0.007 + j * 0.001)],
            [w, w * 0.93, w * 0.48],
            14,
        )
    z += h * 0.943
    p.rod("Wick", (x, y, z), (x + 0.003, y, z + 0.022), 0.0025, 8)
    if i in (0, 5, 10, 14, 19):
        return
    p.pipe(
        "Fire",
        [
            (x + 0.002 + 0.004 * sin(i + f * 3) * f, y, z + 0.009 + f * (0.041 + 0.008 * cos(i)))
            for f in (0, 0.064, 0.148, 0.253, 0.423, 0.617, 0.842, 1)
        ],
        [0.0024, 0.0055, 0.0074, 0.0082, 0.0076, 0.0053, 0.0027, 0.00046],
        18,
    )
    p.light(f"Wick_{i:02}", (x, y, z + 0.038), (1, 0.32, 0.073), 0.32, 0.018)
