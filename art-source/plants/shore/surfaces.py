"""Small shader helpers. Physical coordinates are centimetres."""

images = {}


def shader(name, color=(0.1, 0.09, 0.07), rough=0.57):
    global nt, bs, geo
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    bs = nt.nodes["Principled BSDF"]
    bs.inputs[0].default_value = (*color, 1)
    bs.inputs["Roughness"].default_value = rough
    geo = node("NewGeometry")
    return m


def setin(n, i, v):
    if isinstance(v, bpy.types.NodeSocket):
        nt.links.new(v, n.inputs[i])
    else:
        n.inputs[i].default_value = v


def node(k, *values):
    n = nt.nodes.new("ShaderNode" + k)
    for i, v in enumerate(values):
        setin(n, i, v)
    return n


def op(kind, *args):
    n = node("Math", *args)
    n.operation = kind
    return n.outputs[0]


def remap(x, a, b, c=0, d=1):
    return node("MapRange", x, a, b, c, d).outputs[0]


def mul(x, y):
    return op("MULTIPLY", x, y)


def plus(x, y):
    return op("ADD", x, y)


def mix(f, x, y):
    return node("MixRGB", f, x, y).outputs[0]


def tint(x, c):
    n = node("MixRGB", 1, x, (*c, 1))
    n.blend_type = "MULTIPLY"
    return n.outputs[0]


def tile(k):
    n = node("VectorMath", geo.outputs["Position"], (1 / k,) * 3)
    n.operation = "MULTIPLY"
    return n.outputs[0]


def tex(key, channel, coords=None, box=False):
    name = key + "_" + channel + ".jpg"
    if name not in images:
        image = bpy.data.images.load("maps/" + name)
        if channel != "diff":
            image.colorspace_settings.name = "Non-Color"
        image.pack()
        image.filepath = "//maps/" + name
        images[name] = image
    n = node("TexImage")
    n.image = images[name]
    if coords is not None:
        setin(n, 0, coords)
    if box:
        n.projection = "BOX"
        n.projection_blend = 0.28
    return n.outputs[0]


def turbulence(k):
    n = node("TexNoise", tile(k))
    n.inputs["Scale"].default_value = 1
    n.inputs["Detail"].default_value = 5
    return n.outputs[0]


def relief(h, dist, normal=None):
    n = node("Bump")
    setin(n, "Strength", 0.62)
    setin(n, "Distance", dist)
    setin(n, "Height", h)
    if normal is not None:
        setin(n, "Normal", normal)
    return n.outputs[0]


