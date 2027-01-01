"""Breakaway beetle legs and back plates. Preserve the first edition's fracture pivots."""

import sys, json, bmesh, bpy, numpy as np
from pathlib import Path
from mathutils import Matrix

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent / "lib"))
import blkit as bk, delivery

root = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
name = root.name
kind = name[:-2]
ref = here.parent / "export" / ("beetle_" + kind.lower())
old = json.loads((ref / ("Beetle_" + kind + ".json")).read_text())
bpy.ops.wm.open_mainfile(filepath=str(root / (name + ".blend")))
scene = bpy.context.scene
source = bpy.data.objects["SK_" + name + "_LOD1"]
manifest = {}
for part, row in old["parts"].items():
    pivot = np.array(row["pivot_cm"])
    ob = source.copy()
    ob.data = source.data.copy()
    scene.collection.objects.link(ob)
    ob.hide_set(False)
    ob.hide_render = False
    ob.parent = None
    ob.modifiers.clear()
    ob.shape_key_clear()
    ob.name = "SM_" + name + "_" + part

    def included(group):
        if part.startswith("vane"):
            return group == part
        return group.startswith(part.split("_")[0] + "_") and group.endswith(part[-2:])

    keep = {
        v.index
        for v in ob.data.vertices
        if included(ob.vertex_groups[max(v.groups, key=lambda a: a.weight).group].name)
    }
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    bmesh.ops.delete(
        bm, geom=[v for v in bm.verts if v.index not in keep], context="VERTS"
    )
    bm.to_mesh(ob.data)
    bm.free()
    ob.vertex_groups.clear()
    ob.data.transform(Matrix.Translation(-pivot))
    ob.data.update()
    used = {p.material_index for p in ob.data.polygons}
    for i in reversed(range(len(ob.data.materials))):
        if i not in used:
            ob.data.materials.pop(index=i)
    file = root / (ob.name + ".fbx")
    delivery.fbx(str(file), [ob], {"MESH"})
    manifest[part] = dict(
        file=file.name,
        triangles=bk.tris(ob),
        pivot_cm=pivot.tolist(),
        bytes=file.stat().st_size,
    )
    assert bk.tris(ob) > 50
    bpy.data.objects.remove(ob, do_unlink=True)
for part, row in manifest.items():
    bk.reset()
    bpy.ops.import_scene.fbx(filepath=str(root / row["file"]))
    (ob,) = bpy.context.scene.objects
    assert ob.type == "MESH" and bk.tris(ob) == row["triangles"]
    assert ob.data.color_attributes.get("Wear") and ob.data.uv_layers.get("Stock")
    assert np.allclose(ob.matrix_world, np.eye(4), atol=0.001)
    assert np.isfinite(np.array([v.co[:] for v in ob.data.vertices])).all()
print("Fractures", len(manifest), sum(v["bytes"] for v in manifest.values()))
(root / "fragments.json").write_text(json.dumps(manifest, indent=2) + "\n")
