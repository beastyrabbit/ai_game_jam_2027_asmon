"""Surface samples derived from three CC0 photos. See modelle/ki-und-assets.md."""

from pathlib import Path
import bpy
import numpy as np
import fieldkit

CLOTH, LEATHER = 6, 7
SIZE = 256
TINTS = {"Ochre": (0.94, 0.52, 0.085), "Bronze": (0.49, 0.32, 0.13), "Skin": (2.54, 2.04, 1.74)}
MASK = "FinishMask"
RUST = (0.875, 0.218, 0.061)
MIXED = {"110": RUST, "101": (0.049, 0.084, 0.183), "011": (0.114, 0.27, 0.68), "111": (1, 0.21, 0.023)}
EMISSION = {"111": (2.05, 0.29, 0.021)}
# Original material -> (tile, RGB palette bits). Alpha always chooses wear.
PALETTE = {
    "A03": {3: (0, "110")},
    "A07H": {0: (0, "101"), 4: (4, "100")},
    "A07L": {0: (0, "101"), 4: (4, "100"), 3: (0, "011")},
    "A11H": {0: (4, "110"), 3: (0, "111")},
}
LAYOUT = {
    "pixels": SIZE * 4,
    "tile_pixels": SIZE,
    "tiles": ["ceramic", "steel", "rubber", "oxide", "trim", "glass", "cloth", "leather"],
    "corner_mask": MASK,
    "rivet_tile": 13,
    "rgba": [*TINTS, "wear"],
    "worn_uv_offset_ue": [0, -0.5],
}
FINISHES = [
    ((207, 181, 155), 0.48, 0.055),
    ((90, 79, 69), 0.49, 0.72),
    ((44, 39, 36), 0.64, 0.19),
    ((135, 46, 36), 0.48, 0.16),
    ((168, 143, 112), 0.35, 0.8),
    ((22, 26, 32), 0.15, 0.62),
    ((59, 50, 45), 0.87, 0),
    ((85, 62, 47), 0.72, 0.025),
]


