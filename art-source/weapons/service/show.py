"""Close inspection plus a mounted view from each side of the camera."""

from pathlib import Path
import sys, json, bpy
from mathutils import Vector as V

here = Path(__file__).resolve().parent
src = here.parents[1]
sys.path[:0] = [str(here), str(src / "lib"), str(src / "soldiers")]
import blkit as bk, fit, rigkit

slug, folder, *flags = sys.argv[sys.argv.index("--") + 1 :]
out = Path(folder)
spec = json.loads((out / slug / (slug.capitalize() + ".json")).read_text())
bpy.ops.wm.open_mainfile(filepath=str(out / (slug + ".blend")))
scene = bpy.context.scene
arm = bpy.data.objects["Armature"]
quick = "quick" in flags
bk.studio(
    (920, 524) if quick else (1856, 1044),
    samples=5 if quick else 18,
    floor=False,
    bg=(0.155, 0.187, 0.224),
    strength=0.57,
    sun=1.27,
)
scene.cycles.max_bounces = 4
scene.render.use_persistent_data = True
lights = []
for pos, energy, size, height, col in [
    ((19, 54, 67), 59500, 86, 24, (1, 0.857, 0.69)),
    ((-41, -68, 34), 51800, 73, 36, (0.69, 0.85, 1)),
    ((65, 6, -45), 25400, 46, 19, (1, 0.75, 0.53)),
    ((-54, 40, -24), 13500, 59, 18, (0.79, 0.87, 1)),
]:
    data = bpy.data.lights.new("Softbox", "AREA")
    data.shape = "RECTANGLE"
    data.energy = energy
    data.size = size
    data.size_y = height
    data.color = col
    o = bpy.data.objects.new("Light", data)
    scene.collection.objects.link(o)
    o.location = pos
    o.rotation_euler = (V((12, 0, 1)) - o.location).to_track_quat("-Z", "Y").to_euler()
    lights.append(o)
center = (V(spec["ue_bounds_cm"]["min"]) + V(spec["ue_bounds_cm"]["max"])) / 2
length = spec["ue_bounds_cm"]["size"][0]
fill = bpy.data.materials[spec["ammo"]["material"]].node_tree.nodes["Fill"].outputs[0]
loaded = round(spec["magazine"] * 0.72)
fill.default_value = loaded / spec["magazine"]


def render(label, loc, at, lens=53, ortho=None):
    if not flags or set(flags) == {"quick"} or label in flags:
        bk.camera(loc, at, lens=lens, ortho=ortho)
        bk.shot(out / (label + ".png"))


render("side", center + V((0, 160, 1)), center, ortho=length * 1.105)
render("hero", center + V((89, 135, 45)), center, lens=51 if slug == "patience" else 60)
detail = V((-12, 0, 6)) if slug == "patience" else V((-13, 0, 3))
render("detail", detail + V((11, 48, 9)), detail, lens=54)
if "story_switch" in spec:
    mark = spec["story_switch"]
    control = (
        bpy.data.materials[mark["material"]]
        .node_tree.nodes[mark["parameter"]]
        .outputs[0]
    )
    assert control.default_value == 7
    control.default_value = 8
    render("eighth", detail + V((11, 48, 9)), detail, lens=54)
    control.default_value = 7
rigkit.play(arm, bpy.data.actions["Reload"])
scene.frame_set(round(spec["animation"]["events_seconds"]["Reload"]["exchange"] * 30))
fill.default_value = 0
render(
    "change", center + V((-37, 164, 37)), center + V((0, 0, -13)), ortho=length * 1.22
)
scene.frame_set(0)
fill.default_value = loaded / spec["magazine"]
soldier, parts = fit.load_spare()
pose, gun, _, _ = fit.solve(spec)
fit.apply(soldier, pose)
arm.matrix_world = gun
bpy.context.view_layer.update()
for o in lights:
    o.matrix_world = gun @ o.matrix_world
render("held", gun @ V((91, 139, 32)), gun @ V((6, 0, -6)), lens=36)
render("player", gun @ V((-145, -27, 34)), gun @ V((105, 6, 12)), lens=38)
# Weapon-relative inspection of the first-person end of the animation.
for o in parts[1:]:
    o.hide_render = True
render("hands", gun @ V((-39, 14, 22)), gun @ V((41, 3, 7)), lens=25)
if "pump_travel_cm" in spec:
    for o in parts[1:]:
        o.hide_render = False
    rigkit.play(arm, bpy.data.actions["Fire"])
    scene.frame_set(round(spec["animation"]["events_seconds"]["Fire"]["open"] * 30))
    bolt = arm.pose.bones["bolt"]
    dx = (bolt.matrix @ bolt.bone.matrix_local.inverted()).translation.x
    assert abs(dx + spec["pump_travel_cm"]) < 0.03
    fit.apply(soldier, fit.solve(spec, dx)[0])
    fill.default_value = (loaded - 1) / spec["magazine"]
    render("pump", gun @ V((91, 139, 32)), gun @ V((6, 0, -6)), lens=36)
