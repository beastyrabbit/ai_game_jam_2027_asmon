"""Shared uniform fitting for Hobday and Lowe. Centimetres, X forward. No head asset required."""

import itertools
import sys
from math import cos, exp, pi, sin
from pathlib import Path

import bpy
from mathutils import Vector as V

base, scratch, mode, character = sys.argv[sys.argv.index("--") + 1 :]
shared = Path(__file__).parent
root = shared.parent / character
name = character.capitalize()
keeper = character == "hobday"
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
sc.unit_settings.scale_length = 0.01
link = sc.collection.objects.link
with bpy.data.libraries.load(base, link=False) as (_, src):
    src.objects = ["Armature", "Suit"]
original, suit = src.objects
arm = original.copy()
arm.data = original.data.copy()
bpy.data.objects.remove(original, do_unlink=True)
arm.name = "Armature"
link(arm)
arm.animation_data_clear()
for bone in arm.pose.bones:
    bone.matrix_basis.identity()
arm.show_in_front = False
arm.data.display_type = "STICK"
# Measure the unarmoured torso rings of Spare by their spine weights.
width = []
for i in range(1, 6):
    k = suit.vertex_groups[f"spine_0{i}"].index
    pts = [
        p.co
        for p in suit.data.vertices
        if any(g.group == k for g in p.groups) and abs(p.co.x) < 6
    ]
    width.append(max(abs(p.y) for p in pts))
print("Spare", width, flush=True)
assert 21 < width[-1] < 24

bpy.data.objects.remove(suit, do_unlink=True)
bpy.data.orphans_purge(do_recursive=True)


def seq(a, b, n):
    return [a + (b - a) * i / n for i in range(n + 1)]


def clamp(t):
    return min(1, max(0, t))


def smooth(t):
    t = clamp(t)
    return t * t * (3 - 2 * t)


def blend(a, b, t):
    return a + (b - a) * t


def profile(rows, t):
    for a, b in itertools.pairwise(rows):
        if t <= b[0]:
            return [
                blend(x, y, clamp((t - a[0]) / (b[0] - a[0])))
                for x, y in zip(a[1:], b[1:])
            ]
    return rows[-1][1:]


def torso(p):
    for i, z in enumerate([116, 126, 137, 147], 1):
        if p.z < z + 4:
            t = smooth((p.z - z + 4) / 8)
            return {f"spine_0{i}": 1 - t, f"spine_0{i + 1}": t}
    return {"spine_05": 1}


X, Y, Z = V((1, 0, 0)), V((0, 1, 0)), V((0, 0, 1))
parts = []


def pose():
    # Aim the arm bones at the fittings. Do not edit the skeleton.
    from mathutils import Matrix

    for s, side in ((1, "l"), (-1, "r")):
        for k, goal in [
            ("upperarm_", (-7, 30 * s, 125) if keeper else (7, 31 * s, 125)),
            ("lowerarm_", (-20, 17 * s, 112) if keeper else (22, 17 * s, 116)),
            ("hand_", (-21, 6 * s, 110) if keeper else (31, 11 * s, 112)),
        ]:
            b = arm.pose.bones[k + side]
            align = (b.tail - b.head).rotation_difference(V(goal) - b.head)
            m = Matrix.Translation(b.head)
            b.matrix = m @ align.to_matrix().to_4x4() @ m.inverted() @ b.matrix
            bpy.context.view_layer.update()
        print(
            "Arm",
            side,
            arm.pose.bones["lowerarm_" + side].head,
            arm.pose.bones["hand_" + side].head,
            flush=True,
        )
    return {b.name: b.matrix @ b.bone.matrix_local.inverted() for b in arm.pose.bones}


posed = pose()


def unpose(p, w):
    keys = ((k, v) for k, v in w.items() if v > 0)
    name, weight = next(keys)
    m = posed[name] * weight
    for name, weight in keys:
        m += posed[name] * weight
    return m.inverted() @ p


def spline(path, sub=3):
    path = list(map(V, path))
    result = []
    for i, (b, c) in enumerate(itertools.pairwise(path)):
        a = path[max(i - 1, 0)]
        d = path[min(i + 2, len(path) - 1)]
        for t in seq(0, 1, sub)[:-1]:
            result.append(
                b
                + (c - a) * (0.5 * t)
                + (2 * a - 5 * b + 4 * c - d) * (0.5 * t * t)
                + (-a + 3 * b - 3 * c + d) * (0.5 * t**3)
            )
    return result + [path[-1]]


