"""Two translucent surfaces, amber interiors and a filament map for Silk."""

import bpy
import numpy as np
from coating import save
import surface

veil, capsule, larva, silk, core = range(7, 12)


def strands(out):
    # Four diverging families of pulled threads plus irregular cell boundaries.
    n = 1024
    y, x = np.indices((n, n), dtype=float) * (2 * np.pi / n)
    rng = np.random.default_rng(515)

    def wave(f):
        return (
            sum(
                np.sin(a * x + b * y + c) for a, b, c in rng.integers(-f, f + 1, (6, 3))
            )
            / 3
        )

    cloud = wave(6) + 0.4 * wave(16) + 0.19 * wave(39)
    u = x + 0.057 * wave(5) + 0.011 * wave(17)
    v = y + 0.067 * wave(5) + 0.013 * wave(19)
    veins = np.zeros_like(x)
    for i, (a, b) in enumerate(
        [(7, 15), (12, -11), (17, -3), (5, 30), (-19, 25), (24, 5)]
    ):
        q = a * u + b * v + 0.46 * wave(10)
        threads = np.exp(-np.square(np.sin(q / 2) / (0.046 + 0.006 * i)))
        veins = np.maximum(veins, threads * np.clip(0.52 + 0.53 * wave(5), 0.07, 1))
    cells = np.exp(-np.square((wave(13) + 0.14 * wave(23)) / 0.048))
    f = np.clip(veins + 0.48 * cells, 0, 1)
    return save(
        out,
        "T_Mater_Lace",
        np.stack((f, np.clip(0.45 + 0.27 * cloud, 0, 1), cells), -1),
    )


def materials(out):
    surface.stocks[0] = ("Ivory", (0.615, 0.579, 0.46), 0.361, 43)
    surface.stocks[1] = ("Horn", (0.177, 0.125, 0.074), 0.378, 23)
    surface.stocks[2] = ("Membrane", (0.073, 0.047, 0.034), 0.32, 20)
    mats = [surface.build(out, i) for i in range(7)]
    lace = strands(out)
    for i, name in enumerate(["Veil", "Capsule", "Larva", "Filament", "Heart"], 7):
        mat = bpy.data.materials.new("M_Mater_" + name)
        mats.append(mat)
        mat.use_nodes = True
        nd = mat.node_tree
        bs = nd.nodes["Principled BSDF"]
        bs.location = (740, 80)
        nd.nodes["Material Output"].location = (1130, 80)
        link = nd.links.new

        def node(kind, x, y):
            ob = nd.nodes.new("ShaderNode" + kind)
            ob.location = (x, y)
            return ob

        def put(sock, val):
            if isinstance(val, bpy.types.NodeSocket):
                link(val, sock)
            else:
                sock.default_value = val

        def setval(key, val):
            put(bs.inputs[key], val)

        def math(op, a, b, c, x, y):
            ob = node("Math", x, y)
            ob.operation = op
            for port, val in zip(ob.inputs, (a, b, c)):
                put(port, val)
            return ob.outputs[0]

        def linear(a, b, c, x, y):
            return math("MULTIPLY_ADD", a, b, c, x, y)

        def blend(f, a, b, x, y):
            ob = node("MixRGB", x, y)
            for port, val in zip(ob.inputs, (f, a, b)):
                put(port, val)
            return ob.outputs[0]

        if i in (veil, capsule):
            mat.surface_render_method = "DITHERED"
            tex = node("TexImage", -1250, 220)
            tex.image = lace
            channels = node("SeparateColor", -910, 290)
            link(tex.outputs[0], channels.inputs[0])
            fiber, cloud, cells = channels.outputs[:3]
            fres = node("LayerWeight", -910, -250)
            fres.inputs["Blend"].default_value = 0.36
            rim = fres.outputs["Facing"]
            bump = node("Bump", 325, -392)
            bump.inputs["Strength"].default_value = 0.23
            bump.inputs["Distance"].default_value = 0.65
            link(fiber, bump.inputs["Height"])
            setval("Normal", bump.outputs[0])
            setval("Roughness", linear(cloud, 0.19, 0.108, -265, -319))
            setval("Coat Weight", 0.48)
            setval("Coat Roughness", 0.12)
            if i == veil:
                opacity = linear(cloud, 0.285, 0.27, -665, -109)
                opacity = linear(fiber, 0.59, opacity, -439, -51)
                opacity = linear(rim, 0.59, opacity, -161, -51)
                tint = blend(
                    fiber, (0.118, 0.075, 0.043, 1), (0.85, 0.77, 0.57, 1), -212, 230
                )
                setval("Base Color", tint)
                setval("Alpha", opacity)
            else:
                attr = node("VertexColor", -925, 596)
                attr.layer_name = "Wear"
                illum = attr.outputs["Alpha"]
                body = blend(
                    illum, (0.054, 0.014, 0.004, 1), (1, 0.39, 0.009, 1), -603, 500
                )
                setval(
                    "Base Color", blend(rim, body, (0.52, 0.22, 0.053, 1), -250, 480)
                )
                setval("Alpha", linear(rim, 0.49, 0.52, -476, 70))
                setval("Emission Color", body)
                setval("Emission Strength", linear(illum, 1.95, 0.035, -214, -600))
        elif i == larva:
            setval("Base Color", (0.047, 0.012, 0.004, 1))
            setval("Roughness", 0.37)
        elif i == silk:
            setval("Base Color", (0.79, 0.707, 0.524, 1))
            setval("Roughness", 0.31)
            setval("Sheen Weight", 0.65)
        else:
            setval("Base Color", (0.74, 0.152, 0.004, 1))
            setval("Emission Color", (1.0, 0.32, 0.002, 1))
            setval("Emission Strength", 1.82)
            setval("Roughness", 0.29)
    return mats
