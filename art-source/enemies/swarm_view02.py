"""Render the final bound mesh, including the runner morphs and the attack."""

from pathlib import Path
import bpy, sys, json

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here))
from carapace02 import studio, picture
import rigkit

args = sys.argv[sys.argv.index("--") + 1 :]
root, out = [Path(x).resolve() for x in args[:2]]
out.mkdir(exist_ok=True, parents=True)
bpy.ops.wm.open_mainfile(filepath=str(root / (root.name + ".blend")))
kind = root.name[:-2]
runner = kind == "Runner"
meta = json.loads((root / (root.name + ".json")).read_text())
scene = bpy.context.scene
arm = bpy.data.objects["Armature"]
mesh = bpy.data.objects["SK_" + root.name]


def pose(key, frame):
    rigkit.play(arm, bpy.data.actions[key])
    scene.frame_set(frame)


def variation(key):
    v = meta["variants"][key]
    arm.scale = [v["scale"]] * 3
    for m in ["Reed", "Flint"]:
        mesh.data.shape_keys.key_blocks[m].value = float(m == key)
    for i in [0, 6, 9]:
        mesh.data.materials[i].node_tree.nodes["Dye"].inputs[2].default_value = (
            *v["dye"],
            1,
        )


if "strong" in args:
    from elder02 import activate

    key = "Elder" if runner else "Caustic"
    params = meta["variants"][key]
    studio(8, (836, 625))
    pose("Idle", 0)
    picture(kind, (0, 0, 85), 379, out / "normal.png", (484, 572, 230))
    activate(mesh, params)
    picture(kind, (0, 0, 98), 385, out / "strong.png", (484, 572, 230))
    pose("ChargeWarn" if runner else "Spit", 7 if runner else 26)
    picture(kind, (0, 0, 103), 409, out / "tell.png", (681, 330, 186))
elif "film" in args:
    studio(3, (640, 448))
    scene.render.use_persistent_data = True
    takes = (
        [
            ("Idle", 0, 30, 2),
            ("Walk", 0, 28, 2),
            ("Run", 0, 14, 1),
            ("ChargeWarn", 0, 24, 1),
            ("ChargeRun", 0, 12, 1),
            ("AttackLunge", 0, 26, 1),
        ]
        if runner
        else [
            ("Idle", 0, 30, 2),
            ("Walk", 0, 28, 2),
            ("Run", 0, 14, 1),
            ("Spit", 0, 45, 1),
        ]
    )
    idx = 0
    for key, first, last, stride in takes:
        for i in range(first, last, stride):
            pose(key, i)
            target = (0, 0, 85)
            picture(kind, target, 380 if runner else 398, out / ("%04d.png" % idx))
            idx += 1
else:
    studio(9, (890, 700))
    if "quick" in args:
        scene.cycles.samples = 4
    pose("Idle", 0)
    picture(kind, (0, 0, 84), 382 if runner else 386, out / "base.png")
    if runner:
        for key in ["Reed", "Flint"]:
            variation(key)
            picture(kind, (0, 0, 84), 382, out / (key + ".png"))
        variation("Chalk")
        pose("ChargeWarn", 7)
    else:
        pose("Spit", 26)
    picture(
        kind,
        (0, 0, 84),
        348 if runner else 385,
        out / "tell.png",
        (680, 346, 146) if runner else (590, 532, 220),
    )
