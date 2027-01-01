"""Southern tree, local X points west when placed. Terrain datum -12 m."""


def giant(l):
    s = Shape(l)
    rng = Random(611)

    def wood(coords, radii, kind=1, solid=False, tile=0):
        path = list(map(V, coords))
        steps = ((6, 4, 2, 1), (4, 3, 2, 1), (3, 2, 1, 1))[kind][l]
        n = ((34, 20, 11, 7), (15, 9, 6, 4), (7, 5, 4, 3))[kind][l]
        spine = []
        widths = []
        for i, (p, q) in enumerate(zip(path, path[1:])):
            u = (q - path[max(0, i - 1)]) * 0.5
            v = (path[min(len(path) - 1, i + 2)] - p) * 0.5
            for t in grid(steps)[:-1]:
                spine.append(
                    p.lerp(q, t * t * (3 - 2 * t)) + t * (1 - t) * ((1 - t) * u - t * v)
                )
                widths.append(radii[i] * (1 - t) + radii[i + 1] * t)
            if solid and min(radii[i : i + 2]) > 0.42:
                s.hulls.append((p, q, 0.9 * min(radii[i : i + 2])))
        s.tube(spine + path[-1:], widths + radii[-1:], n, tile, bark=True)

    trunk = [
        (0, 0, -3),
        (-1, 0, 13),
        (-4, -1, 26),
        (-1, 1, 41),
        (9, 2, 53),
        (22, 1, 63),
        (27, 0, 75),
        (36, 1, 85),
        (39, 0, 97),
        (46, -1, 108),
    ]
    rs = [11.6, 10.4, 9, 8, 7, 5, 3.8, 2.4, 1.3, 0.16]
    wood(trunk, rs, 0, True)
    twigs = [
        [(21, 1, 62), (36, 0, 65), (48, -1, 71), (65, 0, 78)],
        [(25, 0, 72), (23, 1, 83), (26, 3, 93)],
        [(35, 1, 84), (44, 0, 86), (51, -2, 94)],
        [(38, 0, 96), (35, 1, 102), (36, 1, 105)],
        [(2, 1, 46), (-9, 2, 53), (-12, 1, 63), (-20, 2, 68)],
        [(-3, 0, 31), (-12, -2, 39), (-23, -3, 44), (-25, -3, 51)],
        [(-4, 0, 24), (-9, 3, 33), (-15, 8, 37)],
        [(7, 1, 51), (14, -8, 57), (17, -11, 70)],
        [(8, 2, 52), (21, 10, 57), (35, 16, 63)],
        [(30, 0, 64), (39, 1, 70), (41, 2, 76)],
        [(22, 1, 61), (33, -6, 60), (45, -8, 65)],
        [(43, 0, 71), (49, 1, 77), (54, 1, 78)],
    ]
    for i, coords in enumerate(twigs):
        k = (4, 2, 2, 1, 3, 2.6, 2, 2.4, 3, 2, 2, 1.4)[i]
        wood(coords, [k * (1 - 0.955 * t) for t in grid(len(coords) - 1)])
        for j in (1, 2):
            p = V(coords[j])
            d = V(coords[j]) - V(coords[j - 1])
            h = V(((-1) ** (j + i) * 3, (-1) ** i * 2, 4))
            if l < 3 or j == 1:
                wood(
                    [
                        p,
                        p + d * 0.28 + h * 0.46,
                        p + h + d * 0.45,
                        p + h + d * 0.65 + Z * 2,
                    ],
                    [k * 0.41, 0.56, 0.27, 0.045],
                    2,
                )
    for i in range(8):
        a = tau * i / 8
        d = ray(a)
        side = Z.cross(d)
        route = [
            Z * (35 + 6 * sin(3 * i)) + d * 2 - V((3, 0, 0)),
            Z * (22 + 4 * cos(i * 2)) + d * 10 + side * (3 * sin(i)),
            Z * (15 + 2 * cos(i * 4)) + d * 18 + side * sin(i),
            Z * (8.4 + 1.6 * sin(i)) + d * 22 - side * 0.6,
            d * 26.65 - Z * 1,
        ]
        wood(route, [5.6, 4, 2.9, 2.3, 1.2], 1, True)
        for j in (-1, 1):
            q = route[3]
            wood(
                [q, q + d + Z * (-3) + side * j * 1.2, d * 26.43 + side * j * 4 - Z],
                [1.7, 1.1, 0.38],
                2,
                True,
            )
        if i not in (0, 4, 6):
            wood(
                [route[1], d * 14 + side * 2 + Z * 10, d * 19 + side * 4 - Z],
                [3, 2, 0.75],
                1,
                True,
            )
        if l < 3:
            for j in range(3):
                wood(
                    [
                        p + side * (j - 1) * r + Z * 0.38
                        for p, r in zip(route, [3, 2, 1.75, 1.2, 0.7])
                    ],
                    [1.66, 1.21, 0.74, 0.56, 0.22],
                    2,
                )
    if l < 3:
        for i in range((34, 19, 10)[l]):
            a = i * 2.4
            coords = [
                V(p) + ray(a + j * 0.32) * r * 0.9
                for j, (p, r) in enumerate(zip(trunk, rs))
            ]
            wood(coords, [r * (0.09 + 0.13 * (i % 4) / 3) for r in rs], 2)
    # Partially lifted slabs, 6 m along the grain and 3 m across.
    if l < 2:
        for i in range(26):
            a = 2.4 * i
            d = ray(a)
            side = Z.cross(d)
            z = 4 + i * 0.94
            c = V((-1 - 0.12 * (z - 13), 0, z))
            radius = 11.4 - (z - 13) * 0.173
            for sign in (-1, 1):
                rows = []
                for t in grid(6 if not l else 3):
                    row = []
                    for u in (-1, -0.5, 0, 0.5, 1):
                        edge = 1.5 * u + 0.38 * sin(4 * t + i)
                        q = (
                            c
                            + side * (edge + t)
                            + Z * (6 * t - 3 + 0.36 * sin(u * 6 + i) * t**3)
                            + d
                            * (
                                radius
                                - 1.42 * t
                                + 0.73 * sin(t * pi)
                                + 0.28 * (1 - u * u)
                                + sign * 0.16
                                + 0.16 * cos(6 * u)
                            )
                        )
                        row.append(s.point(q, 0, 0.5 + 0.28 * u, t))
                    rows.append(row)
                s.strip(rows if sign > 0 else rows[::-1])
    for i in range((47, 28, 12, 5)[l]):
        t = rng.random()
        p = V((26 + 32 * t, 0, 64.5 + 12 * t))
        h = rng.uniform(3, 14) * (1.3 - t * 0.49)
        wood(
            [p, p - Z * h * 0.52 + V((0.25, 0, 0)), p - Z * h], [0.37, 0.19, 0.04], 2, 4
        )
    factor = 108 / max(p.z for p in s.points)
    s.points = [V((p.x, p.y, p.z * factor)) for p in s.points]
    s.hulls = [
        (V((a.x, a.y, a.z * factor)), V((b.x, b.y, b.z * factor)), r)
        for a, b, r in s.hulls
    ]
    return s


folder = out / "Wahrzeichen"
folder.mkdir(exist_ok=True)
name = "SM_Totholz"
group, lods = export(name, [giant(i) for i in range(4)], folder)
write(docs / "Wahrzeichen.json", report)
write(
    folder / "Standort.json",
    dict(
        mesh=name,
        cm=[8500, 46000, -1200],
        yaw=180,
        tip_world_z_cm=9600,
        clearance_cm=[500, 500],
        local_tunnel_centres_cm=[[1730, 0, 0], [-1730, 0, 0], [0, 1730, 0]],
    ),
)
material()
save_scene("Wahrzeichen.blend", (0, 0, 5000), 16000)
