"""Read the masked crown using the material of the original branches."""

from io_scene_fbx import parse_fbx


def read_crown(folder, solid):
    masked = solid.copy()
    nt = masked.node_tree
    tex = next(n for n in nt.nodes if n.type == "TEX_IMAGE")
    tex.image = bpy.data.images.load(str(folder / "T_Bueschel.png"))
    tex.image.alpha_mode = "CHANNEL_PACKED"
    output = nt.nodes["Material Output"].inputs[0]
    mix = nt.nodes.new("ShaderNodeMixShader")
    test = nt.nodes.new("ShaderNodeMath")
    test.operation = "GREATER_THAN"
    test.inputs[1].default_value = 0.5
    nt.links.new(tex.outputs[1], test.inputs[0])
    nt.links.new(test.outputs[0], mix.inputs[0])
    nt.links.new(nt.nodes.new("ShaderNodeBsdfTransparent").outputs[0], mix.inputs[1])
    nt.links.new(output.links[0].from_socket, mix.inputs[2])
    nt.links.new(mix.outputs[0], output)

    def child(node, key):
        return next(e for e in node.elems if e.id == key)

    def array(node, key):
        return child(node, key).props[0]

    root, _ = parse_fbx.parse(str(folder / "SM_Wald_Krone0.fbx"))
    geo = next(e for e in child(root, b"Objects").elems if e.id == b"Geometry")
    vertices = list(zip(*[iter(array(geo, b"Vertices"))] * 3))
    faces = [
        (a, b, ~c) for a, b, c in zip(*[iter(array(geo, b"PolygonVertexIndex"))] * 3)
    ]
    assert len(faces) == 37876
    m = bpy.data.meshes.new("Wald")
    m.from_pydata(vertices, [], faces)
    assert not m.validate()
    m.materials.append(solid)
    m.materials.append(masked)
    slots = array(child(geo, b"LayerElementMaterial"), b"Materials")
    for poly, slot in zip(m.polygons, slots):
        poly.material_index = slot
        poly.use_smooth = not slot
    layer = child(geo, b"LayerElementUV")
    uv = m.uv_layers.new()
    values = list(zip(*[iter(array(layer, b"UV"))] * 2))
    for loop, index in zip(uv.data, array(layer, b"UVIndex")):
        loop.uv = values[index]
    colors = m.color_attributes.new(name="Wind", type="BYTE_COLOR", domain="CORNER")
    layer = child(geo, b"LayerElementColor")
    values = list(zip(*[iter(array(layer, b"Colors"))] * 4))
    for loop, index in zip(colors.data, array(layer, b"ColorIndex")):
        loop.color = values[index]
    return m
