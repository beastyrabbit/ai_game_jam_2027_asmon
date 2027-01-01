"""One shared mesh per part and per epiphyte, all eighty modular trees."""

import gzip
from math import radians
from mathutils import Euler

material()
base_mat = mat
exec((src / "living/material.py").read_text())
exec((src / "living/organisms.py").read_text())
exec((src / "shore/surfaces.py").read_text())
folder = out / "living"
living = growth_material("//../export/plants/living/")
rows = json.loads((folder / "Aufsitzer.json").read_text())
records = {
    **json.loads((out / "plants.json").read_text()),
    **json.loads(gzip.decompress((out / "variants.json.gz").read_bytes())),
}
wood_keys = ["Glatt", "Wulst", "Ast", "Stelze", "Bogen", "Brett"]
species_tint = [
    (1.11, 0.86, 0.54),
    (0.72, 0.76, 0.67),
    (0.91, 0.67, 0.51),
    (0.77, 0.74, 0.66),
    (0.61, 0.74, 0.72),
    (0.91, 0.79, 0.51),
    (1.24, 0.81, 0.56),
    (0.61, 0.68, 0.5),
    (0.77, 0.61, 0.52),
    (0.93, 0.69, 0.63),
]
grain = [0.91, 1.08, 1.31, 0.88, 1.37, 1.24, 0.72, 0.95, 1.1, 1.26]


def load_map(path):
    im = bpy.data.images.load("../export/plants/" + path)
    if "Farbe" not in path:
        im.colorspace_settings.name = "Non-Color"
    im.pack()
    im.filepath_raw = "//../export/plants/" + path
    for pf in im.packed_files:
        pf.filepath = im.filepath
    return im


images = [
    load_map(key)
    for key in (
        "detail/T_Rinde_Farbe.png",
        "detail/T_Rinde_Relief.png",
        "living/T_Borke.png",
    )
]


def wood_material(number):
    k = number - 1
    m = shader("Borke_%02d" % number)

    def box(im, repeat):
        pos = node(
            "VectorMath",
            geo.outputs["Position"],
            (grain[k] / repeat, grain[k] / repeat, grain[k] / repeat),
        )
        pos.operation = "MULTIPLY"
        tx = node("TexImage", pos.outputs[0])
        tx.projection = "BOX"
        tx.projection_blend = 0.82
        tx.image = im
        return tx.outputs[0]

    # Use UV along each trunk and branch, finer grain at physical scale.
    uv = node("VectorMath", node("TexCoord").outputs["UV"], (0.0125, 0.5125, 0))
    uv.operation = "SUBTRACT"
    cycles = node("VectorMath", uv.outputs[0], (2.105263, 2.105263 * grain[k], 1))
    cycles.operation = "MULTIPLY"

    def bark_uv(im):
        tex = node("TexImage", cycles.outputs[0])
        tex.image = im
        return tex.outputs[0]

    rgb = bark_uv(images[0])
    coarse = node("SeparateColor", bark_uv(images[1]))
    fine = node("SeparateColor", box(images[2], 62))
    weather = remap(node("SeparateXYZ", geo.outputs["Normal"]).outputs[0], 0.22, -0.84)
    patch = mul(weather, remap(turbulence(48), 0.43, 0.68))
    dry = remap(
        plus(mul(0.65, coarse.outputs[0]), mul(0.35, fine.outputs[1])), 0.19, 0.7
    )
    col = mix(dry, tint(rgb, (0.18, 0.13, 0.1)), tint(rgb, (1.48, 1.4, 1.27)))
    col = tint(col, species_tint[k])
    col = mix(mul(patch, 0.71), col, tint(col, (0.48, 1.17, 0.43)))
    wet = remap(node("SeparateXYZ", geo.outputs["Position"]).outputs[2], 8, 107, 1, 0)
    setin(bs, 0, mix(wet, col, tint(col, (0.34, 0.33, 0.31))))
    setin(bs, "Roughness", mix(wet, fine.outputs[2], (0.31, 0.31, 0.31, 1)))
    setin(bs, "Specular IOR Level", 0.2)
    setin(bs, "Normal", relief(fine.outputs[0], 0.85, relief(coarse.outputs[0], 2.65)))
    return m


surfaces = [wood_material(i) for i in range(1, 11)]
exec((src / "living/canopies.py").read_text())
leaf_map = load_map("detail/T_Krone.png")
leaf_map.colorspace_settings.name = "sRGB"
palettes = {
    "Moos": (1, 1, 1),
    "Honig": (2.46, 1.37, 0.065),
    "Karmin": (1.94, 0.083, 0.15),
}


