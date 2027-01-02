"""Centimetre head-only FBX. Statically welded aperture rings and MikkTSpace bake."""

import bpy, numpy as np, sys, json
from pathlib import Path

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parent / "lib")]
from grid06 import read, faces, optics
import blkit as bk, delivery
from mathutils.bvhtree import BVHTree

dest = here.parent / "export/enemies/RunnerHead06"


def geom(me):
    me.calc_tangents()

    def values(data, key, d=3, dtype="f"):
        ar = np.empty((len(data), d), dtype)
        data.foreach_get(key, ar.ravel())
        return ar

    xyz = values(me.vertices, "co")
    idx = values(me.loops, "vertex_index", 1, "i").ravel()
    pos = xyz[idx].reshape(-1, 3, 3)
    st = values(me.uv_layers[0].data, "uv", 2).reshape(-1, 3, 2)
    normal = values(me.loops, "normal").reshape(-1, 3, 3)
    tangent = values(me.loops, "tangent").reshape(-1, 3, 3)
    bit = values(me.loops, "bitangent_sign", 1).reshape(-1, 3)
    return dict(pos=pos, st=st, n=normal, t=tangent, b=bit)


def make(root):
    bk.reset()
    dest.mkdir(exist_ok=True, parents=True)
    slots = []
    idx = []
    xyz = []
    faceset = []
    n = 0
    for name, mat, p, c, holes, S in read(root, True):
        if mat not in slots:
            slots.append(mat)
        f = faces(name, p.shape, holes, 1)
        faceset.append(f + n)
        xyz.append(p.reshape(-1, 3))
        n += p.size // 3
        if name.startswith("Temple"):
            if "Lens" not in slots:
                slots.append("Lens")
            idx.extend(np.where(optics(c, f), slots.index("Lens"), slots.index(mat)))
        else:
            idx.extend([slots.index(mat)] * len(f))
    co = np.concatenate(xyz)
    tri = np.concatenate(faceset)
    uv = np.load(root / "uv.npy")
    assert len(uv) == len(tri) <= 80000
    # Adjacent charts have the same endpoints. Snap only microscopic
    # differences introduced by float32 interpolation at a rail.
    scene = bpy.context.scene
    mesh = bpy.data.meshes.new("RunnerHead06")
    mesh.from_pydata(co.tolist(), [], tri.tolist())
    for name in slots:
        mesh.materials.append(bpy.data.materials.new("Head06_" + name))
    mesh.polygons.foreach_set("material_index", np.array(idx, "i"))
    mesh.polygons.foreach_set("use_smooth", np.ones(len(tri), bool))
    mesh.uv_layers.new(name="Surface").data.foreach_set("uv", uv.ravel())
    mesh.update()
    ob = bpy.data.objects.new("SM_RunnerHead06", mesh)
    scene.collection.objects.link(ob)
    bpy.context.view_layer.objects.active = ob
    ob.select_set(True)
    # Build the index mapping independently of UVs so every island seam
    # stays welded. Keep triangle order for the per-face normal transfer.
    import bmesh

    bm = bmesh.new()
    bm.from_mesh(mesh)
    mapping = bmesh.ops.find_doubles(bm, verts=bm.verts[:], dist=0.00006)["targetmap"]
    for v, target in mapping.items():
        v.co = target.co
    co = np.array([v.co[:] for v in bm.verts], "f")
    bm.free()
    uniq, inv = np.unique(co[tri].reshape(-1, 3), axis=0, return_inverse=True)
    welded = inv.reshape(-1, 3)
    mesh.clear_geometry()
    mesh.from_pydata(uniq.tolist(), [], welded.tolist())
    mesh.polygons.foreach_set("material_index", np.array(idx, "i"))
    mesh.polygons.foreach_set("use_smooth", np.ones(len(tri), bool))
    mesh.uv_layers.new(name="Surface").data.foreach_set("uv", uv.ravel())
    mesh.update()
    assert not mesh.validate()
    data = geom(mesh)
    np.savez(root / "basis.npz", **data)
    delivery.fbx(str(dest / "SM_RunnerHead06.fbx"), [ob], {"MESH"})
    check(root, slots, idx)


