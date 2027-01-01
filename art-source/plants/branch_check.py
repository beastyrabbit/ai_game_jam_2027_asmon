"""Test branch bases against the other components in each tree recipe."""

from mathutils.bvhtree import BVHTree
from mathutils import Vector, Euler
from math import radians
import json
from pathlib import Path
from io_scene_fbx import parse_fbx

folder = Path(__file__).resolve().parents[1] / "export/plants"


def data(e, key):
    return next(p for p in e.elems if p.id == key)


def mesh(key, l):
    root, _ = parse_fbx.parse(str(folder / "parts" / (key + ".fbx")))
    geo = [m for m in data(root, b"Objects").elems if m.id == b"Geometry"][l]
    xyz = data(geo, b"Vertices").props[0]
    faces = data(geo, b"PolygonVertexIndex").props[0]
    return [Vector(p) for p in zip(*[iter(xyz)] * 3)], list(
        zip(*[iter([v if v >= 0 else ~v for v in faces])] * 3)
    )


from functools import lru_cache

mesh = lru_cache(None)(mesh)


def connected(name, record, level):
    if record["number"] > 10:
        return []
    solids = []
    for part in record["parts"]:
        key = part["mesh"]
        if key[5:] not in (
            "Ast",
            "Glatt",
            "Wulst",
            "Stelze",
            "Brett",
            "Spinne",
            "Bogen",
            "Knolle",
            "Rohr",
            "Ranke",
            "Mantel",
        ):
            continue
        pos = Vector(part["cm"])
        pos.y *= -1
        matrix = Euler(
            tuple(map(radians, (part["roll"], -part["pitch"], -part["yaw"])))
        ).to_matrix()
        scale = Vector(part["scale"])
        verts, faces = mesh(key, level)
        pts = [pos + matrix @ (p * scale) for p in verts]
        solids.append(
            (key, pos, BVHTree.FromPolygons(pts, faces, all_triangles=True), scale)
        )
    misses = []
    for i, (key, pos, bvh, scale) in enumerate(solids):
        if key not in ("SM_P_Ast", "SM_P_Glatt", "SM_P_Wulst"):
            continue
        # A capped start can be entirely inside the parent.
        for j, (_, _, other, _) in enumerate(solids):
            if i == j:
                continue
            nearest, normal, _, dist = other.find_nearest(pos)
            if dist < 0.15 or ((pos - nearest).dot(normal) < 0 and dist < 21 * scale.x):
                break
            if bvh.overlap(other):
                break
        else:
            misses.append((name, level, i, tuple(round(x) for x in pos)))
    return misses


if __name__ == "__main__":
    records = json.loads((folder / "plants.json").read_text())
    import gzip

    records.update(
        json.loads(gzip.decompress((folder / "variants.json.gz").read_bytes()))
    )
    misses = [
        e
        for k, r in records.items()
        for level in range(3)
        for e in connected(k, r, level)
    ]
    print("Loose", len(misses), misses[:16])
    assert not misses
