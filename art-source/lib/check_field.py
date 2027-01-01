"""Read back all equipment LODs, slot UVs, action channels and packed textures."""

import bpy
import sys
import os
import json

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from check_ground import check_export
from check_finish import check_finish

root, source = sys.argv[sys.argv.index("--") + 1 :]
label = os.path.basename(source).split(".")[0].title()
with open(os.path.join(root, label + ".json")) as f:
    data = json.load(f)
bpy.ops.wm.open_mainfile(filepath=os.path.abspath(source))
size = data["surface"]["pixels"] if label == "Spare" else 1024
assert len([i for i in bpy.data.images if i.packed_file and tuple(i.size) == (size, size)]) == 3
assert len(bpy.data.actions) == len(data["clips"])
for filename in data["files_bytes"]:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene
    s.unit_settings.scale_length = 0.01
    bpy.ops.import_scene.fbx(filepath=os.path.abspath(os.path.join(root, filename)))
    (arm,) = [o for o in s.objects if o.type == "ARMATURE"]
    assert len(arm.data.bones) == data["bones"]
    assert all(abs(q - 1) < 0.0001 for q in arm.scale)
    assert [b.name for b in arm.data.bones if not b.parent] == ["root"]
    if filename.startswith("AS_"):
        clip = filename[:-4].split("_")[-1]
        a = arm.animation_data.action
        assert round(a.frame_range[1] - a.frame_range[0]) + 1 == data["clips"][clip]
        if clip in ("Reload", "Fire"):
            bone = "magazine" if clip == "Reload" else ("bolt" if label == "Rifle" else "slide")
            s.frame_set(int(a.frame_range[0]))
            pt = arm.pose.bones[bone].head.copy()
            s.frame_set(int(a.frame_range[0]) + (18 if clip == "Reload" else 1))
            assert (arm.pose.bones[bone].head - pt).length > (19 if clip == "Reload" else 3)
    else:
        objects = [o for o in s.objects if o.type == "MESH"]
        slot = "M_Health" if label == "Spare" else "M_Ammo_" + label
        (gauge,) = [o for o in objects if o.data.materials[0].name == slot]
        if label == "Spare":
            for obj in objects:
                if obj != gauge:
                    check_finish(obj, data["surface"], obj.name)
        axis = 2 if label == "Spare" else 0
        us = [
            (
                gauge.data.vertices[l.vertex_index].co[axis],
                gauge.data.uv_layers.active.data[l.index].uv.x,
            )
            for l in gauge.data.loops
        ]
        assert min(u for _, u in us) == 0 and max(u for _, u in us) == 1
        assert (
            all(abs(u - (z - 127) / 16) < 0.0001 for z, u in us) if label == "Spare" else {u for _, u in us} == {0, 1}
        )
        assert (min(us)[1] == 0) == (axis == 2)
        assert all(0 < len(v.groups) <= 4 for o in objects for v in o.data.vertices)
        assert all(o.data.uv_layers.active for o in objects)
        print(
            filename,
            slot,
            len(objects),
            sum(len(f.vertices) - 2 for o in objects for f in o.data.polygons),
        )
check_export(root)
print("PASS", label)
