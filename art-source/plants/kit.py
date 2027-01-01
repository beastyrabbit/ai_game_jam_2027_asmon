"""Part library and recipes. All local frames point along X, with Z up."""

from math import degrees
from mathutils import Matrix

exec((src / "forms.py").read_text())
exec((src / "veil.py").read_text())
exec((src / "ground.py").read_text())
exec((src / "forest.py").read_text())
exec((src / "pond.py").read_text())


def library(key, l):
    if key == "Pilz":
        return shelf_cap(l)
    if key == "Loch":
        return pumice(l)
    if key == "Tellerblatt":
        return raft(l)
    if key == "Saum":
        return fringe(l)
    if key == "Mantel":
        return mantle(l)
    if key in ("Welle", "Moos", "Stein", "Kriecher", "Ried", "UferRanke"):
        return ground_part(key, l)
    s = Shape(l)
    n = (18, 6, 4, 3)[l]
    if key == "Schleier":
        return fronds(l)
    if key in ("Stelze", "Spinne"):
        s.root(1, 0, 1, key == "Stelze")
    elif key == "Brett":
        s.tube(
            [V((0, 0, 0.19)), V((0.098, 0, 0.083)), V((0.19, 0, -0.015))],
            [0.049, 0.032, 0.011],
            n,
            bark=True,
        )
    elif key == "Ast":
        s.tube(
            [V(), Z * 0.48 + ray(0.4) * 0.063, Z],
            [0.179, 0.152, 0.117],
            (6, 4, 3, 3)[l],
            bark=True,
        )
    elif key in ("Wulst", "Glatt"):
        ts = grid((12, 3, 2, 1)[l])
        p = [V((0.038 * sin(pi * t), 0, t)) for t in ts]
        s.tube(p, [0.16 * (1.12 - 0.25 * t) for t in ts], n, bark=True)
        if key != "Ast":
            s.hulls.append((V(), Z, 0.164))
        if l == 0:
            # Raised strips of torn bark following the trunk.
            for j in range(11):
                a = j * tau / 11
                path = []
                for t in ts:
                    axis = ray(a + 0.12 * sin(5 * t + j))
                    path.append(
                        V((0.038 * sin(pi * t), 0, t))
                        + axis * 0.155 * (1.12 - 0.25 * t)
                    )
                s.tube(
                    path, [0.007 + 0.012 * sin(pi * t) ** 0.5 for t in ts], 3, bark=True
                )
            # Narrow overlapping scales peeling away from the seams.
            rng = Random(195)
            for i in range(49):
                a = tau * (i * 0.618034 % 1)
                h = rng.uniform(0.14, 0.42)
                origin = rng.uniform(0.014, 0.956 - h)
                width = rng.uniform(0.085, 0.195)
                rows = []
                for t in grid(5):
                    row = []
                    z = origin + h * t
                    for u in (-1, 0, 1):
                        angle = (
                            a + 0.09 * sin(z * 9 + i) + width * u * (1 - 0.82 * t**3)
                        )
                        axis = ray(angle)
                        amp = 0.161 + 0.018 * (1 - abs(u)) + 0.016 * t**3
                        pt = V(
                            (0.038 * sin(pi * z), 0, z + 0.009 * sin(u * 3 + i))
                        ) + axis * amp * (1.12 - 0.25 * z)
                        row.append(
                            s.point(pt, 0, (0.37 * i % 0.73) + 0.072 * (1 + u), z)
                        )
                    rows.append(row)
                s.strip(rows)
        if key == "Glatt" and l < 2:
            ts = grid((8, 4)[l])
            s.tube(
                [Z * (t - 0.5) * 0.37 for t in ts],
                [0.185 * (0.38 + 0.68 * sin(t * pi) ** 0.56) for t in ts],
                (17, 7)[l],
                bark=True,
            )
        if key == "Wulst":
            s.joint(p[0], Z, 0.183)
            if l == 0:
                s.joint(V((0.038, 0, 0.51)), Z, 0.154)
    elif key == "Faecher":
        s.fan()
    elif key == "Segel":
        s.sail()
    elif key == "Harz":
        s.tube([V(), -Z * 0.13], [0.0016, 0.001], 3, wind=[0.48, 0.48])
        if l == 0:
            s.tube([-Z * 0.126, -Z * 0.131, -Z * 0.137], [0.002, 0.007, 0.008], 6)
        ts = grid((11, 4, 3, 2)[l])
        s.tube(
            [-Z * (0.13 + 0.044 * t) for t in ts],
            [0.015 * (0.12 + sin(pi * t**1.26) ** 0.73) for t in ts],
            (14, 5, 4, 3)[l],
            2,
            [0.48] * len(ts),
        )
        if l == 0:
            for j in range(6):
                ts = grid(7)
                s.tube(
                    [
                        ray(j * tau / 6 + t * 0.36)
                        * 0.015
                        * (0.12 + sin(pi * t**1.26) ** 0.73)
                        - Z * (0.13 + 0.044 * t)
                        for t in ts
                    ],
                    [0.00092 * (1.09 - t) for t in ts],
                    3,
                )
        # Alpha is distance along the suspension. The whole amber pod swings together.
        s.wind = [
            (0.48, g, b, min(1, max(0, -v.z / 0.13)))
            for v, (_, g, b, _) in zip(s.points, s.wind)
        ]
    elif key == "Bart":
        for i in range((5, 3, 2, 1)[l]):
            ts = grid((6, 4, 3, 2)[l])
            s.strip(
                [
                    [
                        s.point(
                            V(
                                (
                                    0.02 * sin(8 * t + i)
                                    + 0.021 * i
                                    + 0.009 * u * (1 - t * 0.9),
                                    0.012 * cos(i + t * 4),
                                    -t * (0.19 + 0.07 * sin(i * 2)),
                                )
                            ),
                            1,
                            u,
                            t,
                            t,
                        )
                        for u in (0, 1)
                    ]
                    for t in ts
                ]
            )
    elif key not in ("Kelch", "Feder", "Lanze"):
        return extra(key, l)
    else:

        def point(t, u):
            w = sin(pi * t) ** 0.72
            if key == "Kelch":
                return V(
                    (
                        0.158 * t + 0.145 * sin(pi * t) ** 0.86 + 0.194 * t**5,
                        0.172 * u * (0.11 + 0.89 * sin(2.25 * t)),
                        0.62 * t + 0.074 * u * u * t - 0.052 * t**7,
                    )
                )
            if key == "Feder":
                return V(
                    (
                        0.72 * t,
                        0.156 * u * w * (0.83 + 0.17 * cos(14 * pi * t)),
                        1.37 * t - 0.55 * t**3 - 0.065 * abs(u) * w,
                    )
                )
            if key == "Lanze":
                return V(
                    (
                        0.72 * t * t,
                        0.154 * u * w,
                        0.89 * t - 0.32 * t**4 + 0.083 * u * u * w,
                    )
                )
            raise ValueError(key)

        rows = (
            (42, 14, 7, 3)
            if key == "Feder"
            else (19, 9, 5, 3)
            if key == "Kelch"
            else (13, 6, 4, 2)
        )
        s.strip(
            [
                [
                    s.point(
                        point(t, 2 * u - 1), 3 if key == "Feder" else 1, u, t, t * t
                    )
                    for u in grid((4, 2, 2, 1)[l])
                ]
                for t in [0.008 + 0.984 * k for k in grid(rows[l])]
            ]
        )
        if key == "Feder" and not l:
            steps = grid(24)
            s.tube(
                [point(t, 0) for t in steps],
                [0.014 * (1.07 - t) for t in steps],
                4,
                8,
                wind=[t * t for t in steps],
            )
    return s


