"""Generate contact points on each actual tree, including the additional modular recipes."""

import gzip
from math import atan2, radians
from mathutils import Euler
from mathutils.bvhtree import BVHTree

exec((src / "living/organisms.py").read_text())
# The first three rings form a common woody attachment pad.
pads = []
for lod in range(3):
    pad = Growth(lod)
    pad.pipe(
        [-X * 0.12, X * 0.016, X * 0.094], [0.087, 0.122, 0.039], 8, n=(12, 8, 6)[lod]
    )
    pads.append(pad)
folder = out / "living"
labels = list(json.loads((docs / "aufsitzer.json").read_text()))


def space(row):
    x, y, z = row["cm"]
    turn = Euler(
        tuple(map(radians, (row["roll"], -row["pitch"], -row["yaw"])))
    ).to_matrix()
    return V((x, -y, z)), turn @ Matrix.Diagonal(V(row["scale"]))


def surface(points, faces):
    return BVHTree.FromPolygons(points, faces)


def catalog(record, level):
    pts = []
    faces = []
    for row in record["parts"]:
        key = row["mesh"][5:]
        if key not in ("Ast", "Glatt", "Wulst", "Stelze", "Bogen", "Brett"):
            continue
        pos, m = space(row)
        s = get(key)[level]
        start = len(pts)
        pts.extend(pos + m @ p * 100 for p in s.points)
        faces.extend(tuple(start + i for i in f) for f in s.faces)
    return surface(pts, faces)


def sockets(trees, number, height, tag, targets=None):
    rng = Random(tag)
    result = []

    def seat(start, d, kind, k):
        hit, n, _, _ = trees[0].ray_cast(start, d)
        if hit is None or abs(n.z) > 0.72 or hit.z < 85:
            return
        if n.dot(d) > 0:
            n = -n
        if -n.dot(d) < 0.62:
            return
        if any((hit - other).length < 82 * k for other in taken):
            return
        a = atan2(n.y, n.x)
        axis = ray(a)
        # Keep the attachment inside the woody surface as detail levels change.
        if any(t.find_nearest(hit)[3] > 8 * k for t in trees[1:]):
            return
        if trees[0].ray_cast(hit + axis * 4, axis, 65 * k)[0] is not None:
            return
        origin = hit - axis * 3.5 * k
        row = dict(
            mesh=labels[kind],
            cm=[round(x, 3) for x in (origin.x, -origin.y, origin.z)],
            yaw=round(-degrees(a), 4),
            pitch=round(rng.uniform(-7, 7), 3),
            roll=round(rng.uniform(-11, 11), 3),
            scale=[round(k, 4)] * 3,
        )
        pos, rotation = space(row)
        forward = (rotation @ X).normalized()
        radius = 0.122 if kind else 0.14
        rim = [
            rotation @ ((Y * cos(tau * j / 12) + Z * sin(tau * j / 12)) * radius * 100)
            for j in range(12)
        ]
        for wood, pad in zip(trees, pads):
            # Reject an exposed heel even when the centre overlaps a thin branch.
            for offset in rim:
                first = pos + offset + forward * 11 * k
                if wood.ray_cast(first, -forward, 22 * k)[0] is None:
                    return
            anchor = surface([pos + rotation @ v * 100 for v in pad.points], pad.faces)
            if not wood.overlap(anchor):
                return
        result.append(row)
        taken.append(hit)

    taken = []
    if targets:
        for i, (x, z) in enumerate(targets):
            for attempt in range(170):
                before = len(result)
                p = V(
                    (
                        x + rng.uniform(-1, 1) * attempt * 1.35,
                        -730,
                        z + rng.uniform(-1, 1) * attempt,
                    )
                )
                seat(p, Y, i, 1.22 if i < 3 else 1.05)
                if len(result) > before:
                    break
            assert len(result) == i + 1, (tag, i)
    else:
        for j in range(1200):
            a = rng.uniform(0, tau)
            d = ray(a)
            p = (
                d * 2200
                + Z * rng.uniform(102, min(800, height * 0.64))
                + Z.cross(d) * rng.uniform(-height * 0.18, height * 0.18)
            )
            kind = (number * 5 + len(result) * 2 + rng.randrange(2)) % 6
            seat(p, -d, kind, rng.uniform(0.61, 1.12) * (1 if j < 390 else 0.66))
            if len(result) >= min(8, max(3, int(height / 190))):
                break
    assert result, tag
    return result


Y = V((0, 1, 0))
records = {
    **json.loads((out / "plants.json").read_text()),
    **json.loads(gzip.decompress((out / "variants.json.gz").read_bytes())),
}
placements = {}
for tag, row in records.items():
    if row["number"] > 10:
        continue
    levels = [catalog(row, l) for l in range(3)]
    placements[tag] = sockets(levels, row["number"], row["height_cm"], tag)
    print(tag, len(placements[tag]), flush=True)
with bpy.data.libraries.load(str(src / "Nahmodelle.blend"), link=False) as (a, b):
    b.meshes = [
        m for m in a.meshes if m.startswith(("SM_Nah_Hohlstamm_", "SM_Nah_Schirmbaum_"))
    ]
for tag in (
    "SM_Nah_Hohlstamm_1600",
    "SM_Nah_Schirmbaum_1200",
    "SM_Nah_Schirmbaum_1800",
    "SM_Nah_Schirmbaum_2600",
):
    trees = []
    for l in range(3):
        m = bpy.data.meshes[tag + "_LOD" + str(l)]
        uv = m.uv_layers[0].data
        faces = [
            f.vertices[:]
            for f in m.polygons
            if uv[f.loop_start].uv.x < 0.5 and uv[f.loop_start].uv.y > 0.5
        ]
        trees.append(surface([v.co for v in m.vertices], faces))
    targets = (
        [(246, 571), (-226, 530), (173, 420), (-166, 376), (132, 816), (-258, 605)]
        if "Hohl" in tag
        else None
    )
    placements[tag] = sockets(trees, 1, 1200, tag, targets)
assert len(placements) == 84
(folder / "Aufsitzer.json").write_text(json.dumps(placements, indent=2) + "\n")
print("Trees", len(placements), "Sites", sum(map(len, placements.values())))
