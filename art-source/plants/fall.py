"""A1. Five independent meshes, eight placements. Local X follows the fallen trunk."""

X = V((1, 0, 0))
Y = V((0, 1, 0))


def splinter(s, p, d, r, seed):
    rng = Random(seed)
    side = d.orthogonal().normalized()
    up = d.cross(side)
    for i in range((46, 17, 7, 3)[s.lod]):
        a = i * 2.4
        v = side * cos(a) + up * sin(a)
        q = p + v * r * rng.uniform(0.09, 0.94)
        reach = rng.uniform(0.51, 2.4) * r
        w = r * rng.uniform(0.025, 0.083)
        tangent = v.cross(d)
        rows = []
        for t in grid((4, 3, 2, 1)[s.lod]):
            mid = (
                q
                + d * r * (-0.27 + t * (reach / r + 0.27))
                + v * r * (0.31 * t * t + 0.06 * sin(5 * t + i))
            )
            rows.append(
                [
                    s.point(
                        mid + tangent * u * w * (1 - 0.98 * t) + v * w * 0.43 * abs(u),
                        1,
                        0.902 + 0.004 * u,
                        0.877 + 0.011 * t,
                    )
                    for u in (-1, 0, 1)
                ]
            )
        s.strip(rows)


def limb(s, points, radii, n):
    s.tube(points, radii, n, bark=True)
    for a, b, r in zip(points, points[1:], radii):
        s.hulls.append((a, b, r * 0.92))