def load_fbx():
    bk.reset()
    bpy.ops.import_scene.fbx(filepath=str(dest / "SM_RunnerHead06.fbx"))
    (ob,) = bpy.context.scene.objects
    return ob


def check(root, slots, expected_slots):
    ob = load_fbx()
    mesh = ob.data
    assert [m.name for m in mesh.materials] == ["Head06_" + s for s in slots]
    vals = geom(mesh)
    orig = np.load(root / "basis.npz")
    for key in ("st", "pos"):
        err = np.abs(orig[key] - vals[key]).max()
        print(key, "max error", err)
        assert err < 0.0001
    st = vals["st"] * 2048
    edge = st[:, 1:] - st[:, :1]
    det = np.linalg.det(edge)
    assert det.min() > 1e-8
    pos = vals["pos"]
    e3 = pos[:, 1:] - pos[:, :1]
    area = np.linalg.norm(np.cross(e3[:, 0], e3[:, 1]), axis=1)
    assert area.min() > 0
    sv = np.linalg.svd(np.linalg.inv(edge) @ e3, compute_uv=False)
    ratio = sv[:, 0] / sv[:, 1]

    def dist(mask):
        q = ratio[mask].argsort()
        return (
            np.interp(
                [0.5, 0.95, 0.99],
                np.cumsum(area[mask][q]) / area[mask].sum(),
                ratio[mask][q],
            )
            .round(4)
            .tolist()
        )

    ids = np.array([p.material_index for p in mesh.polygons])
    assert np.array_equal(ids, expected_slots)
    assert np.array_equal(vals["b"], orig["b"])
    # Track basis drift at split UVs after the FBX round trip.
    basis_error = {
        key: float(np.linalg.norm(vals[key] - orig[key], axis=-1).max())
        for key in ("n", "t")
    }
    print("basis error", basis_error)
    assert max(basis_error.values()) < 0.001
    import bmesh

    bm = bmesh.new()
    bm.from_mesh(mesh)
    boundaries = [e for e in bm.edges if e.is_boundary]
    unsealed = sum(any(abs(v.co.x - 42) > 0.001 for v in e.verts) for e in boundaries)
    flipped = sum(e.is_manifold and not e.is_contiguous for e in bm.edges)
    bad = sum(not e.is_manifold and not e.is_boundary for e in bm.edges)
    hits = BVHTree.FromBMesh(bm)
    report = dict(
        triangles=len(mesh.polygons),
        vertices=len(mesh.vertices),
        extent_cm=np.ptp(pos.reshape(-1, 3), axis=0).astype(float).round(4).tolist(),
        basis_max_error=basis_error,
        slots={
            name: dict(triangles=int(sum(ids == i)), stretch_p50_p95_p99=dist(ids == i))
            for i, name in enumerate(slots)
        },
        neck_edges=len(boundaries),
        unexpected_open=unsealed,
        flipped=flipped,
        nonmanifold=bad,
        intersections=len(hits.overlap(hits)),
        uv_min_px2=float(det.min() / 2),
        uv_coverage=float(det.sum() / 2 / 2048**2),
        uv_stretch_p50_p95_p99=dist(ids >= 0),
    )
    print(report, flush=True)
    bm.free()
    (dest / "check.json").write_text(json.dumps(report, indent=2) + "\n")
    assert not (unsealed or flipped or bad or report["intersections"])


if __name__ == "__main__":
    make(Path(sys.argv[sys.argv.index("--") + 1]))


