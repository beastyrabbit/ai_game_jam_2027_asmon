"""Compare the UVs and material assignment of every imported corner with Blender."""

import sys, json, bpy, numpy as np
from pathlib import Path

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent / "lib"))
from check_ground import import_fbx
import blkit as bk

root = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
export = root / "Runner03"
meta = json.loads((export / "Runner03.json").read_text())
asset = here / "Runner03.blend" if "publish" in sys.argv else root / "Runner03.blend"
bpy.ops.wm.open_mainfile(filepath=str(asset))
src = bpy.data.objects["SK_Runner03"]
sizes = dict(Body=2048, Plate=4096, Moss=1024)
# The exporter strips image paths. Validate the material table used for rebinding.
links = {}
for m, label in zip(src.data.materials, meta["slots"]):
    assert m.name == "Runner_" + label
    sheet = meta["sheets"][label]
    maps = {n.image.name: n.image for n in m.node_tree.nodes if n.type == "TEX_IMAGE"}
    links[m.name] = {}
    for node in m.node_tree.nodes:
        if node.type != "TEX_IMAGE":
            continue
        image = node.image
        assert node.outputs[0].is_linked
        if "publish" in sys.argv:
            assert (
                Path(bpy.path.abspath(image.filepath)).resolve()
                == (export / image.name).resolve()
            )
        links[m.name][image.name.split("_")[-1].split(".")[0]] = image.name
    if label in meta["detail_uv_scale_and_cm"]:
        detail = maps["Runner_" + label + "_Relief.png"]
        assert (
            tuple(detail.size) == (512, 512)
            and detail.colorspace_settings.name == "Non-Color"
        )
    for suffix in ("Color", "Normal", "ARCT"):
        image = maps["Runner_" + sheet + "_" + suffix + ".png"]
        assert tuple(image.size) == (sizes[sheet],) * 2, image.name
        assert image.colorspace_settings.name == (
            "sRGB" if suffix == "Color" else "Non-Color"
        )


def corners(obj):
    me = obj.data
    coords = np.empty((len(me.vertices), 3), "f")
    me.vertices.foreach_get("co", coords.ravel())
    indices = np.empty(len(me.loops), "i")
    me.loops.foreach_get("vertex_index", indices)
    uv = np.empty((len(me.loops), 2), "f")
    me.uv_layers["Stock"].data.foreach_get("uv", uv.ravel())
    assert np.isfinite(uv).all() and uv.min() > 0 and uv.max() < 1
    slots = np.repeat(
        [p.material_index for p in me.polygons], [len(p.vertices) for p in me.polygons]
    )
    return coords[indices], uv, slots


xyz, uv, slots = corners(src)
bk.reset()
_, (obj,) = import_fbx(export / "SK_Runner03.fbx")
co, st, ids = corners(obj)
assert [m.name for m in obj.data.materials] == ["Runner_" + s for s in meta["slots"]]
assert np.array_equal(slots, ids) and np.allclose(xyz, co, atol=0.0002)
assert np.allclose(st, uv, atol=2.0e-6, rtol=0), np.max(abs(st - uv))
me = obj.data
me.calc_loop_triangles()
indices = np.array([t.loops[:] for t in me.loop_triangles])
result = {
    "material_images": links,
    "corners": len(st),
    "max_uv_delta": float(np.max(abs(st - uv))),
    "slots": {},
}
for sheet in ["Plate", "Body"]:
    allocated = np.zeros([sizes[sheet]] * 2, "?")
    for slot, _, x, y, w, h in meta["islands"]:
        if meta["sheets"][slot] != sheet:
            continue
        rect = allocated[y - 8 : y + h + 8, x - 8 : x + w + 8]
        assert rect.shape == (h + 16, w + 16) and not rect.any()
        rect[:] = True
for i, name in enumerate(meta["slots"]):
    sheet = meta["sheets"][name]
    triangles = indices[ids[indices[:, 0]] == i]
    texels = st[triangles] * sizes[sheet]
    rects = [(x, y, w, h) for label, _, x, y, w, h in meta["islands"] if label == name]
    if name == "Moss":
        cells = (texels // 20).astype(int)
        assert np.all(cells == cells[:, :1])
        used = len(np.unique(cells[:, 0], axis=0))
        assert used == meta["tufts"]
        counts = np.bincount(cells[:, 0, 0] + 51 * cells[:, 0, 1])
        assert np.isin(counts, [7, 30]).all()
    else:
        used = 0
        count = np.zeros(len(texels), "i")
        lo = texels.min(1)
        hi = texels.max(1)
        for x, y, w, h in rects:
            belongs = (
                (lo[:, 0] >= x)
                & (hi[:, 0] <= x + w)
                & (lo[:, 1] >= y)
                & (hi[:, 1] <= y + h)
            )
            if belongs.any():
                used += 1
            count += belongs
        assert np.all(count == 1)
        assert used == len(rects), (name, used, len(rects))
    e = texels[:, 1:] - texels[:, :1]
    det = np.abs(np.linalg.det(e))
    assert det.min() > 1.0e-7, (name, int((det < 1.0e-7).sum()))
    e3 = co[triangles[:, 1:]] - co[triangles[:, :1]]
    area = np.linalg.norm(np.cross(e3[:, 0], e3[:, 1]), axis=1)
    sv = np.linalg.svd(np.linalg.inv(e) @ e3, compute_uv=False)
    ratios = sv[:, 0] / np.maximum(sv[:, 1], 1.0e-9)
    order = np.argsort(ratios)
    pct = np.interp(
        [0.5, 0.95, 0.99], np.cumsum(area[order]) / area.sum(), ratios[order]
    )
    result["slots"][name] = dict(
        sheet=sheet,
        islands=used,
        triangles=len(e),
        min_texel_area=float(det.min() * 0.5),
        area_weighted_stretch=pct.round(3).tolist(),
    )
    print(name, result["slots"][name], flush=True)
(export / "uv-check.json").write_text(json.dumps(result, indent=2) + "\n")
