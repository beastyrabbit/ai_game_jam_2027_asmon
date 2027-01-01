"""Motion check. blender -b --factory-startup -P preview_motion.py -- OUTDIR TEXDIR stills|video [clips]"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "..", "lib"), HERE]
import bpy
import numpy as np

import blkit as bk
import family
import motion
import rigkit
import runner

args = sys.argv[sys.argv.index("--") + 1:]
out, tex, mode = args[:3]
C = motion.clips()
names = args[3].split(",") if len(args) > 3 else list(C)
os.makedirs(out, exist_ok=True)
bk.reset()
B = runner.build(1.0)
rects, scale = family.layout(list(B.charts.values()))
im = {k: bpy.data.images.load(os.path.abspath(os.path.join(tex, f"T_Beetle_{k}.png"))) for k in ("D", "N", "ORE")}
for k in ("N", "ORE"):
    im[k].colorspace_settings.name = "Non-Color"
ob = bk.to_object("runner", B.pieces, [family.material(im)], rects, by_mat=False)
skel = runner.skeleton()
arm = rigkit.armature(skel)
rigkit.bind(ob, arm)
acts = {n: rigkit.action(arm, n, motion.bake(skel, C[n]), C[n][2]) for n in names}
s = bpy.context.scene

# feet must not slide while they carry weight
for n in names:
    fn, cnt, loop, speed, _ = C[n]
    low, slip = 0, 0
    fr = motion.bake(skel, C[n])
    for foot in motion.FEET:
        b = foot.replace("_", "_foot_")
        a0 = skel[b][0]
        tr = np.array([D[b][:3, :3] @ a0 + D[b][:3, 3] for D in fr])
        low = min(low, (tr[:, 2] - a0[2]).min())
        if speed:
            down = (tr[1:, 2] - a0[2] < 0.05) & (tr[:-1, 2] - a0[2] < 0.05)
            dx = np.diff(tr[:, 0]) * 30 + speed
            slip = max(slip, np.abs(dx[down]).max() if down.any() else 0)
    print(f"CLIP {n:12s} {cnt:3d} frames  speed {speed:5.0f} cm/s  lowest ankle {low:5.1f} cm  slip {slip:5.1f} cm/s")

if mode == "stills":
    bk.studio(res=(640, 460), samples=12)
    for n in names:
        rigkit.play(arm, acts[n])
        cnt = C[n][1]
        ps = []
        for i in range(8):
            s.frame_set(round(cnt * i / (8 if C[n][2] else 7)))
            bk.camera((300, 420, 120), (0, 0, 62), lens=48)
            p = os.path.join(out, f"{n}_{i}.png")
            bk.shot(p)
            ps.append(p)
        bk.sheet(ps, os.path.join(out, f"sheet_{n}.png"), 4)
        for p in ps:
            os.remove(p)
