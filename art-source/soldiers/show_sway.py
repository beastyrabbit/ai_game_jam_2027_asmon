"""Close views of the modular starter armour. Args: wardrobe.blend, output directory."""

import sys
from pathlib import Path
import bpy

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / "lib")]
import blkit as bk, portrait, sway

source, out = [Path(p).resolve() for p in sys.argv[sys.argv.index("--") + 1 :]]
out.mkdir(exist_ok=True, parents=True)
bpy.ops.wm.open_mainfile(filepath=str(source))
s = bpy.context.scene
arm = s.objects["Armature"]
assert arm.animation_data.action.name == sway.CLIP
arm["Pouches"] = 1
arm.update_tag()
bpy.context.view_layer.update()
assert not s.objects["Gear_Pouches"].hide_render
portrait.studio((864, 720), 10)
s.cycles.max_bounces = 3
s.render.use_persistent_data = True
bpy.data.materials["M_Health"].node_tree.nodes["Fill"].outputs[0].default_value = 0.67
for view, pos in [("rear", (-368, -248, 130)), ("side", (-213, -394, 116))]:
    bk.camera(pos, (-18, 0, 119), ortho=68)
    for i in [0, 3, 8]:
        s.frame_set(i)
        bk.shot(str(out / f"{view}-{i:02}.png"))
    if view == "side":
        for i in range(46):
            if i not in (0, 3, 8):
                s.frame_set(i)
                bk.shot(str(out / f"{view}-{i:02}.png"))
