"""Form a fluted stem along a spine. Units match the catalogue before scaling."""


def wood_shape(key, l, dense=False):
    s = Shape(l)
    steps = lambda values: values[0 if dense else l + 1]

    def sweep(center, radius, n, m, flutes=7, twist=0.46, base=0, rough=1):
        rings = []
        previous = None
        for t in grid(m):
            c = center(t)
            z = (center(min(1, t + 0.001)) - center(max(0, t - 0.001))).normalized()
            if previous is None:
                previous = z.orthogonal().normalized()
            y = z.cross(previous).normalized()
            x = y.cross(z)
            previous = x
            row = []
            for u in grid(n):
                a = tau * u
                phase = a + twist * t + 0.057 * sin(t * 9 + 2 * a)
                ridge = (0.5 + 0.5 * cos(flutes * phase)) ** 3
                r = radius(t) * (
                    1
                    + rough
                    * (
                        0.127 * ridge
                        - 0.048
                        + 0.057 * cos(3 * a + 5 * t)
                        + 0.029 * sin(15 * a - 8 * t)
                    )
                )
                r *= 1 + base * (1 - t) ** 5 * (0.67 + 0.37 * sin(5 * a))
                p = c + (x * cos(a) + y * sin(a)) * r
                p += z * (0.054 * r * sin(4 * phase) * sin(pi * t))
                row.append(s.point(p, 0, u, t))
            rings.append(row)
        s.strip(rings)
        s.faces.extend([tuple(reversed(rings[0][:-1])), tuple(rings[-1][:-1])])

    def tendril(path, width):
        ts = grid(steps([15, 8, 4, 3, 2]))
        s.tube(
            [path(t) for t in ts],
            [width * (1.07 - 0.98 * t) for t in ts],
            steps([7, 5, 4, 3, 3]),
            bark=True,
        )

    def heel(c, w, reach, count):
        for i in range(count):
            d = ray(i * tau / count + 0.18 * sin(5 * i))
            end = c + d * reach * (0.72 + 0.24 * cos(i * 3.86))
            end.z = -0.018

            def path(t):
                return (
                    c.lerp(end, t)
                    + Z * (w * 0.41 * sin(t * pi))
                    + d.cross(Z) * w * 0.29 * sin(5 * t)
                )

            tendril(path, w)
            if dense or (l == 0 and i % 2 == 0):
                p = path(0.52)
                tip = end + d.cross(Z) * w * 1.35
                tendril(lambda t: p.lerp(tip, t) + Z * w * 0.28 * sin(pi * t), w * 0.38)

    if key in ("Wulst", "Glatt", "Ast"):
        branch = key == "Ast"
        center = lambda t: (
            Z * t
            + ray(0.4 if branch else 0) * sin(pi * t) * (0.063 if branch else 0.038)
        )
        radius = lambda t: 0.179 - 0.062 * t if branch else 0.16 * (1.12 - 0.25 * t)
        sweep(
            center,
            radius,
            steps([23, 10, 6, 4, 3] if branch else [64, 32, 14, 7, 4]),
            steps([16, 5, 3, 2, 1] if branch else [48, 21, 10, 4, 2]),
            base=0.11 if branch else 0.18,
        )
        if not branch:
            s.hulls.append((V(), Z, 0.164))
            # Ragged lips curl away from the stem, with the ends buried.
            for j in range(steps([13, 7, 3, 0, 0])):
                a = 2.4 * j
                start = 0.017 + 0.41 * (0.5 + 0.5 * sin(j * 6.89))

                def ridge(t):
                    h = start + 0.53 * t
                    return center(h) + ray(a + 0.26 * sin(h * 5 + j)) * radius(h) * (
                        0.82 + 0.22 * sin(pi * t)
                    )

                tendril(ridge, 0.026)
            if key == "Wulst" and l < 2:
                for k in (0.03, 0.52):
                    rows = []
                    for t in grid(steps([10, 6, 3, 2, 2])):
                        row = []
                        for u in grid(steps([54, 32, 15, 7, 4])):
                            a = tau * u
                            h = (
                                k
                                + 0.124 * (t - 0.5)
                                + 0.026 * sin(3 * a + k * 13)
                                + 0.018 * sin(7 * a + t)
                            )
                            r = radius(h) * (
                                0.91 + (0.21 + 0.092 * sin(5 * a)) * sin(pi * t) ** 0.63
                            )
                            row.append(s.point(center(h) + ray(a) * r, 0, u, t))
                        rows.append(row)
                    s.strip(rows)
    elif key in ("Stelze", "Brett"):
        foot = key == "Brett"

        def center(t):
            if foot:
                return V((0.19 * t, 0.009 * sin(t * pi), 0.19 - 0.205 * t))
            return V(
                (
                    0.151 * (1 - (1 - t) ** 1.72),
                    0.012 * sin(t * pi),
                    0.183 - 0.199 * t**1.72,
                )
            )

        radius = lambda t: 0.051 - 0.038 * t if foot else 0.03 - 0.019 * t
        sweep(
            center,
            radius,
            steps([32, 15, 8, 5, 3]),
            steps([29, 12, 6, 3, 2]),
            twist=0.93,
        )
        # High buttress curves down onto the arch and broadens at the soil.
        if l < 3:

            def crest(t):
                return center(t) + Z * 0.059 * (1 - t) ** 2

            start = len(s.points)
            sweep(
                crest,
                lambda t: 0.032 * (1 - t) + 0.006,
                steps([24, 11, 6, 4, 3]),
                steps([26, 10, 5, 3, 2]),
            )
            for i in range(start, len(s.points)):
                p = s.points[i]
                t = min(1, max(0, (s.uv[i][1] - 0.5125) / 0.475))
                p.z += (p.z - crest(t).z) * 1.1 * (1 - t)
            heel(center(0.77), 0.012, 0.086, steps([8, 4, 2, 1, 0]))
        if not l:
            for a, b in [(0, 0.36), (0.36, 0.68), (0.68, 1)]:
                s.hulls.append((center(a), center(b), radius(a)))
    else:
        special_wood(key, l, steps, sweep, tendril, heel, s)
    return s


