"""Pack the actual classic LOD triangles, preserving split UVs and mask slots."""

from pathlib import Path

exec((Path(__file__).parent / "geometry.py").read_text())
from functools import lru_cache


@lru_cache(None)
def parts(key):
    result = []
    objects = models(key)
    for i in range(4):
        if key + "_LOD" + str(i) not in objects:
            break
        e = objects[key + "_LOD" + str(i)]
        idx = np.array(val(e, b"PolygonVertexIndex"), "i").reshape(-1, 3)
        idx[:, 2] = ~idx[:, 2]
        uv = [x for x in e.elems if x.id == b"LayerElementUV"][-1]
        xy = np.array(val(uv, b"UV"), "f").reshape(-1, 2)[val(uv, b"UVIndex")]
        slots = np.array(
            val(
                next(x for x in e.elems if x.id == b"LayerElementMaterial"),
                b"Materials",
            ),
            "i",
        )
        if len(slots) == 1:
            slots = np.full(len(idx), slots[0], "i")
        result.append((coords(e)[idx.ravel()], xy, slots))
    return result


forms = read(dest / "Formen.json")
for tag, f in forms.items():
    for l, level in enumerate(f["levels"]):
        groups = {}

        def add(key, l, q):
            xyz, uv, slots = parts(key)[l]
            vertices = (
                np.column_stack((xyz @ q[:3, :3].T + q[:3, 3], uv))
                .astype("f")
                .reshape(-1, 3, 5)
            )
            for s in np.unique(slots):
                texture = (
                    "Rinde"
                    if key in f["wood"]
                    else "Bueschel"
                    if s
                    else "Wetland"
                    if key.startswith("SM_P_")
                    else "Honig"
                    if "Faecher" in key
                    else "Krone"
                )
                groups.setdefault(texture, []).append(vertices[slots == s])

        for k in f["wood"]:
            add(k, l, np.eye(4))
        for i, r in enumerate(f["canopy"]):
            sl = level["canopy"][r["mesh"]]
            if sl >= 0 and i not in level["omit"]:
                add(r["mesh"], sl, np.array(matrix(r)))
        assert sum(len(a) for g in groups.values() for a in g) == level["triangles"]
        np.savez(
            cache / (tag + str(l) + ".npz"),
            **{k: np.concatenate(g).reshape(-1, 5) for k, g in groups.items()},
        )
print("Packed", len(forms) * 4)
