"""Read FBX data back independently of the in-memory Blender scene."""

from pathlib import Path
import bpy, json, os, sys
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
    woods = path.stem.startswith("SM_Wald_Krone")
    assert sum(o.id == b"Material" for o in objects) == (2 if woods else 1)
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
        if "waldholz" in sys.argv:
            from collections import Counter

            indices = child(o, b"PolygonVertexIndex").props[0]
            edges = Counter()
            for a, b, c in zip(*[iter(indices)] * 3):
                c = ~c
                edges.update(
                    (min(i, j), max(i, j)) for i, j in [(a, b), (b, c), (c, a)]
                )
            assert set(edges.values()) == {1, 2}
            rims[name] = [e for e, count in edges.items() if count == 1]
        z = child(o, b"Vertices").props[0][2::3]
        if level == 0:
            assert abs(max(z) - expected["height_cm"]) < 0.51
        points[name] = list(zip(*[iter(child(o, b"Vertices").props[0])] * 3))
        assert (
            len(child(o, b"PolygonVertexIndex").props[0])
            == 3 * expected["triangles"][level]
        )
        rgba = child(child(o, b"LayerElementColor"), b"Colors").props[0]
        if name.startswith("SM_Auf_"):
            assert len(lods) == 4 and expected["collision"] == 0
            assert min(rgba[::4]) == 0 and max(rgba[::4]) <= 0.41
            if level == 0:
                assert max(rgba[2::4]) == 1 or max(rgba[1::4]) == 1
        elif woods:
            slots = child(child(o, b"LayerElementMaterial"), b"Materials").props[0]
            assert set(slots) == {0, 1} and len(slots) == expected["triangles"][level]
            assert min(rgba[::4]) == 0 and 0.3 < max(rgba[::4]) < 0.65
            assert min(rgba[1::4]) == 0 and max(rgba[1::4]) == 1
        elif name.startswith("SM_A1_"):
            assert min(rgba[::4]) == 0
            assert max(rgba[::4]) <= (0.082 if "Krone" in name else 0)
        elif name.startswith(("SM_Luft_", "SM_Totholz")):
            assert max(rgba[2::4]) == 0
            assert min(rgba[::4]) == 0
            if name.startswith("SM_Luft_") and "Spore" not in name:
                assert max(rgba[::4]) == 1
        elif name.startswith("SM_Nah_Laub"):
            assert expected["collision"] == 0
            peak = (0.63, 0.63, 0.39, 0.34)[level]
            assert min(rgba[::4]) == 0 and abs(max(rgba[::4]) - peak) < 0.005
            assert max(rgba[1::4]) == 1
        elif name.startswith(
            ("SM_Nah_Wurzel_", "SM_Nah_Baumpilz", "SM_Nah_Hohlstamm_", "SM_Nah_Ast")
        ):
            assert max(rgba[::4]) == min(rgba[::4]) == 0
        elif (
            name.startswith("SM_Schirm_")
            or "waldholz" in sys.argv
            or "hain" in sys.argv
        ):
            assert len(lods) == 4 and min(rgba[::4]) == max(rgba[::4]) == 0
            uv = [e for e in o.elems if e.id == b"LayerElementUV"]
            assert len(uv) == 2 and child(uv[1], b"Name").props[0] == b"Grain"
            assert min(rgba[3::4]) == 0 and (
                "waldholz" in sys.argv or "hain" in sys.argv or max(rgba[3::4]) > 0.6
            )
        elif name.startswith("SM_Holz_"):
            assert len(lods) == 4 and max(rgba[::4]) == 0
        elif len(lods) == 4:
            assert (
                min(rgba[::4]) == 0 and max(rgba[::4]) > 0.94 and max(rgba[1::4]) == 1
            )
        if name.startswith("SM_P_Harz"):
            assert min(rgba[3::4]) == 0 and max(rgba[3::4]) == 1
        if name.startswith("SM_P_Schleier"):
            assert min(rgba[::4]) == 0 and max(rgba[::4]) == 1
        assert child(o, b"LayerElementUV")
        if name.startswith(("SM_Nah_Hohlstamm_", "SM_Nah_Wurzel_")):
            uv = [e for e in o.elems if e.id == b"LayerElementUV"]
            assert len(uv) == 2 and child(uv[1], b"Name").props[0] == b"Grain", name
    assert count == expected["collision"]
    assert expected["bytes"] == path.stat().st_size
    print(path.name, lods, count)


from mathutils import Vector, Euler
from math import radians

points = {}
rims = {}
if "hain" in sys.argv:
    folder = src.parent / "export/plants/hain"
    for name, info in json.loads((folder / "Stamm.json").read_text()).items():
        check(folder / (name + ".fbx"), info)
    raise SystemExit(0)
