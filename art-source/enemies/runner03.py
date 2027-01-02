"""Blender source, master and skeletal sample. Load only the local scratch cache from sculpt03."""

from pathlib import Path
import sys, pickle, json
import bpy, numpy as np

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parent / "lib"), str(here.parent / "beetles")]
import blkit as bk, meshkit as mk, rigkit, runner, delivery, elder02

args = sys.argv[sys.argv.index("--") + 1 :]
folder = Path(args[0]).resolve()
out = folder / "Runner03"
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
        str(folder / "Runner03High.blend"), {scene}, path_remap="NONE", compress=True
    )


detail = {
    "Chitin": (21, 0.045),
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
            "Runner_" + (name if key == "Relief" else sheet) + "_" + key + ".png"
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
    if name in ["Chitin", "Mouth", "Tendon", "Joint", "Eye", "Skin"]:
        setv("Coat Weight", dict(Eye=0.52, Chitin=0.135, Mouth=0.42).get(name, 0.22))
        setv("Coat Roughness", 0.23 if name == "Chitin" else 0.12)
        link(surface, bs.inputs["Coat Normal"])
    if name in ["Organ", "Cornea", "Inclusion"]:
        setv(
            "Transmission Weight",
            {"Organ": 0.79, "Cornea": 0.975, "Inclusion": 0.42}[name],
        )
        setv("IOR", 1.375 if name == "Cornea" else 1.49)
    if name in ["Yolk", "Organ", "Eye"]:
        link(color.outputs[0], bs.inputs["Emission Color"])
        setv("Emission Strength", dict(Yolk=1.41, Organ=0.058, Eye=0.17)[name])
    return m


def patch(p):
    if p.chart.name == "tooth":
        # Close the terminal ring at a single point on the enamel tip.
        p.low[-1] = p.low[-1].mean(axis=0)
    size = 4096 if p.sheet == "Plate" else 2048
    u, v = np.meshgrid(*p.axis, indexing="ij")
    if p.rot:
        u, v = v, u
    x, y, w, h = p.rect
    c = mk.Chart(p.chart.name, p.low, names.index(p.mat), flip=p.sign)
    c.uv = np.stack([x + 0.5 + u * (w - 1), y + 0.5 + v * (h - 1)], 2) / size
    return mk.Piece(c, c.P, p.weights, False, p.group)


def moss():
    rng = np.random.default_rng(945)
    leaves = []
    for p in pieces:
        if p.chart.name not in [
            "vane",
            "vane_ridge",
            "vane_skirt",
            "tibia_plate",
            "tail0",
            "crown",
        ]:
            continue
        side = -1 if p.mirrored else 1
        a, b = p.low.shape[:2]
        count = {
            "vane": 20,
            "vane_ridge": 4,
            "vane_skirt": 3,
            "tibia_plate": 1,
            "tail0": 2,
            "crown": 1,
        }[p.chart.name]
        for j in range(count):
            if p.chart.name == "vane":
                s, t = [(0.22, 0.38), (0.39, 0.61), (0.51, 0.32), (0.62, 0.54)][j % 4]
                uvw = rng.normal([s, t], [0.021, 0.031])
            else:
                uvw = rng.uniform(0.22, 0.78, 2)
            center = np.clip(uvw * (np.array([a, b]) - 1), 2, [a - 3, b - 3])
            for k in range(41):
                u, v = np.clip(center + rng.normal(0, 0.21, 2), 1, [a - 2.01, b - 2.01])
                x, y = int(u), int(v)
                r, s = u - x, v - y
                pt = (
                    p.low[x, y] * (1 - r) * (1 - s)
                    + p.low[x + 1, y] * r * (1 - s)
                    + p.low[x, y + 1] * (1 - r) * s
                    + p.low[x + 1, y + 1] * r * s
                )
                normal = unit(
                    np.cross(
                        p.low[x + 1, y] - p.low[x, y], p.low[x, y + 1] - p.low[x, y]
                    )
                ) * (-1 if p.sign else 1)
                if p.chart.name == "vane" and normal[1] * side < 0.15:
                    continue
                dx = unit(np.cross(normal, rng.standard_normal(3)))
                dy = np.cross(normal, dx)
                length = rng.uniform(0.68, 2.1) * (1.56 if k % 11 == 0 else 1)
                # Several short curved segments instead of a single hard fold in the leaf.
                t = np.linspace(0, 1, 5)
                lean = 0.31 + 0.55 * (0.5 + 0.5 * np.cos(k * 1.72))
                line = pt + (t[:, None] * 1.18 - 0.21 / length) * normal * length
                line += dx * (t**1.67)[:, None] * length * lean
                line[:, 2] -= length * (0.23 * t**2 + 0.32 * t**4)
                cross = dy + 0.42 * np.sin(2.5 * t[:, None] + j) * dx
                cross = unit(cross)
                w = rng.uniform(0.041, 0.185) * np.array([0.32, 0.81, 1, 0.71, 0])
                pts = np.stack(
                    [line - cross * w[:, None], line + cross * w[:, None]], axis=1
                )
                c = mk.Chart("tuft", pts, names.index("Moss"))
                cell = len(leaves)
                l = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
                c.uv = np.stack(np.meshgrid([-1.0, 1.0], l / l[-1]), axis=2)
                c.uv[..., 0] = 0.5 + c.uv[..., 0] * w[:, None] / l[-1]
                c.uv = (c.uv * 13 + 3.5 + np.array([cell % 51, cell // 51]) * 20) / 1024
                leaves.append(
                    mk.Piece(
                        c, c.P, {next(iter(p.weights)): np.ones((5, 2))}, False, p.group
                    )
                )
                if k == 3:
                    # Dense basal pads in the creases where water collects.
                    a0 = np.linspace(0, 2 * np.pi, 7)
                    base = (np.cos(a0)[:, None] * dx + np.sin(a0)[:, None] * dy) * 0.96
                    r0 = np.array([1.0, 0.89, 0.62, 0.0])
                    pad = (
                        pt
                        + base[None] * r0[:, None, None]
                        + np.array([-0.53, 0.1, 0.31, 0.52])[:, None, None] * normal
                    )
                    c = mk.Chart("tuft_base", pad, names.index("Moss"), flip=True)
                    cell = len(leaves)
                    c.uv = np.stack(
                        np.meshgrid(np.linspace(0, 1, 7), np.linspace(0.28, 0.65, 4)), 2
                    )
                    c.uv = (
                        c.uv * 13 + 3.5 + np.array([cell % 51, cell // 51]) * 20
                    ) / 1024
                    leaves.append(
                        mk.Piece(
                            c,
                            c.P,
                            {next(iter(p.weights)): np.ones((4, 7))},
                            False,
                            p.group,
                        )
                    )
    assert len(leaves) < 51**2
    return leaves


def build():
    mats = [mat(n) for n in names]
    leaves = moss()
    obj = bk.to_object(
        "SK_Runner03", [patch(p) for p in pieces] + leaves, mats, angle=74
    )
    obj.data.uv_layers[0].name = "Stock"
    color = obj.data.color_attributes.new(
        name="Wear", domain="CORNER", type="BYTE_COLOR"
    )
    rng = np.random.default_rng(6271)
    for face in obj.data.polygons:
        if face.material_index != names.index("Moss"):
            continue
        dye = rng.uniform(0.57, 1.27)
        for k in face.loop_indices:
            strength = (obj.data.uv_layers[0].data[k].uv[1] * 1024 % 20 - 3.5) / 13
            color.data[k].color = (
                *(
                    (
                        np.array([0.032, 0.023, 0.005])
                        + strength**1.45 * np.array([0.154, 0.22, 0.031])
                    )
                    * dye
                ),
                1.0,
            )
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
    meta["tufts"] = len(leaves)
    meta["detail_uv_scale_and_cm"] = detail
    print(meta["lods"], meta["bounds_cm"], len(leaves), flush=True)
    assert 60000 <= bk.tris(obj) <= 100000
    delivery.limit_weights(obj)
    rigkit.bind(obj, arm)
    elder02.export_mesh(str(out / "SK_Runner03.fbx"), arm, obj)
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
        str((here if "publish" in args else folder) / "Runner03.blend"),
        {scene, *bpy.data.actions},
        path_remap="NONE",
        fake_user=True,
        compress=True,
    )
    (out / "Runner03.json").write_text(json.dumps(meta, indent=2) + "\n")


if "high" in args:
    master()
else:
    build()
