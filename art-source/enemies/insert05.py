"""Mount the isolated high-resolution surfaces in the frozen 04 context."""

import bpy, bmesh, json, numpy as np


def material(name, root):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    tree = m.node_tree
    bs = tree.nodes["Principled BSDF"]
    color = tree.nodes.new("ShaderNodeVertexColor")
    color.layer_name = "Pigment"
    tree.links.new(color.outputs["Color"], bs.inputs["Base Color"])
    tree.links.new(color.outputs["Alpha"], bs.inputs["Roughness"])
    # The surface is only shown at rest. Local box projection keeps individual
    # mineral grains at constant scale across steep fractures and the rolled lip.
    leaf = name == "Temple"
    scale = 15.6 if leaf else 26.4
    tex = tree.nodes.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.load(
        str(root / ("Temple-detail.png" if leaf else "Scute-detail.png"))
    )
    tex.image.colorspace_settings.name = "Non-Color"
    tex.projection = "BOX"
    tex.projection_blend = 0.37
    coord = tree.nodes.new("ShaderNodeTexCoord")
    size = tree.nodes.new("ShaderNodeVectorMath")
    size.operation = "SCALE"
    size.inputs["Scale"].default_value = 1 / scale
    tree.links.new(coord.outputs["Object"], size.inputs[0])
    tree.links.new(size.outputs[0], tex.inputs[0])
    bump = tree.nodes.new("ShaderNodeBump")
    bump.inputs["Distance"].default_value = 0.042 if leaf else 0.085
    bump.inputs["Strength"].default_value = 0.69
    tree.links.new(tex.outputs["Color"], bump.inputs["Height"])
    tree.links.new(bump.outputs[0], bs.inputs["Normal"])
    if name == "Temple":
        bs.inputs["Subsurface Weight"].default_value = 0.21
        bs.inputs["Subsurface Scale"].default_value = 0.12
        bs.inputs["Subsurface Radius"].default_value = (1, 0.55, 0.31)
        bs.inputs["Coat Weight"].default_value = 0.29
        bs.inputs["Coat Roughness"].default_value = 0.19
    return m


def build(source, name, pose, mat):
    data = np.load(source / (name + ".npz"))
    xyz = data["xyz"]
    n, m = xyz.shape[:2]
    index = np.arange(n * m, dtype="i").reshape(n, m)[:-1, :-1].ravel()
    corners = (index[:, None] + np.array([0, 1, m + 1, m], dtype="i")).ravel()
    mesh = bpy.data.meshes.new(name)
    mesh.vertices.add(n * m)
    mesh.vertices.foreach_set("co", xyz.ravel())
    mesh.loops.add(len(corners))
    mesh.loops.foreach_set("vertex_index", corners)
    mesh.polygons.add(len(index))
    mesh.polygons.foreach_set("loop_start", np.arange(0, len(corners), 4, dtype="i"))
    mesh.polygons.foreach_set("use_smooth", np.ones(len(index), bool))
    mesh.update(calc_edges=True)
    a = mesh.color_attributes.new(name="Pigment", type="FLOAT_COLOR", domain="POINT")
    a.data.foreach_set("color", data["rgba"].ravel())
    obj = bpy.data.objects.new(name, mesh)
    obj.matrix_world = pose
    mesh.materials.append(mat)
    bpy.context.scene.collection.objects.link(obj)
    return obj


def install(root, ob, pose):
    meta = json.loads((root.parent / "runner04/Runner04/Runner04.json").read_text())
    # Preserve the old face, eye and body for the fixed camera comparison.
    # Remove the near brow together with its return. Do not edit the source asset.
    mesh = ob.data
    bm = bmesh.new()
    bm.from_mesh(mesh)
    uv = bm.loops.layers.uv.active
    boxes = [meta["islands"][i][2:] for i in [44, 46]]
    reject = []
    for face in bm.faces:
        if face.material_index != meta["slots"].index("Chitin"):
            continue
        x, y = face.loops[0][uv].uv * 4096
        if any(a < x < a + w and b < y < b + h for a, b, w, h in boxes):
            reject.append(face)
    assert len(reject) > 1800
    bmesh.ops.delete(bm, geom=reject, context="FACES")
    bm.to_mesh(mesh)
    bm.free()
    shell = material("Grown shell", root)
    skin = material("Temple", root)
    parts = [
        build(root, key, pose, shell)
        for key in ["Scute", "Lining", "Rim", "Root", "Front", "Rear"]
    ]
    parts.append(build(root, "Temple", pose, skin))
    return parts
