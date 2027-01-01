"""Install a verified batch, refresh actual file counts and budget, preserve gameplay transforms."""

import json
import math
import shutil
import sys
from pathlib import Path

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parent))
import budget
import check_install
import fittings
import fixtures
from check_states import ART, NOTES, read


def write(file, data, indent=1):
    file.write_text(json.dumps(data, ensure_ascii=False, indent=indent) + "\n")


def update(root, group):
    report = read(root / (group + ".json"))
    recipes = read(root / "material.json")
    for folder, items in report.items():
        dest = ART / folder
        prefix = {"hochkultur": "Hoch", "brut": "Brut"}.get(folder, folder.title())
        metrics = NOTES / ("messwerte-" + folder + ".json")
        data = read(metrics)
        for key, row in items.items():
            f = f"SM_{prefix}_{key}.fbx"
            assert (root / folder / f).stat().st_size == row["bytes"] < 50_000_000
            shutil.copyfile(root / folder / f, dest / f)
            data["teile"][key] = row
        data["bytes"] = sum(o["bytes"] for o in data["teile"].values())
        layout = read(dest / "hof.json")["instances"] if prefix == "Hoch" else read(dest / "teile.json")
        if folder in ("landing", "descent"):
            listed = {i["mesh"] for i in layout}
            for key in sorted(items):
                mesh = f"SM_{prefix}_{key}"
                if mesh not in listed:
                    layout.append(dict(layout[0], mesh=mesh, cm=[len(layout) * 800, 0, 0]))
            write(dest / "teile.json", layout)
            data["instanzen"] = len(layout)
        data["hof_dreiecke"] = [
            sum(data["teile"][i["mesh"].split("_", 2)[2]]["dreiecke"][lod] for i in layout)
            for lod in range(3)
        ]
        write(metrics, data)
    if group == "innen":
        for file in (root / "fotos").glob("*.png"):
            shutil.copyfile(file, ART / "fotos" / file.name)
        for src in (root.parent / "after" / "hochkultur").glob("T_*.png"):
            shutil.copyfile(src, ART / "hochkultur" / src.name)
        for file in ART.glob("*/material.json"):
            data = read(file)
            data.update(read(root.parent / "after" / file.relative_to(ART)))
            for k, v in recipes.items():
                if k in data or (
                    file.parent.name in ("quartier", "cult", "descent", "lager")
                    and k in ("M_Bohle", "M_Emaille", "M_Blauemaille", "M_Leder", "M_Leinen")
                ):
                    data[k] = v.copy()
            if file.parent.name == "descent":
                q = read(root.parent / "after/descent/quarters.json")["Ref_Quarters"]
                q["linearRGBA"] = "Wear.png"
                data["M_Stein"]["wear"] = q
                shutil.copyfile(root.parent / "Wear.png", file.parent / "Wear.png")
            write(file, data)
    if group == "landung":
        from PIL import Image

        maps = ART / "beschlaege"
        maps.mkdir(exist_ok=True)
        for img in (root / "beschlaege").glob("*.png"):
            # Preserve the wall artwork and pressed normals, economise on control channels.
            size = None
            if img.stem == "Panel_ORM":
                size = 1024
            elif img.stem.startswith("Rail_") or img.stem in (
                "Hatch_N",
                "Tread_ORM",
                "Hatch_ORM",
            ):
                size = 512
            elif img.stem.startswith("Mark") or img.stem in (
                "Zinc_N",
                "Zinc_C",
                "Flat_N",
                "Steel_ORM",
                "Zinc_ORM",
                "Flat_ORM",
                "Paint_ORM",
            ):
                size = 256
            if size:
                with Image.open(img) as im:
                    im.resize((size, size), Image.Resampling.LANCZOS).save(maps / img.name)
            else:
                shutil.copyfile(img, maps / img.name)
        for folder in ("landing", "cult"):
            dest = ART / folder / "material.json"
            data = read(dest)
            data.update(read(root / "beschlaege.json"))
            write(dest, data)
        bastion = ART / "bastion/material.json"
        shaders = read(bastion)
        shaders["M_Emaille"] = recipes["M_Emaille"]
        write(bastion, shaders)
        manifest = ART / "landing/szene.json"
        data = read(manifest)
        fittings.place(data)
        write(manifest, data)
    if group == "lampen":
        for scene in ART.glob("*/*.json"):
            layout = read(scene)
            if isinstance(layout, dict) and "instances" in layout:
                write(scene, fixtures.update(layout))
        file = ART / "cult/material.json"
        data = read(file)
        data["M_Glut"] = read(ART / "quartier/material.json")["M_Glut"]
        write(file, data)
    if group == "hof2":
        for name, slot in (("cult", "M_Schreinblech"), ("quartier", "M_Hubwerk")):
            file = ART / name / "material.json"
            data = read(file)
            data[slot] = recipes[slot]
            write(file, data)
    if group == "halle2":
        dest = ART / "descent"
        shutil.copyfile(root / "Seep.png", dest / "Seep.png")
        data = read(dest / "material.json")
        data["M_Wasser"] = read(root / "wasser.json")
        data["M_Splitterschale"] = dict(
            data["M_Keramik"],
            mask="Seep.png",
            maskUV="frac(UV0 + (0.5,0))",
            alphaTintMultiply=[0.28, 0.143, 0.062],
        )
        scene = read(dest / "szene.json")
        for s in (-1, 1):
            lamp = {
                "cm": [-3320, s * 335, 391],
                "aimCm": [-3950, s * 650, 157],
                "powerW": 287,
                "diameterCm": 245,
                "colorLinear": [0.75, 0.92, 1],
            }
            if not any(
                other["cm"] == lamp["cm"] and other.get("aimCm") == lamp["aimCm"]
                for other in scene["lights"]
            ):
                scene["lights"].append(lamp)
        write(dest / "szene.json", scene)
        write(dest / "material.json", data)
    if group == "unten2":
        manifest = ART / "descent/szene.json"
        data = read(manifest)
        fittings.sleeve(data)
        lights = [
            lamp for lamp in data["lights"] if lamp.get("powerW") in (109, 61) and lamp["diameterCm"] == 156
        ]
        assert len(lights) == 22
        for lamp in lights:
            lamp["powerW"] = 61
        write(manifest, data)
    if group == "unten":
        manifest = ART / "descent/szene.json"
        data = read(manifest)
        fittings.sluice(data)
        write(manifest, data)
    if group in ("nest", "krone"):
        manifest = ART / "brut/hoehle.json"
        scene = read(manifest)
        verified = read(root / "hoehle.json")
        assert all(scene[k] == verified[k] for k in ("instances", "motion", "nonBlocking"))
        scene["lights"] = verified["lights"]
        write(manifest, scene)
    if group == "nest":
        for file in ART.glob("*/material.json"):
            data = read(file)
            for k, recipe in recipes.items():
                if k in data and ("coat" in recipe or k == "M_Elfenbein"):
                    data[k] = recipe
            write(file, data)
    if group == "hof":
        manifest = ART / "zustaende/fertig.json"
        data = read(manifest)
        write(manifest, fixtures.update(data))
        for file in ART.glob("*/material.json"):
            data = read(file)
            if "M_Keramik" in data:
                data["M_Keramik"] = recipes["M_Keramik"]
                write(file, data)
    for folder in report:
        dest = ART / folder / "material.json"
        data = read(dest)
        if folder in ("cult", "landing", "bastion", "raeumer", "quartier"):
            data["M_Altweiss"] = recipes["M_Altweiss"]
        write(dest, data)
    for folder in ("landing", "descent"):
        if folder in report:
            file = ART / folder / "szene.json"
            write(file, fixtures.update(read(file)))
    return report


