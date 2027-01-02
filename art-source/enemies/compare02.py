"""Reimport and compare the unmodified beetles with their earlier FBX meshes."""

import sys
from pathlib import Path
import numpy as np

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent / "lib"))
from check_ground import import_fbx
import blkit as bk

old, new = [Path(p).resolve() for p in sys.argv[sys.argv.index("--") + 1 :]]


def values(seq, attr, size, dtype="f"):
    a = np.empty((len(seq), size), dtype)
    seq.foreach_get(attr, a.ravel())
    return a


def read(path):
    bk.reset()
    _, (obj,) = import_fbx(path)
    m = obj.data
    rows = dict(
        vertices=values(m.vertices, "co", 3),
        loops=values(m.loops, "vertex_index", 1, "i"),
        normals=values(m.corner_normals, "vector", 3),
        slots=values(m.polygons, "material_index", 1, "i"),
        colors=values(m.color_attributes["Wear"].data, "color", 4)[:, :3],
        uv=values(m.uv_layers["Stock"].data, "uv", 2),
    )
    names = [g.name for g in obj.vertex_groups]
    rows["weights"] = [
        sorted((names[g.group], g.weight) for g in v.groups) for v in m.vertices
    ]
    if m.shape_keys:
        for key in m.shape_keys.key_blocks[1:]:
            rows[key.name] = values(key.data, "co", 3)
    return rows


for folder in ("Runner02", "Spitter02"):
    paths = sorted((old / folder).glob("SK_*.fbx"))
    assert len(paths) == 4
    for path in paths:
        a = read(path)
        b = read(new / folder / path.name)
        assert set(b) - set(a) == {"Elder" if folder == "Runner02" else "Caustic"}
        assert a.pop("weights") == b.pop("weights")
        for key in a:
            assert np.array_equal(a[key], b[key]), (
                path.name,
                key,
                np.max(abs(a[key] - b[key])),
            )
        print(path.name, "OK", flush=True)