def log(l):
    s = Shape(l)
    n = (22, 11, 7, 5)[l]
    for i, (path, rs) in enumerate(
        [
            (
                [
                    (-9, 0.12, 1),
                    (-6.3, -0.08, 1.08),
                    (-3.2, 0.03, 0.95),
                    (-0.32, 0, 1.64),
                ],
                [0.98, 0.93, 0.84, 0.79],
            ),
            (
                [
                    (0.18, 0.05, 1.04),
                    (2.64, 0.42, 0.71),
                    (5.85, 0.99, 0.68),
                    (9, 1.35, 0.49),
                ],
                [0.75, 0.71, 0.56, 0.45],
            ),
        ]
    ):
        pts = list(map(V, path))
        first = len(s.points)
        coarse = pts
        s.hulls.extend((a, b, r * 0.9) for a, b, r in zip(pts, pts[1:], rs))
        samples = grid((15, 9, 6, 3)[l])
        pts = [
            coarse[0] * (1 - t) ** 3
            + coarse[1] * 3 * t * (1 - t) ** 2
            + coarse[2] * 3 * t * t * (1 - t)
            + coarse[3] * t**3
            for t in samples
        ]
        rs = [rs[0] * (1 - t) + rs[-1] * t for t in samples]
        s.tube(pts, rs, n, bark=True)
        # Split the outer bark at different depths around the trunk.
        for k in range(n + 1):
            t = tau * k / n
            q = s.points[first + (0 if i else (len(pts) - 1) * (n + 1)) + k]
            q.x += 0.22 * sin(5 * t) + 0.16 * cos(7 * t) + 0.13 * sin(3 * t)
        if l < 2:
            for j in range(17 if not l else 7):
                a = j * 2.4
                v = Y * cos(a) + Z * sin(a)
                end = pts[0] if i else pts[-1]
                sign = -1 if i else 1
                r = rs[0] if i else rs[-1]
                q = end + v * r * 0.91
                s.tube(
                    [
                        q - X * sign * 0.61,
                        q + v * 0.06,
                        q
                        + X * sign * (0.39 + 0.32 * sin(13 * a))
                        + v * (0.18 + 0.31 * cos(4 * a)),
                    ],
                    [0.122, 0.096, 0.014],
                    5,
                    0,
                    bark=True,
                )
        for j, (a, b) in enumerate(zip(pts, pts[1:])):
            if j not in (len(pts) // 3, 2 * len(pts) // 3):
                continue
            s.joint(
                a.lerp(b, 0.52 if j != 1 else 0.27), (b - a).normalized(), rs[j] * 0.93
            )
        splinter(s, pts[0], (pts[0] - pts[1]).normalized(), rs[0], 41 + i)
        splinter(s, pts[-1], (pts[-1] - pts[-2]).normalized(), rs[-1], 63 + i)
        if l == 0:
            for j in range(11):
                a = j * 2.4
                v = Y * cos(a) + Z * sin(a)
                s.tube(
                    [
                        p + v * r * (0.98 + 0.06 * sin(j + k))
                        for k, (p, r) in enumerate(zip(pts, rs))
                    ],
                    [0.058 * (1 + 0.29 * sin(k + j)) for k in range(len(pts))],
                    4,
                    bark=True,
                )
    # Continuous fibres still hold the two segments together below the break.
    s.tube(
        [V((-0.69, 0, 1.1)), V((0, 0, 0.85)), V((0.68, 0.1, 1))],
        [0.44, 0.35, 0.47],
        n,
        bark=True,
    )
    s.hulls.append((V((-0.55, 0, 1.1)), V((0.64, 0.12, 1)), 0.5))
    return s


def plate(l):
    s = Shape(l)
    rng = Random(76)
    center = Z * 2.08
    s.tube(
        [center + X * i for i in (-0.38, -0.16, 0.11, 0.29)],
        [1.84, 2.27, 2.21, 1.92],
        (28, 16, 10, 7)[l],
        7,
        bark=True,
    )
    for i, p in enumerate(s.points):
        s.uv[i] = (0.438 + p.y * 0.021, 0.187 + (p.z - 2.08) * 0.021)
    s.hulls.append((center - X * 0.27, center + X * 0.22, 2.1))
    s.tube(
        [center - X * 0.4, center + X * 0.21 - Z * 0.4, center + X * 1.1 - Z * 1.03],
        [0.46, 1.03, 0.82],
        (14, 9, 6, 4)[l],
        bark=True,
    )
    for i in range((26, 14, 9, 5)[l]):
        a = i * 2.4
        v = Y * cos(a) + Z * sin(a)
        q = center + v * rng.uniform(2.07, 2.65)
        face = 1 if i % 2 else -1
        mid = center + v * 1.36 + X * 0.61 * face + v.cross(X) * 0.27
        s.tube(
            [
                center + X * 0.44 * face,
                mid,
                q + X * 0.31 * face,
                q - Z * rng.uniform(0.15, 0.55),
            ],
            [0.25, 0.134, 0.068, 0.011],
            (6, 4, 3, 3)[l],
            bark=True,
        )
        if not l:
            s.tube(
                [mid, mid.lerp(q, 0.51) + X * face * 0.32, q + v.cross(X) * 0.28],
                [0.09, 0.053, 0.008],
                4,
                bark=True,
            )
    for q in s.points:
        q.x += 0.22 * (q.z - 2.08)
    return s


def pit(l):
    s = Shape(l)
    rows = []
    for r, h in (
        (0.01, -0.72),
        (0.72, -0.51),
        (0.96, 0.04),
        (1.04, 0.135),
        (1.18, -0.045),
    ):
        rows.append(
            [
                s.point(
                    V(
                        (
                            2.3 * r * cos(t * tau),
                            2.5 * r * sin(t * tau),
                            h + 0.08 * r * sin(13 * t * tau),
                        )
                    ),
                    7,
                    0.5 + 0.41 * r * cos(t * tau),
                    0.5 + 0.41 * r * sin(t * tau),
                )
                for t in reversed(grid((36, 22, 12, 8)[l]))
            ]
        )
    s.strip(rows)
    s.faces.append(tuple(rows[0][:-1]))
    return s


def branch(l):
    s = Shape(l)
    n = (11, 6, 4, 3)[l]
    pts = [
        V(p)
        for p in [
            (-1.5, 0, 0.21),
            (-0.36, -0.16, 0.19),
            (0.41, 0.1, 0.32),
            (1.5, 0.18, 0.12),
        ]
    ]
    limb(s, pts, [0.22, 0.19, 0.15, 0.075], n)
    s.joint(pts[1], X, 0.17)
    splinter(s, pts[0], -X, 0.21, 159)
    s.tube(
        [pts[2], V((0.63, 0.32, 0.61)), V((0.96, 0.6, 0.77))],
        [0.097, 0.083, 0.031],
        n,
        bark=True,
    )
    return s


def crown(l):
    s = Shape(l)
    rng = Random(525)
    for i in range((8, 7, 5, 4)[l]):
        d = ray(i * 2.4)
        width = rng.uniform(6.6, 9.9)
        p = Z * 0.55 + d * 0.38
        end = d * width * 0.3 + Z * rng.uniform(0.21, 0.89)
        s.tube(
            [p, end, end + d * 0.84 - Z * 0.13],
            [0.16, 0.094, 0.035],
            (8, 5, 4, 3)[l],
            bark=True,
        )
        leaf = get("Faecher")[min(3, l + 1)]
        offset = len(s.points)
        for q in leaf.points:
            x, y, z = q * width
            h = (
                end.z
                + z * 0.42
                - 0.27 * x
                + 0.19 * sin(4 * y + i)
                + 0.09 * sin(8 * x + y)
            )
            s.points.append(end + d * x + d.cross(Z) * y + Z * (max(0.024, h) - end.z))
        s.uv.extend(leaf.uv)
        s.wind.extend((w * 0.08, g, b, a) for w, g, b, a in leaf.wind)
        s.faces.extend(tuple(j + offset for j in f) for f in leaf.faces)
    return s


def fit(s, axis, length):
    lo = min(p[axis] for p in s.points)
    hi = max(p[axis] for p in s.points)

    def map_point(p):
        p = p.copy()
        p[axis] = (p[axis] - (hi + lo) / 2) * length / (hi - lo)
        return p

    s.points = list(map(map_point, s.points))
    s.hulls = [(map_point(a), map_point(b), r) for a, b, r in s.hulls]


def build_fall():
    folder = out / "A1"
    folder.mkdir(exist_ok=True)
    layout = []
    for key, fn, axis, length, locations in [
        ("Stamm", log, 0, 18, [(0, 0, 0)]),
        ("Teller", plate, 1, 5, [(-913, 12, 0)]),
        ("Grube", pit, 0, None, [(-1020, 12, 0)]),
        ("Krone", crown, 0, None, [(815, 130, 0)]),
        (
            "Ast",
            branch,
            0,
            3,
            [(-537, -229, 27), (-184, -380, -58), (242, -167, 136), (522, -307, 9)],
        ),
    ]:
        name = "SM_A1_" + key
        shapes = [fn(l) for l in range(4)]
        if length:
            for shape in shapes:
                fit(shape, axis, length)
        group, lods = export(name, shapes, folder)
        for i, (x, y, angle) in enumerate(locations):
            obj = link(name + "Copy", lods[0].data) if i else group
            obj.location = (x, y, 0)
            obj.rotation_euler.z = angle * pi / 180
            if not i:
                for ob in scene.objects:
                    if ob.name.startswith("UCX_" + name + "_"):
                        ob.location = obj.location
                        ob.rotation_euler = obj.rotation_euler
            layout.append(dict(mesh=name, cm=[x, -y, 0], yaw=-angle))
    write(folder / "A1.json", layout)
    write(docs / "A1.json", report)
    material()
    save_scene("Baumsturz.blend", (0, 0, 110), 3000)
    if "render" in sys.argv:
        exec((src / "render.py").read_text(), dict(globals(), models=[], specs=[]))


build_fall()
