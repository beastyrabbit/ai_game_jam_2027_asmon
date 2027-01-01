"""Replacement crowns in the local frames of the modular tree catalogue."""

crown_parts = (
    "Faecher",
    "Mantel",
    "Schuppe",
    "Schleier",
    "Segel",
    "Bart",
    "Saum",
    "Stufenfaecher",
)


def crown_name(part, variant):
    return f"SM_Dach_{part}_{variant}"


def canopy(part, variant, level):
    tier = part == "Stufenfaecher"
    if tier:
        part = "Faecher"
    s = Shape(level)
    rng = Random(317 + variant * 113 + crown_parts.index(part))
    rand = rng.uniform
    l = level

    def stem(path, radius, wind, sides=4):
        s.tube(
            path,
            [radius * (1 - 0.91 * t) for t in grid(len(path) - 1)],
            sides,
            wind=wind,
        )
        for i in range(-len(path) * (sides + 1), 0):
            u, v = s.uv[i]
            s.uv[i] = (u / 2, 2 * v - 1)

    def blade(surface, lane, steps, across, weight, rib=0, edge=False):
        samples = grid(steps)
        if part == "Faecher":
            samples[round(steps * 0.69282)] = 0.69282
        rows = []
        for t in samples:
            row = []
            for b in reversed(grid(across)):
                u = 2 * b - 1
                idx = s.point(surface(t, u), 4, b, t, weight(t))
                s.uv[idx] = ((lane + 0.028 + 0.944 * b) / 4, 0.015 + 0.97 * t)
                row.append(idx)
            rows.append(row)
        s.strip(rows)
        if rib:
            ts = samples
            stem(
                [surface(t, 0) for t in ts],
                rib,
                [weight(t) for t in ts],
                5 if not l else 3,
            )
        if edge and not l:
            # Turn the lip under the blade, leaving its central membrane two-sided.
            for j in (0, -1):
                lip = []
                for row in rows:
                    i = row[j]
                    p = s.points[i]
                    k = s.point(p - Z * 0.0024, 4, 0, 0)
                    s.wind[k] = s.wind[i]
                    s.uv[k] = s.uv[i]
                    lip.append([i, k] if j else [k, i])
                s.strip(lip)

    def sprig(p, direction, length, width, rise, drop, lane, phase, scale=1):
        side = direction.cross(Z)

        def surface(t, u):
            w = width * (0.024 + sin(pi * t**1.14) ** 0.69)
            w *= 1 + abs(u) ** 3 * (
                0.054 * sin(t * 24 + phase)
                - 0.25 / (1 + ((t - 0.64 - 0.09 * u) * 27) ** 2)
            )
            return (
                p
                + direction * length * t
                + side * (u * w + width * 0.34 * sin(t * 4 + phase) * t)
                + Z
                * (
                    rise * sin(pi * t)
                    - drop * t**3
                    + w * (0.42 * abs(u) + 0.29 * u * sin(t * 5 + phase))
                )
            )

        blade(surface, lane, (6, 4, 3, 2)[l], (2, 2, 1, 1)[l], lambda t: scale * t * t)

    if part == "Mantel":
        for i in range(7):
            a = tau * i / 7 + rand(-0.2, 0.2)
            d = ray(a)
            mid = d * 0.23 + Z * rand(0.04, 0.13)
            for sign in (-1, 1):
                angle = a + sign * rand(0.26, 0.68)
                end = mid + ray(angle) * rand(0.16, 0.32) + Z * rand(-0.075, 0.085)
                if l == 3:
                    # Keep a tapered connection even at the last distance.
                    side = ray(angle).cross(Z) * 0.018
                    s.strip(
                        [
                            [
                                s.point(
                                    q + side * u * (1 - 0.8 * t), 0, 0.5 + 0.4 * u, t
                                )
                                for u in (-1, 1)
                            ]
                            for t, q in ((0, V()), (0.5, mid), (1, end))
                        ]
                    )
                    for k in range(-6, 0):
                        u, v = s.uv[k]
                        s.uv[k] = (u / 2, 2 * v - 1)
                else:
                    stem(
                        [V(), mid, end] if sign == -1 else [mid, end],
                        0.032 if sign == -1 else 0.014,
                        [0] * (3 if sign == -1 else 2),
                    )
                for j in range(6):
                    p = mid.lerp(end, 1 - 0.16 * j)
                    length = rand(0.15, 0.265)
                    phase = rand(0, tau)
                    lane = rng.choice([1, 1, 2, 2, 3])
                    if j < (6, 4, 2, 1)[l]:
                        sprig(
                            p,
                            ray(angle + (-1) ** j * (0.48 + j * 0.39)),
                            length * (1, 1.08, 1.31, 1.49)[l],
                            (0.059, 0.076, 0.12, 0.19)[l],
                            0.083,
                            0.051 + length * 0.28,
                            lane,
                            phase,
                        )
    elif part == "Saum":
        for i in range((13, 9, 6, 4)[l]):
            sprig(
                V(),
                ray(-1.14 + 2.28 * i / (12, 8, 5, 3)[l]),
                rand(0.48, 0.79),
                (0.061, 0.08, 0.11, 0.14)[l],
                rand(0.115, 0.24),
                0.11,
                1 + i % 3,
                i,
            )
    elif part in ("Schleier", "Bart"):
        long = part == "Schleier"
        for i in range(((12, 8, 5, 3) if long else (6, 4, 3, 2))[l]):
            a = i * 2.4 + variant
            d = ray(a)
            length = (1 if not i else rand(0.45, 0.98)) * (1 if long else 0.25)
            reach = rand(0.06, 0.16) if long else rand(0.024, 0.087)

            def ribbon(t, u):
                w = (
                    (0.016 if long else 0.009)
                    * (1, 1.3, 1.8, 2.4)[l]
                    * (0.12 + sin(pi * t**0.69) ** 0.65)
                )
                w *= 1 + 0.26 * sin(31 * t + a)
                return (
                    d * reach * (1 - (1 - t) ** 6)
                    + Z * (0.47 * reach * sin(6 * t) * (1 - t) ** 4 - length * t**1.41)
                    + ray(a + 1.57) * reach * 0.16 * sin(t * 10 + a) * t
                    + ray(a + 1.57 + t * 2.3) * u * w
                    + d * w * abs(u) * 0.46
                )

            blade(
                ribbon,
                1 + i % 3,
                (18, 10, 6, 3)[l],
                (2, 2, 1, 1)[l],
                lambda t: t**1.6,
                0.002 if l == 0 and i < 4 else 0,
            )
    elif part == "Faecher":
        # Ribs radiate from a common heel. The gaps open towards the rim.
        for j in range(9):
            c = (j - 4) / 4
            fall = rand(-0.061, 0.018)
            length = rand(0.91, 1.059)

            def fan(t, u):
                split = max(0, (t - 0.69282) / 0.30718)
                along = max(0.004, t) + (length - 1 - 0.061 * abs(u) ** 1.5) * split**2
                q = c + u * (1 - 0.925 * split**2) / 8
                if abs(q) > 1:
                    q = 0.93 * q + 0.07 * c
                return fan_point(along, q) + Z * (
                    fall * split**2
                    + 0.009 * u * u * sin(t * pi)
                    + 0.004 * u * sin(t * 17 + j) * t * (1 - split)
                )

            blade(
                fan,
                1 + (j + variant) % 3,
                (10, 6, 4, 3)[l] if tier else (17, 9, 5, 3)[l],
                (4, 2, 2, 1)[l] if tier else (6, 4, 2, 2)[l],
                lambda t: t * t,
                (0.009, 0.006, 0, 0)[l]
                if tier and j in (1, 4, 7)
                else 0
                if tier
                else (0.009, 0.006, 0.004, 0)[l],
                True,
            )
        if l < (2 if tier else 3):
            for sign in (-1, 1):
                ts = grid((8, 5, 3)[l])
                stem(
                    [
                        fan_point(t * 0.52, sign * 0.45) - Z * 0.026 * sin(pi * t)
                        for t in ts
                    ],
                    0.022,
                    [(t * 0.52) ** 2 for t in ts],
                )
    else:
        sail = part == "Segel"
        bend = rand(-0.14, 0.14)

        def plate(t, u):
            w = (0.025 + sin(pi * t**1.22) ** 0.74) * (
                1 + 0.045 * sin(t * 24 + variant) * u**4
            )
            w *= 1 - 0.34 * abs(u) ** 4 / (1 + ((t - 0.56 - 0.13 * u) * 28) ** 2)
            if not sail:
                # Deep sinuses between the lateral veins in the second growth form.
                w *= (
                    1
                    - (0.26 if variant else 0.1)
                    * abs(u) ** 3
                    * sin(5 * pi * t + u) ** 6
                )
                w *= 0.84 if variant else 1.07
            if sail:
                return V(
                    (
                        0.42 * t + 0.13 * sin(pi * t) - 0.25 * t**7 - 0.115 * w * u,
                        w * (0.18 * u + 0.061 * u * u + 0.009 * sin(3 * pi * u))
                        + t * t * (0.08 + bend),
                        1.04 * t - 0.095 * t**8 + 0.052 * u * w,
                    )
                )
            return V(
                (
                    t,
                    0.34 * w * u + bend * t * t,
                    (0.34 if variant else 0.45) * sin(t * pi)
                    + (0.02 if variant else 0.15) * t
                    + 0.124 * w * abs(u)
                    + 0.068 * w * u * sin(t * 7 + variant),
                )
            )

        blade(
            plate,
            2 + variant,
            (60 if sail else 20, 10, 5, 3)[l],
            (18 if sail else 8, 4, 2, 2)[l],
            lambda t: t * t,
            (0.021, 0.015, 0.012, 0)[l],
            True,
        )
        if not l:
            for j in range(1, 7):
                for sign in (-1, 1):
                    ts = grid(4)
                    a = (2 * j + (sign + 1) // 2) / 20
                    stem(
                        [plate(a + 0.2 * t, sign * t) for t in ts],
                        0.006,
                        [(a + 0.2 * t) ** 2 for t in ts],
                        3,
                    )
    return s
