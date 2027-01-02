"""Reopen the delivered source and verify the external cache isn't needed."""

import sys
from pathlib import Path

import bpy

bpy.ops.wm.open_mainfile(filepath=str(Path(sys.argv[-1]).resolve()), load_ui=False)
sc = bpy.context.scene
assert sc.camera and not sc.view_layers[0].material_override
maps = [i for i in bpy.data.images if i.source == "FILE"]
assert len(maps) >= 25
for im in maps:
    assert im.packed_file and im.filepath.startswith("//assets/"), (
        im.name,
        im.filepath,
    )
    assert min(im.size) >= 2048, (im.name, im.size[:])
assert all(o.data.materials for o in sc.objects if o.type in ("MESH", "CURVE"))
print(
    "packed",
    len(maps),
    "objects",
    len(sc.objects),
    "materials",
    len(bpy.data.materials),
)