parts = {}


def get(key):
    if key not in parts:
        parts[key] = [library(key, l) for l in range(4)]
    return parts[key]


def assemble(items, l):
    s = Shape(l)
    for key, p, rotation, scale in items:
        m = rotation @ Matrix.Diagonal(scale)
        base = get(key)[l]
        start = len(s.points)
        s.points.extend(p + m @ x for x in base.points)
        s.uv.extend(base.uv)
        s.wind.extend(base.wind)
        s.faces.extend(tuple(start + i for i in face) for face in base.faces)
        s.hulls.extend(
            (p + m @ x, p + m @ y, r * max(scale.x, scale.y)) for x, y, r in base.hulls
        )
    return s


def recipe(spec):
    rng = Random(spec["seed"])
    items = []
    crown = spec["crown"]
    form = spec["branches"]
    width = spec["width"]
    small = crown in ("Segel", "Rosette")

    def put(key, p, yaw=0, scale=(1, 1, 1), pitch=0, roll=0):
        rot = (
            Matrix.Rotation(yaw, 3, "Z")
            @ Matrix.Rotation(-pitch, 3, "Y")
            @ Matrix.Rotation(roll, 3, "X")
        )
        items.append((key, p, rot, V(scale)))
        return rot

    def branch(a, b, r, key="Ast"):
        delta = b - a
        from math import atan2, hypot

        put(
            key,
            a,
            atan2(delta.y, delta.x),
            (r, r, delta.length),
            -atan2(hypot(delta.x, delta.y), delta.z),
        )

    if spec["number"] in (2, 8, 9):
        old_tree(spec, put, branch, rng)
    elif spec["number"] == 5:
        veil(spec, put, branch, rng)
    elif spec["number"] not in (1, 11):
        compose(spec, put, branch, rng)
    else:
        rootheight = 0.155 if spec["height"] == 12 else 0.183
        for i in range(5):
            a = tau * i / 5 + rng.uniform(-0.11, 0.11)
            put(spec["root"], V(), a, (rng.uniform(0.84, 1.14), 1, rootheight / 0.183))
        o = Z * rootheight
        count = 1 if small else 3
        lean = {
            "Rueck": [-0.018, -0.044, -0.087],
            "Bogen": [0.012, 0.041, 0.08],
            "Knie": [-0.055, 0.046, 0.179],
            "Gerade": [0, 0, 0],
        }[spec["stem"]]
        tips = []
        for i in range(count):
            end = o + V(
                (
                    lean[i] if not small else lean[-1] * 0.43,
                    0.021 * sin(i * 3 + 1),
                    0.23 if not small else 0.163,
                )
            )
            branch(o, end, (0.303 - 0.065 * i) if not small else 0.157, spec["bark"])
            o = end
            tips.append(o)
        heads = [(o, 1)]
        if form in ("Gabel", "Kandelaber"):
            heads = []
            for i in range(2 if form == "Gabel" else 4):
                q = (
                    o
                    + ray(i * 2.7) * (0.29 if not small else 0.17)
                    + Z * (0.26 - 0.102 * i)
                )
                branch(o, q, 0.086)
                heads.append((q, 0.73 - 0.056 * i))
        if form == "Etagen":
            heads = [(o, 0.68), (tips[1] if not small else o - Z * 0.131, 1.11)]
        for p, k in heads:
            if crown == "Schirm":
                for i in range(5):
                    a = tau * i / 5 + rng.uniform(-0.055, 0.055) + spec["seed"] * 0.52
                    size = k * width * rng.uniform(0.91, 1.12)
                    scale = V((size, size, k))
                    rot = put(
                        spec["leaf"],
                        p,
                        a,
                        scale,
                        0.122 * cos(a + spec["seed"]),
                        rng.uniform(-0.095, 0.095),
                    )
                    if spec["fruit"] != "Ohne":
                        for j in range(3):
                            t = 0.69282
                            u = (0, -0.5, 0.5)[j]
                            # Match the membrane at the chosen rib.
                            loc = fan_point(t, u)
                            drop = k * rng.uniform(0.68, 1.42)
                            r = drop * (0.86 if j == 0 else rng.uniform(0.48, 0.69))
                            put(
                                spec["fruit"],
                                p + rot @ Matrix.Diagonal(scale) @ loc,
                                a,
                                (r, r, drop),
                            )
            elif crown == "Segel":
                for i in range(3):
                    size = (
                        k
                        * (
                            [0.48, 0.28, 0.42]
                            if form == "Breit"
                            else [0.69, 0.49, 0.41]
                        )[i]
                    )
                    a = tau * i / 3 + {
                        "Breit": -0.49,
                        "Bogen": 0.27,
                        "Schmal": 0.09,
                    }.get(form, 0.28)
                    put(
                        spec["leaf"],
                        p,
                        a,
                        (size * width * (1, 1.43, 1.55)[i], size, size),
                        (-0.16, -0.34, -0.28)[i]
                        if form == "Breit"
                        else (0, -0.29, -0.35)[i],
                    )
            else:
                levels = 4 if form in ("Turm", "Fahne") else 1
                for j in range(levels):
                    pivot = p - Z * (0.148 * j if not small else 0.062 * j)
                    count = 7 if form != "Fahne" else 3
                    for i in range(count):
                        a = (
                            i * tau / count + 0.54 * j
                            if form != "Fahne"
                            else i * 0.69 - 0.66
                        )
                        length = (
                            k
                            * (0.48 + 0.12 * j if levels > 1 else 0.94)
                            * rng.uniform(0.86, 1.12)
                        )
                        pitch = {
                            "Kranz": -0.52,
                            "Stern": -0.45,
                            "Turm": 0.35,
                            "Knie": -0.24,
                        }.get(form, 0)
                        put(
                            spec["leaf"],
                            pivot,
                            a,
                            (length * width, length, length),
                            pitch + 0.11 * sin(i * 7),
                            0.12 * sin(a),
                        )
                        if spec["growth"] != "Ohne" and i % 2 == 0:
                            put(
                                spec["growth"],
                                pivot
                                + ray(a) * length * width * 0.24
                                + Z * length * 0.18,
                                a,
                                (k, k, k * 1.63),
                            )
    if spec.get("variant"):
        items = reshape(spec, items)
    pts = assemble(items, 0).points
    if spec["number"] >= 21:
        extent = max(max(p[i] for p in pts) - min(p[i] for p in pts) for i in range(3))
        factor = spec["height"] / extent
    else:
        factor = spec["height"] / max(p.z for p in pts)
    return [(key, p * factor, r, scale * factor) for key, p, r, scale in items]


