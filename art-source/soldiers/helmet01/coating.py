"""One shared tile set, plus a local tangent normal and AO/curvature/wear per piece."""

from pathlib import Path
import bpy
import numpy as np
import fieldkit


def packed(image):
    image.pack()
    image.filepath_raw = "//" + image.name + ".png"
    for pf in image.packed_files:
        pf.filepath = image.filepath_raw
    return image


def save(out, key, rgb):
    if rgb.shape[-1] == 4:
        image = bpy.data.images.new(key, rgb.shape[1], rgb.shape[0], alpha=True)
        image.colorspace_settings.name = "Non-Color"
        image.alpha_mode = "CHANNEL_PACKED"
        image.pixels.foreach_set(rgb.astype("f").ravel())
        image.update()
    else:
        image = fieldkit.image(key, rgb)
    image.file_format = "PNG"
    image.filepath_raw = str(out / (key + ".png"))
    image.save()
    check = bpy.data.images.load(image.filepath_raw, check_existing=False)
    check.colorspace_settings.name = "Non-Color"
    if rgb.shape[-1] == 4:
        check.alpha_mode = "CHANNEL_PACKED"
    actual = np.empty(rgb.shape[:2] + (4,), dtype="f")
    check.pixels.foreach_get(actual.ravel())
    assert np.abs(actual[..., : rgb.shape[-1]] - rgb).max() < 1.01 / 255, key
    bpy.data.images.remove(check)
    return packed(image)


