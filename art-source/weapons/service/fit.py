"""One static two-hand pose using Spare's exported wrist and shoulder frames."""

from pathlib import Path
import math, json
import bpy
from check_ground import import_fbx
from mathutils import Vector as V, Matrix as M, Quaternion
from mathutils.bvhtree import BVHTree
import portrait, spare

src = Path(__file__).resolve().parents[2]


def decode(spec):
    x, y, z, w = spec["rotation_xyzw"]
    flip = M.Diagonal((1, -1, 1, 1))
    return (
        flip
        @ M.Translation(spec["position_cm"])
        @ Quaternion((w, x, y, z)).to_matrix().to_4x4()
        @ flip
    )


def geometry(o, transforms=None, space=None):
    me = o.data
    me.calc_loop_triangles()
    vertices = []
    included = set()
    for v in me.vertices:
        k = o.vertex_groups[max(v.groups, key=lambda g: g.weight).group].name
        p = v.co
        if transforms is None or k in transforms:
            included.add(v.index)
            if transforms is not None:
                p = transforms[k] @ p
        vertices.append(space @ p if space is not None else p.copy())
    faces = [
        t.vertices[:]
        for t in me.loop_triangles
        if all(i in included for i in t.vertices)
    ]
    return BVHTree.FromPolygons(vertices, faces, all_triangles=True)


def solve(meta, pump_x=0):
    bones = spare.skeleton()
    pose, _ = portrait.grasp(bones)
    contacts = json.loads((src / "export/spare/modules/sizes.json").read_text())[
        "ue_reference_sockets"
    ]
    sockets = {k: decode(v) for k, v in meta["ue_reference_sockets"].items()}
    sockets["Foregrip_L"][0][3] += pump_x
    gun = decode(contacts["Shoulder_R"]) @ sockets["Stock"].inverted()
    result = {k: M.Identity(4) for k in bones}
    p = M.Translation(bones["head"][0])
    result["head"] = p @ M.Rotation(math.radians(35), 4, "Z") @ p.inverted()
    regions = {}
    reach = {}
    for s, a, b in [("r", "Weapon_R", "Grip_R"), ("l", "Palm_L", "Foregrip_L")]:
        up, lo, hand = [k + "_" + s for k in ("upperarm", "lowerarm", "hand")]
        correction = sockets[b] @ decode(contacts[a]).inverted() @ pose[hand].inverted()
        handpose = {
            k: correction @ mat
            for k, mat in pose.items()
            if k.endswith("_" + s)
            and k.startswith(("hand", "index", "middle", "ring", "pinky", "thumb"))
        }
        regions[s] = handpose
        result.update({k: gun @ mat for k, mat in handpose.items()})
        shoulder, elbow, wrist = [V(bones[k][0]) for k in (up, lo, hand)]
        target = result[hand] @ wrist
        d = target - shoulder
        u, v = (elbow - shoulder).length, (wrist - elbow).length
        reach[s] = [round(d.length, 4), round(u + v, 4)]
        print("reach", s, reach[s])
        assert abs(u - v) < d.length < u + v
        pole = V((0, 23, -35) if s == "l" else (0, -0.92, -0.39))
        along = (d.length**2 + u**2 - v**2) / (2 * d.length)
        goal = (
            shoulder
            + d.normalized() * along
            + (pole - pole.project(d)).normalized() * math.sqrt(u * u - along * along)
        )
        for k, x, y, p, q in [
            (up, shoulder, elbow, shoulder, goal),
            (lo, elbow, wrist, goal, target),
        ]:
            result[k] = (
                M.Translation(p)
                @ (y - x).rotation_difference(q - p).to_matrix().to_4x4()
                @ M.Translation(-x)
            )
        for k in bones:
            if k.endswith("_" + s) and k.startswith(
                ("upperarm_twist", "lowerarm_twist")
            ):
                result[k] = result[up if k.startswith("upper") else lo]
    return result, gun, regions, reach


def load_spare():
    with bpy.data.libraries.load(str(src / "soldiers/wardrobe.blend")) as (data, dest):
        dest.materials = ["M_Spare", "M_Health"]
    mats = {m.name: m for m in dest.materials}
    pieces = []
    arm = None
    for part in ("Gloves", "Helmet", "Chest", "Legs", "Boots"):
        rig, (o,) = import_fbx(src / f"export/spare/modules/SK_Spare_A01_{part}.fbx")
        if arm is None:
            arm = rig
        else:
            o.parent = arm
            o.modifiers[0].object = arm
            bpy.data.objects.remove(rig, do_unlink=True)
        for slot in o.material_slots:
            slot.material = mats[slot.material.name.split(".")[0]]
        pieces.append(o)
    return arm, pieces


def apply(arm, pose):
    for k in spare.skeleton():
        b = arm.pose.bones[k]
        b.matrix = pose[k] @ b.bone.matrix_local
        bpy.context.view_layer.update()
    bpy.context.view_layer.update()
