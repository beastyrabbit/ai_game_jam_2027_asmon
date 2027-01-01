"""Grey basic shape from several angles. blender -b --factory-startup -P preview_shape.py -- OUTDIR grey|color"""

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "..", "lib"), HERE]
import blkit as bk
import hardkit
import sidearms

out, look = sys.argv[sys.argv.index("--") + 1 :][:2]
os.makedirs(out, exist_ok=True)
for name, fn, c, size in (("gewehr", sidearms.rifle, (15, 0, -3), 101), ("pistole", sidearms.pistol, (6, 0, -1.4), 52)):
    bk.reset()
    parts = fn(hardkit.materials(look == "grey"))
    print("TRIS", name, {o.name: bk.tris(o) for o in parts})
    bk.studio(res=(1100, 620), samples=12, floor=False, bg=(0.75, 0.75, 0.75), strength=0.8)
    d = size * 2.2
    ps = []
    for v, loc, o in (
        ("links", (c[0], d, c[2]), 1),
        ("rechts", (c[0], -d, c[2]), 1),
        ("vorn", (c[0] + d * 0.75, d * 0.62, c[2] + d * 0.32), 0),
        ("hinten", (c[0] - d * 0.75, -d * 0.62, c[2] + d * 0.36), 0),
    ):
        bk.camera(loc, c, lens=78 if not o else 50, ortho=size if o else None)
        p = os.path.join(out, f"{name}_{v}.png")
        bk.shot(p)
        ps.append(p)
    # reload parts pulled apart
    for o in parts:
        k = o.name.split("_")[1]
        o.location = {
            "Magazine": (-0.03 * size, 0, -0.13 * size),
            "Bolt": (-0.07 * size, 0, 0),
            "Slide": (-0.13 * size, 0, 0),
        }.get(k, (0, 0, 0))
    bk.camera((c[0], -d, c[2] - 0.101 * size), (c[0], 0, c[2] - 0.101 * size), ortho=size)
    p = os.path.join(out, f"{name}_nachladen.png")
    bk.shot(p)
    ps.append(p)
    bk.camera((c[0], 0.01, d), (c[0], 0, c[2]), ortho=size)
    p = os.path.join(out, f"{name}_oben.png")
    bk.shot(p)
    ps.append(p)
    bk.sheet(ps, os.path.join(out, f"{name}_{look}.png"), 2)