def material(out, n, m):
    local = save(out, "T_H01_N", n * [1, -1, 1] + [0, 1, 0])
    mask = save(out, "T_H01_ACW", m)
    mat = bpy.data.materials.new("M_Spare_HelmStudy")
    mat.use_nodes = True
    nd = mat.node_tree
    bs = nd.nodes["Principled BSDF"]
    bs.location = (1820, 240)
    nd.nodes["Material Output"].location = (2140, 240)
    link = nd.links.new

    def node(t, name, x, y):
        ob = nd.nodes.new("ShaderNode" + t)
        ob.location = (x, y)
        ob.name = ob.label = name
        return ob

    def plug(inp, val):
        if isinstance(val, bpy.types.NodeSocket):
            link(val, inp)
        else:
            inp.default_value = val

    def op(name, typ, a, b, x, y):
        ob = node("Math", name, x, y)
        ob.operation = typ
        plug(ob.inputs[0], a)
        plug(ob.inputs[1], b)
        return ob.outputs[0]

    def mix(name, typ, fac, a, b, x, y, clamp=False):
        ob = node("MixRGB", name, x, y)
        ob.blend_type = typ
        ob.use_clamp = clamp
        for i, k in enumerate([fac, a, b]):
            plug(ob.inputs[i], k)
        return ob.outputs[0]

    def tex(img, uv, name, x, y):
        ob = node("TexImage", name, x, y)
        ob.image = img
        link(uv, ob.inputs[0])
        return ob.outputs[0]

    def uv(key, x, y):
        ob = node("UVMap", key, x, y)
        ob.uv_map = key
        return ob.outputs[0]

    def vec(name, typ, a, b, x, y):
        ob = node("VectorMath", name, x, y)
        ob.operation = typ
        plug(ob.inputs[0], a)
        if b is not None:
            plug(ob.inputs[1], b)
        return ob.outputs[0]

    charts = uv("Bake", -1910, -530)
    surface = uv("Surface", -2220, 600)
    # Repeat the same tile at two frequencies. Border inset avoids neighbouring materials.
    tile = vec("Tile space", "MULTIPLY", surface, (4, 4, 0), -2010, 700)
    cell = vec("Tile", "FLOOR", tile, None, -1780, 955)

    def repeat(freq, y):
        q = vec("Repeat", "MULTIPLY", tile, (freq, freq, 0), -1770, y)
        q = vec("Wrap", "FRACTION", q, None, -1550, y)
        q = vec("Inset", "MULTIPLY_ADD", q, (0.952, 0.952, 0), -1340, y)
        q.node.inputs[2].default_value = (0.024, 0.024, 0)
        q = vec("Offset", "ADD", cell, q, -1120, y)
        return vec("Atlas", "SCALE", q, None, -910, y)

    mid = repeat(3, 680)
    fine = repeat(11, 410)
    for k in (mid, fine):
        k.node.inputs["Scale"].default_value = 0.25
    imgs = {}
    for key in ("D", "N", "ORM"):
        img = bpy.data.images.load(
            str(Path(__file__).resolve().parents[2] / "export/spare" / f"T_Spare_{key}.png")
        )
        if key != "D":
            img.colorspace_settings.name = "Non-Color"
        img.name = f"T_Spare_{key}"
        packed(img)
        imgs[key] = img
    raw = tex(imgs["D"], mid, "Paint", -600, 1190)
    detail = tex(imgs["D"], fine, "Grain", -600, 860)
    base = mix("Finish", "MIX", 0.22, raw, detail, -250, 1100)
    micro = tex(imgs["N"], fine, "Micro bevels", -600, -310)
    orm = node("SeparateColor", "Occlusion roughness metal", -250, 500)
    link(tex(imgs["ORM"], mid, "Shared response", -600, 505), orm.inputs[0])
    data = node("SeparateColor", "AO curvature wear", -960, -230)
    local_mask = tex(mask, charts, "Local mask", -1530, -170)
    link(local_mask, data.inputs[0])
    edge = op("Stencil edge", "MULTIPLY_ADD", local_mask.node.outputs["Alpha"], 2.4, -810, 1270)
    edge.node.inputs[2].default_value = -0.7
    edge.node.use_clamp = True
    base = mix("Unit stencil", "MULTIPLY", edge, base, (0.51, 0.058, 0.031, 1), -33, 1390)
    ao, curve, wear = data.outputs[:3]
    tint = op("Recess", "MULTIPLY_ADD", curve, 0.57, -240, 820)
    tint.node.inputs[2].default_value = 0.71
    base = mix("Cut edges", "MULTIPLY", 1, base, tint, 10, 1100)
    factor = op("Shadow floor", "MULTIPLY_ADD", ao, 0.83, 90, 790)
    factor.node.inputs[2].default_value = 0.17
    base = mix("Exposed metal", "MIX", wear, base, (0.108, 0.105, 0.099, 1), 290, 1100)
    base = mix("Ambient shadow", "MULTIPLY", 1, base, factor, 570, 1100)
    link(base, bs.inputs["Base Color"])
    metallic = op("Bare steel", "MAXIMUM", orm.outputs[2], wear, 510, 490)
    link(metallic, bs.inputs["Metallic"])
    rough = mix("Rub polished", "MIX", wear, orm.outputs[1], (0.31, 0.31, 0.31, 1), 410, 765)
    rough = op("Varnish", "MULTIPLY", rough, 0.86, 760, 800)
    link(rough, bs.inputs["Roughness"])
    # The visor uses the glass tile, with a tighter clear coat.
    comp = node("SeparateXYZ", "Type of surface", -1050, 1580)
    link(cell, comp.inputs[0])
    row = op("Row", "MULTIPLY", comp.outputs[1], 4, -810, 1550)
    kind = op("Material ID", "ADD", comp.outputs[0], row, -580, 1580)

    def is_tile(i, name, y):
        match = op(name, "COMPARE", kind, i, -260, y)
        match.node.inputs[2].default_value = 0.1
        return match

    glass = is_tile(5, "Smoked visor", 1900)
    ceramic = is_tile(0, "Ceramic", 1690)
    leather = is_tile(7, "Leather", 1480)
    polished = op("Optical coating", "MULTIPLY", glass, 0.64, 10, 1900)
    enamel = op("Enamel", "MULTIPLY", ceramic, 0.26, 10, 1690)
    oil = op("Dressing", "MULTIPLY", leather, 0.085, 10, 1480)
    weight = op("Finish coat", "ADD", polished, enamel, 245, 1850)
    weight = op("With leather oil", "ADD", weight, oil, 470, 1760)
    weight = op("Clean surface", "MULTIPLY", weight, op("Exposed", "SUBTRACT", 1, wear, 510, 1430), 765, 1680)
    link(weight, bs.inputs["Coat Weight"])
    polish = op("Polish", "MULTIPLY_ADD", glass, -0.135, 790, 1420)
    polish.node.inputs[2].default_value = 0.22
    link(polish, bs.inputs["Coat Roughness"])
    rgb = tex(local, charts, "Tangent normal DX", -1480, -690)
    # Both files on disk are DirectX. Flip Y only for the Blender preview.
    rgb = vec("DX to GL", "MULTIPLY_ADD", rgb, (1, -1, 1), -720, -740)
    rgb.node.inputs[2].default_value = (0, 1, 0)
    dv = vec("Grain offset", "SUBTRACT", micro, (0.5, 0.5, 1), -220, -400)
    dv = vec("Fine layer", "MULTIPLY", dv, (0.31, -0.31, 0), -5, -400)
    rgb = vec("Relief and grain", "ADD", rgb, dv, 315, -540)
    nm = node("NormalMap", "Transferred relief", 785, -510)
    nm.uv_map = "Bake"
    link(rgb, nm.inputs["Color"])
    link(nm.outputs[0], bs.inputs["Normal"])
    link(nm.outputs[0], bs.inputs["Coat Normal"])
    return mat