def fan_point(t, u):
    w = 0.613 * t * (1 + 0.13 * sin(pi * t))
    x = (
        t
        - 0.192 * t**3 * u * u
        + t**5
        * (
            0.005 * cos(8 * pi * u)
            + 0.014 * sin(21 * u)
            + 0.006 * sin(56 * u)
            - 0.062 * max(0, 1 - abs(u - 0.333) * 16)
        )
    )
    z = 0.157 * sin(t * 2.48) - 0.036 * t * u * u + 0.003 * t * cos(8 * pi * u)
    return V((0.46 * x, 0.46 * w * u, z))


def transform(item):
    key, p, m, scale = item
    roll, pitch, yaw = m.to_euler("XYZ")
    motion = {}
    if key in ("Harz", "Schleier", "Segel", "Faecher"):
        motion = dict(pivot_cm=[round(x * 100, 4) for x in (p.x, -p.y, p.z)], kind=key)
        if key == "Harz":
            motion.update(suspension_cm=round(scale.z * 13, 4), anchor_weight=0.48)
    return dict(
        **motion,
        mesh="SM_P_" + key,
        cm=[round(x * 100, 4) for x in (p.x, -p.y, p.z)],
        yaw=round(-degrees(yaw), 5),
        pitch=round(-degrees(pitch), 5),
        roll=round(degrees(roll), 5),
        scale=[round(x, 6) for x in scale],
    )


