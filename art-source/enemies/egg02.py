"""Static clutch. The live shell and its warning share a mesh. No new rig or bitmaps."""

from pathlib import Path
import bpy, sys, json, numpy as np
from math import sin, cos, pi, exp
from mathutils.bvhtree import BVHTree

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here))
from carapace02 import bk, studio, picture, delivery

args = sys.argv[sys.argv.index("--") + 1 :]
out = Path(args[0]).resolve()
out.mkdir(parents=True, exist_ok=True)
sc = bk.reset()
with bpy.data.libraries.load(str(here / "Runner02.blend")) as (src, dst):
    dst.materials = ["M_Husk_Resin"]
for im in bpy.data.images:
    if im.packed_file:
        im.filepath_raw = "//" + Path(im.filepath_raw).name
        for packed in im.packed_files:
            packed.filepath = im.filepath_raw
(resin,) = dst.materials
ivory = resin.copy()
ivory.name = "M_Brood_Silk"
lining = resin.copy()
lining.name = "M_Brood_Lining"
for mat, energy in [(ivory, 0.04), (lining, 0.08)]:
    mat.node_tree.nodes["Principled BSDF"].inputs[
        "Emission Strength"
    ].default_value = energy
    mat.node_tree.nodes["Normal Map"].inputs["Strength"].default_value = 0.58
wet = resin.copy()
wet.name = "M_Brood_Membrane"
wet.node_tree.nodes["Principled BSDF"].inputs["Emission Strength"].default_value = 0.37
core = resin.copy()
core.name = "M_Brood_Germ"
light = core.node_tree.nodes["Principled BSDF"].inputs["Emission Strength"]
light.default_value = 1.6
eggs = [
    (0, 0, 27, 83),
    (39, 27, 15, 38),
    (23, -42, 16, 45),
    (-30, 37, 14, 39),
    (-40, -25, 17, 51),
]