def totals(plants):
    tri = {}
    for folder in ART.iterdir():
        metrics = NOTES / ("messwerte-" + folder.name + ".json")
        if not any(folder.glob("*.fbx")) or folder.name == "graybox" or not metrics.exists():
            continue
        prefix = {"hochkultur": "Hoch", "brut": "Brut"}.get(folder.name, folder.name.title())
        for k, r in read(metrics)["teile"].items():
            tri[f"SM_{prefix}_{k}"] = r["dreiecke"]
    for file in ("models", "species"):
        for k, v in read(plants / (file + ".json")).items():
            tri[k] = v["triangles"]

    def cost(row, i):
        t = tri[row["mesh"]]
        return t[min(len(t) - 1, max(i, row.get("minLOD", 0)))]

    for name in ("landing", "bastion", "descent"):
        data = read(ART / name / "szene.json")
        rows = data["instances"]
        file = NOTES / ("szene-" + name + ".json")
        stats = read(file)
        stats["placements"] = len(rows)
        stats["counts"] = dict(sorted(check_install.Counter(r["mesh"] for r in rows).items()))
        stats["triangles"] = [sum(cost(r, i) for r in rows) for i in range(3)]
        stats["allSourceLOD0"] = sum(tri[r["mesh"]][0] for r in rows)
        for view in data["views"]:
            total = 0
            for r in rows:
                if view["hidden"].get(r.get("switch", r["zone"]), r.get("hidden", False)):
                    continue
                dist = math.dist(view["eyeCm"], r["cm"])
                total += cost(r, sum(dist >= d for d in data["lodDistanceCm"][r["mesh"]]))
            stats["distanceOnly"][view["name"]] = total
        write(file, stats)
    file = NOTES / "messwerte-zustaende.json"
    states = read(file)
    for k, data in states.items():
        rows = read(ART / "zustaende" / (k + ".json"))["instances"]
        data["dreiecke"] = [sum(cost(r, i) for r in rows) for i in range(3)]
    write(file, states, 2)
    result = check_install.measure(plants)
    write(NOTES / "messwerte-einbau.json", result, 2)
    return result


