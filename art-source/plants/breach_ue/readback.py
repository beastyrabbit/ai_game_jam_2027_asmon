"""Read the actual FBX vertex, face-corner and slot buffers before comparison."""

import json
import sys
from pathlib import Path

import numpy as np
from io_scene_fbx import parse_fbx

sys.path.insert(0, str(Path(__file__).parent))
from geometry import distortion


def child(o, k):
    return next(e for e in o.elems if e.id == k)


def array(o, k):
    return np.asarray(child(o, k).props[0])


def read(root, d):
    path = root / d["file"]
    assert path.stat().st_size == d["bytes"]
    tree, _ = parse_fbx.parse(str(path))
    settings = child(child(tree, b"GlobalSettings"), b"Properties70")
    assert (
        next(t.props[-1] for t in settings.elems if t.props[0] == b"UnitScaleFactor")
        == 100
    )
    items = child(tree, b"Objects")
    assert not any(e.id in [b"Texture", b"Video"] for e in items.elems)
    materials = {
        e.props[0]: e.props[1].split(b"\0")[0].decode()
        for e in items.elems
        if e.id == b"Material"
    }
    slots = [
        materials[e.props[1]]
        for e in child(tree, b"Connections").elems
        if e.props[1] in materials
    ]
    assert slots == ["M_" + k for k in d["slots"]], (path, slots)
    g = child(items, b"Geometry")
    p = array(g, b"Vertices").reshape(-1, 3).astype("f")
    assert np.allclose([p.min(0), p.max(0)], d["bounds"], atol=1e-5), path
    f = array(g, b"PolygonVertexIndex").reshape(-1, 3).copy()
    assert (f[:, 2] < 0).all() and len(f) == d["triangles"]
    f[:, 2] = ~f[:, 2]
    assert f.min() >= 0 and f.max() < len(p)
    layer = child(g, b"LayerElementUV")
    uv = (
        array(layer, b"UV")
        .reshape(-1, 2)[array(layer, b"UVIndex")]
        .reshape(-1, 3, 2)
        .astype("f")
    )
    indices = array(child(g, b"LayerElementMaterial"), b"Materials")
    if len(indices) == 1:
        indices = np.full(len(f), indices[0], "i")
    assert len(indices) == len(f) and set(indices) == set(range(len(slots))), (
        path,
        indices,
    )
    worst = 0
    for i in range(0, len(f), 100000):
        s = slice(i, i + 100000)
        ratio, det, area = distortion(p[f[s]].astype("d"), uv[s].astype("d"))
        assert np.isfinite(ratio).all() and np.all(det > 0) and np.all(area > 0), (
            path,
            det.min(),
            area.min(),
        )
        worst = max(worst, float(ratio.max()))
    assert worst < 17, (path, worst)
    return p, f, uv, indices, worst


if __name__ == "__main__":
    root = Path(sys.argv[-1])
    table = json.loads((root / "Materials.json").read_text())
    instances = json.loads((root / "Instances.json").read_text())
    report = {}
    for name, rows in sorted(instances.items()):
        meta = json.loads((root / (name + ".json")).read_text())
        matrices = np.array(rows)
        assert (
            np.isfinite(matrices).all()
            and (np.linalg.det(matrices[:, :, :3]) > 0).all()
        )
        assert len(rows) == meta["instances"]
        for d in [meta["A"], *meta["B"]]:
            assert d["slots"] == meta["A"]["slots"]
            for slot in d["slots"]:
                assert meta["materials"][slot] == table[slot]
            if d["file"] in report:
                continue
            worst = read(root, d)[-1]
            report[d["file"]] = round(worst, 4)
        print(name, flush=True)
    assert set(report) == {p.name for p in root.glob("*.fbx")}
    print("FBX", len(report), "worst", max(report.values()), flush=True)
