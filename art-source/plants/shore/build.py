"""Generate a ten metre marsh study, in cm. Supply the prepared scan directory after --."""

from pathlib import Path
import bpy, sys, json, math, random
import numpy as np
from math import sin, cos, tau, pi
from mathutils import Vector as V

base = Path(__file__).resolve().parent
src = base.parent
docs = src.parents[1] / "_bmad-output/pflanzen"
cache = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
import os

os.chdir(cache)
rng = random.Random(301)
R = rng.uniform
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
sc.unit_settings.system = "METRIC"
sc.unit_settings.scale_length = 0.01
sc.unit_settings.length_unit = "CENTIMETERS"
sc.render.filepath = "//"
bpy.context.preferences.filepaths.save_version = 0
exec((base / "surfaces.py").read_text())


def place(mesh, pos, angle=0, k=1, tilt=(0, 0)):
    o = bpy.data.objects.new(mesh.name, mesh)
    sc.collection.objects.link(o)
    o.location = pos
    o.rotation_euler = (*tilt, angle)
    o.scale = (k,) * 3 if isinstance(k, (float, int)) else k
    return o


def mesh(name, verts, faces, mat, uv=None):
    m = bpy.data.meshes.new(name)
    m.from_pydata(verts, [], faces)
    m.materials.append(mat)
    if uv is not None:
        layer = m.uv_layers.new()
        indices = np.empty(len(m.loops), dtype="i")
        m.loops.foreach_get("vertex_index", indices)
        layer.data.foreach_set("uv", np.asarray(uv, dtype="f")[indices].ravel())
    m.polygons.foreach_set("use_smooth", np.ones(len(m.polygons), dtype=bool))
    return m


def scan(key, count, limit):
    path = cache / key
    data = json.loads((path / (key + ".gltf")).read_text())
    raw = (path / data["buffers"][0]["uri"]).read_bytes()

    def read(i):
        a = data["accessors"][i]
        buf = data["bufferViews"][a["bufferView"]]
        cols = {"SCALAR": 1, "VEC3": 3, "VEC2": 2}[a["type"]]
        return np.frombuffer(
            raw,
            dtype={5123: "<u2", 5125: "<u4", 5126: "<f4"}[a["componentType"]],
            count=cols * a["count"],
            offset=buf.get("byteOffset", 0) + a.get("byteOffset", 0),
        ).reshape(-1, cols)

    mat = organic(key)
    parts = []
    for i, record in enumerate(data["meshes"][:count]):
        p = record["primitives"][0]
        xyz = read(p["attributes"]["POSITION"])[:, [0, 2, 1]] * [100, -100, 100]
        uv = read(p["attributes"]["TEXCOORD_0"]) * [1, -1] + [0, 1]
        if key == "fern_02":
            xyz[:, 2] *= 1.48
            xyz[:, 0] += 0.009 * xyz[:, 2] ** 2
        if key == "single_root":
            xyz[:, 1] += 25
            xyz[:, 2] += 18 * np.sin(xyz[:, 1] / 49)
        if key == "tree_stump_01":
            xyz[:, 2] *= 1.59
            xyz[:, 0] += 0.006 * xyz[:, 2] ** 2
        if key == "root_cluster_01":
            xyz[:, 2] *= 1.28
        m = mesh(
            key + str(i),
            xyz.tolist(),
            read(p["indices"]).reshape(-1, 3).tolist(),
            mat,
            uv,
        )
        if len(m.polygons) > limit:
            ob = place(m, (0, 0, 0))
            bpy.context.view_layer.objects.active = ob
            mod = ob.modifiers.new("Reduce", "DECIMATE")
            mod.ratio = limit / len(m.polygons)
            bpy.ops.object.modifier_apply(modifier=mod.name)
            m = ob.data
            bpy.data.objects.remove(ob, do_unlink=True)
        parts.append(m)
    return parts


exec((base / "terrain.py").read_text())


def land():
    n = 151
    xy = [
        (i * 1000 / (n - 1) - 500, j * 1000 / (n - 1) - 500)
        for j in range(n)
        for i in range(n)
    ]
    return mesh(
        "Shore",
        [(x, y, ground(x, y)) for x, y in xy],
        [(i, i + 1, i + 1 + n, i + n) for i in range(n * n - n) if (i + 1) % n],
        organic("forest_floor"),
        [(x / 185, y / 185) for x, y in xy],
    )


