# Keep holes in foliage, but remove textures, highlights and all bump maps.
for m in list(bpy.data.materials):
    if not m.use_nodes or m == fog:
        continue
    nt = m.node_tree
    out = nt.nodes.get("Material Output")
    if not out or not out.inputs[0].links:
        continue
    original = out.inputs[0].links[0].from_node
    diffuse = node("BsdfDiffuse", (0.37, 0.37, 0.37, 1))
    if (
        original.type == "MIX_SHADER"
        and original.inputs[1].links[0].from_node.type == "BSDF_TRANSPARENT"
    ):
        setin(original, 2, diffuse.outputs[0])
    else:
        setin(out, 0, diffuse.outputs[0])
