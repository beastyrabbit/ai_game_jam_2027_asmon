"""A 40 m square of marsh with a distant tree line. Coordinates in cm."""

from collections import Counter

rng = Random(513)
rand = rng.uniform
for ob in scene.objects:
    if ob.type == "LIGHT" or ob in models:
        ob.hide_render = True
sun((0.62, 0.52, -0.65), 2.25, (1, 0.68, 0.5))
sun((0.34, -1, -0.38), 10, (1, 0.48, 0.16))
scene.world.color = (0.49, 0.43, 0.65)
sun((-0.5, 0.82, -0.26), 2.6, (0.62, 0.76, 1))
draft = "draft" in sys.argv
scene.render.resolution_x = 800 if draft else 1800
scene.render.resolution_y = 450 if draft else 1012
scene.cycles.samples = 2 if draft else 10
backdrop(17300)
scene.objects["Plane"].location.z = 0
bpy.data.materials["Water"].node_tree.nodes["Principled BSDF"].inputs[
    "Roughness"
].default_value = 0.087


def river(y):
    return 222 * sin((y + 1540) / 427) + 94 * sin(y / 234) + 76


def elevation(x, y):
    d = abs(x - river(y)) - 160 - 55 * cos(y / 183) - 36 * sin(x / 62 + y / 138)
    slope = min(1, max(0, d / 425))
    return (
        min(d * 0.22, 54)
        + slope * (54 + 46 * sin(x / 315 + y / 462) + 32 * cos(y / 168 - x / 271))
        + 10 * sin(x / 74 + y / 95)
        + 7 * cos(x / 58 - y / 52)
        + 3 * sin(y / 17 + x / 27)
    )


def terrain():
    n = 251
    v = [
        (x, y, elevation(x, y))
        for y in range(-2000, 2001, 16)
        for x in range(-2000, 2001, 16)
    ]
    faces = [(j, j + 1, j + n + 1, j + n) for j in range(len(v) - n) if (j + 1) % n]
    mesh = bpy.data.meshes.new("Marsh")
    mesh.from_pydata(v, [], faces)
    uv = mesh.uv_layers.new()
    for f in mesh.polygons:
        f.use_smooth = True
        for i in f.loop_indices:
            x, y, z = v[mesh.loops[i].vertex_index]
            uv.data[i].uv = (x / 780, y / 780)
    link("Marsh", mesh)
    m = soil()
    mesh.materials.append(m)
    tree = m.node_tree
    add = tree.nodes.new
    wire = tree.links.new
    xyz = add("ShaderNodeSeparateXYZ")
    wire(add("ShaderNodeNewGeometry").outputs["Position"], xyz.inputs[0])
    damp = add("ShaderNodeMapRange")
    for k, value in enumerate((0, 43, 0.12, 0.88), 1):
        damp.inputs[k].default_value = value
    wire(xyz.outputs[2], damp.inputs[0])
    wire(damp.outputs[0], tree.nodes["Principled BSDF"].inputs["Roughness"])
    tint = add("ShaderNodeMixRGB")
    tint.inputs[1].default_value = (0.24, 0.135, 0.14, 1)
    tint.inputs[2].default_value = (0.19, 0.33, 0.13, 1)
    wire(damp.outputs[0], tint.inputs[0])
    wire(
        tint.outputs[0],
        next(
            node for node in tree.nodes if node.type == "MIX_RGB" and node != tint
        ).inputs[2],
    )


terrain()
water = bpy.data.materials["Water"].node_tree.nodes["Principled BSDF"]
water.inputs["Metallic"].default_value = 0.56
water.inputs["Base Color"].default_value = (0.24, 0.18, 0.27, 1)
scene.objects["Sunset"].location.z = -1050
disk = next(
    o
    for o in scene.objects
    if o.type == "MESH" and o.active_material and o.active_material.name == "Ember"
)
disk.location = (-3850, 15800, 3240)
disk.scale = (1.49,) * 3
for ob in scene.objects:
    if ob.name.startswith("Ridge"):
        ob.location.z -= 320
