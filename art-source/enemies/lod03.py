"""Simplify the runner by selecting matching rows on both sides of each shell."""

from pathlib import Path
import json, shutil
import bpy, numpy as np
import meshkit as mk, blkit as bk, rigkit, runner, elder02, delivery
from check_ground import import_fbx

root = Path(__file__).resolve().parents[1] / "export/enemies"


def selected(p, lod, plates):
    key = p.chart.name
    base = key.removesuffix("_in")
    inner = key != base
    if key in ("nerve", "inclusion") and lod >= 2:
        return
    if key in ("capillary", "sinew", "ocellus0", "ocellus1", "moss_pad") and lod >= 2:
        return
    if lod == 3 and (
        base
        in (
            "toe_plate",
            "crown",
            "shutter",
            "cornea",
            "gum0",
            "gum1",
            "tooth",
            "tongue",
            "palate",
        )
        or key.startswith("core_")
    ):
        return
    scale = [0, 0.58, 0.379, 0.218][lod]
    if key.startswith("core_") or key in (
        "capillary",
        "nerve",
        "sinew",
        "inclusion",
        "moss_pad",
    ):
        scale *= 0.70
    if base in (
        "vane",
        "vane_ridge",
        "tusk",
        "nose",
        "eye",
        "cornea",
        "shutter",
        "organ",
        "fan",
    ):
        scale *= 1.17
    if key == "cornea" and lod == 2:
        scale = 0.58
    if lod == 3:
        if base in (
            "vane",
            "vane_ridge",
            "vane_skirt",
            "tibia_cuff",
            "fan",
            "femur_plate",
            "neck1",
            "neck2",
        ):
            scale *= 0.78
        if base in ("vane_skirt", "tibia_cuff"):
            scale *= 0.78
        if key in ("tibia", "femur", "jaw"):
            scale *= 1.33
    axes = []
    for axis, n in enumerate(p.P.shape[:2]):

        def picks(m, minimum):
            if hasattr(p, "original"):
                old = p.original[axis] - (0 if inner else 2)
                count = max(
                    minimum, round((old - 1) * scale * [1, 1.03, 1.06, 1][lod]) + 1
                )
                return np.linspace(0, m - 1, min(count, m)).round().astype(int)
            return (
                np.linspace(0, m - 1, min(m, max(minimum, round((m - 1) * scale) + 1)))
                .round()
                .astype(int)
            )

        if base in plates:
            # Outer rows 0 and -1 turn down and meet the return grid at 0 and -1.
            m = n if inner else n - 2
            idx = picks(m, 3 if lod < 3 else 2)
            if lod == 1:
                idx = np.unique(np.r_[idx, 1, m - 2])
            if not inner:
                idx = np.r_[0, idx + 1, n - 1]
        else:
            idx = picks(
                n, (4 if lod < 3 else 3) if axis == 0 else (5 if lod < 3 else 4)
            )
        if lod == 3 and axis == 0 and key in ("wrist", "knee", "palm", "toe", "hip"):
            # Keep closed poles and the load-bearing rings near both ends.
            idx = np.array([0, 2, n - 3, n - 1])
        axes.append(idx)
    loc = np.ix_(*axes)
    chart = mk.Chart(key, p.P[loc], p.chart.mat, flip=p.chart.flip)
    chart.uv = p.chart.uv[loc]
    return mk.Piece(
        chart, chart.P, {k: w[loc] for k, w in p.weights.items()}, False, p.group
    )


def snapshot(obj):
    me = obj.data
    me.calc_loop_triangles()
    uv = np.array([v.uv[:] for v in me.uv_layers["Stock"].data])
    pos = np.array([v.co[:] for v in me.vertices])
    loops = np.array([l.vertex_index for l in me.loops])
    slot = np.repeat(
        [p.material_index for p in me.polygons], [len(p.vertices) for p in me.polygons]
    )
    tri = np.array([t.loops[:] for t in me.loop_triangles])
    e = uv[tri[:, 1:]] - uv[tri[:, :1]]
    assert np.isfinite(uv).all() and uv.min() > 0 and uv.max() < 1
    assert np.min(np.abs(np.linalg.det(e))) > 1e-12
    assert all(
        1 <= len(v.groups) <= 4 and abs(sum(g.weight for g in v.groups) - 1) < 1e-4
        for v in me.vertices
    )
    return pos[loops], uv, slot


