import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import bpy, np, restore, root, package, dump, arrays, get
from delivery import fbx
from audit_uv import measure

restore("layout")
ob = bpy.data.objects["SM_Ovid_Study"]
me = ob.data
me.uv_layers.remove(me.uv_layers["Pattern"])
for a in list(me.color_attributes):
    me.color_attributes.remove(a)


def corners(ob):
    me = ob.data
    xyz, ix, ids = arrays(me)
    uv = get(me.uv_layers.active.data, "uv", 2)
    return np.column_stack([xyz[ix.ravel()], uv]), ids


expected, indices = corners(ob)
names = [m.name for m in me.materials]
for i, name in enumerate(names):
    me.materials[i].name = "old" + name
    me.materials[i] = bpy.data.materials.new(name)
path = package / "SM_Ovid_Study.fbx"
fbx(str(path), [ob], {"MESH"})
assert not any(k in path.read_bytes() for k in (b".png", b".jpg", b".hdr", b".blend"))
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
sc.unit_settings.scale_length = 0.01
bpy.ops.import_scene.fbx(filepath=str(path))
(ob,) = bpy.context.selected_objects
assert ob.type == "MESH" and len(ob.data.uv_layers) == 1
ob.name = "Panel_Whole"
actual, ids = corners(ob)
assert np.allclose(expected, actual, atol=0.00001, rtol=0)
assert np.array_equal(indices, ids) and names == [m.name for m in ob.data.materials]
assert actual[:, 3:].min() >= 0 and actual[:, 3:].max() <= 1
info = measure(ob)
print("Parts", len(info), len(actual) // 3, flush=True)
for name, v in info.items():
    print(name, v, flush=True)
dump(
    root / "read.json",
    dict(
        slots=info,
        dimensions_cm=list(ob.dimensions),
        triangles=len(actual) // 3,
        corners=len(actual),
        max_error=float(np.abs(expected - actual).max()),
    ),
)
assert 150000 <= len(actual) // 3 <= 200000 and list(info) == names
assert all(
    v["stretch_max"] < 2
    and not any(v[k] for k in ("images", "flat_uv", "flat_xyz", "overlap"))
    for v in info.values()
)