def write(path, data):
    path.write_text(json.dumps(data, ensure_ascii=False, indent=1) + "\n")


def discard(group):
    for ob in [
        *group.children,
        *[x for x in scene.objects if x.name.startswith("UCX_" + group.name + "_")],
        group,
    ]:
        bpy.data.objects.remove(ob, do_unlink=True)


def tris(s):
    return sum(len(f) - 2 for f in s.faces)


def distant(spec):
    if spec["number"] in (2, 8, 9):
        return far_forest(spec)
    if spec["number"] == 5:
        # Keep the trunk and one strip cluster per scaffold offshoot.
        items = [
            x for x in recipe(spec) if x[0] in ("Stelze", "Glatt", "Schleier", "Ast")
        ]
        low = assemble(items, 3)
        low.hulls.clear()
        height = max(p.z for p in low.points)
        low.points = [p / height for p in low.points]
        return low
    if spec["number"] not in (1, 11):
        items = recipe(spec)
        # Keep structural pieces and thin the repeating accents at distance.
        thin = (
            "Bart",
            "Harz",
            "Funke",
            "Knospe",
            "Schuppe",
            "Polster",
            "Feder",
            "Welle",
            "Moos",
        )
        items = [x for i, x in enumerate(items) if x[0] not in thin or i % 2 == 0]
        low = assemble(items, 3)
        low.hulls.clear()
        height = max(p.z for p in low.points)
        low.points = [p / height for p in low.points]
        return low
    # One low silhouette per family. No capsule strings or extra branches.
    s = Shape(3)
    small = spec["crown"] in ("Segel", "Rosette")
    height = 0.39 if small else 0.85
    o = V((0.075, 0, height))
    s.tube([Z * 0.14, Z * 0.47 * height, o], [0.04, 0.032, 0.02], 4)
    for i in range(5):
        d = ray(tau * i / 5)
        s.tube(
            [Z * 0.15, d * 0.132 + Z * 0.095, d * 0.175 - Z * 0.015],
            [0.022, 0.018, 0.009],
            3,
        )
    count = 3 if spec["crown"] == "Segel" else 5
    scale = {
        "Segel": 0.62,
        "Rosette": 0.88,
        "Kamm": 0.79,
        "Trichter": 0.68,
        "Schirm": 1,
    }[spec["crown"]]
    cap = assemble(
        [
            (spec["leaf"], o, Matrix.Rotation(tau * i / count, 3, "Z"), V((scale,) * 3))
            for i in range(count)
        ],
        3,
    )
    base = len(s.points)
    s.points.extend(cap.points)
    s.faces.extend(tuple(base + i for i in face) for face in cap.faces)
    s.wind.extend(cap.wind)
    s.uv.extend(cap.uv)
    top = max(p.z for p in s.points)
    s.points = [p / top for p in s.points]
    return s


