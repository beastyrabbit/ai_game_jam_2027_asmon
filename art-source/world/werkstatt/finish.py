"""All RGB multipliers are linear. Roughness offset applies to ACTR alpha."""

import bpy


def recipes():
    result = {}

    def add(key, name, c, r=0, m=0, strength=0.55, emit=0):
        result[name] = {
            "set": key,
            "colour": c,
            "roughnessOffset": r,
            "metallic": m,
            "normalStrength": strength,
            "emission": emit,
        }

    add("Machined", "Milled", (1.0, 0.979, 0.927), 0.056, 0.81, 0.28)
    add("Machined", "Burnished", (0.776, 0.793, 0.812), -0.058, 0.86, 0.17)
    add("Machined", "Slide", (0.356, 0.376, 0.393), 0.095, 0.73, 0.38)
    add("Casting", "Casting", (1, 1, 1), strength=0.84)
    add("Forged", "Forged", (0.78, 0.78, 0.74), -0.06, 0.75)
    add("Forged", "Patina", (0.45, 0.418, 0.374), 0.03, 0.63)
    add("Forged", "Oilsteel", (0.245, 0.263, 0.26), -0.16, 0.72)
    add("Forged", "Weld", (0.584, 0.521, 0.431), -0.085, 0.73)
    add("Grain", "Plaster", (0.88, 0.777, 0.59), 0.28, 0, 0.98)
    add("Wall", "Wall", (1, 1, 1), strength=0.76)
    add("Floor", "Floor", (1, 1, 1), strength=0.73)
    add("Wood", "Wood", (1, 0.89, 0.73), 0.035)
    add("Patch", "Patch", (1, 1, 1), -0.045, 0.58)
    add("Wipe", "Rag", (0.27, 0.37, 0.38), 0.05)
    add("Fabric", "Hem", (0.39, 0.42, 0.33))
    add("Fabric", "Thread", (0.78, 0.68, 0.44))
    add("Fabric", "Banner", (0.52, 0.037, 0.023))
    for name, c, r, m in [
        ("Scuff", (0.56, 0.534, 0.459), -0.141, 0.78),
        ("Steel", (0.224, 0.244, 0.234), -0.07, 0.72),
        ("Enamel", (0.085, 0.155, 0.128), 0.08, 0.12),
        ("Paint", (0.044, 0.089, 0.083), 0.094, 0.11),
        ("Red", (0.36, 0.037, 0.012), 0.013, 0.23),
        ("Jade", (0.028, 0.053, 0.057), -0.13, 0.33),
        ("Rim", (0.28, 0.306, 0.32), -0.126, 0.84),
        ("Brass", (0.91, 0.514, 0.166), -0.127, 0.84),
    ]:
        add("Steel", name, c, r, m, 0.39)
    for name, c, r, m in [
        ("Shard", (0.293, 0.254, 0.201), 0.24, 0),
        ("Stone", (1.13, 1.04, 0.89), 0.23, 0),
        ("Tool", (0.87, 0.916, 0.959), -0.19, 0.9),
        ("Gold", (1.38, 0.816, 0.224), -0.21, 0.81),
        ("Black", (0.029, 0.033, 0.031), 0.14, 0.03),
        ("Cable", (0.412, 0.156, 0.036), 0.067, 0.06),
        ("Oil", (0.049, 0.024, 0.016), -0.46, 0),
        ("Paper", (1.2, 1.02, 0.743), 0.26, 0),
        ("Ink", (0.047, 0.031, 0.023), 0.21, 0),
        ("Ivory", (1.29, 1.212, 0.961), 0.048, 0.14),
        ("Wax", (1.53, 1.316, 0.818), 0.031, 0),
        ("Wick", (0.021, 0.016, 0.009), 0.3, 0),
    ]:
        add("Grain", name, c, r, m, 0.26)
    add("Grain", "Lamp", (0.79, 0.91, 1), emit=6)
    add("Smoke", "Smoke", (1, 1, 1), 0.01, 0.16)
    add("Petition", "Slip", (1, 0.982, 0.882), 0.03, 0, 0.165)
    add("Petition", "Manila", (0.79, 0.635, 0.424), 0.24)
    add("Grain", "WarmWax", (1.48, 1.13, 0.651), -0.065, 0, 0.038)
    add("Grain", "Pool", (0.86, 0.541, 0.208), -0.415, 0, 0.018)
    add("Grain", "Fire", (1, 0.49, 0.107), emit=4.8)
    add("Grain", "OldWax", (0.785, 0.531, 0.27), 0.06, 0, 0.048)
    result["Wax"]["normalStrength"] = 0.071
    for spec in result.values():
        spec["specularIORLevel"] = 0.31
        if spec["set"] in ("Floor", "Wall", "Steel", "Wood", "Patch"):
            spec["overlay"] = {
                "texture": "Grain_C.png",
                "factor": 0.84,
                "repeat": {"Floor": 14, "Wall": 14, "Steel": 4, "Wood": 4, "Patch": 3}[spec["set"]],
            }
    result["Wax"].update(subsurfaceWeight=0.28, subsurfaceScale=0.019)
    result["Fire"].update(
        shadow=False,
        heightChannel="Heat.R",
        gradient=[
            (0, (0.015, 0.026, 0.13, 0)),
            (0.073, (0.029, 0.13, 0.64, 0.32)),
            (0.152, (0.12, 0.22, 0.52, 0.45)),
            (0.232, (1, 0.25, 0.03, 0.69)),
            (0.415, (1, 0.56, 0.14, 0.95)),
            (0.70, (1, 0.41, 0.062, 0.76)),
            (0.898, (1, 0.187, 0.016, 0.43)),
            (1, (1, 0.102, 0.008, 0)),
        ],
    )
    result["WarmWax"].update(subsurfaceWeight=0.67, subsurfaceScale=0.031)
    result["Pool"].update(
        flatColour=(0.63, 0.365, 0.129), roughness=0.083, normalStrength=0, specularIORLevel=0.53
    )
    result["Casting"]["metalMap"] = "Casting_M.png"
    return result


