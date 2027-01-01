"""Structural canopy, individual pendant leaves and four growth habits of 05."""


def fronds(l):
    s = Shape(l)
    rng = Random(64)
    for i in range((14, 9, 5, 3)[l]):
        a = i * 2.39996
        d = ray(a)
        b = Z.cross(d)
        length = rng.uniform(0.39, 1)
        radius = rng.uniform(0.046, 0.16)
        phase = rng.random() * tau

        def pos(t, u):
            center = (
                d * radius * (1 - (1 - t) ** 8)
                + b * (0.021 * sin(8 * t + phase) * t + 0.009 * sin(23 * t + phase) * t)
                + Z * (0.112 * sin(pi * t**0.74) * (1 - t) ** 5 - length * t**1.48)
            )
            width = (
                (0.006 + 0.012 * (1 - t) ** 3 + 0.004 * (i % 3))
                * (0.09 + sin(pi * t**0.63) ** 0.57)
                * (1 + 0.17 * sin(34 * t + phase))
            )
            return center + width * (
                b * (u * cos(2 * t + phase))
                + d * (u * sin(2 * t + phase) + 0.44 * u * u)
            )

        ts = grid((24, 10, 6, 3)[l])
        s.strip(
            [
                [
                    s.point(pos(t, u * 2 - 1), 4, u, t, t**1.6)
                    for u in grid((2, 2, 1, 1)[l])
                ]
                for t in ts
            ]
        )
        if l == 0 and i < 6:
            s.tube(
                [pos(t, 0) for t in ts],
                [0.003 * (1.1 - t) for t in ts],
                3,
                4,
                wind=[t**1.6 for t in ts],
            )
            for j in range(6):
                t = 0.185 + 0.122 * j
                p = pos(t, 0)
                s.strip(
                    [
                        [
                            s.point(
                                p
                                + (d * 0.031 + b * 0.024 * (-1) ** j) * k
                                + b * (u - 0.5) * 0.013 * (0.1 + sin(pi * k))
                                - Z * (0.049 * k * k),
                                4,
                                u,
                                k,
                                t**1.6,
                            )
                            for u in (0, 1)
                        ]
                        for k in grid(4)
                    ]
                )
    return s


def veil(spec, put, branch, rng):
    for i in range(7):
        a = i * tau / 7 + rng.uniform(-0.17, 0.17)
        put("Stelze", V(), a, (rng.uniform(1, 1.58), 1.16, 1))
    habit = spec["habit"]
    root = Z * 0.17

    def limb(p, coords, start, end):
        for j, (x, y, z) in enumerate(coords):
            q = V((x, y, z))
            branch(p, q, start + (end - start) * j / max(1, len(coords) - 1), "Glatt")
            p = q
        return p

    if spec.get("variant"):
        j = spec["variant"] - 1
        # The arms originate on one of three different forks.
        fork = limb(
            root,
            [
                (0.074 * cos(j), 0, 0.29),
                (0.12 * sin(j * 2.7), 0.02, 0.37 + 0.085 * (j % 3)),
            ],
            0.38,
            0.29,
        )
        heads = []
        spans = [
            (-0.72, 0.21),
            (-0.28, 0.6),
            (-0.42, 0.24, 0.63),
            (-0.66,),
            (0.55,),
            (-0.25, 0.04, 0.39),
            (-0.7, 0.58),
            (-0.51, 0.19),
            (-0.29, 0.69),
        ]
        for i, x in enumerate(spans[j]):
            z = (0.94, 0.76, 1.04)[(j + i) % 3]
            q = limb(
                fork,
                [
                    (x * 0.48, 0.055 * cos(j + i), z * 0.7),
                    (x * 0.84, 0.08 * sin(i), z + 0.06 * sin(j)),
                    (x, 0.025, z + 0.125 * cos(i + 2 * j)),
                ],
                0.25,
                0.146,
            )
            heads.append(
                (q, 0.19 + 0.071 * ((i + j) % 3), 0.28 + 0.245 * ((i + 2 * j) % 3))
            )
        if j in (3, 4, 7):
            heads.append((fork, 0.27, 0.39))
    elif habit == "Ufer":
        tip = limb(
            root,
            [
                (0.05, 0.015, 0.32),
                (0.02, 0.01, 0.5),
                (-0.13, 0, 0.68),
                (-0.38, 0.05, 0.79),
                (-0.56, 0, 0.77),
            ],
            0.39,
            0.14,
        )
        heads = [
            (tip, 0.32, 0.94),
            (V((-0.13, 0, 0.68)), 0.27, 0.71),
            (V((0.02, 0.01, 0.5)), 0.19, 0.47),
        ]
    elif habit == "Steil":
        tip = limb(
            root,
            [
                (-0.095, 0, 0.32),
                (-0.04, 0.02, 0.55),
                (0.12, 0, 0.71),
                (0.19, 0.035, 0.92),
            ],
            0.38,
            0.177,
        )
        heads = [(tip, 0.28, 0.32), (V((0.12, 0, 0.71)), 0.22, 0.47)]
    elif habit == "Gabel":
        fork = limb(root, [(0.042, 0, 0.32)], 0.38, 0.3)
        left = limb(fork, [(-0.2, 0.03, 0.45), (-0.36, 0.06, 0.65)], 0.25, 0.18)
        right = limb(
            fork, [(0.23, 0, 0.5), (0.26, -0.04, 0.74), (0.41, 0.01, 0.88)], 0.29, 0.168
        )
        heads = [(left, 0.28, 0.52), (right, 0.32, 0.78)]
    else:
        fork = limb(root, [(-0.086, 0, 0.38), (-0.056, 0.03, 0.52)], 0.38, 0.27)
        tip = limb(fork, [(-0.18, 0, 0.75), (-0.105, 0, 0.87)], 0.245, 0.194)
        for i in range(6):
            branch(
                tip - Z * 0.027 + ray(i) * 0.009,
                tip + ray(i) * 0.034 + Z * rng.uniform(0.022, 0.126),
                0.046,
            )
        side = limb(fork, [(0.19, 0, 0.58), (0.31, -0.02, 0.72)], 0.24, 0.146)
        heads = [(side, 0.31, 0.71), (V((-0.086, 0, 0.38)), 0.16, 0.33)]
    for p, r, fall in heads:
        for i in range(6):
            a = i * tau / 6 + rng.uniform(-0.22, 0.22)
            q = p + ray(a) * r * rng.uniform(0.68, 1.08) + Z * rng.uniform(0.016, 0.14)
            elbow = p.lerp(q, 0.51) + Z * 0.057
            branch(p, elbow, 0.121)
            branch(elbow, q, 0.081)
            put("Schleier", q, a, (r * 3.1, r * 3.1, fall * rng.uniform(0.64, 1.04)))
            put("Schuppe", elbow, a, (r * 0.69, r * 0.87, r * 0.68), -0.48)
            for j in range(3):
                put(
                    "Schuppe",
                    q,
                    a + j * 2.08,
                    (r * 0.48, r * 0.36, r * 0.49),
                    -0.34 - 0.25 * j,
                )
        put("Schleier", p + Z * 0.069, 0, (r * 3.5, r * 3.5, fall * 0.6))
