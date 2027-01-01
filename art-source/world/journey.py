"""Rebuild one stop on the route. run.sh journey.py landing export | preview out samples [plants]."""

import importlib
import json
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import bpy
import brood
import common
import cult
import finish
import fixtures
import hoch
import kit
import quarters
import states
from build_graybox import FACES, corners
from build_kit import export
from check_graybox import Walker
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
from preview_kit import light, render

ROOT = Path(common.EXPORT)
GRAY = json.loads((ROOT / "graybox/graybox.json").read_text())
PALETTE = {
    **kit.PALETTE,
    **cult.PALETTE,
    **brood.PALETTE,
    **states.COLORS,
    "Schein": ((1, 0.52, 0.132), 0.28, 0.15, 16),
    "Wasser": ((0.048, 0.119, 0.10), 0.12, 0.33, 0),
}
LIB = {"Cult": cult.KIT, "Hoch": hoch.KIT, "Quartier": quarters.KIT, "Brut": brood.KIT, "Lager": states.EXTRA}


def metres(p):
    return Vector((p[0] / 100, -p[1] / 100, p[2] / 100))


def boxes(*zones):
    for b in GRAY["boxes"]:
        if b["zone"] in zones:
            yield b["zone"], b["kind"], metres(b["center"]), Vector(b["size"]) / 100, -b["yaw"], b["pitch"]


def asset(key):
    return key if key.startswith("SM_") else "SM_" + key


class Site:
    def __init__(self, name):
        self.name = name
        self.rows = []
        self.data = {"instances": self.rows, "collision": "graybox unless useUCX", "lights": []}
        self.zone = name
        self.shots = []
        self.parts = {}
        self.objects = []
        self.scene = common.reset()
        self.mats = kit.materials(PALETTE)
        finish.apply(self.mats)
        self.scene.world = bpy.data.worlds.new("Himmel")
        self.scene.world.color = (0.041, 0.051, 0.07)

    def put(self, key, pos, yaw=0, scale=(1, 1, 1), pitch=0, roll=0, **attrs):
        if "_" not in key:
            key = self.name.title() + "_" + key
        row = {
            "mesh": asset(key),
            "cm": states.cm(pos),
            "yaw": round(-yaw, 5),
            "pitch": round(pitch, 5),
            "roll": round(roll, 5),
            "zone": self.zone,
            **attrs,
        }
        if tuple(scale) != (1, 1, 1):
            row["scale"] = [round(n, 7) for n in scale]
        self.rows.append(row)
        return row

    def area(self, pos, target, watts, size=3, color=(1, 0.49, 0.19)):
        self.data["lights"].append(
            {
                "cm": states.cm(pos),
                "aimCm": states.cm(target),
                "powerW": watts,
                "diameterCm": 100 * size,
                "colorLinear": color,
            }
        )
        light("AREA", pos, target, color, watts, size)

    def view(self, key, eye, target, lens=24, **overrides):
        self.shots.append((key, eye, target, lens, overrides))

    def load(self, folder, plant_texture=None):
        self.bulbs = fixtures.preview(fixtures.update(self.data))
        if self.rows is not self.data["instances"]:
            context = self.rows[len(self.data["instances"]):]
            self.bulbs.extend(fixtures.preview(fixtures.update({"instances": context})))
        used = {r["mesh"] for r in self.rows}
        for prefix, group in LIB.items():
            batch = {key: builder for key, builder in group.items() if f"SM_{prefix}_{key}" in used}
            self.parts.update({f"SM_{prefix}_{k}": v for k, v in kit.create(batch, self.mats).items()})
        if getattr(self, "delivered", True) and (ROOT / "beschlaege").is_dir():
            import fittings

            if used & fittings.PARTS:
                fittings.preview(ROOT, used, self.parts)
        missing = used - self.parts.keys()
        if missing:
            plantfiles = folder or ROOT.parents[1] / "plants"
            with bpy.data.libraries.load(str(plantfiles / "Pflanzen.blend"), link=False) as (src, dst):
                names = {}
                for key in sorted(missing):
                    lod = min(r.get("minLOD", 0) for r in self.rows if r["mesh"] == key)
                    names[key] = key + (
                        "_LOD" + str(lod)
                        if key + "_LOD0" in src.meshes
                        else "_preview" + str(lod)
                        if lod
                        else "_source"
                    )
                assert set(names.values()) <= set(src.meshes), set(names.values()) - set(src.meshes)
                dst.meshes = list(names.values())
            image = bpy.data.images["T_Wetland.png"]
            texture = plant_texture or (folder or ROOT.parent / "plants") / "T_Wetland.png"
            tex = bpy.data.images.load(str(texture))
            assert tex.size[0]
            image.user_remap(tex)
            for k, mesh in zip(names, dst.meshes, strict=True):
                mesh.transform(Matrix.Scale(0.01, 4))
                self.parts[k] = (bpy.data.objects.new(k + "_src", mesh), [])
        for r in self.rows:
            obj = bpy.data.objects.new(r["mesh"], self.parts[r["mesh"]][0].data)
            self.scene.collection.objects.link(obj)
            obj.location = metres(r["cm"])
            obj.rotation_euler = tuple(math.radians(v) for v in (r["roll"], -r["pitch"], -r["yaw"]))
            obj.scale = r.get("scale", (1, 1, 1))
            self.objects.append(obj)
        bpy.context.view_layer.update()

    def walker(self, zones, opened=()):
        pts, faces = [], []

        def append(v, f):
            n = len(pts)
            pts.extend(v)
            faces.extend([[i + n for i in row] for row in f])

        for z, _, c, d, a, t in boxes(*zones):
            if z not in opened:
                append(corners({"center": c, "size": d, "yaw": a, "pitch": t}), FACES)
        for obj, r in zip(self.objects, self.rows, strict=True):
            if r.get("useUCX") and not r.get("hidden") and r["zone"] not in opened:
                for v, f in self.parts[r["mesh"]][1]:
                    append([obj.matrix_world @ Vector(p) for p in v], f)
        walker = Walker.__new__(Walker)
        walker.bvh = BVHTree.FromPolygons(pts, faces)
        walker.floors, walker.free = {}, {}
        return walker

    def write(self, plants):
        from collections import Counter

        target = ROOT / self.name
        target.mkdir(exist_ok=True)
        for r in self.rows:
            assert r["zone"] and min(r.get("scale", [1])) > 0
        counts = Counter(r["mesh"] for r in self.rows)
        notes = Path(common.NOTES)
        table = {}
        for prefix, folder in [
            ("Hoch", "hochkultur"),
            ("Brut", "brut"),
            ("Cult", "cult"),
            ("Quartier", "quartier"),
            ("Landing", "landing"),
            ("Lager", "lager"),
            (self.name.title(), self.name),
        ]:
            for k, entry in json.loads((notes / f"messwerte-{folder}.json").read_text())["teile"].items():
                key = f"SM_{prefix}_{k}"
                if key in counts:
                    assert (ROOT / folder / (key + ".fbx")).stat().st_size == entry["bytes"]
                    table[key] = entry["dreiecke"]
        if counts.keys() - table.keys():
            folder = plants or notes.parent / "pflanzen"
            for src in ("models", "species"):
                for key, value in json.loads((folder / (src + ".json")).read_text()).items():
                    if key in counts:
                        table[key] = value["triangles"]
        assert not counts.keys() - table.keys(), counts.keys() - table.keys()

        minimum = {
            key: min(row.get("minLOD", 0) for row in self.rows if row["mesh"] == key) for key in counts
        }

        def cost(name, index):
            index = max(index, minimum[name])
            return table[name][min(index, len(table[name]) - 1)]

        distances = self.data.setdefault("lodDistanceCm", {})
        for k in sorted(counts):
            if k.startswith(("SM_Schirmbaum", "SM_Segelstaude")):
                distances.setdefault(k, [800, 1900, 4600])
            elif k.startswith(
                ("SM_P_", "SM_Rosette", "SM_Blasenbusch", "SM_Schieferbruch", "SM_Kriechwurzel")
            ):
                distances.setdefault(k, [230, 510, 1230][: len(table[k]) - 1])
            else:
                distances.setdefault(k, [620, 1550])
        shots = {}
        for key, eye, _, _, overrides in self.shots:
            total = 0
            for r in self.rows:
                if overrides.get(r.get("switch", r["zone"]), r.get("hidden", False)):
                    continue
                distance = (metres(r["cm"]) - Vector(eye)).length * 100
                name = r["mesh"]
                total += cost(name, sum(distance >= d for d in distances[name]))
            shots[key] = total
        report = {
            "placements": len(self.rows),
            "triangles": [sum(n * cost(k, i) for k, n in counts.items()) for i in range(3)],
            "allSourceLOD0": sum(table[k][0] * n for k, n in counts.items()),
            "distanceOnly": shots,
            "counts": dict(sorted(counts.items())),
        }
        self.data["views"] = [
            {"name": k, "eyeCm": states.cm(e), "targetCm": states.cm(t), "lensMm": lens, "hidden": m}
            for k, e, t, lens, m in self.shots
        ]
        common.write_json(target / "szene.json", self.data)
        common.write_json(notes / f"szene-{self.name}.json", report)
        print(self.name, report["placements"], report["triangles"], shots, flush=True)

    def show(self, out, samples, only):
        for key, eye, target, lens, overrides in self.shots:
            if only and key not in only:
                continue
            for obj, r in [*zip(self.objects, self.rows, strict=True), *self.bulbs]:
                obj.hide_render = overrides.get(r.get("switch", r["zone"]), r.get("hidden", False))
            cam = common.camera(self.scene, eye, target, lens)
            cam.data.clip_start = 0.035
            render(self.scene, str(out / (key + ".png")), 1440 if samples >= 10 else 860, samples)


