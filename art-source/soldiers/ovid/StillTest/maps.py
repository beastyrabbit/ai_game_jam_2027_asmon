import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from common import bpy, np, restore, root, package, arrays, get, source, dump
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree
from stitch import unit
from textile import project, png, occlusion

# Slots are independent, with disjoint regions in each map. Thickness in cm.
# (nominal gauge, sheen, skin transmission weight, metal fraction, fallback roughness)
spec = {
    "Pearl": (0.154, 0.28, 0, 0, 0.62),
    "Linen": (0.132, 0.13, 0, 0, 0.81),
    "Braid": (0.1, 0.04, 0, 0.092, 0.56),
    "Gilt": (0.3, 0, 0, 0.95, 0.285),
    "Couching": (0.108, 0.35, 0, 0.485, 0.465),
    "Niello": (0.17, 0, 0, 0.51, 0.31),
    "Vermilion": (0.18, 0, 0, 0.06, 0.42),
    "Ink": (0.27, 0.28, 0, 0, 0.68),
    "Clay": (1.7, 0, 0.26, 0, 0.48),
    "Hide": (0.35, 0, 0, 0, 0.51),
    "OiledBrass": (0.35, 0, 0, 0.88, 0.345),
    "Steel": (0.4, 0, 0, 0.91, 0.31),
}


