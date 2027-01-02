"""Blender source, master and skeletal sample. Load only the local scratch cache from sculpt03."""

from pathlib import Path
import sys, pickle, json
import bpy, numpy as np

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parent / "lib"), str(here.parent / "beetles")]
import blkit as bk, meshkit as mk, rigkit, runner, delivery, elder02

args = sys.argv[sys.argv.index("--") + 1 :]
folder = Path(args[0]).resolve()
layered = "04" in args
model = "Runner04" if layered else "Runner03"
if layered and "publish" in args:
    raise ValueError("Keep the 04 work files outside the export.")
out = folder / model
out.mkdir(exist_ok=True)
scene = bk.reset()
with (folder / "master.pkl").open("rb") as f:
    pieces = pickle.load(f)
names = list(dict.fromkeys([p.mat for p in pieces] + ["Moss"]))


def unit(x):
    return x / np.maximum(np.linalg.norm(x, axis=-1, keepdims=True), 1e-8)


def master():
    for i, p in enumerate(pieces):
        a, b = p.high.shape[:2]
        ix = np.arange(a * b, dtype="i").reshape(a, b)[:-1, :-1].ravel()
        q = ix[:, None] + np.array([0, b, b + 1, 1], dtype="i")
        if p.sign:
            q = q[:, ::-1]
        me = bpy.data.meshes.new(p.chart.name)
        me.vertices.add(a * b)
        me.vertices.foreach_set("co", p.high.ravel())
        me.loops.add(len(q) * 4)
        me.loops.foreach_set("vertex_index", q.ravel())
        me.polygons.add(len(q))
        me.polygons.foreach_set("loop_start", np.arange(0, len(q) * 4, 4, dtype="i"))
        me.update(calc_edges=True)
        ob = bpy.data.objects.new("%03d_" % i + p.chart.name, me)
        scene.collection.objects.link(ob)
    scene.render.filepath = "//"
    print("High", sum(2 * len(o.data.polygons) for o in scene.objects), flush=True)
    bpy.data.libraries.write(
        str(folder / (model + "High.blend")), {scene}, path_remap="NONE", compress=True
    )


detail = {
    "Moss": (4.7, 0.106),
    "Skin": (17, 0.059),
    "Horn": (21, 0.027),
    "Joint": (19, 0.034),
    "Membrane": (12, 0.016),
    "Mouth": (15, 0.02),
    "Tendon": (14, 0.014),
}


