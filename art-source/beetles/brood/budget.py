"""Material overrides only. Keep the four meshes and all animal actions intact."""

from pathlib import Path
import json
import sys
import bpy
import numpy as np

here = Path(__file__).resolve().parent
sys.path[:0] = [
    str(here),
    str(here.parents[1] / "lib"),
    str(here.parents[1] / "soldiers/helmet01"),
]
import anatomy
import sculpt
import coating
import glaze


def project(out, mesh):
    """Trace inward from the membrane. Store the nearest yolk and its shading."""
    anatomy.assemble()
    assert len(anatomy.eggs) == 178
    (i,) = [i for i, p in enumerate(sculpt.panels) if p[2] == glaze.veil]
    offset = np.mod([0.3381 * i, 0.613 * i], 1)
    first = next(p for p in mesh.polygons if p.material_index == glaze.veil)
    assert np.allclose(mesh.uv_layers[0].data[first.loop_start].uv, offset)
    n = 512
    a = (np.arange(n) + 0.5) * (2 * np.pi / n)
    t = ((np.arange(n) + 0.5) / n - 0.5) * (np.pi - 0.0002)
    a, t = np.meshgrid(a, t)
    unit = np.stack([np.sin(t), np.cos(t) * np.sin(a), np.cos(t) * np.cos(a)], -1)
    p = unit * anatomy.radii
    d = -sculpt.norm(unit / anatomy.radii)
    dist = np.full(a.shape, np.inf)
    shade = np.zeros_like(a)
    for center, r in anatomy.eggs:
        delta = center - anatomy.center - p
        near = np.einsum("ijk,ijk->ij", delta, d)
        h = r * r - np.einsum("ijk,ijk->ij", delta, delta) + near * near
        k = near - np.sqrt(np.maximum(h, 0))
        take = (h > 0) & (k > 0) & (k < dist)
        dist[take] = k[take]
        dz = (d[..., 2][take] * k[take] - delta[..., 2][take]) / r
        wear = 0.025 + 0.83 * np.clip((0.55 - dz) * 0.81, 0, 1) ** 1.5
        facing = np.sqrt(h[take]) / r
        shade[take] = (
            (0.32 + 0.67 * wear)
            * (0.07 + 0.93 * facing**1.25)
            * (0.23 + 0.77 * np.exp(-k[take] / 145))
        )
    image = coating.save(out, "T_Mater_Clutch", np.repeat(shade[..., None], 3, axis=-1))
    return image, offset


def set_input(sock, value):
    for link in list(sock.links):
        sock.id_data.links.remove(link)
    if isinstance(value, bpy.types.NodeSocket):
        sock.id_data.links.new(value, sock)
    else:
        sock.default_value = value


