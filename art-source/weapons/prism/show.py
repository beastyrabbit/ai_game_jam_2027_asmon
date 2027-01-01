"""Reimport each FBX. Render the interface rifle, the lens and its 4x preview in Cycles."""

import sys, json
from pathlib import Path
import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parents[1] / "lib")]
import blkit as bk
from model import ORIGIN, WORLD, AIM, X, Z

args = sys.argv[sys.argv.index("--") + 1 :]
root, out = map(lambda a: Path(a).resolve(), args[:2])
quick = "quick" in args
out.mkdir(exist_ok=True, parents=True)
bpy.ops.wm.open_mainfile(
    filepath=str((root if (root / "MarksmanPrism.blend").exists() else HERE) / "MarksmanPrism.blend")
)
scene = bpy.context.scene
for ob in list(scene.objects):
    bpy.data.objects.remove(ob, do_unlink=True)
props = []
record = json.loads((root / "Prism.json").read_text())
for name in [WORLD, AIM]:
    bpy.ops.import_scene.fbx(filepath=str(root / (name + ".fbx")))
    (o,) = bpy.context.selected_objects
    for i, k in enumerate(record["variants"][name]["materials"]):
        o.data.materials[i] = bpy.data.materials[k]
    props.append(o)
with bpy.data.libraries.load(str(HERE.parent / "arsenal.blend")) as (src, dst):
    dst.objects = [k for k in src.objects if k.startswith("W01_") or k == "Ammo_W01"]
gun = dst.objects
assert len(gun) == 5
for ob in gun:
    print(ob.name, tuple(ob.location), flush=True)
    scene.collection.objects.link(ob)
    ob.location = -Vector(record["socket_local_cm"])
    ob.hide_render = ob.hide_viewport = False
hull = next(o for o in gun if "Hull" in o.name)
from mathutils.bvhtree import BVHTree

bpy.context.view_layer.update()
housing = BVHTree.FromObject(hull, bpy.context.evaluated_depsgraph_get())
for dx in [-4, 0, 4]:
    for y in [-1.6, 0, 1.6]:
        pos, normal, _, _ = housing.ray_cast(Vector((record["socket_local_cm"][0] + dx, y, 20)), -Z)
        assert pos is not None and abs(pos.z + hull.location.z) < 0.001 and normal.z > 0.999
print("PASS nine mount contacts", flush=True)
size = (940, 594) if quick else (1680, 1050)
bk.studio(size, 10 if quick else 36, (0.38, 0.42, 0.52), floor=False, sun=0, strength=0.55)
scene.cycles.max_bounces = 10
scene.cycles.transmission_bounces = 8
scene.cycles.sample_clamp_indirect = 4
scene.render.image_settings.color_mode = "RGB"
world = scene.world.node_tree
cam = world.nodes.new("ShaderNodeLightPath")
mix = world.nodes.new("ShaderNodeMixShader")
bg = world.nodes.new("ShaderNodeBackground")
bg.inputs[0].default_value = (0.084, 0.093, 0.106, 1)
world.links.new(cam.outputs["Is Camera Ray"], mix.inputs[0])
world.links.new(world.nodes["Background"].outputs[0], mix.inputs[1])
world.links.new(bg.outputs[0], mix.inputs[2])
world.links.new(mix.outputs[0], world.nodes["World Output"].inputs[0])
lamps = []
for pos, power, w, h, col in [
    ((18, -32, 45), 28000, 38, 19, (1, 0.88, 0.72)),
    ((-23, 26, 22), 21300, 28, 8, (0.68, 0.81, 1)),
    ((17, 27, 6), 12600, 26, 12, (1, 0.87, 0.61)),
    ((-24, -17, 9), 9200, 7, 30, (0.72, 0.81, 1)),
    ((33, -6, -2), 4100, 3, 19, (0.8, 0.93, 1)),
]:
    data = bpy.data.lights.new("Softbox", "AREA")
    data.shape = "RECTANGLE"
    data.energy = power
    data.size = w
    data.size_y = h
    data.color = col
    lamp = bpy.data.objects.new("Softbox", data)
    scene.collection.objects.link(lamp)
    lamp.location = ORIGIN + Vector(pos)
    lamp.rotation_euler = (ORIGIN - lamp.location).to_track_quat("-Z", "Y").to_euler()
    lamps.append(lamp)