sky_nodes = bpy.data.materials["Dusk"].node_tree.nodes
for n in sky_nodes:
    if n.type == "TEX_NOISE":
        n.inputs["Distortion"].default_value = 0.36
        n.inputs["Roughness"].default_value = 0.7
    if n.type == "VECT_MATH":
        n.inputs[1].default_value = (2.4, 1, 3.8)
    if n.type == "MATH":
        n.inputs[1].default_value = 0.275
    if n.type == "EMISSION":
        n.inputs[1].default_value = 0.78
disk.active_material.node_tree.nodes["Principled BSDF"].inputs[
    "Emission Strength"
].default_value = 2.65
moon = link("Moon", disk.data.copy())
moon.data.materials.clear()
moon.data.materials.append(surface("LittleSun", (0.94, 0.044, 0.095), light=2))
moon.location = (-1290, 16030, 3930)
moon.scale = (0.52,) * 3
moon.visible_shadow = False
# Distance haze separates the far bank from the foreground.
bpy.ops.mesh.primitive_cube_add(size=2, location=(0, 5600, 115))
volume = bpy.context.object
volume.scale = (15500, 7600, 540)
haze = surface("Mist", (0.35, 0.25, 0.36))
node = haze.node_tree.nodes.new("ShaderNodeVolumeScatter")
node.inputs["Density"].default_value = 0.000085
node.inputs["Color"].default_value = (0.72, 0.62, 0.9, 1)
output = haze.node_tree.nodes["Material Output"]
haze.node_tree.links.remove(output.inputs[0].links[0])
haze.node_tree.links.new(node.outputs[0], output.inputs["Volume"])
volume.data.materials.append(haze)

byname = {s["id"]: ob for s, ob in zip(specs, models)}
counts = Counter()
occupied = set()


