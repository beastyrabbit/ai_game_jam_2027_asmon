"""Non-blocking ceramic skins for the lower junction and the moving lift."""

from math import cos, pi, sin

import bpy
import common
from forms import steps
from metal import block, pipe
from service import rod


def materials(bank, specs, folder):
    for key, source, tint, relief in (
        ("Calcite", "Kalk", (1, 0.94, 0.82), 0.012),
        ("Seep", "Kalk", (1, 0.94, 0.82), 0.012),
        ("Jade", "Kalk", (0.067, 0.136, 0.155), 0.006),
        ("Flag", "Schiefer", (0.76, 0.87, 0.9), 0.016),
    ):
        name = "Ref_" + key
        m = bank[key] = common.material(name, tint)
        spec = specs[name] = {
            "base": "C_Sicker.png" if key == "Seep" else f"C_{source}.png",
            "control": f"H_{source}.png",
            "repeatM": 4,
            "tintLinear": tint,
            "bumpM": relief,
            "bumpStrength": 0.54,
            "metallic": 0,
        }
        nodes = m.node_tree.nodes
        link = m.node_tree.links.new
        bs = next(n for n in nodes if n.type == "BSDF_PRINCIPLED")
        for channel in ("base", "control"):
            tex = nodes.new("ShaderNodeTexImage")
            tex.image = bpy.data.images.load(str(folder / spec[channel]), check_existing=True)
            if channel == "base":
                mul = nodes.new("ShaderNodeVectorMath")
                mul.operation = "MULTIPLY"
                mul.inputs[1].default_value = tint
                link(tex.outputs[0], mul.inputs[0])
                link(mul.outputs[0], bs.inputs["Base Color"])
            else:
                tex.image.colorspace_settings.name = "Non-Color"
                rgb = nodes.new("ShaderNodeSeparateColor")
                link(tex.outputs[0], rgb.inputs[0])
                bump = nodes.new("ShaderNodeBump")
                bump.inputs["Strength"].default_value = 0.54
                bump.inputs["Distance"].default_value = relief
                link(rgb.outputs[0], bump.inputs["Height"])
                link(bump.outputs[0], bs.inputs["Normal"])
                link(rgb.outputs[1], bs.inputs["Roughness"])


def project(key, mesh):
    # Fit the mineral deposits to the real edge, even on reversed panels.
    uv = mesh.uv_layers.active.data
    for f in mesh.polygons:
        material = mesh.materials[f.material_index].name.split(".")[0]
        if material not in ("Ref_Calcite", "Ref_Seep", "Ref_Jade", "Ref_Flag"):
            continue
        for loop in f.loop_indices:
            x, y, z = mesh.vertices[mesh.loops[loop].vertex_index].co
            if key == "Riss" and abs(f.normal.z) > 0.42:
                uv[loop].uv = (0.5 + x/4, 0.5 + y/4)
            elif key == "Laufstein" and abs(f.normal.z) < 0.42:
                uv[loop].uv = ((x if abs(f.normal.y) > 0.6 else y) * 0.5, z * 0.5)
            elif key == "Laufstein":
                a, b = (x + 2) * 0.5, (y + 2) * 0.5
                if f.center.x < 0:
                    a = 1 - a
                if f.center.y < 0:
                    b = 1 - b
                uv[loop].uv = (a, b)
            elif key == "Blatt" and abs(f.normal.x) > 0.42:
                uv[loop].uv = (abs(y) / 2.50, 0.5 + z / 4.61)
            elif abs(f.normal.x) > 0.42:
                uv[loop].uv = (0.5 + y, 0.5 + z)
            else:
                uv[loop].uv = (0.5 + x, 0.5 + (y if abs(f.normal.z) > 0.6 else z))


def ribbon(p, material, side, back, front, curve, n):
    # Tapered cross sections from the recessed bed to a narrow chamfer.
    rows = []
    for t in steps(n):
        low, high, z = curve(t)
        lip = min((high - low) * 0.26, (front - back) * 0.28)
        rows.append(
            [
                (side * x, y, z)
                for x, y in (
                    (back, low),
                    (front - lip, low),
                    (front, low + lip),
                    (front, high - lip),
                    (front - lip, high),
                    (back, high),
                )
            ]
        )
    if p.lod == 2:
        rows = [[row[i] for i in (0, 2, 3, 5)] for row in rows]
    p.solid(rows, material)