def shot(name):
    if len(args) > 3 and name not in args[3:]:
        return
    bk.shot(str(out / (name + ".png")))


props[1].hide_render = True
for name, target, eye, lens in [
    ("front", (0, 0, 3.54), (29, -37, 17), 79),
    ("back", (0, 0, 3.6), (-31, 30, 15), 75),
    ("mounted", (3.8, 0, -13.7), (27, -132, 16), 49),
]:
    bk.camera(eye, target, lens=lens)
    shot(name)


# Behind the glass a separate, live-camera surface displays the 4x render.
def display(name, source, position, strength, zoom=False):
    if zoom:
        mat = bpy.data.materials["M_PrismField"]
    else:
        me = bpy.data.meshes.new(name)
        me.from_pydata(
            [(position, y, ORIGIN.z + z) for y, z in [(-50, -50), (-50, 50), (50, 50), (50, -50)]],
            [],
            [(0, 1, 2, 3)],
        )
        o = bpy.data.objects.new(name, me)
        scene.collection.objects.link(o)
        o.visible_diffuse = o.visible_glossy = o.visible_shadow = False
        mat = bpy.data.materials.new(name)
        mat.use_nodes = True
        me.materials.append(mat)
    nd = mat.node_tree
    link = nd.links.new
    uv = nd.nodes.new("ShaderNodeTexCoord")
    tex = nd.nodes.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.load(str(source))
    link(uv.outputs["Window"], tex.inputs[0])
    emission = nd.nodes.new("ShaderNodeEmission")
    link(tex.outputs[0], emission.inputs[0])
    emission.inputs[1].default_value = strength
    link(emission.outputs[0], nd.nodes["Material Output"].inputs[0])
    if zoom:
        # Falloff at the edge of the glass, in screen coordinates.
        aspect = nd.nodes.new("ShaderNodeVectorMath")
        aspect.operation = "MULTIPLY_ADD"
        aspect.inputs[1].default_value = (1, 9 / 16, 0)
        aspect.inputs[2].default_value = (-0.5, -9 / 32, 0)
        link(uv.outputs["Window"], aspect.inputs[0])
        radius = nd.nodes.new("ShaderNodeVectorMath")
        radius.operation = "LENGTH"
        link(aspect.outputs[0], radius.inputs[0])
        falloff = nd.nodes.new("ShaderNodeValToRGB")
        falloff.color_ramp.interpolation = "EASE"
        a, b = falloff.color_ramp.elements
        a.position = 0.10
        a.color = (1, 0.99, 0.97, 1)
        b.position = 0.179
        b.color = (0.125, 0.23, 0.32, 1)
        link(radius.outputs["Value"], falloff.inputs[0])
        shade = nd.nodes.new("ShaderNodeMixRGB")
        shade.blend_type = "MULTIPLY"
        shade.inputs[0].default_value = 1
        link(tex.outputs[0], shade.inputs[1])
        link(falloff.outputs[0], shade.inputs[2])
        link(shade.outputs[0], emission.inputs[0])


if len(args) <= 3 or "aim" in args[3:]:
    props[0].hide_render = True
    props[1].hide_render = False
    scene.render.resolution_x, scene.render.resolution_y = (960, 540) if quick else (1920, 1080)
    bk.camera(ORIGIN - X * 19, ORIGIN, lens=39)
    scene.camera.data.clip_start = 0.06
    for light in lamps:
        light.data.energy *= 0.36
    for ob in gun:
        ob.hide_render = False
    display("Peripheral view", out / "court-1.exr", 28, 0.35)
    display("Magnified view", out / "court-4.exr", -6.75, 1.3, True)
    # The render target supplies the field of view. Keep the coating, with no second magnification.
    bs = bpy.data.materials["M_PrismLens"].node_tree.nodes["Principled BSDF"]
    bs.inputs["IOR"].default_value = 1.004
    bs.inputs["Coat Weight"].default_value = 0.39
    bs.inputs["Transmission Weight"].default_value = 1
    bs.inputs["Base Color"].default_value = (0.96, 0.98, 1, 1)
    bs.inputs["Thin Film Thickness"].default_value = 0
    for link in list(bs.inputs["Roughness"].links):
        bs.id_data.links.remove(link)
    bs.inputs["Roughness"].default_value = 0.023
    shot("aim")
