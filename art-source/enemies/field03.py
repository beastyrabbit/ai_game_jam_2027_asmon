"""Forest light, matching cameras. No postprocessing except Blender's AgX and denoising."""

from pathlib import Path
import sys, bpy, numpy as np
from mathutils import Vector

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent / "lib"))
import blkit as bk, rigkit

args = sys.argv[sys.argv.index("--") + 1 :]
root = Path(args[0]).resolve()
old = "old" in args
test = "test" in args
small = "2048" in args
day = "day" in args
layered = "04" in args
model = "Runner04" if layered else "Runner03"
src = here / "Runner02.blend" if old else root / (model + ".blend")
bpy.ops.wm.open_mainfile(filepath=str(src))
sc = bpy.context.scene
arm = bpy.data.objects["Armature"]
obj = bpy.data.objects["SK_Runner02" if old else "SK_" + model]
seed = next((int(s[4:]) for s in args if s.startswith("seed")), None)
if seed is not None:
    sys.path.insert(0, str(here))
    from growth04 import dress

    dress(obj, seed)
for image in bpy.data.images:
    if image.source == "FILE" and not image.packed_file:
        if not old:
            image.filepath = str(
                (
                    root / "2048"
                    if small and image.name.startswith("Runner_Plate_")
                    else root
                )
                / image.name
            )
        assert Path(bpy.path.abspath(image.filepath)).exists(), image.filepath
width = 820 if test else 1536
bk.studio(
    (width, int(width * 0.6667)),
    4 if test else 16,
    (0.052, 0.05, 0.025),
    True,
    sun=0,
    strength=0.35,
)
sc.cycles.device = "CPU"
sc.cycles.max_bounces = 7
sc.cycles.transmission_bounces = 6
sc.cycles.sample_clamp_indirect = 3.0
sc.cycles.use_adaptive_sampling = True
sc.cycles.adaptive_threshold = 0.033
sc.render.use_persistent_data = True
world = sc.world.node_tree
env = world.nodes.new("ShaderNodeTexEnvironment")
env.image = bpy.data.images.load(
    str(Path(bpy.utils.system_resource("DATAFILES")) / "studiolights/world/forest.exr")
)
world.links.new(env.outputs[0], world.nodes["Background"].inputs[0])
sc.view_settings.exposure = 0.0
for direction, energy, tint, size in [
    ((265, 88, 340), 1310000, (1, 0.857, 0.665), 179),
    ((-250, -44, 294), 1580000, (0.72, 0.87, 1), 145),
    ((230, 260, 94), 405000, (0.87, 0.94, 1), 77),
    ((159, -251, 114), 435000, (0.68, 0.78, 1), 170),
]:
    light = bpy.data.lights.new("Clearing", "AREA")
    light.energy = energy
    light.size = size
    light.color = tint
    ob = bpy.data.objects.new(light.name, light)
    sc.collection.objects.link(ob)
    ob.location = direction
    ob.rotation_euler = (
        (Vector((0, 0, 66)) - Vector(direction)).to_track_quat("-Z", "Y").to_euler()
    )
if day:
    for ob in sc.objects:
        if ob.type == "LIGHT":
            ob.hide_render = True
    world.nodes["Background"].inputs[1].default_value = 1.38
    sc.view_settings.exposure = 0.34
    # Match the field camera heading and the two suns in distance02.
    for az, el, rgb, power in [
        (156, 4, (1, 0.56, 0.19), 10),
        (163, 7, (1, 0.18, 0.26), 1.25),
    ]:
        a, e = np.radians([az - 36, el])
        d = Vector((-np.cos(a) * np.cos(e), np.sin(a) * np.cos(e), np.sin(e)))
        lamp = bpy.data.lights.new("Sun", "SUN")
        lamp.energy = power
        lamp.angle = 0.085
        lamp.color = rgb
        ob = bpy.data.objects.new(lamp.name, lamp)
        sc.collection.objects.link(ob)
        ob.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()
floor = bpy.data.objects["floor"]
tree = floor.data.materials[0].node_tree
nd = tree.nodes
link = tree.links.new
soil = nd["Principled BSDF"]
coord = nd.new("ShaderNodeTexCoord")


def noise(scale):
    tex = nd.new("ShaderNodeTexNoise")
    link(coord.outputs["Object"], tex.inputs[0])
    tex.inputs["Scale"].default_value = scale
    tex.inputs["Detail"].default_value = 6
    tex.inputs["Roughness"].default_value = 0.67
    return tex.outputs[0]


