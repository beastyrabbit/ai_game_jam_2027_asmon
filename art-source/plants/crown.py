"""Local branches in metres, randomised assembly in Unreal cm. Four matching LODs."""

from math import degrees


def twig(s, path, radii, sides):
    start = len(s.points)
    s.tube(path, radii, sides, bark=True)
    for i in range(start, len(s.points)):
        u, v = s.uv[i]
        s.uv[i] = (0.5 * u, 2 * v - 1)


def fork(kind, lod):
    s = Shape(lod)
    rng = Random(81 + kind)
    n = (10, 7, 5, 3)[lod]
    bend = (0.42, -0.45, 0.14)[kind]
    lift = (0.68, 1.42, 0.27)[kind]
    stem = [
        V((0, 0, 0)),
        V((0.47, bend * 0.35, 0.27)),
        V((1.12, bend * 0.21, 0.38 * lift)),
        V((1.84, bend, 0.71 * lift)),
        V((2.44, bend * 0.84, lift)),
    ]
    twig(s, stem, [0.19, 0.175, 0.132, 0.087, 0.046], n)
    sites = []
    for j in range(5):
        a = stem[1 + j % 4]
        side = (-1) ** j
        d = V(
            (
                rng.uniform(0.43, 0.88),
                side * rng.uniform(0.49, 1.13),
                rng.uniform(-0.42, 0.78),
            )
        )
        b = a + d * 0.53 + V((0.11, -0.1 * side, 0.17))
        c = a + d
        twig(s, [a, b, c], [0.085 if j < 3 else 0.054, 0.043, 0.013], max(3, n - 2))
        e = b + V((0.63, -side * 0.22, rng.uniform(0.08, 0.75)))
        twig(
            s,
            [b, b.lerp(e, 0.53) + V((0, 0.1, 0.07)), e],
            [0.045, 0.025, 0.009],
            max(3, n - 3),
        )
        sites.extend([(c, 0.86 * side), (e, -0.28 * side)])
    return s, sites


def spray(kind, lod):
    rng = Random(167 + kind)
    s = Shape(lod)
    for j in range(3):
        a = (j - 1) * 1.12 + rng.uniform(-0.24, 0.24)
        d = ray(a)
        side = Z.cross(d)
        tip = d * rng.uniform(0.7, 1.04) + Z * (
            rng.uniform(-0.39, 0.51) + (0.14, -0.38, 0.36)[kind]
        )
        mid = tip * 0.54 + Z * 0.15
        twig(s, [V(), mid, tip], [0.019, 0.011, 0.003], (6, 4, 3, 3)[lod])
        for i in range(11):
            f = 0.14 + 0.086 * i
            p = V().lerp(mid, 2 * f) if f < 0.5 else mid.lerp(tip, 2 * f - 1)
            h = a + (-1) ** i * (1.46 - 1.09 * f + rng.uniform(-0.23, 0.23))
            direction = ray(h)
            across = Z.cross(direction)
            typ = (i + j + kind) % 3
            length = rng.uniform(0.42, 0.79) * (1 - 0.26 * f)
            width = length * (0.19, 0.29, 0.135)[typ]
            rise = rng.uniform(-0.18, 0.59) + 0.3 * f
            twist = rng.uniform(-0.83, 0.83)
            curl = rng.uniform(0.26, 0.69)
            age = min(3, max(1, int(1 + 2.6 * f + rng.uniform(-0.76, 0.58))))
            if lod == 2 and i % 3 == 1 or lod == 3 and i not in (1, 4, 7, 10):
                continue
            steps = (12, 5, 3, 2)[lod]
            cols = (-1, -0.51, -0.045, 0, 0.045, 0.51, 1) if not lod else (-1, 0, 1)
            size = (1, 1.06, 1.29, 1.64)[lod]
            rows = []
            for t in grid(steps):
                q = p + length * (
                    direction * t
                    + Z * (rise * t - curl * t * t + 0.115 * sin(pi * t))
                    + across * (0.087 * sin(4 * t + i) * t)
                )
                w = (
                    width
                    * size
                    * (
                        0.018
                        + sin(pi * t ** (0.72, 1.23, 0.94)[typ])
                        ** (0.8, 0.58, 0.94)[typ]
                    )
                )
                row = []
                for b in cols:
                    edge = b * (1 + 0.092 * sin(37 * t + i + b) * abs(b) ** 3)
                    z = (
                        twist * edge * (t + 0.25)
                        + 0.24 * abs(b)
                        + 0.145 * b * b
                        + (0.044 * (1 - t) if b == 0 else 0)
                        + 0.083 * sin(16 * t + j) * b * b
                    )
                    pos = q + w * (edge * across + z * Z)
                    u = (age + 0.5 + 0.475 * b) / 4
                    idx = s.point(pos, 4, 0, 0, t**1.45 * (0.63, 0.63, 0.39, 0.34)[lod])
                    s.uv[idx] = (u, 0.016 + 0.968 * t)
                    row.append(idx)
                rows.append(row)
            for k, (a0, a1) in enumerate(zip(rows, rows[1:])):
                for col in range(len(cols) - 1):
                    quad = (a0[col], a1[col], a1[col + 1], a0[col + 1])
                    if not lod and (
                        (i % 5 == 1 and k == 6 and col == 1)
                        or (i % 4 == 0 and k == 8 and col == 5)
                    ):
                        # Leave a small irregular opening inside the quad.
                        rim = []
                        for h in range(8):
                            angle = h * pi / 4
                            x = 0.5 + 0.31 * cos(angle)
                            y = 0.5 + 0.23 * sin(angle) * (1 + 0.18 * cos(3 * angle))
                            weights = (
                                (1 - x) * (1 - y),
                                x * (1 - y),
                                x * y,
                                (1 - x) * y,
                            )
                            pos = sum(
                                (s.points[v] * w for v, w in zip(quad, weights)), V()
                            )
                            idx = s.point(
                                pos,
                                4,
                                0,
                                0,
                                sum(s.wind[v][0] * w for v, w in zip(quad, weights)),
                            )
                            s.uv[idx] = tuple(
                                sum(s.uv[v][axis] * w for v, w in zip(quad, weights))
                                for axis in range(2)
                            )
                            rim.append(idx)
                        for h in range(4):
                            c = quad[h]
                            s.faces.extend(
                                [
                                    (c, quad[(h + 1) % 4], rim[(2 * h + 6) % 8]),
                                    (c, rim[(2 * h + 6) % 8], rim[(2 * h + 5) % 8]),
                                    (c, rim[(2 * h + 5) % 8], rim[(2 * h + 4) % 8]),
                                ]
                            )
                    else:
                        s.faces.append(quad)
    return s