class Piece:
    def __init__(self, name, weights):
        self.name = (
            name if name.startswith("Dummy") else character.capitalize() + "_" + name
        )
        self.weights = weights
        self.v = []
        self.uv = []
        self.faces = []
        self.ids = []
        self.mats = []

    def grid(self, mat, rows, uv=None, flip=False):
        if mat not in self.mats:
            self.mats.append(mat)
        start = len(self.v)
        n = len(rows[0])
        for j, row in enumerate(rows):
            for i, p in enumerate(row):
                self.v.append(V(p))
                self.uv.append(uv(i, j) if uv else (p[1] / 12, p[2] / 12))
                if i * j:
                    k = start + i + j * n
                    face = (k - n - 1, k - n, k, k - 1)
                    self.faces.append(face[::-1] if flip else face)
                    self.ids.append(self.mats.index(mat))

    def tube(self, mat, path, r=0.12, n=5):
        pts = list(map(V, path))
        rows = []
        u = None
        for i, p in enumerate(pts):
            d = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
            u = (
                d.orthogonal().normalized()
                if u is None
                else (u - d * d.dot(u)).normalized()
            )
            v = d.cross(u)
            rows.append([p + (u * cos(a) + v * sin(a)) * r for a in seq(0, 2 * pi, n)])
        self.grid(mat, rows)

    def disk(self, mat, p, r, h=0.16, n=10):
        self.grid(
            mat,
            [
                [
                    p + Y * (a * r * cos(t)) + Z * (a * r * sin(t)) + X * b * h
                    for t in seq(0, 2 * pi, n)
                ]
                for a, b in (
                    [(1, -0.4), (1, 0.52), (0.78, 1), (0.001, 1)]
                    if r > 1
                    else [(1, -0.6), (0.87, 0.86), (0.001, 1)]
                )
            ],
        )

    def finish(self):
        mesh = bpy.data.meshes.new(self.name)
        weights = [
            self.weights(p) if callable(self.weights) else {self.weights: 1}
            for p in self.v
        ]
        mesh.from_pydata(
            [unpose(p, w) for p, w in zip(self.v, weights)], [], self.faces
        )
        mesh.update()
        wear = mesh.color_attributes.new(name="Wear", type="BYTE_COLOR", domain="POINT")
        for i, p in enumerate(self.v):
            # Spatial wear for cuffs, lower panels, elbow and inner collar.
            w = clamp(
                0.15
                + 0.45 * exp(-(((p.z - 116) / 6) ** 2))
                + 0.32 * smooth((110 - p.z) / 12)
                + 0.4 * exp(-(((p.z - 161) / 2) ** 2))
            )
            wear.data[i].color = (w, w, w, 1)
        for mat in self.mats:
            mesh.materials.append(mat)
        uv = mesh.uv_layers.new()
        for f, i in zip(mesh.polygons, self.ids):
            f.use_smooth = True
            f.material_index = i
        for loop in mesh.loops:
            uv.data[loop.index].uv = self.uv[loop.vertex_index]
        obj = bpy.data.objects.new(self.name, mesh)
        link(obj)
        obj.parent = arm
        obj.modifiers.new("Spare", "ARMATURE").object = arm
        groups = {}
        for i, p in enumerate(self.v):
            w = weights[i]
            assert abs(sum(w.values()) - 1) < 0.0001
            for key, weight in w.items():
                if weight < 0.000001:
                    continue
                if key not in groups:
                    assert key in arm.data.bones
                    groups[key] = obj.vertex_groups.new(name=key)
                groups[key].add([i], weight, "REPLACE")
        parts.append(obj)
        return obj


def dummy():
    p = Piece("Dummy_Head", "head")
    angles = seq(-pi, pi, 48)
    # Blank planes for scale and hat fit only.
    forms = [
        (165, 5, 5.9, 1.5),
        (166, 6.6, 6.5, 2.5),
        (167, 7.3, 7, 2.6),
        (169, 8, 7.75, 1.5),
        (171, 8.85, 8.15, 0.45),
        (173, 9.25, 8.5, -0.1),
        (174, 9.45, 8.6, -0.35),
        (176, 9.45, 8.75, -0.45),
        (178, 9.75, 8.87, -0.46),
        (180, 10, 8.9, -0.4),
        (182.5, 10, 8.75, -0.5),
        (186, 8.7, 7.72, -0.7),
        (189, 5.6, 5, -0.7),
        (190, 0.03, 0.03, -0.7),
    ]

    def face(a, z, w, r, c):
        def hill(u, h, b, d):
            return exp(-(((abs(a) - u) / b) ** 2) - ((z - h) / d) ** 2)

        x = (
            c
            + w * cos(a)
            + 2.5 * hill(0, 173, 0.15, 1.25)
            + 1.55 * hill(0, 175, 0.12, 2.4)
        )
        x += (
            0.71 * hill(0.48, 178, 0.37, 1.27)
            - 0.88 * hill(0.45, 176, 0.25, 1.32)
            + 0.55 * hill(0.61, 173, 0.34, 1.6)
        )
        return V((x, r * sin(a), z))

    p.grid(clay, [[face(a, *row) for a in angles] for row in forms])
    for s in (-1, 1):
        p.grid(
            clay,
            [
                [
                    V(
                        (
                            -0.9 + 1.6 * cos(a) * sin(b),
                            s * (8.1 + 1.55 * sin(a) * sin(b)),
                            173 - 3 * cos(b),
                        )
                    )
                    for a in seq(0, 2 * pi, 12)
                ]
                for b in seq(0.01, pi - 0.01, 7)
            ],
            flip=s < 0,
        )
    p.finish()
    p = Piece("Dummy_Neck", "neck_01")
    p.grid(
        clay,
        [
            [V((r * cos(a) - 1, r * sin(a), z)) for a in seq(-pi, pi, 24)]
            for z, r in ((154, 7.5), (163, 6.2), (171, 6.9))
        ],
    )
    p.finish()


