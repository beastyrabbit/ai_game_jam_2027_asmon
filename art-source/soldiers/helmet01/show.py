"""Neutral Cycles comparison of two reimported game meshes with the same studio and camera."""

import sys
from pathlib import Path
import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent), str(HERE.parents[1] / "lib")]
import blkit as bk
from check_ground import import_fbx

args = sys.argv[sys.argv.index("--") + 1 :]
root, out = [Path(x).resolve() for x in args[:2]]
quick = "quick" in args
out.mkdir(exist_ok=True, parents=True)
base = HERE.parents[1] / "export/spare/modules"
name = "SK_Spare_A01_Helmet.fbx"
target = Vector((2, 0, 179.1))
for mode, path, file, material in [
    (
        "new",
        (root if (root / "Helmet01.blend").exists() else HERE) / "Helmet01.blend",
        root / name,
        "M_Spare_HelmStudy",
    ),
    ("old", HERE.parent / "wardrobe.blend", base / name, "M_Spare"),
]:
    if quick and mode == "old":
        continue
    bpy.ops.wm.open_mainfile(filepath=str(path))
    scene = bpy.context.scene
    for ob in list(scene.objects):
        bpy.data.objects.remove(ob, do_unlink=True)
    _, (helm,) = import_fbx(file)
    mat = bpy.data.materials[material]
    helm.material_slots[0].material = mat
    clay = mat.copy()
    bs = clay.node_tree.nodes["Principled BSDF"]
    for k, value in [
        ("Base Color", (0.35, 0.35, 0.35, 1)),
        ("Roughness", 0.56),
        ("Metallic", 0),
        ("Coat Weight", 0),
    ]:
        sock = bs.inputs[k]
        for link in list(sock.links):
            clay.node_tree.links.remove(link)
        sock.default_value = value
    size = (900, 820) if quick else (1280, 1160)
    bk.studio(size, 12 if quick else 40, (0.31, 0.31, 0.31), strength=0.48, floor=False, sun=0)
    world = scene.world.node_tree
    camera = world.nodes.new("ShaderNodeLightPath")
    mix = world.nodes.new("ShaderNodeMixShader")
    bg = world.nodes.new("ShaderNodeBackground")
    bg.inputs[0].default_value = (0.105, 0.105, 0.105, 1)
    world.links.new(camera.outputs["Is Camera Ray"], mix.inputs[0])
    world.links.new(world.nodes["Background"].outputs[0], mix.inputs[1])
    world.links.new(bg.outputs[0], mix.inputs[2])
    world.links.new(mix.outputs[0], world.nodes["World Output"].inputs[0])
    for pos, power, w, h in [
        ((39, -52, 65), 71000, 59, 48),
        ((59, 48, 13), 36000, 25, 65),
        ((-56, 20, 45), 96000, 70, 23),
        ((-32, -62, 0), 22000, 11, 45),
        ((37, -12, -30), 7300, 35, 22),
    ]:
        data = bpy.data.lights.new("Softbox", "AREA")
        data.shape = "RECTANGLE"
        data.energy = power
        data.size = w
        data.size_y = h
        lamp = bpy.data.objects.new("Softbox", data)
        scene.collection.objects.link(lamp)
        lamp.location = target + Vector(pos)
        lamp.rotation_euler = (target - lamp.location).to_track_quat("-Z", "Y").to_euler()
    for view, offset in [
        ("hero", (1, -0.60, 0.31)),
        ("face", (1, 0, 0.04)),
        ("side", (0.1, -1, 0.17)),
        ("rear", (-1, -0.8, 0.46)),
    ]:
        if quick and view not in ("hero", "rear"):
            continue
        bk.camera(target + Vector(offset).normalized() * 123, target, lens=96)
        for finish, shader in [("paint", mat), ("gray", clay)]:
            if quick and finish == "gray" and view == "rear":
                continue
            helm.material_slots[0].material = shader
            bk.shot(str(out / f"{mode}-{view}-{finish}.png"))
