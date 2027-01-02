"""Static garment transfer test, isolated from the character export."""

import math, json, struct, zlib
import bpy
import numpy as np
from mathutils.bvhtree import BVHTree
from stitch import unit, normal, refine, sample
from study import grid
from audit_uv import measure, overlaps
from delivery import fbx
from folds import contact


def png(path, a):
    def chunk(key, p):
        return (
            struct.pack(">I", len(p)) + key + p + struct.pack(">I", zlib.crc32(key + p))
        )

    h, w = a.shape[:2]
    buf = np.pad(a[::-1].reshape(h, -1), ((0, 0), (1, 0)))
    path.write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(buf.tobytes(), 6))
        + chunk(b"IEND", b"")
    )


def occlusion(p, n, tree):
    axes = unit(np.cross(n, np.where(abs(n[..., 2:]) < 0.9, [0, 0, 1], [1, 0, 0])))
    up = np.cross(n, axes)
    origins = (p + n * 0.047).reshape(-1, 3).tolist()
    ao = np.zeros(p.shape[:2])
    for i in range(12):
        a = i * 2.39996323
        r = math.sqrt((i + 0.5) / 12)
        d = n * math.sqrt(1 - r * r) + r * (math.cos(a) * axes + math.sin(a) * up)
        hits = [
            tree.ray_cast(q, v, 6.0)[3]
            for q, v in zip(origins, d.reshape(-1, 3).tolist())
        ]
        ao += (
            np.array([0 if x is None else (1 - x / 6) ** 2 for x in hits]).reshape(
                ao.shape
            )
            / 12
        )
    return (1 - ao)[..., None]


def charts(layers, objs):
    def patch(k, h, w, start=0):
        return np.array(
            [v.co[:] for v in objs["Ovid_" + k].data.vertices[start : start + w * h]]
        ).reshape(h, w, 3)

    def body(name, h, w):
        o = bpy.data.objects[name]
        return np.array([v.co[:] for v in o.data.vertices]).reshape(h, w, 3)[:, ::-1]

    # Reverse the horizontal axis where the workshop winding is reversed.
    return [
        ("Bodice", body("Bodice", 39, 113), 0.154, [221, 199, 164], 0.62),
        ("Skirt", body("Skirt", 45, 145), 0.245, [220, 196, 159], 0.61),
        ("Damask", layers[0][1], 0.205, [213, 190, 154], 0.58),
        ("Yoke", layers[1][1], 0.205, [229, 208, 175], 0.52),
        ("Flax", patch("Sleeve_r", 23, 33)[:, ::-1], 0.132, [190, 158, 116], 0.81),
        (
            "Cuff",
            patch("Sleeve_r", 6, 33, 23 * 33)[:, ::-1],
            0.19,
            [222, 196, 156],
            0.59,
        ),
        ("Stole", patch("Stole_R", 30, 11)[:, ::-1], 0.27, [30, 39, 34], 0.68),
    ]


def unwrap(spec):
    bpy.ops.object.select_all(action="DESELECT")
    items = []
    for name, q, *_ in spec:
        mat = bpy.data.materials.new("Sample_" + name)
        p = refine(q, 1)
        ob = grid("Panel_" + name, p, mat)
        # Cut at intervals along the pattern to keep the surface metric near isotropic.
        me = ob.data
        w = p.shape[1]
        for e in me.edges:
            i, j = e.vertices
            e.use_seam = (i % w == j % w and i % w % 20 == 0) or (
                i // w == j // w and i // w % 18 == 0
            )
        ob.select_set(True)
        items.append(ob)
    bpy.context.view_layer.objects.active = items[0]
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.quads_convert_to_tris(quad_method="BEAUTY")
    for step in range(5):
        bpy.ops.uv.unwrap(method="ANGLE_BASED", margin=0.003)
        bpy.ops.object.mode_set(mode="OBJECT")
        changed = [measure(o, split=True) for o in items]
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        if not any(changed):
            break
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.average_islands_scale()
    bpy.ops.uv.pack_islands(
        rotate=True, margin=0.0038, margin_method="FRACTION", shape_method="AABB"
    )
    bpy.ops.object.mode_set(mode="OBJECT")
    return items


