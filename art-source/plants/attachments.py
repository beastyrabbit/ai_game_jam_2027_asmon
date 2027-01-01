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
        s.tube(path, widths, max(3, (14, 8, 5, 3)[level] - order * 3), bark=True)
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
            arc(0.27, z * 0.83, bow * 0.44),
            arc((0.76, 0.49, 0.82)[kind], z * (0.59, 0.38, 0.64)[kind], bow),
            arc(0.94, (0.91, 0.37, 1.25)[kind], bow * 0.56),
            foot - Z * 0.24,
            foot + d * 0.28 - Z * 1.07,
        ]
        limb(path, [w * k for k in (1.15, 1.04, 0.79, 0.53, 0.32, 0.11)], 0)
        for k in range((2, 2, 3)[kind]):
            i = 2 if k == 0 else 3
            b = (1 if k % 2 else -1) * r(0.49, 1.54)
            tip = foot + side * b + d * r(-0.64, 1.2)
            mid = path[i].lerp(tip, 0.53) + side * 0.23 * b + Z * r(0.02, 0.4)
            limb(
                [path[i], mid, tip - Z * 0.15, tip + d * 0.33 - Z * 0.87],
                [w * q for q in (0.5, 0.38, 0.18, 0.04)],
                1,
            )
            for u in (-1, 1):
                q = tip + side * u * r(0.24, 0.55) + d * r(0.15, 0.55)
                limb(
                    [mid, mid.lerp(q, 0.69) + Z * 0.09, q - Z * 0.53],
                    [w * 0.21, w * 0.12, 0.012],
                    2,
                )
    return s


def bracket(level):
    s = shelf_cap(level)
    # Anchor on the bark with the cap growing in local +X.
    s.points = [V((0.28 + p.x * 0.72, p.y * 0.84, p.z * 0.21)) for p in s.points]
    return s
