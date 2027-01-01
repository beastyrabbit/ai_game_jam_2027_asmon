"""Separate near-field meshes. Preserve stock models and gameplay placement."""

from copy import deepcopy


def leaflet(s, p, axis, side, w, tile, weight, n=5):
    rows = []
    for t in grid(n):
        center = p + axis * t - Z * axis.length * 0.32 * t * t
        rows.append(
            [
                s.point(
                    center
                    + (side * u + Z * abs(u) * 0.34)
                    * (w * (0.04 + sin(pi * t**0.82) ** 0.72)),
                    tile,
                    0.5 + 0.36 * u,
                    t,
                    weight,
                )
                for u in (-1, 0, 1)
            ]
        )
    s.strip(rows)


def fan(seed, level):
    rng = Random(seed)
    s = Shape(level)
    # A continuous web splits into lobes along the secondary ribs.
    fine = level == 0
    for j in range(8):
        u0 = j * 0.25 - 1
        length = rng.uniform(-0.041, 0.024)
        curl = rng.uniform(-0.038, 0.017)
        split = rng.uniform(0.68, 0.92)

        def blade(t, b):
            u = u0 + 0.25 * b
            q = max(0, (t - split) / (1 - split))
            t0 = t + t**7 * (
                length + 0.021 * sin(b * pi) - 0.018 * (1 - sin(pi * b)) ** 6
            )
            pt = fan_point(t0, u)
            pt.y += 0.014 * q * q * (0.5 - b)
            pt.z += (
                0.011 * t**1.4 * sin(b * pi)
                + q**2 * (curl + 0.009 * cos(b * 5 + j))
                + 0.0025 * sin(29 * t + 18 * u) * t * sin(b * pi)
            )
            return pt

        ts = [0.065 + 0.935 * t for t in grid(18 if fine else 7)]
        s.strip(
            [
                [
                    s.point(blade(t, b), 1, (u0 + 0.25 * b + 1) / 2, t, t * t)
                    for b in reversed(grid(9 if fine else 3))
                ]
                for t in ts
            ]
        )
        for b in [0, 1] if j == 7 else [0]:
            tt = grid(15 if fine else 7)
            s.tube(
                [blade(t, b) - Z * 0.002 for t in tt],
                [
                    (0.019 if j == 4 and not b else 0.007) * (0.99 - 0.96 * t)
                    for t in tt
                ],
                6 if fine else 3,
                wind=[t * t for t in tt],
            )
        if not fine:
            continue
        for i in range(9):
            a = 0.21 + i * 0.076 + rng.uniform(-0.017, 0.017)
            tt = grid(5)
            v = [a + t**1.5 * min(0.13, 0.96 - a) for t in tt]
            s.tube(
                [blade(t, b) - Z * 0.0013 for t, b in zip(v, tt)],
                [0.0017 * (1.06 - b) for b in tt],
                3,
                wind=[t * t for t in v],
            )
        # Torn slivers that curl back from the split edge.
        for i in range(rng.randint(1, 4)):
            b = rng.random()
            p = blade(0.963, b)
            leaflet(
                s,
                p,
                V((0.035, rng.uniform(-0.019, 0.019), rng.uniform(-0.04, 0.01))),
                V((0, 1, 0)),
                rng.uniform(0.002, 0.006),
                1,
                0.93,
            )
        if j in (0, 3, 7):
            a = rng.uniform(0.51, 0.89)
            start = blade(a, 0)
            for i in range(rng.randint(2, 5)):
                length0 = rng.uniform(0.046, 0.221)

                def tendril(t):
                    return start + V(
                        (
                            0.003 * sin(11 * t + i) * t,
                            0.008 * sin(6 * t + i) * t,
                            -length0 * t,
                        )
                    )

                tt = grid(10)
                s.tube(
                    [tendril(t) for t in tt],
                    [0.0016 * (1.07 - t) for t in tt],
                    4,
                    wind=[a * a for t in tt],
                )
                for k in range(rng.randint(6, 14)):
                    t = rng.random() ** 2 * 0.94
                    d = ray(k * 2.4 + i)
                    leaflet(
                        s,
                        tendril(t),
                        d * rng.uniform(0.004, 0.014) - Z * 0.009,
                        Z.cross(d),
                        0.0025,
                        4,
                        a * a,
                        3,
                    )
    for sign in (-1, 1):
        tt = grid(14 if fine else 5)
        s.tube(
            [fan_point(0.45 * t, sign * 0.53) - Z * 0.032 * sin(pi * t) for t in tt],
            [0.021 * (1.14 - t) for t in tt],
            9 if fine else 4,
            wind=[(0.45 * t) ** 2 for t in tt],
            bark=True,
        )
    return s


