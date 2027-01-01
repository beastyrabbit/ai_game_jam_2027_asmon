import bpy
from pathlib import Path

src = Path(bpy.data.filepath)
assert src.stat().st_size <= 80000000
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
branches = [o for o in objects if o.name.startswith("SM_Nah_Ast")]
sprays = [o for o in objects if o.name.startswith("SM_Nah_Laub")]
assert len(branches) == 14 and len(sprays) == 140
assert all(o.parent == tree for o in branches + sprays)
assert len({o.data for o in branches + sprays}) == 6
atlas = next(i for i in pics if i.filepath.endswith("T_Krone.png"))
assert tuple(atlas.size) == (1024, 512)
assert not any(
    n.type == "BSDF_TRANSPARENT" for n in sprays[0].data.materials[0].node_tree.nodes
)
print("Crown", len(branches), len(sprays), atlas.packed_file.size)
gold_tree = next(o for o in objects if o.name.startswith("SM_Nah_Schirmbaum"))
gold_wood = geometry(gold_tree)
residents = [o for o in objects if o.name.startswith("SM_Auf_")]
if residents:
    assert len({o.data for o in residents}) == 6
    for ob in residents:
        assert ob.parent in (tree, gold_tree)
        assert (wood if ob.parent == tree else gold_wood).overlap(geometry(ob)), ob.name
    print("Living", len(residents))
for ob in objects:
    if ob.name.startswith("SM_Nah_Baumpilz"):
        print(ob.name, len(wood.overlap(geometry(ob))))
        assert ob.parent == tree and wood.overlap(geometry(ob))

# Check the primary roots even where the bank continues beyond the study border.
exec(Path(__file__).with_name("terrain.py").read_text())
root = next(o for o in objects if o.name.startswith("SM_Nah_Wurzel"))


def edge_points(o):
    return {
        tuple(o.matrix_world @ v.co)
        for v in o.data.vertices
        if abs(v.co.z - 206) < 0.001
    }


assert root.parent == tree
assert len(edge_points(root)) == 140 and edge_points(tree) == edge_points(root)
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
    if any(abs(v.co.z - 206) < 0.001 for v in group):
        tip = min((root.matrix_world @ x.co for x in group), key=lambda p: p.z)
        embedded.append(ground(tip.x, tip.y) - tip.z)
bm.free()
assert len(embedded) == 7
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
