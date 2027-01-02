"""Build separate FBX assets and one common instance list from Revision 02."""

import json
import sys
from collections import defaultdict
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Matrix

sys.path.insert(0, str(Path(__file__).parent))
from geometry import gridmesh, prepare, read, triangles, tube

source, out = sys.argv[-2:]
out = Path(out)
table = json.loads((out / "Materials.json").read_text())
keys = {v["source"]: k for k, v in table.items()}
bpy.ops.wm.open_mainfile(filepath=source, load_ui=False)
objects = sorted(bpy.context.scene.objects, key=lambda o: o.name)
instances = defaultdict(list)
parts = defaultdict(list)


def place(name, mat):
    instances[name].append(np.round(np.array(mat)[:3], 8).tolist())


def one(name, mat, item):
    place(name, mat)
    if not parts[name]:
        parts[name].append(item)


def planar(p):
    d = p[-1] - p[0]
    a = np.arctan2(d[1], d[0])
    return (
        Matrix.Translation(p[0])
        @ Matrix.Rotation(float(a), 4, "Z")
        @ Matrix.Scale(float(np.linalg.norm(d)), 4)
    )


def local(p, mat):
    return (p - np.array(mat.translation)) @ np.array(mat.to_3x3().inverted()).T


groups = {
    "Fahrspuren": "Boden",
    "Scholle": "Platten",
    "Bruchkante": "Kante",
    "Unterseite": "Kante",
    "Schlagloch": "Wasser",
    "Stamm": "Stamm",
    "Brettwurzel": "Wurzeln",
    "Fächer": "Pilze",
    "Lamellen": "Pilze",
    "Lappensaum": "Flechten",
    "Thallus": "Flechten",
    "Reisig": "Reisig",
    "Sandsack": "Saecke",
    "Naht": "Saecke",
    "Knoten": "Saecke",
    "Bindfaden": "Saecke",
    "Schüttung": "Saecke",
    "Füllung": "Saecke",
    "Fruchtschaft": "Frucht",
    "Kapselgrat": "Frucht",
    "Spaltkapsel": "Frucht",
    "Griffel": "Frucht",
    "Bündel": "Frucht",
    "Blattnerv": "Adern",
    "Nebenader": "Adern",
    "Rippenstahl": "Kante",
    "Walzrippen": "Kante",
}
plants = defaultdict(list)
for o in objects:
    if o.type not in ("MESH", "CURVE"):
        continue
    base = o.name.split(".")[0]
    key = keys[o.data.materials[0].name]
    item = (key, base, o)
    if o.type == "MESH":
        me = o.data
        if len(me.vertices) == 162:
            one(
                "Korn_"
                + key
                + str(int(o.name.split(".")[-1]) % 2 if "." in o.name else 0),
                o.matrix_world,
                item,
            )
            continue
        if base == "Saum":
            blades = read(me.vertices, "co", 3).reshape(-1, 10, 3)
            for p in blades:
                start = (p[0] + p[1]) * 0.5
                d = (p[-1] + p[-2]) * 0.5 - start
                a = float(np.arctan2(d[1], d[0]))
                scale = Matrix.Diagonal(
                    (
                        float(np.linalg.norm(d[:2])),
                        float(np.linalg.norm(p[0] - p[1])),
                        float(d[2]),
                        1,
                    )
                )
                mat = Matrix.Translation(start) @ Matrix.Rotation(a, 4, "Z") @ scale
                name = "Halm_" + key
                place(name, mat)
                if not parts[name]:
                    parts[name].append((key, "blade", local(p, mat)))
            continue
        if base == "Falllaub":
            p = read(me.vertices, "co", 3)
            mat = planar(p)
            name = "Laub_" + key
            place(name, mat)
            if not parts[name]:
                _, f, uv = gridmesh(me, 1)
                parts[name].append((key, "local", (local(p, mat), f, uv)))
            continue
        if base == "Spreite" and len(me.vertices) == 312:
            p = read(me.vertices, "co", 3)
            plants[key, tuple(np.round(p[6], 4))].append(me)
            continue
    name = groups.get(base, "Sperre")
    if base == "Spreite":
        name = "Nah_" + key
    if base == "Saum":
        name = "Pilze" if key == "Porensaum" else "Adern"
    if base == "Faser":
        name = "Saecke" if key == "Trockenrand" else "Adern"
    parts[name].append(item)
for (key, origin), leaves in plants.items():
    assert len(leaves) == 6
    name = "Staude_" + key
    points = np.concatenate([read(me.vertices, "co", 3) for me in leaves])
    size = float(np.linalg.norm(np.ptp(points, axis=0)))
    mat = (
        Matrix.Translation(origin)
        @ Matrix.Rotation(float(sum(origin[:2])), 4, "Z")
        @ Matrix.Scale(size, 4)
    )
    place(name, mat)
    if not parts[name]:
        for me in leaves:
            p, f, uv = gridmesh(me, 1)
            parts[name].append((key, "local", (local(p, mat), f, uv)))
for name in parts:
    if not instances[name]:
        place(name, Matrix.Identity(4))
(out / "Instances.json").write_text(json.dumps(instances, separators=(",", ":")) + "\n")
print("groups", [(k, len(v)) for k, v in instances.items()], flush=True)
materials = {k: bpy.data.materials.new("M_" + k) for k in table}