def husk(level, seed):
    rng = Random(seed)
    s = library("Harz", level)
    for i in range(7):
        a = tau * i / 7 + rng.uniform(-0.12, 0.12)
        reach = rng.uniform(0.018, 0.04)
        rows = []
        for t in grid(11 if not level else 4):
            row = []
            for b in (-1, 0, 1):
                u = a + 0.24 * t + 0.39 * b * (1 - 0.91 * t**3)
                rad = (
                    0.005
                    + 0.011 * sin(1.95 * t)
                    + 0.0023 * (1 - abs(b))
                    + 0.003 * sin(5 * a) * t
                )
                row.append(
                    s.point(
                        ray(u) * rad - Z * (0.127 + t * reach),
                        0,
                        0.5 + 0.18 * b,
                        t,
                        0.48,
                    )
                )
            rows.append(row)
        s.strip(rows)
    for i in range(4):
        tt = grid(12)
        s.tube(
            [
                ray(i * 1.57 + t * 4) * (0.001 + 0.003 * sin(pi * t)) - Z * 0.131 * t
                for t in tt
            ],
            [0.00056] * len(tt),
            3,
        )
    s.wind = [
        (0.48, g, b, min(1, max(0, -v.z / 0.13)))
        for v, (_, g, b, _) in zip(s.points, s.wind)
    ]
    return s


def mantle_growth(s, seed):
    rng = Random(seed)
    for i in range(21):
        a = rng.random() * tau
        t = rng.uniform(0.05, 0.92)
        d = ray(a)
        o = V((0.038 * sin(pi * t), 0, t)) + d * 0.145 * (1.12 - 0.25 * t)
        for k in range(7):
            r = ray(a + rng.uniform(-1.28, 1.28))
            leaflet(
                s,
                o,
                r * rng.uniform(0.039, 0.108) + Z * rng.uniform(-0.064, 0.108),
                Z.cross(r),
                rng.uniform(0.006, 0.019),
                4,
                0,
            )
    return s


def sprays(seed, l):
    s = mantle(l)
    rng = Random(seed)
    for j in range(13):
        a = j * 2.4 + rng.uniform(-0.22, 0.22)
        direction = ray(a)
        end = direction * rng.uniform(0.22, 0.55) + Z * rng.uniform(-0.09, 0.39)
        mid = end * 0.54 + Z * 0.05
        s.tube([V(), mid, end], [0.029, 0.017, 0.004], 5, bark=True)
        for i in range(14 if not l else 5):
            d = ray(i * 2.4 + a)
            p = mid.lerp(end, rng.uniform(0.33, 1))
            leaflet(
                s,
                p,
                d * rng.uniform(0.06, 0.167) + Z * rng.uniform(-0.093, 0.16),
                Z.cross(d),
                rng.uniform(0.018, 0.046),
                4,
                0.31,
                4 if not l else 2,
            )
    return s


