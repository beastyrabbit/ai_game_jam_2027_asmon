"""Show the entrance view inside the original environment, without saving changes."""

from pathlib import Path
import bpy, sys, json
from mathutils import Matrix as M, Vector as V

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here))
import chamber

out = Path(sys.argv[sys.argv.index("--") + 1])
scene = bpy.context.scene
quick = "quick" in sys.argv
with bpy.data.libraries.load(str(out / "Mater.blend"), link=False) as (source, dest):
    dest.objects = ["Armature", "SK_Mater_LOD0"]
    if "film" in sys.argv:
        dest.actions = ["Drop"]
arm, ob = dest.objects
for o in dest.objects:
    scene.collection.objects.link(o)
location = json.loads((here / "roots.json").read_text())
G = chamber.matrix(location["offset"], location["height"], location["pitch"])
center = V((-22, -18, -26))
arm.matrix_world = M.Translation(center) @ M.Diagonal((-0.01, -0.01, 0.01, 1)) @ G
scene.frame_set(0)
scene.render.engine = "CYCLES"
scene.cycles.samples = 6 if quick else 32
scene.cycles.max_bounces = 3
scene.cycles.transparent_max_bounces = 12
scene.cycles.use_denoising = True
scene.render.resolution_percentage = 100
scene.render.resolution_x = 1120 if quick else 2080
scene.render.resolution_y = 630 if quick else 1170
scene.render.image_settings.file_format = "PNG"
scene.render.film_transparent = False
pr = bpy.context.preferences.addons["cycles"].preferences
pr.compute_device_type = "METAL"
pr.get_devices()
for d in pr.devices:
    d.use = d.type == "METAL"
scene.cycles.device = "GPU"
for pos, target, power, size, color in [
    ((-14, 4, 12), (-7, 0, 12), 1060, 6, (1, 0.89, 0.73)),
    ((-4, -6, 16), (-5, 0, 13), 1440, 6, (0.51, 0.74, 1)),
    ((-6, 1, 7), (-8, 0, 11), 580, 4, (0.66, 0.82, 1)),
]:
    data = bpy.data.lights.new("Softbox", "AREA")
    data.energy = power
    data.size = size
    data.color = color
    obj = bpy.data.objects.new("Softbox", data)
    scene.collection.objects.link(obj)
    obj.location = center + V(pos)
    obj.rotation_euler = (V(target) - V(pos)).to_track_quat("-Z", "Y").to_euler()
cam = scene.camera
cam.data.type = "PERSP"
cam.data.clip_start = 0.035
cam.data.clip_end = 160
if "film" in sys.argv:
    # The Blender scene still contains the original rocks. Swap in the new
    # export without touching the source file or replacing the world materials.
    before = set(scene.objects)
    bpy.ops.import_scene.fbx(
        filepath=str(out.parent / "rocks" / "SM_Brut_Deckungsfels.fbx")
    )
    imported = set(scene.objects) - before
    src = next(o for o in imported if o.name == "SM_Brut_Deckungsfels_LOD0")
    geom = src.data.copy()
    geom.transform(src.matrix_world)
    for i, mat in enumerate(geom.materials):
        geom.materials[i] = bpy.data.materials[mat.name.split(".")[0]]
    covers = [o for o in before if o.name.split(".")[0] == "Deckungsfels"]
    assert len(covers) == 3
    for o in covers:
        o.data = geom
    for o in imported:
        bpy.data.objects.remove(o, do_unlink=True)
    bpy.context.view_layer.update()
    assert abs(covers[0].dimensions.z - 3.9137) < 0.01
    action = dest.actions[0]
    anim = arm.animation_data_create()
    anim.action = action
    anim.action_slot = action.slots[0]
    scene.render.resolution_x = 960
    scene.render.resolution_y = 540
    scene.cycles.samples = 5
    scene.render.use_persistent_data = True
    meta = json.loads((out / "Mater.json").read_text())
    drop = meta["drop"]
    assert drop["event"] == "h8_brood_release"
    cam.location = center + V((-18.6, 0, 1.7))
    parts = [
        o
        for o in scene.objects
        if not o.hide_render and o.name.split(".")[0] == "Ringbruch"
    ]
    assert len(parts) == 4
    initial = {o: o.matrix_world.copy() for o in parts}
    (out / "drop").mkdir(exist_ok=True)
    for i in [0, 36, 60, 72] if quick else range(0, 73, 2):
        where = out / "drop" / f"{i // 2:04d}.png"
        scene.frame_set(i)
        # Preview only. The game owns these four nonblocking fragments.
        dt = max(0, (i - drop["release_frame"]) / 30)
        for part in parts:
            base = initial[part]
            pivot = base @ (sum((V(v) for v in part.bound_box), V()) / 8)
            radial = pivot - center
            radial.z = 0
            radial.normalize()
            tangent = V((-radial.y, radial.x, 0))
            v = radial * 4.4 + V((0, 5 if radial.y > 0 else -5, -1.7))
            offset = v * dt + V((0, 0, -4.905 * dt * dt))
            part.matrix_world = (
                M.Translation(pivot + offset)
                @ M.Rotation(1.9 * dt, 4, tangent)
                @ M.Translation(-pivot)
                @ base
            )
            part.hide_render = dt > 1.08
        mat = M(drop["room_matrices"][i])
        arm.matrix_world = (
            M.Translation(center) @ M.Diagonal((-0.01, -0.01, 0.01, 1)) @ mat
        )
        u = min(1, max(0, (i - 12) / 46))
        tilt = u * u
        cam.rotation_euler = (
            (V((-6.3, 0, 11.8 - 8.6 * tilt)) + center - cam.location)
            .to_track_quat("-Z", "Y")
            .to_euler()
        )
        cam.data.lens = 19 - 1.6 * tilt
        scene.render.filepath = str(where)
        bpy.ops.render.render(write_still=True)
    sys.exit(0)

variants = {"": list(ob.data.materials)}
if "budget" in sys.argv:
    import budget

    variants = budget.build(out, ob)
    scene.cycles.samples = 8 if quick else 18
    scene.render.resolution_x = 1120 if quick else 1600
    scene.render.resolution_y = 630 if quick else 900
    scene.render.use_persistent_data = True

for name, pos, focus, lens in [
    ("entrance", (-18.6, 0, 1.7), (-6.3, 0, 11.8), 20),
    ("cave", (-5, 15, 1.7), (-1, 0, 11.2), 16),
]:
    cam.location = center + V(pos)
    cam.rotation_euler = (V(focus) - V(pos)).to_track_quat("-Z", "Y").to_euler()
    cam.data.lens = lens
    if "budget" in sys.argv and quick and name == "entrance":
        continue
    for variant, materials in variants.items():
        for i, mat in enumerate(materials):
            ob.data.materials[i] = mat
        scene.render.filepath = str(out / (name + variant + ".png"))
        bpy.ops.render.render(write_still=True)
