"""Blender -b --factory-startup -P build_arsenal.py -- OUT [design numbers]"""

import sys
from pathlib import Path

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parent / "lib")]
import bpy
import numpy as np
from mathutils import Vector
import blkit as bk
import hardkit as h
import arsenal as a

root, *only = sys.argv[sys.argv.index("--") + 1 :]
out = Path(root).resolve()
out.mkdir(parents=True, exist_ok=True)
scene = bk.reset()
library = a.palette(out / "surface")
mats = h.materials()
for key in a.FINISH:
    mats.append(bpy.data.materials.new(f"part{key}"))
bk.studio((1360, 672), samples=14, bg=(0.17, 0.185, 0.21), floor=False, strength=0.65, sun=2.65)
scene.render.film_transparent = True
lamps = []
for loc, power, col, w, hgt in [
    ((0.22, 0.54, 0.79), 6.2, (1, 0.86, 0.72), 0.87, 0.18),
    ((-0.26, -0.44, 0.36), 5.2, (0.68, 0.78, 1), 0.84, 0.12),
    ((0.71, 0.19, -0.57), 2.9, (1, 0.73, 0.45), 0.51, 0.29),
]:
    data = bpy.data.lights.new("Softbox", "AREA")
    data.shape = "RECTANGLE"
    data.color = col
    obj = bpy.data.objects.new("Softbox", data)
    scene.collection.objects.link(obj)
    lamps.append((obj, loc, power, w, hgt))


def frame(objects, view):
    coords = np.concatenate([np.array([v.co[:] for v in o.data.vertices]) for o in objects])
    origin = Vector((coords.max(0) + coords.min(0)) / 2)
    aim = Vector(view).normalized()
    cam = bk.camera(origin + aim * 220, origin, lens=74, ortho=100)
    orientation = cam.rotation_euler.to_matrix()
    flat = (coords - np.array(origin)) @ np.array(orientation)
    mid = (flat.max(0) + flat.min(0)) * 0.5
    scale = max(np.ptp(flat[:, 0]), np.ptp(flat[:, 1]) * 1360 / 672) * 1.105
    cam.data.ortho_scale = scale
    cam.location += orientation @ Vector((mid[0], mid[1], 0))
    for obj, pos, power, width, height in lamps:
        obj.location = origin + Vector(pos) * scale
        obj.rotation_euler = (origin - obj.location).to_track_quat("-Z", "Y").to_euler()
        obj.data.energy = power * scale**2
        obj.data.size = width * scale
        obj.data.size_y = height * scale
    return coords


def render(path):
    # Keep absolute output directories out of the saved scene.
    bpy.ops.render.render()
    bpy.data.images["Render Result"].save_render(str(path), scene=scene)


sets = []
for i, (slug, build) in enumerate(a.DESIGNS, 1):
    if only and str(i) not in only:
        continue
    print("BUILD", i, slug, flush=True)
    prop = build()
    assert prop.num == i
    objects = prop.finish(mats, library)
    coll = bpy.data.collections.new(f"{i:02} {slug}")
    scene.collection.children.link(coll)
    for o in objects:
        coll.objects.link(o)
        scene.collection.objects.unlink(o)
        assert not o.data.validate(), o.name
    for v, view in enumerate(((0.48, 1, 0.26), (0, 1, 0))):
        points = frame(objects, view)
        render(str(out / f"{i:02}-{v}.png"))
    print("STATS", i, slug, sum(bk.tris(o) for o in objects), np.round(np.ptp(points, axis=0), 1), flush=True)
    center = Vector((points.max(0) + points.min(0)) / 2)
    sets.append((i, objects, center))
    for o in objects:
        o.hide_render = True
if not only:
    for i, objects, center in sets:
        offset = Vector(((0.5 - (i - 1) % 2) * 140, 0, (2 - (i - 1) // 2) * 51)) - center
        for o in objects:
            o.hide_render = False
            o.location = offset
            o["design"] = i
    bk.camera((0, 470, 0), (0, 0, 0), ortho=302)
    scene.render.resolution_y = 1180
    for obj, pos, power, w, hgt in lamps:
        obj.location = Vector(pos) * 300
        obj.rotation_euler = (-obj.location).to_track_quat("-Z", "Y").to_euler()
        obj.data.energy = power * 300**2
        obj.data.size = w * 300
        obj.data.size_y = hgt * 300
    render(str(out / "scale.png"))
    scene.render.filepath = "//"
    bpy.ops.object.select_all(action="DESELECT")
    # Blender stores the full fixed-size file browser buffer, even after a shorter path is set.
    for screen in bpy.data.screens:
        for area in screen.areas:
            space = area.spaces.active
            if area.type == "FILE_BROWSER" and space.params:
                space.params.directory = b"/" * 1023
                space.params.directory = b"//"
            if area.type == "VIEW_3D":
                space.overlay.show_overlays = False
                space.region_3d.view_perspective = "CAMERA"
                space.region_3d.view_camera_zoom = -5
                space.shading.color_type = "TEXTURE"
    for mat in library.values():
        nodes = mat.node_tree.nodes
        nodes.active = next(n for n in nodes if n.type == "TEX_IMAGE" and n.image.name == "T_Field_D")
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(
        filepath=str(out / "arsenal.blend"), compress=True, relative_remap=False, copy=True
    )
