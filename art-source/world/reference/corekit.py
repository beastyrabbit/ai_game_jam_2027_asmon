"""Small independent world kits. Geometry in metres, all runtime positions in world cm."""

import json
import sys
from math import radians
from pathlib import Path

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parent)]
import bpy
import coating
import common
import field_stock
import fixtures
import forge
import measure
from build_kit import verify_fbx
from forms import Part
from mathutils import Vector
from preview_kit import light, render

root = Path(common.EXPORT)


def read(file):
    return json.loads((root / file).read_text())


def cm(v):
    return [round(a * b, 3) for a, b in zip(v, (100, -100, 100), strict=True)]


def meters(v):
    return Vector((v[0], -v[1], v[2])) * 0.01


class Layout:
    def __init__(self, kit):
        self.prefix = "SM_" + kit.title() + "_"
        self.rows = []
        self.data = {
            "instances": self.rows,
            "lights": [],
            "events": {},
            "attachments": {},
            "replace": [],
            "lodDistanceCm": [800, 2400],
        }
        self.zone = "aussen_hof"
        self.sockets = {}

    def at(self, index, pos):
        return meters(fixtures.world_cm(self.rows[index], pos))

    def put(self, key, pos, yaw=0, scale=None, *, state=None, visible=True, **kw):
        row = {
            "mesh": key if key.startswith("SM_") else self.prefix + key,
            "cm": cm(pos),
            "zone": self.zone,
            "yaw": -yaw,
            "pitch": 0,
            "roll": 0,
        }
        row.update(kw)
        if scale is not None:
            row["scale"] = list(scale)
        if state:
            row.update(switch=state, hidden=not visible)
        self.rows.append(row)
        return len(self.rows) - 1

    def child(self, parent, key, pos, yaw=0, **kw):
        return self.put(
            key,
            self.at(parent, pos),
            yaw - self.rows[parent]["yaw"],
            parentIndex=parent,
            **kw,
        )

    def pair(self, event, off, on):
        self.data["events"][event] = {"hide": [off], "show": [on]}

    def finish(self):
        fixtures.update(self.data)
        for i, r in enumerate(self.rows):
            assert all(x > 0 for x in r.get("scale", [1]))
            if "parentIndex" in r:
                assert 0 <= r["parentIndex"] < i
            for pos, cd, reach, diameter in self.sockets.get(
                r["mesh"].removeprefix(self.prefix), []
            ):
                lamp = {
                    "ownerIndex": i,
                    "cm": fixtures.world_cm(r, pos),
                    "source": r["mesh"],
                    "kind": "point",
                    "colorLinear": [1, 0.45, 0.12],
                    "intensityCd": cd,
                    "diameterCm": diameter,
                    "rangeCm": reach,
                    "maxDrawCm": reach * 6,
                }
                for k in ("hidden", "switch"):
                    if k in r:
                        lamp[k] = r[k]
                self.data["lights"].append(lamp)
        for event in self.data["events"].values():
            for key in ("hide", "show"):
                for name in event[key]:
                    found = [r for r in self.rows if r.get("switch") == name]
                    assert found and all(
                        r["hidden"] == (key == "show") for r in found
                    ), name
        for lamp in self.data["lights"]:
            r = self.rows[lamp["ownerIndex"]]
            assert lamp.get("switch") == r.get("switch")
        return self.data


def build(module, preview=None):
    site = None
    if preview and len(preview) == 7:
        import journey

        site = journey.Site("bastion")
        scene = site.scene
    else:
        scene = common.reset()
    specs = read("landing/material.json")
    bank = coating.materials(root / "beschlaege")
    mill = getattr(module, "MILL", False)
    if mill:
        bank = field_stock.add(bank, specs, root / "service")
    if hasattr(module, "materials"):
        module.materials(bank, specs, root)
    if not preview:
        # FBX stores absolute image paths even with STRIP. Runtime reads material.json.
        for mat in bank.values():
            for node in list(mat.node_tree.nodes):
                if node.type == "TEX_IMAGE":
                    mat.node_tree.nodes.remove(node)
    layout = module.layout()
    data = layout.finish()
    if hasattr(module, "tune"):
        module.tune(data)
    folder = root / module.NAME
    if not preview:
        folder.mkdir(exist_ok=True)
    report = {}
    objects = {}
    used = set()
    for key, fn in module.KIT.items():
        name = layout.prefix + key
        lods = []
        for level in range(1 if preview else 3):
            p = Part(level)
            if mill:
                field_stock.capture(p)
            fn(p)
            ob = p.object(key + str(level), bank)
            forge.project(ob.data)
            if mill:
                field_stock.project(p, ob.data)
            if hasattr(module, "project"):
                module.project(key, ob.data)
            if level == 0:
                hulls = p.hulls
                objects[key] = ob
            ob.hide_render = True
            lods.append(ob)
            used.update(m.name for m in ob.data.materials)
        if preview:
            continue
        file = folder / (name + ".fbx")
        size = common.export_fbx(str(file), name, lods, hulls)
        assert str(Path.home()).encode() not in file.read_bytes(), name
        verify_fbx(file, name, lods, hulls)
        measure.verify_layout(file, name, hulls)
        dims = [round(x * 100, 2) for x in lods[0].dimensions]
        counts = [common.triangles(o) for o in lods]
        assert counts[0] >= counts[1] >= counts[2], (key, counts)
        report[key] = {
            "dreiecke": counts,
            "kollision": len(hulls),
            "bytes": size,
            "cm": dims,
        }
    if preview:
        if hasattr(module, "preview_objects"):
            objects.update(module.preview_objects(bank, site, layout))
        if hasattr(module, "preview_frame"):
            module.preview_frame(layout, preview[4], site)
        preview_scene(scene, layout, objects, preview, site)
        return
    for r in layout.rows:
        mesh = r["mesh"]
        assert next(root.glob("*/" + mesh + ".fbx"), None) or mesh.startswith(
            "SM_P_"
        ), mesh
        if mesh.startswith(layout.prefix):
            key = mesh.removeprefix(layout.prefix)
            assert key in report and (
                not r.get("useUCX") or report[key]["kollision"]
            ), key
            if "Ref_Sodium" in [m.name for m in objects[key].data.materials]:
                assert key in layout.sockets, key
    assert used <= specs.keys(), used - specs.keys()
    common.write_json(
        str(folder / "material.json"), {k: specs[k] for k in sorted(used)}
    )
    common.write_json(str(folder / "szene.json"), data)
    totals = {
        "teile": report,
        "bytes": sum(r["bytes"] for r in report.values()),
        "instanzen": len(layout.rows),
        "lichter": len(data["lights"]),
    }
    common.write_json(
        str(Path(common.NOTES) / ("messwerte-" + module.NAME + ".json")), totals
    )
    print(
        module.NAME,
        len(report),
        totals["bytes"],
        totals["instanzen"],
        totals["lichter"],
    )


