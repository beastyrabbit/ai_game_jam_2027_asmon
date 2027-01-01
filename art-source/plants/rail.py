"""86 cm floodwall test module, local X along wall, front faces -Y."""

import bmesh
from mathutils import Matrix


def painted(name, base, metal=0.72):
    m = surface(name, base)
    nt = m.node_tree
    bs = nt.nodes["Principled BSDF"]
    bs.inputs["Metallic"].default_value = metal
    coord = nt.nodes.new("ShaderNodeNewGeometry")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 0.135
    noise.inputs["Detail"].default_value = 8
    noise.inputs["Roughness"].default_value = 0.78
    nt.links.new(coord.outputs["Position"], noise.inputs[0])
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position = 0.22
    ramp.color_ramp.elements[0].color = (0.012, 0.011, 0.014, 1)
    ramp.color_ramp.elements[1].position = 0.82
    ramp.color_ramp.elements[1].color = (0.46, 0.38, 0.32, 1)
    for t, c in [
        (0.37, (0.135, 0.032, 0.009)),
        (0.412, (0.03, 0.024, 0.021)),
        (0.433, tuple(v * 0.35 for v in base)),
        (0.63, base),
    ]:
        ramp.color_ramp.elements.new(t).color = (*c, 1)
    nt.links.new(noise.outputs[0], ramp.inputs[0])
    nt.links.new(ramp.outputs[0], bs.inputs[0])
    nt.links.new(noise.outputs[0], bs.inputs["Roughness"])
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Distance"].default_value = 0.14
    nt.links.new(noise.outputs[0], bump.inputs["Height"])
    nt.links.new(bump.outputs[0], bs.inputs["Normal"])
    return m