def studio():
    sc.world = bpy.data.worlds.new("Studio")
    sc.world.color = (0.24, 0.23, 0.218)

    def light(name, pos, power, size, color):
        data = bpy.data.lights.new(name, "AREA")
        data.energy = power * 10000
        data.shape = "DISK"
        data.size = size
        data.color = color
        obj = bpy.data.objects.new(name, data)
        link(obj)
        obj.location = pos
        obj.rotation_euler = (
            (V((0, 0, 166)) - obj.location).to_track_quat("-Z", "Y").to_euler()
        )

    light("Window", (85, -112, 254), 302, 81, (1, 0.86, 0.72))
    light("Bounce", (88, 98, 148), 103, 105, (0.72, 0.83, 1))
    light("Card", (107, -8, 113), 43, 102, (1, 0.86, 0.75))
    light("Edge", (-109, 28, 234), 475, 75, (1, 0.83, 0.57))
    light("Sleeve", (5, -96, 158), 52, 63, (0.75, 0.87, 1))
    data = bpy.data.cameras.new("Portrait")
    camera = bpy.data.objects.new("Portrait", data)
    link(camera)
    sc.camera = camera
    sc.render.engine = "CYCLES"
    sc.cycles.samples = 6 if mode == "test" else 28
    sc.cycles.use_denoising = True
    sc.cycles.max_bounces = 4
    sc.view_settings.exposure = -3.18
    sc.view_settings.look = "AgX - Medium High Contrast"
    sc.render.film_transparent = True
    sc.render.image_settings.file_format = "PNG"
    sc.render.image_settings.color_mode = "RGBA"
    sc.render.resolution_percentage = 100

    def snap(name, z, dist, angle, high, w, h, dz):
        camera.location = V((dist * cos(angle), dist * sin(angle), z + dz))
        camera.rotation_euler = (
            (V((0, 0, z)) - camera.location).to_track_quat("-Z", "Y").to_euler()
        )
        data.lens = dist * 36 / high * min(1, h / w)
        sc.render.resolution_x = w
        sc.render.resolution_y = h
        sc.render.filepath = str(Path(scratch) / (name + ".png"))
        bpy.ops.render.render(write_still=True)

    hq = mode == "final"
    if mode in ("final", "test"):
        k = 1 if hq else 0.55

        def render(tag, z, angle, field, w, h, dz, distance):
            snap(
                character + "-" + tag,
                z,
                distance,
                angle,
                field,
                round(w * k),
                round(h * k),
                dz,
            )

        render(
            "detail",
            140 if keeper else 141,
            -0.53 if keeper else -0.22,
            50 if keeper else 53,
            1600,
            970,
            7,
            119,
        )
        render(
            "side",
            130 if keeper else 115,
            -0.86 if keeper else -0.57,
            54 if keeper else 66,
            1600,
            970,
            6,
            133,
        )
        render(
            "portrait",
            143 if keeper else 140,
            -0.749 if keeper else -0.397,
            113 if keeper else 121,
            1170,
            1600,
            -1,
            199 if keeper else 191,
        )