if "waldholz" in sys.argv:
    folder = src.parent / "export/plants/waldholz"
    for path in sorted(folder.glob("*.json")):
        if "-" in path.stem:
            continue
        data = json.loads(path.read_text())
        assert sum(info["bytes"] for info in data.values()) <= 4000000
        for name, info in data.items():
            check(folder / (name + ".fbx"), info)
        for level in range(4):
            trunk, foot = (set(points[f"{key}_LOD{level}"]) for key in data)

            def boundary(key):
                mesh = f"{key}_LOD{level}"
                return {
                    frozenset((points[mesh][i], points[mesh][j])) for i, j in rims[mesh]
                }

            first, second = data
            assert boundary(first) == boundary(second)
            joint = trunk & foot
            assert len(joint) > 12 and min(p[2] for p in foot) < -8
            print(path.stem, level, len(joint))
    raise SystemExit(0)
if "sunshade" in sys.argv:
    folder = src.parent / "export/plants/schirm"
    for name, info in json.loads((docs / "schirm.json").read_text()).items():
        check(folder / (name + ".fbx"), info)
    for l in range(4):

        def coords(key):
            return set(points[f"SM_Schirm_{key}_LOD{l}"])

        common = coords("Stamm") & coords("Wurzel")
        assert len(common) > 12
        for trunk in ["Stamm", "Bogen"]:
            for foot in ["Wurzel", "Flut"]:
                assert coords(trunk) & coords(foot) == common
        print("Matched", l, len(common))
    raise SystemExit(0)
if "timber" in sys.argv:
    folder = src.parent / "export/plants/timber"
    for name, info in json.loads((folder / "Holz.json").read_text()).items():
        check(folder / (name + ".fbx"), info)
    print("Wood OK")
    raise SystemExit(0)
if "canopies" in sys.argv:
    data = json.loads((docs / "baumkronen.json").read_text())
    assert len(data) == 16
    for name, info in data.items():
        assert info["collision"] == 0 and len(info["triangles"]) == 4
        assert all(a > b for a, b in zip(info["triangles"], info["triangles"][1:]))
        check(src.parent / "export/plants/living" / (name + ".fbx"), info)
        if name.startswith("SM_Dach_Faecher_"):
            # Each drop sits on a vertex shared by all four resolutions.
            shared = set(points[name + "_LOD0"])
            for level in range(1, 4):
                shared.intersection_update(points[name + "_LOD" + str(level)])
            catalogue = json.loads(
                (src.parent / "export/plants/plants.json").read_text()
            )
            parts = catalogue["SM_Schirmbaum_1200"]["parts"]
            i = next(i for i, row in enumerate(parts) if row["mesh"] == "SM_P_Faecher")
            fan = parts[i]
            rot = Euler(
                tuple(map(radians, (fan["roll"], -fan["pitch"], -fan["yaw"])))
            ).to_matrix()
            for drop in parts[i + 1 : i + 4]:
                assert drop["mesh"] == "SM_P_Harz"
                delta = (Vector(drop["cm"]) - Vector(fan["cm"])) * Vector((1, -1, 1))
                assert (
                    min(
                        (rot @ (Vector(p) * Vector(fan["scale"])) - delta).length
                        for p in shared
                    )
                    < 0.01
                ), name
    print("Canopies OK")
    raise SystemExit(0)
if "living" in sys.argv:
    for name, info in json.loads((docs / "aufsitzer.json").read_text()).items():
        check(src.parent / "export/plants/living" / (name + ".fbx"), info)
        assert all(a > b for a, b in zip(info["triangles"], info["triangles"][1:]))
    print("Growth OK")
    raise SystemExit(0)
if "benchmark" in sys.argv:
    exec((src / "benchmark/check.py").read_text())
    raise SystemExit(0)
