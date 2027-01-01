"""Quick shape check. blender -b --factory-startup -P preview_clay.py -- OUTDIR [q] [views]"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "..", "lib"), HERE]
import blkit as bk
import runner

args = sys.argv[sys.argv.index("--") + 1:]
out, q = args[0], float(args[1]) if len(args) > 1 else 1.0
views = args[2].split(",") if len(args) > 2 else ["hero", "side", "front", "top"]
os.makedirs(out, exist_ok=True)
bk.reset()
B = runner.build(q)
ob = bk.to_object("runner", B.pieces, bk.clay_materials())
lo = [min(c[i] for c in ob.bound_box) for i in range(3)]
hi = [max(c[i] for c in ob.bound_box) for i in range(3)]
print("TRIS", bk.tris(ob), "BOUNDS", [round(x) for x in lo], [round(x) for x in hi])
bk.studio()
V = {
    "hero": ((330, 250, 130), (0, 0, 62), 50, None),
    "side": ((0, 800, 70), (0, 0, 70), 50, 260),
    "front": ((800, 0, 70), (0, 0, 70), 50, 250),
    "top": ((0, 0.1, 900), (0, 0, 0), 50, 270),
    "rear": ((-330, 260, 150), (0, 0, 62), 50, None),
    "head": ((230, 75, 62), (80, 0, 42), 75, None),
    "player": ((420, -120, 165), (0, 0, 70), 35, None),
    "leg": ((190, 210, 60), (60, 45, 35), 70, None),
}
ps = []
for v in views:
    bk.camera(*V[v][:2], lens=V[v][2], ortho=V[v][3])
    p = os.path.join(out, f"clay_{v}.png")
    bk.shot(p)
    ps.append(p)
bk.sheet(ps, os.path.join(out, "clay_sheet.png"), 2)