def deliver():
    import json

    export = root.parents[1] / "export" / "characters" / character
    export.mkdir(exist_ok=True, parents=True)
    costume = [o for o in parts if not o.name.startswith("Dummy")]

    def bounds(ob):
        return [
            v
            for x in zip(*(ob.matrix_world @ q.co for q in ob.data.vertices))
            for v in (min(x), max(x))
        ]

    box = {o.name: bounds(o) for o in costume}
    fbx = export / f"SK_{name}_Probe.fbx"
    bpy.ops.object.select_all(action="DESELECT")
    for o in [arm, *costume]:
        o.select_set(True)
    images = [
        (n, n.image)
        for m in bpy.data.materials
        if m.node_tree
        for n in m.node_tree.nodes
        if n.type == "TEX_IMAGE"
    ]
    for node, _ in images:
        node.image = None
    bpy.ops.export_scene.fbx(
        filepath=str(fbx),
        use_selection=True,
        object_types={"ARMATURE", "MESH"},
        mesh_smooth_type="FACE",
        apply_unit_scale=True,
        use_mesh_modifiers=False,
        add_leaf_bones=False,
        axis_forward="-Z",
        axis_up="Y",
        primary_bone_axis="Y",
        secondary_bone_axis="X",
        bake_anim=False,
        path_mode="STRIP",
        embed_textures=False,
    )
    for node, image in images:
        node.image = image
    tex.filepath_raw = "/" * 512
    tex.filepath_raw = "//../outpost/Service.png"
    sc.render.filepath = "/" * 512
    sc.render.filepath = "//"
    for screen in bpy.data.screens:
        for area in screen.areas:
            for space in area.spaces:
                if space.type == "FILE_BROWSER" and space.params:
                    space.params.directory = b"/" * 512
                    space.params.directory = b"//"
                if space.type == "VIEW_3D":
                    space.region_3d.view_perspective = "CAMERA"
                    space.overlay.show_overlays = False
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.object.select_all(action="DESELECT")
    bpy.data.orphans_purge(do_recursive=True)
    path = root / f"{name}_Probe.blend"
    bpy.ops.wm.save_as_mainfile(
        filepath=str(path), compress=False, relative_remap=False
    )
    expected = {o.name: counts[o.name] for o in costume}
    report = {
        "triangles": expected,
        "total": sum(expected.values()),
        "bones": len(arm.data.bones),
        "sizes": {
            p.name: p.stat().st_size for p in (fbx, path, shared / "Service.png")
        },
    }
    bpy.ops.wm.open_mainfile(filepath=str(path), load_ui=False)
    assert bpy.data.images["Service.png"].size[0] == 1024
    assert all(
        im.filepath.startswith("//")
        for im in bpy.data.images
        if im.source == "FILE" and im.filepath
    )
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = 0.01
    bpy.ops.import_scene.fbx(filepath=str(fbx), use_anim=False)
    restored = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    assert {
        ob.name: sum(len(f.vertices) - 2 for f in ob.data.polygons) for ob in restored
    } == expected
    rig = next(o for o in bpy.context.scene.objects if o.type == "ARMATURE")
    assert len(rig.data.bones) == report["bones"]
    assert all(len(o.data.color_attributes) > 0 for o in restored)
    report["materials"] = sorted({m.name for o in restored for m in o.data.materials})
    report["fitting_checks"] = ["sleeves clear of guards and belt"] + (
        []
        if keeper
        else [
            "helmet clear of gloves, sleeves, coat, breastplate and belt",
            "coat clear of breastplate",
        ]
    )
    report["pose"] = "Fitting pose in Blender only. FBX uses Spare bind pose."
    report["verified"] = (
        "Blender FBX import, scale, bones, triangle counts, vertex colours and weights"
    )

    assert all(
        0 < len(v.groups) <= 4 and abs(sum(g.weight for g in v.groups) - 1) < 0.0001
        for obj in restored
        for v in obj.data.vertices
    )
    for ob in restored:
        actual = bounds(ob)
        assert all(abs(a - b) < 0.01 for a, b in zip(actual, box[ob.name])), (
            ob.name,
            actual,
            box[ob.name],
        )

    assert report["bones"] == 70
    assert 155 < max(ext[-1] for ext in box.values()) < 175
    (export / "probe.json").write_text(json.dumps(report, indent=2) + "\n")


def checks():
    # Use deformed geometry for the fitting, before exporting in the bind pose.
    from itertools import combinations

    from mathutils.bvhtree import BVHTree

    bpy.context.view_layer.update()
    graph = bpy.context.evaluated_depsgraph_get()
    meshes = {
        ob.name.split("_", 1)[1]: ob.evaluated_get(graph).data
        for ob in parts
        if not ob.name.startswith("Dummy")
    }
    trees = {
        k: BVHTree.FromPolygons(
            [v.co.copy() for v in m.vertices], [tuple(f.vertices) for f in m.polygons]
        )
        for k, m in meshes.items()
    }
    # Attachment seams are sewn into the torso. Test the freely moving
    # surfaces separately, particularly the inside of both guards.
    for side in ("l", "r"):
        sleeve = "Sleeve_" + side
        assert not trees[sleeve].overlap(trees["Guard_" + side])
        assert not trees[sleeve].overlap(trees["SamBrowne"])
        if not keeper:
            assert not trees["Glove_" + side].overlap(trees["HeldHelmet"])
    if not keeper:
        for obstacle in ("Coat", "SamBrowne", "Breastplate", "Sleeve_l", "Sleeve_r"):
            assert not trees["HeldHelmet"].overlap(trees[obstacle]), obstacle
        assert not trees["Coat"].overlap(trees["Breastplate"])
    for a, b in combinations(trees, 2):
        hit = trees[a].overlap(trees[b])
        if hit:
            xyz = [meshes[a].polygons[i].center for i, j in hit]
            print(
                "PAIR",
                a,
                b,
                len(hit),
                [(round(min(x), 1), round(max(x), 1)) for x in zip(*xyz)],
            )
    print(
        "Fitted shoulder width",
        round(
            2
            * max(
                abs(v.co.y)
                for k, m in meshes.items()
                if k.startswith("Guard")
                for v in m.vertices
            ),
            2,
        ),
    )


def complete():
    global counts
    dummy()
    checks()
    counts = {
        ob.name: sum(len(f.vertices) - 2 for f in ob.data.polygons)
        for ob in parts
        if not ob.name.startswith("Dummy")
    }
    print("TRIANGLES", counts, sum(counts.values()), flush=True)
    assert sum(counts.values()) < 80000
    studio()
    if mode in ("final", "export"):
        deliver()


tex = bpy.data.images.load(str(shared / "Service.png"))
tex.colorspace_settings.name = "Non-Color"


