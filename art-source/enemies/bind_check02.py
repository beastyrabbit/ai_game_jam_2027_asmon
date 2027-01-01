"""Compare every keyed pose against the existing beetle at the original bone heads and tails."""

from pathlib import Path
import bpy, sys, numpy as np, json

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent / "lib"))
from check_ground import import_fbx
import blkit as bk, rigkit

root = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
name = root.name
meta = json.loads((root / (name + ".json")).read_text())
scene = bk.reset()
arm, _ = import_fbx(root / ("AS_" + name + ".fbx"))
takes = {a.name.split("|")[-1]: a for a in bpy.data.actions}
with bpy.data.libraries.load(
    str(here.parent / "beetles" / ("beetle_" + name[:-2].lower() + ".blend"))
) as (src, dst):
    dst.objects = ["Armature"]
    dst.actions = src.actions
old = dst.objects[0]
scene.collection.objects.link(old)
ref = {a.name: a for a in dst.actions}
order = sorted(arm.pose.bones.keys())
assert order == sorted(old.pose.bones.keys())


from mathutils import Vector

landmarks = {
    k: [Vector(x) for x in (old.data.bones[k].head_local, old.data.bones[k].tail_local)]
    for k in order
}


def skeleton(rig):
    # FBX has no leaf length. Evaluate the original points with the skinning matrix.
    result = []
    for k in order:
        deform = rig.pose.bones[k].matrix @ rig.data.bones[k].matrix_local.inverted()
        result.append([(deform @ x)[:] for x in landmarks[k]])
    return np.array(result)


result = {}
for key, spec in meta["clips"].items():
    for rig, act in [(arm, takes[key]), (old, ref[key])]:
        rig.animation_data_create()
        rig.animation_data.action = None
        for b in rig.pose.bones:
            b.matrix_basis.identity()
        rigkit.play(rig, act)
    start = round(takes[key].frame_range[0])
    detail = None
    worst = 0
    for frame in range(spec["frames"] + 1):
        scene.frame_set(frame)
        target = skeleton(old)
        scene.frame_set(frame + start)
        e = np.linalg.norm(skeleton(arm) - target, axis=-1).max(1)
        if e.max() > worst:
            worst = e.max()
            detail = order[np.argmax(e)], frame
    print(key, float(worst), detail, flush=True)
    result[key] = round(float(worst), 6)
assert max(result.values()) < 0.05
(root / "pose_error_cm.json").write_text(json.dumps(result, indent=2) + "\n")