ramp = nd.new("ShaderNodeValToRGB")
ramp.color_ramp.elements[0].position = 0.28
ramp.color_ramp.elements[0].color = (0.006, 0.005, 0.003, 1)
ramp.color_ramp.elements[1].position = 0.7
ramp.color_ramp.elements[1].color = (0.077, 0.091, 0.032, 1)
ramp.color_ramp.elements.new(0.485).color = (0.037, 0.023, 0.014, 1)
link(noise(0.03), ramp.inputs[0])
link(ramp.outputs[0], soil.inputs["Base Color"])
soil.inputs["Roughness"].default_value = 0.84
soil.inputs["Specular IOR Level"].default_value = 0.13
bump = nd.new("ShaderNodeBump")
bump.inputs["Distance"].default_value = 1.3
link(noise(0.43), bump.inputs["Height"])
link(bump.outputs[0], soil.inputs["Normal"])
# Leaf litter, pebbles and thin forest grass, in the same positions for both versions.
rng = np.random.default_rng(998)
palette = [
    (0.014, 0.012, 0.007),
    (0.048, 0.038, 0.023),
    (0.083, 0.064, 0.03),
    (0.052, 0.073, 0.018),
    (0.153, 0.079, 0.019),
    (0.09, 0.132, 0.034),
]
verts = []
faces = []
slots = []
for j in range(6100):
    x, y = rng.uniform(-475, 475, 2)
    d = np.hypot(x, y)
    a = rng.random() * 6.28
    dx = np.array([np.sin(a), np.cos(a), 0])
    dy = np.array([dx[1], -dx[0], 0])
    z = np.array([0, 0, 1.0])
    basept = np.array([x, y, -0.15])
    if j < 1560:
        l = rng.uniform(0.14, 1.5) if d < 153 else rng.uniform(0.51, 4.2)
        i = len(verts)
        for k in range(5):
            phi = k * 1.257
            verts.append(
                basept
                + l
                * (
                    dx * np.cos(phi)
                    + dy * 0.67 * np.sin(phi)
                    + z * rng.uniform(-0.05, 0.2)
                )
            )
        verts.append(basept + l * (dx * 0.21 + z * 0.55))
        faces.extend([(i + k, i + (k + 1) % 5, i + 5) for k in range(5)])
        slots.extend([rng.integers(3)] * 5)
    elif j < 5700 and d > 177:
        for k in range(11):
            a = rng.random() * 6.28
            bend = np.sin(a) * dx + np.cos(a) * dy
            l = rng.uniform(6, 43) * max(1, d / 245)
            i = len(verts)
            start = basept + rng.uniform(-5, 5) * dx + rng.uniform(-5, 5) * dy
            mid = start + (bend * 0.31 + z * 0.58) * l
            verts.extend(
                [
                    start - dy * 0.48,
                    start + dy * 0.48,
                    mid + dy * 0.39,
                    mid - dy * 0.39,
                    start + (bend * 0.9 + z * rng.uniform(0.34, 1)) * l,
                ]
            )
            faces.extend([(i, i + 1, i + 2, i + 3), (i + 2, i + 4, i + 3)])
            slots.extend([rng.choice([3, 5])] * 2)
    else:
        i = len(verts)
        l = rng.uniform(0.66, 3.8)
        basept[2] = rng.uniform(0.03, 0.25)
        verts.extend(
            [
                basept - dx * l,
                basept + dy * l * 0.32,
                basept + dx * l + z * 0.84,
                basept - dy * l * 0.35,
                basept + z * 0.56,
            ]
        )
        faces.extend(
            [
                (i, i + 1, i + 4),
                (i + 1, i + 2, i + 4),
                (i + 2, i + 3, i + 4),
                (i + 3, i, i + 4),
            ]
        )
        slots.extend([rng.choice([1, 2, 3, 4])] * 4)
me = bpy.data.meshes.new("Duff")
me.from_pydata(verts, [], faces)
for tint in palette:
    m = bpy.data.materials.new("Duff")
    m.use_nodes = True
    m.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (*tint, 1)
    me.materials.append(m)
me.polygons.foreach_set("use_smooth", np.ones(len(slots), dtype=bool))
me.polygons.foreach_set("material_index", np.array(slots, "i"))
sc.collection.objects.link(bpy.data.objects.new("Duff", me))

