"""Player eye height and neutral front view of the two independent studies."""

from pathlib import Path
import sys
import bpy
from mathutils import Vector as V

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parents[1] / "lib"))
import blkit as bk

out = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
full = "quick" not in sys.argv
bpy.ops.wm.open_mainfile(
    filepath=str((out if (out / "Silk03.blend").exists() else here) / "Silk03.blend")
)
scene = bpy.context.scene
scene.frame_set(0)
bk.studio(
    (1700, 1050) if full else (1000, 620),
    48 if full else 9,
    (0.38, 0.33, 0.32),
    floor=False,
    sun=0,
    strength=0.34,
)
nd = scene.world.node_tree
nodes = nd.nodes


def node(name):
    return nodes.new("ShaderNode" + name)


ray = node("LightPath")
mix = node("MixShader")
bg = node("Background")
coord = node("TexCoord")
sep = node("SeparateXYZ")
ramp = node("ValToRGB")
ramp.color_ramp.elements[0].color = (0.046, 0.044, 0.065, 1)
ramp.color_ramp.elements[1].color = (0.42, 0.352, 0.29, 1)
ramp.color_ramp.elements[1].position = 0.96
link = nd.links.new
link(coord.outputs["Normal"], sep.inputs[0])
reverse = node("Math")
reverse.operation = "MULTIPLY_ADD"
reverse.inputs[1].default_value = 1.07
reverse.inputs[2].default_value = 0.55
link(sep.outputs[2], reverse.inputs[0])
link(reverse.outputs[0], ramp.inputs[0])
link(ramp.outputs[0], bg.inputs[0])
link(ray.outputs["Is Camera Ray"], mix.inputs[0])
link(nodes["Background"].outputs[0], mix.inputs[1])
link(bg.outputs[0], mix.inputs[2])
link(mix.outputs[0], nodes["World Output"].inputs[0])
for pos, target, power, w, h, color in [
    ((320, -255, 736), (5, 30, 412), 2150000, 280, 260, (1, 0.86, 0.68)),
    ((290, 512, 570), (80, 465, 349), 1450000, 210, 320, (1, 0.92, 0.78)),
    ((-235, 172, 634), (0, 147, 400), 5400000, 470, 119, (1, 0.68, 0.38)),
    ((225, -321, 198), (0, 0, 391), 800000, 185, 159, (0.55, 0.78, 1)),
    ((180, 97, 336), (0, 0, 409), 91000, 17, 88, (1, 0.85, 0.67)),
    ((85, 0, 363), (98, 0, 382), 16000, 12, 16, (1, 0.42, 0.018)),
]:
    data = bpy.data.lights.new("Box", "AREA")
    data.shape = "RECTANGLE"
    data.energy = power
    data.size = w
    data.size_y = h
    data.color = color
    obj = bpy.data.objects.new("Box", data)
    scene.collection.objects.link(obj)
    obj.location = pos
    obj.rotation_euler = (V(target) - V(pos)).to_track_quat("-Z", "Y").to_euler()
if "movie" in sys.argv:
    scene.render.resolution_x, scene.render.resolution_y = 896, 560
    scene.cycles.samples = 6
    scene.render.use_persistent_data = False
    scene.render.filepath = str(out / "reel" / "frame")
    scene.frame_start = 0
    scene.frame_end = 59
    bk.camera((512, -53, 257), (43, 9, 425), 43)
    bpy.ops.render.render(animation=True)
    scene.render.filepath = str(out / "wide" / "frame")
    bk.camera((1110, 222, 308), (19, 262, 340), 36)
    bpy.ops.render.render(animation=True)
for name, pos, focus, lens in (
    []
    if "movie" in sys.argv
    else [
        ("player", (363, -143, 170), (44, 6, 430), 40),
        ("both", (1064, 217, 310), (19, 262, 356), 36),
        ("face", (470, 43, 365), (30, 0, 423), 44),
        ("tooth", (507, 378, 205), (83, 496, 344), 42),
        ("blink", (495, 17, 389), (32, 0, 425), 43),
    ]
):
    if full and name in ("face", "blink", "tooth"):
        continue
    if name == "blink":
        scene.frame_set(30)
    bk.camera(pos, focus, lens=lens)
    bk.shot(str(out / (name + ".png")))
