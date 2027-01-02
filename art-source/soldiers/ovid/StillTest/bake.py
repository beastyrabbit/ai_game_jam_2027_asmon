import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import bpy, np, restore, root, metal

restore("layout")
metal()
ob = bpy.data.objects["SM_Ovid_Study"]
me = ob.data
sc = bpy.context.scene
sc.render.engine = "CYCLES"
sc.cycles.samples = 1
sc.cycles.use_denoising = False
sc.render.use_persistent_data = True
bpy.ops.object.select_all(action="DESELECT")
ob.select_set(True)
bpy.context.view_layer.objects.active = ob
size = 4096
img = bpy.data.images.new("Transfer", size, size, alpha=True, float_buffer=True)
img.colorspace_settings.name = "Non-Color"
shaders = []
for mat in me.materials:
    tree = mat.node_tree
    add = tree.nodes.new
    link = tree.links.new
    uv = add("ShaderNodeUVMap")
    uv.uv_map = "Pattern"
    for node in list(tree.nodes):
        # At atlas density the sub-millimetre warp exceeds the Nyquist limit.
        # Integrate it to its mean rather than baking bands of aliasing.
        if node.type == "TEX_WAVE":
            for edge in list(node.outputs[0].links):
                dest = edge.to_socket
                tree.links.remove(edge)
                dest.default_value = (0.5, 0.5, 0.5, 1) if dest.type == "RGBA" else 0.5
        if node.type == "TEX_COORD":
            for edge in list(node.outputs["UV"].links):
                link(uv.outputs[0], edge.to_socket)
    out = next(
        n for n in tree.nodes if n.type == "OUTPUT_MATERIAL" and n.is_active_output
    )
    bs = out.inputs[0].links[0].from_node
    assert bs.type == "BSDF_PRINCIPLED", mat.name
    emit = add("ShaderNodeEmission")
    pack = add("ShaderNodeCombineXYZ")
    for j, key in enumerate(["Roughness", "Metallic"]):
        slot = bs.inputs[key]
        if slot.is_linked:
            link(slot.links[0].from_socket, pack.inputs[j])
        else:
            pack.inputs[j].default_value = slot.default_value
    link(add("ShaderNodeNewGeometry").outputs["Pointiness"], pack.inputs[2])
    shaders.append((tree, out, emit, bs, pack))
    dest = add("ShaderNodeTexImage")
    dest.image = img
    tree.nodes.active = dest
for mode in ("Normal", "Base", "Finish"):
    print("Baking", mode, flush=True)
    if mode != "Normal":
        for tree, out, emit, bs, pack in shaders:
            tree.links.new(emit.outputs[0], out.inputs[0])
            c = bs.inputs["Base Color"]
            if mode == "Finish":
                tree.links.new(pack.outputs[0], emit.inputs[0])
            elif c.is_linked:
                tree.links.new(c.links[0].from_socket, emit.inputs[0])
            else:
                emit.inputs[0].default_value = c.default_value
    bpy.ops.object.bake(
        type="NORMAL" if mode == "Normal" else "EMIT",
        margin=4,
        margin_type="EXTEND",
        use_clear=True,
        uv_layer="Atlas",
        normal_space="TANGENT",
    )
    pixels = np.empty((size, size, 4), "f")
    img.pixels.foreach_get(pixels.ravel())
    print(mode, pixels.mean(axis=(0, 1)), pixels.max(axis=(0, 1)), flush=True)
    assert np.isfinite(pixels).all() and pixels[..., 0].max() > 0.05
    np.save(root / (mode + ".npy"), pixels.astype("f2"))
