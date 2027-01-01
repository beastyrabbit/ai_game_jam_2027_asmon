"""Linked parts for the study and simplified collection instances for scenery."""

recipes = json.loads((src.parent / "export/plants/detail/Krone.json").read_text())
names = sorted({part["mesh"] for part in recipes[0]})


def modules(level):
    with bpy.data.libraries.load(str(src / "Nahmodelle.blend"), link=False) as (
        _,
        data,
    ):
        data.meshes = [name + "_LOD" + str(level) for name in names]
    # Copies drop Blender's source library paths from the portable study.
    parts = {name: m.copy() for name, m in zip(names, data.meshes)}
    material = data.meshes[0].materials[0].copy()
    os.chdir(src)
    im = bpy.data.images.load("../export/plants/detail/T_Krone.png")
    im.pack()
    os.chdir(cache)
    im.filepath_raw = "//../../export/plants/detail/T_Krone.png"
    for f in im.packed_files:
        f.filepath = im.filepath
    for tex_node in material.node_tree.nodes:
        if tex_node.type == "TEX_IMAGE":
            tex_node.image = im
    for m in parts.values():
        m.materials[0] = material
    return parts


def canopy(parts, variant, parent=None, collection=None):
    for part in recipes[variant]:
        x, y, z = part["cm"]
        m = parts[part["mesh"]]
        ob = bpy.data.objects.new(m.name, m)
        (collection or sc.collection).objects.link(ob)
        ob.parent = parent
        ob.location = (x, -y, z)
        ob.rotation_euler.z = -math.radians(part["yaw"])
        ob.scale = (part["scale"],) * 3


canopy(
    modules(0),
    int(next((v.split("=")[1] for v in sys.argv if v.startswith("crown=")), 0)),
    trunk,
)
