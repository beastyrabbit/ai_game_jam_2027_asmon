"""Extract and verify the static sample, without the 04 comparison body."""

import bpy
import sys
from pathlib import Path
from mathutils.bvhtree import BVHTree

root = Path(sys.argv[sys.argv.index("--") + 1])
scene = bpy.context.scene
shell = ("Scute", "Lining", "Front", "Rear", "Rim", "Root")
for ob in list(scene.objects):
    if ob.type not in ("LIGHT", "CAMERA") and ob.name not in (*shell, "Temple"):
        bpy.data.objects.remove(ob, do_unlink=True)
bpy.ops.outliner.orphans_purge(do_recursive=True)
graph = bpy.context.evaluated_depsgraph_get()
temple = BVHTree.FromObject(bpy.data.objects["Temple"], graph)
for key in shell:
    plate = BVHTree.FromObject(bpy.data.objects[key], graph)
    assert not plate.overlap(temple), key
    del plate
del temple
assert all(im.packed_file for im in bpy.data.images if im.users and im.source == "FILE")
print("Sample separated, six contact tests passed.", flush=True)
scene.render.film_transparent = True
scene.render.image_settings.color_mode = "RGBA"
scene.camera.data.lens = 28
scene.render.filepath = "//Study.png"
bpy.ops.wm.save_as_mainfile(
    filepath=str(root / "Sample05.blend"), copy=True, compress=True
)
for key in (*shell, "Temple"):
    mat = bpy.data.objects[key].data.materials[0]
    mat.use_nodes = True
    bs = mat.node_tree.nodes["Principled BSDF"]
    for socket in bs.inputs:
        for link in list(socket.links):
            mat.node_tree.links.remove(link)
    bs.inputs["Base Color"].default_value = (0.29, 0.29, 0.29, 1)
    bs.inputs["Roughness"].default_value = 0.58
    bs.inputs["Coat Weight"].default_value = 0
    bs.inputs["Subsurface Weight"].default_value = 0
scene.render.filepath = str(root / "isolated.png")
scene.cycles.samples = 10
bpy.ops.render.render(write_still=True)
