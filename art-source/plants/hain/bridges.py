exec((src / "hain/beards.py").read_text())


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
                if i % 2 == 0:
                    ob = place(beard(i % 3), c + V((0, 12, -10)))
                    ob.scale = (0.83,) * 3
                ob = place(cushion()[0], c + V((0, 0, 21 - 8 * t)))
                ob.scale = (0.68, 0.71, 0.83)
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
