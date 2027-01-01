"""Small debris for the second Porter, relative to the original skeleton pivots."""

import json, sys
from pathlib import Path
import bpy, bmesh
import numpy as np
from mathutils import Vector

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parents[1] / "lib"))
from check_ground import import_fbx
import blkit as bk, delivery

out = Path(sys.argv[sys.argv.index("--") + 1])
meta = out / "Porter_02.json"
data = json.loads(meta.read_text())
scene = bk.reset()
arm, (base,) = import_fbx(out / "SK_Porter_02_LOD2.fbx")
for key, entry in data["parts"].items():
    target = key.replace("_femur_", "_leg_")
    name = "SM_Porter_02_" + target
    pivot = Vector(entry["pivot_cm"])
    assert (arm.data.bones[key].head_local - pivot).length < 0.002
    o = base.copy()
    o.data = base.data.copy()
    scene.collection.objects.link(o)
    o.name = name
    o.modifiers.clear()
    o.parent = None
    bm = bmesh.new()
    bm.from_mesh(o.data)
    weights = bm.verts.layers.deform.active

    def owned(v):
        bone = o.vertex_groups[next(iter(v[weights].keys()))].name
        if key.startswith("vane_"):
            return bone == key
        return bone.startswith(key.split("_")[0] + "_") and bone[-2:] == key[-2:]

    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not owned(v)], context="VERTS")
    bm.to_mesh(o.data)
    bm.free()
    o.vertex_groups.clear()
    bpy.ops.object.select_all(action="DESELECT")
    bpy.context.view_layer.objects.active = o
    o.select_set(True)
    bpy.ops.object.material_slot_remove_unused()
    delivery.decimate(o, 680 if key.startswith("vane") else 420)
    o.data.validate()
    for v in o.data.vertices:
        v.co -= pivot
    o.data.update()
    path = out / (name + ".fbx")
    delivery.fbx(str(path), [o], {"MESH"})
    bpy.data.objects.remove(o, do_unlink=True)
    bpy.ops.import_scene.fbx(filepath=str(path))
    (check,) = bpy.context.selected_objects
    assert (
        check.type == "MESH"
        and check.data.color_attributes.get("Wear")
        and check.data.uv_layers.get("Stock")
    )
    assert np.isfinite(np.array([v.co[:] for v in check.data.vertices])).all()
    assert np.allclose(check.matrix_world, np.eye(4), atol=0.0002)
    assert bk.tris(check) > 200
    entry.update(file=path.name, triangles=bk.tris(check))
    data["fbx_bytes"][path.name] = path.stat().st_size
    bpy.data.objects.remove(check, do_unlink=True)
data["total_bytes"] = sum(data["fbx_bytes"].values()) + data["textures_bytes"]
print("TOTAL", data["total_bytes"])
assert data["total_bytes"] < 18_000_000 and len(data["fbx_bytes"]) == 25
meta.write_text(json.dumps(data, indent=2) + "\n")