def material(name, spec, out, gray):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    tree = mat.node_tree
    bs = tree.nodes.get("Principled BSDF").inputs
    bs["Base Color"].default_value = (0.42, 0.42, 0.42, 1)
    bs["Roughness"].default_value = 0.82
    if gray:
        return

    def node(kind):
        return tree.nodes.new("ShaderNode" + kind)

    link = tree.links.new

    def tex(channel):
        t = node("TexImage")
        t.image = bpy.data.images.load(
            str(out / (spec["set"] + "_" + channel + ".png")), check_existing=True
        )
        if channel != "C":
            t.image.colorspace_settings.name = "Non-Color"
            t.image.alpha_mode = "CHANNEL_PACKED"
        return t.outputs

    col = tex("C")
    actr = tex("ACTR")
    dx = tex("DX")
    mix = node("MixRGB")
    mix.blend_type = "MULTIPLY"
    mix.inputs[0].default_value = 1
    mix.inputs[2].default_value = (*spec["colour"], 1)
    link(col[0], mix.inputs[1])
    if spec["set"] in ("Floor", "Wall", "Steel", "Wood", "Patch"):
        uv = node("TexCoord")
        size = node("VectorMath")
        size.operation = "SCALE"
        size.inputs[3].default_value = {"Floor": 14, "Wall": 14, "Steel": 4, "Wood": 4, "Patch": 3}[
            spec["set"]
        ]
        link(uv.outputs["UV"], size.inputs[0])
        grit = node("TexImage")
        grit.image = bpy.data.images.load(str(out / "Grain_C.png"), check_existing=True)
        link(size.outputs[0], grit.inputs[0])
        detail = node("MixRGB")
        detail.blend_type = "OVERLAY"
        detail.inputs[0].default_value = 0.84
        link(mix.outputs[0], detail.inputs[1])
        link(grit.outputs[0], detail.inputs[2])
        mix = detail
    link(mix.outputs[0], bs["Base Color"])
    adjust = node("Math")
    adjust.operation = "ADD"
    adjust.inputs[1].default_value = spec["roughnessOffset"]
    link(actr[1], adjust.inputs[0])
    link(adjust.outputs[0], bs["Roughness"])
    flip = node("MixRGB")
    flip.blend_type = "DIFFERENCE"
    flip.inputs[0].default_value = 1
    flip.inputs[2].default_value = (0, 1, 0, 1)
    link(dx[0], flip.inputs[1])
    normal = node("NormalMap")
    normal.inputs["Strength"].default_value = spec["normalStrength"]
    link(flip.outputs[0], normal.inputs["Color"])
    link(normal.outputs[0], bs["Normal"])
    bs["Metallic"].default_value = spec["metallic"]
    bs["Specular IOR Level"].default_value = 0.31
    if name == "Casting":
        link(tex("M")[0], bs["Metallic"])
    if "subsurfaceWeight" in spec:
        bs["Subsurface Weight"].default_value = spec["subsurfaceWeight"]
        bs["Subsurface Scale"].default_value = spec["subsurfaceScale"]
    if spec["emission"]:
        bs["Emission Color"].default_value = (*spec["colour"], 1)
        bs["Emission Strength"].default_value = spec["emission"]

    if "flatColour" in spec:
        for key in ("Base Color", "Normal", "Roughness"):
            for wire in list(bs[key].links):
                tree.links.remove(wire)
        bs["Base Color"].default_value = (*spec["flatColour"], 1)
        bs["Roughness"].default_value = spec["roughness"]
        bs["Specular IOR Level"].default_value = spec["specularIORLevel"]
    if "gradient" in spec:
        # A luminous gas has no diffuse surface for its own point light to hit.
        # The shorter optical path near the edge leaves a dimmer coloured rim.
        attr = node("VertexColor")
        attr.layer_name = "Heat"
        separate = node("SeparateXYZ")
        link(attr.outputs["Color"], separate.inputs[0])
        ramp = node("ValToRGB")
        ramp.color_ramp.interpolation = "B_SPLINE"
        ramp.color_ramp.elements.remove(ramp.color_ramp.elements[1])
        for pos, rgba in spec["gradient"]:
            e = ramp.color_ramp.elements.new(pos) if pos else ramp.color_ramp.elements[0]
            e.color = rgba
        link(separate.outputs["X"], ramp.inputs[0])
        glow = node("Emission")
        link(ramp.outputs[0], glow.inputs[0])
        glow.inputs[1].default_value = spec["emission"]
        ray = node("LightPath")
        facing = node("LayerWeight")
        opacity = node("Math")
        opacity.operation = "SUBTRACT"
        opacity.inputs[0].default_value = 1
        link(facing.outputs["Facing"], opacity.inputs[1])
        fade = node("Math")
        fade.operation = "MULTIPLY"
        link(opacity.outputs[0], fade.inputs[0])
        link(ramp.outputs[1], fade.inputs[1])
        factor = node("Math")
        factor.operation = "SUBTRACT"
        factor.use_clamp = True
        link(fade.outputs[0], factor.inputs[0])
        link(ray.outputs["Is Shadow Ray"], factor.inputs[1])
        transparent = node("BsdfTransparent")
        mix = node("MixShader")
        link(factor.outputs[0], mix.inputs[0])
        link(transparent.outputs[0], mix.inputs[1])
        link(glow.outputs[0], mix.inputs[2])
        link(mix.outputs[0], tree.nodes.get("Material Output").inputs[0])
