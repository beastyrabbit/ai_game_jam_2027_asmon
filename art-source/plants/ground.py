"""Small wetland components, in metres. Only the living tips carry wind."""


def ground_part(key, l):
    s = Shape(l)
    rng = Random(625)
    if key == "Welle":

        def pos(t, u):
            w = 0.346 * sin(pi * t**1.36) ** 0.53
            fringe = (0.03 * sin(t * 19 + u * 3) + 0.013 * sin(t * 28 + u)) * abs(
                u
            ) ** 3
            return V(
                (
                    t + 0.04 * u * t,
                    u * w * (1 + 0.046 * cos(t * 16)),
                    0.29 * t**3
                    - 0.17 * sin(t * pi)
                    + 0.172 * u * u * sin(t * pi)
                    + fringe * t,
                )
            )

        ts = [0.004 + 0.992 * t for t in grid((35, 14, 7, 3)[l])]
        s.strip(
            [
                [
                    s.point(pos(t, u * 2 - 1), 5, u, t, t * t)
                    for u in reversed(grid((8, 4, 2, 2)[l]))
                ]
                for t in ts
            ]
        )
        if l == 0:
            s.tube(
                [pos(t, 0) for t in ts],
                [0.012 * (1.09 - t) for t in ts],
                4,
                4,
                wind=[t * t for t in ts],
            )
            for sign in (-1, 1):
                for i in range(4):
                    steps = grid(4)
                    v = [0.29 + 0.116 * i + 0.186 * t for t in steps]
                    s.tube(
                        [pos(t, u * sign) for t, u in zip(v, steps)],
                        [0.005 * (1.06 - u) for u in steps],
                        3,
                        5,
                        wind=[t * t for t in v],
                    )
    elif key == "Stein":
        # Joint planes with a split edge and several thin ledges.
        rows = []
        rings = [
            (-0.11, 0.94),
            (0.22, 1),
            (0.29, 0.92),
            (0.34, 1),
            (0.69, 0.93),
            (0.76, 0.87),
            (0.81, 0.925),
            (0.94, 0.71),
            (1, 0.52),
        ]
        corners = [
            (-0.6, -0.19),
            (-0.39, -0.49),
            (0.06, -0.53),
            (0.13, -0.41),
            (0.2, -0.54),
            (0.49, -0.46),
            (0.65, -0.16),
            (0.51, 0.35),
            (0.22, 0.47),
            (-0.24, 0.5),
            (-0.51, 0.35),
        ]
        for z, r in (rings, rings[::2], rings[::4], rings[::8])[l]:
            row = []
            for x, y in corners[:: (1, 1, 2, 2)[l]]:
                q = V(
                    (
                        x * r + 0.21 * z - 0.116 * z * z + 0.053 * sin(z * 9 + y * 7),
                        y * r + 0.089 * z * cos(11 * x),
                        z + 0.32 * x - 0.19 * y + 0.052 * sin(x * 18 + y * 4),
                    )
                )
                row.append(s.point(q, 7, 0.5 + x * 0.66, 0.5 + 0.28 * y + 0.34 * z))
            if rows:
                s.faces.extend(
                    (a, b, c, d)
                    for (a, b), (d, c) in zip(
                        zip(rows[-1], rows[-1][1:] + rows[-1][:1]),
                        zip(row, row[1:] + row[:1]),
                    )
                )
            rows.append(row)
        s.faces.extend([tuple(reversed(rows[0])), tuple(rows[-1])])
    elif key in ("Moos", "Ried"):
        # Short curled leaves around a moss cushion, or a taller sedge clump.
        moss = key == "Moos"
        if moss:
            ts = grid((6, 4, 3, 2)[l])
            s.tube(
                [Z * (t * 0.43 - 0.082) for t in ts],
                [0.13 + 0.32 * sin(pi * (0.19 + 0.81 * t)) ** 0.45 for t in ts],
                (12, 9, 6, 4)[l],
                4,
                bark=True,
            )
        for i in range(((166, 42, 9, 0) if moss else (38, 18, 8, 4))[l]):
            a = i * 2.3999
            d = ray(a)
            b = d.cross(Z)
            r = rng.uniform(0.025, 0.418 if moss else 0.485)
            p = d * r + Z * (
                (0.31 - 1.03 * r * r + 0.021 * sin(13 * a)) if moss else -0.042
            )
            reach = rng.uniform(0.095, 0.24) if moss else rng.uniform(0.26, 0.64)
            h = rng.uniform(0.16, 0.342) if moss else rng.uniform(0.29, 0.92)
            w = rng.uniform(0.013, 0.032) if moss else rng.uniform(0.019, 0.045)
            rows = []
            for t in grid(((4, 3, 2, 1) if moss else (11, 6, 3, 1))[l]):
                mid = (
                    p
                    + d * (reach * t * t)
                    + Z * h * (1.4 * t - 0.54 * t**3)
                    + b * (0.036 * sin(t * pi + i))
                )
                rows.append(
                    [
                        s.point(
                            mid + b * w * u * (1.04 - t) + Z * 0.013 * abs(u),
                            4,
                            0.5 + 0.48 * u,
                            t,
                            t * t * (0.14 if moss else 0.82),
                        )
                        for u in ((1, 0, -1) if l == 0 else (1, -1))
                    ]
                )
            s.strip(rows)
    elif key in ("Kriecher", "UferRanke"):
        woody = key == "Kriecher"

        def curve(t):
            return V(
                (
                    t,
                    0.056 * sin(8 * t) + 0.024 * cos(13 * t),
                    0.055 + 0.065 * sin(pi * t) + 0.066 * sin(13 * t),
                )
            )

        ts = grid((19, 11, 6, 4)[l])
        s.tube(
            [curve(t) for t in ts],
            [(0.074 if woody else 0.023) * (1.12 - 0.72 * t) for t in ts],
            (9, 6, 4, 3)[l],
            0 if woody else 4,
            bark=True,
        )
        for i in range((9, 6, 4, 0)[l]):
            t = 0.055 + 0.102 * i
            p = curve(t)
            sign = (-1) ** i
            if woody:
                steps = grid((6, 4, 2)[l])
                s.tube(
                    [
                        p
                        + V(
                            (
                                0.18 * u + 0.039 * sin(u * 8),
                                sign * (0.16 * u + 0.032 * sin(5 * u)),
                                0.061 * sin(u * pi) - u * u * (p.z + 0.05),
                            )
                        )
                        for u in steps
                    ],
                    [0.036 * (1.05 - u) for u in steps],
                    (5, 4, 3)[l],
                    bark=True,
                )
            else:
                for k in (-1, 1):
                    s.strip(
                        [
                            [
                                s.point(
                                    p
                                    + V(
                                        (
                                            0.10 * u + 0.044 * v * sin(u * pi),
                                            k * 0.154 * u,
                                            0.11 * sin(u * pi * 0.79) + 0.029 * v * v,
                                        )
                                    ),
                                    4,
                                    (v + 1) * 0.5,
                                    u,
                                    u * 0.46,
                                )
                                for v in (1, 0, -1)
                            ]
                            for u in grid((6, 3, 2)[l])
                        ]
                    )
    else:
        raise KeyError(key)
    return s
