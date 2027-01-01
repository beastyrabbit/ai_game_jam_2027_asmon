"""Rebuild the comparison in a separate scratch directory. Never save the game scene."""

import json
import sys
from math import radians
from pathlib import Path

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here.parent), str(here)]
import bastion
import bpy
import coating
import common
import forge
import journey
import landing
import measure
from build_graybox import COLORS
from forms import Part
from mathutils import Matrix


def load_mesh(folder, file, key, mats, slots, scale=1, ratio=1):
    with bpy.data.libraries.load(str(folder / (file + ".blend")), link=False) as (src, dst):
        assert key in src.meshes, key
        dst.meshes = [key]
    mesh = dst.meshes[0]
    mesh.transform(Matrix.Scale(scale, 4))
    ids = [p.material_index if len(slots) > 1 else 0 for p in mesh.polygons]
    mesh.materials.clear()
    for k in slots:
        mesh.materials.append(mats[k])
    mesh.polygons.foreach_set("material_index", ids)
    if key in ("Bank_Salt", "Bank_Rust"):
        mesh.materials[1] = mats["Rail"]
        mesh.materials[2] = mats["RailRed"]
    elif key == "Bank_Beacon":
        mesh.materials[0] = mats["Cage"]
        mesh.materials[4] = mats["Collar"]
    obj = bpy.data.objects.new(key, mesh)
    bpy.context.scene.collection.objects.link(obj)
    if ratio < 1:
        m = obj.modifiers.new("Reduce", "DECIMATE")
        m.ratio = ratio
        bpy.context.view_layer.objects.active = obj
        bpy.ops.object.modifier_apply(modifier=m.name)
    forge.project(mesh)
    obj.hide_render = True
    return forge.finish(obj, bevel=False)


def setup(sc, samples, width):
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = samples
    sc.cycles.use_denoising = True
    sc.cycles.max_bounces = 5
    sc.render.resolution_percentage = 100
    sc.render.resolution_x = width
    sc.render.image_settings.file_format = "PNG"
    sc.view_settings.view_transform = "AgX"
    sc.view_settings.look = "None"
    sc.view_settings.exposure = -1.68
    sc.world.use_nodes = True
    tree = sc.world.node_tree
    sky = tree.nodes.new("ShaderNodeTexSky")
    sky.sky_type = "MULTIPLE_SCATTERING"
    sky.sun_elevation = radians(27)
    sky.sun_rotation = radians(54)
    sky.sun_size = radians(2.4)
    bg = next(i for i in tree.nodes if i.type == "BACKGROUND")
    bg.inputs[1].default_value = 0.48
    tree.links.new(sky.outputs[0], bg.inputs[0])


def fittings(folder):
    mats = coating.materials(folder / "maps")
    slots = ["Iron", "Enamel", "Primer", "Rubber", "Zinc", "Sodium"]
    bank = {
        k: load_mesh(folder, "Brustwehr", "Bank_" + k, mats, slots, 0.01) for k in ("Salt", "Rust", "Beacon")
    }
    socket = load_mesh(folder, "modular_electric_cables", "Cube.057", mats, ["Rubber"])
    rocks = load_mesh(
        folder, "sand_rocks_small_01", "sand_rocks_small_type_01_remesh.005", mats, ["Stone"], ratio=0.053
    )
    models = {str(i): forge.wall(mats, i, bank["Beacon"], socket) for i in (7, 8, 9)}
    models.update(
        SM_Cult_Gelenkfuss=forge.leg(mats),
        SM_Cult_Kabel=forge.cable(mats),
        SM_Cult_Kiste=forge.case(mats),
        SM_Landing_Deck=forge.deck(mats),
        SM_Landing_Bodenlicht=forge.lamp(mats),
    )
    bank["Base"] = forge.pedestal(mats)
    return models, bank, rocks