if "detail" in sys.argv:
    for name, info in json.loads((docs / "nahmodelle.json").read_text()).items():
        check(src.parent / "export/plants/detail" / (name + ".fbx"), info)
    # All four levels of all three root sets must fit the same seven sockets.
    bpy.ops.wm.open_mainfile(filepath=str(src / "Nahmodelle.blend"), load_ui=False)

    def seam(name, level):
        mesh = bpy.data.objects[f"SM_Nah_{name}_LOD{level}"].data
        assert mesh.uv_layers[1].name == "Grain"
        coords = {tuple(v.co) for v in mesh.vertices if abs(v.co.z - 206) < 0.001}
        uv = mesh.uv_layers["Grain"].data
        grain = set()
        for loop in mesh.loops:
            x, y, z = mesh.vertices[loop.vertex_index].co
            if (x, y, z) in coords:
                u, v = uv[loop.index].uv
                assert abs(v) < 1e-5 and abs(u * 20 - round(u * 20)) < 1e-4
                # The texture repeats at integer U offsets across the wrapping edge.
                grain.add(((x, y, z), round(u * 20) % 20))
        assert len(coords) == 140, (name, level, len(coords))
        assert len(grain) == len(coords), (name, level, len(grain))
        edges = {
            frozenset(tuple(mesh.vertices[i].co) for i in e.vertices)
            for e in mesh.edges
            if all(tuple(mesh.vertices[i].co) in coords for i in e.vertices)
        }
        assert len(edges) == 140, (name, level, len(edges))
        assert coords == {
            p for p in points[f"SM_Nah_{name}_LOD{level}"] if abs(p[2] - 206) < 0.001
        }
        return edges, grain

    reference = seam("Hohlstamm_1600", 0)
    for level in range(4):
        for name in (
            "Hohlstamm_1600",
            "Wurzel_Bogen",
            "Wurzel_Flut",
            "Wurzel_Geflecht",
        ):
            assert seam(name, level) == reference, (name, level)
    # Reconstruct each crown from the exported centimetre transforms.
    from math import radians
    from mathutils import Matrix
    from mathutils.bvhtree import BVHTree

    layouts = json.loads((src.parent / "export/plants/detail/Krone.json").read_text())
    assert len(layouts) == 3
    for level in range(4):

        def surface(name, transform):
            m = bpy.data.objects[name + "_LOD" + str(level)].data
            return BVHTree.FromPolygons(
                [transform @ v.co for v in m.vertices],
                [p.vertices[:] for p in m.polygons],
            )

        tree = surface("SM_Nah_Hohlstamm_1600", Matrix.Identity(4))
        for variant, layout in enumerate(layouts):
            assert len(layout) == 154
            height = 0
            for index, part in enumerate(layout):
                x, y, z = part["cm"]
                matrix = (
                    Matrix.Translation((x, -y, z))
                    @ Matrix.Rotation(-radians(part["yaw"]), 4, "Z")
                    @ Matrix.Scale(part["scale"], 4)
                )
                name = part["mesh"]
                height = max(
                    height,
                    z
                    + part["scale"]
                    * max(p[2] for p in points[name + "_LOD" + str(level)]),
                )
                if index % 11 == 0:
                    assert name.startswith("SM_Nah_Ast")
                    branch = surface(name, matrix)
                    assert branch.overlap(tree), (level, variant, index)
                else:
                    assert name.startswith("SM_Nah_Laub")
                    assert branch.overlap(surface(name, matrix)), (
                        level,
                        variant,
                        index,
                    )
            print("Crown", level, variant, round(height))
    print("Detail OK")
    raise SystemExit(0)
blend = src / "Pflanzen.blend"
assert os.fsencode(Path.home()) not in blend.read_bytes()
bpy.ops.wm.open_mainfile(filepath=str(blend), load_ui=False)
tex = bpy.data.images["T_Wetland.png"]
assert tex.packed_file and tuple(tex.size) == (2048, 2048)
out = src.parent / "export/plants"
report = json.loads((docs / "models.json").read_text())
report.update(json.loads((docs / "A1.json").read_text()))
for extra in ("Luft", "Wahrzeichen", "nahmodelle"):
    if (docs / (extra + ".json")).exists():
        report.update(json.loads((docs / (extra + ".json")).read_text()))
