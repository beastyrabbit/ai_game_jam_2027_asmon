"""Small shelf fungi, floating radial leaves and stone with open channels."""


def shelf_cap(l):
    s = Shape(l)

    def pos(t, a):
        r = (
            0.74
            * (0.06 + sin(pi * t**0.48) ** 0.58)
            * (1 + 0.078 * cos(5 * a) + 0.038 * sin(12 * a + t))
        )
        return ray(a) * r + Z * (t + 0.081 * sin(3 * a) + 0.036 * sin(9 * a))

    steps = grid((13, 7, 4, 3)[l])
    rows = [
        [s.point(pos(t, u * tau), 8, u, t) for u in grid((32, 14, 9, 6)[l])]
        for t in steps
    ]
    s.strip(rows)
    s.faces.extend((tuple(reversed(rows[0][:-1])), tuple(rows[-1][:-1])))
    if l < 2:
        for i in range((34, 14)[l]):
            a = i * tau / (34, 14)[l]
            ts = [0.018 + 0.187 * t for t in grid((5, 3)[l])]
            s.tube(
                [pos(t, a) - Z * 0.016 for t in ts],
                [0.012 + 0.011 * sin(14 * t) for t in ts],
                3,
                8,
            )
        s.tube(
            [pos(0.263, t * tau) for t in grid((48, 23)[l])],
            [0.026] * ((48, 23)[l] + 1),
            4,
            1,
        )
    return s


def raft(l):
    s = Shape(l)

    def point(t, u):
        w = 0.265 * t * (1 - 0.41 * t**10)
        return V(
            (
                t - 0.086 * u * u * t**6,
                u * w,
                0.052 * t + 0.057 * u * u * t + 0.018 * sin(9 * t + u * 3) * t,
            )
        )

    steps = grid((16, 8, 4, 2)[l])
    s.strip(
        [
            [
                s.point(point(t, 2 * u - 1), 4, u, t, 0.18 * t * t)
                for u in reversed(grid((8, 4, 2, 2)[l]))
            ]
            for t in [0.005 + 0.995 * t for t in steps]
        ]
    )
    s.tube(
        [point(t, 0) + Z * 0.007 for t in steps],
        [0.017 * (1.12 - t) for t in steps],
        (6, 4, 3, 3)[l],
        1,
        wind=[0.18 * t * t for t in steps],
    )
    if not l:
        for sign in (-1, 1):
            for i in range(5):
                ts = grid(5)
                vals = [0.084 + i * 0.155 + 0.17 * t for t in ts]
                s.tube(
                    [point(v, t * sign) + Z * 0.005 for t, v in zip(ts, vals)],
                    [0.006 * (1.17 - t) for t in ts],
                    3,
                    1,
                    wind=[0.18 * t * t for t in vals],
                )
    return s


def pumice(l):
    # Each cell shares its outer loop with its neighbours. Rounded lips
    # run into an uninterrupted tunnel from the front to the back.
    s = Shape(l)
    nx, nz = 3, 2
    corners = [(-1, -1), (1, -1), (1, 1), (-1, 1)]
    count = (5, 3, 2, 1)[l]

    def pos(x, z, y):
        u = x / nx - 0.5
        v = z / nz
        return V(
            (
                u * (1 - 0.22 * v * v) + 0.048 * sin(5 * v + u * 7) + 0.043 * y,
                y * (0.28 - 0.076 * v + 0.035 * sin(11 * u + v))
                + 0.017 * cos(5 * v + 4 * u),
                0.78 * v * (1 - 0.87 * u * u)
                + 0.054 * sin(x * 3 + z)
                + 0.042 * y
                - 0.035,
            )
        )

    def vertex(x, z, y):
        p = pos(x, z, y)
        return s.point(
            p, 7, 0.49 + 0.74 * p.x + 0.05 * y, 0.12 + 0.91 * p.z + 0.065 * y
        )

    for i in range(nx):
        for j in range(nz):
            size = (0.82, 0.54, 0.49, 0.79, 0.64, 0.41)[i + nx * j]
            rows = []
            for y, alpha in [
                (-0.72, 0),
                (-1, 0.63),
                (-0.86, 0.94),
                (-0.44, 1),
                (0.48, 1),
                (0.86, 0.94),
                (1, 0.63),
                (0.72, 0),
            ]:
                if l >= 2 and alpha in (0.63, 1):
                    continue
                row = []
                for k, (a, b) in enumerate(corners):
                    c, d = corners[(k + 1) % 4]
                    for m in range(count):
                        t = m / count
                        x = a + (c - a) * t
                        z = b + (d - b) * t
                        r = (
                            (x * x + z * z) ** -0.5
                            * size
                            * (0.84 + 0.16 * abs(y) + 0.048 * sin(5 * x + z * 4 + i))
                        )
                        q = 0.5 * (1 - alpha + alpha * r)
                        row.append(vertex(i + 0.5 + x * q, j + 0.5 + z * q, y))
                rows.append(row + row[:1])
            s.strip(rows)
            for k, outer in enumerate((j == 0, i == nx - 1, j == nz - 1, i == 0)):
                if outer:
                    s.strip(
                        [
                            row[k * count : (k + 1) * count + 1]
                            for row in (rows[-1], rows[0])
                        ]
                    )
    return s
