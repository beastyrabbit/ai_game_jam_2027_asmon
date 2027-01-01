"""Refresh the embedded colour atlas and read actual Blender geometry into the bake cache."""

import bpy, sys
from pathlib import Path
import numpy as np

src = Path(__file__).resolve().parents[1]
cache = Path(sys.argv[-1])
data = (src.parent / "export/plants/detail/T_Krone.png").read_bytes()
for path in [src / "shore/Ufer.blend", src / "Nahmodelle.blend"]:
    bpy.ops.wm.open_mainfile(filepath=str(path), load_ui=True)
    img = next(i for i in bpy.data.images if i.filepath.endswith("T_Krone.png"))
    if bytes(img.packed_file.data) != data:
        img.pack(data=data, data_len=len(data))
        for pack in img.packed_files:
            pack.filepath = img.filepath
        bpy.context.preferences.filepaths.save_version = 0
        bpy.ops.wm.save_as_mainfile(
            filepath=str(path), relative_remap=False, compress=False
        )
    assert bytes(img.packed_file.data) == data
for ob in bpy.data.objects:
    if (
        not ob.name.startswith("SM_Nah_")
        or ob.type != "MESH"
        or "Schirmbaum" in ob.name
    ):
        continue
    mesh = ob.data
    coords = np.empty((len(mesh.vertices), 3), "f")
    mesh.vertices.foreach_get("co", coords.ravel())
    loops = np.empty(len(mesh.loops), "i")
    mesh.loops.foreach_get("vertex_index", loops)
    uv = np.empty((len(mesh.loops), 2), "f")
    mesh.uv_layers[-1].data.foreach_get("uv", uv.ravel())
    tri = np.empty((len(mesh.loop_triangles), 3), "i")
    mesh.loop_triangles.foreach_get("loops", tri.ravel())
    colors = np.empty((len(mesh.vertices), 4), "f")
    mesh.color_attributes["Wind"].data.foreach_get("color", colors.ravel())
    np.savez(
        cache / (ob.name + ".npz"),
        xyz=coords[loops],
        uv=uv,
        tri=tri,
        wind=colors[loops],
    )
