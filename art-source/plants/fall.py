"""A1. Four independent meshes, seven placements. Local X follows the fallen trunk."""

X = V((1, 0, 0))
Y = V((0, 1, 0))


def splinter(s, p, d, r, seed):
    rng = Random(seed)
    side = d.orthogonal().normalized()
    up = d.cross(side)
    for i in range((38, 15, 7, 3)[s.lod]):
        a = i * 2.4
        v = side * cos(a) + up * sin(a)
        q = p + v * r * rng.uniform(0.31, 0.91)
        reach = rng.uniform(0.32, 1.52) * r
        w = r * rng.uniform(0.035, 0.145)
        s.tube(
            [q - d * 0.26 * r, q + d * 0.17 * r, q + d * reach + v * 0.14 * r],
            [w, w * 0.83, w * 0.055],
            (5, 4, 3, 3)[s.lod],
            8 if i % 4 else 0,
        )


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
        limb(s, pts, rs, n)
        # Split the outer bark at different depths around the trunk.
        for k in range(n + 1):
            t = tau * k / n
            q = s.points[first + (0 if i else 3 * (n + 1)) + k]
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
                    0 if j % 3 else 8,
                    bark=True,
                )
        for j, (a, b) in enumerate(zip(pts, pts[1:])):
            s.joint(
                a.lerp(b, 0.52 if j != 1 else 0.27), (b - a).normalized(), rs[j] * 0.93
            )
        splinter(s, pts[0], (pts[0] - pts[1]).normalized(), rs[0], 41 + i)
        splinter(s, pts[-1], (pts[-1] - pts[-2]).normalized(), rs[-1], 63 + i)
        if l == 0:
            for j in range(19):
                a = j * 2.4
                v = Y * cos(a) + Z * sin(a)
                s.tube(
                    [
                        p + v * r * (0.98 + 0.06 * sin(j + k))
                        for k, (p, r) in enumerate(zip(pts, rs))
                    ],
                    [0.064, 0.088, 0.059, 0.028],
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
    center = Z * 2.13
    s.tube(
        [center + X * i for i in (-0.6, -0.3, 0.22, 0.59)],
        [1.3, 1.93, 1.84, 1.13],
        (21, 12, 8, 6)[l],
        0,
        bark=True,
    )
    s.hulls.append((center - X * 0.51, center + X * 0.54, 1.86))
    for i in range((18, 13, 9, 6)[l]):
        a = 2.4 * i
        v = Y * cos(a) + Z * sin(a)
        tangent = v.cross(X)
        end = center + v * rng.uniform(1.97, 2.77) - X * rng.uniform(0.15, 1.11)
        p = center + v * 1.49 + X * 0.24
        s.tube(
            [center + X * 0.51, p, end + X * 0.21, end],
            [0.32, 0.24, 0.14, 0.026],
            (8, 5, 4, 3)[l],
            bark=True,
        )
        if l < 2:
            q = p.lerp(end, 0.53)
            s.tube(
                [q, q + tangent * 0.29, end + tangent * 0.64 - X * 0.25],
                [0.095, 0.071, 0.008],
                5,
                bark=True,
            )
            q = center + v * rng.uniform(0.9, 1.54)
            s.tube(
                [q - X * 0.82, q - X * 0.34, q + X * 0.43],
                [0.19, 0.66, 0.36],
                7,
                7 if i % 4 == 0 else 0,
                bark=True,
            )
    for j in range((38, 14, 6, 0)[l]):
        a = j * 2.4
        v = Y * cos(a) + Z * sin(a)
        q = center + v * rng.uniform(0.25, 1.88) - X * rng.uniform(0.46, 0.79)
        r = rng.uniform(0.19, 0.52)
        s.tube(
            [q - X * r * 0.69, q, q + X * r * 1.35],
            [0.46 * r, r, 0.81 * r],
            (7, 5, 4, 3)[l],
            0 if j % 4 else 7,
            bark=True,
        )
    # Torn radial roots over the exposed earth, with trailing strands.
    for j in range((13, 8, 4, 0)[l]):
        a = 2.4 * j
        v = Y * cos(a) + Z * sin(a)
        end = center + v * rng.uniform(1.82, 2.52) - X * rng.uniform(0.9, 1.56)
        mid = center + v * 1.25 - X * 1.02 + v.cross(X) * 0.19
        s.tube(
            [center - X * 0.36 + v * 0.39, mid, end, end - Z * rng.uniform(0.23, 0.75)],
            [0.18, 0.107, 0.041, 0.009],
            (7, 5, 3)[l],
            bark=True,
        )
        if l == 0:
            s.tube(
                [mid, mid + v * 0.32 - X * 0.29, end + v.cross(X) * 0.28 - Z * 0.31],
                [0.045, 0.025, 0.006],
                4,
                bark=True,
            )
    splinter(s, center + X * 0.51 - Z * 0.52, X, 0.81, 33)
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
        width = rng.uniform(3.4, 6.1)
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
                + z * 0.39
                - 0.37 * x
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
        ("Teller", plate, 1, 5, [(-1030, 15, 37)]),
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