def rail():
    iron = painted("Iron", (0.084, 0.092, 0.098))
    paint = painted("Enamel", (0.48, 0.44, 0.355), 0.42)
    red = painted("Primer", (0.48, 0.082, 0.022), 0.48)
    rubber = surface("Insulation", (0.009, 0.007, 0.008), 0.55)
    zinc = painted("Zinc", (0.45, 0.438, 0.399))
    glow = surface("Sodium", (1, 0.33, 0.041), 0.26, 12)
    mats = [iron, paint, red, rubber, zinc, glow]

    def make(kind):
        bm = bmesh.new()

        def finish(verts, m, w=0):
            edges = {e for v in verts for e in v.link_edges}
            for e in edges:
                for f in e.link_faces:
                    f.material_index = mats.index(m)
            if w:
                bmesh.ops.bevel(
                    bm,
                    geom=list(edges),
                    offset=w,
                    segments=2,
                    affect="EDGES",
                    clamp_overlap=True,
                )

        def panel(x, y, z, w, d, h, m, cut=0.1, bevel=0.13):
            r = w / 2
            s = h / 2
            corners = [
                (-r + cut, -s),
                (r - cut, -s),
                (r, -s + cut),
                (r, s - cut),
                (r - cut, s),
                (-r + cut, s),
                (-r, s - cut),
                (-r, -s + cut),
            ]
            v = [
                bm.verts.new((x + a, y + dy, z + b))
                for dy in (-d / 2, d / 2)
                for a, b in corners
            ]
            bm.faces.new(v[:8])
            bm.faces.new(v[8:][::-1])
            for i in range(8):
                j = (i + 1) % 8
                bm.faces.new([v[i], v[i + 8], v[j + 8], v[j]])
            finish(v, m, bevel)

        def rod(p, q, r, m, n=12, bevel=0):
            a, b = V(p), V(q)
            matrix = (
                Matrix.Translation((a + b) * 0.5)
                @ (b - a).to_track_quat("Z", "Y").to_matrix().to_4x4()
            )
            v = bmesh.ops.create_cone(
                bm,
                cap_ends=True,
                cap_tris=False,
                segments=n,
                radius1=r,
                radius2=r,
                depth=(b - a).length,
                matrix=matrix,
            )["verts"]
            finish(v, m, bevel)

        def bolt(x, z, y=-9):
            for r, d, m, n in [
                (1.48, 0.24, rubber, 16),
                (1.24, 0.47, zinc, 16),
                (0.94, 1.1, iron, 6),
                (0.48, 1.18, zinc, 10),
            ]:
                rod((x, y, z), (x, y - d, z), r, m, n, 0.06)

        if kind == "Beacon":
            for z, h, r, m in [
                (0, 2, 7, iron),
                (2, 2, 5.7, zinc),
                (4, 1, 6, iron),
                (5, 12, 4.35, glow),
                (17, 1, 6, iron),
                (18, 1, 5, zinc),
                (19, 1, 3.8, iron),
                (10, 0.43, 5.7, iron),
                (14, 0.35, 5.7, iron),
            ]:
                rod((0, 0, z), (0, 0, z + h), r, m, 32, 0.12)
            for i in range(9):
                a = tau * i / 9
                rod(
                    (5.32 * cos(a), 5.32 * sin(a), 4),
                    (5.32 * cos(a), 5.32 * sin(a), 18),
                    0.32,
                    iron,
                    8,
                )
        else:
            enamel = red if kind == "Rust" else paint
            panel(0, 0, 32, 85.8, 12, 64, iron, 1.3, 0.55)
            panel(0, -6, 32, 77, 2, 56, rubber, 5, 0.3)
            panel(0, -7, 32, 75, 2, 54, enamel, 4.5, 0.4)
            panel(0, -8, 32, 57, 1, 36, iron, 5)
            panel(0, -8.6, 32, 55, 0.8, 34, enamel, 4.7)
            for z in [22, 30, 38]:
                panel(0, -9, z, 43, 1, 3.4, rubber, 1.55)
                panel(0, -9.6, z + 0.6, 42, 1.25, 2, enamel, 0.91)
            for sign in (-1, 1):
                for z in (12, 32, 52):
                    bolt(33 * sign, z, -8)
                panel(40 * sign, -6, 32, 4, 5, 62, iron, 1, 0.45)
            for z in (3, 61):
                panel(0, -0.8, z, 85, 15, 4, iron, 1, 0.36)
                panel(0, -8.4, z, 81, 0.8, 0.86, zinc, 0.31)
            panel(-41, -1, 32, 7, 18, 66, iron, 1, 0.38)
            panel(-41, -10, 32, 4, 1.1, 54, red, 0.7)
            for z in (9, 55):
                bolt(-41, z, -10.6)
            rod((-43, 1, 65), (43, 1, 65), 1.25, zinc, 16)
            for x in (-35, 35):
                rod((x - 2, 1, 65), (x + 2, 1, 65), 1.75, iron)
            for z in (6.6, 9.3):
                rod((-43, -11, z), (43, -11, z), 1.12, rubber)
                for x in (-27, 27):
                    rod((x - 1, -11, z), (x + 1, -11, z), 1.43, zinc)
            for x in (-27, 27):
                panel(x, -9, 7.9, 3, 4, 7, iron, 0.45)
        mesh = bpy.data.meshes.new("Bank_" + kind)
        for m in mats:
            mesh.materials.append(m)
        bm.to_mesh(mesh)
        bm.free()
        assert not mesh.validate()
        print(mesh.name, len(mesh.loop_triangles))
        return mesh

    return [make(n) for n in ("Salt", "Rust", "Beacon")]


def bank_scene():
    # Keep one copy of each module in an editable centimetre scene.
    global surface

    def surface(name, rgb, rough=0.65, light=0):
        m = bpy.data.materials.new(name)
        m.use_nodes = True
        bs = m.node_tree.nodes["Principled BSDF"]
        bs.inputs["Base Color"].default_value = (*rgb, 1)
        bs.inputs["Roughness"].default_value = rough
        bs.inputs["Emission Color"].default_value = (*rgb, 1)
        bs.inputs["Emission Strength"].default_value = light
        return m

    for m, p in zip(rail(), [(-43, 0, 0), (43, 0, 0), (-43, -4, 65)]):
        link(m.name, m).location = p
    save_scene("Brustwehr.blend", (0, 0, 35), 235)
