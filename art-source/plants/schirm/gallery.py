"""Render compact wood without leaves so each union can be inspected."""

import bpy, json, sys
from pathlib import Path
from mathutils import Vector as V

src = Path(__file__).resolve().parents[1]
folder = src.parent / "export/plants/waldholz"
cache = Path(sys.argv[-1])
bpy.ops.wm.open_mainfile(filepath=str(src / "shore/Ufer.blend"), load_ui=False)
sc = bpy.context.scene
for ob in sc.objects:
    ob.hide_render = True
material = next(
    o for o in sc.objects if o.name.startswith("SM_Nah_Hohlstamm_")
).data.materials[0]
plain = material
exec((src / "hain/material.py").read_text())
sc.view_settings.exposure = -3.11
sc.cycles.samples = 6
sc.render.resolution_x = 720
sc.render.resolution_y = 640
sc.render.resolution_percentage = 100
cam = sc.camera = sc.objects["Ufer"]
cam.data.type = "ORTHO"
cam.data.clip_end = 16000
from mathutils import Euler
from math import radians

recipes = json.loads((folder / "Baum-Rezepte.json").read_text())
complete = "complete" in sys.argv
if complete:
    with bpy.data.libraries.load(str(src / "Baumgarten.blend"), link=False) as (a, b):
        b.meshes = [
            m for m in a.meshes if m.startswith(("SM_Dach_", "SM_P_", "SM_Auf_"))
        ]
        b.materials = [
            "M_Baumdach_Honig",
            "M_Baumdach_Moos",
            "M_Baumdach_Karmin",
            "M_Wetland",
            "M_Aufsitzer",
        ]
    pool = {m.name: m for m in b.meshes}
    mats = b.materials
    if "Hohl" in sys.argv:
        exec((src / "benchmark/read_crown.py").read_text())
        solid = next(
            o for o in sc.objects if o.name.startswith("SM_Nah_Laub")
        ).data.materials[0]
        pool["SM_Wald_Krone0"] = read_crown(folder.parent / "benchmark", solid)
        sc.cycles.transparent_max_bounces = 64
for family in sys.argv[sys.argv.index("--") + 1 + int(complete) : -1]:
    material = bark(plain, family)
    parts = []
    for name in json.loads((folder / (family + ".json")).read_text()):
        with bpy.data.libraries.load(
            str(cache / (name.split("_")[1] + ".blend")), link=False
        ) as (a, b):
            b.meshes = [name + "_LOD0"]
        m = b.meshes[0]
        m.materials[0] = material
        ob = bpy.data.objects.new(name, m)
        sc.collection.objects.link(ob)
        parts.append(ob)
    if complete:
        for row in (
            recipes[family]["canopy"]
            + json.loads((folder / (family + "-Auflage.json")).read_text())["sockets"]
        ):
            name = row["mesh"]
            ob = bpy.data.objects.new(name, pool[name])
            sc.collection.objects.link(ob)
            if name == "SM_Wald_Krone0":
                parts.append(ob)
                continue
            slot = ob.material_slots[0]
            slot.link = "OBJECT"
            slot.material = mats[
                4
                if name.startswith("SM_Auf_")
                else 3
                if name.startswith("SM_P_")
                else 2
                if "Segel" in name
                else 0
                if "faecher" in name.lower()
                else 1
            ]
            x, y, z = row["cm"]
            ob.location = (x, -y, z)
            ob.rotation_euler = Euler(
                tuple(map(radians, (row["roll"], -row["pitch"], -row["yaw"])))
            )
            ob.scale = row["scale"]
            parts.append(ob)
    bpy.context.view_layer.update()
    pts = [ob.matrix_world @ V(v) for ob in parts for v in ob.bound_box]
    lo, hi = [V(tuple(op(p[i] for p in pts) for i in range(3))) for op in (min, max)]
    origin = (lo + hi) * 0.5
    cam.location = origin + V((800, -6000, 890))
    cam.rotation_euler = (origin - cam.location).to_track_quat("-Z", "Y").to_euler()
    cam.data.ortho_scale = max((hi - lo).x * 1.14, (hi - lo).z * 1.33)
    sc.render.filepath = str(
        cache / (family + ("-full.png" if complete else "-wood.png"))
    )
    bpy.ops.render.render(write_still=True)
    for ob in parts:
        bpy.data.objects.remove(ob, do_unlink=True)