def wall(p, crown, split=False, shaft=False):
    p.box("Jade", (0, 0, 0), (0.80, 1.001, 1.002))
    n = (12, 7, 3)[p.lod]
    for s in (-1, 1):
        block(
            p,
            "Seep" if split else "Calcite",
            (s * 0.422, 0, 0),
            (0.057, 0.946, 0.977),
            radius=0.016,
        )
        if not crown and not shaft:
            p.box("Jade", (s * 0.452, 0, -0.397), (0.071, 0.965, 0.204))
            p.box("Brass", (s * 0.479, 0, -0.29), (0.018, 0.954, 0.014))
            p.box("Casting", (s * 0.491, 0, -0.46), (0.018, 0.961, 0.037))
            if p.lod < 2:
                for j in range(3):
                    p.box("Brass", (s * 0.488, 0, -0.358 - j * 0.024), (0.008, 0.842, 0.004))
        elif crown:
            p.box("Jade", (s * 0.453, 0, 0.468), (0.063, 0.974, 0.058))
        for d in (-1, 1):
            # Two neighbouring half-fins form a single branching support.
            def edge(t):
                return 0.451 if shaft else 0.451 - (0.354 * t**4 if crown else 0.061 * (1 - t) ** 5)

            def span(t, d=d):
                e = edge(t)
                return (*sorted((d * e, d * 0.498)), t - 0.5)

            def fillet(t, d=d):
                e = edge(t)
                return (*sorted((d * (e - 0.014), d * (e - 0.006))), t - 0.5)

            ribbon(p, "Jade", s, 0.392, 0.491, span, n)
            ribbon(p, "Brass", s, 0.441, 0.467, fillet, n)
            if p.lod < 2:

                def inner(t, d=d):
                    e = 0.495 - 0.71 * (0.451 - edge(t))
                    return (*sorted((d * (e - 0.013), d * e)), t - 0.5)

                ribbon(p, "Calcite", s, 0.478, 0.5, inner, n)
                if not crown and not shaft:
                    for j in range(3):
                        h = 0.117 - j * 0.035
                        p.box(
                            "Brass",
                            (s * 0.453, d * (0.365 - j * 0.017), -0.264 + h / 2),
                            (0.009, 0.006, h),
                        )
            if not p.lod and not crown and not shaft:
                for j in range(2):
                    rod(
                        p,
                        "Bright",
                        (s * 0.483, d * (0.306 - 0.038 * j), -0.324),
                        (s * 0.496, d * (0.306 - 0.038 * j), -0.324),
                        0.012,
                        8,
                    )
        if split:
            roots(p, s)


def roots(p, s):
    # The tendrils share a knot under the cornice. Each fork starts
    # on its parent, with a folded flank and smaller capillary branches.
    for j in range((5, 4, 2)[p.lod]):
        line, sizes = [], []
        for t in steps((25, 16, 8)[p.lod]):
            a = 6 * t + 1.73 * j
            z = 0.465 - (0.89, 0.78, 0.59, 0.81, 0.55)[j] * t
            y = 0.15 - 0.012 * j + (-0.49, 0.13, -0.05, -0.29, 0.21)[j] * t
            y += (0.075 * sin(a) + 0.029 * sin(15 * t + j) + 0.012 * cos(32 * t + 2 * j)) * sin(
                pi * t
            ) ** 0.61
            x = s * (0.46 + 0.006 * cos(a * 3))
            line.append((x, y, z))
            sizes.append(
                0.0014 + (0.027 if j < 2 else 0.016) * (1 - t) ** 0.81 * (1 + 0.13 * sin(32 * t))
            )
        pipe(p, "Oxide" if j % 2 == 0 else "Grease", line, sizes, (9, 7, 5)[p.lod])
        if not p.lod:
            vein = [
                (x + s * r * 0.79, y + 0.45 * r * cos(i * 0.6), z)
                for i, ((x, y, z), r) in enumerate(zip(line, sizes, strict=True))
            ]
            pipe(p, "Burnt", vein, [r * 0.32 for r in sizes], 5)
        for k in range((4, 2, 0)[p.lod]):
            x, y, z = line[round(len(line) * (0.18 + 0.144 * k))]
            sign = (-1) ** (j + k)
            shoot, widths = [], []
            for t in steps(9 if not p.lod else 5):
                oy = sign * (0.146 * t + 0.027 * sin(6 * t + j) * t)
                oz = -(0.145 + 0.095 * abs(sin(j + k))) * t + 0.034 * sin(t * 4) * sign
                shoot.append((x - 0.006 * s * t, y + oy, z + oz))
                widths.append(0.001 + 0.008 * (1 - t))
            pipe(p, "Grease" if k % 2 else "Oxide", shoot, widths, 5)


