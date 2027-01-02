"""Small rosettes fixed to the shell. UV row chooses a replicated moss group."""

import json, shutil
import numpy as np
import meshkit as mk


def grow(pieces, names):
    rng = np.random.default_rng(74661)
    tufts = []
    # Distinct colonies on the two vanes. Never place a colony across a moving seam.
    for p in pieces:
        if p.chart.name not in ("vane", "vane_ridge"):
            continue
        side = int(p.mirrored)
        sites = (
            [(0.355, 0.63), (0.544, 0.54), (0.724, 0.47)]
            if p.chart.name == "vane"
            else [(0.57, 0.53)]
        )
        xyz = p.low
        du, dv = np.gradient(xyz, axis=(0, 1))

        def unit(a):
            return a / np.maximum(np.linalg.norm(a, axis=-1, keepdims=True), 1e-8)

        normals = unit(np.cross(du, dv)) * (-1 if p.sign else 1)
        for k, (u, v) in enumerate(sites):
            group = 4 * side + (k if p.chart.name == "vane" else 3)
            x = int((u + rng.uniform(-0.041, 0.041)) * len(xyz))
            y = int(v * xyz.shape[1])
            for j in range(72):
                a = np.clip(x + round(rng.normal(0, 4.7)), 3, len(xyz) - 4)
                b = np.clip(y + round(rng.normal(0, 2.1)), 3, xyz.shape[1] - 4)
                # Root lies on the triangle fan of the host cell.
                normal = normals[a, b]
                along = unit(du[a, b])
                across = unit(np.cross(normal, along))
                i = int(rng.integers(2))
                l = 1 - i
                root = xyz[a, b] + rng.uniform(0.02, 0.44) * (
                    xyz[a + i, b + l] - xyz[a, b]
                )
                scale = rng.uniform(0.63, 1.76)
                spin = rng.uniform(0, 6.28)
                # A shallow moss mat with a ragged border beneath the leaf whorl.
                theta = np.linspace(0, 2 * np.pi, 8)[None, :]
                rim = np.array([1, 0.76, 0])[:, None]
                rays = np.stack([rim * np.cos(theta), rim * np.sin(theta)], -1)
                mat = (rays[..., :1] * along + rays[..., 1:] * across) * (
                    0.84 + 0.19 * np.sin(3 * theta + spin)
                )[..., None]
                pad = root + scale * (
                    mat + np.array([-0.18, 0.23, 0.39])[:, None, None] * normal
                )
                c = mk.Chart("moss_pad", pad, names.index("Moss"), flip=True)
                c.uv = (rays * 42 + np.array([j % 10, group]) * 100 + 50) / 1024
                tufts.append(
                    mk.Piece(
                        c, c.P, {next(iter(p.weights)): np.ones((3, 8))}, False, p.group
                    )
                )
                for leaf in range(6):
                    angle = spin + leaf * 2.39996
                    t = along * np.cos(angle) + across * np.sin(angle)
                    s = across * np.cos(angle) - along * np.sin(angle)
                    r = scale * rng.uniform(0.68, 1.06)
                    stem = root + 0.19 * scale * normal
                    reach = t * (0.39 + leaf * 0.115) + normal * (1.17 - leaf * 0.107)
                    tip = root + r * (reach + 0.16 * t + 0.12 * along)
                    mid = root + r * (reach * 0.54 + normal * 0.09)
                    grid = np.array(
                        [
                            [stem - 0.046 * s, stem + 0.046 * s],
                            [mid - 0.155 * r * s, mid + 0.155 * r * s],
                            [tip, tip],
                        ]
                    )
                    c = mk.Chart("moss_pad", grid, names.index("Moss"), flip=True)
                    # All vertices stay inside a single square, including the tip.
                    tile = np.array([(j + leaf) % 10, group]) * 100 + 50
                    c.uv = (
                        np.array(
                            [
                                [[-3, 39], [3, 39]],
                                [[-13, 23], [13, 23]],
                                [[0, -5], [0, -5]],
                            ]
                        )
                        + tile
                    ) / 1024
                    tufts.append(
                        mk.Piece(
                            c,
                            c.P,
                            {next(iter(p.weights)): np.ones((3, 2))},
                            False,
                            p.group,
                        )
                    )
    return tufts


def damage(obj):
    # Compress one free blade tip along the growth direction. No separate debris.
    obj.shape_key_add(name="Basis")
    for side, suffix in [(1, "L"), (-1, "R")]:
        key = obj.shape_key_add(name="Chip" + suffix, from_mix=False)
        key.value = 0
        for v in key.data:
            x, y, z = v.co
            if x < -104 and y * side > 0 and z > 134:
                cut = max(0, -x - 108 - 2.25 * np.sin(y * 0.62 + side))
                v.co.x += cut * 0.84
                v.co.z -= cut * 0.28


