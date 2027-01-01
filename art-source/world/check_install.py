"""Audit the play lists, collision switches and delivery sizes against the actual files."""

import json
import sys
from collections import Counter
from pathlib import Path

from check_states import ART, NOTES, read


def measure(plants):
    triangles = {}
    files = {}
    kits = {}
    for folder in sorted(ART.iterdir()):
        if not folder.is_dir():
            continue
        grouped = Counter()
        for file in folder.rglob("*"):
            if file.is_file():
                assert file.stat().st_size < 50_000_000
                grouped[file.suffix] += file.stat().st_size
        kits[folder.name] = {"bytes": sum(grouped.values()), "files": dict(grouped)}
        if not grouped[".fbx"] or folder.name == "graybox":
            continue
        data = read(NOTES / f"messwerte-{folder.name}.json")
        prefix = {"hochkultur": "Hoch", "brut": "Brut"}.get(folder.name, folder.name.title())
        totals = Counter()
        for name, part in data["teile"].items():
            key = f"SM_{prefix}_{name}"
            size = (folder / (key + ".fbx")).stat().st_size
            assert key not in files and size == part["bytes"]
            files[key] = size
            triangles[key] = part["dreiecke"]
            totals.update(dict(enumerate(part["dreiecke"])))
        assert data["bytes"] == grouped[".fbx"]
        kits[folder.name]["triangles"] = [totals[i] for i in range(3)]
    for name in ("models", "species"):
        for key, row in read(plants / (name + ".json")).items():
            triangles[key] = row["triangles"]
    gray = read(ART / "graybox/graybox.json")
    zones = {row["zone"] for row in gray["boxes"]}
    sections = {}
    for path in (
        "landing/szene",
        "bastion/szene",
        "raeumer/raeumer",
        "zustaende/ruine",
        "zustaende/vorposten",
        "zustaende/fertig",
        "descent/szene",
        "brut/hoehle",
        "horizon/ende",
        "terrain/szene",
    ):
        manifest = read(ART / (path + ".json"))
        rows = manifest["instances"]
        meshes = {r["mesh"] for r in rows}
        assert meshes <= triangles.keys(), meshes - triangles.keys()
        if path == "terrain/szene":
            solid = {r["mesh"] for r in rows if r["useUCX"]}
            assert len(solid) == 28 and all(k.startswith("SM_Terrain_Ground") for k in solid)
            assert len(rows) == len(meshes) == 31 and meshes - solid == set(manifest["nonBlocking"])
            costs = [sum(triangles[m][min(lod, len(triangles[m]) - 1)] for m in meshes) for lod in range(3)]
        elif path == "horizon/ende":
            assert len(rows) == len(meshes) == 4 and set(manifest["nonBlocking"]) == meshes
            assert len(set(manifest["order"])) == 3 and manifest["order"] == [r["switch"] for r in rows[:3]]
            assert all(r["hidden"] for r in rows[:3]) and not any(r["collision"] for r in rows)
            assert rows[-1]["mesh"] == "SM_Horizon_Ridge" and not rows[-1].get("hidden")
            assert all(len(triangles[m]) == 1 for m in meshes)
            assert (ART / "horizon" / manifest["sky"]["image"]).is_file()
            costs = [sum(triangles[m][0] for m in meshes)] * 3
        else:
            costs = [sum(triangles[r["mesh"]][max(lod, r.get("minLOD", 0))] for r in rows) for lod in range(3)]
        sections[path] = {
            "placements": len(rows),
            "uniqueWorldFbxBytes": sum(files.get(m, 0) for m in meshes),
            "triangles": costs,
        }
        if path == "terrain/szene":
            continue
        if path.endswith("/szene"):
            name = path.split("/")[0]
            assert {r["zone"] for r in rows} <= zones
            assert costs == read(NOTES / f"szene-{name}.json")["triangles"], (name, costs)
            assert all(len(triangles[r["mesh"]]) > r.get("minLOD", 0) for r in rows)
            for item in rows:
                assert min(item.get("scale", [1])) > 0
                assert len(item["cm"]) == 3
            if name == "bastion":
                for face in manifest["clock"]["faces"]:
                    assert [rows[i]["mesh"] for i in face] == [
                        "SM_Cult_Zifferblatt",
                        "SM_Cult_Minute",
                        "SM_Cult_Stunde",
                    ]
                assert sum(r.get("useUCX", False) for r in rows) == 20
            if name == "descent":
                assert set(manifest["collapse"]["hide"]) <= zones
                assert all(
                    any(r.get("switch") == s and r.get("hidden") for r in rows)
                    for s in manifest["collapse"]["show"]
                )
            if name == "landing":
                assert set(manifest["replaceCollision"]) <= zones
                assert len(manifest["hatch"]["keys"]) == 39
        elif path == "horizon/ende":
            assert len(manifest["lights"]) == 5
            assert all(
                lamp["hidden"] and lamp["switch"] == rows[lamp["ownerIndex"]]["switch"]
                for lamp in manifest["lights"]
            )
        elif path.startswith("zustaende/"):
            assert costs == read(NOTES / "messwerte-zustaende.json")[path.split("/")[1]]["dreiecke"]
        else:
            assert costs == read(NOTES / ("messwerte-" + path.split("/")[0] + ".json"))["hof_dreiecke"]
    return {"exportBytes": sum(k["bytes"] for k in kits.values()), "kits": kits, "scenes": sections}


if __name__ == "__main__":
    report = measure(Path(sys.argv[1]) if len(sys.argv) > 1 else NOTES.parent / "pflanzen")
    print(json.dumps(report, indent=2))
