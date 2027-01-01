"""Map renders from the exact published coordinates. Use mesh LOD3 for high views."""

from pathlib import Path

exec((Path(__file__).parent / "geometry.py").read_text())
from functools import lru_cache
from math import sin, cos, hypot
from random import Random
from mathutils import noise

exec((src / "hain/material.py").read_text())
exec((src / "schirm/distance.py").read_text(), selection := {"__name__": "distance"})
forms = read(dest / "Formen.json")
layout = read(base / "kern-hain.json")
roof = "roof" in sys.argv
view = layout["views"][0 if roof else 1]
local = lambda a: V((a[0], -a[1], a[2]))
eye = local(view["eyeCm"])
target = local(view["targetCm"])
bpy.ops.wm.open_mainfile(filepath=str(src / "shore/Ufer.blend"), load_ui=False)
sc = bpy.context.scene
for ob in sc.objects:
    ob.hide_render = True
sc.cycles.samples = 4 if "draft" in sys.argv else 16
sc.cycles.max_bounces = 4
sc.cycles.transparent_max_bounces = 24
sc.render.resolution_x, sc.render.resolution_y = (
    (800, 450) if "draft" in sys.argv else (1600, 900)
)
sc.render.resolution_percentage = 100
sc.view_settings.exposure = -3.18
sky = next(n for n in sc.world.node_tree.nodes if n.type == "TEX_SKY")
sky.sun_rotation = 3.96
sky.sun_elevation = 0.46
cam = sc.camera = sc.objects["Ufer"]
cam.location = eye
cam.rotation_euler = (target - eye).to_track_quat("-Z", "Y").to_euler()
cam.data.lens = view["lensMm"]
cam.data.clip_end = 250000
rng = Random(5501)
plain = next(
    o for o in sc.objects if o.name.startswith("SM_Nah_Hohlstamm_")
).data.materials[0]
woods = {f["family"]: bark(plain, f["family"]) for f in forms.values()}
with bpy.data.libraries.load(str(src / "Baumgarten.blend"), link=False) as (a, b):
    b.materials = ["M_Baumdach_Honig", "M_Baumdach_Moos", "M_Wetland", "M_Aufsitzer"]
gold, leaves, wet, growth = b.materials
solid = next(o for o in sc.objects if o.name.startswith("SM_Nah_Laub")).data.materials[
    0
]
exec((src / "benchmark/read_crown.py").read_text())
masked = read_crown(base / "benchmark", solid).materials[1]


def place(mesh, loc=(0, 0, 0), collection=None):
    ob = bpy.data.objects.new(mesh.name, mesh)
    (collection or sc.collection).objects.link(ob)
    ob.location = loc
    return ob


@lru_cache(None)
def mesh(key, l, family=None):
    if key.startswith("SM_Faden_"):
        return tassel(int(key[-1]), l)
    name = key + "_LOD" + str(l)
    m = geometry(models(key)[name], name)
    if family:
        m.materials.append(woods[family])
    elif key.startswith("SM_Wald"):
        m.materials.append(solid)
        m.materials.append(masked)
    else:
        m.materials.append(
            gold
            if "Faecher" in key
            else leaves
            if "SM_Dach_" in key
            else growth
            if "SM_Auf_" in key
            else wet
        )
    return m


@lru_cache(None)
def tree(tag, l):
    f = forms[tag]
    group = bpy.data.collections.new(tag + str(l))
    for k in f["wood"]:
        place(mesh(k, l, f["family"]), collection=group)
    level = f["levels"][l]
    for i, r in enumerate(f["canopy"]):
        k = r["mesh"]
        sl = level["canopy"][k]
        if sl >= 0 and i not in level["omit"]:
            place(mesh(k, sl), collection=group).matrix_world = matrix(r)
    return group


def patch(name, x0, y0, step, n, m, f, mat):
    data = bpy.data.meshes.new(name)
    pts = [(x0 + i * step, y0 + j * step) for j in range(m) for i in range(n)]
    data.from_pydata(
        [(x, y, f(x, y)) for x, y in pts],
        [],
        [(i, i + 1, i + 1 + n, i + n) for i in range(n * (m - 1)) if (i + 1) % n],
    )
    data.materials.append(mat)
    layer = data.uv_layers.new()
    for loop in data.loops:
        layer.data[loop.index].uv = V(pts[loop.vertex_index]) / 230
    data.polygons.foreach_set("use_smooth", np.ones(len(data.polygons), bool))
    return place(data)