def geometry(base, o, l):
    if base == "blade":
        y = np.array(
            [[0, 1, 2, 3, 4], [0, 1, 2, 3, 4], [0, 2, 4, 4, 4], [0, 4, 4, 4, 4]][l]
        )
        j = np.unique(y)[:-1] * 2
        k = np.unique(y)[1:] * 2
        return o, triangles(np.stack([j, j + 1, k + 1, k], axis=1)), None
    if base == "local":
        if l < 2:
            return o
        p, _, uv = o
        width = 13 if len(p) == 312 else 7
        ids = np.arange(len(p)).reshape(-1, width)
        step = 2 if l == 2 else 4
        ids = ids[np.unique(np.r_[0 : len(ids) : step, len(ids) - 1])][
            :, np.unique(np.r_[0:width:step, width - 1])
        ]
        k = np.arange(ids.size).reshape(ids.shape)[:-1, :-1].ravel()
        w = ids.shape[1]
        q = k[:, None] + [0, 1, w + 1, w]
        if width == 13:
            q = q[:, ::-1]
        return p[ids.ravel()], triangles(q), uv[ids.ravel()]
    if o.type == "MESH" and len(o.data.vertices) == 162 and l >= 2:
        # Project coarser icospheres onto the original, chipped pebble radii.
        bm = bmesh.new()
        bmesh.ops.create_icosphere(bm, subdivisions=4 - l, radius=1)
        bm.verts.index_update()
        dirs = np.array([v.co[:] for v in bm.verts])
        f = np.array([[v.index for v in face.verts] for face in bm.faces])
        bm.free()
        p = read(o.data.vertices, "co", 3)
        r = np.linalg.norm(p, axis=1)
        return dirs * r[np.argmax(dirs @ (p / r[:, None]).T, axis=1), None], f, None
    if o.type == "CURVE":
        return tube(o, l)
    step = [2, 4, 8, 16][l]
    if base in ["Blech", "Email", "Umleitung", "Betonstirn", "Flansch", "Schlagloch"]:
        step = 1
    if base in [
        "Bruchkante",
        "Spreite",
        "Fächer",
        "Lamellen",
        "Thallus",
        "Spaltkapsel",
        "Sandsack",
        "Schüttung",
        "Füllung",
        "Leitwand",
    ]:
        step = [1, 2, 4, 7][l]
    if base == "Scholle":
        step = [1, 3, 6, 12][l]
    return gridmesh(o.data, step)


def build(name, items, l):
    pos, faces, uvs, indices = [], [], [], []
    slots = sorted({key for key, _, _ in items})
    offset = 0
    for key, base, o in items:
        p, f, uv = prepare(*geometry(base, o, l))
        pos.append(p)
        faces.append(f + offset)
        offset += len(p)
        uvs.append(uv)
        indices.append(np.full(len(f), slots.index(key), "i"))
    vertices = np.concatenate(pos)
    f = np.concatenate(faces).astype("i")
    me = bpy.data.meshes.new(name)
    me.vertices.add(len(vertices))
    me.vertices.foreach_set("co", vertices.ravel())
    me.loops.add(f.size)
    me.loops.foreach_set("vertex_index", f.ravel())
    me.polygons.add(len(f))
    me.polygons.foreach_set("loop_start", np.arange(len(f), dtype="i") * 3)
    me.update(calc_edges=True)
    for slot in slots:
        me.materials.append(materials[slot])
    me.polygons.foreach_set("material_index", np.concatenate(indices))
    me.polygons.foreach_set(
        "use_smooth", np.full(len(f), not name.startswith(("Korn_Bruch", "Korn_Kies")))
    )
    me.uv_layers.new().data.foreach_set("uv", np.concatenate(uvs).astype("f").ravel())
    ob = bpy.data.objects.new(name, me)
    bpy.context.collection.objects.link(ob)
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    path = out / (name + ".fbx")
    bpy.ops.export_scene.fbx(
        filepath=str(path),
        use_selection=True,
        axis_forward="Y",
        axis_up="Z",
        apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_UNITS",
        use_metadata=False,
        bake_anim=False,
        path_mode="STRIP",
        use_triangles=True,
        use_mesh_modifiers=False,
    )
    raw = path.read_bytes()
    src = bpy.data.filepath.encode()
    path.write_bytes(raw.replace(src, b"Probe.blend".rjust(len(src), b"_")))
    bpy.data.objects.remove(ob, do_unlink=True)
    bpy.data.meshes.remove(me)
    return {
        "file": path.name,
        "bytes": len(raw),
        "triangles": len(f),
        "bounds": [vertices.min(0).tolist(), vertices.max(0).tolist()],
        "slots": slots,
    }


bpy.ops.object.select_all(action="DESELECT")
for name, items in sorted(parts.items()):
    levels = []
    for l, label in enumerate(["A", "B0", "B1", "B2"]):
        if l and name == "Wasser":
            break
        if l == 1 and name.startswith(("Korn_", "Laub_", "Staude_", "Halm_")):
            levels.append(levels[0])
            continue
        levels.append(build("SM_" + label + "_" + name, items, l))
    data = {
        "id": name,
        "instances": len(instances[name]),
        "nanite": name != "Wasser",
        "A": levels[0],
        "B": levels[1:] or levels,
        "materials": {k: table[k] for k in levels[0]["slots"]},
    }
    (out / (name + ".json")).write_text(json.dumps(data, indent=2) + "\n")
    print(name, [d["triangles"] for d in levels], flush=True)