def special_wood(key, l, steps, sweep, tendril, heel, s):
    if key == "Bogen":

        def arc(t):
            return V((0.52 * cos(pi * t), 0.036 * sin(t * tau), sin(pi * t) - 0.02))

        def width(t):
            return 0.084 - 0.041 * sin(pi * t) + 0.042 * abs(cos(pi * t)) ** 22

        sweep(
            arc, width, steps([48, 24, 12, 6, 3]), steps([72, 36, 16, 9, 5]), twist=1.89
        )
        for t in (0.057, 0.943):
            heel(arc(t), 0.056, 0.263, steps([10, 5, 3, 2, 1]))
        if not l:
            for t in range(8):
                s.hulls.append((arc(t / 8), arc((t + 1) / 8), width((t + 0.5) / 8)))
    elif key == "Knolle":

        def core(t):
            return Z * (t - 0.11) + ray(3 * t) * 0.041 * sin(pi * t)

        def width(t):
            return 0.17 + 0.38 * sin(pi * t**0.71) ** 0.64

        sweep(
            core,
            width,
            steps([96, 52, 24, 12, 6]),
            steps([54, 26, 12, 6, 3]),
            flutes=11,
            twist=0.36,
            rough=1.52,
        )
        for i in range(steps([18, 11, 6, 0, 0])):

            def rib(t):
                return core(t) + ray(
                    i * 2.4 - 0.36 * t + 0.067 * sin(8 * t + i)
                ) * width(t) * (0.81 + 0.2 * sin(pi * t) ** 0.61)

            tendril(rib, 0.072)
        s.hulls.append((Z * 0.1, Z * 0.76, 0.45))
    elif key in ("Ranke", "Schlinge"):

        def loop(t):
            return V(
                (
                    0.35 * cos(t * tau),
                    0.077 * sin(t * tau * 2),
                    0.49 + 0.44 * sin(t * tau),
                )
            )

        line = coil if key == "Ranke" else loop

        def size(t):
            return (
                0.084 * (1 - 0.71 * t)
                if key == "Ranke"
                else 0.032 * (1 + 0.22 * sin(t * 19))
            )

        sweep(
            line,
            size,
            steps([33, 15, 8, 5, 3]),
            steps([68, 36, 16, 9, 6]),
            flutes=5,
            twist=4.4,
        )
        if key == "Ranke":
            heel(coil(0.083), 0.03, 0.183, steps([6, 3, 2, 0, 0]))
            for i in range(6):
                s.hulls.append((coil(i / 6), coil((i + 1) / 6), size(i / 6)))
    elif key == "Rohr":
        # A continuous profile rolls inside the flared mouth.
        profile = [
            (0, 0.082),
            (0.14, 0.076),
            (0.36, 0.071),
            (0.57, 0.091),
            (0.78, 0.096),
            (0.89, 0.104),
            (0.957, 0.136),
            (0.986, 0.139),
            (1, 0.129),
            (1, 0.108),
            (0.974, 0.093),
            (0.875, 0.078),
            (0.49, 0.048),
        ]
        rows = []
        for i in (
            range(13)
            if l < 2
            else [0, 2, 4, 6, 8, 9, 11, 12]
            if l == 2
            else [0, 4, 8, 11]
        ):
            t, r = profile[i]
            row = []
            for u in grid(steps([64, 31, 15, 8, 5])):
                a = tau * u
                p = V(
                    (0.098 * t * t, 0.026 * sin(4 * t), t + 0.024 * cos(3 * a) * t**4)
                )
                p += (
                    ray(a)
                    * r
                    * (1 + 0.097 * sin(7 * a + t * 3) + 0.034 * sin(3 * a + t * 8))
                )
                row.append(s.point(p, 0, u, t))
            rows.append(row)
        s.strip(rows)
        s.faces.append(tuple(rows[-1][:-1]))
        for i in range(steps([9, 4, 0, 0, 0])):

            def rib(t):
                return V((0.098 * t * t, 0.026 * sin(4 * t), t)) + ray(
                    i * 2.4 - 0.41 * t
                ) * (0.069 + 0.033 * t)

            tendril(rib, 0.014)
        s.hulls.append((V(), V((0.08, 0, 0.93)), 0.081))
    else:
        raise ValueError(key)
