"""Compare the UVs and material assignment of every imported corner with Blender."""

import sys, json, bpy, numpy as np
from pathlib import Path

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent / "lib"))
from check_ground import import_fbx
import blkit as bk

root = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
layered = "04" in sys.argv
model = "Runner04" if layered else "Runner03"
export = here.parent / "export/enemies" / model if layered else root / model
meta = json.loads((export / (model + ".json")).read_text())
asset = here / "Runner03.blend" if "publish" in sys.argv else root / (model + ".blend")
bpy.ops.wm.open_mainfile(filepath=str(asset))
src = bpy.data.objects["SK_" + model]
sizes = dict(Body=2048, Plate=4096, Moss=512)
# The exporter strips image paths. Validate the material table used for rebinding.
links = {}
settings = {}
for m, label in zip(src.data.materials, meta["slots"]):
    assert m.name == "Runner_" + label
    sheet = meta["sheets"][label]
    maps = {n.image.name: n.image for n in m.node_tree.nodes if n.type == "TEX_IMAGE"}
    links[m.name] = {}
    if layered:
        for image in maps.values():
            image.filepath = str(export / image.name)
            image.reload()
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
    # Record the values wired into the material source, including varying
    # transmission through the resin film and thickness-dependent scattering.
    nodes = m.node_tree.nodes
    surface = nodes["Principled BSDF"].inputs
    params = {}
    for prop in (
        "Metallic",
        "IOR",
        "Transmission Weight",
        "Subsurface Weight",
        "Subsurface Scale",
        "Coat Weight",
        "Coat Roughness",
        "Sheen Weight",
        "Emission Strength",
    ):
        sock = surface[prop]
        if sock.is_linked:
            mul = sock.links[0].from_node
            assert mul.operation == "MULTIPLY_ADD" and mul.use_clamp
            params[prop] = dict(
                channel="ARCT.G" if prop == "Transmission Weight" else "ARCT.A",
                multiply=round(mul.inputs[1].default_value, 5),
                add=round(mul.inputs[2].default_value, 5),
                clamp=True,
            )
        else:
            params[prop] = round(sock.default_value, 5)
    params["normal_strength"] = round(
        next(n for n in nodes if n.type == "NORMAL_MAP")
        .inputs["Strength"]
        .default_value,
        5,
    )
    if label == "Moss":
        params["color_multiplier"] = "0.32 + 1.98 * Relief"
    settings[m.name] = params
    if label in meta["detail_normal"]:
        detail = maps["Runner_" + label + "_Detail.png"]
        assert (
            tuple(detail.size) == (512, 512)
            and detail.colorspace_settings.name == "Non-Color"
        )
    if label in meta["detail_uv_scale_and_cm"]:
        detail = maps["Runner_" + label + "_Relief.png"]
        assert (
            tuple(detail.size) == (512, 512)
            and detail.colorspace_settings.name == "Non-Color"
        )
    for suffix in ("Color", "Normal", "ARCT"):
        image = maps["Runner_" + sheet + "_" + suffix + ".png"]
        assert (
            tuple(image.size)
            == (min(sizes[sheet], 2048) if layered else sizes[sheet],) * 2
        ), image.name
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
_, (obj,) = import_fbx(export / ("SK_" + model + ".fbx"))
co, st, ids = corners(obj)
assert [m.name for m in obj.data.materials] == ["Runner_" + s for s in meta["slots"]]
assert np.array_equal(slots, ids) and np.allclose(xyz, co, atol=0.0002)
assert np.allclose(st, uv, atol=2.0e-6, rtol=0), np.max(abs(st - uv))
me = obj.data
me.calc_loop_triangles()
indices = np.array([t.loops[:] for t in me.loop_triangles])
result = {
    "material_images": links,
    "texture_settings": {
        "uv": "Stock",
        "Color": "sRGB",
        "ARCT": "linear",
        "channels": ["AO", "roughness", "curvature", "thickness_cm / 16"],
        "Normal": "linear tangent +Y",
        "Detail": "linear tangent +Y",
        "Relief": "linear height",
        "Emission Color": "Color",
    },
    "material_settings": settings,
    "plate_density": {},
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
        cells = (texels // 50).astype(int)
        assert np.all(cells == cells[:, :1])
        used = len(np.unique(cells[:, 0], axis=0))
        assert used == (80 if layered else meta["tufts"])
        counts = np.bincount(cells[:, 0, 0] + 10 * cells[:, 0, 1])
        if layered:
            assert np.all(counts > 0) and counts.sum() == meta["tufts"] * 39
        else:
            assert np.all(counts == 45), counts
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
    ratio = 0.5 if layered and sheet == "Plate" else 1
    e = (texels[:, 1:] - texels[:, :1]) * ratio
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
    if name == "Chitin":
        for key in [
            "vane",
            "vane_ridge",
            "vane_skirt",
            "nose",
            "brow",
            "tibia_plate",
            "femur_plate",
        ]:
            select = np.zeros(len(area), bool)
            for slot, part, x, y, w, h in meta["islands"]:
                if part == key:
                    select |= (
                        (lo[:, 0] >= x)
                        & (hi[:, 0] <= x + w)
                        & (lo[:, 1] >= y)
                        & (hi[:, 1] <= y + h)
                    )
            assert select.any()
            order = np.argsort(ratios[select])
            stretch = np.interp(
                [0.5, 0.95],
                np.cumsum(area[select][order]) / area[select].sum(),
                ratios[select][order],
            )
            result["plate_density"][key] = dict(
                texels_per_cm=round(
                    float(np.sqrt(det[select].sum() / area[select].sum())), 2
                ),
                stretch_median_p95=stretch.round(2).tolist(),
            )
    print(name, result["slots"][name], flush=True)
if layered:
    materials = json.loads((export / "materials.json").read_text())["slots"]
    for k, item in materials.items():
        assert item["values"] == settings[k]
        assert all(item["images"][label] == v for label, v in links[k].items())
    result["material_images"]["Runner_Chitin"]["Height"] = "Runner_Plate_Height.png"
(export / "uv-check.json").write_text(json.dumps(result, indent=2) + "\n")