material()
# Break up the uniform cuticle and add pores at physical scale.
nt = mat.node_tree
bs = nt.nodes["Principled BSDF"]
coord = nt.nodes.new("ShaderNodeTexCoord")
noise = nt.nodes.new("ShaderNodeTexNoise")
noise.inputs["Scale"].default_value = 0.31
noise.inputs["Detail"].default_value = 6
noise.inputs["Roughness"].default_value = 0.72
nt.links.new(coord.outputs["Object"], noise.inputs[0])
bump = nt.nodes.new("ShaderNodeBump")
bump.inputs["Strength"].default_value = 0.58
bump.inputs["Distance"].default_value = 0.23
nt.links.new(noise.outputs[0], bump.inputs["Height"])
nt.links.new(bs.inputs["Normal"].links[0].from_socket, bump.inputs["Normal"])
nt.links.new(bump.outputs[0], bs.inputs["Normal"])
tint = nt.nodes.new("ShaderNodeMixRGB")
tint.blend_type = "MULTIPLY"
tint.inputs[0].default_value = 0.85
ramp = nt.nodes.new("ShaderNodeValToRGB")
ramp.color_ramp.elements[0].position = 0.24
ramp.color_ramp.elements[0].color = (0.058, 0.029, 0.012, 1)
ramp.color_ramp.elements[1].position = 0.72
ramp.color_ramp.elements[1].color = (1.34, 1.22, 1.1, 1)
nt.links.new(noise.outputs[0], ramp.inputs[0])
nt.links.new(ramp.outputs[0], tint.inputs[2])
nt.links.new(bs.inputs[0].links[0].from_socket, tint.inputs[1])
nt.links.new(tint.outputs[0], bs.inputs[0])
nt.links.new(tint.outputs[0], bs.inputs["Emission Color"])
nt.links.new(
    tint.outputs[0], next(n for n in nt.nodes if n.type == "BSDF_TRANSLUCENT").inputs[0]
)
bs.inputs["Coat Weight"].default_value = 0.14
bs.inputs["Coat Roughness"].default_value = 0.29
dest = out / "detail"
dest.mkdir(exist_ok=True)
specs = json.loads((src / "species.json").read_text())
for idx, spec in enumerate(
    specs[:3] + [next(s for s in specs if s["id"] == "Hohlstamm_1600")]
):
    items = recipe(spec)
    upgraded = []
    for j, (key, p, r, sc) in enumerate(items):
        if key in ("Faecher", "Harz", "Wulst", "Mantel"):
            label = key + str(j)
            parts[label] = list(get(key))
            if key == "Mantel":
                parts[label][:2] = [sprays(j, l) for l in range(2)]
            if key == "Faecher":
                parts[label][:2] = [fan(spec["seed"] + j, l) for l in range(2)]
            if key == "Harz":
                parts[label][:2] = [husk(l, j) for l in range(2)]
            if key == "Wulst":
                parts[label][0] = mantle_growth(deepcopy(parts[label][0]), j + idx)
            key = label
        upgraded.append((key, p, r, sc))
    if spec["id"] == "Hohlstamm_1600":
        exec((src / "collar.py").read_text())
        exec((src / "hollow.py").read_text())
        shapes = hollow_tree(upgraded)
    else:
        shapes = [assemble(upgraded, l) for l in range(3)]
        distant_shape = deepcopy(distant(spec))
        distant_shape.points = [p * spec["height"] for p in distant_shape.points]
        shapes.append(distant_shape)
    for shape in shapes if spec["number"] == 2 else shapes[:3]:
        # Preserve the trunk, roots and collision coordinates.
        top = max(p.z for p in shape.points)
        for p in shape.points:
            if p.z > spec["height"] * 0.72:
                p.z += (
                    (spec["height"] - top)
                    * (p.z - spec["height"] * 0.72)
                    / (top - spec["height"] * 0.72)
                )
    group, lods = export("SM_Nah_" + spec["id"], shapes, dest)
    group.location.x = (idx - 1) * 2500 if idx < 3 else 5200
exec((src / "attachments.py").read_text())
for kind, key in enumerate(ROOTS):
    group, _ = export(
        "SM_Nah_Wurzel_" + key, [root_fan(kind, l) for l in range(4)], dest
    )
    group.location = (5200, 0 if not kind else kind * 1450, 0)
exec((src / "bracket_material.py").read_text())
# Export only the slot. The FBX writer stores absolute paths for linked images.
mat = bpy.data.materials.new("M_Baumpilz")
group, caps = export("SM_Nah_Baumpilz", [bracket(l) for l in range(4)], dest)
mat.name = "Unused slot"
surface = bracket_material()
for ob in caps:
    ob.data.materials[0] = surface
bpy.data.materials.remove(mat)
group.location = (5200, -800, 0)
print(report, flush=True)
(docs / "nahmodelle.json").write_text(json.dumps(report, indent=2) + "\n")
save_scene("Nahmodelle.blend", (0, 0, 1100), 5600)
