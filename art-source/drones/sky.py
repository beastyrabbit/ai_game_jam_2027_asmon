"""Static traffic catalogue. Run with the family export root as output directory."""

import json
import sys
from math import tau
from pathlib import Path

import bpy
import numpy as np

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here))
sys.dont_write_bytecode = True
import export_set as ex
import forge as f
from forms_drone import B, C, L, P, S, block, link, rod
from kit import OUT, mesh, reset
from modules import polar, sides


def lamp():
    f.cap(C, 0, 0, 1, 10, 26, n=8)
    f.cap(B, 0, 0, -12, 14, 6, n=8)
    f.cap(L, 0, 0, -19, 7, 9, n=8)
    for i in range(3):
        a = tau * i / 3
        c = polar(22, a, 5)
        rod(f.T, polar(8, a, 6), c, 5, 4, 0)
        f.cap(f.D, *c, 6, 14, n=6)
        f.cap(C, c.x, c.y, 10, 7, 6, n=6)


def post():
    block(C, (0, 0, 0), (29, 18, 42), 0)
    block(f.D, (0, 0, 7), (30, 19, 6), 0)
    block(P, (0, 11, -4), (22, 5, 15), 0)
    block(B, (0, 14, -1), (7, 2, 4), 0)
    for s in sides:
        block(f.T, (13 * s, 0, 13), (6, 57, 6), 0)
        for t in sides:
            block(f.D, (13 * s, 27 * t, 13), (18, 16, 10), 0)
            block(C, (13 * s, 27 * t, 18), (14, 14, 5), 0)


def longhand():
    block(f.T, (0, 0, 0), (240, 17, 12), 0)
    block(C, (-12, 0, 5), (132, 23, 10), 0)
    block(L, (119, 0, 0), (4, 14, 6), 0)
    for s in sides:
        block(f.D, (81 * s, 0, 0), (24, 94, 12), 0)
        for j in sides:
            f.cap(B, 81 * s, 46 * j, 0, 17, 15, n=8)
            f.cap(C, 81 * s, 46 * j, 7, 13, 7, n=8)


def loom():
    for s in sides:
        block(f.T, (0, 52 * s, 0), (296, 22, 33), 0)
        block(C, (131 * s, 0, 0), (22, 115, 23), 0)
        for x in range(-130, 131, 52):
            f.cap(f.D, x, 77 * s, 2, 23, 27, n=6)
            f.cap(C, x, 77 * s, 14, 20, 7, n=6)


def portal():
    block(f.T, (0, 0, 220), (360, 1640, 180), 0)
    block(C, (0, 0, 323), (280, 1020, 75), 0)
    for s in sides:
        block(f.O, (0, 720 * s, 89), (560, 360, 485), 0)
        block(f.D, (0, 720 * s, -144), (440, 305, 147), 0)
        rod(S, (0, 500 * s, 195), (0, 365 * s, -306), 37, 38, 0)
        block(f.D, (0, s * 400, -312), (260, 77, 145), 0)
    block(B, (0, 0, -327), (232, 1110, 92), 0)


def wing():
    # Fourteen edge points across both wings leave room for three containers.
    for s in sides:
        f.plate(
            f.T,
            [
                (520, 0),
                (-205, s * 1600),
                (-360, s * 1600),
                (-202, s * 710),
                (-372, s * 238),
                (-312, 0),
            ],
            0,
            116,
            0,
        )
        block(C, (-222, s * 1290, 26), (242, 340, 143), 0)
        block(f.D, (-187, s * 542, 28), (473, 183, 187), 0)
    block(C, (81, 0, 22), (804, 266, 206), 0)
    for y in (-396, 0, 396):
        block(f.O, (-44, y, -172), (465, 226, 242), 0)


