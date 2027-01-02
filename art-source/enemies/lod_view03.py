"""Render actual package FBXs in the same frame and save projections for outline tests."""

from pathlib import Path
import bpy, sys, json, numpy as np
from mathutils import Vector

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent / "lib"))
from check_ground import import_fbx
import blkit as bk, rigkit

scratch = Path(sys.argv[sys.argv.index("--") + 1])
layered = "04" in sys.argv
name = "Runner04" if layered else "RunnerUE03"
root = here.parent / "export/enemies" / name
meta = json.loads((root / (name + ".json")).read_text())
scene = bk.reset()
with bpy.data.libraries.load(
    str(scratch / "Runner04.blend" if layered else here / "Runner03.blend")
) as (src, dst):
    dst.materials = ["Runner_" + s for s in meta["slots"]]
mats = dst.materials
for image in bpy.data.images:
    if image.name.startswith("Runner_"):
        image.filepath = str(root / image.name)
        image.reload()
        expected = (
            2048 if image.name.startswith(("Runner_Plate_", "Runner_Body_")) else 512
        )
        assert tuple(image.size) == (expected, expected)
rig, _ = import_fbx(root / meta["animation"])
takes = {a.name.split("|")[-1]: a for a in bpy.data.actions}
assert set(takes) == set(meta["clips"])
bk.studio((768, 608), 10, (0.22, 0.25, 0.26), False, sun=0, strength=0.82)
scene.cycles.device = "CPU"
scene.cycles.transmission_bounces = 5
scene.cycles.max_bounces = 6
scene.render.film_transparent = True
scene.render.image_settings.color_mode = "RGBA"
scene.render.use_persistent_data = True
scene.view_settings.exposure = 0.33
tree = scene.world.node_tree
env = tree.nodes.new("ShaderNodeTexEnvironment")
env.image = bpy.data.images.load(
    str(Path(bpy.utils.system_resource("DATAFILES")) / "studiolights/world/forest.exr")
)
tree.links.new(env.outputs[0], tree.nodes["Background"].inputs[0])
for az, el, tint, energy in [
    (156, 4, (1, 0.56, 0.19), 10),
    (163, 7, (1, 0.18, 0.26), 1.25),
]:
    a, e = np.radians([az - 36, el])
    d = Vector((-np.cos(a) * np.cos(e), np.sin(a) * np.cos(e), np.sin(e)))
    light = bpy.data.lights.new("Sun", "SUN")
    light.energy, light.angle, light.color = energy, 0.085, tint
    ob = bpy.data.objects.new(light.name, light)
    scene.collection.objects.link(ob)
    ob.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()
target = Vector((0, 0, 72))
direction = Vector((388, 371, 153)).normalized()
camera = bk.camera(
    target + direction * 600, target, 36 * 1920 / (2 * 768 * np.tan(np.radians(40)))
)
for tag, entry in meta["files"].items():
    arm, (obj,) = import_fbx(root / entry["file"])
    for idx, material in enumerate(mats):
        assert obj.data.materials[idx].name.split(".")[0] == material.name
        obj.data.materials[idx] = material
    arm.animation_data_create()
    obj.data.calc_loop_triangles()
    faces = np.array([t.vertices[:] for t in obj.data.loop_triangles], "i")
    samples = {"faces": faces}
    for clip, frame in [("Idle", 0), ("ChargeRun", 5), ("Death", 15)]:
        arm.animation_data.action = None
        for bone in arm.pose.bones:
            bone.matrix_basis.identity()
        action = takes[clip]
        rigkit.play(arm, action)
        scene.frame_set(round(action.frame_range[0]) + frame)
        ev = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
        samples[clip] = np.array(
            [ev.matrix_world @ v.co for v in ev.data.vertices], "f"
        )
        if clip == "Idle" and "measure" not in sys.argv:
            bk.shot(scratch / (tag + ".png"))
    np.savez(scratch / (tag + ".npz"), **samples)
    obj.hide_render = True
