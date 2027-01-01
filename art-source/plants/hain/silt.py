"""Reusable shader. Masks RGB = trail, dampness, bank. Use packed Ufer maps."""


def silt(world_masks=False):
    # On the world mesh, provide five POINT floats from terrain.sample.
    def weight(key):
        n = node("Attribute")
        n.attribute_name = key
        return n.outputs["Fac"]

    m = shader("Silt")
    rgb = node("SeparateXYZ", node("Attribute").outputs[0])
    rgb.inputs[0].links[0].from_node.attribute_name = "Masks"
    trail, damp, bankmask = rgb.outputs
    mottling = plus(turbulence(143), mul(turbulence(22), 0.45))
    peat = remap(plus(mottling, mul(trail, 0.45)), 0.62, 1.04)
    moss = mul(remap(mottling, 0.54, 0.82, 1, 0), remap(trail, 0.1, 0.9, 1, 0))
    wetness = remap(plus(damp, mul(mottling, 0.5)), 0.44, 1.14)
    if world_masks:
        trail, bankmask = weight("path"), weight("bank")
        mud, litter = weight("mud"), weight("litter")
        moss = mul(weight("moss"), remap(mottling, 0.35, 0.91, 1, 0.62))
        peat = remap(
            plus(plus(mud, trail), mul(mottling, 0.17)),
            0.08,
            plus(0.94, mul(litter, 0.3)),
        )
        wetness = remap(plus(plus(mud, bankmask), mul(trail, 0.51)), 0.04, 0.98)
    floor = tex("forest_floor", "diff", tile(164))
    earth = mix(peat, tint(floor, (0.84, 0.63, 0.46)), tint(floor, (0.42, 0.32, 0.28)))
    green = tint(tex("moss", "diff", tile(72)), (1.05, 1.17, 0.33))
    moss = op(
        "MAXIMUM",
        moss,
        mul(remap(mottling, 0.48, 0.96, 1, 0.28), remap(trail, 0.05, 0.74, 1, 0)),
    )
    col = mix(moss, earth, tint(green, (0.63, 0.66, 0.54)) if world_masks else green)
    setin(bs, 0, mix(wetness, col, tint(col, (0.48, 0.55, 0.57))))
    setin(bs, "Roughness", remap(wetness, 0, 1, 0.87, 0.54))
    setin(bs, "Coat Weight", mul(0.18, bankmask))
    if world_masks:
        setin(bs, "Specular IOR Level", 0.09)
    reliefmap = mix(
        moss, tex("forest_floor", "disp", tile(164)), tex("moss", "disp", tile(72))
    )
    setin(bs, "Normal", relief(reliefmap, 0.73, relief(turbulence(7), 0.24)))
    if world_masks:
        diffuse = node(
            "BsdfDiffuse",
            bs.inputs[0].links[0].from_socket,
            0.83,
            bs.inputs["Normal"].links[0].from_socket,
        )
        nt.links.new(
            node(
                "MixShader",
                remap(bankmask, 0.12, 0.87, 0.024, 0.72),
                diffuse.outputs[0],
                bs.outputs[0],
            ).outputs[0],
            nt.nodes["Material Output"].inputs[0],
        )
    return m


def backwater():
    m = stream()
    particles = remap(turbulence(4), 0.66, 0.745)
    peat = mix(
        remap(turbulence(103), 0.27, 0.64),
        (0.009, 0.013, 0.008, 1),
        (0.053, 0.039, 0.019, 1),
    )
    setin(bs, 0, mix(particles, peat, (0.16, 0.124, 0.057, 1)))
    setin(bs, "Roughness", remap(particles, 0, 1, 0.102, 0.41))
    setin(bs, "Transmission Weight", 0.075)
    return m