extras = {
    "D03_Lamplighter": (lamp, (0, 12, -9)),
    "D04_PennyPost": (post, (13, 28, 18)),
    "D09_Longhand": (longhand, (81, 46, 10.5)),
    "D23_Loom": (loom, (130, 77, 17.5)),
    "H01_Portal18m": (portal, (0, 856, -91)),
    "H02_Wing32m": (wing, (-224, 1450, 85)),
}
# Absolute rest positions in each exported mesh, before applying the centre offset.
lights = {
    "Telltale": (33, 5, 23),
    "Mote": (5.1, 8.45, 31.5),
    "Watchbill": (-59, 86, 111),
    "Sextant": (0, 54, 43),
    "Skim": (-46, 172, 124),
    "Towline": (165, 12, 253),
}
beacon = [0.910, 0.659, 0.220]
rows = []


def check(path, entry=None):
    ex.bk.reset()
    bpy.ops.import_scene.fbx(filepath=str(path))
    (obj,) = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    assert obj.data.materials[0].name == "M_DCH_Sky" and len(obj.data.materials) == 1
    assert obj.data.color_attributes.get("SkyColor")
    assert obj.location.length < 0.001
    if entry is not None:
        assert ex.bk.tris(obj) == entry["triangles"]
        assert np.allclose(ex.bounds(obj), entry["bounds_cm"], atol=0.001)
    return {"triangles": ex.bk.tris(obj), "bounds_cm": ex.bounds(obj)}


def row(key, path, entry, light, load=None):
    assert entry["triangles"] <= (160 if key.startswith("H") else 600)
    lo, hi = np.array(entry["bounds_cm"])
    x, y, z = light
    pts = np.array([(x, s * y, z) for s in sides])
    assert (lo <= pts).all() and (hi >= pts).all(), (key, lo, hi, pts)
    rows.append(
        {
            "id": key,
            "mesh": path.relative_to(OUT).as_posix(),
            "cargo": load,
            "size_cm": (hi - lo).round(3).tolist(),
            "offset_cm": (-(lo + hi) / 2).round(3).tolist(),
            "paint_rgb_linear": [0.68, 0.32, 0.065]
            if key.startswith(("D15", "H"))
            else [0.57, 0.45, 0.32],
            "lights_cm": pts.tolist(),
            "triangles": entry["triangles"],
            "bytes": path.stat().st_size,
        }
    )


if "build" in sys.argv:
    (OUT / "Sky").mkdir(exist_ok=True)
    for key, (build, light) in extras.items():
        reset()
        link("chassis", (0, 0, 0), "root")
        build()
        mesh("Traffic", 100, 0, 100)
        obj = bpy.data.objects["Traffic_chassis"]
        obj.location = (0, 0, 0)
        ex.write_sky(obj, f"Sky/SM_{key}.fbx")

# Read the delivered forms, including the independent files when only refreshing the index.
for key, (_, light) in extras.items():
    path = OUT / f"Sky/SM_{key}.fbx"
    data = check(path)
    row(
        key,
        path,
        data,
        light,
        {"H01_Portal18m": "bridge", "H02_Wing32m": "containers"}.get(key),
    )
for name, light in lights.items():
    path = OUT / name / (name + ".json")
    data = json.loads(path.read_text())
    for tag in ("sky", "sky_empty"):
        if tag in data:
            info = data[tag]
            model = path.parent / info["file"]
            check(model, info)
            row(
                data["plan"] + "_" + name,
                model,
                info,
                light,
                ("cargo_ore_pod" if tag == "sky" else "empty")
                if name == "Towline"
                else None,
            )
assert len({(r["id"], r["cargo"]) for r in rows}) == len(rows)
catalogue = {
    "schema": 1,
    "units": "cm",
    "forward": "+X",
    "up": "+Z",
    "material": "M_DCH_Sky",
    "color_attribute": "SkyColor",
    "light_rgb_linear": beacon,
    "cast_shadows": False,
    "collision": "none",
    "meshes": sorted(rows, key=lambda r: r["id"]),
}
(OUT / "himmel.json").write_text(json.dumps(catalogue, indent=2) + "\n")
print("FBX", len(rows), sum(r["bytes"] for r in rows))