def mat(name):
    m = bpy.data.materials.new("Runner_" + name)
    m.use_nodes = True
    nd = m.node_tree.nodes
    link = m.node_tree.links.new
    bs = nd["Principled BSDF"]

    def setv(k, v):
        bs.inputs[k].default_value = v

    def node(typ, x, y):
        tmp = nd.new("ShaderNode" + typ)
        tmp.location = x, y
        return tmp

    if name == "Moss":
        setv("Sheen Weight", 0.08)
        setv("Subsurface Weight", 0.11)
        setv("Subsurface Scale", 0.084)
    sheet = "Moss" if name == "Moss" else next(p.sheet for p in pieces if p.mat == name)

    def tex(key, y):
        path = folder / (
            "Runner_"
            + (name if key in ("Relief", "Detail") else sheet)
            + "_"
            + key
            + ".png"
        )
        img = bpy.data.images.get(path.name)
        if not img:
            img = bpy.data.images.load(str(path))
            img.filepath = "//" + path.name
            if key != "Color":
                img.colorspace_settings.name = "Non-Color"
            img.alpha_mode = "CHANNEL_PACKED"
        n = node("TexImage", -1050, y)
        n.image = img
        return n

    color = tex("Color", 550)
    normal = tex("Normal", 230)
    packed = tex("ARCT", -98)
    split = node("SeparateColor", -677, -60)
    link(packed.outputs[0], split.inputs[0])
    link(split.outputs[1], bs.inputs["Roughness"])
    nm = node("NormalMap", -584, 168)
    nm.inputs["Strength"].default_value = dict(
        Cornea=0.04, Organ=0.25, Eye=0.36, Horn=0.64, Chitin=0.66
    ).get(name, 0.72)
    link(normal.outputs[0], nm.inputs["Color"])
    surface = nm.outputs[0]
    if name == "Chitin":
        # Whiteout in encoded tangent space. Add slopes and multiply Z.
        extra = tex("Detail", -490)
        uv = node("TexCoord", -1570, -436)
        mult = node("VectorMath", -1310, -436)
        mult.operation = "SCALE"
        mult.inputs["Scale"].default_value = 16
        link(uv.outputs["UV"], mult.inputs[0])
        link(mult.outputs[0], extra.inputs[0])

        def op(kind, a, b, y):
            vec = node("VectorMath", -810, y)
            vec.operation = kind
            link(a, vec.inputs[0])
            if isinstance(b, tuple):
                vec.inputs[1].default_value = b
            else:
                link(b, vec.inputs[1])
            return vec.outputs[0]

        base = op("SUBTRACT", normal.outputs[0], (0.5, 0.5, 0.5), 550)
        fine = op("SUBTRACT", extra.outputs[0], (0.5, 0.5, 0.5), 420)
        slopes = op("MULTIPLY", op("ADD", base, fine, 290), (1, 1, 0), 160)
        height = op("MULTIPLY", op("MULTIPLY", base, fine, 30), (0, 0, 2), -100)
        blend = op("ADD", op("ADD", slopes, height, -230), (0.5, 0.5, 0.5), -360)
        link(blend, nm.inputs["Color"])
        nm.inputs["Strength"].default_value = 0.92
    if name in detail:
        frequency, depth = detail[name]
        extra = tex("Relief", -496)
        uv = node("TexCoord", -1540, -483)
        mult = node("VectorMath", -1310, -446)
        mult.operation = "SCALE"
        mult.inputs["Scale"].default_value = frequency
        link(uv.outputs["UV"], mult.inputs[0])
        link(mult.outputs[0], extra.inputs[0])
        bump = node("Bump", -253, 221)
        bump.inputs["Distance"].default_value = depth
        bump.inputs["Strength"].default_value = 0.73
        link(extra.outputs[0], bump.inputs["Height"])
        link(surface, bump.inputs["Normal"])
        surface = bump.outputs[0]
    link(surface, bs.inputs["Normal"])
    if name == "Moss":
        tips = node("Math", -692, -531)
        tips.operation = "MULTIPLY_ADD"
        tips.inputs[1].default_value = 1.98
        tips.inputs[2].default_value = 0.32
        link(extra.outputs[0], tips.inputs[0])
        dye = node("VectorMath", -328, 542)
        dye.operation = "SCALE"
        link(color.outputs[0], dye.inputs[0])
        link(tips.outputs[0], dye.inputs["Scale"])
        link(dye.outputs[0], bs.inputs["Base Color"])
    else:
        link(color.outputs[0], bs.inputs["Base Color"])
    if name in ["Skin", "Membrane", "Mouth", "Tendon", "Horn", "Joint"]:
        setv(
            "Subsurface Scale",
            dict(Horn=0.16, Joint=0.055, Membrane=0.55).get(name, 0.3),
        )
        setv("Subsurface Radius", (1, 0.64, 0.27))
        weight = node("Math", -354, -305)
        weight.operation = "MULTIPLY_ADD"
        weight.use_clamp = True
        weight.inputs[1].default_value = -0.32
        weight.inputs[2].default_value = 0.38 if name != "Horn" else 0.17
        link(packed.outputs[1], weight.inputs[0])
        link(weight.outputs[0], bs.inputs["Subsurface Weight"])
    if name in ["Mouth", "Tendon", "Joint", "Eye", "Skin"]:
        setv("Coat Weight", dict(Eye=0.52, Mouth=0.42).get(name, 0.22))
        setv("Coat Roughness", 0.12)
        link(surface, bs.inputs["Coat Normal"])
    if name in ["Organ", "Cornea", "Inclusion"]:
        setv(
            "Transmission Weight",
            {"Organ": 0.79, "Cornea": 0.975, "Inclusion": 0.42}[name],
        )
        setv("IOR", 1.375 if name == "Cornea" else 1.49)
    if name == "Organ":
        absorb = node("Math", -217, -562)
        absorb.operation = "MULTIPLY_ADD"
        absorb.use_clamp = True
        absorb.inputs[1].default_value = -1.52
        absorb.inputs[2].default_value = 1.04
        link(split.outputs[1], absorb.inputs[0])
        link(absorb.outputs[0], bs.inputs["Transmission Weight"])
    if name in ["Yolk", "Organ", "Eye"]:
        link(color.outputs[0], bs.inputs["Emission Color"])
        setv("Emission Strength", dict(Yolk=1.35, Organ=0.13, Eye=0.17)[name])
    return m