def canopy_material(key):
    m = shader("M_Baumdach_" + key, rough=0.63)
    texture = node("TexImage")
    texture.image = leaf_map
    rgb = texture.outputs[0]
    tissue = node("VertexColor")
    tissue.layer_name = "Wind"
    green = node("SeparateColor", tissue.outputs[0]).outputs[1]
    strength = node("SeparateColor", rgb).outputs[1]
    dyed = (
        rgb
        if key == "Moos"
        else tint(
            node("CombineXYZ", strength, strength, strength).outputs[0], palettes[key]
        )
    )
    col = mix(green, rgb, dyed)
    setin(bs, 0, col)
    setin(bs, "Normal", relief(strength, 0.36))
    setin(bs, "Specular IOR Level", 0.24)
    trans = node("BsdfTranslucent", col)
    combined = node("MixShader", mul(green, 0.34), bs.outputs[0], trans.outputs[0])
    setin(nt.nodes["Material Output"], 0, combined.outputs[0])
    return m


foliage = {key: canopy_material(key) for key in palettes}
modules = {crown_name(k, v): (k, v) for k in crown_parts for v in range(2)}
meshes = {}


def model(key):
    if key not in meshes:
        if key in modules:
            part = canopy(*modules[key], 0)
        elif key.startswith("SM_Auf_"):
            part = build_organism(names.index(key[7:]), 0)
        else:
            part = get(key[5:])[0]
        ob = part.mesh(key, 100)
        meshes[key] = ob.data
        bpy.data.objects.remove(ob, do_unlink=True)
    return meshes[key]


def add(row, tree, number, index):
    name = row["mesh"]
    if name == "SM_P_Pilz":
        return
    if name[5:] in crown_parts:
        part = "Stufenfaecher" if number == 7 and name == "SM_P_Faecher" else name[5:]
        name = crown_name(part, (index + len(families[number]) - 1) % 2)
        replacements[tree.name][index] = name
    ob = link(name, model(name))
    ob.parent = tree
    x, y, z = row["cm"]
    ob.location = (x, -y, z)
    ob.rotation_euler = Euler(
        tuple(map(radians, (row["roll"], -row["pitch"], -row["yaw"])))
    )
    ob.scale = row["scale"]
    slot = ob.material_slots[0]
    slot.link = "OBJECT"
    if name in modules:
        key = (
            "Honig"
            if "faecher" in name.lower()
            else "Karmin"
            if "Segel" in name
            else "Moos"
        )
        slot.material = foliage[key]
    elif name.startswith("SM_Auf_"):
        slot.material = living
    elif name[5:] in wood_keys:
        slot.material = surfaces[number - 1]
    else:
        slot.material = base_mat


families = {}
replacements = {}
for name, record in records.items():
    i = record["number"]
    if i > 10:
        continue
    siblings = families.setdefault(i, [])
    tree = link(name)
    tree.location = (3000 * len(siblings), 3000 * (i - 1), 0)
    tree.empty_display_size = 54
    siblings.append(tree)
    replacements[name] = {}
    for index, row in enumerate(record["parts"] + rows[name]):
        add(row, tree, i, index)
    assert any(o.name.startswith("SM_Auf_") for o in tree.children)
assert sum(map(len, families.values())) == 80
params = {
    str(i): dict(tintLinear=species_tint[i - 1], frequency=grain[i - 1])
    for i in families
}
(folder / "Baeume.json").write_text(
    json.dumps(
        dict(
            wood=["SM_P_" + k for k in wood_keys],
            omit=["SM_P_Pilz"],
            families=params,
            crowns=replacements,
            leafTint=palettes,
        ),
        indent=2,
    )
    + "\n"
)
print("Grove", len(meshes), len(scene.objects))
scene.world = bpy.data.worlds.new("Sky")
scene.world.use_nodes = True
sky = scene.world.node_tree.nodes.new("ShaderNodeTexSky")
sky.sky_type = "MULTIPLE_SCATTERING"
sky.sun_rotation = 4.08
sky.sun_elevation = 0.61
scene.world.node_tree.links.new(
    sky.outputs[0], scene.world.node_tree.nodes["Background"].inputs[0]
)
scene.view_settings.exposure = -3.3
scene.render.engine = "CYCLES"
save_scene("Baumgarten.blend", (12000, 13500, 580), 24800)