def crown(m):
    # Split the old atlas into surface types and restore full leaf UV space.
    m.materials.clear()
    for mat in surfaces:
        m.materials.append(mat)
    coords = m.uv_layers.active.data
    for f in m.polygons:
        x, y = coords[f.loop_start].uv
        if y > 0.5:
            f.material_index = int(x > 0.5)
            if x > 0.5:
                for i in f.loop_indices:
                    u, v = coords[i].uv
                    coords[i].uv = ((u - 0.5125) / 0.475, (v - 0.5125) / 0.475)
        elif x < 0.25 and y > 0.25:
            f.material_index = 2
        else:
            f.material_index = 3


def lily():
    pts = []
    faces = []
    uv = []
    for i in range(7):
        a = i * 2.4
        size = R(5, 14)
        for j in range(10):
            t = j / 9
            for b in (-1, 0, 1):
                u = sin(t * pi) ** 0.63 * size * 0.34 * b
                pts.append(
                    (
                        size * t * cos(a) - u * sin(a),
                        size * t * sin(a) + u * cos(a),
                        0.12 + i * 0.045 + 0.28 * abs(b) + t**5 * size * 0.11,
                    )
                )
                uv.append((0.5 + 0.46 * b, t))
                k = len(pts) - 1
                if j and b != -1:
                    faces.append((k - 4, k - 1, k, k - 3))
    return mesh("Whorl", pts, faces, organic("pad"), uv)


surface_water = stream()
floor = land()
place(floor, (0, 0, 0))
water = mesh(
    "River",
    [(-500, -500, 0), (500, -500, 0), (500, 500, 0), (-500, 500, 0)],
    [(0, 1, 2, 3)],
    surface_water,
)
place(water, (0, 0, 0))
root_kind = next(
    (k for k in ("Bogen", "Flut", "Geflecht") if k in sys.argv), "Geflecht"
)
with bpy.data.libraries.load(str(src / "Nahmodelle.blend"), link=False) as (a, b):
    b.meshes = [
        "SM_Nah_Schirmbaum_1200_LOD0",
        "SM_Nah_Hohlstamm_1600_LOD0",
        "SM_Nah_Wurzel_" + root_kind + "_LOD0",
        "SM_Nah_Baumpilz_LOD0",
    ]
gold, hollow, stilt, cap = [m.copy() for m in b.meshes]
for tree, pos, angle, k in [
    (gold, (-245, 153), 2.3, 0.73),
    (hollow, (240, 334), -0.42, 0.62),
]:
    ob = place(tree, (*pos, ground(*pos) - (26 if tree == hollow else 4)), angle, k)
    if tree == gold:
        gold_tree = ob
    if tree == hollow:
        trunk = ob
        root_object = place(stilt, (0, 0, 0))
        root_object.parent = trunk
if "before" not in sys.argv:
    pod = shader("Amber", (0.51, 0.216, 0.038), 0.24)
    setin(bs, "Transmission Weight", 0.47)
    setin(bs, "Emission Color", (0.96, 0.32, 0.034, 1))
    setin(bs, "Emission Strength", remap(turbulence(18), 0.24, 0.75, 0.22, 31))
    setin(bs, "Normal", relief(turbulence(1.7), 0.074))
    surfaces = [organic("bark_willow"), organic("fan"), pod, organic("pad")]
    for tree in (gold, hollow):
        crown(tree)
    # Fade across UV islands and the shared trunk/root collar.
    from mathutils.kdtree import KDTree

    for m in (hollow, stilt):
        uv = m.uv_layers["Grain"].data
        coord = {}
        seam = set()
        for loop in m.loops:
            i = loop.vertex_index
            p = uv[loop.index].uv
            delta = p - coord.setdefault(i, p.copy())
            if delta.length > 0.001 or abs(m.vertices[i].co.z - 206) < 0.001:
                seam.add(i)
        tree_index = KDTree(len(seam))
        for i in seam:
            tree_index.insert(m.vertices[i].co, i)
        tree_index.balance()
        blend = m.attributes.new("BarkBlend", "FLOAT", "POINT")
        for vertex in m.vertices:
            distance = tree_index.find(vertex.co)[2]
            t = min(1, distance / 28)
            blend.data[vertex.index].value = t * t * (3 - 2 * t)
    wood = organic("bark_willow", sparse=True)
    hollow.materials[0] = wood
    stilt.materials.clear()
    stilt.materials.append(wood)
    exec((base / "fungi.py").read_text())
    if seed and "legacy" not in sys.argv:
        exec((base / "residents.py").read_text())
    exec((base / "bank.py").read_text())
    exec((base / "canopy.py").read_text())
else:
    plain = shader("Old earth", (0.08, 0.053, 0.035))
    floor.materials[0] = plain
    water.materials[0] = shader("Old channel", (0.3, 0.23, 0.26), 0.23)
    exec((base / "baseline.py").read_text())
exec((base / "light.py").read_text())