def buffers(ob, p):
    me = ob.data
    me.calc_tangents()
    me.calc_loop_triangles()
    ids = np.array([t.loops[:] for t in me.loop_triangles])
    uv = np.array([l.uv[:] for l in me.uv_layers.active.data])
    ix = np.array([l.vertex_index for l in me.loops])
    ab = np.stack(
        [ix % p.shape[1] / (p.shape[1] - 1), ix // p.shape[1] / (p.shape[0] - 1)], 1
    )
    t = np.array([l.tangent[:] for l in me.loops])
    n = np.array([l.normal[:] for l in me.loops])
    b = np.cross(n, t) * np.array([l.bitangent_sign for l in me.loops])[:, None]
    return uv[ids], np.concatenate([ab, t, b, n], 1)[ids]


def project(uv, attr, size):
    # Rasterise in bounded batches. Interpolate the pattern coordinate and tangent frame.
    a = uv * size - 0.5
    for start in range(0, len(a), 96):
        tri = a[start : start + 96]
        lo = np.maximum(0, np.ceil(tri.min(1)).astype(int))
        hi = np.minimum(size - 1, np.floor(tri.max(1)).astype(int))
        w, h = (hi - lo + 1).T
        ix = np.repeat(np.arange(len(tri)), w * h)
        r = np.arange(len(ix)) - np.repeat(np.cumsum(w * h) - w * h, w * h)
        xy = lo[ix] + np.stack([r % w[ix], r // w[ix]], 1)
        inv = np.linalg.inv(tri[:, 1:] - tri[:, :1])
        bc = np.einsum("ni,nij->nj", xy - tri[ix, 0], inv[ix])
        bary = np.column_stack([1 - bc.sum(1), bc])
        ok = bary.min(1) > 1e-8
        yield xy[ok].T, np.einsum("ni,nij->nj", bary[ok], attr[start + ix[ok]])


def transfer(out, layers, objs, mats):
    size = 4096
    root = out / "Textile"
    root.mkdir(exist_ok=True)
    spec = charts(layers, objs)
    items = unwrap(spec)
    buffers_out = {
        k: np.zeros((size, size, 3), np.uint8) for k in ("Base", "Normal", "ORM", "CT")
    }
    mask = np.zeros((size, size), bool)
    verts = []
    faces = []
    for _, q, *_ in spec:
        fine = refine(q, 2)
        h, w = fine.shape[:2]
        i = (np.arange(h - 1)[:, None] * w + np.arange(w - 1)).ravel() + len(verts)
        faces.extend(np.stack([i, i + 1, i + 1 + w, i + w], 1).tolist())
        verts.extend(fine.reshape(-1, 3).tolist())
    tree = BVHTree.FromPolygons(verts, faces)
    # Thread motif from the same workshop Jacquard used on the master.
    texture = bpy.data.images["Jacquard.png"]
    weave = np.empty((texture.size[1], texture.size[0], 4), "f")
    texture.pixels.foreach_get(weave.ravel())
    recipe = {}
    for ob, (name, q, thick, rgb, rough) in zip(items, spec):
        print(name, measure(ob), flush=True)
        low = refine(q, 1)
        p = refine(q, 3)
        n = normal(p)
        occ = occlusion(low, normal(low), tree)
        curvature = np.zeros(p.shape[:2])
        for axis in (0, 1):
            delta = np.gradient(p, axis=axis)
            curvature += np.sum(
                np.gradient(n, axis=axis) * unit(delta), -1
            ) / np.maximum(0.05, np.linalg.norm(delta, axis=-1))
        fields = np.concatenate([n, np.tanh(0.51 * curvature)[..., None]], 2)
        for (x, y), values in project(*buffers(ob, low), size):
            if not len(x):
                continue
            u, v, t, b, k = (
                values[:, 0],
                values[:, 1],
                values[:, 2:5],
                values[:, 5:8],
                values[:, 8:11],
            )
            hit = sample(fields, u, v)
            dust, oil = contact(*sample(p, u, v).T)
            wear = np.clip(
                (dust * 0.58 + oil * 0.71)
                * (0.87 + 0.16 * np.sin(u * 237) * np.cos(v * 541)),
                0,
                0.76,
            )
            ao = sample(occ, u, v)[:, 0]
            N = unit(hit[:, :3])
            T = unit(t)
            B = unit(b)
            K = unit(k)
            weft = (
                2
                * math.pi
                * (u * len(p[0]) * 0.79 + 0.12 * np.sin(v * 53) + 0.07 * np.sin(61 * u))
            )
            warp = 2 * math.pi * (v * len(p) * 1.41 + 0.14 * np.sin(u * 48))
            f = np.sin(weft) * np.cos(warp)
            tiles = {
                "Bodice": (24.32, 9.12),
                "Skirt": (31.92, 19.76),
                "Stole": (3.65, 14.4),
                "Cuff": (8.7, 1.9),
                "Damask": (20.8, 5.17),
                "Yoke": (20.8, 5.17),
                "Flax": (9, 6),
            }
            a, c = tiles[name]
            leaf = sample(
                weave,
                (a * u + 0.069 * np.sin(14 * v + 3 * u)) % 1,
                (c * v + 0.084 * np.cos(17 * u + v)) % 1,
            )[:, 0]
            leaf = 0 * f if name in ("Flax", "Cuff") else leaf - 0.5
            cloth = unit(
                N + 0.085 * np.cos(weft)[:, None] * T + 0.08 * np.sin(warp)[:, None] * B
            )
            normal_ts = np.stack([(a * cloth).sum(1) for a in (T, B, K)], 1)
            assert not mask[y, x].any() and len(np.unique(y * size + x)) == len(x), (
                name,
                mask[y, x].sum(),
                len(x) - len(np.unique(y * size + x)),
            )
            mask[y, x] = True
            buffers_out["Normal"][y, x] = np.clip(
                (unit(normal_ts) * 0.5 + 0.5) * 255 + 0.5, 0, 255
            )
            buffers_out["ORM"][y, x] = np.clip(
                np.stack([ao, rough + f * 0.054 - 0.19 * leaf - 0.13 * oil, f * 0], 1)
                * 255
                + 0.5,
                0,
                255,
            )
            buffers_out["CT"][y, x] = np.clip(
                np.stack([hit[:, 3] * 0.5 + 0.5, thick / 0.4 + f * 0.011, 0 * f], 1)
                * 255
                + 0.5,
                0,
                255,
            )
            buffers_out["Base"][y, x] = np.clip(
                (
                    0.97
                    - wear
                    + 0.087 * leaf
                    + 0.052 * f
                    + 0.022 * np.sin(u * 37 + np.sin(29 * v))
                )[:, None]
                * rgb,
                0,
                255,
            )
        recipe["Sample_" + name] = dict(
            sheen=0.13 if name == "Flax" else 0.28,
            roughness=rough,
            metallic=0,
            thickness_cm=thick,
            images={key: "Ovid_" + key + "_{size}.png" for key in buffers_out},
        )
    print("Atlas coverage", mask.mean(), flush=True)
    for _ in range(8):
        more = mask.copy()
        for dx, dy in ((-1, 0), (1, 0), (0, 1), (0, -1)):
            y, x = np.nonzero(np.roll(mask, (dy, dx), (0, 1)) & ~more)
            more[y, x] = True
            for a in buffers_out.values():
                a[y, x] = a[(y - dy) % size, (x - dx) % size]
        mask = more
    for k, data in buffers_out.items():
        png(root / f"Ovid_{k}_4096.png", data)
        small = data.reshape(size // 2, 2, size // 2, 2, 3).mean((1, 3))
        if k == "Normal":
            small = 127.5 * (1 + unit(small - 127.5))
        png(root / f"Ovid_{k}_2048.png", np.clip(small + 0.5, 0, 255).astype("uint8"))

    def corners(o):
        data = o.data
        uv = data.uv_layers.active.data
        return np.array(
            [
                (*data.vertices[l.vertex_index].co[:], *uv[l.index].uv[:])
                for l in data.loops
            ]
        )

    expected = {o.name: corners(o) for o in items}
    fbx(str(root / "Ovid_Textile.fbx"), items, {"MESH"})
    for o in items:
        bpy.data.objects.remove(o, do_unlink=True)
    for k in recipe:
        bpy.data.materials.remove(bpy.data.materials[k])
    bpy.ops.import_scene.fbx(filepath=str(root / "Ovid_Textile.fbx"))
    tests = {}
    atlas = []
    for o in bpy.context.selected_objects:
        if o.type == "MESH":
            actual = corners(o)
            assert np.allclose(expected[o.name], actual, atol=0.00001, rtol=0), o.name
            atlas.append(actual[:, 3:].reshape(-1, 3, 2))
            tests.update(measure(o))
            bpy.data.objects.remove(o, do_unlink=True)
    assert set(tests) == set(recipe)
    # Also test across material boundaries and below a single pixel.
    collisions = int(overlaps(np.concatenate(atlas)).sum())
    assert collisions == 0, collisions
    report = dict(
        overlapping_triangles_in_atlas=collisions,
        sample_only=True,
        materials=recipe,
        sizes=[4096, 2048],
        Base="sRGB",
        Normal="linear tangent +Y, invert green for Unreal",
        ORM="linear occlusion roughness metallic",
        CT="linear signed curvature biased by 0.5, pattern thickness / 0.4 cm, unused",
        readback=tests,
    )
    (root / "Textile.json").write_text(json.dumps(report, indent=2) + "\n")
    print("Readback", tests, flush=True)
    for slot, t in tests.items():
        assert (
            t["flat_uv"] == t["flat_xyz"] == t["overlap"] == 0 and t["stretch_max"] < 2
        ), (slot, t)
        for size in report["sizes"]:
            for key, pattern in recipe[slot]["images"].items():
                img = bpy.data.images.load(
                    str(root / pattern.format(size=size)), check_existing=True
                )
                assert tuple(img.size) == (size, size)
