"""Neutral Cycles comparison of two reimported game meshes with the same studio and camera."""

import sys
from pathlib import Path
import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent), str(HERE.parents[1] / "lib")]
sys.path.insert(0, str(HERE))
import blkit as bk
import lighting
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
    lighting.studio(scene, target, quick)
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
