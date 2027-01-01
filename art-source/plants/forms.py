"""Small reusable shapes for the numbered wetland families."""


def extra(key, l):
    s = Shape(l)
    n = (9, 6, 4, 3)[l]
    ts = grid((6, 4, 3, 2)[l])
    if key in ("Bogen", "Ranke", "Schlinge", "Loch", "Haken"):
        for_arc = grid((16, 10, 7, 5)[l])
        if key == "Bogen":
            path = [
                V((0.52 * cos(pi * t), 0.036 * sin(t * tau), sin(pi * t) - 0.02))
                for t in for_arc
            ]
            radii = [0.084 - 0.041 * sin(t * pi) for t in for_arc]
            if l == 0:
                for i in range(0, 16, 2):
                    s.hulls.append((path[i], path[i + 2], radii[i]))
        elif key == "Ranke":
            path = [
                V((0.155 * cos(t * tau * 1.22), 0.155 * sin(t * tau * 1.22), t))
                for t in for_arc
            ]
            radii = [0.063 * (1 - 0.64 * t) for t in for_arc]
        elif key == "Haken":
            path = [V((t * t * 0.51, 0, 1.76 * t - 0.98 * t**4)) for t in for_arc]
            radii = [0.018 * (1 - 0.53 * t) for t in for_arc]
        else:
            path = [
                V(
                    (
                        0.35 * cos(t * tau),
                        0.077 * sin(t * tau * 2),
                        0.49 + 0.44 * sin(t * tau),
                    )
                )
                for t in for_arc
            ]
            radii = [
                (0.085 if key == "Loch" else 0.032) * (1 + 0.22 * sin(t * 19))
                for t in for_arc
            ]
        s.tube(
            path, radii, n, {"Bogen": 0, "Loch": 7, "Haken": 0}.get(key, 4), bark=True
        )
    elif key in ("Polster", "Blase", "Knospe", "Knolle", "Pilz", "Funke"):
        if key in ("Polster", "Knospe", "Funke"):
            n = (7, 5, 4, 3)[l]
            ts = grid((4, 3, 2, 2)[l])
        tile = dict(Polster=4, Blase=6, Knospe=1, Knolle=0, Pilz=8, Funke=2)[key]
        z = [V((0.04 * sin(t * 3), 0, t - 0.11)) for t in ts]
        radii = [0.04 + 0.53 * sin(pi * t) ** 0.68 for t in ts]
        if key == "Pilz":
            radii = [0.11 + 0.69 * sin(pi * t**0.48) ** 0.58 for t in ts]
        s.tube(
            z,
            radii,
            n,
            tile,
            [t * 0.6 for t in ts] if tile not in (0, 8) else None,
            bark=key != "Blase",
        )
        if key == "Knolle":
            s.hulls.append((Z * 0.1, Z * 0.76, 0.45))
    elif key == "Rohr":
        rows = []
        for t, r in [
            (0, 0.072),
            (0.73, 0.092),
            (0.98, 0.121),
            (1, 0.106),
            (0.98, 0.087),
            (0.62, 0.061),
        ]:
            rows.append(
                [
                    s.point(
                        V((0.081 * t * t, 0, t + 0.014 * cos(3 * u * tau)))
                        + ray(tau * u) * r,
                        4 if t >= 0.73 else 0,
                        u,
                        t,
                    )
                    for u in grid(n)
                ]
            )
        s.strip(rows)
        s.faces.append(tuple(rows[-1][:-1]))
    elif key == "Schuppe":

        def surface(t, u):
            w = 0.35 * sin(pi * t**1.25) ** 0.54
            return V(
                (
                    t,
                    u * w,
                    0.41 * sin(t * pi)
                    + 0.14 * t
                    + 0.139 * abs(u) * sin(t * pi)
                    + 0.061 * sin(13 * t + u * 5) * t,
                )
            )

        s.strip(
            [
                [
                    s.point(surface(t, 2 * u - 1), 4, u, t, t * t)
                    for u in reversed(grid((6, 4, 2, 2)[l]))
                ]
                for t in [0.005 + 0.99 * v for v in ts]
            ]
        )
    elif key == "Zweig":
        s.tube([V(), V((0.09, 0, 0.58)), Z], [0.15, 0.123, 0.082], n, 5)
    else:
        raise KeyError(key)
    return s


