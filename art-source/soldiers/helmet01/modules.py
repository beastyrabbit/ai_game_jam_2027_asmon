"""Split the first baked study in place, preserving individual loop normals and the neck seam."""

import sys, json
from pathlib import Path
from collections import defaultdict
import bpy
import numpy as np
from mathutils import Vector, Matrix
from mathutils.kdtree import KDTree

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent), str(HERE.parents[1] / "lib")]
import forms, stock, coating
import blkit as bk, delivery, rigkit, check_kit

out = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
out.mkdir(parents=True, exist_ok=True)
export = HERE.parents[1] / "export/spare"
first = export / "helmet01-study"
# Open as an untitled template. FBX writes the source path even in STRIP mode.
bpy.ops.wm.read_homefile(filepath=str(HERE / "Helmet01.blend"))
assert not bpy.data.filepath
scene = bpy.context.scene
original = bpy.data.objects["A01_Helmet"]
bpy.data.objects.remove(bpy.data.objects["Workshop_High"], do_unlink=True)
original.data.materials.clear()
bpy.data.orphans_purge(do_recursive=True)
mesh = original.data
patches = forms.shell()
mask = stock.contact_mask(out, patches, first)
local = bpy.data.images.load(str(first / "T_H01_N.png"), check_existing=False)
local.colorspace_settings.name = "Non-Color"
local.name = "T_H01_N"
coating.packed(local)
materials = {}
report = {"stocks": {}, "files": {}}
for name in stock.RECIPES:
    materials[name], report["stocks"][name] = stock.material(out, name, mask, local)
base = "SK_Spare_A01_Helmet"
groups = defaultdict(list)
offset = 0


# Face order comes directly from bake.build. Verify the chart of every patch.
def take(count, key, name, scale, sign=1, rect=None):
    global offset
    part = base
    if key in ("Canister", "Joint", "Intake", "Grille", "Slat"):
        part = "SM_H01_Filter_" + ("L" if sign == 1 else "R")
    elif key in ("Chin guard", "Chin bezel"):
        part = "SM_H01_Chin"
    elif key == "Lens":
        part = "SM_H01_Visor"
    for i in range(offset, offset + count):
        poly = mesh.polygons[i]
        if rect:
            x, y, w, h = rect
            u, v = mesh.uv_layers["Bake"].data[poly.loop_start].uv * 512
            assert x <= u <= x + w and y <= v <= y + h, (key, i, u, v)
        # Leave the hidden back of the old wraparound visor on the shell as a seal.
        if key == "Lens" and poly.center.x < 1.6:
            groups[base].append((i, "Rubber", scale))
        else:
            groups[part].append((i, name, scale))
    offset += count


