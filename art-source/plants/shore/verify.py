import bpy
from pathlib import Path

src = Path(bpy.data.filepath)
assert src.stat().st_size <= 40000000
assert not bpy.data.libraries
sc = bpy.context.scene
pics = [im for im in bpy.data.images if im.type == "IMAGE"]
assert len(pics) >= 39
for im in pics:
    assert im.packed_file and im.size[0] and max(im.size) <= 2048
    assert im.filepath.startswith("//")
    assert all(
        not e.filepath.startswith("/") or e.filepath.startswith("//")
        for e in im.packed_files
    )
objects = [o for o in sc.objects if o.type == "MESH" and o.name != "Haze"]
assert sorted(o.name for o in sc.objects if o.type == "CAMERA") == ["Ufer", "Wurzel"]
print("Images", len(pics), sum(i.packed_file.size for i in pics))
print("Instances", len(objects), sum(len(o.data.loop_triangles) for o in objects))
print(
    "Meshes",
    len({o.data for o in objects}),
    sum(len(m.loop_triangles) for m in {o.data for o in objects}),
)
for m in bpy.data.meshes:
    print(m.name, len(m.loop_triangles), m.users)
    assert not m.validate(), m.name
print("OK", src.stat().st_size)