def build(state, lod):
    pts = []
    faces = []

    cols = []
    slots = []
    starts = []
    skin_uv = {}
    for i, (cx, cy, r, h) in enumerate(eggs):
        n = [64, 28][lod] if not i else [28, 12][lod]
        m = [28, 13][lod] if not i else [14, 8][lod]
        if state != "Whole":
            m = max(4, m // (2 if state == "Open" else 3) - 1)
        offset = len(pts)
        starts.append((offset, n, m))
        broken = state == "Broken"
        alive = state == "Whole"

        def add(a, t, inner=False):
            # A common angular coordinate keeps the cracked inner lip inside its outer wall.
            phase = 7 * a + 1.23 * i + 1.81 * t + 0.61 * sin(3 * a + 5 * t + i)
            rib = (0.5 + 0.5 * cos(phase)) ** 6
            lace = (
                0.5 + 0.5 * cos(13 * a + 9 * t + 0.8 * sin(9 * a - 15 * t) + i)
            ) ** 5
            patch = 0.75 + 0.19 * sin(4 * a + 11 * t + i) + 0.12 * sin(15 * a - 18 * t)
            q = 0.5 - 0.5 * cos(pi * t)
            if not alive:
                fracture = (
                    0.48
                    + 0.087 * sin(5 * a + i)
                    + 0.064 * cos(9 * a + i)
                    + 0.032 * sin(19 * a + 0.6 * i)
                    + 0.024 * cos(27 * a)
                )
                if broken:
                    fracture = 0.17 + 0.085 * sin(6 * a + i) + 0.052 * cos(17 * a - i)
                q = t * fracture
            height = h * q
            rad = r * max(0, sin(pi * q)) ** 0.48 * (1.12 - 0.29 * q)
            rad *= (
                1
                + (0.012 if alive else 0.023) * rib
                + 0.005 * lace
                + 0.008 * cos(3 * a + i + q * 4)
            )
            if not alive:
                rad += r * t**5 * (0.041 + 0.03 * cos(5 * a + i))
                if broken:
                    rad = r * (
                        0.84 * t**0.56
                        + 0.165 * t * cos(6 * a + i)
                        + 0.052 * t * sin(11 * a + i)
                    )
                    height *= 0.72
                if inner:
                    rad *= 0.88 if lod else 0.944
                    height += (
                        (0.082 if lod else 0.049)
                        * h
                        * (1 - t)
                        * (0.26 if broken else 1)
                    )
            if not alive and not broken:
                # The last band rolls out, exposing the moist inner edge.
                curl = max(0, (t - 0.77) / 0.23)
                rad += r * 0.098 * curl**2
                height -= h * 0.049 * curl**3
                if inner:
                    height += 0.015 * h * curl
            if t == 0 or (t == 1 and alive):
                rad = 0
            x = cx + rad * cos(a)
            y = cy + rad * sin(a)
            if inner:
                tint = np.array([0.46, 0.175, 0.048]) * (0.45 + 0.47 * t + 0.35 * lace)
                if t > 0.96:
                    tint = np.array([0.76, 0.49, 0.21])
            elif not alive:
                tint = np.array(
                    [0.32, 0.19, 0.085] if broken else [0.85, 0.49, 0.236]
                ) * (0.34 + rib + 0.54 * patch + 0.23 * lace)
                if t > 0.965:
                    tint = np.array([0.975, 0.77, 0.46])
            else:
                # Project the curled brood and yolk into the opaque vertex colour.
                u = sin(a - 0.51 + i * 1.94) * rad / r
                v = (q - 0.44) * 2.8
                angle = 0.13 + 0.33 * sin(i * 1.41)
                u, v = u * cos(angle) - v * sin(angle), u * sin(angle) + v * cos(angle)
                yolk = exp(-((u + 0.13) ** 2 + (0.89 * v + 0.071) ** 2) / 0.124)
                theta = np.arctan2(v - 0.018, u)
                turn = (2.18 - theta) % (2 * pi)
                width = 0.08 + 0.15 * max(0, 1 - turn / 4.29)
                arc = (
                    abs(
                        np.hypot(u, v) - (0.545 + 0.039 * cos(5 * theta) - 0.021 * turn)
                    )
                    / width
                )
                head = np.hypot(u + 0.274, v - 0.354) / 0.288
                shade = exp(-(min(head, arc if turn < 4.39 else 9) ** 3))
                tint = (
                    np.array([0.63, 0.163, 0.016]) + np.array([0.47, 0.56, 0.11]) * yolk
                ) * (0.93 + 0.15 * patch)
                tint = (
                    tint * (1 - 0.937 * shade) + np.array([0.032, 0.009, 0.002]) * shade
                )
                tint += np.array([0.046, 0.028, 0.012]) * (rib + 0.48 * lace)
                if q < 0.13 + 0.10 * rib:
                    tint = np.array([0.49, 0.21, 0.048]) * (
                        0.48 + 0.38 * rib + 0.14 * patch
                    )
                if not i:
                    seam = 0.729 + 0.032 * cos(7 * a + 0.8)
                    if q > seam - 0.071:
                        tint = np.array([0.23, 0.102, 0.027]) * (0.59 + 0.54 * rib)
                    if q > seam - 0.015:
                        tint = np.array([0.91, 0.73, 0.38]) * (0.84 + 0.23 * rib)
                    if q > seam + 0.04:
                        tint = np.array([0.63, 1, 0.057]) * (
                            0.7 + 0.3 * patch - 0.29 * lace
                        )
                        tint *= 1 - 0.65 * exp(-(((q - 0.934) / 0.033) ** 2)) * (
                            0.6 + 0.4 * cos(2 * a)
                        )
                tint *= 0.51 + 0.49 * min(q * 4, 1)
            if t == 0:
                tint *= 0.31
            pts.append((x, y, height))
            cols.append((*np.clip(tint, 0, 1), 1))

        rings = [(j / m, False) for j in range(m + 1)]
        if not alive:
            rings += [(j / m, True) for j in range(m, -1, -1)]
        prev = None
        for k, (t, inner) in enumerate(rings):
            start = len(pts)
            count = 1 if k in [0, len(rings) - 1] else n
            for j in range(count):
                add(2 * pi * j / n, t, inner)
            if k:
                for j in range(n):
                    jj = (j + 1) % n
                    ids = [prev + j, prev + jj, start + jj, start + j]
                    if k == 1:
                        ids = [offset, start + jj, start + j]
                    if count == 1:
                        ids = [prev + j, prev + jj, start]
                    slot = 0
                    if alive:
                        if k > m * 0.20:
                            slot = 1
                        if not i and k > m * 0.665:
                            slot = 2
                    elif inner and k > m + 1:
                        slot = 1
                    # Triangulate before export so cracks have the same edges in the game and test.
                    for tri in [(0, 1, 2)] if len(ids) == 3 else [(0, 1, 2), (0, 2, 3)]:
                        faces.append(tuple(ids[l] for l in tri))
                        slots.append(slot)
                        if alive and slot == 1:
                            # Integer repeats make both sides of the wrap agree. Reuse an
                            # identical U at the pole, limiting distortion to the last fan.
                            repeat = round(2 * pi * r / 31)
                            st = [(j, k - 1), (j + 1, k - 1), (j + 1, k), (j, k)]
                            if count == 1:
                                st = [(j, k - 1), (j + 1, k - 1), (j + 0.5, k)]
                            skin_uv[len(faces) - 1] = [
                                (
                                    st[v][0] * repeat / n + i * 0.173,
                                    st[v][1] / m * h * 1.35 / 31,
                                )
                                for v in tri
                            ]
            prev = start
    # Silk anchors meet shell vertices. Reject strands that would cross the clutch.
    if state != "Broken":
        rng = np.random.default_rng(413)
        for i in range(1, len(eggs)):
            direction = np.array(eggs[i][:2], float)
            direction /= np.linalg.norm(direction)
            side = np.array([-direction[1], direction[0], 0.0])
            links = 2 if lod else 6
            roots = 3 if lod else 7
            attached = 0
            for j in range(links + roots):
                root = j >= links
                t = j / (links - 1)
                level = (
                    (0.44 if j == 0 else 0.13 + 0.17 * rng.random())
                    if state == "Whole"
                    else 0.28
                )

                def anchor(idx, sign, angle, q):
                    base, n, m = starts[idx]
                    ring = max(1, round(q * m))
                    phi = (
                        np.arctan2(direction[1], direction[0])
                        + (pi if sign == -1 else 0)
                        + sign * angle
                    )
                    return base + 1 + n * (ring - 1) + round(phi * n / (2 * pi)) % n

                a = anchor(0, 1, (t - 0.5) * 1.25, level)
                b = anchor(i, -1, (t - 0.5) * 1.77, 0.35 + rng.random() * 0.22)
                if root:
                    phi = ((j - links) / (roots - 1) - 0.5) * 3.58
                    a = anchor(i, 1, phi, 0.29 if alive else 0.34)
                    angle = np.arctan2(direction[1], direction[0]) + phi
                    radius = eggs[i][2] * (1.45 + 0.53 * rng.random())
                    end = np.array(
                        [
                            eggs[i][0] + radius * cos(angle),
                            eggs[i][1] + radius * sin(angle),
                            0,
                        ]
                    )
                    b = len(pts)
                    pts.append(tuple(end))
                    side = np.array([-sin(angle), cos(angle), 0.0])
                begin, end = np.array(pts[a]), np.array(pts[b])
                if np.linalg.norm(begin - end) < 3:
                    continue
                old = len(pts) - int(root)
                tris = []
                last = [a] * 4
                sag = min(begin[2], end[2]) * 0.45
                for l in range(1, 7):
                    k = l / 6
                    ring = [b] * 4
                    if l < 6:
                        center = begin * (1 - k) + end * k - [0, 0, sag * sin(pi * k)]
                        thickness = (0.46 if j % 3 else 0.96) * (
                            0.44 + 2.6 * (k - 0.5) ** 2
                        )
                        if root:
                            center = (
                                begin * (1 - k)
                                + end * k
                                + side * 1.54 * sin(k * pi * 2 + i)
                            )
                            center[2] = begin[2] * (1 - k) ** 2 + 0.12
                            thickness = (1 - k) * 1.47 + 0.13
                        ring = []
                        for h1 in range(4):
                            ang = pi * 0.5 * h1
                            ring.append(len(pts))
                            pts.append(
                                tuple(
                                    center
                                    + thickness * side * cos(ang)
                                    + [
                                        0,
                                        0,
                                        min(center[2] * 0.94, thickness) * sin(ang),
                                    ]
                                )
                            )
                    for s in range(4):
                        u = (s + 1) % 4
                        for tri in [
                            (last[s], last[u], ring[u]),
                            (last[s], ring[u], ring[s]),
                        ]:
                            if len(set(tri)) == 3:
                                tris.append(tri)
                    last = ring
                trial = BVHTree.FromPolygons(pts, tris, all_triangles=True)
                shell = BVHTree.FromPolygons(pts, faces, all_triangles=True)
                if any(
                    not set(tris[u]).intersection(faces[v])
                    for u, v in trial.overlap(shell)
                ):
                    del pts[old:]
                    continue
                if root:
                    attached += 1
                cols.extend(
                    [(0.34, 0.123, 0.021, 1) if root else (0.89, 0.65, 0.31, 1)]
                    * (len(pts) - old)
                )
                faces.extend(tris)
                slots.extend([0] * len(tris))

            assert attached > 0, (i, state, lod)
    # Dominant-axis projection keeps the texture scale uniform, including the poles.
    triangles = np.asarray(pts)[np.asarray(faces)]
    normals = np.cross(
        triangles[:, 1] - triangles[:, 0], triangles[:, 2] - triangles[:, 0]
    )
    axes = np.argmax(abs(normals), axis=1)
    uv = np.empty((len(faces), 3, 2))
    for axis in range(3):
        uv[axes == axis] = np.delete(triangles[axes == axis], axis, axis=2) / 31
    for idx, st in skin_uv.items():
        uv[idx] = st
    name = "SM_BroodEgg_" + state + ("_LOD1" if lod else "")
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(pts, [], faces)
    mesh.update()
    assert not mesh.validate()
    for mat in [ivory, wet, core] if state == "Whole" else [ivory, lining]:
        mesh.materials.append(mat)
    mesh.polygons.foreach_set("material_index", np.array(slots, "i"))
    mesh.polygons.foreach_set("use_smooth", np.ones(len(faces), bool))
    mesh.set_sharp_from_angle(angle=1.12)
    mesh.uv_layers.new(name="Stock").data.foreach_set("uv", np.array(uv, "f").ravel())
    mesh.color_attributes.new(
        name="Wear", type="FLOAT_COLOR", domain="POINT"
    ).data.foreach_set("color", np.array(cols, "f").ravel())
    obj = bpy.data.objects.new(name, mesh)
    sc.collection.objects.link(obj)
    return obj


def audit(mesh):
    pts = [v.co[:] for v in mesh.vertices]
    faces = [tuple(f.vertices) for f in mesh.polygons]
    tree = BVHTree.FromPolygons(pts, faces, all_triangles=True)
    hits = [
        (i, j)
        for i, j in tree.overlap(tree)
        if i < j and not set(faces[i]).intersection(faces[j])
    ]
    assert not hits, (mesh.name, len(hits), hits[:5])
    assert min(p[2] for p in pts) == 0
    assert min(p.area for p in mesh.polygons) > 0.00001
    assert mesh.uv_layers.get("Stock") and mesh.color_attributes.get("Wear")
    return len(faces)


if "probe" in args:
    obj = build("Whole", 0)
    studio(7, (720, 540))
    picture("Runner", (0, 0, 51), 142, out / "probe.png", (476, 272, 312))
    sys.exit(0)
report = dict(
    id="brood_egg",
    scale=1.5,
    weak_cm=[0, 0, 73],
    radius_cm=13,
    meshes={},
    materials={
        ivory.name: dict(map="Resin", emission=0.04, normal=0.58),
        lining.name: dict(map="Resin", emission=0.08, normal=0.58),
        wet.name: dict(map="Resin", emission=0.37),
        core.name: dict(map="Resin", emission=1.6),
    },
    pulse=[],
    fps=30,
)
objects = {}
for state in ["Whole", "Open", "Broken"]:
    for lod in [0, 1]:
        obj = build(state, lod)
        path = out / (obj.name + ".fbx")
        n = audit(obj.data)
        assert n <= 9000, n
        delivery.fbx(str(path), [obj], {"MESH"})
        report["meshes"][path.name] = dict(triangles=n, bytes=path.stat().st_size)
        obj.hide_render = bool(lod or state != "Whole")
        obj.hide_set(obj.hide_render)
        if not lod:
            objects[state] = obj
if "test" in args:
    sys.exit(0)
live = objects["Whole"]
for f in range(25):
    q = (0.5 - 0.5 * cos(2 * pi * f / 24)) ** 2
    live.scale = (1 + 0.021 * q, 1 + 0.021 * q, 1 + 0.082 * q)
    light.default_value = 1.6 + 5.4 * q
    live.keyframe_insert(data_path="scale", frame=f)
    light.keyframe_insert(data_path="default_value", frame=f)
    report["pulse"].append(
        [
            f,
            round(live.scale.x, 5),
            round(live.scale.z, 5),
            round(light.default_value, 5),
        ]
    )
sc.frame_start = 0
sc.frame_end = 24
sc.frame_set(0)
sc.render.filepath = "//"
bpy.data.libraries.write(
    str(out / "BroodEgg02.blend"), {sc}, fake_user=True, compress=True
)
studio(10, (752, 546))
for state in ["Whole", "Pulse", "Open", "Broken"]:
    for key, obj in objects.items():
        obj.hide_render = key != ("Whole" if state == "Pulse" else state)
    sc.frame_set(12 if state == "Pulse" else 0)
    picture("Runner", (0, 0, 36), 182, out / (state + ".png"), (442, 231, 342))
for fn, row in report["meshes"].items():
    bk.reset()
    bpy.ops.import_scene.fbx(filepath=str(out / fn))
    (ob,) = bpy.context.scene.objects
    assert audit(ob.data) == row["triangles"]
    print(fn, row, flush=True)
(out / "BroodEgg02.json").write_text(json.dumps(report, indent=2) + "\n")