for patch in patches:
    a, b = patch.steps
    key = patch.key
    name = list(stock.RECIPES)[patch.tile]
    if key == "Canister":
        name = "Paint"
    p, _, _ = patch.grid(a + 1, b + 1)
    lengths = [np.linalg.norm(np.diff(p, axis=i), axis=2).sum(axis=i).mean() for i in (1, 0)]
    scale = np.maximum(1, np.round(np.array(lengths) / stock.RECIPES[name][1]))
    for sign in [1, -1] if patch.pair else [1]:
        take(a * b, key, name, scale, sign, patch.rect)
        if key == "Shell":
            take(a // 2, "Cap surface", name, [1, 1])
for i, (_, _, a, b) in enumerate(forms.hardware()):
    for sign in [1, -1]:
        take(a * b, "Bolt" if i < 3 else "Slat", "Steel", [1, 1], sign)
assert sum(len(f.vertices) - 2 for f in list(mesh.polygons)[offset:]) == 76
take(len(mesh.polygons) - offset, "Seal", "Rubber", [1, 1])
normals = np.array([n.vector[:] for n in mesh.corner_normals])
coords = np.array([v.co[:] for v in mesh.vertices])
charts = {l.name: np.array([q.uv[:] for q in l.data]) for l in mesh.uv_layers}
pivots = {
    base: (0, 0, 0),
    "SM_H01_Visor": (1.74, 0, 176.1),
    "SM_H01_Chin": (18.12, 0, 168.61),
    "SM_H01_Filter_L": (6.65, -12.22, 169.69),
    "SM_H01_Filter_R": (6.65, 12.22, 169.69),
}
arm = original.parent

assert arm.name == "Armature"


def make(part, rows):
    faces = [mesh.polygons[i] for i, _, _ in rows]
    used = sorted({v for f in faces for v in f.vertices})
    remap = {v: i for i, v in enumerate(used)}
    indices = [i for f in faces for i in f.loop_indices]
    m = bpy.data.meshes.new(part)
    pivot = pivots[part]
    m.from_pydata(coords[used] - pivot, [], [[remap[i] for i in f.vertices] for f in faces])
    m.update()
    assert not m.validate()
    m.polygons.foreach_set("use_smooth", np.ones(len(rows), bool))
    m.normals_split_custom_set(normals[indices].tolist())
    slots = sorted({name for _, name, _ in rows})
    for key in slots:
        m.materials.append(materials[key])
    m.polygons.foreach_set("material_index", np.array([slots.index(n) for _, n, _ in rows], "i"))
    rep = np.repeat(np.array([scale for _, _, scale in rows]), [f.loop_total for f in faces], axis=0)
    for k in ["Bake", "Surface"]:
        uv = charts[k][indices]
        if k == "Bake" and part.startswith("SM_H01_Filter"):
            # The grille slats used to share the screw-head pocket.
            slat = (uv[:, 0] >= 0.749) & (uv[:, 0] < 0.764) & (uv[:, 1] > 0.630) & (uv[:, 1] < 0.643)
            uv[slat, 1] -= 0.013
        if k == "Surface":
            uv = (uv * 4 % 1 - 0.04) / 0.92 * rep
        m.uv_layers.new(name=k).data.foreach_set("uv", uv.astype("f").ravel())
    m.uv_layers.active_index = 0
    obj = bpy.data.objects.new(part, m)
    scene.collection.objects.link(obj)
    if part == base:
        for g in original.vertex_groups:
            obj.vertex_groups.new(name=g.name)
        for i, v in enumerate(used):
            for g in mesh.vertices[v].groups:
                obj.vertex_groups[g.group].add([i], g.weight, "REPLACE")
        rigkit.bind(obj, arm)
    path = out / (part + ".fbx")
    if part == base:
        delivery.fbx(str(path), [arm, obj], {"MESH", "ARMATURE"})
    else:
        delivery.fbx(str(path), [obj], {"MESH"})
        obj.location = pivot
        bpy.context.view_layer.update()
        rest = obj.matrix_world.copy()
        obj.parent = arm
        obj.parent_type = "BONE"
        obj.parent_bone = "head"
        bpy.context.view_layer.update()
        obj.matrix_world = rest
    report["files"][part] = {
        "position_cm": pivot,
        "materials": [materials[k].name for k in slots],
        "bytes": path.stat().st_size,
        "triangles": bk.tris(obj),
    }
    return obj


parts = [make(key, rows) for key, rows in groups.items()]
bpy.data.objects.remove(original, do_unlink=True)
bpy.data.orphans_purge(do_recursive=True)
bpy.context.view_layer.update()
head = arm.pose.bones["head"]
for o in parts[1:]:
    assert (o.matrix_world.translation - Vector(pivots[o.name])).length < 0.001
    report["files"][o.name]["bone"] = "head"
    report["files"][o.name]["relative_to_head"] = [list(r) for r in head.matrix.inverted() @ o.matrix_world]
# Check that rigid parts actually follow the head in the editable source.
rest = head.matrix_basis.copy()
for angle in (-0.58, 0.58):
    head.matrix_basis = rest @ Matrix.Rotation(angle, 4, "Y")
    bpy.context.view_layer.update()
    for part in parts[1:]:
        rel = Matrix(report["files"][part.name]["relative_to_head"])
        diff = part.matrix_world - head.matrix @ rel
        assert max(abs(value) for row in diff for value in row) < 0.001
head.matrix_basis = rest
bpy.context.view_layer.update()
old = json.loads((first / "study.json").read_text())
report["triangles"] = sum(item["triangles"] for item in report["files"].values())
assert report["triangles"] == old["low"]
report["combined_triangles"] = report["triangles"] + sum(k["triangles"] for k in old["other_parts"].values())
assert report["combined_triangles"] <= 30000
report["shared_stock_bytes"] = sum(
    (out / f"T_Stock_{k}_{suffix}.png").stat().st_size for k in stock.RECIPES for suffix in ("C", "N", "ORM")
)
report["local_images"] = {
    "../helmet01-study/T_H01_N.png": (first / "T_H01_N.png").stat().st_size,
    "T_H01_Contact.png": (out / "T_H01_Contact.png").stat().st_size,
}
report["helmet_bytes"] = sum(k["bytes"] for k in report["files"].values()) + sum(
    report["local_images"].values()
)
report["combined_bytes"] = report["helmet_bytes"] + sum(k["bytes"] for k in old["other_parts"].values())
report["both_shared_sets_bytes"] = report["shared_stock_bytes"] + old["shared_images_bytes"]
report["combined_with_both_sets"] = report["combined_bytes"] + report["both_shared_sets_bytes"]
print("STATS", report, flush=True)
scene.render.filepath = "//"
for screen in bpy.data.screens:
    for area in screen.areas:
        s = area.spaces.active
        if area.type == "FILE_BROWSER" and s.params:
            s.params.directory = b"/" * 1023
            s.params.directory = b"//"
        if area.type == "VIEW_3D":
            s.overlay.show_overlays = False
            s.region_3d.view_distance = 55
            s.region_3d.view_location = (2, 0, 179)
            s.region_3d.view_rotation = Vector((-4, 2, -1)).to_track_quat("-Z", "Y")
bpy.ops.object.select_all(action="DESELECT")
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(
    filepath=str(out / "Stock01.blend"), compress=True, copy=True, relative_remap=False
)
bk.reset()
master, (ref,) = check_kit.import_fbx(first / (base + ".fbx"))


def vertices(o, pivot):
    return [tuple(o.matrix_world @ v.co + Vector(pivot)) for v in o.data.vertices]


vertices_after = []
for key, entry in report["files"].items():
    path = out / (key + ".fbx")
    if key == base:
        rig, (o,) = check_kit.import_fbx(path)
        assert check_kit.reference(master) == check_kit.reference(rig)
        check_kit.check_bounds(key, check_kit.Part(o, "Helmet"))
    else:
        bpy.ops.import_scene.fbx(filepath=str(path))
        (o,) = bpy.context.selected_objects
    assert [l.name for l in o.data.uv_layers] == ["Bake", "Surface"]
    assert [m.name.split(".")[0] for m in o.data.materials] == entry["materials"]
    assert bk.tris(o) == entry["triangles"]
    vertices_after.extend(vertices(o, entry["position_cm"]))

before = vertices(ref, (0, 0, 0))
assert len(set(before)) <= len(vertices_after)


def deviation(a, b):
    tree = KDTree(len(a))
    for j, p in enumerate(a):
        tree.insert(p, j)
    tree.balance()
    return max(tree.find(p)[2] for p in b)


report["max_error_cm"] = round(max(deviation(before, vertices_after), deviation(vertices_after, before)), 6)
assert report["max_error_cm"] < 0.003
print("PASS rig, seam, dimensions, materials and assembly", report["max_error_cm"])
(out / "Stock01.json").write_text(json.dumps(report, indent=2) + "\n")
