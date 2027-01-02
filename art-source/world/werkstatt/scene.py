"""Build and photograph the separate workshop study in Blender."""

import json
import sys
from pathlib import Path

import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).parent))
import bench
import court
import finish
import votive
from forge import Smith, place

root, mode, *views = sys.argv[sys.argv.index("--") + 1 :]
root = Path(root)
out = root / "spiel"
high = root / "hoch"
photos = root / "bilder"
photos.mkdir(exist_ok=True)
maps = json.loads((out / "maps.json").read_text())
recipes = finish.recipes()


def build(lod, gray):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    for name, spec in recipes.items():
        finish.material(name, spec, out, gray)
    p = Smith(lod)
    for key in ("Wall", "Floor"):
        place(court.surface(high, key, lod), maps, recipes, lod < 0)
    court.frame(p, high)
    place(p.finish("Orisune"), maps, recipes, lod < 0)
    for name, make in [
        ("Bench", bench.rack),
        ("Vise", bench.vise),
        ("Service", bench.work),
        ("Shrine", votive.shrine),
    ]:
        p.r.seed(744 + len(name))
        make(p)
        if name == "Service":
            bench.cloth(p, high)
        place(p.finish(name), maps, recipes, lod < 0)
    p.lights[0].update(type="AREA", sizeMetres=[1.79, 0.154], direction=[0, 0, -1])
    for l in p.lights[1:]:
        l["type"] = "POINT"
    assert len(p.lights) == 17 and len({l["name"] for l in p.lights}) == 17
    return p.lights


def light(scene, lights):
    world = bpy.data.worlds.new("Grove")
    scene.world = world
    world.use_nodes = True
    tree = world.node_tree
    hdr = tree.nodes.new("ShaderNodeTexEnvironment")
    hdr.image = bpy.data.images.load(str(root / "scans" / "forest_grove_hdri.hdr"))
    bg = tree.nodes.get("Background")
    tree.links.new(hdr.outputs[0], bg.inputs[0])
    bg.inputs[1].default_value = 0.61
    for l in lights:
        area = l["name"] == "Task"
        data = bpy.data.lights.new(l["name"], "AREA" if area else "POINT")
        data.energy = l["watts"]
        data.color = l["colour"]
        if area:
            data.shape = "RECTANGLE"
            data.size, data.size_y = l["sizeMetres"]
        else:
            data.shadow_soft_size = l["radius"]
        obj = bpy.data.objects.new(l["name"], data)
        scene.collection.objects.link(obj)
        obj.location = l["location"]
    sun = bpy.data.lights.new("Sun", "SUN")
    sun.energy = 1.53
    sun.angle = 0.085
    sun.color = (1, 0.849, 0.655)
    obj = bpy.data.objects.new("Sun", sun)
    scene.collection.objects.link(obj)
    obj.rotation_euler = Vector((0.62, 0.861, -1.15)).to_track_quat("-Z", "Y").to_euler()