if "marsh" in sys.argv:
    exec((src / "hain/marsh.py").read_text())
    raise SystemExit(0)

field_view = "field" in sys.argv
if field_view:
    for idx, factor in read(dest / "Hoehenanpassung.json").items():
        obj = layout["instances"][int(idx)]
        obj["scale"] = [v * factor for v in obj["scale"]]
    for idx, (x_cm, y_cm, factor) in read(dest / "Gruppen.json").items():
        obj = layout["instances"][int(idx)]
        obj["cm"][:2] = [x_cm, y_cm]
        obj["scale"] = [v * factor for v in obj["scale"]]
    import gzip
    from math import pi

    sys.path.insert(0, str(cache / "art-source/world"))
    import terrain

    over = False
    draft = "draft" in sys.argv
    catalog = read(base / "plants.json")
    exec((src / "shore/surfaces.py").read_text())
    images.update({im.name: im for im in bpy.data.images})
    if "trail" in sys.argv:
        exec((src / "hain/trail_view.py").read_text())
    exec((src / "hain/light.py").read_text())
    exec((src / "hain/understory.py").read_text())
    exec((src / "hain/tassels.py").read_text())

with bpy.data.libraries.load(str(src / "Pflanzen.blend"), link=False) as (a, b):
    b.meshes = [
        m
        for m in a.meshes
        if m.startswith(
            ("SM_Blasenbusch", "SM_Tuerkisgabel", "SM_Segelstaude", "SM_Schuppenbusch")
        )
    ]
small = {m.name: m for m in b.meshes}
for row in layout["instances"]:
    if field_view:
        row["cm"][2] = 100 * terrain.height(row["cm"][0] / 100, -row["cm"][1] / 100)
    pos = local(row["cm"])
    distance = (pos - eye).length
    tag = row["mesh"]
    if tag not in forms:
        l = 0 if distance < 2500 else 1 if distance < 6800 else 2
        k = tag + (
            "_LOD" + str(l)
            if "Segelstaude" in tag
            else "_preview" + str(l)
            if l
            else "_source"
        )
        ob = place(species(tag[3:], l)[0] if field_view else small[k], pos)
        ob.rotation_euler.z = -radians(row["yaw"])
        continue
    l = sum(distance / row["scale"][2] > d for d in (1500, 3300, 6500))
    group = tree(tag, l)
    ob = bpy.data.objects.new(tag, None)
    sc.collection.objects.link(ob)
    ob.instance_type = "COLLECTION"
    ob.instance_collection = group
    ob.matrix_world = matrix(row)
    if l < 3:
        f = forms[tag]
        g = dict(f["growth"], triangle_limit=f["levels"][l]["attachmentBudget"])
        g["sockets"] = [g["sockets"][i] for i in row["sockets"]]
        levels = selection["choose"](g, local(matrix(row).inverted() @ eye), l)
        for r, sl in zip(g["sockets"], levels):
            if sl >= 0:
                place(mesh(r["mesh"], sl)).matrix_world = matrix(row) @ matrix(r)
print("Placed", len(layout["instances"]), flush=True)
if field_view:
    exec((src / "hain/landmarks.py").read_text())
    exec((src / "hain/field_view.py").read_text())
    raise SystemExit(0)
terrain = read(cache / "terrain.json")


def ground(x, y):
    height = np.interp(y / 100, range(-520, 301), terrain) * 100
    r = hypot((x - 9200) / 7000, (y + 34000) / 3700)
    return (
        height
        + 1.5
        + 3 * sin(x / 94) * sin(y / 106)
        - max(0, min(1, (1 - r) * 9)) * 450
    )


soil = bpy.data.materials["forest_floor"]
bs = soil.node_tree.nodes["Principled BSDF"]
for slot, v in [
    ("Roughness", 0.76),
    ("Coat Weight", 0.05),
    ("Specular IOR Level", 0.26),
]:
    socket = bs.inputs[slot]
    for wire in list(socket.links):
        soil.node_tree.links.remove(wire)
    socket.default_value = v
