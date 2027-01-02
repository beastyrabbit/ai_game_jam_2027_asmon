"""One extra shape per adult. Scar and colony coverage share a signed vertex mask."""

import numpy as np
from math import sin, cos, exp


def spec(kind):
    old = kind == "Runner"
    return dict(
        id="runner_old" if old else "spitter_caustic",
        shape="Elder" if old else "Caustic",
        scale=1.45 if old else 1.2,
        dye=[0.49, 0.288, 0.77] if old else [0.23, 0.61, 0.72],
        scar=[0.92, 0.706, 0.436],
        growth=[0.25, 0.354, 0.065] if old else [0.33, 0.47, 0.105],
        resin=[0.55, 0.10, 0.95] if old else [0.12, 0.90, 0.72],
        emission=2.3 if old else 2.64,
        mask="Wear.a",
        color_slots=["Carapace", "Ivory", "Lining"],
    )


def sculpt(obj, params, lod):
    if not obj.data.shape_keys:
        obj.shape_key_add(name="Basis")
    target = obj.shape_key_add(name=params["shape"], from_mix=False)
    old = params["shape"] == "Elder"
    mask = obj.data.color_attributes["Wear"].data
    for v in obj.data.vertices:
        x, y, z = v.co
        group = obj.vertex_groups[max(v.groups, key=lambda a: a.weight).group].name
        wing = group.startswith("vane")
        s = 1 if y > 0 else -1
        # Damage at independent positions, carried through every pose.
        d = abs(
            x
            + 0.55 * z
            + 5 * sin(y * 0.26 + x * 0.05)
            + 1.4 * cos(z * 0.4)
            - (39 if old else 13)
        )
        g = abs(z + 0.64 * y - 5 * cos(x * 0.21) - (107 if old else 124))
        cut = max(exp(-((d / (3.5 + lod)) ** 2)), exp(-((g / (2.7 + lod)) ** 2)) * 0.94)
        island = (
            0.41 * sin(x * 0.124 + y * 0.115 + 0.31 * s)
            + 0.29 * cos(0.139 * z - 0.24 * y)
            + 0.24 * sin(0.38 * x + 0.173 * z)
            + 0.27 * cos(y * 0.36 - x * 0.49)
        )
        moss = min(1, max(0, (island + 0.19) * 1.32)) * min(1, max(0, (z - 62) / 46))
        mask[v.index].color[3] = 0.5 + 0.5 * (cut - (1 - cut) * moss)
        if not wing:
            continue
        a = min(1, max(0, (z - (103 if old else 101)) / (64 if old else 34)))
        if old:
            # Splayed, broken antler profile with a blunt forward lower spur.
            u = a**1.33
            dx = 18 * u
            dy = s * (63 * u + 4 * moss * a)
            dz = (
                (42 + 8 * s + 8 * sin(x * 0.117 + s)) * u + 3.1 * a * moss - 2 * cut * a
            )
        else:
            # A high triangular crest stands well behind the bell.
            u = a * min(1, max(0, (-x - 23) / 41))
            dx = -31 * u
            dy = s * (23 + 4 * sin(0.134 * x)) * u
            dz = (74 + 11 * s + 10 * cos(x * 0.152)) * u + 3.3 * u * moss - 2 * cut * u
        target.data[v.index].co = (x + dx, y + dy, z + dz)
    xyz = np.array([v.co[:] for v in target.data])
    if not lod:
        params["bounds_cm"] = [xyz.min(0).tolist(), xyz.max(0).tolist()]


def activate(obj, params, shade=True):
    for k in obj.data.shape_keys.key_blocks[1:]:
        k.value = float(k.name == params["shape"])
    if not shade:
        return
    for m in obj.data.materials:
        tree = m.node_tree
        nd = tree.nodes
        bs = nd["Principled BSDF"]
        name = m.name.split(".")[0].removeprefix("M_Husk_")
        if name == "Resin":
            # Use the same vein map. Retain the brightness variation of the amber.
            tex = next(n for n in nd if n.type == "SEPARATE_COLOR")
            mix = nd.new("ShaderNodeMixRGB")
            mix.blend_type = "MULTIPLY"
            mix.inputs[0].default_value = 1
            mix.inputs[1].default_value = (*params["resin"], 1)
            tree.links.new(tex.outputs[2], mix.inputs[2])
            for key in ["Base Color", "Emission Color"]:
                tree.links.new(mix.outputs[0], bs.inputs[key])
            bs.inputs["Emission Strength"].default_value = params["emission"]
            continue
        if name not in params["color_slots"]:
            continue
        color = nd["Dye"]
        color.inputs[2].default_value = (*params["dye"], 1)
        alpha = next(n for n in nd if n.type == "VERTEX_COLOR").outputs["Alpha"]
        rgb = color.outputs[0]
        for j, key in enumerate(["growth", "scar"]):
            weight = nd.new("ShaderNodeMath")
            weight.operation = "MULTIPLY_ADD"
            weight.use_clamp = True
            tree.links.new(alpha, weight.inputs[0])
            weight.inputs[1].default_value = (-2, 2)[j]
            weight.inputs[2].default_value = (1, -1)[j]
            mix = nd.new("ShaderNodeMixRGB")
            tree.links.new(weight.outputs[0], mix.inputs[0])
            tree.links.new(rgb, mix.inputs[1])
            mix.inputs[2].default_value = (*params[key], 1)
            rgb = mix.outputs[0]
            if j == 0:
                rough = nd.new("ShaderNodeMixRGB")
                tree.links.new(weight.outputs[0], rough.inputs[0])
                tree.links.new(
                    bs.inputs["Roughness"].links[0].from_socket, rough.inputs[1]
                )
                rough.inputs[2].default_value = (0.82, 0.82, 0.82, 1)
                tree.links.new(rough.outputs[0], bs.inputs["Roughness"])
        tree.links.new(rgb, bs.inputs["Base Color"])


def export_mesh(path, arm, obj):
    """Deduplicate identical per-corner normals without touching morph deltas."""
    from io_scene_fbx import export_fbx_bin as writer
    from delivery import fbx

    floats = writer.elem_data_single_float64_array
    ints = writer.elem_data_single_int32_array
    remap = {}

    def table(parent, key, data):
        if parent.id == b"LayerElementNormal" and key == b"Normals":
            rows = np.asarray(data).reshape(-1, 3)
            unique, idx = np.unique(rows, axis=0, return_inverse=True)
            idx = idx.ravel()
            assert np.array_equal(rows, unique[idx])
            remap[parent] = idx
            data = unique.ravel()
        return floats(parent, key, data)

    def indices(parent, key, data):
        if key == b"NormalsIndex" and parent in remap:
            data = remap.pop(parent)[data].astype(np.int32)
        return ints(parent, key, data)

    try:
        writer.elem_data_single_float64_array = table
        writer.elem_data_single_int32_array = indices
        fbx(path, [arm, obj], {"MESH", "ARMATURE"})
        assert not remap
    finally:
        writer.elem_data_single_float64_array = floats
        writer.elem_data_single_int32_array = ints
