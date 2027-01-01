"""Soft layers over low ground. Units in metres."""


def ground_fog(x, y, z, rx, ry, h, peak=0.064):
    m = shader("Low mist")
    coord = node("TexCoord").outputs["Generated"]
    dist = node("VectorMath", coord, (0.5, 0.5, 0.5))
    dist.operation = "DISTANCE"
    density = mul(
        remap(dist.outputs["Value"], 0.02, 0.5, peak, 0),
        remap(turbulence(260), 0.22, 0.72, 0.08, 1),
    )
    out = nt.nodes["Material Output"]
    haze = node("Emission", (0.62, 0.42, 0.29, 1), mul(density, 0.85))
    transparent = node("BsdfTransparent", op("SUBTRACT", 1, density))
    nt.links.new(
        node("AddShader", transparent.outputs[0], haze.outputs[0]).outputs[0],
        out.inputs[0],
    )
    vertices = []
    faces = []
    for j in range(7):
        a = (j - 3) / 3.2
        k = len(vertices)
        vertices.extend(
            [
                (i * rx * 100, (a + l * 0.21) * ry * 100, l * h * 100)
                for i, l in [(-1, -1), (1, -1), (1, 1), (-1, 1)]
            ]
        )
        faces.append((k, k + 1, k + 2, k + 3))
    ob = place(surface_mesh("Mist", vertices, faces, m), (x * 100, y * 100, z * 100))
    ob.visible_shadow = ob.visible_diffuse = ob.visible_glossy = False
