from pathlib import Path

import bpy
from mathutils import Vector as V

from breach.common import args, draft, material, node, obj, root, sc
from breach.evening import evening

cam = obj("Probe", bpy.data.cameras.new("Kamera"))
sc.camera = cam


def shoot(name, eye, target, lens):
    if name not in args and "all" not in args:
        return
    if not draft:
        sc.cycles.samples = 7 if name in ("Ganz", "Draht", "Grau", "ZweiMeter") else 12
    cam.location = eye
    cam.rotation_euler = (V(target) - V(eye)).to_track_quat("-Z", "Y").to_euler()
    cam.data.lens = lens
    cam.data.clip_start = 0.009
    sc.render.filepath = str(root / (name + ("-draft" if draft else "") + ".png"))
    bpy.ops.render.render(write_still=True)


print(
    "triangles",
    sum(
        sum(len(f.vertices) - 2 for f in o.data.polygons)
        for o in sc.objects
        if o.type == "MESH"
    ),
    flush=True,
)
eye = (-1.95, -3.93, 1.65)
aim = (0.35, 0.15, 0.38)
fill = obj("Licht durch die Baumkrone", bpy.data.lights.new("Lichtfenster", "AREA"))
fill.data.energy = 57
fill.data.shape = "DISK"
fill.data.size = 0.87
fill.data.color = (1, 0.81, 0.56)
fill.location = (2.18, 0.27, 1.96)
fill.rotation_euler = (
    (V((1.54, -0.27, 1.23)) - fill.location).to_track_quat("-Z", "Y").to_euler()
)
shoot("Auge", eye, aim, 30)
shoot("Sperre", (-2.46, -1.2, 1.06), (-1.71, 1.23, 0.35), 34)
shoot("Spur", (0.46, -3.7, 1.01), (-0.39, 0.24, 0.14), 30)
shoot("Profil", (-0.12, -2.81, 1.31), (0.28, -2.19, -0.035), 46)
shoot("Bruch", (-0.73, -0.84, 0.287), (-1.16, -0.72, 0.01), 35)
shoot("Rinde", (0.81, 0.37, 1.03), (1.24, 0.70, 0.85), 42)
shoot("Blatt", (0.10, -1.29, 0.94), (0.62, -1.01, 0.71), 39)
shoot("ZweiMeter", (-1.64, -0.91, 1.36), (-0.39, 0.53, 0.49), 32)
shoot("Kapsel", (0.51, -1.06, 1.57), (1.54, -0.27, 1.23), 48)
shoot("Ganz", (-5.4, -8.6, 7.8), (0, 0, 0.8), 22)
if "Abend" in args or "all" in args:
    fill.hide_render = True
    evening(shoot)
    fill.hide_render = False
if any(k in args for k in ("Grau", "Draht", "all")):
    clay = material("Ton", (0.72, 0.72, 0.72), 0.78)
    nt = clay.node_tree
    nt.links.clear()
    matte = node("BsdfDiffuse", (0.28, 0.28, 0.28, 1), 0.65)
    output = nt.nodes["Material Output"]
    nt.links.new(matte.outputs[0], output.inputs[0])
    sc.view_layers[0].material_override = clay
    shoot("Grau", eye, aim, 30)
    wire = node("Wireframe")
    wire.use_pixel_size = True
    wire.inputs[0].default_value = 0.55
    lines = node(
        "MixRGB", wire.outputs[0], (0.56, 0.56, 0.58, 1), (0.009, 0.012, 0.018, 1)
    )
    nt.links.new(lines.outputs[0], matte.inputs[0])
    shoot("Draht", (0.1, -1.29, 0.94), (0.62, -1.01, 0.71), 39)
if "pack" in args:
    sc.view_layers[0].material_override = None
    cam.location = eye
    cam.rotation_euler = (V(aim) - V(eye)).to_track_quat("-Z", "Y").to_euler()
    cam.data.lens = 30
    sc.render.filepath = "//Auge.png"
    bpy.ops.file.pack_all()
    for im in bpy.data.images:
        if im.source == "FILE":
            assert im.packed_file, im.name
            im.filepath = "//assets/" + Path(im.filepath).name
    bpy.ops.wm.save_as_mainfile(filepath=str(root / "Bruchstelle.blend"), compress=True)