# The shore material originally expected sea level. Vary moss on the sloping bank.
for n in soil.node_tree.nodes:
    if (
        n.type == "SEPXYZ"
        and n.inputs[0].links
        and n.inputs[0].links[0].from_socket.name == "Position"
    ):
        nt = soil.node_tree
        q = nt.nodes.new("ShaderNodeTexNoise")
        q.inputs["Scale"].default_value = 0.00094
        nt.links.new(n.inputs[0].links[0].from_socket, q.inputs[0])
        t = nt.nodes.new("ShaderNodeMath")
        t.operation = "MULTIPLY_ADD"
        nt.links.new(q.outputs[0], t.inputs[0])
        t.inputs[1].default_value = 134
        t.inputs[2].default_value = -40
        for link in list(n.outputs[2].links):
            nt.links.new(t.outputs[0], link.to_socket)
        break
nt = soil.node_tree
baseColor = bs.inputs[0].links[0].from_socket
coord = nt.nodes.new("ShaderNodeNewGeometry")
variation = nt.nodes.new("ShaderNodeTexNoise")
variation.inputs["Scale"].default_value = 0.00072
variation.inputs["Detail"].default_value = 8
nt.links.new(coord.outputs[0], variation.inputs[0])
dye = nt.nodes.new("ShaderNodeValToRGB")
dye.color_ramp.elements[0].position = 0.32
dye.color_ramp.elements[0].color = (0.07, 0.12, 0.14, 1)
dye.color_ramp.elements[1].position = 0.67
dye.color_ramp.elements[1].color = (0.88, 0.62, 0.27, 1)
dye.color_ramp.elements.new(0.52).color = (0.22, 0.48, 0.29, 1)
nt.links.new(variation.outputs[0], dye.inputs[0])
dapple = nt.nodes.new("ShaderNodeMixRGB")
dapple.blend_type = "MULTIPLY"
dapple.inputs[0].default_value = 1
nt.links.new(baseColor, dapple.inputs[1])
nt.links.new(dye.outputs[0], dapple.inputs[2])
nt.links.new(dapple.outputs[0], bs.inputs[0])
land = patch(
    "Land", -70000, -84000, 200, 701, 581, ground, bpy.data.materials["forest_floor"]
)
# Flatten only the illustration terrain under each measured lower footprint.
for row in layout["instances"]:
    if row["mesh"] not in forms:
        continue
    x, y, z = local(row["cm"])
    r = forms[row["mesh"]]["boundsCm"]["foot"] * row["scale"][2]
    reach = r + 320
    for j in range(int((84000 + y - reach) / 200), int((84000 + y + reach) / 200) + 1):
        for i in range(
            int((70000 + x - reach) / 200), int((70000 + x + reach) / 200) + 1
        ):
            v = land.data.vertices[j * 701 + i]
            w = min(1, max(0, (reach - hypot(v.co.x - x, v.co.y - y)) / 180))
            v.co.z = v.co.z * (1 - w) + (z + 2) * w
land.data.update()
patch(
    "See",
    1600,
    -39000,
    300,
    52,
    32,
    lambda x, y: -1575,
    bpy.data.materials["Blackwater"],
)
exec((src / "hain/landmarks.py").read_text())
if not roof:
    for j in range(2200):
        x, y = eye.x + rng.uniform(-1180, 1180), eye.y + rng.uniform(-1550, 120)
        k = rng.choice(
            ["moss_01", "bark_debris_01", "fern_02" if j % 11 == 0 else "moss_01"]
        )
        ob = place(
            bpy.data.meshes[k + str(rng.randrange(3))], (x, y, ground(x, y) - 2.5)
        )
        ob.rotation_euler.z = rng.random() * 6.28
        ob.scale = (rng.uniform(0.66, 1.5),) * 3
sc.view_layers[0].use_pass_mist = True
mist = sc.world.mist_settings
mist.start = 1250
mist.depth = 164000
mist.falloff = "LINEAR"
nt = bpy.data.node_groups.new("Distance haze", "CompositorNodeTree")
sc.compositing_node_group = nt
nt.interface.new_socket(name="Image", in_out="OUTPUT", socket_type="NodeSocketColor")
layers = nt.nodes.new("CompositorNodeRLayers")
blend = nt.nodes.new("ShaderNodeMix")
blend.data_type = "RGBA"
blend.inputs[7].default_value = (3.7, 5.4, 7.9, 1)
nt.links.new(layers.outputs["Mist"], blend.inputs[0])
nt.links.new(layers.outputs["Image"], blend.inputs[6])
nt.links.new(blend.outputs[2], nt.nodes.new("NodeGroupOutput").inputs[0])
sc.render.filepath = str(
    cache
    / (("roof" if roof else "eye") + ("-draft" if "draft" in sys.argv else "") + ".png")
)
bpy.ops.render.render(write_still=True)
