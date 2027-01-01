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
    green = tint(tex("moss", "diff", tile(72)), (0.58, 0.52, 0.27))
    col = mix(moss, earth, green)
    setin(bs, 0, mix(wetness, col, tint(col, (0.48, 0.55, 0.57))))
    setin(bs, "Roughness", remap(wetness, 0, 1, 0.72, 0.19))
    setin(bs, "Coat Weight", mul(0.36, bankmask))
    reliefmap = mix(
        moss, tex("forest_floor", "disp", tile(164)), tex("moss", "disp", tile(72))
    )
    setin(bs, "Normal", relief(reliefmap, 0.73, relief(turbulence(7), 0.24)))
    return m
