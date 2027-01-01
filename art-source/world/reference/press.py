"""Surface of the stamping die, in metres. Bake its normals onto a flat sheet."""

import sys
from pathlib import Path

import bpy
import numpy as np

out = Path(sys.argv[-1])
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
sc.render.engine = "CYCLES"
sc.cycles.samples = 1
n = 1024
u = np.linspace(0, 1, n + 1, dtype=np.float32)
x, z = np.meshgrid((u - 0.5) * 1.70, u * 2.42)


def emboss(d, r):
    return 0.5 + 0.5 * np.cos(np.clip(d / r, 0, 1) * np.pi)


def outline(cx, cz, w, h, cut):
    a, b = np.abs(x - cx) - w / 2, np.abs(z - cz) - h / 2
    return np.maximum(np.maximum(a, b), (a + b + cut) * 0.7071)


outer = outline(0, 1.21, 1.528, 2.185, 0.146)
h = 0.006 * emboss(outer, 0.021) - 0.0028 * emboss(abs(outer + 0.031), 0.008)
for center in (0.435, 0.581, 0.727):
    d = outline(0, center, 1.21, 0.061, 0.024)
    h += 0.011 * emboss(d, 0.016) - 0.0033 * emboss(abs(d - 0.028), 0.009)
for i in (-1, 1):
    for j in (0.204, 0.861, 1.55, 2.216):
        d = np.hypot(x - i * 0.754, z - j)
        h -= 0.005 * emboss(d - 0.041, 0.015)
        h += 0.0023 * emboss(abs(d - 0.058), 0.007)
    for k in range(2):
        t = z * 402 + k
        h += (0.0021 + 0.001 * np.sin(t)) * emboss(
            abs(x - i * (0.813 + 0.0012 * np.sin(t))) + 0.0012 * np.sin(t * 2), 0.006
        )
# Two arched creases and a pressure mark stay within the pressed area.
for j in (-1, 1):
    d = outline(j * 0.386, 1.98, 0.49, 0.089, 0.033)
    h += 0.0062 * emboss(d, 0.014)
h -= 0.008 * np.exp(-((x + 0.237) ** 2 / 0.019 + (z - 1.11 + 0.32 * x) ** 2 / 0.0039))
points = np.stack((x, z, h), axis=-1).reshape(-1, 3)
ids = np.arange((n + 1) ** 2, dtype=np.int32).reshape(n + 1, n + 1)[:-1, :-1].ravel()
faces = np.stack((ids, ids + 1, ids + n + 2, ids + n + 1), axis=1)
hi = bpy.data.meshes.new("Die")
hi.vertices.add(len(points))
hi.vertices.foreach_set("co", points.ravel())
hi.loops.add(4 * len(faces))
hi.loops.foreach_set("vertex_index", faces.ravel())
hi.polygons.add(len(faces))
hi.polygons.foreach_set("loop_start", np.arange(0, 4 * len(faces), 4, dtype=np.int32))
hi.polygons.foreach_set("use_smooth", np.ones(len(faces), dtype=bool))
hi.update()
lo = bpy.data.meshes.new("Sheet")
lo.from_pydata([(-0.85, 0, 0), (0.85, 0, 0), (0.85, 2.42, 0), (-0.85, 2.42, 0)], [], [(0, 1, 2, 3)])
uv = lo.uv_layers.new()
uv.data.foreach_set("uv", [0, 0, 1, 0, 1, 1, 0, 1])
for mesh in (hi, lo):
    obj = bpy.data.objects.new(mesh.name, mesh)
    sc.collection.objects.link(obj)
    obj.select_set(True)
bpy.context.view_layer.objects.active = obj
mat = bpy.data.materials.new("Die print")
mat.use_nodes = True
lo.materials.append(mat)
target = mat.node_tree.nodes.new("ShaderNodeTexImage")
mat.node_tree.nodes.active = target
img = bpy.data.images.new("Die print", width=2048, height=2048, alpha=False, float_buffer=False)
img.colorspace_settings.name = "Non-Color"
target.image = img
sc.render.bake.use_selected_to_active = True
sc.render.bake.cage_extrusion = 0.04
sc.render.bake.max_ray_distance = 0.09
bpy.ops.object.bake(type="NORMAL", normal_space="TANGENT", margin=2)
img.filepath_raw = str(out / "press.png")
img.file_format = "PNG"
img.save()
print("DIE", len(hi.polygons) * 2, "-> 2")
