"""Local marsh study, in metres until instantiation. Called by scene.py."""

from math import exp, pi
from collections import Counter

exec((src / "shore/surfaces.py").read_text())
images.update({im.name: im for im in bpy.data.images})
draft = "draft" in sys.argv
over = "over" in sys.argv
quality = 0 if "low" in sys.argv else 1 if "medium" in sys.argv else 2
catalog = read(base / "plants.json")
trees = [
    ("Schirm", 6.7, 9, 0.64),
    ("Netzbogen", -8, 8, 0.74),
    ("HohlB", -13, 15, 0.63),
    ("SchirmB", -7, -3, 0.56),
    ("Schirm", -14, -10, 0.81),
    ("Windtreppe", -15, 1, 0.62),
    ("NetzbogenB", -6, -15, 0.61),
    ("SchirmB", 13, 1, 0.72),
    ("Schirm", 17, -12, 0.64),
    ("Hohl", 10, 16, 0.6),
    ("Schleierbaum", -17, -17, 0.57),
    ("WindtreppeB", 17, 12, 0.51),
    ("Schirm", -1.6, -14, 0.53),
    ("SchirmB", -15, 9, 0.43),
    ("Schirm", -9, 18, 0.4),
]


def path(y):
    return 2.2 - 3.1 * sin(y * 0.116)


def clear(x, y):
    # Lower bound on Euclidean distance using max lateral slope.
    return min(
        abs(x - path(y)) * 0.94 - 1.28,
        hypot(x - 3, y + 1) - 3.36,
        abs(x - (2.3 - 0.18 * y)) * 0.98 - 0.86,
    )


def bank(x, y):
    return min(
        abs(x - (path(y) - 4.5 + 0.95 * sin(y * 0.59))) - 1.10 - 0.33 * sin(y * 0.79),
        hypot(x + 3.6, y - 8) - 2.15,
        hypot(x + 1.6, y + 11) - 2.5,
        abs(x - 13.6 - 2 * sin(y * 0.37)) - 0.5,
    )


def sat(t):
    return min(1, max(0, t))


def height(x, y):
    b = bank(x, y)
    hill = sum(
        0.52 * exp(-0.30 * ((x - u) ** 2 + (y - v) ** 2))
        for _, u, v, s in trees
        if abs(x - u) < 5 and abs(y - v) < 5
    )
    wave = (
        0.09 * sin(x * 2 + y)
        + 0.07 * cos(y * 1.6 - x)
        + 0.03 * sin(x * 5 - y * 3)
        + 0.23 * sin(x * 0.59 + y * 0.42)
    )
    return (
        0.16
        + 0.018 * sin(y * 1.4 + x)
        + 0.009 * cos(y * 3.1 + x * 4)
        + sat(clear(x, y) * 1.8 + 0.6 + 0.20 * sin(y * 3 + x * 4))
        * (hill + wave * sat(b * 0.61) + 0.14 - 0.57 * sat(0.76 - b * 0.83))
    )


eye = V((path(17), 17, height(path(17), 17) + 1.65)) * 100
if over:
    eye = V((500, 3320, 5090))
cam.location = eye
cam.rotation_euler = (
    ((V((0, 0, 50)) if over else V((207, -700, 212))) - eye)
    .to_track_quat("-Z", "Y")
    .to_euler()
)
cam.data.lens = 23 if over else 24
sc.view_settings.exposure = 0
world = sc.world.node_tree
bg = world.nodes.new("ShaderNodeBackground")
bg.inputs[0].default_value = (0.50, 0.46, 0.54, 1)

world.links.new(
    bg.outputs[0], next(n for n in world.nodes if n.type == "OUTPUT_WORLD").inputs[0]
)


def sun(az, el, rgb, power):
    a, e = radians(az), radians(el)
    d = V((sin(a) * cos(e), cos(a) * cos(e), sin(e)))
    light = bpy.data.lights.new("Sun " + str(az), "SUN")
    light.energy = power
    light.angle = 0.085
    light.color = rgb
    ob = bpy.data.objects.new(light.name, light)
    sc.collection.objects.link(ob)
    ob.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()
    return (-d.x / -d.y, d.z / -d.y)


a = sun(156, 4, (1, 0.56, 0.19), 10)
b = sun(163, 7, (1, 0.18, 0.26), 1.25)