def package(folder, grids, names):
    name = "RunnerUE03"
    src = root / "Runner03"
    out = root / name
    out.mkdir(exist_ok=True)
    data = json.loads((src / "Runner03.json").read_text())
    checks = json.loads((src / "uv-check.json").read_text())
    for p in src.glob("*.png"):
        target = folder / "2048" / p.name if p.name.startswith("Runner_Plate_") else p
        shutil.copyfile(target, out / p.name)
    shutil.copyfile(src / "SK_Runner03.fbx", out / f"SK_{name}.fbx")
    data.pop("islands")
    data.pop("tufts")
    data["materials"] = "materials.json"
    data["files"] = {}
    entries = {}
    for i, label in enumerate(names):
        slot = "Runner_" + label
        entries[slot] = dict(
            index=i,
            images=checks["material_images"][slot],
            values=checks["material_settings"][slot],
        )
        if label in data["detail_uv_scale_and_cm"]:
            frequency, height = data["detail_uv_scale_and_cm"][label]
            entries[slot]["relief"] = dict(
                uv_scale=frequency, height_cm=height, strength=0.73
            )
        if label in data["detail_normal"]:
            entries[slot]["detail_normal"] = data["detail_normal"][label]
    settings = checks["texture_settings"] | dict(
        sizes=dict(Body=2048, Plate=2048, Moss=512, Detail=512, Relief=512),
        flip_green_for_directx=["Normal", "Detail"],
    )
    (out / "materials.json").write_text(
        json.dumps(dict(textures=settings, slots=entries), indent=2) + "\n"
    )
    levels(out, grids, names, data, entries, name)


def levels(out, grids, names, data, entries, name):
    layered = name == "Runner04"
    plates = {p.chart.name[:-3] for p in grids if p.chart.name.endswith("_in")}
    for lod in range(4):
        bk.reset()
        tag = f"LOD{lod}"
        path = out / (f"SK_{name}" + ("_" + tag if lod else "") + ".fbx")
        if lod:
            arm = rigkit.armature(runner.skeleton())
            mats = [bpy.data.materials.new("Runner_" + s) for s in names]
            reduced = []
            for i, p in enumerate(grids):
                if (
                    layered
                    and p.chart.name == "moss_pad"
                    and (p.P.shape[1] == 2 or i % 3)
                ):
                    continue
                q = selected(p, lod, plates)
                if q is not None:
                    reduced.append(q)
            obj = bk.to_object(path.stem, reduced, mats, angle=49 if layered else 74)
            obj.data.uv_layers[0].name = "Stock"
            obj.data.color_attributes.new(
                name="Wear", domain="CORNER", type="BYTE_COLOR"
            )
            if layered:
                from growth04 import damage

                damage(obj)
            delivery.limit_weights(obj)
            rigkit.bind(obj, arm)
            data["lods"][tag] = bk.tris(obj)
            print(tag, bk.tris(obj), len(reduced), flush=True)
            xyz, uv, ids = snapshot(obj)
            elder02.export_mesh(str(path), arm, obj)
            bk.reset()
        arm, (obj,) = import_fbx(path)
        assert not bpy.data.actions and len(arm.data.bones) == data["bones"]
        assert [m.name for m in obj.data.materials] == list(entries)
        co, st, slots = snapshot(obj)
        if layered:
            from growth04 import verify

            verify(obj, st, lod, data)
        if lod:
            assert np.allclose(xyz, co, atol=0.0002) and np.array_equal(ids, slots)
            assert np.array_equal(uv, st)
        assert bk.tris(obj) == data["lods"][tag]
        data["files"][tag] = dict(
            file=path.name,
            bytes=path.stat().st_size,
            corners=len(st),
            used_slots=np.unique(slots).tolist(),
        )
    (out / (name + ".json")).write_text(json.dumps(data, indent=2) + "\n")
