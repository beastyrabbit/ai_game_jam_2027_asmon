"""Interchangeable stilt roots and optional brackets. Local coordinates in metres."""

ROOTS = ("Bogen", "Flut", "Geflecht")


def root_fan(kind, level):
    s = Shape(level)
    rng = Random(572 + kind)
    r = rng.uniform
    # Angle, reach, height on the fork, girth. Keep the centre open.
    families = [
        [
            (-0.29, 5.4, 5.3, 0.57),
            (0.54, 4.4, 4, 0.43),
            (1.2, 3.5, 3.4, 0.33),
            (2.59, 4.9, 4.2, 0.52),
            (3.36, 5.35, 5.23, 0.57),
            (4.03, 3.85, 3.7, 0.35),
            (-1.06, 3.48, 3.74, 0.34),
        ],
        [
            (-0.12, 6, 4, 0.49),
            (0.39, 5.75, 4.7, 0.43),
            (1.15, 3.73, 3.3, 0.32),
            (2.74, 4.24, 4.5, 0.57),
            (3.55, 4.7, 3.9, 0.45),
            (3.92, 5.7, 4.72, 0.37),
            (-0.8, 5.58, 4.1, 0.42),
        ],
        [
            (-0.52, 4.45, 5.2, 0.41),
            (0.2, 4.8, 4.08, 0.41),
            (0.93, 3.9, 3.82, 0.38),
            (2.2, 3.48, 3.9, 0.31),
            (2.79, 4.4, 4.9, 0.46),
            (3.43, 4.18, 5.6, 0.48),
            (3.97, 4.25, 4.13, 0.37),
            (4.25, 3.4, 3.36, 0.26),
            (-0.99, 3.9, 4.19, 0.33),
        ],
    ]

    def limb(points, radii, order):
        if order > (2, 1, 1, 0)[level]:
            return
        steps = (5, 3, 1, 1)[level]
        path = []
        widths = []
        for i in range(len(points) - 1):
            a, b, c, d = (
                points[max(0, i - 1)],
                points[i],
                points[i + 1],
                points[min(i + 2, len(points) - 1)],
            )
            for j in range(steps):
                t = j / steps
                path.append(
                    b
                    + 0.5
                    * t
                    * (
                        (c - a)
                        + t
                        * ((2 * a - 5 * b + 4 * c - d) + t * (3 * b - a - 3 * c + d))
                    )
                )
                widths.append(radii[i] * (1 - t) + radii[i + 1] * t)
        path.append(points[-1])
        widths.append(radii[-1])
        if level == 3:
            path = path[::2] + [path[-1]]
            widths = widths[::2] + [widths[-1]]
        start = len(s.points)
        sides = max(3, (14, 8, 5, 3)[level] - order * 3)
        if level == 0:
            sides = (22, 11, 6)[order]
        s.tube(path, widths, sides, bark=True)
        for i, p in enumerate(s.points[start:]):
            row, col = divmod(i, sides + 1)
            u = tau * col / sides
            t = row / (len(path) - 1)
            radial = p - path[row]
            p += radial * (
                0.105 * sin(4 * u + 2 * t + j)
                + 0.056 * cos(7 * u - 4 * t)
                + 0.038 * sin(11 * u + 7 * t + j)
            )
            if order == 0:
                p += radial * (
                    0.08 * sin(9 * u + 3 * t + j)
                    + 0.055 * cos(6 * u - 5 * t + j)
                    + 0.038 * sin(7 * u + 15 * t)
                )
            if order == 0 and t < 0.34:
                p.z += max(0, radial.z) * (0.34 - t) * 2.1
        if order == 0:
            for i in (0, 2, 3):
                s.hulls.append(
                    (points[i], points[2 if i == 0 else i + 1], radii[i] * 0.85)
                )

    for j, (a, length, z, w) in enumerate(families[kind]):
        sign = 1 if cos(a) > 0 else -1
        d = ray(a)
        side = Z.cross(d)
        top = V((sign * (0.83 + 0.58 * (z - 3.3)), 0.1, z))
        foot = d * length
        bow = r(-0.62, 0.62)

        def arc(t, h, b):
            p = top.lerp(foot, t) + side * b
            p.z = h
            return p

        path = [
            top,
            arc(0.23, z * (0.79 + 0.045 * sin(j * 4)), bow * 0.38),
            arc(
                (0.68, 0.46, 0.66)[kind] + 0.07 * sin(j * 3.7),
                z * ((0.51, 0.35, 0.47)[kind] + 0.074 * cos(j * 2.7)),
                bow,
            ),
            arc(0.91, (0.82, 0.33, 0.79)[kind] * (1 + 0.31 * sin(j * 2.3)), bow * 0.52),
            foot - Z * 0.24,
            foot + d * 0.28 - Z * 1.07,
        ]
        limb(path, [w * k for k in (1.48, 1.05, 0.72, 0.48, 0.33, 0.1)], 0)
        for k in range((2, 2, 3)[kind]):
            i = 2 if k == 0 else 3
            b = (1 if k % 2 else -1) * r(0.49, 1.54)
            tip = foot + side * b + d * r(-0.64, 1.2)
            mid = path[i].lerp(tip, 0.42) + side * 0.11 * b - Z * r(0.025, 0.19)
            limb(
                [path[i], mid, tip - Z * 0.15, tip + d * 0.33 - Z * 0.87],
                [w * q for q in (0.5, 0.38, 0.18, 0.04)],
                1,
            )
            for u in (-1, 1):
                q = tip + side * u * r(0.24, 0.55) + d * r(0.15, 0.55)
                limb(
                    [mid, mid.lerp(q, 0.46) - Z * 0.085, q - Z * 0.53],
                    [w * 0.21, w * 0.12, 0.012],
                    2,
                )
    return s


def bracket(level):
    s = Shape(level)
    sides = (96, 40, 18, 9)[level]
    segments = (32, 15, 8, 5)[level]
    rows = []
    for v in grid(segments):
        row = []
        bottom = v < 0.41
        r = min(1, v / 0.41 if bottom else (1 - v) / 0.53)
        for u in grid(sides):
            a = u * tau
            bend = (
                0.044 * sin(3 * a + 0.9)
                + 0.023 * sin(7 * a)
                + 0.014 * cos(13 * a + r)
                + 0.005 * sin(31 * a)
            )
            radius = r * (1 + bend * 1.95)
            z = 0.038 + 0.066 * r if bottom else 0.108 + 0.187 * (1 - r**1.3)
            z += r * (bend + 0.011 * sin(5 * a + 11 * r) + 0.006 * sin(23 * a + 3 * r))
            if bottom:
                z -= 0.014 * (0.5 + 0.5 * cos(32 * a + 0.3 * sin(7 * a))) ** 3 * r
            else:
                z += 0.011 * sin(44 * r + 0.52 * sin(7 * a)) * r
            if 0.41 <= v <= 0.47:
                radius += 0.016 * sin(pi * (v - 0.41) / 0.06)
            p = V((0.141 + 0.62 * radius * cos(a), 0.77 * radius * sin(a), z))
            row.append(s.point(p, 8, u, v))
            s.uv[-1] = (u, v)
        rows.append(row)
    for i, (lo, hi) in enumerate(zip(rows, rows[1:])):
        for j in range(sides):
            f = (lo[j], lo[j + 1], hi[j + 1], hi[j])
            s.faces.append(f[1:] if i == 0 else f[:3] if i == segments - 1 else f)
    return s
