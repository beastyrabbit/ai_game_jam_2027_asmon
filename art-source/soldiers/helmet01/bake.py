"""Bake the detailed grids in their shared parameter space. No cage or neighbouring ray hits."""

import math
import bpy
import numpy as np
from mathutils.bvhtree import BVHTree
from forms import unit, frame, bell, CERAMIC, STEEL, hardware, markings
from meshkit import vnoise

PAD = 3
SIZE = 512


def sculpt(patch):
    _, _, w, h = patch.rect
    w, h = w - 2 * PAD, h - 2 * PAD
    scale = 2 if patch.key in ("Shell", "Jaw", "Temple", "Canister", "Grille", "Collar") else 1
    p, u, v = patch.grid((w - 1) * scale + 1, (h - 1) * scale + 1)
    tangent, vertical, n = frame(p)
    height = np.zeros_like(u)
    ink = np.zeros_like(u)
    if patch.detail:
        patch.detail(p, u, v, height, ink)
    wear = np.zeros_like(u)
    if patch.tile in (CERAMIC, STEEL):
        # The outer lips, temples and front of the chin rub. Leave sheltered areas intact.
        lip = bell(v - 0.18, 0.083) + bell(v - 0.74, 0.057)
        if patch.key == "Shell":
            lip = bell(v - 0.17, 0.057) + 0.42 * bell(abs(p[..., 1]) - 6, 0.53)
        if patch.key == "Jaw":
            lip = bell(v - 0.26, 0.09) + 0.53 * bell(v - 0.72, 0.05)
        if patch.key == "Canister":
            lip = bell(v - 0.8, 0.058) + 0.48 * bell(v - 0.29, 0.048)
        noise = 0.62 * vnoise(p / 0.58, 18) + 0.38 * vnoise(p / 0.23, 28)
        contact = np.clip(0.53 + 0.85 * vnoise(p / 4.7, 914), 0, 1)
        wear = np.clip((noise + lip * 0.66 * contact - 0.57) * 4.3, 0, 1) * np.clip(lip * 2.7, 0, 1)
        height -= 0.052 * wear
        # Shallow parallel scuffs in the tangent plane, interrupted by material grain.
        rng = np.random.default_rng(42 + sum(map(ord, patch.key)))
        for _ in range(32 if patch.key == "Shell" else 10):
            j, i = rng.integers([0, 0], u.shape)
            if lip[j, i] < 0.1:
                continue
            base = p[j, i]
            a, b = tangent[j, i], vertical[j, i]
            x, y = (p - base) @ a, (p - base) @ b
            q = (x * x + y * y < 9) & (abs((p - base) @ n[j, i]) < 0.9)
            stripe = bell(y[q] - rng.uniform(-1.3, 1.3) * x[q], rng.uniform(0.034, 0.076)) * bell(
                x[q], rng.uniform(0.62, 2.1)
            )
            height[q] -= 0.064 * stripe
            wear[q] = np.maximum(wear[q], stripe)
    height *= np.clip(np.minimum(v, 1 - v) * 25, 0, 1)
    p += n * height[..., None]
    p[:, -1] = p[:, 0]
    t, b, n = frame(p)
    # Signed normal change per cm. Suppress numerical spikes at the centre of a cap.
    curve = np.zeros_like(u)
    for axis, dir in ((1, t), (0, b)):
        ds = np.linalg.norm(np.gradient(p, axis=axis), axis=-1)
        curve += (np.gradient(n, axis=axis) * dir).sum(-1) / np.maximum(0.065, ds)
    curve = np.tanh(0.32 * curve)
    mask = np.maximum(wear * 0.76, ink)
    return p, n, curve, mask, scale


def grid_faces(w, h):
    i = (np.arange(h - 1)[:, None] * w + np.arange(w - 1)[None, :]).ravel()
    return np.stack((i, i + 1, i + 1 + w, i + w), -1)


def obj(name, verts, faces):
    mesh = bpy.data.meshes.new(name)
    mesh.vertices.add(len(verts))
    mesh.vertices.foreach_set("co", verts.astype("f").ravel())
    mesh.loops.add(4 * len(faces))
    mesh.loops.foreach_set("vertex_index", faces.astype("i").ravel())
    mesh.polygons.add(len(faces))
    mesh.polygons.foreach_set("loop_start", np.arange(len(faces), dtype="i") * 4)
    mesh.polygons.foreach_set("use_smooth", np.ones(len(faces), bool))
    mesh.update(calc_edges=True)
    ob = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(ob)
    return ob


def crown_cap(a, b):
    # A small planar fan at the crown. Each quad spans two arc segments.
    i = np.arange(0, a, 2)
    return np.stack((i, i + 1, (i + 2) % a, np.full_like(i, a + 1)), -1) + b * (a + 1)


