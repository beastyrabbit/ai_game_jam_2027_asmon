"""Generate and validate local mushroom transforms for Unreal, in cm."""

from pathlib import Path
from math import degrees, atan2, cos, sin, tau
from random import Random
import bpy, json
from mathutils import Vector as V, Matrix
from mathutils.bvhtree import BVHTree

src = Path(__file__).resolve().parent
bpy.ops.wm.open_mainfile(filepath=str(src / "Nahmodelle.blend"), load_ui=False)


def mesh(name, level):
    return bpy.data.objects["SM_Nah_" + name + "_LOD" + str(level)].data


def surface(m, transform=Matrix.Identity(4)):
    return BVHTree.FromPolygons(
        [transform @ v.co for v in m.vertices], [p.vertices[:] for p in m.polygons]
    )


wood = [surface(mesh("Hohlstamm_1600", l)) for l in range(4)]
bodies = [mesh("Baumpilz", l) for l in range(4)]
anchors = []
for index in range(16):
    rng = Random(index + 330)
    sign = (-1, 1)[index % 2]
    base = 485 + (index // 4) * 128 + rng.uniform(-18, 18)
    azimuth = (-1 if index % 4 < 2 else 1) * rng.uniform(0.52, 1.51)
    cluster = []
    for i in range(rng.randint(2, 4)):
        z = base + 31 * i
        a = azimuth + i * 0.22
        d = V((sign * cos(a), sin(a), 0))
        p, n, _, _ = wood[0].ray_cast(
            V((sign * (174 + 93 * sin((z - 445) / 192)), 0, z)) + d * 340, -d, 420
        )
        if p is None or n.dot(d) < 0.32 or sign * p.x < 100:
            continue
        yaw = atan2(n.y, n.x)
        pitch = rng.uniform(-0.07, 0.15)
        k = rng.uniform(0.72, 1.06) * (1 - i * 0.105)
        scale = V((k, k * rng.uniform(0.68, 1.22), k * 0.86))
        coord = p - n * 6
        matrix = (
            Matrix.Translation(coord)
            @ Matrix.Rotation(yaw, 4, "Z")
            @ Matrix.Rotation(-pitch, 4, "Y")
            @ Matrix.Diagonal((*scale, 1))
        )
        if not all(t.overlap(surface(m, matrix)) for t, m in zip(wood, bodies)):
            continue
        cluster.append(
            dict(
                cm=[round(v, 3) for v in (coord.x, -coord.y, coord.z)],
                yaw=round(-degrees(yaw), 4),
                pitch=round(degrees(pitch), 4),
                roll=0,
                scale=[round(v, 5) for v in scale],
            )
        )
    if cluster:
        anchors.append(cluster)
assert len(anchors) >= 10
data = dict(
    trunk="SM_Nah_Hohlstamm_1600",
    roots=["SM_Nah_Wurzel_" + name for name in ("Bogen", "Flut", "Geflecht")],
    mushroom="SM_Nah_Baumpilz",
    clusters=anchors,
)
(src.parent / "export/plants/detail/Hohlstamm.json").write_text(
    json.dumps(data, indent=2) + "\n"
)
print("Clusters", len(anchors), "Contacts", sum(map(len, anchors)))