def main(name, cmd, *args):
    module = importlib.import_module(name)
    LIB[name.title()] = module.KIT
    site = Site(name)
    if cmd == "export":
        layout = [(k, (i * 8, 0, 0), (0, 0, 0)) for i, k in enumerate(module.KIT)]
        export(name.title(), name, module.KIT, site.mats, layout)
        finish.write_recipes(
            ROOT / name,
            site.mats,
            {
                "M_" + k: {"colorLinear": v[0], "roughness": v[1], "metallic": v[2], "emission": v[3]}
                for k, v in PALETTE.items()
                if k not in finish.RECIPES
            },
        )
        return
    out, samples, plants, *only = args
    module.build(site)
    if name != "landing":
        LIB["Landing"] = importlib.import_module("landing").KIT
    # Surrounding sets are loaded only for inspection and never exported twice.
    scene_rows = list(site.rows)
    if name == "bastion":
        site.data["context"] = ["../landing/szene.json"]
        scene_rows.extend(json.loads((ROOT / "landing/szene.json").read_text())["instances"])
    site.rows = scene_rows
    site.load(Path(plants) if plants != "-" else None)
    module.check(site)
    site.rows = site.data["instances"]
    site.write(Path(plants) if plants != "-" else None)
    site.rows = scene_rows
    if int(samples):
        site.show(Path(out), int(samples), only)


if __name__ == "__main__":
    sys.modules["journey"] = sys.modules[__name__]
    main(*sys.argv[sys.argv.index("--") + 1 :])
