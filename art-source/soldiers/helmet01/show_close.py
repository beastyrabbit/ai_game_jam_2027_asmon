"""Reassemble seven FBX files for Cycles, with the original camera and lights."""

from pathlib import Path
import sys, json
import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent), str(HERE.parents[1] / "lib")]
import lighting, blkit as bk

args = sys.argv[sys.argv.index("--") + 1 :]
root, out = [Path(x).resolve() for x in args[:2]]
quick = "quick" in args
out.mkdir(exist_ok=True, parents=True)
bpy.ops.wm.open_mainfile(
    filepath=str(
        (root if (root / "Close01.blend").exists() else HERE) / "Close01.blend"
    )
)
scene = bpy.context.scene
for o in list(scene.objects):
    bpy.data.objects.remove(o, do_unlink=True)
parts = {}
for key, entry in json.loads((root / "Close01.json").read_text())["files"].items():
    bpy.ops.import_scene.fbx(filepath=str(root / (key + ".fbx")))
    (o,) = [o for o in bpy.context.selected_objects if o.type == "MESH"]
    for i, name in enumerate(entry["materials"]):
        mat = bpy.data.materials[name]
        for n in mat.node_tree.nodes:
            if n.type == "TEX_IMAGE":
                assert n.image and n.image.packed_file
        o.data.materials[i] = mat
    o.location = entry["position_cm"]
    parts[key] = o
focus = Vector((2, 0, 179.1))
lighting.studio(scene, focus, quick)
# Two vertical strips for depth in the smoked glazing. Same softboxes for both trials.
for l in scene.objects:
    if l.type == "LIGHT" and l.data.type == "AREA":
        if l.data.size == 25:
            l.data.size = 8
            l.data.energy = 17200
        if l.data.size == 35:
            l.data.energy = 3200
        if l.data.size == 59:
            l.data.color = (1, 0.91, 0.83)
        if l.data.size == 11:
            l.data.color = (0.73, 0.86, 1)
if not quick:
    scene.render.resolution_x = 1664
    scene.render.resolution_y = 1508
    scene.cycles.samples = 48


def closeup(name, offset):
    origin = focus + Vector(offset).normalized() * 67
    cam = bk.camera(origin, focus, lens=46.5)
    bpy.context.view_layer.update()
    hit, point, *_ = scene.ray_cast(
        bpy.context.evaluated_depsgraph_get(), origin, (focus - origin).normalized()
    )
    assert hit
    cam.location = point + Vector(offset).normalized() * 50
    print(name, "distance to center hit", (cam.location - point).length)
    bk.shot(str(out / (name + ".png")))
    return cam.location.copy()


hero_cam = closeup("hero", (1, -0.72, 0.224))
closeup("under", (1, -0.80, -0.42))
if not quick or "compare" in args:
    closeup("rear", (-1, -0.85, 0.49))

# Compare the previous matte study without moving the lights or camera.
if not quick or "compare" in args:
    for o in parts.values():
        o.hide_render = True
    with bpy.data.libraries.load(str(HERE / "Stock01.blend")) as (data, dest):
        dest.objects = list(data.objects)
    for obj in dest.objects:
        scene.collection.objects.link(obj)
    bpy.context.view_layer.update()
    bk.camera(hero_cam, focus, lens=46.5)
    bk.shot(str(out / "before.png"))
    for obj in dest.objects:
        bpy.data.objects.remove(obj, do_unlink=True)
    for o in parts.values():
        o.hide_render = False

import portrait

for lamp in list(scene.objects):
    if lamp.type == "LIGHT":
        bpy.data.objects.remove(lamp, do_unlink=True)
portrait.studio((650, 960) if quick else (1152, 1728), 12 if quick else 32)
with bpy.data.libraries.load(str(HERE.parent / "wardrobe.blend")) as (data, dest):
    dest.materials = list(data.materials)
wardrobe = {m.name.split(".")[0]: m for m in dest.materials}
wardrobe["M_Health"].node_tree.nodes["Fill"].outputs[0].default_value = 0.67
for slot in ("Chest", "Gloves", "Legs", "Boots"):
    path = HERE.parents[1] / "export/spare/modules" / ("SK_Spare_A01_" + slot + ".fbx")
    bpy.ops.import_scene.fbx(filepath=str(path))
    (mesh,) = [o for o in bpy.context.selected_objects if o.type == "MESH"]
    for m in mesh.material_slots:
        m.material = wardrobe[m.material.name.split(".")[0]]
bpy.data.objects["floor"].scale = (0.035, 0.035, 1)
target = Vector((0, 0, 97))
cam = bk.camera(target + Vector((1, -0.48, 0.15)).normalized() * 300, target, lens=48)
assert abs((cam.location - target).length - 300) < 0.001
bk.shot(str(out / "body.png"))
