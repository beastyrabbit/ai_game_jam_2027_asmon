"""Replay visible quest changes against a staged copy and check the exported sockets."""

import sys
import tempfile
from itertools import permutations
from pathlib import Path

from core_install import WORLD, install, read
from fixtures import world_cm


def check(kits):
    with tempfile.TemporaryDirectory() as tmp:
        staging = Path(tmp) / "Data"
        install(staging, kits)
        world = staging / "World"
        d = read(world / "bastion/szene.json")
        rules = read(world / "core.json")
        rows = d["instances"]
        for r in rows:
            if "parentIndex" in r:
                assert 0 <= r["parentIndex"] < len(rows)
        for l in d["lights"]:
            if "ownerIndex" in l:
                owner = rows[l["ownerIndex"]]
                assert owner.get("switch") == l.get("switch")
                assert owner.get("hidden") == l.get("hidden")
        r = rules["service"]
        for axis in r["articulation"]:
            assert rows[axis["pitchIndex"]]["parentIndex"] == axis["yawIndex"]
        states = {
            i["switch"]: not i.get("hidden", False) for i in rows if "switch" in i
        }
        for i in rows:
            if "switch" in i:
                assert states[i["switch"]] == (not i.get("hidden", False))

        def apply(flags, event):
            for k in ("hide", "show"):
                for tag in event[k]:
                    assert tag in flags, tag
                    flags[tag] = k == "show"

        for order in permutations(("north", "shrine", "south")):
            flags = states.copy()
            for n, key in enumerate(order):
                apply(flags, r["events"]["h2b_speaker_" + key])
                assert (
                    sum(
                        flags[i["switch"]]
                        for i in rows
                        if i["mesh"] == "SM_Service_Trichter"
                    )
                    == 3
                )
                assert sum(
                    flags[i["switch"]] for i in rows if i["mesh"] == "SM_Service_Fahne"
                ) == 2 * (n + 1)
                assert sum(
                    flags[l["switch"]]
                    for l in d["lights"]
                    if l.get("source") == "SM_Service_Leuchte"
                    and "speaker" in l["switch"]
                ) == 2 * (n + 1)
        for order in permutations(("gun_breech", "gun_feed", "gun_sight")):
            flags = states.copy()
            for event in (
                *order,
                "h2b_gun_parts_install",
                "h2b_gun_defend",
                "h2b_clock_spring",
            ):
                apply(flags, r["events"][event])
            assert not any(flags[k] for k in order)
            assert all(flags[k] for k in ("spring_in", "east_live", "east_parts"))
            apply(flags, r["phases"]["fertig"])
            assert flags["south"] and not flags["centre"] and not flags["east_mount"]
        for j in range(4):
            flags = states.copy()
            tag = "supply_" + str(j)
            apply(flags, r["events"][tag])
            assert flags[tag + "_open"] and not flags[tag + "_closed"]
            for key in ("Munition", "Verband"):
                apply(flags, r["events"][tag + "_" + key])
                assert not flags[tag + "_" + key]
        for l in d["lights"]:
            if l.get("source") == "SM_Service_Leuchte":
                assert world_cm(rows[l["ownerIndex"]], (0.109, 0, 0)) == l["cm"]
        if "altar" in rules:
            altar = rules["altar"]
            flags = states.copy()
            apply(flags, altar["phases"]["vorposten"])
            assert flags["early_shrine"] and flags["loaded"] and not flags["empty"]
            flames = [
                l
                for l in d["lights"]
                if l.get("switch") == "early_shrine" and l["source"] == "Kerze"
            ]
            assert len({tuple(l["cm"]) for l in flames}) == 28
            apply(flags, altar["events"]["h7_take_patience"])
            assert not flags["loaded"] and flags["empty"] and flags["loose_seal"]
            apply(flags, altar["events"]["h7_bring_calder_rifle"])
            assert not flags["loose_seal"]
            apply(flags, altar["phases"]["fertig"])
            assert not flags["early_shrine"]
            final = read(world / "zustaende/fertig.json")
            # Early and late light sources must coincide even after remapping.
            assert {tuple(l["cm"]) for l in flames} == {
                tuple(l["cm"]) for l in final["lights"] if l.get("source") == "Kerze"
            }
            anchor = altar["attachments"]["patience"]["centreCm"]
            assert (
                sum(
                    (a - b) ** 2 for a, b in zip(anchor, (1400, 1400, 200), strict=True)
                )
                < 500**2
            )
            assert (
                next(i for i in rows if i["mesh"] == "SM_Altar_Bettung")["cm"]
                == next(
                    i for i in final["instances"] if i["mesh"] == "SM_Cult_Schrein"
                )["cm"]
            )
            assert sum(i["mesh"] == "SM_Cult_Schrein" for i in final["instances"]) == 1
            assert not any(
                i["mesh"] == "SM_Cult_Horn" and i["cm"][2] == 315
                for i in final["instances"]
            )
        for name in kits:
            metrics = read(
                WORLD.parents[2]
                / "_bmad-output/welt-modelle"
                / ("messwerte-" + name + ".json")
            )
            assert set(metrics["teile"]) == {
                p.stem.split("_")[-1] for p in (WORLD / name).glob("*.fbx")
            }
    print("Core OK", kits)


if __name__ == "__main__":
    check(sys.argv[1:] or ["service", "altar"])