def patch(p):
    if p.chart.name == "tooth":
        # Close the terminal ring at a single point on the enamel tip.
        p.low[-1] = p.low[-1].mean(axis=0)
    size = 4096 if p.sheet == "Plate" else 2048
    u, v = np.broadcast_to(p.axis[0][:, None], p.grid_v.shape), p.grid_v
    if p.rot:
        u, v = v, u
    x, y, w, h = p.rect
    c = mk.Chart(p.chart.name, p.low, names.index(p.mat), flip=p.sign)
    c.uv = np.stack([x + 0.5 + u * (w - 1), y + 0.5 + v * (h - 1)], 2) / size
    grid = mk.Piece(c, c.P, p.weights, False, p.group)
    if layered and hasattr(p, "original"):
        grid.original = p.original
    return grid


def moss():
    if layered:
        from growth04 import grow

        return grow(pieces, names)
    rng = np.random.default_rng(945)
    pads = []
    for p in pieces:
        name = p.chart.name
        if name not in ("vane", "vane_ridge", "vane_skirt", "tail0"):
            continue
        a, b = p.low.shape[:2]
        du, dv = np.gradient(p.low, axis=(0, 1))
        normals = unit(np.cross(du, dv)) * (-1 if p.sign else 1)

        def sample(grid, u, v):
            x, y = u.astype(int), v.astype(int)
            r, s = (u - x)[..., None], (v - y)[..., None]
            return (1 - r) * ((1 - s) * grid[x, y] + s * grid[x, y + 1]) + r * (
                (1 - s) * grid[x + 1, y] + s * grid[x + 1, y + 1]
            )

        centers = {
            "vane": [
                (0.23, 0.41),
                (0.31, 0.44),
                (0.46, 0.51),
                (0.61, 0.46),
                (0.70, 0.40),
                (0.76, 0.56),
            ],
            "vane_ridge": [(0.28, 0.65), (0.55, 0.65), (0.74, 0.59)],
            "vane_skirt": [(0.43, 0.58)],
            "tail0": [(0.48, 0.35), (0.55, 0.7)],
        }[name]
        for u, v in centers:
            for j in range(5 if name == "vane" else 3):
                x = u * (a - 1) + (j - 2) * 0.82 + rng.uniform(-0.31, 0.31)
                y = v * (b - 1) + rng.uniform(-0.79, 0.79)
                radius = (
                    rng.uniform(1.7, 3.8) if name == "vane" else rng.uniform(1.12, 2.52)
                )
                theta = np.linspace(0, 2 * np.pi, 10)[None, :]
                r = np.array([1, 0.86, 0.54, 0])[:, None]
                shape = 1 + 0.17 * np.sin(3 * theta + j) + 0.08 * np.cos(4 * theta + x)
                along = r * np.cos(theta)
                across = r * np.sin(theta)
                sx = max(1, np.linalg.norm(du[int(x), int(y)]))
                sy = max(1, np.linalg.norm(dv[int(x), int(y)]))
                i = np.clip(x + shape * along * radius * 1.35 / sx, 1, a - 2.01)
                k = np.clip(y + shape * across * radius / sy, 1, b - 2.01)
                base = sample(p.low, i, k)
                normal = unit(sample(normals, i, k))
                height = radius * (
                    np.array([-0.18, 0.20, 0.34, 0.47])[:, None]
                    + 0.085 * r * np.sin(4 * theta + y)
                )
                pad = base + height[..., None] * normal
                c = mk.Chart("moss_pad", pad, names.index("Moss"), flip=not p.sign)
                cell = len(pads)
                # Give the steep sides as much texture space as the flatter crown.
                uv_r = np.array([1, 0.66, 0.35, 0])[:, None]
                coords = np.stack([uv_r * np.cos(theta), uv_r * np.sin(theta)], 2)
                c.uv = (
                    coords * 44 + 50 + np.array([cell % 10, cell // 10]) * 100
                ) / 1024
                pads.append(
                    mk.Piece(
                        c,
                        c.P,
                        {next(iter(p.weights)): np.ones(pad.shape[:2])},
                        False,
                        p.group,
                    )
                )
    assert len(pads) <= 100
    return pads


def build():
    mats = [mat(n) for n in names]
    leaves = moss()
    obj = bk.to_object(
        "SK_" + model,
        [patch(p) for p in pieces] + leaves,
        mats,
        angle=49 if layered else 74,
    )
    obj.data.uv_layers[0].name = "Stock"
    # Preserve the shared Wear vertex attribute for the existing material pipeline.
    wear = obj.data.color_attributes.new(
        name="Wear", domain="CORNER", type="BYTE_COLOR"
    )
    for face in obj.data.polygons:
        if face.material_index == names.index("Moss"):
            for k in face.loop_indices:
                local = np.array(obj.data.uv_layers[0].data[k].uv) * 1024 % 100 - 50
                light = np.clip(1 - np.linalg.norm(local) / 44, 0, 1)
                wear.data[k].color = (
                    *(0.02 + light * np.array([0.14, 0.19, 0.015])),
                    1,
                )
    if layered:
        from growth04 import damage

        damage(obj)
    arm = rigkit.armature(runner.skeleton())
    arm.animation_data_create()
    with bpy.data.libraries.load(
        str(here.parent / "beetles/beetle_runner.blend"), link=False
    ) as (src, dst):
        dst.actions = src.actions
    xyz = np.array([v.co[:] for v in obj.data.vertices])
    old = here.parent / "export/enemies/Runner02"
    meta = json.loads((old / "Runner02.json").read_text())
    for k in ["variants", "fbx_bytes"]:
        meta.pop(k, None)
    meta["lods"] = {"LOD0": bk.tris(obj)}
    meta["bounds_cm"] = [xyz.min(0).tolist(), xyz.max(0).tolist()]
    meta["master_triangles"] = sum(
        (p.high.shape[0] - 1) * (p.high.shape[1] - 1) * 2 for p in pieces
    )
    meta["slots"] = names
    meta["sheets"] = {p.mat: p.sheet for p in pieces} | {"Moss": "Moss"}
    meta["animation"] = "../Runner02/AS_Runner02.fbx"
    meta["islands"] = [[p.mat, p.chart.name, *map(int, p.rect)] for p in pieces]
    meta["tufts"] = len(leaves) // 7 if layered else len(leaves)
    meta["detail_uv_scale_and_cm"] = detail
    meta["detail_normal"] = {
        "Chitin": {"uv_scale": 16, "blend": "whiteout", "strength": 0.92}
    }
    print(meta["lods"], meta["bounds_cm"], len(leaves), flush=True)
    assert 60000 <= bk.tris(obj) <= (250000 if layered else 100000)
    delivery.limit_weights(obj)
    rigkit.bind(obj, arm)
    elder02.export_mesh(str(out / ("SK_" + model + ".fbx")), arm, obj)
    rigkit.play(arm, bpy.data.actions["Idle"])
    scene.frame_start = 0
    scene.frame_end = 144
    scene.frame_set(0)
    scene.render.filepath = "//"
    if "publish" in args:
        for image in bpy.data.images:
            if image.name.startswith("Runner_"):
                image.filepath = "//../export/enemies/Runner03/" + image.name
    bpy.data.libraries.write(
        str((here if "publish" in args else folder) / (model + ".blend")),
        {scene, *bpy.data.actions},
        path_remap="NONE",
        fake_user=True,
        compress=True,
    )
    (out / (model + ".json")).write_text(json.dumps(meta, indent=2) + "\n")


if "unreal" in args and layered:
    from growth04 import export

    export(folder, [patch(p) for p in pieces] + moss(), names)
elif "unreal" in args:
    from lod03 import package

    package(folder, [patch(p) for p in pieces] + moss(), names)
elif "high" in args:
    master()
else:
    build()