def finish(label, base, light, roughness, metal=0, weave=None, paint=False):
    m = bpy.data.materials.new(label)
    m.diffuse_color = (*light, 1)
    if not m.use_nodes:
        m.use_nodes = True
    nd = m.node_tree.nodes

    def node(typ, x, y, **attrs):
        n = nd.new("ShaderNode" + typ)
        n.location = (x, y)
        for k, v in attrs.items():
            setattr(n, k, v)
        return n

    def wire(value, n, i):
        if isinstance(value, bpy.types.NodeSocket):
            m.node_tree.links.new(value, n.inputs[i])
        else:
            n.inputs[i].default_value = value

    def mix(f, a, b, x, y):
        n = node("MixRGB", x, y)
        for i, v in enumerate((f, a, b)):
            wire(v, n, i)
        return n.outputs[0]

    def math(op, a, b, x, y):
        n = node("Math", x, y, operation=op)
        wire(a, n, 0)
        wire(b, n, 1)
        return n.outputs[0]

    bs = nd.get("Principled BSDF")
    uv = node("TexCoord", -2200, 320)

    def noise(scale, x, y):
        n = node("TexNoise", x, y)
        n.inputs["Scale"].default_value = scale
        n.inputs["Detail"].default_value = 5.0
        n.inputs["Roughness"].default_value = 0.67
        wire(uv.outputs["Object"], n, "Vector")
        return n.outputs["Fac"]

    field = noise(0.32, -1790, 340)
    grain = noise(6.7, -1780, -60)
    shape = mix(0.28, field, grain, -1500, 300)
    texel = grain
    if weave is not None:
        img = node("TexImage", -1840, -590, image=tex)
        wire(uv.outputs["UV"], img, 0)
        sep = node("SeparateColor", -1510, -460)
        wire(img.outputs[0], sep, 0)
        texel = sep.outputs[weave]
        shape = mix(0.44, shape, texel, -1290, 270)
        wire(0.072, bs, "Sheen Weight")
        wire(0.86, bs, "Sheen Roughness")
    ramp = node("ValToRGB", -1050, 300)
    wire(shape, ramp, 0)
    for stop, col, level in zip(
        ramp.color_ramp.elements,
        (base, light),
        (0.359, 0.647) if weave is not None else (0.308, 0.689),
    ):
        stop.color = (*col, 1)
        stop.position = level
    color = ramp.outputs[0]
    attr = node("Attribute", -1530, 820, attribute_name="Wear")
    dirt = math(
        "MULTIPLY",
        attr.outputs["Fac"],
        math("POWER", field, 2.4, -1300, 810),
        -1060,
        730,
    )
    color = mix(dirt, color, (0.025, 0.011, 0.004, 1), -720, 390)
    height = mix(0.69, field, texel, -960, -310)
    if paint:
        # Fractured oxide and a fine dark lip where the paint chips away.
        chips = noise(0.77, -1750, 1300)
        mask = mix(0.17, chips, grain, -1370, 1210)
        color = mix(
            math("LESS_THAN", mask, 0.386, -1070, 1120),
            color,
            (0.29, 0.146, 0.069, 1),
            -670,
            850,
        )
        exposed = math("LESS_THAN", mask, 0.365, -1030, 1330)
        color = mix(
            exposed,
            color,
            mix(grain, (0.014, 0.011, 0.008, 1), (0.191, 0.116, 0.066, 1), -812, 1290),
            -427,
            748,
        )
        height = mix(0.41, height, math("SUBTRACT", 1, exposed, -820, -550), -580, -300)
        metal = mix(exposed, (metal,) * 3 + (1,), (0.67, 0.67, 0.67, 1), -470, 1120)
    bump = node("Bump", -280, -390)
    wire(0.64 if weave is not None else 0.42, bump, "Strength")
    wire(0.168 if weave is not None else (0.124 if paint else 0.039), bump, "Distance")
    wire(height, bump, "Height")
    wire(bump.outputs[0], bs, "Normal")
    wire(color, bs, "Base Color")
    wire(metal, bs, "Metallic")
    wire(
        mix(
            shape,
            (roughness + 0.105,) * 3 + (1,),
            (roughness - 0.09,) * 3 + (1,),
            -480,
            70,
        ),
        bs,
        "Roughness",
    )
    wire(0.33, bs, "Specular IOR Level")
    return m