def surface_mesh(name, vs, fs, m):
    data = bpy.data.meshes.new(name)
    data.from_pydata(vs, [], fs)
    data.materials.append(m)
    data.polygons.foreach_set("use_smooth", np.ones(len(fs), bool))
    return data


quad = [(0, 1, 2, 3)]
if not over:
    exec((src / "sunset.py").read_text())
    mat = shader("Evening")
    texsky = node("TexImage")
    texsky.image = sunset(draft, 0.54, a, b, 1.42)
    split = node("SeparateXYZ", node("TexCoord").outputs["Generated"])
    setin(
        texsky, 0, node("CombineXYZ", split.outputs[0], split.outputs[2], 0).outputs[0]
    )
    nt.links.new(
        node("Emission", texsky.outputs[0], 1.13).outputs[0],
        nt.nodes["Material Output"].inputs[0],
    )
    plate = place(
        surface_mesh(
            "Sky",
            [
                (x * 10000, -10000, z * 10000)
                for x, z in [(1, -0.28), (-1, -0.28), (-1, 0.54), (1, 0.54)]
            ],
            quad,
            mat,
        ),
        eye,
    )
    plate.visible_shadow = plate.visible_diffuse = plate.visible_glossy = False
    plate.scale.x = -1.42
    plate.scale *= 0.7
    # Flip texture coordinates with the plane, keep the sun in the east.
exec((src / "hain/silt.py").read_text())
N = 320
vs = []
fs = []
masks = []
for j in range(N + 1):
    for i in range(N + 1):
        x, y = i * 40 / N - 20, j * 40 / N - 20
        h = height(x, y)
        vs.append((x * 100, y * 100, h * 100))
        masks.append((sat(0.7 - clear(x, y)), sat(1 - h * 3.1), sat(1 - bank(x, y)), 1))
        k = j * (N + 1) + i
        if i < N and j < N:
            fs.append((k, k + 1, k + N + 2, k + N + 1))
field = surface_mesh("Soil", vs, fs, silt())
field.color_attributes.new(
    name="Masks", type="FLOAT_COLOR", domain="POINT"
).data.foreach_set("color", np.array(masks, "f").ravel())
place(field)
water = stream()
setin(bs, 0, (0.022, 0.115, 0.116, 1))
setin(bs, "Emission Color", (0.009, 0.039, 0.043, 1))
setin(bs, "Emission Strength", 0.7)
setin(bs, "Transmission Weight", 0.16)
place(
    surface_mesh(
        "Pools",
        [
            (x, y, 0)
            for x, y in [(-2000, -2000), (2000, -2000), (2000, 2000), (-2000, 2000)]
        ],
        quad,
        water,
    )
)
exec((src / "hain/thicket.py").read_text())
exec((src / "hain/bridges.py").read_text())
if "check" in sys.argv:
    raise SystemExit(0)
sc.view_layers[0].use_pass_mist = True
mist = sc.world.mist_settings
mist.start = 5350 if over else 360
mist.depth = 19500 if over else 8400
mist.falloff = "LINEAR"
nt = bpy.data.node_groups.new("Amber haze", "CompositorNodeTree")
sc.compositing_node_group = nt
nt.interface.new_socket(name="Image", in_out="OUTPUT", socket_type="NodeSocketColor")
layers = nt.nodes.new("CompositorNodeRLayers")
blend = nt.nodes.new("ShaderNodeMix")
blend.data_type = "RGBA"
blend.inputs[7].default_value = (0.62, 0.28, 0.165, 1)
fade = nt.nodes.new("ShaderNodeMath")
fade.operation = "LESS_THAN"
fade.inputs[1].default_value = 0.55
nt.links.new(layers.outputs["Mist"], fade.inputs[0])
weight = nt.nodes.new("ShaderNodeMath")
weight.operation = "MULTIPLY"
nt.links.new(layers.outputs["Mist"], weight.inputs[0])
nt.links.new(fade.outputs[0], weight.inputs[1])
nt.links.new(weight.outputs[0], blend.inputs[0])
nt.links.new(layers.outputs["Image"], blend.inputs[6])
nt.links.new(blend.outputs[2], nt.nodes.new("NodeGroupOutput").inputs[0])
sc.render.filepath = str(
    cache / (("over" if over else "eye") + ("-draft" if draft else "") + ".png")
)
bpy.ops.render.render(write_still=True)
