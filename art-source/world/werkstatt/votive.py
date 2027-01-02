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
    B("Smoke", (x, 1.287, 1.708), (1.142, 0.232, 1.372), 0.06)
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
    p.rod("Smoke", (x, 1.072, z), (x, 1.222, z), 0.511, 64)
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
        if s < 0:
            B("Ivory", (a, 1.018, z), (0.181, 0.019, 0.444), 0.008)
        else:
            # Two fitted ceramic fragments share the same break. Flush gold
            # occupies the gap rather than sitting on top of a complete tag.
            seam = [
                (-0.0905, 0.034),
                (-0.066, 0.018),
                (-0.053, 0.009),
                (-0.041, 0.013),
                (-0.035, 0.007),
                (-0.029, -0.006),
                (-0.017, 0.003),
                (-0.011, 0.001),
                (0.009, -0.023),
                (0.019, -0.026),
                (0.024, -0.042),
                (0.038, -0.049),
                (0.057, -0.034),
                (0.064, -0.037),
                (0.068, -0.046),
                (0.0905, -0.062),
            ]
            for part in (-1, 0, 1):
                rows = []
                for u, v in seam:
                    w = 0.0043 + 0.00118 * sin(u * 281)
                    lo, hi = [(-0.222, v - w), (v - w, v + w), (v + w, 0.222)][part + 1]
                    face = 1.0085 if part else 1.0078 - 0.00036 * sin(179 * u)
                    rows.append(
                        [
                            (a + u, face, z + lo),
                            (a + u, face, z + hi),
                            (a + u, 1.0275, z + hi),
                            (a + u, 1.0275, z + lo),
                        ]
                    )
                p.sweep("Gold" if not part else "Ivory", rows)
        p.rod("Black", (a, 0.998, z + 0.155), (a, 1.014, z + 0.155), 0.027)
        p.ring("Gold", (a, 1.001, z + 0.155), 0.034, 0.009, 0.014, "y")
        for j in range(3):
            B("Rim", (a, 1.004, z - 0.111 - j * 0.025), (0.101 - j * 0.017, 0.01, 0.008))
    for s in (-1, 1):
        for j in range(6):
            a = x + s * (0.608 + 0.136 * (j % 2) + p.r.uniform(-0.021, 0.021))
            y = 1.147 - 0.035 * (j % 2) - 0.018 * (j // 2)
            b = 2.14 - (j // 2) * 0.214 + p.r.uniform(-0.077, 0.052)
            B("Steel", (a, (y + 1.53) / 2, b), (0.013, 1.53 - y, 0.013))
            note(p, a, y, b, j + (6 if s == 1 else 0))


def note(p, x, y, z, number):
    """Fold the bottom corner back across a physical crease. Pin the sheets in pairs."""
    angle = p.r.uniform(-0.234, 0.23)
    half = p.r.uniform(0.042, 0.073)
    height = p.r.uniform(0.17, 0.26)
    fold = 0.034 if number in (1, 3, 6, 8, 11) else 0.002

    def pt(u, v, d=0):
        curl = 0.017 * (v / height) ** 2 + 0.006 * sin(39 * u + number) * abs(v / height)
        return (
            x + u * cos(angle) - v * sin(angle),
            y - curl - d,
            z + u * sin(angle) + v * cos(angle),
        )

    rows = []
    start = len(p.v)
    for i in range(13):
        v = 0.023 - (height + 0.023) * i / 12
        w = half - max(0, fold - (height + v))
        rows.append([pt(u, v, d) for u, d in [(-half, 0), (w, 0), (w, 0.0013), (-half, 0.0013)]])
        for k, offset in enumerate((-half, w, w, -half)):
            p.coords[start + 4 * i + k] = (
                (number % 4 + 0.5) / 4 + offset,
                1 - number // 4 / 3 - 0.045 + v,
            )
    # Ink belongs only on the outward face. Keep the edges and reverse blank.
    first = len(p.m)
    p.sweep("Paper", rows)
    for row in range(len(rows) - 1):
        p.m[first + 4 * row + 2] = "Manila" if number % 2 else "Slip"
    if fold > 0.01:
        p.sweep(
            "Paper",
            [
                [
                    pt(half - fold, -height, d),
                    pt(half, -height + fold, d),
                    pt(half - fold * 1.11, -height + fold * 0.94, d + 0.009),
                ]
                for d in (0.001, 0.002)
            ],
        )
    p.bolt(x, y - 0.002, z, 0.007)
    if p.lod < 2 and number % 3 != 1:
        p.rod("Red", pt(-0.012, -height + 0.031, 0.001), pt(-0.012, -height + 0.031, 0.005), 0.013)
        p.rod(
            "Gold",
            pt(-0.018, -height + 0.031, 0.005),
            pt(-0.006, -height + 0.031, 0.005),
            0.001,
            6,
        )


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
    start = len(p.m)
    p.sweep("Wax", rows)
    p.m[start + 2 * n : start + 5 * n] = ["WarmWax"] * (3 * n)
    p.m[start + 5 * n : start + 7 * n] = ["Pool"] * (2 * n)
    p.m[-1] = "Pool"
    # Fill the depressed crown with a horizontal surface and a meniscus.
    pool = z + h * 0.943
    p.pipe(
        "Pool",
        [(x, y, pool + d) for d in (-0.0015, 0.0006, 0.0011, 0.0013)],
        [r * 0.406, r * 0.507, r * 0.48, r * 0.43],
        44,
    )
    for j in range(p.r.randrange(2, 7)):
        t = p.r.uniform(0, tau)
        end = h * p.r.uniform(0.085, 0.812)
        w = p.r.uniform(0.0022, 0.0064)
        width = min(w, (0.94 * h - end) * 0.21)
        top = 0.94 * h
        nodes = []
        for k in range(6):
            a = -1.38 + k * 0.328
            nodes.append((end + width * (1 + sin(a)), width * cos(a)))
        for k in range(1, 8):
            f = k / 7
            nodes.append(
                (
                    end + width * 1.3 + (top - end - width * 1.3) * f,
                    width * (0.36 + 0.74 * (2 * f - 1) ** 2 + 0.13 * sin(f * 9 + i)),
                )
            )
        rows = []
        for b, size in nodes:
            theta = t + 0.057 * sin(b * 54 + i) + 0.021 * cos(b * 93 + j)
            distance = r - 0.24 * size
            rows.append((x + cos(theta) * distance, y + sin(theta) * distance, z + b))
        p.pipe("Wax", rows, [d for _, d in nodes], 12)
    # Cold wax flows into the cups and solidifies in uneven skirts.
    for j in range(2):
        height = p.r.uniform(0.003, 0.014)
        rows = []
        for k in range(p.count(32)):
            theta = tau * k / p.count(32)
            radius = r + (0.066 - r) * (
                0.6 + 0.2 * sin(3 * theta + i) + 0.12 * sin(7 * theta + j * 4)
            )
            high = height * (0.84 + 0.16 * cos(theta * 5 + i))
            rows.append(
                [
                    (x + a * cos(theta), y + a * sin(theta), z + b)
                    for a, b in (
                        (r * 0.84, 0),
                        (radius, 0),
                        (radius, 0.32 * high),
                        (radius - 0.002, 0.6 * high),
                        (r * 0.89, high),
                    )
                ]
            )
        p.sweep("OldWax" if not j else "Wax", rows, True)
    z += h * 0.943
    p.pipe(
        "Wick",
        [
            (x, y, z),
            (x - 0.0007, y - 0.002, z + 0.009),
            (x - 0.002, y - 0.005, z + 0.014),
            (x - 0.001, y - 0.006, z + 0.017),
        ],
        [0.0015, 0.00155, 0.00165, 0.0012],
        10,
    )
    if i in (0, 5, 10, 14, 19):
        return
    start = len(p.v)
    heights = (0, 0.06, 0.12, 0.19, 0.28, 0.39, 0.51, 0.63, 0.74, 0.85, 0.93, 0.986, 1)
    p.pipe(
        "Fire",
        [
            (
                x - 0.0008 + 0.004 * sin(i + f * 2.7) * f,
                y - 0.002,
                z + 0.005 + f * (0.044 + 0.006 * cos(i)),
            )
            for f in heights
        ],
        [
            0.001,
            0.0041,
            0.0062,
            0.0072,
            0.0075,
            0.0071,
            0.0062,
            0.0049,
            0.0036,
            0.0023,
            0.0013,
            0.00038,
            0.00019,
        ],
        18,
    )
    for k, f in enumerate(heights):
        for j in range(p.count(18)):
            p.heat[start + k * p.count(18) + j] = f
    p.light(f"Wick_{i:02}", (x, y, z + 0.029), (1, 0.32, 0.073), 0.32, 0.018)