def mount(p):
    # The cast cradle continues down to the plinth. Its back is inside the wall.
    def fin(t):
        return 0.069 + 0.191 * sin(pi * t) ** 1.37

    n = (20, 12, 6)[p.lod]
    ribbon(p, "Jade", 1, -0.098, -0.061, lambda t: (-fin(t), fin(t), 1.71 * t - 0.88), n)
    for d in (-1, 1):

        def rim(t, d=d):
            return (*sorted((d * fin(t), d * (fin(t) - 0.011))), 1.71 * t - 0.88)

        ribbon(p, "Brass", 1, -0.077, -0.049, rim, n)
        if p.lod < 2:
            for i in range(3):
                p.box(
                    "Brass",
                    (-0.059, d * (0.015 + 0.03 * i), 0.498),
                    (0.009, 0.012, 0.234 - i * 0.074),
                )


def flags(p):
    p.box("Jade", (0, 0, -0.177), (4, 4, 0.246))
    for x in (-1, 1):
        for y in (-1, 1):
            block(p, "Flag", (x, y, -0.043), (1.986, 1.986, 0.086), radius=0.019)
        for swap in range(2):
            pos = (1.926 * x, 0, -0.006)
            size = (0.016, 3.862, 0.013)
            p.box(
                "Brass",
                pos if swap else (0, pos[0], pos[2]),
                size if swap else (size[1], size[0], size[2]),
            )


def gate(p):
    """Two dark leaves in a carved mineral frame around the original beacon."""
    block(p, "Casting", (0, 0, 0), (0.76, 4.995, 4.596), radius=0.042)
    n = (24, 12, 6)[p.lod]
    for s in (-1, 1):
        for d in (-1, 1):
            block(p, "Jade", (0.402 * s, 1.249 * d, 0), (0.081, 2.453, 4.54), radius=0.029)

            def band(material, back, front, curve, d=d, s=s):
                def mirrored(t):
                    y, width, z = curve(t)
                    return (*sorted((d * y, d * (y + width))), z)

                ribbon(p, material, s, back, front, mirrored, n)

            def frame(t):
                return 2.273 - 0.86 * t**5 - 0.32 * (1 - t) ** 5

            band("Calcite", 0.421, 0.493, lambda t: (frame(t), 2.491 - frame(t), 4.576 * (t - 0.5)))
            band("Brass", 0.436, 0.474, lambda t: (frame(t) - 0.055, 0.033, 4.576 * (t - 0.5)))
            # The flutes fan out from the sill, then turn back towards the lintel.
            for j in range((3, 3, 2)[p.lod]):

                def flute(t, j=j):
                    return (
                        0.29 + 0.168 * j + (1.08 + 0.087 * j) * sin(1.02 * pi * t) ** 2 + 0.32 * t
                    )

                band(
                    "Calcite",
                    0.428,
                    0.476,
                    lambda t: (flute(t), 0.042 + 0.088 * t * t, 4.49 * (t - 0.5)),
                )
                if p.lod < 2:
                    band(
                        "Brass", 0.429, 0.457, lambda t: (flute(t) - 0.032, 0.016, 4.49 * (t - 0.5))
                    )

            def lens(t):
                return 0.059 + 0.368 * sin(pi * t) ** 1.55

            band("Casting", 0.433, 0.473, lambda t: (0.019, lens(t) + 0.018, 3.54 * t - 1.278))
            band("Brass", 0.448, 0.494, lambda t: (lens(t), 0.044, 3.54 * t - 1.278))
            band("Jade", 0.466, 0.489, lambda t: (0.02, lens(t) - 0.032, 3.54 * t - 1.278))
            band(
                "Brass",
                0.483,
                0.497,
                lambda t: (0.049 + 0.075 * sin(pi * t), 0.019, 1.906 * t - 0.213),
            )
            p.box("Brass", (0.456 * s, 0.036 * d, -1.733), (0.054, 0.021, 1.096))
            if p.lod < 2:
                for j in range(5):
                    z = -2.103 + j * 0.077
                    p.box("Brass", (0.492 * s, 2.32 * d, z), (0.012, 0.18 - 0.025 * j, 0.021))
        block(p, "Casting", (0.464 * s, 0, 0.74), (0.063, 0.106, 1.152), radius=0.01)
        block(p, "Ice", (0.497 * s, 0, 0.74), (0.006, 0.085, 1.088))