def detail(tree, b, key, rough, base=None):
    if key == "Lens":
        if base is not None:
            tree.links.new(base, b.inputs["Normal"])
        return None
    soft = key in ("Temple", "Tongue", "Palate", "Gum")
    kind = "Hide" if soft else "Mineral"
    scale = 13.7 if soft else 16.9
    amount = {
        "Temple": 0.024,
        "Tongue": 0.008,
        "Gum": 0.007,
        "Tooth": 0.018,
        "Fan": 0.018,
        "Tusk": 0.018,
        "Carapace": 0.068,
        "Palate": 0.007,
    }[key]
    tex = tree.nodes.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.load(
        str(dest / ("Head06_" + kind + ".png")), check_existing=True
    )
    tex.image.colorspace_settings.name = "Non-Color"
    tex.projection = "BOX"
    tex.projection_blend = 0.4
    coord = tree.nodes.new("ShaderNodeTexCoord")
    size = tree.nodes.new("ShaderNodeVectorMath")
    size.operation = "SCALE"
    size.inputs["Scale"].default_value = 1 / scale
    tree.links.new(coord.outputs["Object"], size.inputs[0])
    tree.links.new(size.outputs[0], tex.inputs[0])
    bump = tree.nodes.new("ShaderNodeBump")
    bump.inputs["Distance"].default_value = amount
    bump.inputs["Strength"].default_value = 0.57
    if key == "Temple":
        masking = tree.nodes.new("ShaderNodeMath")
        masking.operation = "MULTIPLY_ADD"
        masking.use_clamp = True
        masking.inputs[1].default_value = 2.8
        masking.inputs[2].default_value = -1.0
        tree.links.new(rough, masking.inputs[0])
        tree.links.new(masking.outputs[0], bump.inputs["Strength"])
    if base is not None:
        tree.links.new(base, bump.inputs["Normal"])
    tree.links.new(tex.outputs["Color"], bump.inputs["Height"])
    tree.links.new(bump.outputs[0], b.inputs["Normal"])
    return dict(
        map="Head06_" + kind + ".png",
        projection="triplanar in rest space",
        cm=scale,
        blend=0.4,
        distance_cm=amount,
        strength="saturate(2.8 * roughness - 1)" if key == "Temple" else 0.57,
    )


def imported(root, shader):
    ob = load_fbx()
    slots = {}
    for i, old in enumerate(list(ob.data.materials)):
        key = old.name.removeprefix("Head06_")
        m, b, tree = shader(key)
        ob.data.materials[i] = m
        images = {}
        for suffix in ("Color", "Normal", "ARCT"):
            tex = tree.nodes.new("ShaderNodeTexImage")
            path = dest / ("Head06_" + suffix + ".png")
            tex.image = bpy.data.images.load(str(path), check_existing=True)
            tex.image.colorspace_settings.name = (
                "sRGB" if suffix == "Color" else "Non-Color"
            )
            assert tex.image.size[:] == (2048, 2048)
            images[suffix] = path.name
            if suffix == "Color":
                tree.links.new(tex.outputs[0], b.inputs["Base Color"])
            elif suffix == "Normal":
                nm = tree.nodes.new("ShaderNodeNormalMap")
                tree.links.new(tex.outputs[0], nm.inputs["Color"])
            else:
                tex.image.alpha_mode = "CHANNEL_PACKED"
                split = tree.nodes.new("ShaderNodeSeparateColor")
                tree.links.new(tex.outputs[0], split.inputs[0])
                tree.links.new(split.outputs[1], b.inputs["Roughness"])
        fine = detail(tree, b, key, split.outputs[1], nm.outputs[0])
        params = {
            k: round(b.inputs[k].default_value, 5)
            for k in (
                "IOR",
                "Metallic",
                "Subsurface Weight",
                "Subsurface Scale",
                "Coat Weight",
                "Coat Roughness",
            )
        }
        slots[old.name] = dict(images=images, detail=fine, values=params)
    meta = dict(
        mesh="SM_RunnerHead06.fbx",
        units="cm",
        pose="Static head and neck attachment only",
        channels={
            "Color": "sRGB base color",
            "Normal": "linear tangent +Y (OpenGL), invert green on Unreal import",
            "ARCT": "linear R occlusion, G roughness, B curvature, A thickness. Disable sRGB. Preserve alpha.",
            "Detail": "linear scalar height",
        },
        unreal={
            "basis": "Use imported normals and MikkTSpace, UV0. Green flip only once.",
            "detail": "Use linear height with a derivative bump, not a normal texture input. Keep scale and strength separate. Preserve the baked base normal.",
            "thickness": "Mean of five inward rays, normalized at 16 cm. Thicker is brighter.",
            "status": "Material reference for integration. Tested in Cycles only.",
        },
        slots=slots,
    )
    (dest / "materials.json").write_text(json.dumps(meta, indent=2) + "\n")
    return [ob]
