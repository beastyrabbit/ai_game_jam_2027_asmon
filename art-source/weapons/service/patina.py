"""One shared abrasion mask and the existing Stock01 material tiles. Linear data."""

from pathlib import Path
import numpy as np
import bpy
import hardkit as h
import arsenal
from coating import packed, save
from stock import RECIPES

tiles = {
    h.CREAM: ("Ceramic", 1),
    h.DARK: ("Rubber", 1),
    h.STEEL: ("Steel", 0.77),
    h.RED: ("Paint", (0.52, 0.087, 0.078)),
    h.EDGE: ("Steel", 1.94),
    h.GLASS: ("Visor", 1),
    arsenal.BRASS: ("Brass", 1.29),
    arsenal.LEATHER: ("Hide", 1),
}
root = Path(__file__).resolve().parents[2] / "export/spare/helmet01-stock"


def scratches(out):
    n = 512
    y, x = np.indices((n, n)) / n
    rng = np.random.default_rng(152)

    def noise(s):
        a = rng.standard_normal((s, s))
        j, i = (y * s).astype(int), (x * s).astype(int)
        v, u = y * s - j, x * s - i
        return (a[j, i] * (1 - u) + a[j, (i + 1) % s] * u) * (1 - v) + (
            a[(j + 1) % s, i] * (1 - u) + a[(j + 1) % s, (i + 1) % s] * u
        ) * v

    chips = np.clip(
        0.42
        + 0.33 * noise(13)
        + 0.18 * noise(45)
        + 0.13 * noise(124)
        + 0.08 * noise(n),
        0,
        1,
    )
    rub = np.clip(0.54 + 0.24 * noise(7) + 0.09 * noise(42), 0, 1)
    lines = np.zeros((n, n))
    for j in range(143):
        cx, cy = rng.integers(n, size=2)
        q = rng.normal(0.12, 0.48)
        length = rng.uniform(2, 33)
        size = int(length * 1.6) + 2
        u, v = np.meshgrid(np.arange(-size, size), np.arange(-size, size))
        dist = (v * np.cos(q) - u * np.sin(q)) / rng.uniform(0.36, 1.12)
        z = np.exp(-(dist**2) - (u * u + v * v) / length**2) * rng.uniform(0.2, 0.94)
        k = (v + cy) % n, (u + cx) % n
        lines[k] = np.maximum(lines[k], z)
    return save(out, "T_Service_Wear", np.stack((chips, rub, lines), -1))