navy = finish("Broadcloth", (0.006, 0.006, 0.014), (0.058, 0.046, 0.069), 0.79, weave=0)
olive = finish(
    "Field twill", (0.041, 0.027, 0.009), (0.186, 0.129, 0.054), 0.8, weave=1
)
drab = finish("Canvas", (0.062, 0.04, 0.026), (0.289, 0.196, 0.132), 0.85, weave=2)
charcoal = finish(
    "Fatigue twill", (0.015, 0.011, 0.01), (0.091, 0.071, 0.056), 0.84, weave=1
)
oxblood = finish(
    "Wine facing", (0.038, 0.006, 0.004), (0.185, 0.041, 0.028), 0.77, weave=0
)
thread = finish("Waxed linen", (0.246, 0.125, 0.043), (0.667, 0.474, 0.211), 0.72)
edge = finish("Gimp", (0.26, 0.133, 0.037), (0.708, 0.414, 0.126), 0.54, 0.48)
brass = finish("Brass", (0.132, 0.049, 0.012), (0.742, 0.41, 0.154), 0.485, 0.74)
iron = finish("Gunmetal", (0.019, 0.013, 0.012), (0.136, 0.09, 0.06), 0.54, 0.67)
hide = finish("Saddle", (0.024, 0.01, 0.006), (0.126, 0.066, 0.029), 0.67)
lining = finish("Strap edge", (0.075, 0.034, 0.014), (0.257, 0.149, 0.061), 0.73)
cream = finish(
    "Sand enamel", (0.226, 0.121, 0.068), (0.68, 0.487, 0.314), 0.61, 0.12, paint=True
)
red = finish(
    "Oxide red", (0.082, 0.009, 0.006), (0.356, 0.077, 0.045), 0.6, 0.19, paint=True
)
lens = finish("Smoked glass", (0.004, 0.006, 0.007), (0.025, 0.034, 0.038), 0.265, 0.44)
clay = finish("Dummy clay", (0.146, 0.093, 0.069), (0.229, 0.159, 0.119), 0.8)


def stud(p, mat, point, normal, r, h=0.24, n=10):
    normal = normal.normalized()
    u = normal.orthogonal().normalized()
    v = normal.cross(u)
    angles = seq(0, 2 * pi, n)
    p.grid(
        mat,
        [
            [
                point + normal * height * h + (u * cos(a) + v * sin(a)) * radius * r
                for a in angles
            ]
            for radius, height in [
                (1, -0.38),
                (0.98, 0.49),
                (0.71, 0.91),
                (0.002, 1.15),
            ]
        ],
    )


def sew(p, path, axis, r=0.089, spacing=1.6, span=0.85, mat=thread):
    # Every repair is laid across the local seam. Offset the tie-downs slightly.
    length = 0
    target = 0.55
    count = 0
    for a, b in itertools.pairwise(path):
        size = (b - a).length
        while length + size > target:
            q = a.lerp(b, (target - length) / size)
            d = (b - a).normalized()
            l = axis.normalized() * span * (0.46 + 0.085 * sin(7 * count))
            slant = d * 0.21 * sin(2.5 * count)
            h = X * 0.17
            p.tube(
                mat,
                [
                    q - l - slant - X * 0.11,
                    q - 0.69 * l - slant + h,
                    q + 0.67 * l + slant + h,
                    q + l + slant - X * 0.14,
                ],
                r,
                4,
            )
            count += 1
            target += spacing * (1 + 0.11 * sin(4 * count))
        length += size


def piping(p, path, r=0.18, mat=edge):
    p.tube(mat, path, r, 6)


def frame(p, point, width, height, mat=brass, r=0.36, normal=X):
    tangent = Z.cross(normal).normalized()
    corners = []
    for y, z, a in [(1, 1, 0), (-1, 1, pi / 2), (-1, -1, pi), (1, -1, 3 * pi / 2)]:
        corners.extend(
            [
                point
                + tangent * ((width / 2 - 0.53) * y + 0.53 * cos(t))
                + Z * ((height / 2 - 0.53) * z + 0.53 * sin(t))
                for t in seq(a, a + pi / 2, 4)
            ]
        )
    p.tube(mat, [*corners, corners[0]], r, 7)


def belt(z):
    p = Piece("SamBrowne", "spine_02")
    angles = seq(-pi, pi, 64)

    def ring(a, h, o=0):
        return V(
            (
                (16.92 + o) * cos(a),
                (23.58 + o - (1.72 if keeper else 0.2)) * sin(a),
                z + h - 0.33 * sin(a * 2),
            )
        )

    p.grid(
        hide,
        [
            [ring(a, h, o) for a in angles]
            for h, o in [
                (-2.87, -0.57),
                (-2.87, 0),
                (-2.6, 0.24),
                (2.6, 0.24),
                (2.87, 0),
                (2.87, -0.57),
            ]
        ],
    )
    # Return the belt top to the waist over the spliced panels.
    p.grid(hide, [[ring(a, 2.85, o) for a in angles] for o in (0, -2.36)])
    for h in (-2.41, 2.41):
        p.tube(lining, [ring(a, h, 0.22) for a in angles], 0.092, 4)
    for a in (-1.35, -0.84, -0.43, 0.37, 0.77, 1.5):
        path = seq(a - 0.056, a + 0.056, 4)
        p.grid(
            lining if keeper else hide,
            [
                [ring(u, h, off) for u in path]
                for h, off in [
                    (-3, -0.24),
                    (-3.1, 0.64),
                    (-2.55, 0.93),
                    (2.55, 0.93),
                    (3.1, 0.64),
                    (3, -0.24),
                ]
            ],
        )
        for h in (-1.8, 1.8):
            stud(p, brass, ring(a, h, 0.9), V((cos(a), sin(a), 0)), 0.296, 0.18, 7)
    for a in (-0.99, -0.67, -0.51, -0.31, -0.23, 0.245, 0.585, 0.965):
        stud(p, iron, ring(a, 0, 0.252), V((cos(a), sin(a), 0)), 0.245, 0.12, 7)
    centre = V((18.05, 0.4, z))
    frame(p, centre, 7.27, 5.94, brass, 0.458)
    p.tube(
        brass,
        [centre + Y * y + X * h for y, h in [(-3.56, 0.1), (1, 0.23), (3.71, 0.19)]],
        0.21,
        6,
    )
    p.finish()


