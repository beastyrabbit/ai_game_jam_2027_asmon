"""Read FBX data back independently of the in-memory Blender scene."""

from pathlib import Path
import bpy, json, os
from io_scene_fbx import parse_fbx

src = Path(__file__).resolve().parent
docs = src.parents[1] / "_bmad-output/pflanzen"


def child(node, key):
    return next(e for e in node.elems if e.id == key)


def prop(node, key):
    return next(
        e.props[-1] for e in child(node, b"Properties70").elems if e.props[0] == key
    )


def check(path, expected):
    root, version = parse_fbx.parse(str(path))
    assert abs(prop(child(root, b"GlobalSettings"), b"UnitScaleFactor") - 1) < 1e-6
    objects = child(root, b"Objects").elems
    assert sum(o.id == b"Material" for o in objects) == 1
    group = next(o for o in objects if o.props[-1] == b"LodGroup")
    links = child(root, b"Connections").elems
    parent = {e.props[1]: e.props[2] for e in links if e.props[0] == b"OO"}
    models = {
        o.props[0]: o.props[1].split(b"\0")[0].decode()
        for o in objects
        if o.id == b"Model"
    }
    lods = [
        models[e.props[1]]
        for e in links
        if e.props[2] == parent[group.props[0]] and e.props[1] in models
    ]
    assert lods == [
        path.stem + "_LOD" + str(i) for i in range(len(expected["triangles"]))
    ], lods
    count = 0
    for o in objects:
        if o.id != b"Geometry":
            continue
        name = models[parent[o.props[0]]]
        if name.startswith("UCX_" + lods[0] + "_"):
            count += 1
            continue
        level = lods.index(name)
        z = child(o, b"Vertices").props[0][2::3]
        if level == 0:
            assert abs(max(z) - expected["height_cm"]) < 0.51
        points[name] = list(zip(*[iter(child(o, b"Vertices").props[0])] * 3))
        assert (
            len(child(o, b"PolygonVertexIndex").props[0])
            == 3 * expected["triangles"][level]
        )
        rgba = child(child(o, b"LayerElementColor"), b"Colors").props[0]
        if len(lods) == 4:
            assert (
                min(rgba[::4]) == 0 and max(rgba[::4]) > 0.94 and max(rgba[1::4]) == 1
            )
        if name.startswith("SM_P_Harz"):
            assert min(rgba[3::4]) == 0 and max(rgba[3::4]) == 1
        if name.startswith("SM_P_Schleier"):
            assert min(rgba[::4]) == 0 and max(rgba[::4]) == 1
        assert child(o, b"LayerElementUV")
    assert count == expected["collision"]
    assert expected["bytes"] == path.stat().st_size
    print(path.name, lods, count)


from mathutils import Vector, Euler
from math import radians

points = {}
blend = src / "Pflanzen.blend"
assert os.fsencode(Path.home()) not in blend.read_bytes()
bpy.ops.wm.open_mainfile(filepath=str(blend), load_ui=False)
tex = bpy.data.images["T_Wetland.png"]
assert tex.packed_file and tuple(tex.size) == (2048, 2048)
out = src.parent / "export/plants"
report = json.loads((docs / "models.json").read_text())
for path in out.rglob("*.fbx"):
    check(path, report[path.stem])
for name, record in json.loads((out / "plants.json").read_text()).items():
    assert record["far"] in report
    if record["number"] == 1:
        capsules = [p for p in record["parts"] if p.get("kind") == "Harz"]
        assert len(capsules) == 15
        assert all(
            p["pivot_cm"] == p["cm"] and p["suspension_cm"] > 0 for p in capsules
        )
    for level in range(3 if name in report else 1):
        suffix = "_LOD" + str(level)
        actual = (
            points[name + suffix]
            if name in report
            else [v.co for v in bpy.data.objects[name + "_source"].data.vertices]
        )
        derived = []
        for part in record["parts"]:
            x, y, z = part["cm"]
            m = Euler(
                tuple(map(radians, (part["roll"], -part["pitch"], -part["yaw"])))
            ).to_matrix()
            for v in points[part["mesh"] + suffix]:
                derived.append(
                    Vector((x, -y, z)) + m @ (Vector(v) * Vector(part["scale"]))
                )
        error = max(
            (Vector(a) - b).length for a, b in zip(actual, derived, strict=True)
        )
        assert error < 0.002, (name, level, error)
        print(name, level, error)

# Approximate a moving 1.80 m capsule (radius 34 cm) by a swept vertical
# segment. Test multiple complete straight paths through the root centre.
from mathutils.bvhtree import BVHTree
from math import cos, sin, pi

for h in (1200, 1800, 2600):
    prefix = f"UCX_SM_Schirmbaum_{h}_LOD0_"
    vertices = []
    faces = []
    for ob in bpy.context.scene.objects:
        if ob.name.startswith(prefix):
            offset = len(vertices)
            vertices.extend(v.co.copy() for v in ob.data.vertices)
            faces.extend([offset + i for i in f.vertices] for f in ob.data.polygons)
    assert vertices
    tree = BVHTree.FromPolygons(vertices, faces)
    routes = []
    for degrees in range(0, 180, 3):
        a = degrees * pi / 180
        dx, dy = cos(a), sin(a)
        # 40 cm is conservative for an 8 cm sampling grid and 34 cm radius.
        for shift in range(-96, 97, 12):
            if all(
                tree.find_nearest((dx * t - dy * shift, dy * t + dx * shift, z), 40)[0]
                is None
                for t in range(-h // 4, h // 4 + 1, 8)
                for z in range(34, 147, 8)
            ):
                routes.append((degrees, shift))
                break
    print("Paths", h, len(routes), routes[:5])
    assert bool(routes) == (h != 1200)