def compose(spec, put, branch, rng):
    """Frame, crown and ground components of the numbered reference sheet."""
    n = spec["number"]
    zero = V()

    def ring(count):
        for i in range(count):
            a = tau * i / count + rng.uniform(-0.085, 0.085)
            yield i, a, ray(a)

    def foot(p, size=1):
        for i, a, d in ring(5):
            put(spec["root"], p, a, (size * rng.uniform(0.85, 1.15), size, size))

    def pad(p, r, drop=0):
        put("Polster", p, 0, (r, r * 0.88, 0.31 * r))
        for i, a, d in ring(5):
            at = p + d * 0.37 * r + Z * r * rng.uniform(-0.05, 0.05)
            put("Polster", at, a, (0.6 * r, 0.48 * r, 0.24 * r))
            if drop:
                put("Bart", at, a, (1.32 * r, r, drop * rng.uniform(0.48, 1.12)))

    def spray(p, k, leaf, count, pitch):
        for i, a, d in ring(count):
            r = k * rng.uniform(0.84, 1.13)
            put(leaf, p, a, (r, r, r), pitch + 0.11 * sin(i * 3), 0.19 * sin(i * 5))

    if n in (2, 9):
        ratio = 0.48 if n == 2 else 1.55
        for sign in (-1, 1):
            foot(V((sign * 0.52 * ratio, 0, 0)), 0.85)
        put("Bogen", zero, 0, (ratio, 1, 0.91))
        if n == 2:
            for j in (-1, 1):
                put(
                    "Bogen",
                    V((0.042 * j, 0.024 * j, 0)),
                    j * 0.19,
                    (ratio * 1.14, 1.15, 0.84 + j * 0.044),
                )
                put("Bogen", V((0, 0.046 * j, 0)), j * 0.23, (ratio * 0.86, 0.68, 0.78))
            for i, a, d in ring(3):
                q = Z * (0.97 - 0.07 * i) + d * 0.22
                branch(Z * 0.79, q, 0.19, "Glatt")
                pad(q, 0.31, 0.39)
            for i in range(6):
                put(
                    "Pilz",
                    V(((-1) ** i * (0.287 - 0.014 * i), -0.025, 0.22 + 0.071 * i)),
                    0,
                    (0.12, 0.13, 0.057),
                )
        else:
            put("Bogen", zero, 0, (ratio * 0.87, 0.75, 0.66))
            for i in range(1, 10):
                a = pi * i / 10
                p = V((0.52 * ratio * cos(a), 0, 0.91 * sin(a)))
                q = V((0.45 * ratio * cos(a + 0.12 * (-1) ** i), 0, 0.66 * sin(a)))
                branch(q, p, 0.103)
                put("Polster", p, 0, (0.29, 0.29, 0.12))
    elif n == 3:
        foot(zero)
        for i, a, d in ring(5):
            put("Ranke", zero, a, (0.68, 0.74, rng.uniform(0.85, 1.05)))
        for i, a, d in ring(3):
            put("Ranke", zero, a, (1.18, 1.18, 0.88), 0.12)
        for i, a, d in ring(7):
            put(
                "Schuppe",
                Z * (0.34 + 0.09 * i) + d * 0.09,
                a,
                (0.28, 0.116, 0.42),
                0.63,
            )
    elif n in (7, 14):
        if n == 7:
            foot(zero)
        for i, a, d in ring(8 if n == 7 else 14):
            r = 0.34 if n == 7 else 0.96
            put(
                "Rohr",
                d * r * 0.22,
                a,
                (r, r, rng.uniform(0.59, 1.08)),
                rng.uniform(-0.08, 0.06) if n == 7 else rng.uniform(-0.56, -0.01),
            )
        if n == 7:
            for i in range(6):
                a = i * 2.7
                put("Faecher", Z * (0.25 + 0.124 * i), a, (0.77, 0.68, 0.41), 0.17)
    elif n == 10:
        foot(zero, 1.31)
        branch(Z * 0.16, Z * 0.39, 0.34, "Wulst")
        for i in range(3):
            a = (0.16, 2.95, 1.42)[i]
            d = ray(a)
            q = Z * (0.56 + 0.083 * i) + d * 0.19
            branch(Z * 0.35, q, 0.149, "Glatt")
            put("Segel", q, a, (0.74, 0.56, 0.45 + i * 0.101), -0.08)
    elif n == 15:
        foot(zero)
        for i, a, d in ring(16):
            p = d * rng.uniform(0.17, 0.61) + Z * rng.uniform(0.29, 0.83)
            branch(Z * 0.07, p, 0.13)
            k = rng.uniform(0.18, 0.34)
            put("Blase", p, a, (k, k, k * 1.35), -0.4)
    elif n == 18:
        foot(zero)

        def twig(p, a, k, level):
            q = p + V((sin(a), rng.uniform(-0.26, 0.26), cos(a))) * k
            branch(p, q, k * 0.76, "Zweig")
            if level:
                for sign in (-1, 1):
                    twig(q, a + sign * rng.uniform(0.43, 0.88), k * 0.714, level - 1)
            else:
                put("Knospe", q, 0, (0.078, 0.078, 0.093))

        for a in (-0.81, 0, 0.81):
            twig(Z * 0.094, a, 0.416, 3)
    elif n in (19, 16):
        for j in range(3):
            spray(
                Z * j * 0.053,
                1 - 0.21 * j,
                spec["leaf"],
                10 - j * 2,
                0.09 + j * 0.44 if n == 19 else 0.03 + j * 0.31,
            )
    elif n == 23:
        for i, a, d in ring(13):
            r = rng.uniform(0.31, 0.61)
            put("Moos", d * r * 0.66, a, (r, r, r * 0.98))
        for i, a, d in ring(16):
            p = d * rng.uniform(0.05, 0.46) + Z * rng.uniform(0.24, 0.57)
            branch(p * 0.38, p, 0.024)
            put("Funke", p, 0, (0.042, 0.042, 0.062))
    elif n in (24, 25):
        if n == 25:
            for i, a, d in ring(7):
                put(
                    "Stein",
                    d * rng.uniform(0.12, 0.47),
                    a,
                    (0.52, 0.36, rng.uniform(0.18, 0.43)),
                    0.11 * i - 0.33,
                )
            put("Stein", Z * 0.27, 0.2, (0.66, 0.47, 0.44))
        else:
            for i, a, d in ring(6):
                put(
                    "Loch",
                    d * 0.197,
                    a + pi / 2,
                    (0.56, 0.81, rng.uniform(0.44, 0.8)),
                    0.14 * i - 0.3,
                )
    elif n == 6:
        foot(zero, 1.34)
        put("Knolle", Z * 0.14, 0, (0.57, 0.53, 0.52))
        branch(Z * 0.47, Z * 0.97, 0.16, "Glatt")
        for i, a, d in ring(8):
            p = Z * (0.59 + 0.049 * i)
            q = p + d * 0.21 + Z * 0.058
            branch(p, q, 0.076)
            put("Schuppe", q, a, (0.26, 0.31, 0.32), 0.11)
    elif n == 12:
        put("Polster", zero, 0, (0.91, 0.91, 0.85))
        for i, a, d in ring(15):
            put(
                "Schlinge",
                d * 0.14,
                a,
                (1.12, 0.66, rng.uniform(0.77, 1.29)),
                rng.uniform(-0.54, 0.54),
                0.35 * sin(3 * i),
            )
    elif n == 13:
        spray(zero, 0.66, "Lanze", 7, 0.02)
        for i, a, d in ring(6):
            k = rng.uniform(0.54, 1.04)
            put("Haken", zero, a, (k, k, k))
            for j in range(5):
                put(
                    "Kelch",
                    d * 0.51 * k + Z * 0.78 * k,
                    j * tau / 5,
                    (0.29, 0.34, 0.41),
                    pi,
                )
    elif n == 17:
        foot(zero)
        branch(Z * 0.1, Z * 0.87, 0.48, "Glatt")
        for j in range(4):
            spray(Z * (0.29 + 0.17 * j), 0.71 - j * 0.116, "Schuppe", 9, -0.47)
    elif n == 20:
        foot(zero)
        for i, a, d in ring(6):
            p = d * 0.38 + Z * rng.uniform(0.28, 0.92)
            branch(Z * 0.09, p, 0.26, "Glatt")
            put("Pilz", p, a, (0.54, 0.52, 0.21), -0.06)
    elif n == 21:
        put("Kriecher", zero)
        for t in (0.16, 0.54, 0.88):
            p = V(
                (
                    t,
                    0.056 * sin(8 * t) + 0.024 * cos(13 * t),
                    0.055 + 0.065 * sin(pi * t) + 0.066 * sin(13 * t),
                )
            )
            q = p + V((0.046 * sin(t * 14), 0, 0.14 + 0.047 * sin(12 * t)))
            branch(p, q, 0.064)
            spray(q, 0.134, "Schuppe", 4, 0.36)
        put("UferRanke", V((0, -0.067, 0)), 0.19, (0.93, 0.7, 1))
    elif n == 22:
        for i, a, d in ring(13):
            put("Schuppe", zero, a, (1, 0.83, 0.14))
            put("Bart", d * 0.57, a, (0.4, 0.4, 0.57))
    elif n in (4, 5, 8):
        foot(zero)
        p = Z * 0.17
        for i in range(3):
            q = p + Z * 0.153 + V((0.13 * sin(3 * i + 0.71), 0, 0))
            branch(p, q, 0.36 - i * 0.051, "Glatt")
            if n == 8:
                h = q + V((0.44 + 0.076 * i, 0, 0.1))
                branch(q, h, 0.128)
                pad(h, 0.53, 0.4)
            p = q
        if n == 4:
            for sign in (-1, 1):
                q = p + V((sign * 0.34, 0, 0.26))
                branch(p, q, 0.205, "Glatt")
                put("Schlinge", q - Z * 0.08, 0, (0.61, 0.62, 0.44))
                pad(q + Z * 0.225, 0.37, 0.73)
                put("Harz", q + Z * 0.225, 0, (3, 3, 1.4))
        elif n == 5:
            for i, a, d in ring(6):
                q = p + d * (0.26 + 0.064 * sin(i)) + Z * rng.uniform(0.08, 0.27)
                branch(p, q, 0.142)
                pad(q, 0.39, 2.52)
    else:
        raise KeyError(n)