def source(patches, grids):
    verts, faces = [], []
    offset = 0
    for patch in patches:
        p = grids[patch.key][0]
        f = grid_faces(p.shape[1], p.shape[0])
        for sign in [1, -1] if patch.pair else [1]:
            verts.append(p.reshape(-1, 3) * [1, sign, 1])
            faces.append(offset + f[:, ::sign])
            if patch.key == "Shell":
                verts.append(p[-1, :-1].mean(axis=0, keepdims=True))
                faces.append(offset + crown_cap(p.shape[1] - 1, p.shape[0] - 1))
                offset += 1
            offset += p.shape[0] * p.shape[1]
    for shape, _, _, _ in hardware():
        u, v = np.meshgrid(np.linspace(0, 1, 65), np.linspace(0, 1, 33))
        p = shape(u, v)
        for side in [1, -1]:
            verts.append(p.reshape(-1, 3) * [1, side, 1])
            faces.append(offset + grid_faces(65, 33)[:, ::side])
            offset += 65 * 33
    return obj("Workshop_High", np.concatenate(verts), np.concatenate(faces))


def interpolate(a, u, v):
    # Piecewise linear approximation along the lower-left to upper-right diagonal.
    x, y = u * (a.shape[1] - 1), v * (a.shape[0] - 1)
    i, j = np.minimum(x.astype(int), a.shape[1] - 2), np.minimum(y.astype(int), a.shape[0] - 2)
    dx, dy = (x - i)[..., None], (y - j)[..., None]
    return (
        a[j, i] * (1 - np.maximum(dx, dy))
        + a[j + 1, i + 1] * np.minimum(dx, dy)
        + a[j, i + 1] * np.maximum(dx - dy, 0)
        + a[j + 1, i] * np.maximum(dy - dx, 0)
    )


def occlusion(tree, p, n, rays):
    if not rays:
        return np.ones(p.shape[:2])
    # Cosine-weighted, deterministic directions. Interpolate the slow variation
    # between samples, keeping sub-texel recesses via signed curvature.
    q = p[::2, ::2].reshape(-1, 3)
    normal = n[::2, ::2].reshape(-1, 3)
    x = unit(np.cross(np.where(abs(normal[:, 2:]) < 0.93, [0, 0, 1], [0, 1, 0]), normal))
    y = np.cross(normal, x)
    result = np.zeros(len(q))
    start = (q + normal * 0.034).tolist()
    for i in range(rays):
        r = math.sqrt((i + 0.5) / rays)
        a = i * 2.39996323
        d = normal * math.sqrt(1 - r * r) + r * (math.cos(a) * x + math.sin(a) * y)
        distances = [tree.ray_cast(p0, d0, 3.8)[3] for p0, d0 in zip(start, d.tolist())]
        result += np.array([0 if s is None else (1 - s / 3.8) ** 2 for s in distances])
    small = (1 - result / rays).reshape(p[::2, ::2].shape[:2])
    v, u = np.meshgrid(np.linspace(0, 1, len(p)), np.linspace(0, 1, p.shape[1]), indexing="ij")
    return interpolate(small[..., None], u, v)[..., 0]


