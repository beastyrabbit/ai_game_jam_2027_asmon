"""Textured look check. blender -b --factory-startup -P preview_look.py -- OUTDIR [texture size] [views]"""
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "..", "lib"), HERE]
import blkit as bk
import family
import runner

args = sys.argv[sys.argv.index("--") + 1:]
out, size = args[0], int(args[1]) if len(args) > 1 else 2048
views = args[2].split(",") if len(args) > 2 else ["hero", "side", "front", "top"]
os.makedirs(out, exist_ok=True)
t0 = time.time()
bk.reset()
B = runner.build(1.0)
rects, scale = family.layout(list(B.charts.values()), size)
bk.studio(samples=40)
im = family.textures(B, rects, scale, size)
print(f"TEXTURES {time.time() - t0:.0f}s")
for k, i in im.items():
    family.save_image(i, os.path.join(out, f"T_Beetle_{k}.png"))
ob = bk.to_object("runner", B.pieces, [family.material(im)], rects, by_mat=False)
V = {
    "hero": ((330, 250, 130), (0, 0, 66), 50, None),
    "side": ((0, 800, 70), (0, 0, 78), 50, 290),
    "front": ((800, 0, 80), (0, 0, 80), 50, 270),
    "top": ((0, 0.1, 900), (0, 0, 0), 50, 290),
    "rear": ((-330, 260, 150), (0, 0, 62), 50, None),
    "head": ((265, 95, 72), (80, 4, 48), 70, None),
    "player": ((420, -120, 165), (0, 0, 75), 40, None),
}
ps = []
for v in views:
    bk.camera(*V[v][:2], lens=V[v][2], ortho=V[v][3])
    p = os.path.join(out, f"look_{v}.png")
    bk.shot(p)
    ps.append(p)
bk.sheet(ps, os.path.join(out, "look_sheet.png"), 2)
print(f"DONE {time.time() - t0:.0f}s")