def material(idx, wear):
    name, tint = tiles[idx]
    mat = bpy.data.materials.new("M_Service_" + str(idx) + "_" + name)
    mat.use_nodes = True
    nd = mat.node_tree
    bs = nd.nodes["Principled BSDF"]
    bs.location = (1080, 180)
    nd.nodes["Material Output"].location = (1420, 180)

    def node(typ, x, y):
        a = nd.nodes.new("ShaderNode" + typ)
        a.location = (x, y)
        return a

    def put(sock, v):
        if isinstance(v, bpy.types.NodeSocket):
            nd.links.new(v, sock)
        else:
            sock.default_value = v

    def math(op, a, b, x, y, clamp=False):
        t = node("Math", x, y)
        t.operation = op
        t.use_clamp = clamp
        put(t.inputs[0], a)
        put(t.inputs[1], b)
        return t.outputs[0]

    def blend(op, f, a, b, x, y):
        t = node("MixRGB", x, y)
        t.blend_type = op
        for port, arg in zip(t.inputs, [f, a, b]):
            put(port, arg)
        return t.outputs[0]

    def channels(sock, x, y):
        k = node("SeparateColor", x, y)
        put(k.inputs[0], sock)
        return k.outputs[:3]

    def tex(image, x, y):
        t = node("TexImage", x, y)
        t.image = image
        return t

    maps = []
    for i, k in enumerate(["C", "N", "ORM"]):
        key = "T_Stock_" + name + "_" + k + ".png"
        img = bpy.data.images.get(key)
        if img is None:
            img = bpy.data.images.load(str(root / key))
            img.colorspace_settings.name = "Non-Color"
            if k == "N":
                rgba = np.empty(len(img.pixels), "f")
                img.pixels.foreach_get(rgba)
                rgba[1::4] = 1 - rgba[1::4]
                img.pixels.foreach_set(rgba)
                img.update()
            packed(img)
            img.filepath_raw = "//" + key
            for pf in img.packed_files:
                pf.filepath = img.filepath_raw
        maps.append(tex(img, -1430, 790 - 340 * i).outputs[0])
    uv = node("UVMap", -1690, -330)
    uv.uv_map = "Scuffs"
    marks = tex(wear, -1430, -260)
    put(marks.inputs[0], uv.outputs[0])
    chip, rub, line = channels(marks.outputs[0], -1110, -307)
    ao, rough, metal = channels(maps[2], -1090, 48)
    mask = node("VertexColor", -1370, -701)
    mask.layer_name = "Contact"
    edge, dirt, contact = channels(mask.outputs[0], -1090, -665)
    abrasion = math(
        "ADD",
        math("MULTIPLY", edge, chip, -787, -318),
        math("MULTIPLY", rub, contact, -787, -520),
        -565,
        -333,
    )
    flake = math(
        "MULTIPLY", math("SUBTRACT", chip, 0.85, -740, -890), 3.7, -520, -880, True
    )
    grazes = math("ADD", flake, line, -342, -826, True)
    damage = math("ADD", abrasion, grazes, -374, -363, True)
    loss = math("MULTIPLY", dirt, rub, -571, -645)
    shade = math("SUBTRACT", ao, loss, -275, -622, True)
    tint = np.broadcast_to(tint, (3,))
    base = blend("MULTIPLY", 1, maps[0], (*tint, 1), -759, 767)
    worn = (
        (0.38, 0.349, 0.29, 1)
        if name in ("Paint", "Steel")
        else (*np.minimum(np.array(RECIPES[name][0]) * 1.75, 1), 1)
    )
    col = blend("MIX", damage, base, worn, -285, 738)
    put(bs.inputs["Base Color"], blend("MULTIPLY", 1, col, shade, 75, 728))
    if name == "Paint":
        metal = damage
    put(bs.inputs["Metallic"], metal)
    polished = math("MULTIPLY", damage, 0.24, 109, -270)
    put(
        bs.inputs["Roughness"],
        math(
            "MAXIMUM",
            0.46 if name == "Visor" else 0.62,
            math("SUBTRACT", rough, polished, 410, -264),
            646,
            -230,
        ),
    )
    normal = node("NormalMap", -742, 404)
    put(normal.inputs["Color"], maps[1])
    put(normal.inputs["Strength"], 0.65)
    bump = node("Bump", 685, -501)
    bump.invert = True
    put(bump.inputs["Strength"], 0.38)
    put(bump.inputs["Distance"], 0.019)
    put(bump.inputs["Normal"], normal.outputs[0])
    put(bump.inputs["Height"], line)
    put(bs.inputs["Normal"], bump.outputs[0])
    return mat


def coat(o, library):
    mesh = o.data
    slots = [int(m.name[4:].split(".")[0]) for m in mesh.materials]
    for i, k in enumerate(slots):
        mesh.materials[i] = library[k]
    p = np.array([v.co[:] for v in mesh.vertices])
    uv = np.empty((len(mesh.loops), 2), "f")
    uv2 = np.empty_like(uv)
    attr = np.ones((len(mesh.loops), 4), "f")
    for f in mesh.polygons:
        k = slots[f.material_index]
        ids = list(f.loop_indices)
        q = p[list(f.vertices)]
        axes = sorted(np.argsort(np.abs(f.normal[:]))[:2])
        plane = q[:, axes]
        uv[ids] = plane / RECIPES[tiles[k][0]][1]
        uv2[ids] = plane / 11.7 + [0.02, 0.16]
        width = f.area / max(0.001, np.linalg.norm(np.ptp(plane, axis=0)))
        bevel = max(0, 1 - width / 0.27) * (0.48 if k == h.DARK else 0.96)
        x, y, z = q.T
        contact = 0.18 * np.exp(-(((x - 2) / 11) ** 2)) + 0.18 * np.exp(
            -(((x - 33) / 9) ** 2)
        )
        attr[ids, 0] = bevel
        attr[ids, 1] = 0.16 + 0.41 * np.clip(-f.normal.z, 0, 1)
        attr[ids, 2] = contact + 0.08 * np.cos(x * 0.44 + z * 0.31) ** 2
    mesh.uv_layers.new(name="Stock").data.foreach_set("uv", uv.ravel())
    mesh.uv_layers.new(name="Scuffs").data.foreach_set("uv", uv2.ravel())
    mesh.color_attributes.new(
        name="Contact", type="FLOAT_COLOR", domain="CORNER"
    ).data.foreach_set("color", attr.ravel())
    mesh.update()
