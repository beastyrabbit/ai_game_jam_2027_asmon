"""Old swamp trees. The mantle grows outwards from a radial fork."""


def mantle(l):
    s = Shape(l)
    rng = Random(892)
    for i in range((9, 7, 5, 4)[l]):
        a = tau * i / (9, 7, 5, 4)[l]
        d = ray(a)
        b = d.cross(Z)
        tip = d * rng.uniform(0.36, 0.54) + Z * rng.uniform(0.045, 0.126)
        mid = tip * 0.52 + Z * 0.047 + b * 0.048
        s.tube([V(), mid, tip], [0.047, 0.031, 0.009], (6, 4, 3, 3)[l], bark=True)
        for j in range((5, 3, 2, 1)[l]):
            p = mid.lerp(tip, j / (5, 3, 2, 1)[l])
            if j:
                p += b * 0.047 * (-1) ** j
            for k in range((5, 4, 3, 2)[l]):
                v = ray(a + 2.4 * k + j)
                side = v.cross(Z)
                reach = rng.uniform(0.12, 0.225) * (1 if l < 2 else 1.52)
                drop = rng.uniform(0.06, 0.17)
                width = rng.uniform(0.034, 0.074) * (1, 1.52, 1.81, 2.4)[l]
                rows = []
                for t in grid((4, 3, 2, 2)[l]):
                    center = (
                        p + v * reach * t + Z * (0.087 * sin(t * 2.7) - drop * t**3)
                    )
                    rows.append(
                        [
                            s.point(
                                center
                                + side * u * width * (0.12 + sin(t * pi) ** 0.63)
                                + Z * 0.014 * (1 - abs(u)),
                                4,
                                0.5 + 0.47 * u,
                                t,
                                t * t * 0.39,
                            )
                            for u in ((-1, 0, 1) if not l else (-1, 1))
                        ]
                    )
                s.strip(rows)
        if l < 2:
            for j in range(3 if not l else 1):
                h = rng.uniform(0.097, 0.457)
                s.strip(
                    [
                        [
                            s.point(
                                tip
                                - Z * t * h
                                + b
                                * (0.017 * sin(9 * t + i) + 0.009 * u * (1 - 0.83 * t))
                                + d * j * 0.013,
                                4,
                                (u + 1) * 0.5,
                                t,
                                t * 0.63,
                            )
                            for u in (-1, 1)
                        ]
                        for t in grid(7)
                    ]
                )
    return s


