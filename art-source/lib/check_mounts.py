"""Blender -b -P check_mounts.py -- EXPORT_ROOT SPARE_BLEND RIFLE_BLEND"""

import json
from pathlib import Path
import sys
import bpy
from mathutils import Matrix, Quaternion
from mathutils.bvhtree import BVHTree

sys.path.insert(0, str(Path(__file__).parent.parent / "soldiers"))
sys.path.insert(0, str(Path(__file__).parent))
import portrait, rigkit, spare


def decode(item):
    x, y, z, w = item["rotation_xyzw"]
    q = Quaternion((w, x, y, z))
    assert abs(q.magnitude - 1) < 1e-6
    ue = Matrix.Translation(item["position_cm"]) @ q.to_matrix().to_4x4()
    flip = Matrix.Diagonal((1, -1, 1, 1))
    return flip @ ue @ flip


def verify(label, path, expected):
    data = json.loads((root / label.lower() / (label + ".json")).read_text())
    bpy.ops.wm.open_mainfile(filepath=str(path.resolve()))
    scene = bpy.context.scene
    (arm,) = [o for o in scene.objects if o.type == "ARMATURE"]
    sockets = data["ue_reference_sockets"]
    assert {k: v["bone"] for k, v in sockets.items()} == expected
    assert {a.name for a in bpy.data.actions} == set(data["clips"])
    refs = {k: decode(v) for k, v in sockets.items()}
    for key, name in expected.items():
        marker = scene.objects[key]
        assert marker.parent == arm and marker.parent_type == "BONE" and marker.parent_bone == name
    for action, count in data["clips"].items():
        rigkit.play(arm, bpy.data.actions[action])
        for frame in range(count):
            scene.frame_set(frame)
            for key, name in expected.items():
                bone = arm.pose.bones[name]
                ref = bone.bone.matrix_local @ bone.matrix.inverted() @ arm.matrix_world.inverted()
                delta = ref @ scene.objects[key].matrix_world - refs[key]
                assert max(abs(x) for row in delta for x in row) < 0.001, (key, action, frame)
        print("PASS", label, action, count, "frames")
    scene.frame_set(0)
    return refs, arm


def surface(obj, transforms=None, space=None):
    mesh = obj.data
    mesh.calc_loop_triangles()
    points, selected = [], set()
    for v in mesh.vertices:
        if transforms is None:
            points.append(space @ v.co if space is not None else v.co.copy())
            selected.add(v.index)
            continue
        bone = obj.vertex_groups[max(v.groups, key=lambda g: g.weight).group].name
        if bone in transforms:
            selected.add(v.index)
            points.append(transforms[bone] @ v.co)
        else:
            points.append(v.co.copy())
    faces = [t.vertices[:] for t in mesh.loop_triangles if all(i in selected for i in t.vertices)]
    assert faces
    return BVHTree.FromPolygons(points, faces, all_triangles=True)


root, soldier, rifle = map(Path, sys.argv[sys.argv.index("--") + 1 :])
body, arm = verify("Spare", soldier, {"Weapon_R": "hand_r", "Palm_L": "hand_l", "Shoulder_R": "clavicle_r"})
# Recover both wrist goals solely from the exported contact frames. Keep the
# existing portrait finger curl for a clearance test, without keying any pose.
bones = spare.skeleton()
pose, _ = portrait.grasp(bones)
shoulder = surface(bpy.data.objects["Pauldrons"])
assert shoulder.find_nearest(body["Shoulder_R"].translation)[3] < 0.05
targets = json.loads((root / "rifle" / "Rifle.json").read_text())["ue_reference_sockets"]
gun = body["Shoulder_R"] @ decode(targets["Stock"]).inverted()
grips = {"shoulders": surface(bpy.data.objects["Pauldrons"], space=gun.inverted())}
for side, name in [("r", "Weapon_R"), ("l", "Palm_L")]:
    hand = "hand_" + side
    fingers = {
        k: body[name].inverted() @ pose[hand].inverted() @ p
        for k, p in pose.items()
        if k.endswith("_" + side) and k.startswith(("hand", "index", "middle", "ring", "pinky", "thumb"))
    }
    contact = decode(targets["Grip_R" if side == "r" else "Foregrip_L"])
    transforms = {k: contact @ p for k, p in fingers.items()}
    grip = transforms["hand_" + side]
    upper, lower, hand = [arm.data.bones[b + "_" + side] for b in ("upperarm", "lowerarm", "hand")]
    distance = (gun @ grip @ hand.head_local - upper.head_local).length
    assert abs(upper.length - lower.length) < distance < upper.length + lower.length
    print("PASS reach", side, round(distance, 2), "of", round(upper.length + lower.length, 2), "cm")
    grips[side] = surface(bpy.data.objects["Suit"], transforms)

prop, _ = verify("Rifle", rifle, {"Grip_R": "root", "Foregrip_L": "root", "Stock": "root"})
housing = surface(bpy.data.objects["Rifle_Body"])
for key in ("Foregrip_L", "Stock"):
    assert housing.find_nearest(prop[key].translation)[3] < 0.01, key
for part in bpy.context.scene.objects:
    if part.type == "MESH" and not part.hide_render:
        geom = surface(part)
        for side, region in grips.items():
            assert not region.overlap(geom), (side, part.name)
print("PASS contacts, glove and pauldron clearance")