def shell(a, z, loose=False):
    depth, span = profile(
        [
            (89, 16, 24),
            (104, 15.2, 21.5),
            (116, 14.6, width[0] + 2),
            (127, 15.26, width[2] + 2.1),
            (140, 16, width[3] + 1.78),
            (149, 15.2, width[4] + 2),
            (153, 14, 23.5),
            (156, 11, 18),
            (158, 8, 8.7),
        ],
        z,
    )
    drape = (
        sin(14 * a + 0.096 * z)
        + 0.38 * sin(26 * a - 0.26 * z)
        + 0.34 * sin(9 * a + 0.24 * z)
    )
    crushed = exp(-(((z - 122) / 9) ** 2)) * sin(0.92 * z + 5 * cos(a * 3.4))
    if loose:
        depth += 0.91 - 1.82 * exp(-(((z - 125) / 8) ** 2))
        span += 1.1
    f = (0.22 if not loose else 0.76) * drape + crushed * (1.18 if loose else 0.92)
    f *= 0.11 + 0.89 * abs(sin(a))
    return V(((depth + f) * cos(a), (span + f) * sin(a), z))


def jacket(loose=False):
    p = Piece("Coat", torso)
    zs = seq(90, 152, 34) + [153, 154, 155, 156, 157, 158]
    segments = (
        [(-pi, pi, charcoal)]
        if loose
        else [
            (-pi, -1.69, navy),
            (-1.69, -0.61, olive),
            (-0.61, 0.14, oxblood),
            (0.14, 1.21, olive),
            (1.21, pi, navy),
        ]
    )
    for start, end, mat in segments:
        angles = seq(start, end, max(6, round((end - start) * 11)))
        p.grid(
            mat,
            [[shell(a, z, loose) for a in angles] for z in zs],
            lambda i, j, angles=angles: (angles[i] * 1.48, zs[j] / 11),
        )
        if not loose:
            p.tube(hide, [shell(start, z) for z in zs], 0.15, 5)
    p.finish()


def arm_axis(s):
    side = "l" if s > 0 else "r"
    return [
        arm.pose.bones[k + "_" + side].head.copy()
        for k in ("upperarm", "lowerarm", "hand")
    ]


