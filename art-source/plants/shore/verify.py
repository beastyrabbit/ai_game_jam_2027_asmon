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
from mathutils.bvhtree import BVHTree


def geometry(ob):
    return BVHTree.FromPolygons(
        [ob.matrix_world @ v.co for v in ob.data.vertices],
        [p.vertices[:] for p in ob.data.polygons],
    )


tree = next(o for o in objects if o.name.startswith("SM_Nah_Hohlstamm"))
wood = geometry(tree)
for ob in objects:
    if ob.name.startswith(("SM_Nah_Baumpilz", "SM_Nah_Wurzel")):
        print(ob.name, len(wood.overlap(geometry(ob))))
        assert ob.parent == tree and wood.overlap(geometry(ob))

# Check the primary roots even where the bank continues beyond the study border.
exec(Path(__file__).with_name("terrain.py").read_text())
root = next(o for o in objects if o.name.startswith("SM_Nah_Wurzel"))
import bmesh

bm = bmesh.new()
bm.from_mesh(root.data)
seen = set()
embedded = []
for v in bm.verts:
    if v in seen:
        continue
    group = [v]
    seen.add(v)
    for x in group:
        for edge in x.link_edges:
            other = edge.other_vert(x)
            if other not in seen:
                seen.add(other)
                group.append(other)
    if len(group) == 26 * 23:
        tip = min((root.matrix_world @ x.co for x in group), key=lambda p: p.z)
        embedded.append(ground(tip.x, tip.y) - tip.z)
bm.free()
assert len(embedded) == (9 if "Geflecht" in root.name else 7)
assert min(embedded) > 0, embedded
print("Primary roots in soil", len(embedded), min(embedded))

if any(o.name.startswith("SM_Nah_Baumpilz") for o in objects):
    for channel in ("Farbe", "Relief"):
        im = next(i for i in pics if i.filepath.endswith("T_Pilz_" + channel + ".png"))
        assert tuple(im.size) == (768, 384)
        assert im.colorspace_settings.name == (
            "sRGB" if channel == "Farbe" else "Non-Color"
        )
print("OK", src.stat().st_size)
