"""Render the imported far mesh at the Kernwald plate's native pixel pitch."""

from pathlib import Path
import bpy, sys, json, math
from mathutils import Vector

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here))
import workshop as workshop, blkit as bk
from check_ground import import_fbx

args = sys.argv[sys.argv.index("--") + 1 :]
root, out = map(lambda p: Path(p).resolve(), args[:2])
out.mkdir(exist_ok=True, parents=True)
meta = json.loads((root / (root.name + ".json")).read_text())
bpy.ops.wm.open_mainfile(filepath=str(root / (root.name + ".blend")))
scene = bpy.context.scene
for o in scene.objects:
    o.hide_render = True
mats = {m.name: m for m in bpy.data.materials}
rig, (mesh,) = import_fbx(root / ("SK_" + root.name + "_LOD2.fbx"))
for i, m in enumerate(mesh.data.materials):
    mesh.data.materials[i] = mats[m.name.split(".")[0]]
rig.scale = [float(args[2])] * 3
rig.rotation_euler.z = math.radians(33)
bk.studio((224, 208), 48, (0.5, 0.46, 0.54), False, sun=0, strength=1)
scene.cycles.device = "CPU"
scene.render.film_transparent = True
scene.render.image_settings.color_mode = "RGBA"
scene.cycles.use_denoising = False
for az, el, rgb, power in [
    (156, 4, (1, 0.56, 0.19), 10),
    (163, 7, (1, 0.18, 0.26), 1.25),
]:
    # Field view looks along azimuth 36, camera here looks down -X.
    a = math.radians(az - 36)
    e = math.radians(el)
    d = Vector((-math.cos(a) * math.cos(e), math.sin(a) * math.cos(e), math.sin(e)))
    l = bpy.data.lights.new("Sun", "SUN")
    l.energy = power
    l.angle = 0.085
    l.color = rgb
    ob = bpy.data.objects.new(l.name, l)
    scene.collection.objects.link(ob)
    ob.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()
if "capsule_light" in meta:
    lamp = meta["capsule_light"]
    l = bpy.data.lights.new("Lantern", "POINT")
    l.color = [((x / 255 + 0.055) / 1.055) ** 2.4 for x in lamp["color_srgb"]]
    # Approximate visual match in a centimetre scene. Unreal uses lumens.
    l.energy = lamp["intensity_lm"] * 10000 / 260
    l.shadow_soft_size = lamp["source_radius_cm"]
    ob = bpy.data.objects.new(l.name, l)
    scene.collection.objects.link(ob)
    ob.parent = rig
    ob.location = lamp["rest_position_cm"]
medium, (mid,) = import_fbx(root / ("SK_" + root.name + "_LOD1.fbx"))
medium.scale = rig.scale
medium.rotation_euler = rig.rotation_euler
for i, m in enumerate(mid.data.materials):
    mid.data.materials[i] = mats[m.name.split(".")[0]]
if len(args) > 3:
    from elder02 import activate

    params = meta["variants"][args[3]]
    assert abs(rig.scale.x - params["scale"]) < 0.0001
    activate(mesh, params)
    activate(mid, params, shade=False)
for dist in (25, 50, 80):
    mid.hide_render = dist != 25
    mesh.hide_render = dist == 25
    cam = bk.camera((dist * 100, 0, 164), (0, 0, 100), 23)
    cam.data.sensor_width = 36 * 224 / 1600
    bk.shot(out / (str(dist) + ".png"))
if "capsule_light" in meta:
    for sun in bpy.data.lights:
        if sun.type == "SUN":
            sun.energy *= 0.045
    scene.world.node_tree.nodes["Background"].inputs[1].default_value = 0.16
    scene.render.resolution_x, scene.render.resolution_y = 480, 360
    scene.cycles.samples = 10
    scene.cycles.use_denoising = True
    bk.camera((-570, 220, 280), (0, 24, 164), 50, 174)
    for state in ("on", "off"):
        ob.hide_render = state == "off"
        bk.shot(out / (state + ".png"))
