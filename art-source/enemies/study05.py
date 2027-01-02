"""One supraorbital shield in the existing idle pose. Distances in centimetres."""

import bpy, sys
from pathlib import Path
from mathutils import Vector

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here.parent / "lib"), str(here)]
import blkit as bk

args = sys.argv[sys.argv.index("--") + 1 :]
root = Path(args[0]).resolve()
rev = args[1]
src = "Runner03" if rev == "03" else "Runner04"
base = root.parent / src.lower()
bpy.ops.wm.open_mainfile(filepath=str(base / (src + ".blend")))
sc = bpy.context.scene
ob = bpy.data.objects["SK_" + src]
arm = bpy.data.objects["Armature"]
for image in bpy.data.images:
    if image.source == "FILE" and not image.packed_file:
        d = base / "2048" if image.name.startswith("Runner_Plate_") else base
        image.filepath = str(d / image.name)
        assert (d / image.name).exists()
sc.frame_set(0)
bone = arm.pose.bones["head"]
pose = arm.matrix_world @ bone.matrix @ bone.bone.matrix_local.inverted()
print("pose", pose, flush=True)
objs = [ob]
if rev == "05":
    from insert05 import install

    objs.extend(install(root, ob, pose))
draft = "test" in args
w = 800 if draft else 1440
bk.studio(
    (w, 2 * w // 3), 5 if draft else 18, (0.03, 0.04, 0.04), False, sun=0, strength=0.38
)
sc.cycles.device = "CPU"
sc.cycles.max_bounces = 6
sc.cycles.transmission_bounces = 5
sc.cycles.use_adaptive_sampling = True
sc.cycles.adaptive_threshold = 0.026
sc.cycles.sample_clamp_indirect = 3.0
sc.render.use_persistent_data = True
world = sc.world.node_tree
env = world.nodes.new("ShaderNodeTexEnvironment")
env.image = bpy.data.images.load(
    str(Path(bpy.utils.system_resource("DATAFILES")) / "studiolights/world/forest.exr")
)
world.links.new(env.outputs[0], world.nodes["Background"].inputs[0])
target = pose @ Vector((88, 24, 57))
for delta, power, tint, size in [
    ((-95, 30, 61), 190000, (1, 0.84, 0.64), 48),
    ((80, 53, 133), 143000, (0.71, 0.86, 1), 90),
    ((5, 80, -25), 64000, (0.58, 0.74, 1), 58),
]:
    lamp = bpy.data.lights.new("Canopy", "AREA")
    lamp.energy = power
    lamp.size = size
    lamp.color = tint
    o = bpy.data.objects.new(lamp.name, lamp)
    sc.collection.objects.link(o)
    o.location = target + Vector(delta)
    o.rotation_euler = (-Vector(delta)).to_track_quat("-Z", "Y").to_euler()
for mode in ("color", "grey"):
    if mode not in args:
        continue
    if mode == "grey":
        m = bpy.data.materials.new("Plaster")
        m.use_nodes = True
        bs = m.node_tree.nodes["Principled BSDF"]
        bs.inputs["Base Color"].default_value = (0.29, 0.29, 0.29, 1)
        bs.inputs["Roughness"].default_value = 0.58
        for obj in objs:
            for i in range(len(obj.data.materials)):
                obj.data.materials[i] = m
    for distance, point, direction, lens in [
        (50, (87.5, 23, 56), (0.52, 1, 0.4), 34),
        (20, (88, 24.5, 59), (0.41, 1, 0.32), 33),
    ]:
        if str(distance) not in args:
            continue
        t = pose @ Vector(point)
        eye = t + (pose.to_3x3() @ Vector(direction)).normalized() * distance
        bk.camera(eye, t, lens)
        if rev == "05" and "save" in args and mode == "color" and distance == 50:
            for image in bpy.data.images:
                if image.source == "FILE" and image.users and not image.packed_file:
                    image.pack()
            bpy.ops.wm.save_as_mainfile(
                filepath=str(root / "Shield05.blend"), copy=True, compress=True
            )
        bk.shot(
            root
            / (("test-" if draft else "") + rev + "-" + mode + str(distance) + ".png")
        )