def transfer():
    source()
    arm = bpy.data.objects["Right_hand"]
    dg = bpy.context.evaluated_depsgraph_get()
    high = arm.evaluated_get(dg).data
    verts = get(high.vertices, "co", 3)
    world = np.array(arm.matrix_world)
    verts = verts @ world[:3, :3].T + world[:3, 3]
    loops = get(high.loop_triangles, "vertices", 3, "i")
    hand = BVHTree.FromPolygons(verts.tolist(), loops.tolist(), all_triangles=True)
    del high, verts, loops
    restore("layout")
    me = bpy.data.objects["SM_Ovid_Study"].data
    xyz, ix, ids = arrays(me)
    names = [m.name.split("_")[-1] for m in me.materials]
    size = 4096
    base, nor, finish = [
        np.load(root / (key + ".npy"))[:, :, :3].astype("f")
        for key in ("Base", "Normal", "Finish")
    ]
    mask = np.zeros((size, size), bool)
    # AO is evaluated from all assembled surfaces. Thin cloth uses cut thickness,
    # for the skin trace along the inward normal to the opposite surface.
    cache = root / "ao.npy"
    n = get(me.vertices, "normal", 3)
    tree = BVHTree.FromPolygons(xyz.tolist(), ix.tolist(), all_triangles=True)
    if not cache.exists():
        ao = occlusion(xyz[:, None, :], n[:, None, :], tree)[:, 0]
        thickness = np.array(
            [tree.ray_cast(p - 0.012 * d, -d, 4)[3] or 1.7 for p, d in zip(xyz, n)]
        )
        np.save(cache, np.column_stack([ao, thickness]))
    data = np.load(cache)
    print("Occlusion", data.mean(axis=0), flush=True)
    paths = np.load(root / "paths.npy")
    kd = KDTree(len(paths))
    for j, k in enumerate(paths):
        kd.insert(k[:3], j)
    kd.balance()
    me.calc_tangents(uvmap="Atlas")
    uv = get(me.uv_layers["Atlas"].data, "uv", 2).reshape(-1, 3, 2).astype(float)
    t = get(me.loops, "tangent", 3)
    normal = get(me.corner_normals, "vector", 3)
    b = np.cross(normal, t) * get(me.loops, "bitangent_sign")[:, None]
    attr = np.column_stack(
        [xyz[ix.ravel()], t, b, normal, data[ix.ravel()], np.repeat(ids, 3)]
    )
    # Keep a close-up hand relief sample separate from the baked pore normals.
    thick = np.asarray([spec[k][0] for k in names])
    slot = np.asarray([k in ("Pearl", "Linen", "Braid", "Ink", "Hide") for k in names])
    gauge = np.zeros((size, size), np.float32)
    occ = np.ones((size, size), np.float32)
    ink = np.asarray(
        [[0.66, 0.377, 0.119], [0.77, 0.624, 0.462], [0.157, 0.068, 0.024]]
    )
    sewn = 0
    counts = np.zeros(len(names), int)
    for (x, y), a in project(uv, attr.reshape(-1, 3, 15), size):
        if not len(x):
            continue
        pos = a[:, :3]
        T, B, N = map(unit, [a[:, 3:6], a[:, 6:9], a[:, 9:12]])
        m = np.rint(a[:, 14]).astype(int)
        counts += np.bincount(m, minlength=len(names))
        mask[y, x] = True
        gauge[y, x] = np.where(m == names.index("Clay"), a[:, 13], thick[m])
        occ[y, x] = a[:, 12]
        hit = np.flatnonzero(
            (m == names.index("Clay")) & (pos[:, 1] < -18) & (pos[:, 2] < 112)
        )
        if len(hit):
            ref = np.array(
                [hand.find_nearest(p, 0.24)[1] or n0 for p, n0 in zip(pos[hit], N[hit])]
            )
            p, q = y[hit], x[hit]
            # A single averaged texel cannot resolve the study's individual
            # pores. Compensate for lost micro-roughness in the highlight.
            finish[p, q, 0] = np.minimum(0.84, finish[p, q, 0] * 0.78 + 0.173)
            nor[p, q, :2] = 0.5 + 0.56 * (nor[p, q, :2] - 0.5)
            valid = np.sum(ref * N[hit], axis=1) > 0.75
            for j, u in enumerate([T, B]):
                nor[p, q, j] += 0.385 * np.sum(ref * u[hit], axis=1) * valid
        # Find the closest original twisted strand and reproject its cylindrical
        # surface into the MikkTSpace frame of the reduced triangle.
        hit = np.flatnonzero(slot[m])
        if not len(hit):
            continue
        pairs = [(i, r) for i in hit if (r := kd.find_range(pos[i], 0.295))]
        if not pairs:
            continue
        hit = np.array([i for i, _ in pairs])
        j = np.array([min(r, key=lambda e: e[2])[1] for _, r in pairs])
        c = paths[j, :3]
        axis = unit(
            paths[np.minimum(len(paths) - 1, j + 1), :3]
            - paths[np.maximum(0, j - 1), :3]
        )
        offset = c - pos[hit]
        up = N[hit]
        side = unit(np.cross(up, axis))
        depth = (up * offset).sum(1)
        lateral = -(side * offset).sum(1)
        r = paths[j, 3]
        alpha = np.clip((r + 0.062 - abs(lateral)) / 0.091, 0, 1) * np.clip(
            (depth + r + 0.062) / 0.081, 0, 1
        )
        amount = (lateral / np.maximum(r, 0.067)).clip(-1, 1) * alpha
        p, q = y[hit], x[hit]
        mat = paths[j, 5].astype(int)
        sewn += int((alpha > 0.2).sum())
        base[p, q] = base[p, q] * (1 - alpha[:, None]) + ink[mat] * alpha[:, None]
        for k, u in enumerate([T, B]):
            nor[p, q, k] += 0.395 * amount * (u[hit] * side).sum(1)
        finish[p, q, 0] = finish[p, q, 0] * (1 - alpha) + 0.46 * alpha
        finish[p, q, 1] = finish[p, q, 1] * (1 - alpha) + 0.48 * alpha * (mat == 0)
    print(
        "stitch pixels", sewn, "coverage", dict(zip(names, counts.tolist())), flush=True
    )
    assert sewn > 500 and counts.min() > 0
    # Propagate the changes through the four-texel gutter. Maps are stored as
    # unassociated RGB, color encoded in sRGB, normal as tangent +Y.
    for _ in range(4):
        border = mask.copy()
        for dx, dy in [(0, -1), (0, 1), (-1, 0), (1, 0)]:
            y, x = np.nonzero(np.roll(mask, (dy, dx), (0, 1)) & ~border)
            border[y, x] = True
            for buf in (base, nor, occ, finish, gauge):
                buf[y, x] = buf[y - dy, x - dx]
        mask = border

    def output(label, a):
        print("Writing", label, flush=True)
        for res in (4096, 2048):
            low = a if res == 4096 else a.reshape(2048, 2, 2048, 2, 3).mean((1, 3))
            if label == "Base":
                low = np.where(
                    low <= 0.0031308,
                    low * 12.92,
                    1.055 * np.maximum(low, 0) ** (1 / 2.4) - 0.055,
                )
            if label == "Normal":
                low = 0.5 + 0.5 * unit(low - 0.5)
            path = package / str(res)
            path.mkdir(exist_ok=True)
            png(
                path / ("Ovid_" + label + ".png"),
                np.clip(low * 255 + 0.5, 0, 255).astype("uint8"),
            )

    output("Base", base)
    output("Normal", nor)
    output("ORM", np.stack([occ, finish[:, :, 0], finish[:, :, 1]], 2))
    output("CT", np.stack([finish[:, :, 2], gauge / 4, np.zeros_like(gauge)], 2))
    dump(
        root / "texels.json",
        dict(stitch_texels=sewn, coverage=dict(zip(names, counts.tolist()))),
    )


if __name__ == "__main__":
    transfer()
