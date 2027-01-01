"""Cross-check the exported state lists without a running Blender or Unreal instance."""

import json
import math
import sys
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "art-source/export/world"
NOTES = ROOT / "_bmad-output/welt-modelle"


def read(path):
    return json.loads(path.read_text(encoding="utf-8"))


def check(plants):
    mesh = {name: spec["triangles"] for name, spec in read(plants).items()}
    for kit, prefix in (
        ("hochkultur", "Hoch"),
        ("cult", "Cult"),
        ("brut", "Brut"),
        ("lager", "Lager"),
        ("quartier", "Quartier"),
    ):
        for name, part in read(NOTES / f"messwerte-{kit}.json")["teile"].items():
            key = f"SM_{prefix}_{name}"
            assert (ART / kit / (key + ".fbx")).stat().st_size == part["bytes"], key
            mesh[key] = part["dreiecke"]
    ref = read(ART / "hochkultur/hof.json")
    moving = [row for row in ref["instances"] if row["mesh"] in ref["motion"]]
    report = {}
    for mode in ("ruine", "vorposten", "fertig"):
        state = read(ART / f"zustaende/{mode}.json")
        rows = state["instances"]
        assert state["motion"] == ref["motion"]
        assert [row for row in rows if row["mesh"] in state["motion"]] == moving
        for row in rows:
            assert row["mesh"] in mesh, row["mesh"]
            if "parentIndex" in row:
                assert rows[row["parentIndex"]]["mesh"] in ("SM_Hoch_Ring", "SM_Hoch_RingAussen")
        mounts = [
            (x, y, z + 122)
            for row in rows
            if row["mesh"] == "SM_Cult_Geschuetzsockel"
            for x, y, z in [row["cm"]]
        ]
        assert mounts == list(map(tuple, state["mountsCm"]))
        if mode == "fertig":
            assert len(mounts) == 2 and all(math.hypot(x, y) > 2700 for x, y, _ in mounts)
            assert (ART / "zustaende" / state["floorPaint"]["map"]).is_file()
            assert not any(row["mesh"] == "SM_Lager_Spur" for row in rows)
            jobs = state["workplaces"]
            assert {j["name"] for j in jobs} == {
                "Kueche",
                "Lazarett",
                "Werkstatt",
                "Mott",
                "Schrein",
                "Funk",
                "Karte",
            }
            for job in jobs:
                x, y, z = job["standCm"]
                for key in ("leftHandCm", "rightHandCm"):
                    u, v, w = job[key]
                    assert math.hypot(x - u, y - v) < 78 and 75 < w - z < 145, (job, key)
        elif mode == "vorposten":
            assert mounts == [(0, 0, 122)]
        else:
            assert not mounts
        counts = Counter(r["mesh"] for r in rows)
        report[mode] = {
            "instanzen": len(rows),
            "modelle": len(counts),
            "dreiecke": [sum(mesh[k][lod] * v for k, v in counts.items()) for lod in range(3)],
            "kisten": counts["SM_Cult_Kiste"],
            "ringbewuchs": sum("parentIndex" in r for r in rows),
            "lampen": counts["SM_Lager_Feldlicht"],
        }
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    check(Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "_bmad-output/pflanzen/models.json")
