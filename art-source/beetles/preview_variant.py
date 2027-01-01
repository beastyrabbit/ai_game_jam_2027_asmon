"""Fast multi-view check before committing to the family layout."""

import os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "..", "lib"), HERE]
import variants, blkit as bk

out, kind = sys.argv[sys.argv.index("--") + 1 :]
bk.reset()
B = variants.build(kind)
m = bk.clay_materials()
for color in [(0.063, 0.055, 0.046), (0.38, 0.275, 0.093), (0.23, 0.2, 0.17)]:
    mat = m[1].copy()
    mat.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (*color, 1)
    m.append(mat)
o = bk.to_object("body", B.pieces, m)
bk.studio((920, 640), samples=8)
for i, loc in enumerate([(345, 280, 185), (0, 490, 94), (-369, 290, 148)]):
    bk.camera(loc, (0, 0, 70), lens=39)
    bk.shot(os.path.join(out, kind + str(i) + ".png"))