# Dark furrowed alders and a bank of rushes beyond the focus plane.
bark = bpy.data.materials.new("Alder")
bark.use_nodes = True
bt = bark.node_tree
nodes = bt.nodes
pos = nodes.new("ShaderNodeTexCoord")
scale = nodes.new("ShaderNodeVectorMath")
scale.operation = "MULTIPLY"
scale.inputs[1].default_value = (0.24, 0.24, 0.018)
bt.links.new(pos.outputs["Object"], scale.inputs[0])
grooves = nodes.new("ShaderNodeTexNoise")
grooves.inputs["Scale"].default_value = 0.49
grooves.inputs["Detail"].default_value = 7
bt.links.new(scale.outputs[0], grooves.inputs[0])
ramp = nodes.new("ShaderNodeValToRGB")
ramp.color_ramp.elements[0].position = 0.25
ramp.color_ramp.elements[0].color = (0.001, 0.002, 0.001, 1)
ramp.color_ramp.elements[1].position = 0.73
ramp.color_ramp.elements[1].color = (0.072, 0.061, 0.034, 1)
bt.links.new(grooves.outputs[0], ramp.inputs[0])
bs = nodes["Principled BSDF"]
bt.links.new(ramp.outputs[0], bs.inputs[0])
bs.inputs["Roughness"].default_value = 0.89
bs.inputs["Emission Color"].default_value = (0.017, 0.024, 0.026, 1)
bs.inputs["Emission Strength"].default_value = 0.72
verts = []
faces = []
for j in range(276):
    angle = rng.uniform(-1.35, 2.4)
    radius = rng.uniform(490, 1980)
    x, y = -np.cos(angle) * radius, -np.sin(angle) * radius
    tilt = rng.standard_normal(2) * 0.095
    width = rng.uniform(19, 81)
    for k, h in enumerate([-3, 28, 119, 550, 1500]):
        i = len(verts)
        for l in range(20):
            phi = l * np.pi / 10
            direction = np.array([np.cos(phi), np.sin(phi)])
            point = (
                (x, y)
                + direction
                * width
                * (0.94 + 0.08 * np.sin(phi * 7 + j) + 0.71 * np.exp(-h / 34))
                + tilt * h
            )
            verts.append([*point, h])
            if k:
                faces.append(
                    (i + l - 20, i + (l + 1) % 20 - 20, i + (l + 1) % 20, i + l)
                )
me = bpy.data.meshes.new("Alders")
me.from_pydata(verts, [], faces)
me.materials.append(bark)
me.polygons.foreach_set("use_smooth", np.ones(len(faces), dtype=bool))
sc.collection.objects.link(bpy.data.objects.new("Alders", me))
views = {
    "full": ((0, 0, 65), (388, 371, 153), 45, "Idle", 0),
    "two": ((38, 8, 66), (175, 93, 26), 29, "Idle", 0),
    "head": ((94, 23, 45), (41, 28, 5), 23, "Idle", 0),
    "back": ((-42, 32, 126), (17, 42, 21), 28, "Idle", 0),
    "mouth": ((105, 2, 74), (75, 21, -12), 27, "ChargeWarn", 7),
    "amber": ((0, 0, 95), (60, 14, 55), 29, "Idle", 0),
    "clay": ((0, 0, 65), (388, 371, 153), 45, "Idle", 0),
    "wire": ((0, 0, 65), (388, 371, 153), 45, "Idle", 0),
}
for label, (target, offset, lens, key, frame) in views.items():
    if label not in args:
        continue
    if not test:
        sc.cycles.samples = {
            "clay": 6,
            "wire": 8,
            "amber": 10,
            "mouth": 10,
            "two": 12,
        }.get(label, 16)
    if not test and label not in ("full", "wire"):
        sc.cycles.samples = min(sc.cycles.samples, 12)
        sc.render.resolution_percentage = 91
    else:
        sc.render.resolution_percentage = 100
    if not test and label in ("back", "head", "amber", "two"):
        sc.cycles.samples = 24 if label == "back" else 16
        sc.render.resolution_percentage = 100
        sc.cycles.adaptive_threshold = 0.012
    rigkit.play(arm, bpy.data.actions[key])
    sc.frame_set(frame)
    if label in ["wire", "clay"] or "grey" in args:
        m = bpy.data.materials.new(label)
        m.use_nodes = True
        bs = m.node_tree.nodes["Principled BSDF"]
        bs.inputs["Base Color"].default_value = (0.33, 0.33, 0.33, 1)
        if label == "wire":
            wire = m.node_tree.nodes.new("ShaderNodeWireframe")
            wire.use_pixel_size = True
            wire.inputs[0].default_value = 0.78
            mix = m.node_tree.nodes.new("ShaderNodeMixRGB")
            mix.inputs[1].default_value = (0.25, 0.39, 0.39, 1)
            mix.inputs[2].default_value = (0.002, 0.002, 0.003, 1)
            m.node_tree.links.new(wire.outputs[0], mix.inputs[0])
            m.node_tree.links.new(mix.outputs[0], bs.inputs["Base Color"])
        for i in range(len(obj.data.materials)):
            obj.data.materials[i] = m
    cam = bk.camera(np.add(target, offset), target, lens)
    cam.data.dof.use_dof = label not in ("two", "back", "amber", "head")
    cam.data.dof.focus_distance = np.linalg.norm(offset) - dict(
        two=38, full=52, head=1.8, back=1.5
    ).get(label, 0)
    cam.data.dof.aperture_fstop = (
        1.26 if label in ("head", "back", "mouth", "amber") else 0.016
    )
    path = root / (
        ("test-" if test else "")
        + (f"seed{seed}-" if seed is not None else "")
        + ("grey-" if "grey" in args else "")
        + ("old-" if old else "")
        + ("day-" if day else "")
        + ("2048-" if small else "")
        + label
        + ".png"
    )
    bk.shot(path)