def place(name, x, y, scale, lod=0, yaw=None, sink=0, stretch=1):
    z = elevation(x, y) if max(abs(x), abs(y)) <= 2000 else 0
    if isinstance(name, int):
        mesh = scene.objects[models[name].name[:-1] + str(lod)].data
    elif name in byname:
        mesh = (
            bpy.data.meshes["SM_" + name + "_preview" + str(lod)]
            if lod
            else byname[name].data
        )
    else:
        mesh = bpy.data.meshes["SM_P_" + name + "_LOD" + str(lod)]
    instance = link("MarshPlant", mesh)
    instance.location = (x, y, z - sink)
    instance.rotation_euler.z = rand(0, tau) if yaw is None else yaw
    instance.scale = (scale, scale, scale * stretch)
    if max(abs(x), abs(y)) <= 2000:
        counts[name] += 1
        occupied.add((int(x // 100), int(y // 100)))
    return instance


trees = [
    (-825, -372, 0, 1.23, 3.26),
    (-1570, 1350, "Hohlstamm", 0.80, -0.53),
    (1640, 830, "Hohlstamm_1600", 0.85, 0.85),
    (1360, -1100, "Windtreppe", 0.89, 2.77),
    (-1100, 782, "Windtreppe_700", 1.04, -1.67),
    (760, 1450, "Windtreppe_1200", 0.71, 2.15),
    (-1560, -1420, "Netzbogen", 0.95, 0.36),
    (-904, 1830, "Netzbogen_600", 0.81, 0.34),
    (1090, -82, "Netzbogen_600", 0.81, -0.45),
]
forest = [s["id"] for s in specs if s["number"] in (8, 2, 9)]
for j in range(108):
    y = 2540 + (j // 12) * 957 + rand(-315, 315)
    x = (j % 12 - 5.3) * (y + 2000) * 0.145 + rand(-233, 233)
    k = rng.choice(forest) if j % 19 else 0
    if j % 4 == 2:
        k = 0
    size = rand(0.41, 0.9)
    if str(k).startswith("Hohlstamm"):
        size *= 0.76
    if y > 5400:
        size *= 0.81
    if abs(x) < 1250 and y < 5200:
        size *= 0.57
    trees.append((x, y, k, size, rand(0, tau)))
for i, (x, y, k, size, yaw) in enumerate(trees):
    place(
        k,
        x,
        y,
        size,
        0 if i < 9 else 1 if y < 4200 else 2,
        yaw,
        sink=28,
        stretch=1 if i < 9 else 0.85 + 0.23 * sin(i * 51),
    )
place(1, -1240, -1080, 0.85, yaw=1.73, sink=27)
place(0, -310, 1340, 0.54, yaw=2.66, sink=24)
place(0, 563, 1920, 0.87, yaw=3.3, sink=25)
place(0, -744, -32, 0.75, yaw=2.85, sink=25)
place(0, 426, 957, 0.56, yaw=-0.48, sink=19)
place("Schleierbaum_Bruch", 1900, 1350, 0.72, yaw=2.6, sink=20)
# Separate random stream preserves the original bank and undergrowth.
distant_rng = Random(76)
for i in range(105):
    x = distant_rng.uniform(-6800, 6800)
    y = distant_rng.uniform(3100, 10900)
    size = distant_rng.uniform(0.46, 0.79)
    name = distant_rng.choice(
        ["Windtreppe", "Windtreppe_1200", "Netzbogen", "Windtreppe_700"]
    )
    if i % 5 == 1 and i > 10:
        name = 0
    place(
        name,
        x,
        y,
        size,
        2,
        distant_rng.uniform(0, tau),
        sink=7,
        stretch=distant_rng.uniform(0.69, 1.08),
    )
for i in range(50):
    if i < 4:
        x, y = [(780, -370), (1060, -215), (-645, 425), (720, 975)][i]
    else:
        px, py, *_ = trees[rng.randrange(9, len(trees))]
        x, y = px + rand(-546, 546), py + rand(-422, 422)
    place(
        3 + (i + 1) % 3,
        x,
        y,
        rand(0.71, 1.03),
        0 if i < 4 else 1 if y < 4300 else 2,
        yaw=0.23 if i == 0 else None,
        sink=10,
    )
for _ in range(12800):
    x, y = rand(-2000, 2000), rand(-2000, 2000)
    z = elevation(x, y)
    if z < -7:
        continue
    level = 0 if x * x + (y + 1580) ** 2 < 530**2 else 1 if y < 110 else 2
    patch = sin(x / 164 + y / 159) + cos(y / 77 - x / 225)
    lush = patch > -0.2
    k = rng.random()
    if k < 0.49:
        place(
            "Ried",
            x,
            y,
            rand(0.38, 1.14) if lush else rand(0.19, 0.62),
            level,
            sink=4,
            stretch=rand(0.72, 1.47),
        )
    elif k < 0.75:
        place("Moos", x, y, rand(0.44, 1.16), level, sink=7, stretch=0.44)
    elif k < 0.85:
        place("Stein", x, y, rand(0.13, 0.74), level, sink=5, stretch=rand(0.18, 0.48))
    elif k < 0.91:
        place(
            rng.choice(["Kriechwurzel", "UferRanke"]),
            x,
            y,
            rand(0.72, 1.8),
            level,
            sink=4,
        )
    elif k < 0.934:
        place("Funkenmoos", x, y, rand(0.86, 1.73), level, sink=3)
    elif k < 0.98:
        place("Ried", x, y, rand(0.42, 0.94), level, sink=5)
    elif k < 0.984 and patch > 1:
        place("Rosette", x, y, rand(0.48, 1.09), level, sink=3)
    else:
        place("Schieferbruch", x, y, rand(0.8, 2.1), level, sink=8)
for _ in range(22):
    x, y = rand(-1800, 1800), rand(-1360, 1800)
    if elevation(x, y) < 30:
        continue
    name = rng.choice(["Blasenbusch", "Rosette", "Tuerkisgabel", "Roehrenhorst"])
    for j in range(3):
        place(name, x + rand(-68, 68), y + rand(-68, 68), rand(0.44, 0.8), sink=7)
for i in range(440):
    if i < 235:
        x, y = rand(-4700, 4700), rand(2100, 5100)
    else:
        x, y = rng.choice((-1, 1)) * rand(2001, 3650), rand(40, 2350)
    name = rng.choice(
        [
            "Ried",
            "Moos",
            "Schuppenbusch",
            "Kriechwurzel",
            "Schlingenbusch",
            "Stelzknolle",
            "Ried",
            "Ried",
            "Roehrenhorst",
        ]
    )
    place(
        name,
        x,
        y,
        rand(0.34, 0.63) if name == "Stelzknolle" else rand(0.75, 1.78),
        2 if name in ("Ried", "Moos", "Kriechwurzel") else 0,
        sink=5,
    )
for name, x, y, scale, yaw in [
    ("Rosette", -8, -1374, 0.83, 0.26),
    ("Rosette", -66, -1304, 0.54, 1.63),
    ("Rosette", -147, -1336, 0.64, 1.1),
    ("Moos", 35, -1348, 0.76, 1.04),
    ("Schieferbruch", -87, -1350, 1.32, 0.27),
    ("Kriechwurzel", -79, -1407, 1.18, 0.21),
    ("Funkenmoos", -34, -1418, 1.66, 1.5),
    ("UferRanke", -40, -1390, 1.39, 0.38),
    ("Funkenmoos", 39, -1360, 1.47, 0.72),
]:
    place(name, x, y, scale, yaw=yaw, sink=4)
print("Marsh", counts, len(occupied), flush=True)


# Low parapet, with overlapping plates and a narrow edge catching the sun.
def parapet():
    metal = surface("Oxide", (0.11, 0.055, 0.046), 0.42)
    edge = surface("Lip", (0.29, 0.156, 0.068), 0.33)

    def plate(x, y, z, w, d, h, mat):
        m = bpy.data.meshes.new("Plate")
        m.from_pydata(
            [
                (a * w, b * d, c * h)
                for c in (-1, 1)
                for a, b in [(-1, -1), (1, -1), (1, 1), (-1, 1)]
            ],
            [],
            [(0, 3, 2, 1), (4, 5, 6, 7)]
            + [(j, (j + 1) % 4, (j + 1) % 4 + 4, j + 4) for j in range(4)],
        )
        m.materials.append(mat)
        o = link("Parapet", m)
        o.location = (x, y, z)
        bevel = o.modifiers.new("Edge", "BEVEL")
        bevel.width = 0.75
        bevel.segments = 2

    for i in range(-4, 5):
        x = 240 + i * 86
        plate(x, -1824, 1082, 42.9, 6, 32, metal)
        plate(x, -1824, 1114, 42.9, 7, 1.3, edge)
        plate(x - 42, -1824, 1082, 2.7, 8, 35, metal)
        for dx in (-35, 35):
            plate(x + dx, -1830, 1106, 1.2, 0.65, 1.2, edge)


if "roof" in sys.argv:
    exec((src / "roof.py").read_text())
for label, pos, target, lens in [
    ("Sumpf", (170, -1610, elevation(170, -1610) + 163), (155, 1300, 357), 21),
    ("Ufer", (185, -1620, 137), (-12, -1370, 32), 33),
    ("Sumpf-Dach", (250, -1990, 1213), (10, 3100, 510), 21),
]:
    if "roof" in sys.argv:
        break
    if label == "Sumpf-Dach":
        parapet()
    scene.view_settings.exposure = 0.68 if label == "Ufer" else 0
    cam = camera(pos, target, 1)
    cam.data.type = "PERSP"
    cam.data.lens = lens
    scene.render.filepath = str(docs / "bilder" / (label + ".png"))
    bpy.ops.render.render(write_still=True)
