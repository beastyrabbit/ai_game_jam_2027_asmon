"""Six epiphytes in metres. +X grows away from the contact pad, +Z is up."""

names = [
    "Sonnenkieme",
    "Flutkelch",
    "Sporenlicht",
    "Sichelfarn",
    "Trichterstern",
    "Perlenbart",
]
X = V((1, 0, 0))
Y = V((0, 1, 0))


class Growth(Shape):
    def pigment(self, i, tile, u, v, w=0):
        self.uv[i] = (
            (tile % 3 + 0.035 + 0.93 * u) / 3,
            (tile // 3 + 0.035 + 0.93 * v) / 3,
        )
        self.wind[i] = (w, float(tile in (5, 6, 7)), float(tile == 4), 0)
        return i

    def dot(self, p, tile, u, v, w=0):
        return self.pigment(self.point(p, 0, 0, 0), tile, u, v, w)

    def pipe(self, path, r, tile, wind=0, n=None):
        n = n or (7, 5, 4, 3)[self.lod]
        start = len(self.points)
        self.tube(path, r, n)
        for j in range(len(path)):
            t = j / (len(path) - 1)
            for k in range(n + 1):
                self.pigment(start + j * (n + 1) + k, tile, k / n, t, wind * t * t)

    def pearl(self, p, r, tile, weight=0):
        small = max(r) < 0.008
        n = (5 if small else 9, 6, 4, 3)[self.lod]
        rows = []
        for t in grid((3 if small else 6, 4, 3, 2)[self.lod])[1:-1]:
            a = (t - 0.5) * pi
            rows.append(
                [
                    self.dot(
                        p
                        + V(
                            (
                                r[0] * cos(b * tau) * cos(a),
                                r[1] * sin(b * tau) * cos(a),
                                r[2] * sin(a),
                            )
                        ),
                        tile,
                        b,
                        t,
                        weight,
                    )
                    for b in grid(n)
                ]
            )
        self.strip(rows)
        bottom = self.dot(p - Z * r[2], tile, 0.5, 0, weight)
        top = self.dot(p + Z * r[2], tile, 0.5, 1, weight)
        for k in range(n):
            self.faces.append((bottom, rows[0][k + 1], rows[0][k]))
            self.faces.append((top, rows[-1][k], rows[-1][k + 1]))

    def sheet(self, f, tile, n, m, wind=0):
        self.strip(
            [
                [self.dot(f(t, b), tile, b, t, wind * t * t) for b in grid(m)]
                for t in grid(n)
            ]
        )


def sun(s, l):
    # A hollow vertical fan with struts on the inside, never a horizontal cap.
    origin = V((0.28, 0, 0.29))

    def ring(a, t):
        r = (
            0.29
            + 0.007 * sin(24 * a + 3 * t)
            + 0.004 * cos(47 * a - t)
            + 0.104 * cos(t)
            + 0.031 * sin(5 * a + 0.6)
            + 0.016 * sin(11 * a + 2 * t)
        )
        return origin + V(
            (
                0.078 * sin(t)
                + 0.012 * cos(17 * a + 3 * t)
                + 0.061 * sin(3 * a)
                + 0.17 * r * sin(a),
                r * 1.17 * cos(a),
                r * sin(a),
            )
        )

    n = (126, 48, 24, 12)[l]
    for j in range(2):
        s.sheet(lambda t, b: ring(b * tau, (t + j) * pi), j, n // 5 + 2, n)
    for i in range((41, 23, 11, 0)[l]):
        a = tau * i / (41, 23, 11, 1)[l] + 0.024 * sin(i * 7.3)
        ts = grid((8, 5, 3, 2)[l])
        pts = [ring(a + 0.113 * t, t * pi) + X * 0.003 for t in ts]
        s.pipe(
            pts,
            [0.0019 + (0.008 + 0.003 * sin(4 * i)) * sin(t * pi) ** 0.6 for t in ts],
            1,
            n=4,
        )
        if i % 3 == 0 and l < 2:
            s.pearl(pts[-2] + X * 0.012, (0.015, 0.014, 0.019), 4)
        if l == 0:
            b = ring(a + 0.09, pi * 0.82)
            for k in range(3):
                q = b + V(
                    (
                        0.03 + 0.046 * sin(i + 2 * k),
                        -0.04 * cos(a) + 0.008 * cos(i + k),
                        -0.04 * sin(a) + 0.009 * sin(i),
                    )
                )
                mid = (b + q) * 0.5 + X * 0.028
                s.pipe([b, mid, q], [0.0036, 0.0023, 0.0013], 1, n=3)
                if (i + k) % 3 == 0:
                    s.pearl(q, (0.004, 0.005, 0.006), 4)
    for i in range((9, 6, 3, 0)[l]):
        a = 3.59 + i * 0.29
        p = ring(a, 0)
        q = p + V((0.035, 0.029 * sin(i), -0.11 - 0.077 * cos(i * 4)))
        s.pipe([p, (p + q) * 0.5 + X * 0.028, q], [0.016, 0.008, 0.003], 0)
        if l < 2:
            s.pearl(q, (0.009, 0.009, 0.018), 4)
    s.pipe([-X * 0.09, X * 0.11, X * 0.24 + Z * 0.018], [0.126, 0.115, 0.084], 0)


def tide(s, l):
    for j, (tilt, z, y, r) in enumerate(
        [(0.66, 0.09, 0, 0.19), (0.95, 0.03, -0.21, 0.135), (0.4, -0.038, 0.218, 0.14)]
    ):
        p = V((0.21, y, z))
        s.pipe([-X * 0.06, p * 0.62 - Z * 0.042, p], [r * 0.52, r * 0.46, r * 0.44], 2)
        axis = V((cos(tilt), y, sin(tilt))).normalized()
        across = Z.cross(axis).normalized()
        up = axis.cross(across)

        def horn(t, b):
            a = tau * b + 0.53 * t
            radius = (
                r
                * (0.33 + 0.67 * t**1.66)
                * (
                    0.98
                    + 0.14 * sin(6 * a + t * 3)
                    + 0.038 * sin(17 * a)
                    + 0.018 * cos(26 * a + 5 * t)
                )
            )
            return (
                p
                + axis * (r * (1.55 * t + 0.2 * t**3 * sin(6 * a)))
                + (across * cos(a) + up * sin(a)) * radius
            )

        n = (76, 30, 12, 7)[l]
        s.sheet(horn, 3, (12, 7, 4, 2)[l], n)
        s.pipe(
            [p, p + axis * r * 0.81, p + axis * r * 1.29],
            [r * 0.27, r * 0.12, r * 0.044],
            2,
        )
        s.pearl(p + axis * r * 1.3, (r * 0.14,) * 3, 4)
        if l == 0:
            for i in range(23):
                a = tau * i / 23
                start = p + axis * r * 1.03
                q = (
                    start
                    + axis * r * (0.24 + 0.17 * cos(3 * a))
                    + (across * cos(a) + up * sin(a)) * r * (0.46 + 0.096 * sin(7 * a))
                )
                s.pipe(
                    [start, (start + q) * 0.5 - axis * 0.034, q],
                    [0.004, 0.002, 0.001],
                    2,
                    n=3,
                )
                s.pearl(q, (0.004, 0.005, 0.007), 4)
                pts = [horn(0.28 + t * 0.72, i / 23 + 0.067 * (1 - t)) for t in grid(9)]
                s.pipe(pts, [0.0022] * len(pts), 6, n=3)
        if l < 3:
            pts = [horn(1, t) for t in grid(n)]
            s.pipe(pts, [0.009] * len(pts), 3, n=4)
        if l < 2:
            for i in range(6):
                a = (i + 0.25) / 6
                pts = [horn(t, a + 0.075 * (1 - t)) for t in grid(7 - l * 3)]
                s.pipe(pts, [0.004] * len(pts), 3, n=4)
                s.pearl(pts[-1], (0.009,) * 3, 4)


def lantern(s, l):
    for i in range((7, 6, 5, 3)[l]):
        a = i * 2.39
        p = V((0.31 + 0.164 * cos(a), 0.28 * sin(a), 0.095 + 0.105 * sin(i * 3.7)))
        length = 0.185 + 0.154 * (0.5 + 0.5 * cos(i * 1.6))
        s.pipe([-X * 0.067, p * 0.53 + Z * 0.118, p], [0.043, 0.022, 0.015], 8)

        def shell(t, b):
            u = b * tau + 0.9 * t
            rad = (
                length
                * (0.02 + 0.26 * sin(t * pi) ** 0.69)
                * (0.97 + 0.14 * sin(7 * u + t))
            )
            return p + ray(u) * rad - Z * length * t + X * (0.064 * sin(t * pi))

        s.sheet(shell, 2, (13, 8, 5, 3)[l], (28, 16, 9, 5)[l])
        s.pearl(p - Z * length, (0.026, 0.026, 0.046), 4)
        if l < 3:
            for k in range((7, 5, 3)[l]):
                pts = [
                    shell(t, k / (7, 5, 3)[l])
                    + ray(t * 0.9 + tau * k / (7, 5, 3)[l]) * 0.008
                    for t in grid((9, 6, 4)[l])
                ]
                s.pipe(
                    pts,
                    [0.0027 + 0.0024 * sin(pi * t) for t in grid(len(pts) - 1)],
                    1,
                    n=5,
                )
                if not l:
                    for m in range(1, 8):
                        t = m / 9
                        bead = shell(t, (k + 0.32 + 0.12 * sin(m)) / 7)
                        s.pearl(
                            bead, (0.0026, 0.0026, 0.0048), 4 if (k + m) % 4 == 0 else 1
                        )
        if l < 2:
            pts = [
                p
                - Z * length
                + V(
                    (
                        0.045 * sin(t * 5),
                        0.03 * sin(t * 7 + a),
                        -t * (0.09 + 0.18 * length),
                    )
                )
                for t in grid(9)
            ]
            s.pipe(pts, [0.003] * len(pts), 4, n=3)


def fern(s, l):
    for i in range((8, 7, 5, 3)[l]):
        d = ray(1.47 * sin(i * 2.4))
        side = Z.cross(d)
        length = 0.52 + 0.29 * (0.5 + 0.5 * sin(i * 7.4))

        def spine(t):
            return d * length * t + Z * (
                0.47 * sin(2.4 * t) - (0.13 + 0.43 * cos(2 * i)) * t * t
            )

        ts = grid((17, 12, 8, 5)[l])
        s.pipe([spine(t) for t in ts], [0.012 * (1.05 - t) for t in ts], 5, 0.22)
        for k in range((19, 13, 9, 5)[l]):
            f = 0.14 + 0.84 * k / (19, 13, 9, 5)[l]
            a = side * (-1) ** k
            r = 0.026 + 0.16 * sin(pi * f) ** 0.7

            def vane(t, b):
                u = 2 * b - 1
                return (
                    spine(f)
                    + (
                        d * (0.66 * t + 0.24 * u * sin(pi * t))
                        + a * t
                        + Z * (0.41 * sin(t * pi) - 0.46 * t + 0.09 * abs(u))
                    )
                    * r
                )

            s.sheet(vane, 6 if i % 3 else 5, (6, 4, 3, 2)[l], (4, 2, 2, 1)[l], 0.21)


def star(s, l):
    for i in range((19, 15, 10, 6)[l]):
        a = 2.4 * i
        k = 0.25 + 0.42 * (1 - i / 21)
        d = V((0.81 + 0.38 * sin(a), cos(a), 0.36 + 1.06 * i / 21))
        b = d.cross(X).normalized()

        def blade(t, u):
            w = u * 2 - 1
            r = (0.04 + sin(pi * t**1.48) ** 0.73) * k
            return (
                d * (t * k)
                + b * w * 0.183 * r
                + X * (0.12 * abs(w) ** 1.5 * r + 0.09 * k * sin(t * pi))
                - Z * k * (0.88 - i / 25) * t**3
            )

        s.sheet(blade, 5 if i < 9 else 7, (13, 7, 4, 3)[l], (8, 4, 2, 2)[l], 0.23)
        if l == 0:
            pts = [blade(t, 0.5) + X * 0.002 for t in grid(12)]
            s.pipe(pts, [0.005] * len(pts), 6, 0.23, n=3)
    for i in range((5, 4, 3, 1)[l]):
        p = V((0.465 + 0.078 * sin(i * 2.4), 0.088 * cos(i * 2.4), 0.43 + 0.046 * i))
        s.pipe([V(), p * 0.70 + X * 0.065, p], [0.012, 0.009, 0.005], 7)
        s.pearl(p, (0.019, 0.021, 0.044), 4)


def beard(s, l):
    for j in range((11, 8, 6, 4)[l]):
        a = j * 2.4

        def rope(t):
            return V(
                (
                    0.48 * (1 - (1 - t) ** 4)
                    + 0.13 * sin(t * pi)
                    + 0.067 * sin(6 * t + a) * t,
                    0.32 * sin(a) * (1 - (1 - t) ** 3) + 0.078 * sin(a + t * 7) * t,
                    -t * (0.67 + 0.26 * cos(a)) + 0.085 * sin(t * tau),
                )
            )

        ts = grid((22, 15, 9, 5)[l])
        s.pipe([rope(t) for t in ts], [0.015 * (1 - 0.82 * t) for t in ts], 5, 0.4)
        for k in range((12, 8, 5, 2)[l]):
            t = (k + 1) / (12, 8, 5, 2)[l]
            p = rope(t)
            q = p + ray(2.4 * k + a) * 0.052 - Z * 0.073
            r = 0.019 + 0.012 * sin(a + k)
            s.pipe([p, q], [0.008, 0.005], 5, n=3)
            s.pearl(q, (r, r, r * 1.68), 6 if (k + j) % 5 else 4)


def build_organism(kind, l):
    s = Growth(l)
    s.pipe(
        [-X * 0.12, X * 0.016, X * 0.094], [0.087, 0.122, 0.039], 8, n=(12, 8, 6, 4)[l]
    )
    [sun, tide, lantern, fern, star, beard][kind](s, l)
    if kind in (3, 5):
        # Shared motion at the joints keeps pinnae and berries on their stalks.
        for i, p in enumerate(s.points):
            _, light, glow, _ = s.wind[i]
            w = (
                0.4 * min(1, max(0, -p.z - 0.07) / 0.83) ** 1.5
                if kind == 5
                else 0.22 * min(1, max(0, p.length - 0.17) / 0.64) ** 1.6
            )
            s.wind[i] = (w, light, glow, 0)
    return s