def preview_scene(scene, layout, objects, args, site):
    out, loc, target, lens, keys, zone, *plants = args
    world = bpy.data.worlds.new("sky")
    scene.world = world
    world.color = (0.22, 0.28, 0.36)
    selected = []
    if layout.prefix == "SM_Passage_":
        from passage import APPROACH, CABIN

        zones = APPROACH if zone in APPROACH else CABIN if zone in CABIN else [zone]
        distance = 55
    else:
        zones = [zone]
        distance = max(3.2, (Vector(loc) - Vector(target)).length * 0.55)
    if layout.prefix in ("SM_Outlook_", "SM_Props_", "SM_Ringfall_"):
        distance = 2400 if zone == "ferne" else 34
    for i, r in enumerate(layout.rows):
        key = r["mesh"].removeprefix(layout.prefix)
        if (zone and r["zone"] not in zones) or (
            "switch" in r and r.get("hidden") != (r["switch"] in keys)
        ):
            continue
        pos = meters(r["cm"])
        if (pos - Vector(target)).length > distance:
            continue
        if key not in objects:
            if site and layout.prefix in ("SM_Passage_", "SM_Props_"):
                site.rows.append(r)
                selected.append(i)
            continue
        ob = objects[key].copy()
        scene.collection.objects.link(ob)
        ob.hide_render = False
        ob.location = pos
        ob.rotation_euler = tuple(map(radians, (r["roll"], -r["pitch"], -r["yaw"])))
        ob.scale = r.get("scale", (1, 1, 1))
        selected.append(i)
    if zone == "orbit":
        world.color = (0.001, 0.003, 0.008)
        light("SUN", (3, -4, 2), (0, 0, 0), (1, 0.71, 0.39), 7, 0.085)
        light("SUN", (-1, 4, 0), (0, 0, 0), (0.21, 0.56, 1), 1.8, 0.12)
    elif site:
        from in_place import context

        context(site, loc, target, zone, plants[0], layout.prefix)
        if layout.prefix in ("SM_Passage_", "SM_Props_"):
            for bulb, owner in site.bulbs:
                if any(owner is r for r in layout.rows):
                    bpy.data.objects.remove(bulb, do_unlink=True)
    fixtures.preview(
        {
            "instances": layout.rows,
            "lights": [
                dict(l, hidden=False)
                for l in layout.data["lights"]
                if l["ownerIndex"] in selected
            ],
        }
    )
    if not site:
        t = Vector(target)
        light("AREA", t + Vector((2, -3, 4)), target, (1, 0.82, 0.62), 650, 4)
        light("AREA", t + Vector((-1, 3, 2)), target, (0.54, 0.72, 1), 465, 3)
    common.camera(scene, loc, target, lens)
    render(scene, out, 1440, 16)


if __name__ == "__main__":
    import importlib

    args = sys.argv[sys.argv.index("--") + 1 :]
    module = importlib.import_module(args[0])
    if args[1:] == ["layout"]:
        data = module.layout().finish()
        if hasattr(module, "tune"):
            module.tune(data)
        common.write_json(str(root / module.NAME / "szene.json"), data)
    elif len(args) > 1 and args[1] == "batch":
        for key in args[4:]:
            if key == "export":
                build(module)
                continue
            build(
                module,
                (str(Path(args[2]) / (key + ".png")), *module.views[key], args[3]),
            )
    else:
        build(
            module,
            (args[2], *module.views[args[1]], *args[3:]) if len(args) > 1 else None,
        )