def layout(sockets, seed):
    rng = Random(seed)
    result = []

    def add(name, p, yaw, k):
        result.append(
            dict(
                mesh=name,
                cm=[round(x * 100, 4) for x in (p.x, -p.y, p.z)],
                yaw=round(-degrees(yaw), 5),
                scale=round(k, 6),
            )
        )

    seats = [
        (0, 0, 14.31, 0.53, 0.73),
        (0, 0, 13.95, 2.7, 0.74),
        (0.04, 0, 13.42, -1.23, 0.91),
        (0.04, 0, 12.74, 1.47, 1.17),
    ]
    for sign in (-1, 1):
        for x, y, z, a, k in [
            (2.13, -0.14, 12.16, -1.32, 0.94),
            (3.36, -0.13, 12.61, 1.12, 1.07),
            (4.36, -0.1 - sign * 0.17, 13.39, -0.18, 0.86),
            (3.86, -0.13, 12.99, -0.92, 0.74),
            (1.24, -0.26, 11.31, 1.83, 0.84),
        ]:
            seats.append((sign * x, y, z, a if sign > 0 else pi - a, k))
    for j, (x, y, z, a, k) in enumerate(seats):
        kind = (j + seed) % 3
        p = V((x, y, z))
        a += rng.uniform(-0.21, 0.21)
        k *= rng.uniform(0.91, 1.09)
        add("SM_Nah_Ast" + str(kind), p, a, k)
        for q, b in sockets[kind]:
            point = p + Matrix.Rotation(a, 3, "Z") @ q * k
            add(
                "SM_Nah_Laub" + str(rng.randrange(3)),
                point,
                a + b + rng.uniform(-0.56, 0.56),
                rng.uniform(0.78, 1.26) * k,
            )
    return result


def crown_exports():
    global mat
    mat = bpy.data.materials.new("M_Krone")
    sockets = []
    for kind in range(3):
        branches = [fork(kind, l) for l in range(4)]
        sockets.append(branches[0][1])
        for prefix, shapes, y in [
            ("Ast", [s for s, _ in branches], -1350),
            ("Laub", [spray(kind, l) for l in range(4)], -1760),
        ]:
            group, _ = export("SM_Nah_" + prefix + str(kind), shapes, dest)
            group.location = (4800 + kind * 480, y, 0)
    recipes = [layout(sockets, seed) for seed in range(3)]
    (dest / "Krone.json").write_text(json.dumps(recipes, indent=2) + "\n")
    mat.use_nodes = True
    nodes = mat.node_tree.nodes
    wire = mat.node_tree.links.new
    tex = nodes.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.load("../export/plants/detail/T_Krone.png")
    tex.image.pack()
    tex.image.filepath_raw = "//../export/plants/detail/T_Krone.png"
    for pack in tex.image.packed_files:
        pack.filepath = tex.image.filepath
    bs = nodes.get("Principled BSDF")
    bs.inputs["Roughness"].default_value = 0.73
    wire(tex.outputs[0], bs.inputs[0])
    light = nodes.new("ShaderNodeBsdfTranslucent")
    wire(tex.outputs[0], light.inputs[0])
    attr = nodes.new("ShaderNodeVertexColor")
    attr.layer_name = "Wind"
    split = nodes.new("ShaderNodeSeparateColor")
    wire(attr.outputs[0], split.inputs[0])
    weight = nodes.new("ShaderNodeMath")
    weight.operation = "MULTIPLY"
    weight.inputs[1].default_value = 0.43
    wire(split.outputs[1], weight.inputs[0])
    mix = nodes.new("ShaderNodeMixShader")
    wire(weight.outputs[0], mix.inputs[0])
    wire(bs.outputs[0], mix.inputs[1])
    wire(light.outputs[0], mix.inputs[2])
    wire(mix.outputs[0], nodes.get("Material Output").inputs[0])
