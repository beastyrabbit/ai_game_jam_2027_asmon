"""Reconstruct the exported buffers and shaders under the source camera and light."""

import json
import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).parent))
from readback import read

source, folder, dest, version = sys.argv[-4:]
root = Path(folder)
bpy.ops.wm.open_mainfile(filepath=source, load_ui=False)
sc = bpy.context.scene
bpy.data.batch_remove(ids=[o for o in sc.objects if o.type in ("MESH", "CURVE")])
bpy.ops.outliner.orphans_purge(do_recursive=True)


def shader(name, m):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree

    def node(t, *items):
        n = nt.nodes.new("ShaderNode" + t)
        for i, v in enumerate(items):
            if isinstance(v, bpy.types.NodeSocket):
                nt.links.new(v, n.inputs[i])
            else:
                n.inputs[i].default_value = v
        return n

    def multiply(x, y):
        n = node("MixRGB", 1, x, y)
        n.blend_type = "MULTIPLY"
        return n.outputs[0]

    maps = {}
    for channel, file in m["maps"].items():
        tex = node("TexImage")
        tex.image = bpy.data.images.load(str(root / file))
        if channel != "Color":
            tex.image.colorspace_settings.name = "Non-Color"
        if channel == "ACTR":
            tex.image.alpha_mode = "CHANNEL_PACKED"
        maps[channel] = tex.outputs
    bs = nt.nodes["Principled BSDF"]
    fields = node("SeparateColor", maps["ACTR"][0]).outputs
    color = multiply(
        multiply(maps["Color"][0], (*[x * 0.945 for x in m["tint"]], 1)), fields[0]
    )
    nt.links.new(color, bs.inputs[0])
    nt.links.new(maps["ACTR"][1], bs.inputs["Roughness"])
    bs.inputs["Metallic"].default_value = m["metallic"]
    bs.inputs["Specular IOR Level"].default_value = m["specular"]
    dx = node("SeparateXYZ", maps["NormalDX"][0]).outputs
    g = node("Math", 1, dx[1])
    g.operation = "SUBTRACT"
    norm = node("CombineXYZ", dx[0], g.outputs[0], dx[2])
    nt.links.new(
        node("NormalMap", 0.82, norm.outputs[0]).outputs[0], bs.inputs["Normal"]
    )
    if m["model"] == "SingleLayerWater":
        for socket, k in [
            ("IOR", "ior"),
            ("Transmission Weight", "transmission"),
            ("Coat Weight", "coat"),
        ]:
            bs.inputs[socket].default_value = m[k]
    if m["subsurface"]:
        inv = node("Math", 1, fields[2])
        inv.operation = "SUBTRACT"
        w = node("Math", m["subsurface"], inv.outputs[0])
        w.operation = "MULTIPLY"
        mix = node(
            "MixShader",
            w.outputs[0],
            bs.outputs[0],
            node("BsdfTranslucent", color).outputs[0],
        )
        nt.links.new(mix.outputs[0], nt.nodes["Material Output"].inputs[0])
    return mat


mats = {
    key: shader(key, m)
    for key, m in json.loads((root / "Materials.json").read_text()).items()
}
for name, rows in json.loads((root / "Instances.json").read_text()).items():
    meta = json.loads((root / (name + ".json")).read_text())
    d = meta["A"] if version == "A" else meta["B"][0]
    p, f, uv, idx, _ = read(root, d)
    if len(rows) > 1:
        matrix = np.array(rows, "f")
        f = (f[None, :, :] + np.arange(len(rows))[:, None, None] * len(p)).reshape(
            -1, 3
        )
        p = (p @ matrix[:, :, :3].transpose(0, 2, 1) + matrix[:, None, :, 3]).reshape(
            -1, 3
        )
        uv = np.tile(uv, (len(rows), 1, 1))
        idx = np.tile(idx, len(rows))
    me = bpy.data.meshes.new(name)
    me.vertices.add(len(p))
    me.vertices.foreach_set("co", p.ravel())
    me.loops.add(f.size)
    me.loops.foreach_set("vertex_index", f.astype("i").ravel())
    me.polygons.add(len(f))
    me.polygons.foreach_set("loop_start", np.arange(len(f), dtype="i") * 3)
    me.update(calc_edges=True)
    for slot in d["slots"]:
        me.materials.append(mats[slot])
    me.polygons.foreach_set("material_index", idx.astype("i"))
    me.polygons.foreach_set(
        "use_smooth", np.full(len(f), not name.startswith(("Korn_Bruch", "Korn_Kies")))
    )
    me.uv_layers.new().data.foreach_set("uv", uv.ravel())
    sc.collection.objects.link(bpy.data.objects.new(name, me))
for view, eye, target, lens in [
    ("Auge", (-1.95, -3.93, 1.65), (0.35, 0.15, 0.38), 30),
    ("ZweiMeter", (-1.64, -0.91, 1.36), (-0.39, 0.53, 0.49), 32),
    ("Bruch", (-0.73, -0.84, 0.287), (-1.16, -0.72, 0.01), 35),
    ("Blatt", (0.1, -1.29, 0.94), (0.62, -1.01, 0.71), 39),
    ("Kapsel", (0.51, -1.06, 1.57), (1.54, -0.27, 1.23), 48),
    ("Ganz", (-5.4, -8.6, 7.8), (0, 0, 0.8), 22),
]:
    sc.camera.location = eye
    sc.camera.rotation_euler = (
        (Vector(target) - Vector(eye)).to_track_quat("-Z", "Y").to_euler()
    )
    sc.camera.data.lens = lens
    sc.cycles.samples = 7 if view in ("ZweiMeter", "Ganz") else 12
    sc.render.filepath = str(Path(dest) / (version + "-" + view + ".png"))
    bpy.ops.render.render(write_still=True)