def variants():
    masks = [0, 5, 72, 18, 145, 67, 180, 255, 0, 66, 33, 40, 204, 107, 219, 239]
    return [
        dict(
            mask=mask,
            ChipL=int(i in (1, 5, 10, 12, 15)),
            ChipR=int(i in (3, 6, 9, 13)),
            tint=[
                round(1 + 0.024 * (i % 5 - 2), 3),
                1,
                round(1 - 0.038 * (i % 5 - 2), 3),
            ],
            mud=round(0.027 * ((i * 3) % 7), 3),
        )
        for i, mask in enumerate(masks)
    ]


def dress(obj, seed):
    import bmesh

    spec = variants()[seed % 16]
    for k in ("ChipL", "ChipR"):
        obj.data.shape_keys.key_blocks[k].value = spec[k]
    # Hide the same triangles as the masked material in the import contract.
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    uv = bm.loops.layers.uv.active
    idx = obj.data.materials.find("Runner_Moss")
    drop = [
        f
        for f in bm.faces
        if f.material_index == idx
        and not spec["mask"] & (1 << int(f.loops[0][uv].uv.y * 10.24))
    ]
    bmesh.ops.delete(bm, geom=drop, context="FACES")
    bm.to_mesh(obj.data)
    bm.free()
    tree = obj.data.materials["Runner_Chitin"].node_tree
    col = tree.nodes["Principled BSDF"].inputs["Base Color"]
    mix = tree.nodes.new("ShaderNodeMixRGB")
    mix.blend_type = "MULTIPLY"
    mix.inputs[0].default_value = 1
    mix.inputs[2].default_value = (*spec["tint"], 1)
    tree.links.new(col.links[0].from_socket, mix.inputs[1])
    dirt = tree.nodes.new("ShaderNodeMixRGB")
    dirt.inputs[0].default_value = spec["mud"]
    dirt.inputs[2].default_value = (0.054, 0.031, 0.013, 1)
    tree.links.new(mix.outputs[0], dirt.inputs[1])
    tree.links.new(dirt.outputs[0], col)


def verify(obj, st, lod, data):
    keys = obj.data.shape_keys.key_blocks
    assert list(keys.keys())[1:] == ["ChipL", "ChipR"]
    for key in keys[1:]:
        assert key.value == 0
        assert any((v.co - b.co).length > 0.3 for v, b in zip(key.data, keys[0].data))
    moss = data["slots"].index("Moss")
    tri = np.array(
        [t.loops[:] for t in obj.data.loop_triangles if t.material_index == moss],
        dtype=int,
    ).reshape(-1, 3)
    groups = (st[tri, 1] * 10.24).astype(int)
    assert set(groups.ravel()) == (set(range(8)) if lod < 2 else set())
    if groups.size:
        assert (np.ptp(groups.reshape(-1, 3), axis=1) == 0).all()
        counts = np.bincount(groups[:, 0])
        data.setdefault("moss_triangles", {})[f"LOD{lod}"] = counts.tolist()


def export(folder, grids, names):
    from lod03 import levels, root

    out = root / "Runner04"
    out.mkdir(exist_ok=True)
    src = folder / "Runner04"
    data = json.loads((src / "Runner04.json").read_text())
    data.update(materials="materials.json", files={}, spawn="spawn.json")
    for p in folder.glob("Runner_*.png"):
        srcfile = folder / "2048" / p.name if p.name.startswith("Runner_Plate_") else p
        shutil.copyfile(srcfile, out / p.name)
    shutil.copyfile(src / "SK_Runner04.fbx", out / "SK_Runner04.fbx")
    settings = json.loads((root / "RunnerUE03/materials.json").read_text())
    settings["textures"]["Height"] = "linear, (value - 0.5) * 0.84 cm"
    settings["slots"]["Runner_Chitin"]["images"]["Height"] = "Runner_Plate_Height.png"
    settings["slots"]["Runner_Moss"]["masked_two_sided"] = True
    (out / "materials.json").write_text(json.dumps(settings, indent=2) + "\n")
    spec = dict(
        index="uint32(seed) % 16",
        group="floor(Stock.v * 10.24)",
        visible="(mask >> group) & 1",
        chitin="lerp(linearRGB * tint, [0.054, 0.031, 0.013], mud)",
        presets=variants(),
    )
    (out / "spawn.json").write_text(json.dumps(spec, indent=2) + "\n")
    levels(out, grids, names, data, settings["slots"], "Runner04")
