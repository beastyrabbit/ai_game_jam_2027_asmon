"""One opaque material for the six growths. The blue channel marks spore tissue."""


def growth_material(prefix):
    import os

    mat = bpy.data.materials.new("M_Aufsitzer")
    mat.use_nodes = True
    nt = mat.node_tree
    add = nt.nodes.new
    link = nt.links.new
    bs = nt.nodes["Principled BSDF"]
    bs.inputs["Roughness"].default_value = 0.69
    bs.inputs["Specular IOR Level"].default_value = 0.22
    tex = add("ShaderNodeTexImage")
    previous = os.getcwd()
    os.chdir(src)
    im = bpy.data.images.load("../export/plants/living/T_Aufsitzer.png")
    im.alpha_mode = "CHANNEL_PACKED"
    im.pack()
    os.chdir(previous)
    im.filepath_raw = prefix + "T_Aufsitzer.png"
    for pack in im.packed_files:
        pack.filepath = im.filepath
    tex.image = im
    link(tex.outputs[0], bs.inputs[0])
    bump = add("ShaderNodeBump")
    bump.inputs["Distance"].default_value = 0.29
    bump.inputs["Strength"].default_value = 0.55
    link(tex.outputs[1], bump.inputs["Height"])
    link(bump.outputs[0], bs.inputs["Normal"])
    col = add("ShaderNodeVertexColor")
    col.layer_name = "Wind"
    sep = add("ShaderNodeSeparateColor")
    link(col.outputs[0], sep.inputs[0])
    link(tex.outputs[0], bs.inputs["Emission Color"])
    gain = add("ShaderNodeMath")
    gain.operation = "MULTIPLY"
    gain.inputs[1].default_value = 2.1
    link(sep.outputs[2], gain.inputs[0])
    link(gain.outputs[0], bs.inputs["Emission Strength"])
    leaf = add("ShaderNodeBsdfTranslucent")
    link(tex.outputs[0], leaf.inputs[0])
    mix = add("ShaderNodeMixShader")
    power = add("ShaderNodeMath")
    power.operation = "MULTIPLY"
    power.inputs[1].default_value = 0.28
    link(sep.outputs[1], power.inputs[0])
    link(power.outputs[0], mix.inputs[0])
    link(bs.outputs[0], mix.inputs[1])
    link(leaf.outputs[0], mix.inputs[2])
    link(mix.outputs[0], nt.nodes["Material Output"].inputs[0])
    return mat