def relief(key):
    path = Path(__file__).parent / "surface" / (key + ".jpg")
    image = bpy.data.images.load(str(path))
    image.colorspace_settings.name = "Non-Color"
    image.scale(SIZE, SIZE)
    pixels = np.empty(SIZE * SIZE * 4, "f")
    image.pixels.foreach_get(pixels)
    bpy.data.images.remove(image)
    lum = pixels.reshape(SIZE, SIZE, 4)[:, :, :3].mean(2)
    # Crossfade each photographic seam into an offset of the same sample.
    weight = np.sin(np.pi * np.arange(SIZE) / SIZE) ** 2
    for axis, blend in enumerate([weight[:, None], weight[None, :]]):
        lum = lum * blend + np.roll(lum, SIZE // 2, axis) * (1 - blend)
    return np.clip((lum - lum.mean()) / lum.std(), -5, 4)


def patch(idx, photos):
    k, edge = idx % 8, idx >= 8
    rgb, rough, metal = FINISHES[k]
    rng = np.random.default_rng(358 + idx)
    photo = np.roll(photos.get(k, photos[0]), (idx * 81, idx * 31), (0, 1))
    y, x = np.indices((SIZE, SIZE))

    def noise(s):
        count = SIZE // s
        grid = rng.standard_normal((count, count))
        u, v = x // s, y // s
        a, b = x % s / s, y % s / s
        u1, v1 = (u + 1) % count, (v + 1) % count
        return (grid[v, u] * (1 - a) + grid[v, u1] * a) * (1 - b) + (
            grid[v1, u] * (1 - a) + grid[v1, u1] * a
        ) * b

    cloud = 0.65 * noise(32) + 0.34 * noise(16) + 0.32 * noise(4)
    pits = noise(2) * 0.65 + noise(1) * 0.36
    scratch = np.zeros_like(photo)
    for _ in range(46 if edge else 3):
        start, end = rng.integers(0, SIZE, 2)
        t = np.arange(3 + int(rng.exponential(8)))
        angle = rng.normal(-0.78, 0.53)
        u = (start + t * np.cos(angle)).astype(int) % SIZE
        v = (end + t * np.sin(angle)).astype(int) % SIZE
        scratch[v, u] = rng.uniform(0.32, 1)
    marks = cloud * 0.54 + noise(8) * 0.36 + pits * 0.54 - photo * 0.49 + scratch * 2.7
    worn = np.clip((marks - (0.94 if edge else 2.13)) * 2.5, 0, 1)
    dirt = np.clip((-cloud * 0.55 - photo * 0.32 + pits * 0.24 - 0.45), 0, 1)
    lip = np.roll(worn, 1, axis=0) - worn
    value = 1 + cloud * 0.092 + pits * 0.036 + photo * 0.049 - 0.23 * dirt + lip * 0.26
    height = photo * 0.09 + cloud * 0.24 + pits * 0.07 - 0.58 * worn - 0.42 * scratch
    if k == 5:
        value = 1 + photo * 0.018 + cloud * 0.12
        worn *= 0
        height *= 0.018
        dirt *= 0.03
    if idx == LAYOUT["rivet_tile"]:
        # Glass never uses the worn copy. Its spare cell holds one fastener.
        radius = np.hypot(x + 0.5 - SIZE / 2, y + 0.5 - SIZE / 2) / (SIZE * 0.46)
        dome = np.clip((0.59 - radius) * 10, 0, 1)
        ring = np.clip((0.92 - radius) * 10, 0, 1)
        groove = np.exp(-((radius - 0.62) / 0.05) ** 2)
        rgb, rough, metal = FINISHES[1]
        height = 6 * ring + 5 * dome - 3 * groove + 0.17 * photo
        value = (0.53 + 0.61 * ring - 0.47 * dome - 0.52 * groove + 0.09 * photo)
        dirt = groove
    if k in (CLOTH, LEATHER):
        value = 1 + 0.14 * photo + 0.13 * cloud + 0.045 * pits + 0.19 * edge
        height = 0.22 * photo + 0.11 * cloud
        worn *= 0
    base = np.array(rgb) * value[:, :, None]
    exposed = np.array([98, 79, 63] if edge else [79, 65, 53]) * (1 + 0.14 * pits + 0.14 * photo)[:, :, None]
    color = (base * (1 - worn[:, :, None]) + exposed * worn[:, :, None]) / 255
    v, u = [(np.roll(height, -1, a) - np.roll(height, 1, a)) * 0.5 for a in (0, 1)]
    n = np.stack((-u, -v, np.ones_like(u)), -1)
    n = 0.5 + 0.5 * n / np.linalg.norm(n, axis=2, keepdims=True)
    orm = np.stack(
        (
            1 - 0.29 * dirt - 0.13 * worn,
            rough + 0.135 * dirt + 0.068 * cloud - 0.04 * photo - 0.15 * worn,
            metal + (0.86 - metal) * worn,
        ),
        -1,
    )
    return np.clip(np.concatenate((color, n, orm), axis=2), 0, 1).astype("f")


def surface(out, modular=False):
    photos = {
        0: relief("concrete_floor_worn_001"),
        CLOTH: relief("denim_fabric_03"),
        LEATHER: relief("brown_leather"),
    }
    atlas = np.empty((SIZE * 4, SIZE * 4, 9), "f")
    for i in range(16):
        u, v = (i % 4) * SIZE, (i // 4) * SIZE
        atlas[v : v + SIZE, u : u + SIZE] = patch(i, photos)
    mat = fieldkit.atlas_material(out, atlas, "Spare")
    tree = mat.node_tree
    new, link = tree.nodes.new, tree.links.new
    mask = new("ShaderNodeVertexColor")
    mask.layer_name = MASK
    mask.location = (-1560, 620)
    channels = new("ShaderNodeSeparateColor")
    channels.location = (-1300, 620)
    link(mask.outputs["Color"], channels.inputs[0])
    offset = new("ShaderNodeVectorMath")
    offset.operation = "SCALE"
    offset.location = (-1310, 220)
    offset.inputs[0].default_value = (0, 0.5, 0)
    link(mask.outputs["Alpha"], offset.inputs["Scale"])
    uv = new("ShaderNodeTexCoord")
    uv.location = (-1310, -120)
    lookup = new("ShaderNodeVectorMath")
    lookup.location = (-1000, 90)
    lookup.operation = "ADD"
    link(uv.outputs["UV"], lookup.inputs[0])
    link(offset.outputs[0], lookup.inputs[1])
    for n in tree.nodes:
        if n.type == "TEX_IMAGE":
            link(lookup.outputs[0], n.inputs["Vector"])
    base = tree.nodes["Principled BSDF"].inputs["Base Color"]
    raw = color = base.links[0].from_socket
    for i, (name, tint) in enumerate(TINTS.items()):
        mix = new("ShaderNodeMixRGB")
        mix.label = name
        mix.location = (-690 + i * 205, 630)
        mix.blend_type = "MULTIPLY"
        mix.inputs[2].default_value = (*tint, 1)
        link(channels.outputs[i], mix.inputs[0])
        link(color, mix.inputs[1])
        color = mix.outputs[0]
    if modular:
        color = mixed_paint(tree, mask, raw, color)
    link(color, base)
    return mat


def mixed_paint(tree, mask, raw, color):
    # The mask is constant on each triangle. A palette hit overrides single flags.
    new, link = tree.nodes.new, tree.links.new
    bs = tree.nodes["Principled BSDF"]
    for i, (bits, tint) in enumerate(MIXED.items()):
        x = -1150 + 245 * i
        distance = new("ShaderNodeVectorMath")
        distance.operation = "DISTANCE"
        distance.location = (x, 1580)
        link(mask.outputs["Color"], distance.inputs[0])
        distance.inputs[1].default_value = tuple(map(float, bits))
        active = new("ShaderNodeMath")
        active.operation = "LESS_THAN"
        active.location = (x, 1350)
        link(distance.outputs["Value"], active.inputs[0])
        active.inputs[1].default_value = 0.5
        paint = new("ShaderNodeMixRGB")
        paint.blend_type = "MULTIPLY"
        paint.location = (x, 1120)
        paint.inputs[0].default_value = 1
        paint.inputs[2].default_value = (*tint, 1)
        link(raw, paint.inputs[1])
        choice = new("ShaderNodeMixRGB")
        choice.label = "RGB " + bits
        choice.location = (x, 870)
        link(active.outputs[0], choice.inputs[0])
        link(color, choice.inputs[1])
        link(paint.outputs[0], choice.inputs[2])
        color = choice.outputs[0]
        if bits in EMISSION:
            bs.inputs["Emission Color"].default_value = (*EMISSION[bits], 1)
            link(active.outputs[0], bs.inputs["Emission Strength"])
    return color


def abrasion(center, width, material):
    x, y, z = center
    y = abs(y)
    if material == 5:
        return False
    knee = 51 < z < 68 and x > 9 and 5 < y < 30
    elbow = 119 < z < 139 and 32 < y < 49 and (x < -3 or y > 39)
    boot = z < 8 or (z < 16 and (x > 14 or y > 29 or x < -7))
    rim = width < 0.62 and material not in (CLOTH, LEATHER)
    return bool(knee or elbow or boot or rim)


def coat(ob, mat, kind=None):
    mesh = ob.data
    mesh.uv_layers.new(name="UVMap")
    coords = np.array([v.co[:] for v in mesh.vertices])
    result = np.empty((len(mesh.loops), 2), "f")
    mask = mesh.color_attributes.new(name=MASK, type="BYTE_COLOR", domain="CORNER")
    rgba = np.zeros((len(mesh.loops), 4), "f")
    uv = mesh.uv_layers["UVMap"]
    tint = {"A05": {0: 0, 3: 1}, "Head": {LEATHER: 2}}.get(kind, {})
    palette = PALETTE.get(kind, {})
    for f in mesh.polygons:
        k = f.material_index
        p = coords[list(f.vertices)]
        axes = sorted(np.argsort(np.abs(f.normal[:]))[:2])
        plane = p[:, axes]
        low = plane.min(0)
        delta = np.ptp(plane, axis=0)
        width = f.area / max(np.linalg.norm(delta), 0.001)
        ids = list(f.loop_indices)
        if k in palette:
            k, bits = palette[k]
            rgba[ids, :3] = tuple(map(int, bits))
        if k in tint:
            rgba[ids, tint[k]] = 1
        rgba[ids, 3] = abrasion(f.center, width, k)
        scale = 0.94 / max(max(delta), 25 if k % 8 in (0, 3) else 19)
        off = (0.5 + 0.47 * np.sin(low * 3.1 + f.index)) * (0.94 - delta * scale)
        result[ids] = (np.array([k % 4, k // 4]) + 0.03 + off + (plane - low) * scale) / 4
    mask.data.foreach_set("color", rgba.ravel())
    uv.data.foreach_set("uv", result.ravel())
    mesh.materials.clear()
    mesh.materials.append(mat)
    mesh.update()
    plate_normals(ob)


def plate_normals(ob):
    mesh = ob.data
    mesh.set_sharp_from_angle(angle=np.deg2rad(40))
    for f in mesh.polygons:
        f.use_smooth = True
    # Weighted corner normals keep broad ceramic faces planar between soft rims.
    m = ob.modifiers.new("Plate normals", "WEIGHTED_NORMAL")
    m.keep_sharp = True
    m.weight = 36
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.modifier_apply(modifier=m.name)


def health_display():
    # U along world Z, face normal -X.
    rows = [(127, 0.19), (132, 6.4), (137, 6.4), (141, 3.8), (143, 0.24)]
    corners = [
        [(-25.58, -w, z), (-25.58, -r, h), (-25.58, r, h), (-25.58, w, z)]
        for (z, w), (h, r) in zip(rows, rows[1:])
    ]
    health = fieldkit.gauge("Health", corners, (0.13, 0.74, 0.72))
    for loop in health.data.loops:
        _, y, z = health.data.vertices[loop.vertex_index].co
        health.data.uv_layers.active.data[loop.index].uv = ((z - 127) / 16, (y + 6.4) / 12.8)
    health.vertex_groups.new(name="spine_04").add(range(len(health.data.vertices)), 1, "REPLACE")
    return health
