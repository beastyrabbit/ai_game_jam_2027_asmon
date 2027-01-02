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
    return patch_uv(surface_mesh("Beard", vs, fs, skin("Moos")))


bpy.context.view_layer.update()
rng = Random(620)
for ob in list(sc.objects):
    if not ob.instance_collection:
        continue

    if (ob.location - eye).length > 8500:
        continue
    for obj in list(ob.instance_collection.objects):
        if not obj.name.startswith(
            (
                "SM_Dach",
                "SM_P_Ast",
                "SM_Wald",
                "SM_P_Zweig",
                "SM_Netzbogen",
                "SM_P_Schuppe",
            )
        ):
            continue
        if rng.random() < 0.15:
            continue
        for _ in range(
            30
            if obj.name.startswith("SM_Netzbogen")
            else 8
            if obj.name.startswith("SM_Wald")
            else 2
        ):
            pt = rng.choice(obj.data.vertices).co
            c = ob.matrix_world @ obj.matrix_world @ pt
            if c.z - ob.location.z < 255:
                continue
            beard_ob = place(beard(rng.randrange(3)), c)
            beard_ob.scale = (
                min((c.z - ob.location.z - 180) / 130, rng.uniform(1.65, 2.5)),
            ) * 3
