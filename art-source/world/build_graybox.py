"""Build the gray rooms. Run: blender -b --factory-startup --python-exit-code 1 -P art-source/world/build_graybox.py

Every box is its own convex collision shape. All files share the world origin, so the parts
fit together when each is placed at (0, 0, 0) in Unreal. Ceilings are separate files.
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
from mathutils import Matrix, Vector

import common
import graybox_layout as layout

COLORS = {
    "floor": (0.33, 0.35, 0.37), "wall": (0.62, 0.60, 0.55), "ceiling": (0.45, 0.45, 0.45),
    "ramp": (0.75, 0.62, 0.30), "cover": (0.30, 0.45, 0.33), "door": (0.70, 0.25, 0.20),
    "rail": (0.80, 0.78, 0.72), "machine": (0.10, 0.18, 0.22), "egg": (0.90, 0.45, 0.10),
}
FACES = [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]


def corners(b):
    rot = Matrix.Rotation(math.radians(b["yaw"]), 4, "Z") @ Matrix.Rotation(-math.radians(b["pitch"]), 4, "Y")
    m = Matrix.Translation(b["center"]) @ rot
    x, y, z = (s / 2 for s in b["size"])
    return [m @ Vector(p) for p in ((-x, -y, -z), (x, -y, -z), (x, y, -z), (-x, y, -z),
                                    (-x, -y, z), (x, -y, z), (x, y, z), (-x, y, z))]


def build_objects():
    boxes, markers = layout.build()
    mats = {k: common.material(f"M_Grau_{k}", c) for k, c in COLORS.items()}
    groups = {}
    for b in boxes:
        zone = b["zone"] + ("_decke" if b["kind"] == "ceiling" else "")
        groups.setdefault(zone, []).append(b)
    out = {}
    for zone, items in groups.items():
        kinds = sorted({b["kind"] for b in items})
        verts, faces, slots, uvs, hulls = [], [], [], [], []
        for b in items:
            base, pts = len(verts), corners(b)
            verts += pts
            hulls.append((pts, FACES))
            x, y, z = b["size"]
            for face, (u, v) in zip(FACES, ((y, x), (x, y), (x, z), (y, z), (x, z), (y, z))):
                faces.append([base + i for i in face])
                slots.append(kinds.index(b["kind"]))
                uvs += [(0, 0), (u, 0), (u, v), (0, v)]       # 1 UV unit = 1 m
        obj = common.mesh_object("SM_Grau_" + zone, verts, faces, [mats[k] for k in kinds], slots)
        layer = obj.data.uv_layers.new(name="UVMap")
        layer.data.foreach_set("uv", [c for uv in uvs for c in uv])
        obj.hide_render = False
        out[zone] = (obj, hulls)
    return boxes, markers, out


def main():
    common.reset()
    boxes, markers, groups = build_objects()
    stats = {}
    for zone, (obj, hulls) in groups.items():
        path = os.path.join(common.EXPORT, "graybox", obj.name + ".fbx")
        size = common.export_fbx(path, obj.name, [obj], hulls)
        stats[obj.name] = dict(dreiecke=common.triangles(obj), kollisionsformen=len(hulls), bytes=size)
    write_layout(boxes, markers)
    total = dict(dateien=len(stats), dreiecke=sum(s["dreiecke"] for s in stats.values()),
                 kollisionsformen=sum(s["kollisionsformen"] for s in stats.values()),
                 bytes=sum(s["bytes"] for s in stats.values()))
    common.write_json(os.path.join(common.NOTES, "messwerte-graybox.json"), {"summe": total, "teile": stats})
    print("TOTAL", total)


def write_layout(boxes, markers):
    # Same rooms as plain numbers for Unreal: centimetres, Y mirrored, degrees as FRotator.
    ue = lambda p: [round(100 * p[0], 2), round(-100 * p[1], 2), round(100 * p[2], 2)]
    common.write_json(os.path.join(common.EXPORT, "graybox", "graybox.json"), {
        "units": "Unreal centimetres, Z up, FRotator degrees",
        "outside": {"arrivalOpen": ["tor_nord"],
                    "openAfterH2": ["sperre_vorplatz", "sperre_osttor", "sperre_suedtor"],
                    "outerGates": ["tor_nord", "tor_ost", "tor_sued"], "roofGate": "sperre_dach",
                    "ladder": [ue(m["pos"]) for m in markers if m["kind"] == "ladder"]},
        "lift": {"activate": "broodmother_dead", "movingZones": layout.CAR,
                 "openAtBottom": ["nest_sperre", "nest_einstieg"],
                 "openAtTop": ["porter_sperre", "nest_ausstieg"],
                 "path": [ue(point) for point in layout.LIFT_PATH]},
        "boxes": [dict(zone=b["zone"], kind=b["kind"], center=ue(b["center"]),
                       size=[round(100 * s, 2) for s in b["size"]],
                       yaw=round(-b["yaw"], 4), pitch=round(b["pitch"], 4)) for b in boxes],
        "markers": [{**m, "pos": ue(m["pos"]), **({"yaw": -m["yaw"]} if "yaw" in m else {})} for m in markers],
    })


if __name__ == "__main__":
    if "--markers" in sys.argv:
        write_layout(*layout.build())
    else:
        main()