def build(patches, high, grids, rays):
    tree = BVHTree.FromObject(high, bpy.context.evaluated_depsgraph_get()) if rays else None
    normal_map = np.full((SIZE, SIZE, 3), [0.5, 0.5, 1.0])
    masks = np.full((SIZE, SIZE, 4), [1, 0.5, 0, 0.0])
    taken = np.zeros((SIZE, SIZE), bool)
    verts, faces, uvs, tiles, normals = [], [], [], [], []
    base = 0
    for patch in patches:
        x, y, w, h = patch.rect
        assert not taken[y : y + h, x : x + w].any(), patch.key
        taken[y : y + h, x : x + w] = True
        p, n, curve, ink, scale = grids[patch.key]
        fine = n[::scale, ::scale]
        samples = p[::scale, ::scale]
        _, u, v = patch.grid(w - PAD * 2, h - PAD * 2)
        ao = occlusion(tree, samples, fine, rays)
        k = curve[::scale, ::scale]
        relief = ink[::scale, ::scale]
        # Filter Monte Carlo noise and quantise the slow channels before PNG encoding.
        for axis in (0, 1):
            a = np.pad(ao, 1, mode="edge")
            ao = 0.5 * ao + 0.25 * (np.roll(a, 1, axis)[1:-1, 1:-1] + np.roll(a, -1, axis)[1:-1, 1:-1])
        occ = np.clip(ao + 0.16 * np.minimum(0, k), 0, 1)
        paint = np.zeros_like(occ)
        if patch.key == "Shell":
            full = markings(p)
            for axis in (0, 1):
                full = 0.5 * full + 0.25 * (np.roll(full, 1, axis) + np.roll(full, -1, axis))
            paint = full[::scale, ::scale]
        mask = np.stack(
            (np.round(occ * 24) / 24, np.round(k * 23) / 46 + 0.5, np.round(relief * 15) / 15, paint), -1
        )
        a, b = patch.steps
        low, U, V = patch.grid(a + 1, b + 1)
        # Interpolate smooth limit normals instead of averaging the chamfer into its neighbours.
        smooth, _, _ = patch.grid(a * 6 + 1, b * 6 + 1)
        tangent, _, basis = frame(smooth)
        tangent = tangent[::6, ::6]
        basis = basis[::6, ::6]
        N = unit(interpolate(basis, u, v))
        T = unit(interpolate(tangent, u, v))
        B = unit(np.cross(N, T))
        T = np.cross(B, N)
        normal = np.stack([(fine * d).sum(-1) for d in (T, B, N)], -1)
        normal = unit(np.clip(normal, [-1, -1, 0.035], 1)) * 0.5 + 0.5
        normal = np.round(normal * 127) / 127
        for data, atlas in [(normal, normal_map), (mask, masks)]:
            atlas[y : y + h, x : x + w] = np.pad(data, [(PAD, PAD), (PAD, PAD), (0, 0)], mode="edge")
        # No overlap between unrelated charts. Opposite fittings share both maps.
        uv = (
            np.stack((x + PAD + 0.5 + U * (w - 2 * PAD - 1), y + PAD + 0.5 + V * (h - 2 * PAD - 1)), -1)
            / SIZE
        )
        tile = (np.stack((U, V), -1) * 0.92 + 0.04 + [patch.tile % 4, patch.tile // 4]) / 4
        f = grid_faces(a + 1, b + 1)
        for sign in [1, -1] if patch.pair else [1]:
            verts.append(low.reshape(-1, 3) * [1, sign, 1])
            ix = f[:, ::sign]
            # Weld only the angular seam. The UV values on the two sides stay distinct.
            seam = ix.copy()
            seam[seam % (a + 1) == a] -= a
            faces.append(base + seam)
            uvs.append(uv.reshape(-1, 2)[ix])
            tiles.append(tile.reshape(-1, 2)[ix])
            normals.append(basis.reshape(-1, 3)[ix] * [1, sign, 1])
            if patch.key == "Shell":
                verts.append(low[-1, :-1].mean(axis=0, keepdims=True))
                cap = crown_cap(a, b)
                faces.append(base + cap)
                normals.append(np.broadcast_to([0, 0, 1], (*cap.shape, 3)))
                disc = low[-1, :-1, :2] - low[-1, :-1, :2].mean(axis=0)
                disc = np.vstack((disc, [[0, 0], [0, 0]]))[cap - b * (a + 1)]
                uvs.append([0.76, 0.625] + 0.04 * disc)
                tiles.append([0.125, 0.125] + 0.02 * disc)
                base += 1
            base += len(low.reshape(-1, 3))
    for shape, tile_id, a, b in hardware():
        U, V = np.meshgrid(np.linspace(0, 1, a + 1), np.linspace(0, 1, b + 1))
        p = shape(U, V)
        _, _, n = frame(p)
        f = grid_faces(a + 1, b + 1)
        for sign in [1, -1]:
            ix = f[:, ::sign]
            seam = ix.copy()
            seam[seam % (a + 1) == a] -= a
            verts.append(p.reshape(-1, 3) * [1, sign, 1])
            faces.append(seam + base)
            normals.append(n.reshape(-1, 3)[ix] * [1, sign, 1])
            # Neutral island for fittings with their own real bevels.
            uvs.append(np.stack((0.75 + 0.012 * U, 0.631 + 0.011 * V), -1).reshape(-1, 2)[ix])
            tiles.append(((np.stack((U, V), -1) * 0.52 + 0.22 + [tile_id, 0]) / 4).reshape(-1, 2)[ix])
            base += p.shape[0] * p.shape[1]
    # Drop unused copies of seam points.
    used, index = np.unique(np.concatenate(faces).ravel(), return_inverse=True)
    ob = obj("A01_Helmet", np.concatenate(verts)[used], index.reshape(-1, 4))
    mesh = ob.data
    for key, values in [("Bake", uvs), ("Surface", tiles)]:
        layer = mesh.uv_layers.new(name=key)
        layer.data.foreach_set("uv", np.concatenate(values).astype("f").ravel())
    mesh.uv_layers.active_index = 0
    mesh.normals_split_custom_set(np.concatenate(normals).reshape(-1, 3).tolist())
    ob.vertex_groups.new(name="head").add(list(range(len(mesh.vertices))), 1, "REPLACE")
    return ob, normal_map, np.clip(masks, 0, 1)
