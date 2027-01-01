"""Surface samples derived from three CC0 photos. See modelle/ki-und-assets.md."""

from pathlib import Path
import bpy
import numpy as np
import fieldkit

CLOTH, LEATHER = 6, 7
SIZE = 512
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
    return np.clip((lum - lum.mean()) / lum.std(), -5, 4)


def patch(idx, photos):
    k, edge = idx % 8, idx >= 8
    rgb, rough, metal = FINISHES[k]
    rng = np.random.default_rng(358 + idx)
    photo = np.roll(photos.get(k, photos[0]), (idx * 81, idx * 31), (0, 1))
    y, x = np.indices((SIZE, SIZE))

    def noise(s):
        grid = rng.standard_normal((SIZE // s + 2,) * 2)
        u, v = x // s, y // s
        a, b = x % s / s, y % s / s
        return (grid[v, u] * (1 - a) + grid[v, u + 1] * a) * (1 - b) + (
            grid[v + 1, u] * (1 - a) + grid[v + 1, u + 1] * a
        ) * b

    cloud = 0.65 * noise(63) + 0.34 * noise(23) + 0.32 * noise(7)
    pits = noise(3) * 0.65 + noise(1) * 0.36
    scratch = np.zeros_like(photo)
    for _ in range(160):
        start, end = rng.integers(0, SIZE, 2)
        t = np.arange(3 + int(rng.exponential(17)))
        angle = rng.normal(-0.78, 0.53)
        u = (start + t * np.cos(angle)).astype(int) % SIZE
        v = (end + t * np.sin(angle)).astype(int) % SIZE
        scratch[v, u] = rng.uniform(0.32, 1)
    marks = cloud * 0.54 + noise(10) * 0.36 + pits * 0.54 - photo * 0.49 + scratch * 2.7
    worn = np.clip((marks - (0.19 if edge else 1.54)) * 2.5, 0, 1)
    dirt = np.clip((-cloud * 0.55 - photo * 0.32 + pits * 0.24 - 0.45), 0, 1)
    lip = np.roll(worn, 1, axis=0) - worn
    value = 1 + cloud * 0.092 + pits * 0.036 + photo * 0.049 - 0.23 * dirt + lip * 0.26
    height = photo * 0.09 + cloud * 0.24 + pits * 0.07 - 0.58 * worn - 0.42 * scratch
    if k == 5:
        value = 1 + photo * 0.018 + cloud * 0.12
        worn *= 0
        height *= 0.018
        dirt *= 0.03
    if k in (CLOTH, LEATHER):
        value = 1 + 0.14 * photo + 0.13 * cloud + 0.045 * pits + 0.19 * edge
        height = 0.22 * photo + 0.11 * cloud
        worn *= 0
    base = np.array(rgb) * value[:, :, None]
    exposed = (
        np.array([151, 134, 115] if edge else [74, 62, 54]) * (1 + 0.14 * pits + 0.14 * photo)[:, :, None]
    )
    color = (base * (1 - worn[:, :, None]) + exposed * worn[:, :, None]) / 255
    v, u = np.gradient(height)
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


def surface(out):
    photos = {
        0: relief("concrete_floor_worn_001"),
        CLOTH: relief("denim_fabric_03"),
        LEATHER: relief("brown_leather"),
    }
    atlas = np.empty((SIZE * 4, SIZE * 4, 9), "f")
    for i in range(16):
        u, v = (i % 4) * SIZE, (i // 4) * SIZE
        atlas[v : v + SIZE, u : u + SIZE] = patch(i, photos)
    return fieldkit.atlas_material(out, atlas, "Spare")


def coat(ob, mat):
    mesh = ob.data
    uv = mesh.uv_layers.new(name="UVMap")
    coords = np.array([v.co[:] for v in mesh.vertices])
    result = np.empty((len(mesh.loops), 2), "f")
    for f in mesh.polygons:
        k = f.material_index
        p = coords[list(f.vertices)]
        axes = sorted(np.argsort(np.abs(f.normal[:]))[:2])
        plane = p[:, axes]
        low = plane.min(0)
        delta = np.ptp(plane, axis=0)
        width = f.area / max(np.linalg.norm(delta), 0.001)
        if width < 0.65 and k != 5:
            k += 8
        scale = 0.94 / max(max(delta), 25 if k % 8 in (0, 3) else 19)
        off = (0.5 + 0.47 * np.sin(low * 3.1 + f.index)) * (0.94 - delta * scale)
        result[list(f.loop_indices)] = (np.array([k % 4, k // 4]) + 0.03 + off + (plane - low) * scale) / 4
    uv.data.foreach_set("uv", result.ravel())
    mesh.materials.clear()
    mesh.materials.append(mat)
    mesh.update()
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