def main(folder, plants, width, samples, *views):
    folder, plants = Path(folder), Path(plants)
    assert folder.is_absolute() and Path(common.ROOT) not in folder.resolve().parents
    width = int(width)
    journey.LIB["Landing"] = landing.KIT
    site = journey.Site("landing")
    site.delivered = False
    sc = site.scene
    setup(sc, int(samples), width)
    for r in json.loads((journey.ROOT / "landing/szene.json").read_text())["instances"]:
        if r["mesh"].startswith("SM_Landing_Brust") or r["mesh"] == "SM_Landing_Geroell":
            continue
        if r["mesh"].startswith("SM_Landing_Schutzwand"):
            r["mesh"] = "SM_Landing_Schutzwand"
        x, y, _z = journey.metres(r["cm"])
        if r.get("hidden") or y > 201 or y < 87 or x < -45 or x > 30:
            continue
        if r["zone"] in ("aussen_deck", "aussen_zufahrt"):
            site.rows.append(r)
    site.put("Cult_Kiste", (-30.43, 191.58, 8), -17)
    journey.LIB["Bastion"] = bastion.KIT
    for r in json.loads((journey.ROOT / "bastion/szene.json").read_text())["instances"]:
        if not r.get("hidden") and r["cm"][1] > 2400:
            site.rows.append(r)
    site.load(plants)
    models, bank, rocks = fittings(folder)
    print("Stock", [(k, common.triangles(v)) for k, v in models.items()], flush=True)
    for k, obj in models.items():
        name = "SM_Landing_Schutzwand" if k.isdecimal() else k
        measure.check_size(obj, site.parts[name][0])
    old, new = [], []

    def place(src, pos, angle=0, scale=(1, 1, 1), group=new):
        obj = bpy.data.objects.new("Fit", src.data)
        sc.collection.objects.link(obj)
        obj.location = pos
        obj.rotation_euler.z = radians(angle)
        obj.scale = scale
        group.append(obj)
        return obj

    for obj, row in zip(site.objects, site.rows, strict=True):
        x, y, _ = obj.location
        key = row["mesh"]
        if key == "SM_Landing_Schutzwand" and -28.1 < x < -19.9:
            old.append(obj)
            place(models[str(round((x + 28) / 4) + 7)], obj.location)
        if key in models and -34.1 < x < -17.9 and 187 < y < 199:
            old.append(obj)
            place(models[key], obj.location, -row["yaw"], obj.scale)
    for i, x in enumerate((-29.64, -28, -26.38, -23.9, -21.45)):
        place(rocks, (x, 191.12, 8.005), i * 37, (0.29, 0.21, 0.23))
    for _, kind, c, size, angle, _ in journey.boxes("aussen_dach"):
        if tuple(round(a, 2) for a in c) not in ((0, -23.9, 24.5), (0, -21, 23.75)):
            continue
        part = Part(0)
        part.box(kind, c, size)
        original = part.object(kind, {kind: common.material("Block_" + kind, COLORS[kind])})
        if kind == "rail":
            old.append(original)
    assert any(o.name.startswith("rail") for o in old)
    assert len(old) == 27
    for i in range(14):
        x = (i - 6.5) * 12 / 14
        place(bank["Base"], (x, -23.9, 24))
        place(
            bank["Rust" if i in (0, 4, 9, 13) else "Salt"],
            (x, -23.92, 24.3325),
            180,
            (12 / 14 / 0.86, 0.93, 1),
        )
        if i in (1, 5, 8, 12):
            place(bank["Beacon"], (x, -23.92, 25))
    shots = {
        "eye": ((-32.65, 195.47, 9.65), (-26.74, 190.54, 9.18), 27, 0.66),
        "rail": ((-2.04, -21.23, 25.65), (0.26, -23.91, 24.74), 31, 0.326),
        "bank": ((0.47, -22.395, 25.36), (1.37, -23.89, 24.932), 40, 0.416),
        "low": ((-28.889, 192.158, 9.37), (-27.788, 190.54, 9.152), 41, 0.66),
        "side": ((-29.375, 192.094, 9.448), (-27.94, 190.54, 9.387), 35, 0.66),
        "upper": ((-28.64, 191.91, 9.994), (-29.564, 190.55, 10.168), 40, 0.66),
        "close": ((-29.88, 192.05, 9.66), (-28.9, 190.48, 9.525), 45, 0.66),
    }
    for view in views:
        if view == "export":
            measure.export(folder, site, models, bank, rocks, new)
            continue
        shot, mode = view.split("-")
        eye, target, lens, aspect = shots[shot]
        for obj in old:
            obj.hide_render = mode != "old"
        for obj in new:
            obj.hide_render = mode == "old"
        sc.view_layers[0].material_override = (
            common.material("Clay", (0.33, 0.33, 0.33)) if mode == "gray" else None
        )
        common.camera(sc, eye, target, lens)
        sc.render.resolution_y = round(aspect * width)
        sc.render.filepath = str(folder / (view + ".png"))
        bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    main(*sys.argv[sys.argv.index("--") + 1 :])