def old_tree(spec, put, branch, rng):
    n = spec["number"]
    r = rng.uniform
    width = spec["width"]

    def roots(p, k):
        for j in range(6):
            a = 2.4 * j + r(-0.15, 0.15)
            put("Stelze", p, a, (k * r(0.86, 1.37), k, k))

    def braid(a, b, radius, j):
        # Overlap the ends of the woody segments, twisting live strands around their seam.
        d = (b - a).normalized()
        side = d.orthogonal().normalized()
        front = d.cross(side)
        branch(a - d * radius * 0.062, b + d * radius * 0.094, radius, "Glatt")
        for u in range(3):
            angle = 2.094 * u + j
            n = side * cos(angle) + front * sin(angle)
            m = side * cos(angle + 0.83) + front * sin(angle + 0.83)
            branch(
                a + n * radius * 0.117 - d * radius * 0.113,
                b + m * radius * 0.136 + d * radius * 0.086,
                radius * 0.35,
            )
        if j in (0, 2):
            put(
                "Mantel",
                a + front * radius * 0.093,
                j,
                (radius * 0.49, radius * 0.46, radius * 0.58),
                0.37,
            )

    def thicket(p, k, phase):
        # Overlapping tufts spill down from the leeward side.
        put("Mantel", p, phase, (k, k * 0.82, k * 0.94), -0.13)
        for i in range(5):
            a = phase + i * 2.39
            q = p + ray(a) * k * r(0.3, 0.55) + Z * k * r(-0.16, 0.11)
            branch(p, q, 0.149 * k)
            put("Mantel", q, a, (k * r(0.42, 0.76), k * 0.54, k * 0.71), r(-0.31, 0.27))
            put("Bart", q, a, (0.77 * k, 0.66 * k, r(0.50, 1.52) * k))
            put("Saum", q, a, (k * 0.52, k * 0.52, k * 0.67), 0.031 * sin(i))

    def shelf(p, k):
        put(
            "Mantel",
            p,
            r(0, tau),
            (k, k * r(0.79, 1.1), k * r(0.68, 0.91)),
            r(-0.16, 0.16),
        )
        for j in range(4):
            a = j * 1.57 + r(-0.4, 0.4)
            end = p + ray(a) * k * r(0.31, 0.53) + Z * k * r(-0.05, 0.109)
            branch(p - Z * 0.028, end, 0.12 * k)
            put("Mantel", end, a, (k * 0.53, k * 0.49, k * 0.53), r(-0.14, 0.12))

    if n == 8:
        roots(V(), 1.1)
        p = Z * 0.194
        for j, (x, z) in enumerate(
            [
                (-0.18, 0.355),
                (-0.132, 0.512),
                (0.082, 0.63),
                (0.153, 0.815),
                (0.095, 0.93),
            ]
        ):
            q = V((x * width, r(-0.066, 0.066), z))
            braid(p, q, 0.48 - 0.075 * j, j)
            if j >= 2:
                a = (0.31, -0.82, 2.11)[j - 2] + r(-0.26, 0.26)
                end = (
                    q
                    + ray(a) * width * (0.37, 0.23, 0.145)[j - 2]
                    + Z * (0.115, 0.015, 0.045)[j - 2]
                )
                bend = q.lerp(end, 0.48) + Z * 0.045
                branch(q, bend, 0.21 - 0.019 * j)
                branch(bend, end, 0.102)
                thicket(end, (0.62, 0.68, 0.78)[j - 2], a)
            p = q
    elif n == 2:
        variant = spec.get("variant", 0)
        gap = (1, 1.63, 0.43, 1.9, 0.65, 1.34, 0.74, 1.6, 0.91, 1.27)[variant]
        split = variant in (3, 6, 8)
        for sign in (-1, 1):
            foot = V((sign * 0.152 * width, 0, 0))
            roots(foot, 0.91)
            p = foot + Z * 0.155
            cross = Z * 0.194 + V((0, 0.024 * sign, 0))
            branch(p, cross, 0.346, "Glatt")
            branch(cross, Z * 0.063 + V((-0.146 * sign, -0.054, 0)), 0.232)
            branch(Z * 0.257 + V((sign * 0.078 * width, 0, 0)), cross, 0.246, "Glatt")
            for j, (x, z) in enumerate(
                [(0.078, 0.26), (0.155, 0.47), (0.11, 0.651), (0.014, 0.799)]
            ):
                if variant:
                    if split and sign < 0 and j == 3:
                        break
                    if j in (1, 2):
                        x *= gap
                    if split and j == 3:
                        x = 0.12
                    if j == 2:
                        z += 0.065 * sin(variant + sign)
                    if j == 3 and split:
                        z += 0.092
                q = V((x * sign * width, r(-0.035, 0.035), z))
                braid(p, q, 0.38 - 0.042 * j, j)
                branch(
                    p + V((0.022 * sign, -0.039, 0)),
                    q + V((-0.016 * sign, -0.039, 0)),
                    0.146,
                )
                if j in (1, 2):
                    for i in range(1 + (j + sign) % 3):
                        put(
                            "Pilz",
                            q + V((0.048 * sign, -0.018, 0.028 * i - 0.023 * sign)),
                            i,
                            (0.066 - 0.011 * i, 0.048, 0.017),
                            0.13 * sign,
                        )
                p = q
            if split and sign < 0:
                branch(p, p + V((-0.13, 0.014, 0.088)), 0.14)
                continue
            q = p + V((sign * 0.24 * width, r(-0.09, 0.09), r(0.014, 0.106)))
            branch(p - Z * 0.044, q, 0.165)
            shelf(q, 0.308)
        if split:
            branch(p, p + Z * 0.153, 0.224, "Glatt")
            shelf(p + Z * 0.153, 0.49)
        else:
            branch(Z * 0.779, Z * 0.969, 0.227, "Glatt")
            shelf(Z * 0.955, 0.477)
    else:
        for sign in (-1, 1):
            roots(V((sign * 0.584 * width, 0, 0)), 0.98)
        for k, h in [(1.26, 0.897), (1.046, 0.59)]:
            put("Bogen", V(), 0, (k * width, 0.89, h))
        for j in range(1, 11):
            a = pi * j / 11
            b = a + (0.115 if j % 2 else -0.096)
            p = V((0.655 * width * cos(a), 0.036 * sin(2 * a), 0.897 * sin(a) - 0.018))
            q = V((0.544 * width * cos(b), 0.036 * sin(2 * b), 0.59 * sin(b) - 0.012))
            elbow = p.lerp(q, 0.49) + V((0.057 * (-1) ** j, 0.014, 0))
            branch(q, elbow, 0.147)
            branch(elbow, p, 0.131)
            if j in (2, 3, 4, 5, 6, 7, 8, 9):
                put("Mantel", p, a, (0.41, 0.4, 0.43), 0.74 * cos(a))


def far_forest(spec):
    """Trunks, root legs and a shallow irregular cap per main crown."""
    s = Shape(3)
    for i, (key, p, rot, scale) in enumerate(recipe(spec)):
        if key == "Mantel" and scale.x > 0.29:
            k = scale.x
            s.tube(
                [p, p + Z * 0.086 * k, p + Z * 0.167 * k],
                [k * 0.36, k * 0.684, k * 0.475],
                7,
                4,
                wind=[0, 0.17, 0.34],
                bark=True,
            )
        elif key == "Stelze" and i % 2 == 0:
            s.tube(
                [p + Z * 0.18 * scale.z, p + rot @ V((0.15 * scale.x, 0, 0))],
                [0.035, 0.014],
                3,
            )
        elif key == "Glatt" or (key == "Ast" and scale.z > 0.12):
            r = scale.x * 0.17
            s.tube([p, p + rot @ Z * scale.z], [r, r * 0.86], 3)
        elif key == "Bogen":
            s.tube(
                [
                    p + V((0.52 * scale.x * cos(pi * t), 0, scale.z * sin(pi * t)))
                    for t in grid(7)
                ],
                [0.066] * 8,
                4,
            )
    h = max(p.z for p in s.points)
    s.points = [p / h for p in s.points]
    return s


def fringe(l):
    s = Shape(l)
    rng = Random(812)
    for i in range((15, 8, 4, 2)[l]):
        a = rng.uniform(-1.11, 1.11)
        d = ray(a)
        b = d.cross(Z)
        h = rng.uniform(0.09, 0.26)
        k = rng.uniform(0.42, 0.81)
        w = rng.uniform(0.026, 0.061)
        s.strip(
            [
                [
                    s.point(
                        d * k * t
                        + b * w * u * sin(t * pi)
                        + Z * (h * sin(t * pi * 0.95) - 0.12 * t**6 + 0.017 * u * u),
                        1,
                        0.5 + 0.18 * u,
                        t,
                        t * t * 0.43,
                    )
                    for u in (-1, 1)
                ]
                for t in [0.005 + 0.99 * x for x in grid((9, 5, 3, 2)[l])]
            ]
        )
    return s