def build(out, ob):
    old = list(ob.data.materials)
    image, offset = project(out, ob.data)
    one = old.copy()
    for i, mat in enumerate(old):
        bs = mat.node_tree.nodes["Principled BSDF"]
        tx = bs.inputs["Transmission Weight"]
        if tx.is_linked or tx.default_value or i in (glaze.capsule, glaze.veil):
            one[i] = mat.copy()
            one[i].name = mat.name + ("_Solid" if i != glaze.veil else "_Front")
            bs = one[i].node_tree.nodes["Principled BSDF"]
            set_input(bs.inputs["Transmission Weight"], 0)
            if i == glaze.capsule:
                set_input(bs.inputs["Alpha"], 1)
                tree = one[i].node_tree
                strength = bs.inputs["Emission Strength"].links[0].from_node
                strength.inputs[1].default_value = 1.21
                strength.inputs[2].default_value = 0.42
                set_input(
                    bs.inputs["Emission Color"],
                    bs.inputs["Base Color"].links[0].from_socket,
                )
            if i == glaze.veil:
                one[i].use_backface_culling = True
                tree = one[i].node_tree
                geom = tree.nodes.new("ShaderNodeNewGeometry")
                geom.location = (-180, -620)
                gate = tree.nodes.new("ShaderNodeMixRGB")
                gate.location = (375, -60)
                set_input(gate.inputs[0], geom.outputs["Backfacing"])
                set_input(gate.inputs[1], bs.inputs["Alpha"].links[0].from_socket)
                set_input(gate.inputs[2], (0, 0, 0, 1))
                set_input(bs.inputs["Alpha"], gate.outputs[0])
    solid = one.copy()
    mat = solid[glaze.veil] = old[glaze.veil].copy()
    mat.name = "M_Mater_Veil_Baked"
    mat.use_backface_culling = True
    tree = mat.node_tree
    bs = tree.nodes["Principled BSDF"]
    opacity = bs.inputs["Alpha"].links[0].from_socket
    set_input(bs.inputs["Alpha"], 1)

    def op(kind, x, y, *args):
        ob = tree.nodes.new("ShaderNode" + kind)
        ob.location = (x, y)
        for sock, val in zip(ob.inputs, args):
            set_input(sock, val)
        return ob

    uv = op("TexCoord", -1230, 850).outputs["UV"]
    add = op("VectorMath", -965, 850, uv, (-offset[0], -offset[1], 0))
    scale = op("VectorMath", -745, 850, add.outputs[0], (0.5, 0.5, 1))
    scale.operation = "MULTIPLY"
    bake = op("TexImage", -510, 850, scale.outputs[0])
    bake.image = image
    atten = op("Math", 57, 787, 1, opacity)
    atten.operation = "SUBTRACT"
    atten.use_clamp = True
    light = op("Math", 300, 740, atten.outputs[0], bake.outputs[0])
    light.operation = "MULTIPLY"
    eggs = op(
        "MixRGB",
        -200,
        560,
        bake.outputs[0],
        (0.038, 0.015, 0.008, 1),
        (0.73, 0.21, 0.028, 1),
    )
    tint = op(
        "MixRGB",
        175,
        341,
        opacity,
        eggs.outputs[0],
        bs.inputs["Base Color"].links[0].from_socket,
    )
    set_input(bs.inputs["Base Color"], tint.outputs[0])
    set_input(bs.inputs["Emission Color"], (2.1, 0.71, 0.06, 1))
    set_input(bs.inputs["Emission Strength"], light.outputs[0])
    overrides = {}
    library = set()
    for key, mats, expected in [("front", one, [7]), ("baked", solid, [])]:
        alpha = []
        overrides[key] = {}
        for i, m in enumerate(mats):
            bs = m.node_tree.nodes["Principled BSDF"]
            tx = bs.inputs["Transmission Weight"]
            assert not tx.is_linked and tx.default_value == 0
            inp = bs.inputs["Alpha"]
            if inp.is_linked or inp.default_value != 1:
                alpha.append(i)
            if m != old[i]:
                overrides[key][old[i].name] = m.name
                library.add(m)
        assert alpha == expected
    bpy.data.libraries.write(
        str(out / "MaterBudget.blend"), library, fake_user=True, compress=True
    )
    spec = dict(
        meshes="SK_Mater_LOD[0-3]",
        slots=[m.name for m in old],
        overrides=overrides,
        defaults=dict(blend="Opaque", transmission=0),
        M_Mater_Veil_Front=dict(
            blend="Translucent",
            two_sided=False,
            opacity="saturate(0.27 + 0.285*Lace.g + 0.59*Lace.r + 0.59*rim)",
        ),
        M_Mater_Capsule_Solid=dict(
            base="lerp(lerp((0.054,0.014,0.004),(1,0.39,0.009),Wear.a),(0.52,0.22,0.053),rim)",
            emissive="base * (0.42 + 1.21*Wear.a)",
        ),
        M_Mater_Veil_Baked=dict(
            two_sided=False,
            texture="T_Mater_Clutch.png",
            srgb=False,
            channel="R",
            address="wrap",
            ue_uv0_scale=0.5,
            ue_uv0_add=[-offset[0] / 2, (1 + offset[1]) / 2],
            base="lerp(lerp((0.038,0.015,0.008),(0.73,0.21,0.028),Clutch.r),Veil.base,Front.opacity)",
            emissive="(2.1,0.71,0.06) * Clutch.r * (1-Front.opacity)",
        ),
        rim="1 - pow(saturate(abs(dot(N,V))),0.72)",
        Veil=dict(
            base="lerp((0.118,0.075,0.043),(0.85,0.77,0.57),Lace.r)",
            roughness="0.108 + 0.19*Lace.g",
            coat=0.48,
            coat_roughness=0.12,
        ),
        Lace="T_Mater_Lace at original UV0, linear",
    )
    (out / "MaterBudget.json").write_text(json.dumps(spec, indent=2) + "\n")
    return dict(original=old, front=one, baked=solid)
