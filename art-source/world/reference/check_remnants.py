"""Measure the shipped meshes and light paths without rendering a camera view."""

import sys
from math import cos, radians, sin
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import bpy
from corekit import meters, read, root
from mathutils import Euler, Matrix, Vector
from mathutils.bvhtree import BVHTree


def load(key, level=0):
    (path,) = root.glob("*/" + key + ".fbx")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(path), use_image_search=False, use_anim=False)
    obj = bpy.data.objects[key + f"_LOD{level}"]
    return [obj.matrix_world @ v.co for v in obj.data.vertices], [
        tuple(f.vertices) for f in obj.data.polygons
    ]


def transform(row):
    angles = Euler(tuple(radians(v) for v in (row["roll"], -row["pitch"], -row["yaw"])))
    return Matrix.LocRotScale(meters(row["cm"]), angles, Vector(row.get("scale", (1, 1, 1))))


def access(scene):
    rows = scene["instances"]
    for key in ("Gurtkiste", "Wimpel", "Laub", "Leitung", "Bodenlicht"):
        owners = [r for r in rows if r["zone"] == "aussen_dach" and r["mesh"].endswith("_" + key)]
        assert owners and not any(r.get("useUCX") for r in owners)
        gap = 10
        for level in range(3):
            vertices, _ = load(owners[0]["mesh"], level)
            for row in owners:
                matrix = transform(row)
                gap = min(gap, min(abs((matrix @ v).y + 15) for v in vertices))
        print(key, "from centre", round(gap, 4))
        assert gap >= 2 - 1e-5, (key, gap)
    (lamp,) = [l for l in scene["lights"] if rows[l["ownerIndex"]]["zone"] == "raum2_licht"]
    assert lamp["source"] == "Standleuchte"
    (pedestal,) = [r for r in rows if r["mesh"] == "SM_Passage_Lampenstein"]
    for level in range(3):
        vertices, _ = load(pedestal["mesh"], level)
        assert max(max(abs(v.x), abs(v.y)) for v in vertices) <= 0.5001
        assert abs(max(v.z for v in vertices) - 0.5) < 1e-5
    assert meters(pedestal["cm"]) + Vector((0, 0, 0.5)) == meters(rows[lamp["ownerIndex"]]["cm"])


def settings(scene):
    (table,) = [
        r
        for r in read("descent/szene.json")["instances"]
        if r["mesh"] == "SM_Quartier_Esstisch" and r["yaw"] == -90
    ]
    (light,) = [l for l in scene["lights"] if l["source"] == "SM_Passage_Pendelleuchte"]
    assert light["kind"] == "point" and light["intensityCd"] > 0
    source = transform(table).inverted() @ meters(light["cm"])
    lamp = scene["instances"][light["ownerIndex"]]
    points, faces = load(table["mesh"])
    shade, _ = load(lamp["mesh"])
    to_table = transform(table).inverted() @ transform(lamp)
    assert source.z < min((to_table @ v).z for v in shade)
    tree = BVHTree.FromPolygons(points, faces)
    hits = []
    # Probe actual points on the rolled cup rim and spoon handle in mess.setting.
    for row in (-1, 0, 1):
        for side in (-1, 1):
            t = 3 * row + side
            x = side * (0.291 + 0.018 * cos(7 * t))
            y = row * 0.714 + 0.018 * sin(2.42 * t)
            cx = 0.116 * side + 0.009 * cos(t)
            cy = row * 0.714 + side * (0.208 + 0.011 * sin(t))
            for q in (
                (cx + 0.063, cy, 1.09 - 0.008 * (row + 1)),
                (x + 0.113 * side, y - 0.231 * side + 0.016, 0.938),
            ):
                target = Vector(q)
                nearest = tree.find_nearest(target)[0]
                assert (nearest - target).length < 0.003, (target, nearest)
                ray = nearest - source
                assert ray.length * 100 < light["rangeCm"]
                hit = tree.ray_cast(source, ray.normalized(), ray.length - 0.001)[0]
                assert hit is None, (row, side, nearest, hit)
                hits.append(ray.length)
    print("Table", len(hits), "clear rays, distances", min(hits), max(hits))


scene = read("passage/szene.json")
settings(scene)
access(scene)