def sleeve(s, loose):
    side = "l" if s > 0 else "r"
    shoulder, elbow, wrist = arm_axis(s)

    def weight(q):
        f = smooth(((q - shoulder).length - (q - wrist).length + 9) / 14)
        return {"upperarm_" + side: 1 - f, "lowerarm_" + side: f}

    p = Piece("Sleeve_" + side, weight)
    angles = seq(-pi, pi, 44)

    def against_coat(q):
        # Flatten the inside of a bent sleeve against the coat and belt.
        if q.z > 146:
            return q
        rx = 18.76 if loose else 17.65
        ry = 25.73 if loose else 25.32 - 1.42 * smooth((q.z - 123) / 7)
        d = ((q.x / rx) ** 2 + (q.y / ry) ** 2) ** 0.5
        if d < 1.018:
            q.x *= 1.018 / d
            q.y *= 1.018 / d
        return q

    def tangent(t):
        return (
            (elbow - shoulder)
            .lerp(wrist - elbow, smooth((t - 0.36) / 0.3))
            .normalized()
        )

    def point(a, t, extra=0):
        d = tangent(t)
        u = Y.cross(d).normalized()
        v = d.cross(u)
        centre = (
            shoulder.lerp(elbow, t * 2) if t < 0.5 else elbow.lerp(wrist, (t - 0.5) * 2)
        )
        sag = (sin(a) + 0.43 * sin(3 * a + 5 * t)) * sin(t * pi)
        bunch = sin(47 * t + 1.25 * sin(2 * a + 5 * t) + 0.7 * cos(3 * a)) + 0.39 * sin(
            71 * t - 3 * a + 1.3 * cos(2 * a)
        )
        ridge = sin(7 * a + 0.95 * cos(t * 13)) + 0.37 * sin(12 * a + 2 * t)
        r = blend(8.67, 5.93, t) + 1.26 * exp(-(((t - 0.5) / 0.18) ** 2))
        if loose:
            r += 0.89 + 1.58 * exp(-(((t - 0.71) / 0.137) ** 2))
        strength = (
            (1.18 if loose else 0.78)
            * smooth((t - 0.235) / 0.19)
            * (1 - 0.8 * smooth((t - 0.77) / 0.115))
        )
        r += strength * (bunch + 0.55 * ridge) + extra
        r *= 0.39 + 0.61 * smooth((t - 0.05) / 0.225)
        if loose:
            r -= 1.77 * exp(-(((t - 0.31) / 0.089) ** 2))
            r = blend(r, 6.63, smooth((t - 0.79) / 0.069))
        return against_coat(
            centre
            + (r * cos(a)) * u
            + (r * sin(a)) * v
            + d * (sag * 0.39 + 0.29 * sin(a * 4 + 10 * t) * sin(t * pi))
        )

    ts = seq(0.122, 0.876, 58 if loose else 44)
    rows = [[point(a, t) for a in angles] for t in ts]
    # Remove tight pinches along the elbow while keeping the broad compression folds.
    for _ in range(3):
        rows = (
            [rows[0]]
            + [
                [
                    q.lerp(
                        (rows[j - 1][i] + rows[j + 1][i]) * 0.5, 0.34 if loose else 0.49
                    )
                    for i, q in enumerate(rows[j])
                ]
                for j in range(1, len(rows) - 1)
            ]
            + [rows[-1]]
        )
    p.grid(charcoal if loose else olive, rows, lambda i, j: (i / 8, ts[j] * 4.7))
    # A gusset holds the sleeve under the plate and closes the armhole.
    bridge = V((1, s * 20, 147))
    p.grid(
        charcoal if loose else olive,
        [[bridge + (q - shoulder) * 0.84 + Z * 2 for q in rows[0]], rows[0]],
        lambda i, j: (i / 8, j / 3),
    )
    seam = 11 if s == -1 else 33
    for i in [seam, seam + 1]:
        p.tube(lining if loose else olive, [row[i] for row in rows], 0.11, 4)

    def cuff(a, t):
        d = tangent(1)
        u = Y.cross(d).normalized()
        v = d.cross(u)
        r = (8.25 if loose else 6.7) + 0.42 * cos(3 * a + 0.7) + 0.53 * sin(pi * t)
        q = wrist + d * ((t - 0.82) * (7.8 if loose else 6.4) + 0.44 * sin(2 * a))
        return against_coat(q + (u * cos(a) + v * sin(a)) * r)

    p.grid(
        drab if loose else navy,
        [[cuff(a, t) for a in angles] for t in seq(0, 1, 6)],
        lambda i, j: (i / 8, j / 10),
    )
    for t in (0, 1):
        p.tube(
            lining if loose else edge,
            [cuff(a, t) for a in angles],
            0.35 if loose else 0.185,
            6,
        )
    if loose:
        p.grid(
            charcoal,
            [
                [cuff(a, 1).lerp(wrist + tangent(1) * 1.3, k) for a in angles]
                for k in (0, 0.18, 0.265)
            ],
            lambda i, j: (i / 8, j / 3),
        )
        p.tube(drab, [cuff(a, 0.925) for a in angles], 0.153, 5)
        for h in (0.075, 0.859):
            p.tube(hide, [cuff(a, h) for a in angles], 0.083, 4)
        for a in angles[::2]:
            p.tube(thread, [cuff(a, 0.91), cuff(a + 0.062, 0.909)], 0.059, 4)
    p.finish()


def shoulder(s, loose):
    side = "l" if s > 0 else "r"
    p = Piece("Guard_" + side, "upperarm_" + side)

    def guard(a, t, h=0):
        angle = a * (1.19 + 0.23 * t)
        r = 12.4 + 0.2 * t + h + (1.75 if loose else 0)
        return V(
            (
                r * sin(angle) + (3.95 if loose else -1.65) * t,
                s * (18.5 + 8.8 * t + r * (0.26 + 0.31 * t) * cos(angle)),
                151.6 - 12.9 * t + r * (0.46 - 0.11 * t) * cos(angle) - 1.3 * a * a,
            )
        )

    us = seq(-1, 1, 24)

    def plate(start, end, lift, mat):
        ts = seq(start, end, 10)
        p.grid(
            mat,
            [[guard(a, t, lift) for a in us] for t in ts],
            lambda i, j: (i / 9, j / 12),
            s < 0,
        )
        p.grid(
            iron,
            [
                [guard(a, end, lift) - V((0, s * 0.14, h)) for a in us]
                for h in (0, 0.64)
            ],
            flip=s < 0,
        )
        for a in (-1, 1):
            p.grid(
                iron,
                [[guard(a, t, lift) - X * (0.72 * a * h) for t in ts] for h in (0, 1)],
                flip=s * a < 0,
            )
        for t in (start, end):
            path = [guard(a, t, lift) for a in us]
            p.tube(iron, path, 0.365, 6)
            p.tube(lining, [guard(a, t, lift + 0.28) for a in us], 0.146, 5)
        for a in (-1, 1):
            p.tube(iron, [guard(a, t, lift) for t in ts], 0.31, 6)
            for t in (start + 0.11, end - 0.105):
                q = guard(a * 0.885, t, lift)
                stud(p, iron, q, V((a, s * 0.34, 0.28)).normalized(), 0.414, 0.27, 9)

    plate(0.49, 1.21 if loose else 1.355, 0.1, red)
    plate(-0.12, 0.91 if loose else 1.028, 1.16, red if loose else cream)
    p.finish()