def render(lights):
    scene = bpy.context.scene
    # Control exposure retains the luminous surfaces and all daylight.
    light(scene, [] if mode == "Kontrolle" else lights)
    # Off-camera sides of the test bay and a broken gallery shade the work area.
    if mode != "Draht":
        mask = Smith(2)
        for x in (-3.15, 3.15):
            mask.box("Jade", (x, -0.29, 2.09), (0.31, 3.73, 4.21))
        mask.box("Jade", (0, 0.96, 4.23), (6.3, 1.32, 0.19))
        mask.box("Jade", (1.84, -1.03, 4.23), (3.1, 3.11, 0.19))
        for x in (-2.67, -1.61, -0.58):
            mask.box("Jade", (x, -0.84, 4.23), (0.3, 2.48, 0.21))
        shade = place(mask.finish("Gallery"), maps, recipes)
        shade.visible_camera = False
    scene.render.engine = "CYCLES"
    scene.render.film_transparent = True
    if mode == "Draht":
        for mat in bpy.data.materials:
            if not mat.node_tree:
                continue
            t = mat.node_tree
            wire = t.nodes.new("ShaderNodeWireframe")
            wire.use_pixel_size = True
            wire.inputs[0].default_value = 0.73
            mix = t.nodes.new("ShaderNodeMixRGB")
            mix.inputs[1].default_value = (0.42, 0.51, 0.57, 1)
            mix.inputs[2].default_value = (0.006, 0.012, 0.014, 1)
            t.links.new(wire.outputs[0], mix.inputs[0])
            t.links.new(mix.outputs[0], t.nodes.get("Principled BSDF").inputs[0])
    scene.cycles.samples = 6 if "test" in views else (12 if mode in ("Draht", "Grau") else 16)
    scene.cycles.max_bounces = 5
    scene.cycles.use_denoising = True
    scene.cycles.device = "CPU"
    scene.render.resolution_percentage = 100
    scene.render.resolution_x = 850 if "test" in views else 1800
    scene.render.resolution_y = scene.render.resolution_x * 9 // 16
    scene.render.image_settings.file_format = "PNG"
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"
    scene.view_settings.exposure = 0.5
    c = bpy.data.cameras.new("Watch")
    camera = bpy.data.objects.new("Watch", c)
    scene.collection.objects.link(camera)
    scene.camera = camera
    for view in views:
        if view == "test":
            continue
        pos, aim, lens = {
            "Schraeg": ((-2.67, -2.02, 1.66), (-0.665, 0.988, 1.519), 24),
            "Spitzen": ((-0.913, 0.524, 1.633), (-0.675, 1.14, 1.670), 30),
            "Auge": ((0.12, -4.42, 1.66), (0, 1.14, 1.51), 30.5),
            "Stock": ((-1.737, -0.182, 1.392), (-2.044, 0.196, 1.248), 29),
            "Tuch": ((-0.656, -0.148, 1.356), (-1.017, 0.327, 1.024), 38),
            "Putz": ((0.146, 0.972, 1.78), (0.175, 1.497, 1.764), 33),
            "Brief": ((0.82, 0.603, 1.97), (0.925, 1.1, 1.813), 40),
            "Brett": ((-1.51, 0.321, 1.763), (-1.55, 1.14, 1.80), 26),
            "Bank": ((-1.91, -1.186, 1.608), (-1.263, 0.658, 1.27), 26),
            "Altar": ((1.39, -0.962, 1.635), (1.621, 1.021, 1.635), 21.3),
            "Lager": ((-2.273, 0.011, 1.616), (-2.044, 0.385, 1.377), 25),
            "Kerzen": ((1.10, 0.436, 1.497), (1.35, 0.798, 1.253), 42),
            "Boden": ((0.34, -3.32, 0.454), (0.38, -3.12, 0), 33),
            "Wand": ((-0.164, 0.903, 2.297), (0.012, 1.345, 2.213), 24),
            "Ganz": ((3.38, -11.9, 6.47), (0, -0.68, 2.28), 27),
        }[view]
        if mode != "Draht":
            shade.visible_camera = view != "Ganz"
        camera.location = pos
        camera.rotation_euler = (Vector(aim) - Vector(pos)).to_track_quat("-Z", "Y").to_euler()
        c.lens = lens
        c.clip_start = 0.005
        scene.render.filepath = str(photos / (mode + "-" + view + ".png"))
        bpy.ops.render.render(write_still=True)


if mode == "export":
    from transfer import export

    for i in range(3):
        export(out, i, maps, recipes, build(i, True))
    sys.exit(0)
if mode == "hoch":
    lights = build(-1, True)
    print(
        "High triangles",
        sum(
            sum(len(f.vertices) - 2 for f in obj.data.polygons) for obj in bpy.context.scene.objects
        ),
        flush=True,
    )
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(high / "PostRelief.blend"), compress=True)
else:
    render(build(0, mode in ("Grau", "Draht")))
