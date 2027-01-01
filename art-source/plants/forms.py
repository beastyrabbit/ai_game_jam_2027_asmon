"""Small reusable shapes for the numbered wetland families."""


def coil(t):
    return (
        ray(t * tau * 1.22)
        * (0.085 + 0.08 * (1 - t) ** 3 + 0.095 * t**6 + 0.047 * sin(t * 9) ** 2)
        + Z * t
    )


def extra(key, l):
    s = Shape(l)
    n = (9, 6, 4, 3)[l]
    ts = grid((6, 4, 3, 2)[l])
    if key in ("Bogen", "Ranke", "Schlinge", "Haken"):
        for_arc = grid(
            ((36, 15, 8, 5) if key in ("Ranke", "Schlinge") else (16, 10, 7, 5))[l]
        )
        if key == "Haken":
            for_arc = grid((32, 14, 7, 4)[l])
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
            path = [coil(t) for t in for_arc]
            radii = [0.084 * (1 - 0.71 * t) for t in for_arc]
            if not l:
                for k in range(3):
                    a = k * 2.094
                    s.tube(
                        [
                            p + ray(a + t * 16) * r * 0.91
                            for p, t, r in zip(path, for_arc, radii)
                        ],
                        [r * 0.19 for r in radii],
                        4,
                        4 if k else 0,
                        bark=True,
                    )
                for i in range(0, 36, 6):
                    s.hulls.append((path[i], path[i + 6], radii[i]))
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
            radii = [0.032 * (1 + 0.22 * sin(t * 19)) for t in for_arc]
        s.tube(path, radii, n, {"Bogen": 0, "Haken": 0}.get(key, 4), bark=True)
    elif key in ("Polster", "Blase", "Knospe", "Knolle", "Funke"):
        if key in ("Polster", "Knospe", "Funke"):
            n = (7, 5, 4, 3)[l]
            ts = grid((4, 3, 2, 2)[l])
        tile = dict(Polster=4, Blase=6, Knospe=1, Knolle=0, Funke=2)[key]
        z = [V((0.04 * sin(t * 3), 0, t - 0.11)) for t in ts]
        radii = [0.04 + 0.53 * sin(pi * t) ** 0.68 for t in ts]
        if key == "Blase":
            ts = grid((17, 9, 5, 3)[l])
            n = (22, 12, 7, 5)[l]
            z = [Z * (t - 0.055) + ray(t * 4) * 0.027 for t in ts]
            radii = [0.014 + 0.445 * sin(pi * t**1.42) ** 0.65 for t in ts]
        if key == "Knolle":
            n = (31, 16, 8, 4)[l]
            ts = grid((17, 8, 4, 3)[l])
            z = [Z * (t - 0.11) for t in ts]
            radii = [0.17 + 0.38 * sin(pi * t**0.71) ** 0.64 for t in ts]
        s.tube(
            z,
            radii,
            n,
            tile,
            [t * 0.6 for t in ts] if tile not in (0, 8) else None,
            bark=key not in ("Blase", "Knolle"),
        )
        if key == "Blase":
            s.wind = [
                (w, g, 0.21 * min(1, max(0, p.z + 0.22)), a)
                for p, (w, g, b, a) in zip(s.points, s.wind)
            ]
            for j in range((9, 4, 0, 0)[l]):
                vein = len(s.points)
                s.tube(
                    [
                        p + ray(j * tau / (9 if not l else 4) + t * 0.51) * r
                        for t, p, r in zip(ts, z, radii)
                    ],
                    [0.013 * (1 - 0.78 * t) for t in ts],
                    3,
                    6,
                    wind=[t * 0.6 for t in ts],
                )
                for k in range(vein, len(s.points)):
                    s.uv[k] = (0.333, 0.12 + 0.008 * sin(k * 0.5))
                    w, g, b, a = s.wind[k]
                    s.wind[k] = (w, g, 0.38, a)
        if key == "Knolle":
            s.hulls.append((Z * 0.1, Z * 0.76, 0.45))
    elif key == "Rohr":
        # Hollow fluted mouth, rolled rim and a recessed throat.
        rows = []
        for t, r in [
            (0, 0.072),
            (0.28, 0.071),
            (0.62, 0.094),
            (0.86, 0.098),
            (0.934, 0.126),
            (0.97, 0.138),
            (1, 0.127),
            (1, 0.101),
            (0.973, 0.094),
            (0.87, 0.079),
            (0.49, 0.048),
        ][:: (1, 1, 2, 2)[l]]:
            row = []
            for u in grid((21, 11, 7, 5)[l]):
                a = tau * u
                q = V(
                    (0.098 * t * t, 0.026 * sin(4 * t), t + 0.024 * cos(3 * a) * t**4)
                )
                q += ray(a) * r * (1 + 0.064 * sin(7 * a + t * 3))
                row.append(s.point(q, 4, u, 0.08 + 0.9 * t, t * 0.23))
            rows.append(row)
        s.strip(rows)
        s.faces.append(tuple(rows[-1][:-1]))
        if l == 0:
            for j in range(7):
                ts = grid(10)
                s.tube(
                    [
                        V((0.098 * t * t, 0.026 * sin(4 * t), t))
                        + ray(tau * j / 7) * (0.07 + 0.033 * t)
                        for t in ts
                    ],
                    [0.006 * (1.15 - t) for t in ts],
                    3,
                    4,
                    wind=[t * 0.23 for t in ts],
                )
    elif key == "Schuppe":
        ts = grid((17, 8, 4, 2)[l])

        def surface(t, u):
            w = 0.35 * sin(pi * t**1.25) ** 0.54
            return V(
                (
                    t,
                    u * w,
                    0.41 * sin(t * pi)
                    + 0.14 * t
                    + 0.139 * abs(u) * sin(t * pi)
                    + 0.028 * sin(13 * t + u * 5) * t,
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
        if not l:
            s.tube(
                [surface(t, 0) for t in ts],
                [0.016 * (1.09 - t) for t in ts],
                4,
                4,
                wind=[t * t for t in ts],
            )
            for i in range(3):
                for sign in (-1, 1):
                    steps = grid(4)
                    vs = [0.19 + i * 0.163 + t * 0.274 for t in steps]
                    s.tube(
                        [surface(v, t * sign) for v, t in zip(vs, steps)],
                        [0.007 * (1.07 - t) for t in steps],
                        3,
                        4,
                        wind=[t * t for t in vs],
                    )
    elif key == "Zweig":
        ts = grid((9, 5, 3, 2)[l])
        s.tube(
            [Z * t + V((0.098 * sin(pi * t), 0.021 * sin(t * tau), 0)) for t in ts],
            [0.161 - 0.079 * t + 0.032 * t**7 for t in ts],
            (12, 7, 4, 3)[l],
            5,
            bark=True,
        )
        if not l:
            for j in range(3):
                s.tube(
                    [
                        Z * t
                        + V((0.098 * sin(pi * t), 0.021 * sin(t * tau), 0))
                        + ray(j * 2.094 + t) * (0.152 - 0.077 * t)
                        for t in ts
                    ],
                    [0.014] * len(ts),
                    3,
                    5,
                )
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

    def spray(p, k, leaf, count, pitch):
        for i, a, d in ring(count):
            r = k * rng.uniform(0.84, 1.13)
            put(leaf, p, a, (r, r, r), pitch + 0.11 * sin(i * 3), 0.19 * sin(i * 5))

    if n == 3:
        foot(zero, 1.54)
        branch(Z * 0.18, Z * 0.83, 0.32, "Glatt")
        angles = []
        # Interleaved cambium and tapering ribbon leaves share the same spiral.
        for i, a, d in ring(5):
            angles.append(a)
            put("Ranke", zero, a, (0.82, 0.82, 1.02))
            put("Ranke", zero, a + 0.23, (0.63, 0.65, 0.91))
            q = Matrix.Rotation(a, 3, "Z") @ (coil(1) * V((0.82, 0.82, 1.02)))
            put("Schuppe", q, a + 2.1, (0.255, 0.153, 0.44), 0.18)
        for i, a, d in ring(8):
            t = 0.28 + 0.076 * i
            angle = angles[i % 5] + tau * 1.22 * t
            put(
                "Schuppe",
                Matrix.Rotation(angles[i % 5], 3, "Z")
                @ (coil(t) * V((0.82, 0.82, 1.02))),
                angle + 1.16,
                (0.34, 0.14, 0.53),
                0.5,
            )
    elif n == 4:
        foot(zero, 1.3)
        for i, a, d in ring(5):
            put("Stelze", zero, a, (1.39, 1, 1.32))
        p = Z * 0.18
        for i in range(3):
            q = V((0.098 * sin(i * 2 + 0.57), 0.048 * cos(i * 2), 0.34 + i * 0.124))
            branch(p, q, 0.38 - 0.063 * i, "Glatt")
            branch(p + V((0.033, -0.027, 0)), q + V((-0.041, -0.028, 0)), 0.154)
            p = q
        for sign in (-1, 1):
            joint = p + V((sign * 0.235, 0.034 * sign, 0.093))
            tip = joint + V((sign * 0.104, 0, 0.172 + 0.052 * sign))
            branch(p - Z * 0.04, joint, 0.215, "Glatt")
            branch(joint, tip, 0.176, "Glatt")
            # Open rib cages with suspended amber seed and trailing fronds.
            for j, a, d in ring(7):
                put("Schlinge", tip - Z * 0.016, a, (0.44, 0.36, 0.33), 0.17)
                at = tip + d * 0.148 + Z * 0.152
                put("Schleier", at, a, (0.27, 0.29, rng.uniform(0.16, 0.42)))
                put("Schuppe", at, a, (0.189, 0.17, 0.23), 0.75)
            put("Mantel", tip + Z * 0.238, sign, (0.42, 0.39, 0.45))
            put("Harz", tip + Z * 0.305, 0, (3.69, 3.69, 0.99))
    elif n in (7, 14):
        if n == 7:
            foot(zero)
        for i, a, d in ring(8 if n == 7 else 14):
            r = 0.34 if n == 7 else 0.74 + 0.16 * sin(13 * i)
            put(
                "Rohr",
                d * r * 0.22,
                a,
                (r, r, rng.uniform(0.43 if n == 14 else 0.59, 1.08)),
                rng.uniform(-0.08, 0.06) if n == 7 else rng.uniform(-0.56, -0.01),
            )
        if n == 7:
            branch(Z * 0.115, Z * 0.91, 0.416, "Glatt")
            for i in range(7):
                a = i * 2.7
                p = Z * (0.268 + 0.102 * i)
                q = p + ray(a) * 0.094 + Z * 0.051
                branch(p, q, 0.15)
                k = 0.8 - 0.057 * i
                for sign in (-1, 1):
                    put("Faecher", q, a + 0.41 * sign, (k, k * 0.71, 0.35), 0.12)
                edge = q + Matrix.Rotation(a + 0.41, 3, "Z") @ Matrix.Rotation(
                    -0.12, 3, "Y"
                ) @ (fan_point(0.72, 0) * V((k, k * 0.71, 0.35)))
                put("Bart", edge, a, (0.41, 0.44, 0.38))
        else:
            spray(zero, 0.57, "Lanze", 13, 0.08)
            for i, a, d in ring(9):
                put("Ried", d * 0.193, a, (0.43, 0.39, 0.61))
    elif n == 10:
        foot(zero, 1.31)
        bend = V((-0.04, 0, 0.383))
        branch(Z * 0.188, bend, 0.334, "Wulst")
        head = V((0.048, 0, 0.62))
        branch(bend, head, 0.241, "Glatt")
        for i, a in enumerate((0.17, 2.88, -1.98, 0.86)):
            d = ray(a)
            start = head.lerp(bend, 0.27 * i)
            q = start + d * (0.129 + 0.038 * i) + Z * 0.162
            branch(start, q, 0.126, "Glatt")
            k = (0.68, 0.53, 0.49, 0.39)[i]
            put("Segel", q, a, (k * 1.29, k * 1.18, k), -0.13 - 0.13 * i)
            for j in range(3):
                put("Schuppe", q, a + 0.88 * (j - 1), (0.104, 0.086, 0.117), 0.39)
            put("Bart", q, a, (0.56, 0.68, 0.39))
    elif n == 15:
        foot(zero)
        spray(Z * 0.065, 0.56, "Lanze", 11, -0.16)
        for i, a, d in ring(16):
            p = d * rng.uniform(0.17, 0.61) + Z * rng.uniform(0.18, 0.79)
            branch(Z * 0.128, p, 0.137, "Zweig")
            k = rng.uniform(0.129, 0.283)
            put("Blase", p, a, (k, k, k * 1.16), -0.27)
            for j in range(3):
                put("Schuppe", p, a + j * 2.094, (k * 0.36, k * 0.29, k * 0.51), 0.31)
    elif n == 18:
        foot(zero)

        def twig(p, a, k, level):
            q = p + V((sin(a), rng.uniform(-0.26, 0.26), cos(a))) * k
            branch(p, q, k * 0.91, "Zweig")
            if level:
                for sign in (-1, 1):
                    twig(
                        q,
                        a + sign * rng.uniform(0.43, 0.88),
                        k * rng.uniform(0.53, 0.81),
                        level - 1,
                    )
            else:
                put("Knospe", q, 0, (0.058, 0.058, 0.072))

        for a in (-0.96, -0.22, 0.62, 0.97):
            twig(Z * 0.094, a, rng.uniform(0.31, 0.44), 3)
    elif n == 16:
        for i, a, d in ring(23):
            k = rng.uniform(0.61, 1.22)
            put(
                "Feder",
                d * 0.043,
                a,
                (k, k * 0.71, k),
                -0.46 + 0.38 * (i % 3),
                rng.uniform(-0.27, 0.27),
            )
        spray(zero, 0.35, "Schuppe", 7, -0.09)
    elif n == 19:
        for j in range(3):
            spray(
                Z * j * 0.053,
                1 - 0.21 * j,
                spec["leaf"],
                10 - j * 2,
                0.09 + j * 0.44,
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
                    (
                        rng.uniform(0.4, 0.78),
                        rng.uniform(0.23, 0.44),
                        rng.uniform(0.15, 0.36),
                    ),
                    0.15 * i - 0.42,
                )
            put("Stein", Z * 0.115, 0.2, (0.83, 0.62, 0.39), -0.33)
        else:
            put("Loch", zero, 0.24, (1, 0.91, 1))
            for i in range(7):
                put(
                    "Stein",
                    V((rng.uniform(-0.52, 0.52), rng.uniform(-0.33, 0.25), 0)),
                    i,
                    (0.28, 0.25, rng.uniform(0.076, 0.19)),
                    rng.uniform(-0.43, 0.17),
                )
            for i in range(4):
                put(
                    "Moos",
                    V((rng.uniform(-0.48, 0.47), -0.21, 0.011)),
                    i,
                    (0.15, 0.135, 0.09),
                )
    elif n == 6:
        foot(zero, 1.39)
        put("Knolle", Z * 0.198, 0, (0.58, 0.53, 0.49))
        for j, a, d in ring(9):
            p = d * 0.247 + Z * 0.365
            branch(d * 0.115 + Z * 0.18, p, 0.143)
            branch(p, Z * 0.633 + d * 0.048, 0.104)
        branch(Z * 0.53, Z * 0.89, 0.218, "Glatt")
        for i, a, d in ring(7):
            p = Z * (0.602 + 0.041 * i)
            q = p + d * rng.uniform(0.15, 0.32) + Z * rng.uniform(0.058, 0.136)
            branch(p, q, 0.119)
            for j in range(4):
                put(
                    "Schuppe",
                    q,
                    a + (j - 1.5) * 0.58,
                    (0.217, 0.228, 0.234),
                    0.13 - 0.14 * j,
                )
        spray(Z * 0.89, 0.17, "Schuppe", 6, 0.61)
    elif n == 12:
        put("Polster", zero, 0, (0.94, 0.96, 0.78))
        for i, a, d in ring(9):
            put("Schlinge", d * 0.19, a, (0.82, 0.78, 0.56), -0.43, 0.26)
            put("Schuppe", d * 0.22 + Z * 0.143, a, (0.396, 0.262, 0.44), 0.6)
        for i, a, d in ring(13):
            p = d * 0.123 + Z * 0.048
            put(
                "Schlinge",
                p,
                a,
                (1.18, 0.92, rng.uniform(0.73, 1.23)),
                rng.uniform(-0.42, 0.39),
                0.37 * sin(3 * i),
            )
            put("Ranke", d * 0.155, a, (1.53, 1.27, 0.66 + 0.15 * sin(i)))
            put("Moos", d * 0.26, a, (0.45, 0.42, 0.49))
    elif n == 13:
        spray(zero, 0.68, "Lanze", 11, -0.04)
        for i, a, d in ring(6):
            k = rng.uniform(0.53, 1.13)
            put("Haken", zero, a, (k, k, k))
            p = d * 0.51 * k + Z * 0.78 * k
            for j in range(7):
                put("Kelch", p, j * tau / 7, (0.34, 0.34, 0.36), 0, pi)
            put("Harz", p, a, (1.47, 1.47, 1.58))
            for j in range(5):
                put(
                    "Funke",
                    p + ray(j * 1.257) * 0.038 - Z * 0.239,
                    a,
                    (0.016, 0.016, 0.026),
                )
    elif n == 17:
        foot(zero)
        branch(Z * 0.1, Z * 0.87, 0.48, "Glatt")
        for j in range(4):
            spray(
                Z * (0.34 + 0.167 * j),
                0.74 - j * 0.107,
                "Schuppe",
                8,
                -0.39 + j * 0.105,
            )
        spray(Z * 0.846, 0.278, "Schuppe", 6, 0.21)
    elif n == 20:
        foot(zero)
        for i, a, d in ring(7):
            h = (0.57, 0.79, 0.48, 0.68, 0.41, 0.35, 0.72)[i]
            p = d * rng.uniform(0.24, 0.51) + Z * h
            bend = p * 0.59 - Z * 0.071
            branch(Z * 0.077, bend, 0.256, "Glatt")
            branch(bend, p, 0.18, "Ast")
            k = rng.uniform(0.39, 0.64)
            put("Pilz", p, a, (k, k * 0.92, k * 0.39), rng.uniform(-0.18, 0.06))
            if i % 2:
                put("Pilz", bend, a, (0.31, 0.27, 0.15), -0.11)
        put("Pilz", Z * 0.81, 0.38, (0.71, 0.59, 0.22))
        branch(Z * 0.09, Z * 0.82, 0.42, "Glatt")
        spray(Z * 0.09, 0.36, "Schuppe", 12, 0.035)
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
        for i in range(13):
            a = tau * i / 13 + 0.014 * sin(13 * i)
            k = rng.uniform(0.89, 1.08)
            put("Tellerblatt", zero, a, (k, k, 0.85))
            if i % 3 != 1:
                put(
                    "Bart",
                    ray(a) * k * 0.64 + Z * 0.032,
                    a,
                    (0.37, 0.39, rng.uniform(0.38, 0.93)),
                )
        put("Moos", zero, 0, (0.37, 0.37, 0.11))
    else:
        raise KeyError(n)
