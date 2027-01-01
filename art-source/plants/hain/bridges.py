"""Bent wood, trailing moss tassels and cushions. Geometry in local cm."""


def strand(vs, fs, centres, widths, sides):
    offset = len(vs)
    for i, (p, w) in enumerate(zip(centres, widths)):
        direction = (
            centres[min(len(centres) - 1, i + 1)] - centres[max(0, i - 1)]
        ).normalized()
        u = direction.cross(V((0, 1, 0))).normalized()
        v = direction.cross(u)
        for j in range(sides):
            a = j * 2 * pi / sides
            vs.append(
                p + (u * cos(a) + v * sin(a)) * w * (1 + 0.11 * sin(5 * a + i * 0.5))
            )
            if i:
                k = offset + i * sides
                l = (j + 1) % sides
                fs.append((k + j - sides, k + l - sides, k + l, k + j))
    fs.extend(
        [
            tuple(offset + j for j in reversed(range(sides))),
            tuple(len(vs) - sides + j for j in range(sides)),
        ]
    )


@lru_cache(None)
def beard(n):
    rr = Random(311 + n)
    vs = []
    fs = []
    for j in range(24):
        x = rr.uniform(-25, 25)
        y = rr.uniform(-7, 7)
        length = rr.uniform(23, 125) * (1 - abs(x) / 49)
        strand(
            vs,
            fs,
            [
                V((x + 3 * sin(i + j), y + 2 * cos(i + j), 6 - length * i / 7))
                for i in range(8)
            ],
            [rr.uniform(0.7, 1.9) * (1 - i / 9) for i in range(8)],
            4,
        )
    return surface_mesh("Beard", vs, fs, skin("Moos"))


def bridge(start, end, rise):
    x, y = start
    u, v = end
    p = V((x, y, height(x, y) - 0.18)) * 100
    q = V((u, v, height(u, v) - 0.18)) * 100
    vs = []
    fs = []
    for j in range(5):
        spine = []
        widths = []
        for i in range(35):
            t = i / 34
            arc = sin(pi * t)
            w = 24 if j == 0 else 6
            a = t * 10 + j * 1.6
            c = p.lerp(q, t) + V(
                (
                    8 * sin(t * 9),
                    sin(a) * (25 if j else 5),
                    rise * arc + cos(a) * (22 if j else 6),
                )
            )
            spine.append(c)
            widths.append(w * (1.22 - 0.48 * t))
            if j == 0 and 2 < i < 32:
                if rise > 80:
                    ob = place(beard(i % 3), c + V((0, 12, -10)))
                    ob.scale = (0.83,) * 3
                ob = place(bpy.data.meshes["rock_moss_set_012"], c + V((0, 0, 15)))
                ob.scale = (0.29, 0.21, 0.19)
                ob.rotation_euler.z = i
        strand(vs, fs, spine, widths, 13 if j == 0 else 7)
    place(surface_mesh("Bridge", vs, fs, woods["Netzbogen"]))


for args in [
    ((-6.7, 8), (-2.51, 10), 174),
    ((-8, 8), (-7, -3), 138),
    ((-14, -10), (-7, -3), 54),
    ((6.7, 9), (13, 1), 144),
    ((13, 1), (17, -12), 58),
    ((-15, 9), (-8, 8), 52),
    ((-14, -10), (-6, -15), 129),
]:
    bridge(*args)
bpy.context.view_layer.update()
rng = Random(620)
for ob in list(sc.objects):
    if not ob.instance_collection or not ob.name.startswith(("Schirm", "Netzbogen")):
        continue

    for obj in list(ob.instance_collection.objects):
        if not obj.name.startswith(("SM_Dach", "SM_P_Ast")):
            continue
        if rng.random() < 0.15:
            continue
        pt = obj.data.vertices[len(obj.data.vertices) // 2].co
        c = ob.matrix_world @ obj.matrix_world @ pt
        if c.z < 360:
            continue
        beard_ob = place(beard(rng.randrange(3)), c)
        beard_ob.scale = (rng.uniform(1.3, 2.1),) * 3

# Check the actual low vertices, including supports of arches.
bpy.context.view_layer.update()
for ob in sc.collection.objects:
    if ob.instance_collection:
        meshes = [
            (child.data, ob.matrix_world @ child.matrix_world)
            for child in ob.instance_collection.objects
        ]
    elif (
        ob.name.startswith(("Bridge", "Beard", "rock_moss", "SM_Auf_"))
        and not ob.hide_render
    ):
        meshes = [(ob.data, ob.matrix_world)]
    else:
        continue
    gap = 99
    for data, t in meshes:
        a = np.empty(3 * len(data.vertices), "f")
        data.vertices.foreach_get("co", a)
        m = np.array(t)
        v = (a.reshape(-1, 3) @ m[:3, :3].T + m[:3, 3]) / 100
        x, y, z = v[v[:, 2] < 2.65].T
        if len(z):
            gap = min(
                gap,
                np.min(
                    np.minimum(
                        np.minimum(
                            abs(x - (2.2 - 3.1 * np.sin(y * 0.116))) * 0.94 - 1.28,
                            np.hypot(x - 3, y + 1) - 3.36,
                        ),
                        abs(x - (2.3 - 0.18 * y)) * 0.98 - 0.86,
                    )
                ),
            )
    assert gap >= 0, (ob.name, gap)