def run():
    from copy import deepcopy

    specs = json.loads((src / "species.json").read_text())
    for name in ("parts", "far"):
        (out / name).mkdir(exist_ok=True)
    records = {}
    far = {}
    library_stats = {}
    models = []
    for spec in specs:
        fam = spec["family"]
        if fam not in far:
            far[fam] = distant(spec)
        items = recipe(spec)
        shapes = [assemble(items, l) for l in range(3)]
        proxy = deepcopy(far[fam])
        height = max(p.z for p in shapes[0].points)
        proxy.points = [p * height for p in proxy.points]
        shapes.append(proxy)
        name = "SM_" + spec["id"]
        record = dict(
            family=fam,
            height_cm=round(height * 100, 3),
            area=spec["area"],
            number=spec["number"],
            color=spec["color"],
            parts=[transform(item) for item in items],
            far="SM_F_" + fam,
        )
        records[name] = record
        library_stats[name] = dict(
            parts=len(items), triangles=[tris(s) for s in shapes], family=fam
        )
        if spec["combined"]:
            group, lods = export(name, shapes, out)
            models.append(lods[0])
        else:
            models.append(shapes[0].mesh(name + "_source", 100))
            for level in (1, 2):
                preview = shapes[level].mesh(name + "_preview" + str(level), 100)
                preview.data.use_fake_user = True
                bpy.data.objects.remove(preview, do_unlink=True)

    for key in ("Ried", "UferRanke"):
        get(key)
    for key, shapes in parts.items():
        group, lods = export("SM_P_" + key, shapes[:3], out / "parts")
        if key in ("Ried", "UferRanke", "Moos", "Kriecher", "Stein"):
            for ob in lods:
                ob.data.use_fake_user = True
        discard(group)
    for fam, shape in far.items():
        group, lods = export("SM_F_" + fam, [shape], out / "far")
        discard(group)
    (out / "plants.json").write_text(
        json.dumps(records, ensure_ascii=False, separators=(",", ":")) + "\n"
    )
    write(docs / "models.json", report)
    write(docs / "species.json", library_stats)
    material()
    for i, ob in enumerate(models):
        anchor = ob.parent or ob
        anchor.location = V(((i % 5 - 2) * 3400, (i // 5) * 3600, 0))
        for obj in scene.objects:
            if obj.name.startswith("UCX_" + anchor.name + "_"):
                obj.location = anchor.location
    save_scene("Pflanzen.blend", (0, 7200, 300), 18000)
    if "render" in sys.argv:
        exec(
            (src / "render.py").read_text(), dict(globals(), models=models, specs=specs)
        )


def save_scene(filename, center, distance):
    bpy.ops.object.select_all(action="DESELECT")
    for screen in bpy.data.screens:
        for area in screen.areas:
            for space in area.spaces:
                if space.type == "FILE_BROWSER" and space.params:
                    space.params.directory = b"/" * 512
                    space.params.directory = b"//"
                if space.type == "VIEW_3D":
                    space.clip_end = 90000
                    space.region_3d.view_distance = distance
                    space.region_3d.view_location = center
                    space.shading.color_type = "TEXTURE"
    bpy.ops.wm.save_as_mainfile(
        filepath=str(src / filename), compress=False, relative_remap=False
    )


report = {}
if "grovepack" in sys.argv:
    exec((src / "hain/pack.py").read_text())
    raise SystemExit(0)
if "bank" in sys.argv:
    exec((src / "rail.py").read_text())
    bank_scene()
elif "sunsites" in sys.argv:
    exec((src / ("schirm/attachments.py" if "compact" in sys.argv else "schirm/sites.py")).read_text())
elif "sunshade" in sys.argv:
    exec((src / "schirm/build.py").read_text())
elif "timber" in sys.argv:
    exec((src / "timber/build.py").read_text())
elif "canopies" in sys.argv:
    exec((src / "living/export_canopies.py").read_text())
elif "grove" in sys.argv:
    exec((src / "living/grove.py").read_text())
elif "living" in sys.argv:
    exec((src / "living/export.py").read_text())
elif "hosts" in sys.argv:
    exec((src / "living/hosts.py").read_text())
elif "benchmark" in sys.argv:
    exec((src / "benchmark/export.py").read_text())
elif "detail" in sys.argv:
    exec((src / "detail.py").read_text())
elif "variety" in sys.argv:
    exec((src / "variety.py").read_text())
elif "drift" in sys.argv:
    exec((src / "drift.py").read_text())
elif "giant" in sys.argv:
    exec((src / "giant.py").read_text())
elif "air" in sys.argv:
    exec((src / "air.py").read_text())
elif "fall" in sys.argv:
    exec((src / "fall.py").read_text())
else:
    run()
