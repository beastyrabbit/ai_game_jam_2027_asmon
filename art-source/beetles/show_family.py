"""Review all three shared-atlas models and their telegraphs, with the same camera."""

import os, sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "lib"))
import bpy, blkit as bk, rigkit

src, show = sys.argv[sys.argv.index("--") + 1 :]
os.makedirs(show, exist_ok=True)
for kind, slug, scale, attack, frame in [
    ("Spitter", "spucker", 1.08, "Spit", 24),
    ("Porter", "porter", 2.05, "RamStuck", 19),
    ("Runner", "laeufer", 1, "ChargeWarn", 10),
]:
    bpy.ops.wm.open_mainfile(filepath=os.path.abspath(os.path.join(src, "beetle_" + kind.lower() + ".blend")))
    arm = bpy.data.objects["Armature"]
    bk.studio((1180, 800), samples=20, bg=(0.44, 0.45, 0.47), strength=0.81, sun=4.2)
    for i, (loc, act, t) in enumerate(
        [
            ((402, 316, 182), "Idle", 0),
            ((-413, 256, 154), "Idle", 0),
            ((183, 499, 105), attack, frame),
            ((377, -356, 159), "Death", 45),
        ]
    ):
        rigkit.play(arm, bpy.data.actions[act])
        bpy.context.scene.frame_set(t)
        bk.camera([x * scale for x in loc], (0, 0, (60 if i != 3 else 37) * scale), lens=44)
        bk.shot(os.path.join(show, f"{slug}_{i}.png"))
        if kind == "Runner":
            break