skin = json.loads((docs / "Saat.json").read_text())
assert set(report) | set(skin) == {p.stem for p in out.rglob("*.fbx")}
for path in out.rglob("*.fbx"):
    if path.stem in skin:
        expected = skin[path.stem]
        assert expected["bytes"] == path.stat().st_size
        root, _ = parse_fbx.parse(str(path))
        elems = child(root, b"Objects").elems
        mesh = next(o for o in elems if o.id == b"Geometry")
        assert (
            len(child(mesh, b"PolygonVertexIndex").props[0])
            == 3 * expected["triangles"]
        )
        clusters = [
            o for o in elems if o.id == b"Deformer" and o.props[-1] == b"Cluster"
        ]
        assert len(clusters) == 7
        weights = [0.0] * (len(child(mesh, b"Vertices").props[0]) // 3)
        for cluster in clusters:
            for i, w in zip(
                child(cluster, b"Indexes").props[0],
                child(cluster, b"Weights").props[0],
                strict=True,
            ):
                weights[i] += w
        assert all(abs(w - 1) < 0.00001 for w in weights)
        print(path.name, "skin OK")
    else:
        check(path, report[path.stem])
for name, record in json.loads((out / "plants.json").read_text()).items():
    assert record["far"] in report
    if record["number"] == 1:
        capsules = [p for p in record["parts"] if p.get("kind") == "Harz"]
        assert len(capsules) == 15
        assert all(
            p["pivot_cm"] == p["cm"] and p["suspension_cm"] > 0 for p in capsules
        )
    preview = name + "_preview1" in bpy.data.meshes
    assert name in report or preview, name
    for level in range(3):
        suffix = "_LOD" + str(level)
        actual = (
            points[name + suffix]
            if name in report
            else [
                v.co
                for v in (
                    bpy.data.meshes[name + "_preview" + str(level)]
                    if level
                    else bpy.data.objects[name + "_source"].data
                ).vertices
            ]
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

# Check the physical extents, centres, placements and all four levels independently.
tree = src / "Baumsturz.blend"
assert os.fsencode(Path.home()) not in tree.read_bytes()
bpy.ops.wm.open_mainfile(filepath=str(tree), load_ui=False)
layout = json.loads((out / "A1/A1.json").read_text())
assert len(layout) == 8 and sum(item["mesh"] == "SM_A1_Ast" for item in layout) == 4
for item in layout:
    name = item["mesh"]
    x, y, z = item["cm"]
    pos = Vector((x, -y, z))
    assert any(
        ob.name.startswith(name)
        and (ob.location - pos).length < 0.001
        and abs(ob.rotation_euler.z + radians(item["yaw"])) < 0.0001
        for ob in bpy.context.scene.objects
    )
    for level in range(4):
        key = name + "_LOD" + str(level)
        actual = points[key]
        saved = bpy.data.objects[key].data.vertices
        assert (
            max((Vector(a) - b.co).length for a, b in zip(actual, saved, strict=True))
            < 0.002
        )
        if name.endswith(("Krone", "Grube")):
            continue
        axis = 1 if name.endswith("Teller") else 0
        extent = {"SM_A1_Stamm": 1800, "SM_A1_Teller": 500, "SM_A1_Ast": 300}[name]
        coord = [p[axis] for p in actual]
        assert (
            abs(max(coord) - extent / 2) < 0.002
            and abs(min(coord) + extent / 2) < 0.002
        )
print("A1 OK")

# Check the actual FBX triangles against three 5 x 5 m passages, including
# clearance along the approach. Also test every separate collision solid.
if "SM_Totholz" in report:
    from mathutils.bvhtree import BVHTree

    tree = bpy.ops.wm.open_mainfile(
        filepath=str(src / "Wahrzeichen.blend"), load_ui=False
    )
    layout = json.loads((out / "Wahrzeichen/Standort.json").read_text())
    for i in range(4):
        verts = points["SM_Totholz_LOD" + str(i)]
        assert abs(max(z for x, y, z in verts) + layout["cm"][2] - 9600) < 0.01
    ob = bpy.data.objects["SM_Totholz_LOD0"]
    assert (
        max(
            (Vector(a) - b.co).length
            for a, b in zip(points[ob.name], ob.data.vertices, strict=True)
        )
        < 0.002
    )
    surfaces = [
        BVHTree.FromPolygons(
            [v.co for v in m.data.vertices],
            [tuple(f.vertices) for f in m.data.polygons],
        )
        for m in bpy.context.scene.objects
        if m == ob or m.name.startswith("UCX_SM_Totholz")
    ]
    for x, y, z in layout["local_tunnel_centres_cm"]:
        a, b = (250, 550) if x else (550, 250)
        corners = [
            (x + u * a, -y + v * b, h)
            for h in (0, 500)
            for u, v in [(-1, -1), (1, -1), (1, 1), (-1, 1)]
        ]
        box = BVHTree.FromPolygons(
            corners,
            [(0, 1, 2, 3), (4, 5, 6, 7)]
            + [(j, (j + 1) % 4, (j + 1) % 4 + 4, j + 4) for j in range(4)],
        )
        hits = [i for i, t in enumerate(surfaces) if t.overlap(box)]
        print("Tunnel", x, y, hits)
        assert not hits

# Reconstruct the extra entries from the actual FBX vertex arrays.
import gzip
import numpy as np

variants = json.loads(gzip.decompress((out / "variants.json.gz").read_bytes()))
assert len(variants) == 102
vertices = {k: np.asarray(v) for k, v in points.items() if k.startswith("SM_P_")}
for name, record in variants.items():
    assert record["far"] in report
    for level in range(3):
        high = -float("inf")
        for part in record["parts"]:
            x, y, z = part["cm"]
            m = Euler(
                tuple(map(radians, (part["roll"], -part["pitch"], -part["yaw"])))
            ).to_matrix()
            coords = vertices[part["mesh"] + "_LOD" + str(level)] * part[
                "scale"
            ] @ np.array(m).T + [x, -y, z]
            assert np.isfinite(coords).all()
            high = max(high, coords[:, 2].max())
        if not level:
            assert abs(high - record["height_cm"]) < 0.003, (name, high)
print("Additional entries OK", len(variants))
