"""Shared by the stand-alone asset and the bank study."""


def bracket_material(prefix="//../export/plants/detail/"):
    import os

    origin = os.getcwd()
    os.chdir(src)
    mat = bpy.data.materials.new("M_Baumpilz")
    mat.use_nodes = True
    nodes = mat.node_tree.nodes
    wire = mat.node_tree.links.new
    bs = nodes.get("Principled BSDF")
    for channel in ("Farbe", "Relief"):
        tex = nodes.new("ShaderNodeTexImage")
        tex.image = bpy.data.images.load(
            "../export/plants/detail/T_Pilz_" + channel + ".png"
        )
        tex.image.pack()
        tex.image.filepath = prefix + "T_Pilz_" + channel + ".png"
        for packed in tex.image.packed_files:
            packed.filepath = tex.image.filepath
        if channel == "Farbe":
            wire(tex.outputs[0], bs.inputs[0])
        else:
            tex.image.colorspace_settings.name = "Non-Color"
            sep = nodes.new("ShaderNodeSeparateColor")
            wire(tex.outputs[0], sep.inputs[0])
            wire(sep.outputs[1], bs.inputs["Roughness"])
            bump = nodes.new("ShaderNodeBump")
            bump.inputs["Distance"].default_value = 0.84
            wire(sep.outputs[0], bump.inputs["Height"])
            wire(bump.outputs[0], bs.inputs["Normal"])
    os.chdir(origin)
    return mat