def organic(key, sparse=False):
    m = shader(key)
    leaf = key in ("fan", "fern_02", "moss_01", "pad")
    bark = key == "bark_willow"
    ground = key == "forest_floor"
    name = "fan" if key == "pad" else key
    uv = tile(198) if bark else tile(185) if ground else None
    col = tex(name, "diff", uv, bark)
    rough = tex(name, "rough", uv, bark)
    normal = node("NormalMap", 0.81, tex(name, "nor_gl", uv, bark)).outputs[0]
    if bark or ground or leaf and name == "fan":
        normal = relief(
            tex(name, "disp", uv, bark),
            1.53 if bark else 0.31 if ground else 0.086,
            normal,
        )
    if bark:
        col = tint(col, (0.49, 0.51, 0.51))
    if bark:
        normal = relief(tex(name, "disp", tile(26), True), 0.18, normal)
    if sparse:
        # Furrows run up the bole. Broad channels collect moisture and shade.
        coord = node("VectorMath", geo.outputs["Position"], (0.049, 0.049, 0.011))
        coord.operation = "MULTIPLY"
        grain = node("TexNoise", coord.outputs[0])
        grain.inputs["Scale"].default_value = 1
        grain.inputs["Detail"].default_value = 4.5
        grain.inputs["Distortion"].default_value = 0.31
        channel = remap(grain.outputs[0], 0.34, 0.59)
        split = remap(grain.outputs[0], 0.43, 0.485)
        coarse = tex(name, "disp", uv, True)
        stain = mul(
            remap(coarse, 0.19, 0.72, 0.42, 1.42), remap(channel, 0, 1, 0.32, 1.22)
        )
        col = mix(stain, tint(col, (0.17, 0.145, 0.12)), tint(col, (1.13, 1.08, 0.97)))
        col = mix(
            remap(turbulence(52), 0.28, 0.73),
            tint(col, (0.59, 0.48, 0.41)),
            tint(col, (1.48, 1.55, 1.52)),
        )
        normal = relief(plus(mul(split, 0.4), channel), 2.15, normal)
        normal = relief(tex(name, "disp", tile(43), True), 0.44, normal)
        rough = remap(
            plus(mul(channel, 0.53), mul(rough, 0.47)), 0.25, 0.95, 0.91, 0.54
        )
        setin(bs, "Specular IOR Level", 0.27)
    if leaf:
        age = turbulence(85)
        if key == "pad":
            col = tint(col, (0.15, 0.84, 0.48))
        elif key == "fan":
            col = mix(
                remap(age, 0.32, 0.7),
                tint(col, (0.46, 0.34, 0.25)),
                tint(col, (1.2, 1.18, 0.74)),
            )
        elif key == "fern_02":
            col = tint(col, (0.67, 1.1, 1.64))
        if key in ("moss_01", "fern_02"):
            mask = op("GREATER_THAN", tex(key, "alpha"), 0.44)
        else:
            holes = mul(remap(turbulence(4.5), 0.64, 0.72), remap(age, 0.59, 0.63))
            mask = op("LESS_THAN", holes, 0.61)
        thin = mul(tex("fan", "thin"), 0.46) if name == "fan" else 0.22
        translucent = node("BsdfTranslucent", col)
        setin(translucent, "Normal", normal)
        foliage = node("MixShader", thin, bs.outputs[0], translucent.outputs[0])
        setin(
            nt.nodes["Material Output"],
            0,
            node(
                "MixShader",
                mask,
                node("BsdfTransparent").outputs[0],
                foliage.outputs[0],
            ).outputs[0],
        )
    else:
        z = node("SeparateXYZ", geo.outputs["Position"]).outputs[2]
        up = node("SeparateXYZ", geo.outputs["Normal"]).outputs[2]
        spots = turbulence(77)
        wet = remap(plus(z, mul(spots, 14)), 9, 29, 1, 0)
        if ground:
            col = tint(col, (0.51, 0.59, 0.64))
            wet = op("MAXIMUM", wet, remap(spots, 0.52, 0.8))
        if key not in ("bark_debris_01", "single_root"):
            green = mul(
                remap(up, 0.28, 0.84),
                remap(plus(spots, mul(turbulence(12), 0.23)), 0.54, 0.72),
            )
            green = mul(green, remap(z, 3, 14))
            if sparse:
                green = mul(green, mul(0.55, remap(z, 340, 65)))
            moss = tile(73)
            col = mix(
                green, col, tint(tex("moss", "diff", moss, True), (0.48, 0.62, 0.48))
            )
            normal = relief(mul(green, tex("moss", "disp", moss, True)), 0.94, normal)
            rough = mix(green, rough, tex("moss", "rough", moss, True))
        col = mix(wet, col, tint(col, (0.29, 0.32, 0.33)))
        rough = mix(wet, rough, (0.16, 0.16, 0.16, 1))
        setin(bs, "Coat Weight", mul(0.45, wet))
    setin(bs, 0, col)
    setin(bs, "Normal", normal)
    setin(bs, "Roughness", rough)
    return m


def stream():
    m = shader("Blackwater", (0.008, 0.019, 0.015), 0.065)
    setin(bs, "IOR", 1.333)
    setin(bs, "Transmission Weight", 0.48)
    setin(bs, "Coat Weight", 0.31)
    n = node("VectorMath", tile(1), (0.027, 0.059, 0.03))
    n.operation = "MULTIPLY"
    rip = node("TexNoise", n.outputs[0])
    setin(rip, "Scale", 1)
    setin(rip, "Detail", 3)
    setin(bs, "Normal", relief(rip.outputs[0], 0.93, relief(turbulence(4), 0.085)))
    return m