def document(result):
    sizes = budget.report([k for k, v in result["kits"].items() if "triangles" in v])

    def num(x):
        return f"{x:,}".replace(",", ".")

    files = check_install.Counter()
    for entry in result["kits"].values():
        files.update(entry["files"])
    lo, hi = (str(i).replace(".", ",") for i in sizes["estimateMB"])
    models = len(list(ART.glob("*/*.fbx"))) - len(list((ART / "graybox").glob("*.fbx")))
    file = NOTES / "einbau.md"
    s = file.read_text()
    i = s.index("**", s.index("## Kosten"))
    j = s.index("Die Tabelle zählt", i)
    s = (
        s[:i]
        + f"""**{num(result["exportBytes"])} Bytes** liegen im Weltexport einschließlich grauer Testdateien und JSON. Davon entfallen {num(sizes["fbx"])} Bytes auf {models} Spiel-FBX, {num(files[".fbx"] - sizes["fbx"])} auf graue FBX, {num(files[".png"])} auf PNG und {num(files[".json"])} auf JSON. Die Spielmodelle enthalten über alle drei Stufen zusammen {num(sizes["triangles"])} Dreiecke. Das gepackte Spiel ist für die Welt ohne Pflanzen auf **{lo}–{hi} MB** geschätzt. Ziel sind höchstens 130 MB. Bildrate und Paketgröße sind in Unreal zu messen.

"""
        + s[j:]
    )
    i = s.index("| Soft Landing")
    j = s.index("\n\n", i)
    names = [line.split("|")[1].strip() for line in s[i:j].splitlines()]
    rows = []
    for label, v in zip(names, result["scenes"].values(), strict=True):
        values = [v["placements"], v["uniqueWorldFbxBytes"], *v["triangles"]]
        rows.append("| " + label + " | " + " | ".join(map(num, values)) + " |")
    file.write_text(s[:i] + "\n".join(rows) + s[j:])


if __name__ == "__main__":
    root, group, plants = sys.argv[1:]
    batch = update(Path(root), group)
    document(totals(Path(plants)))
    print(
        group,
        sum(len(v) for v in batch.values()),
        sum(row["bytes"] for v in batch.values() for row in v.values()),
    )
