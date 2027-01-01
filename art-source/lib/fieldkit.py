"""Shared worn ceramic, steel and rubber atlas for equipment and armour."""

import os
import bpy
import numpy as np
import hardkit as h

# sRGB, roughness, metallic
SWATCHES = [
    ((202, 181, 152), 0.55, 0.09),
    ((84, 78, 73), 0.46, 0.75),
    ((43, 40, 39), 0.72, 0.24),
    ((126, 37, 33), 0.57, 0.14),
    ((151, 139, 125), 0.37, 0.78),
    ((19, 22, 28), 0.19, 0.66),
]
SIZE = 256


def swatch(k):
    rng = np.random.default_rng(128 + k)
    c, rough, metal = SWATCHES[k % 6]
    y, x = np.mgrid[:SIZE, :SIZE]

    def noise(s):
        a = rng.standard_normal((SIZE // s + 2, SIZE // s + 2))
        u, v = x // s, y // s
        f, g = (x % s) / s, (y % s) / s
        return (a[v, u] * (1 - f) + a[v, u + 1] * f) * (1 - g) + (a[v + 1, u] * (1 - f) + a[v + 1, u + 1] * f) * g

    grain = noise(1)
    grit = noise(3)
    cloud = noise(64) * 0.6 + noise(17) * 0.4 + noise(7) * 0.22
    # Short gouges. A bright lip catches light beside each dark cut.
    gouge = np.zeros_like(grain)
    for _ in range(94):
        u, v = rng.integers(0, SIZE, 2)
        a = rng.uniform(-2.7, 0.3)
        n = int(rng.exponential(10)) + 2
        t = np.arange(n)
        gouge[(v + np.sin(a) * t).astype(int) % SIZE, (u + np.cos(a) * t).astype(int) % SIZE] = rng.uniform(0.24, 1)
    score = cloud * 0.73 + grit * 0.48 + grain * 0.19 + gouge * 1.18
    edge = k >= 6
    chip = np.clip((score - (0.06 if edge else 1.21)) * 4, 0, 1)
    if k % 6 == h.GLASS:
        chip *= 0
        gouge *= 0.04
        cloud *= 0.27
        grain *= 0.07
        grit *= 0.03
    fade = 1 + 0.168 * cloud + 0.05 * grain + 0.05 * grit - 0.27 * gouge + 0.19 * np.roll(gouge, 1, 0)
    base = fade[..., None] * np.asarray(c)
    exposed = np.array([136, 125, 109]) if edge else np.array([63, 55, 49])
    bare = exposed * (1 + grain * 0.14 + cloud * 0.19)[..., None]
    col = (base * (1 - chip[..., None]) + bare * chip[..., None]) / 255
    height = 0.017 * grain + 0.037 * grit + 0.19 * cloud - 0.37 * chip - 0.31 * gouge
    dv, du = np.gradient(height)
    n = np.stack([-du, -dv, np.ones_like(du)], -1)
    n = 0.5 + 0.5 * n / np.linalg.norm(n, axis=2, keepdims=True)
    mask = np.stack(
        [1 - chip * 0.16, rough + 0.07 * grain + 0.12 * cloud - 0.11 * chip, metal + (0.81 - metal) * chip], -1
    )
    return np.clip(np.concatenate([col, n, mask], axis=2), 0, 1).astype("f")


def image(name, rgb, color=False):
    height, width = rgb.shape[:2]
    i = bpy.data.images.new(name, width, height, alpha=False)
    i.colorspace_settings.name = "sRGB" if color else "Non-Color"
    rgba = np.ones((height, width, 4), "f")
    rgba[:, :, :3] = rgb
    i.pixels.foreach_set(rgba.ravel())
    i.update()
    return i


def surface(out):
    os.makedirs(out, exist_ok=True)
    atlas = np.concatenate([np.concatenate([swatch(k) for k in range(i, i + 4)], 1) for i in range(0, 12, 4)])
    # Square power of two, mirrored border row for streaming and mipmaps.
    atlas = np.concatenate((atlas, atlas[-SIZE:][::-1]), 0)
    return atlas_material(out, atlas, "Field")


def atlas_material(out, atlas, name):
    """Save base colour, tangent normal and occlusion/roughness/metallic maps."""
    os.makedirs(out, exist_ok=True)
    mat = bpy.data.materials.new("M_" + name)
    mat.use_nodes = True
    tree = mat.node_tree
    link = tree.links.new
    node = tree.nodes.new
    bs = tree.nodes["Principled BSDF"]
    for ix, key in enumerate(["D", "N", "ORM"]):
        a = atlas[..., ix * 3 : ix * 3 + 3]
        img = image("T_" + name + "_" + key, a, ix == 0)
        img.file_format = "PNG"
        img.filepath_raw = os.path.abspath(os.path.join(out, img.name + ".png"))
        if ix == 1:
            # Blender uses Y+, Unreal Y-.
            dx = image("DirectX", a * [1, -1, 1] + [0, 1, 0])
            dx.file_format = "PNG"
            dx.filepath_raw = img.filepath_raw
            dx.save()
            bpy.data.images.remove(dx)
        else:
            img.save()
        img.pack()
        img.filepath_raw = "//" + img.name + ".png"
        for pf in img.packed_files:
            pf.filepath = img.filepath_raw
        t = node("ShaderNodeTexImage")
        t.location = (-720, 300 - ix * 340)
        t.image = img
        if ix == 0:
            link(t.outputs[0], bs.inputs["Base Color"])
        elif ix == 1:
            nm = node("ShaderNodeNormalMap")
            nm.location = (-350, -90)
            link(t.outputs[0], nm.inputs["Color"])
            link(nm.outputs[0], bs.inputs["Normal"])
        else:
            sp = node("ShaderNodeSeparateColor")
            sp.location = (-350, -310)
            link(t.outputs[0], sp.inputs[0])
            link(sp.outputs[1], bs.inputs["Roughness"])
            link(sp.outputs[2], bs.inputs["Metallic"])
    return mat


def coat(ob, mat):
    """Reuse the swatches at different offsets. Narrow bevels wear through first."""
    me = ob.data
    uv = me.uv_layers.new(name="UVMap")
    raw = [int(m.name[4:].split(".")[0]) for m in me.materials]
    result = np.empty((len(me.loops), 2), "f")
    coords = np.array([v.co[:] for v in me.vertices])
    for f in me.polygons:
        k = raw[f.material_index]
        points = coords[list(f.vertices)]
        normal = np.abs(f.normal[:])
        keep = np.argsort(normal)[:2]
        q = points[:, sorted(keep)]
        low = q.min(0)
        delta = q.max(0) - low
        width = f.area / max(np.linalg.norm(delta), 0.001)
        if width < 0.56 and k != h.GLASS and (normal.max() < 0.98 or k in (0, 1, 3, 4)):
            k += 6
        span = max(delta.max(), 12)
        scale = 0.92 / span
        off = (0.5 + 0.47 * np.sin(low * 7.3 + f.index)) * (0.94 - delta * scale)
        result[list(f.loop_indices)] = (np.array([k % 4, k // 4]) + 0.03 + off + (q - low) * scale) / 4
    uv.data.foreach_set("uv", result.ravel())
    me.materials.clear()
    me.materials.append(mat)
    me.update()


def gauge(name, corners, color):
    """Continuous UV0, U increases with fill. One isolated slot even at the last LOD."""
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(
        [v for face in corners for v in face], [], [list(range(4 * i, 4 * i + 4)) for i in range(len(corners))]
    )
    uv = mesh.uv_layers.new(name="UVMap")
    uv.data.foreach_set("uv", [0, 0, 1, 0, 1, 1, 0, 1] * len(corners))
    ob = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(ob)
    m = bpy.data.materials.new("M_" + name)
    mesh.materials.append(m)
    m.use_nodes = True
    nd = m.node_tree.nodes
    link = m.node_tree.links.new
    bs = nd["Principled BSDF"]
    bs.inputs["Base Color"].default_value = (0.009, 0.008, 0.009, 1)
    bs.inputs["Roughness"].default_value = 0.31
    bs.inputs["Emission Color"].default_value = (*color, 1)
    uvnode = nd.new("ShaderNodeTexCoord")
    split = nd.new("ShaderNodeSeparateXYZ")
    test = nd.new("ShaderNodeMath")
    test.operation = "LESS_THAN"
    gain = nd.new("ShaderNodeMath")
    gain.operation = "MULTIPLY"
    noise = nd.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 7
    noise.inputs["Detail"].default_value = 5
    noise.inputs["Distortion"].default_value = 1.6
    noise.location = (-850, -400)
    flame = nd.new("ShaderNodeValToRGB")
    flame.location = (-460, -480)
    ramp = flame.color_ramp
    ramp.elements[0].position = 0.31
    ramp.elements[0].color = (*[x * 0.07 for x in color], 1)
    ramp.elements[1].position = 0.72
    ramp.elements[1].color = (*[x * 3 for x in color], 1)
    ramp.elements.new(0.49).color = (*color, 1)
    link(uvnode.outputs["UV"], noise.inputs["Vector"])
    link(noise.outputs["Fac"], flame.inputs[0])
    link(flame.outputs[0], bs.inputs["Emission Color"])
    gain.inputs[1].default_value = 2.4
    fill = nd.new("ShaderNodeValue")
    fill.name = fill.label = "Fill"
    fill.outputs[0].default_value = 0
    for i, n in enumerate([uvnode, split, fill, test, gain]):
        n.location = (-1060 + i * 190, 120 if i != 2 else -130)
    link(uvnode.outputs["UV"], split.inputs[0])
    link(split.outputs[0], test.inputs[0])
    link(fill.outputs[0], test.inputs[1])
    link(test.outputs[0], gain.inputs[0])
    link(gain.outputs[0], bs.inputs["Emission Strength"])
    return ob
