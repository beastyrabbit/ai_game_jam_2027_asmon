"""Replay visible quest changes against a staged copy and check the exported sockets."""

import math
import sys
import tempfile
from itertools import pairwise, permutations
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
        if "passage" in rules:
            hall = rules["passage"]
            from collections import Counter
            from math import dist

            lift = hall["lift"]
            gray = read(staging / "graybox.json")
            assert all(lift[k] == v for k, v in gray["lift"].items())
            moving = lift["instanceIndices"]
            assert {rows[i]["zone"] for i in moving} == set(lift["movingZones"])
            assert [rows[i]["zone"] for i in lift["fixedIndices"]] == ["nest_sperre"]
            assert (
                len([i for i in moving if rows[i]["mesh"] == "SM_Passage_Blatt"]) == 2
            )
            # These panels replace existing skins. They must travel with the
            # cabin, stay out of the mural and add no blocking geometry.
            skins = {"Wange", "Schaft", "Krone", "Ranke", "Laufstein"}
            surfaces = Counter()
            for index, row in enumerate(rows):
                key = row["mesh"].removeprefix("SM_Passage_")
                if key not in skins or not row["mesh"].startswith("SM_Passage_"):
                    continue
                surfaces[key] += 1
                assert not row.get("useUCX")
                assert row["zone"] in {
                    "raum2_licht", "raum3_gang", "raum4a_aufgang", "raum4b_durchgang", "nest_aufzug", "aussen_dach"
                }
                assert (index in moving) == (row["zone"] == "nest_aufzug")
                if key == "Ranke":
                    assert row["zone"] in ("raum2_licht", "raum3_gang")
                if row["zone"] == "aussen_dach":
                    assert key == "Laufstein"
            assert set(surfaces) == skins
            assert sum(r["mesh"] == "SM_Passage_Ranke" and r["zone"] == "raum3_gang" for r in rows) == 3
            assert {
                i for i, l in enumerate(d["lights"]) if l.get("ownerIndex") in moving
            } == set(lift["lightIndices"])
            (button,) = [
                rows[i] for i in moving if rows[i]["mesh"] == "SM_Passage_Taster"
            ]
            assert dist(world_cm(button, (0.132, 0, 0)), lift["controlCm"]) < 1
            for end in lift["path"]:
                for i in moving:
                    corner = [
                        p - s + q
                        for p, s, q in zip(
                            rows[i]["cm"], lift["path"][0], end, strict=True
                        )
                    ]
                    assert all(
                        abs(a - b) <= 300.01
                        for a, b in zip(corner[:2], end[:2], strict=True)
                    )
                    assert -40.01 <= corner[2] - end[2] <= 500.01
            flags = states.copy()
            for i in range(4):
                tag = f"breach_{i}"
                assert flags[tag + "_sealed"] and not flags[tag + "_open"]
                apply(flags, hall["events"][tag])
                assert not flags[tag + "_sealed"] and flags[tag + "_open"]
            apply(flags, hall["events"]["open_locker"])
            assert flags["locker_open"] and not flags["locker_shut"]
            assert {
                l["switch"]
                for l in d["lights"]
                if l.get("switch", "").startswith(("locker_", "breach_"))
            } == {"locker_open", *(f"breach_{i}_open" for i in range(4))}
            leaves = [r for r in rows if r["mesh"] == "SM_Passage_Schranktuer"]
            socket = hall["attachments"]["shotgun"]
            assert len(leaves) == 2 and all(
                r["cm"] == socket["pivotCm"] for r in leaves
            )
            assert leaves[1]["yaw"] - leaves[0]["yaw"] == socket["openYawDelta"]
            apply(flags, hall["events"]["take_secret_ammo"])
            assert not flags["secret_ammo"]
            lightcount = Counter(
                l["ownerIndex"] for l in d["lights"] if "ownerIndex" in l
            )
            expected = {
                "Pendelleuchte": 1,
                "Wimpel": 1,
                "Visier": 1,
                "Blatt": 2,
                "Taster": 1,
                "Wandbild": 10,
                "Leiste": 1,
            }
            for i, r in enumerate(rows):
                if r["mesh"].startswith("SM_Passage_"):
                    assert lightcount[i] == expected.get(r["mesh"].split("_")[-1], 0)
            for model, zone in (("Pendelleuchte", "raum6_quartier"), ("Wimpel", "aussen_dach")):
                (source,) = [
                    lamp for lamp in d["lights"]
                    if lamp.get("source") == "SM_Passage_" + model
                ]
                owner = rows[source["ownerIndex"]]
                assert owner["zone"] == zone and owner["mesh"] == source["source"]
                assert source["kind"] == "point" and source["intensityCd"] > 0
            workshop = [
                l
                for l in d["lights"]
                if "ownerIndex" in l and rows[l["ownerIndex"]]["zone"] == "raum2_licht"
            ]
            assert [l["cm"] for l in workshop] == [[-1800, -3320, 170]]
            assert workshop[0]["rangeCm"] >= 1000
        if "outlook" in rules:
            court = rules["outlook"]
            flags = states.copy()
            assert not flags["convoy"]
            apply(flags, court["phases"]["fertig"])
            assert flags["convoy"]
            rifles = court["attachments"]["rifles"]
            assert len({tuple(a["stockCm"]) for a in rifles}) == 9
            assert (
                len(
                    [
                        r
                        for r in rows
                        if r.get("switch") == "convoy"
                        and r["mesh"] == "SM_Service_Siegel"
                    ]
                )
                == 9
            )
            assert len([r for r in rows if r["mesh"] == "SM_Outlook_Sperre"]) == 3
            lights = [l for l in d["lights"] if l.get("switch") == "convoy"]
            assert len(lights) == 13 and all(l["intensityCd"] > 0 for l in lights)
            trucks = [
                i
                for i, r in enumerate(rows)
                if r["mesh"] == "SM_Outlook_Lastwagen" and r.get("switch") == "convoy"
            ]
            assert len(trucks) == 2
            rig = court["vehicle"]
            assert rig["body"] == "SM_Outlook_Lastwagen"
            assert len(rig["wheels"]) == 6 and len(rig["lights"]) == 4
            assert set(rig["seats"]) == {"driver", "passenger"}
            assert (
                rig["seats"]["driver"]["cm"][1] < 0 < rig["seats"]["passenger"]["cm"][1]
            )
            assert len({tuple(w["cm"]) for w in rig["wheels"]}) == 6
            assert sum(w["steerable"] for w in rig["wheels"]) == 2

            def mounted(body, local):
                x, y, z = local["cm"]
                return world_cm(body, (x / 100, -y / 100, z / 100))

            for i, body in enumerate(rows):
                if body["mesh"] != rig["body"]:
                    continue
                children = [r for r in rows if r.get("parentIndex") == i]
                for child, w in zip(children, rig["wheels"], strict=True):
                    assert child["mesh"] == rig["wheel"] and not child.get("useUCX")
                    assert math.dist(child["cm"], mounted(body, w)) < 0.01
                    assert child["yaw"] == body["yaw"] + w["yaw"]
                    assert child.get("switch") == body.get("switch")
                    assert child.get("minLOD") == body.get("minLOD")
                    assert w["steerable"] == (w["cm"][0] > 0)
                    assert w["spinSign"] * w["cm"][1] > 0
                    assert w["radiusCm"] == w["cm"][2]
                mounted_lights = [l for l in d["lights"] if l.get("ownerIndex") == i]
                for lamp, socket in zip(mounted_lights, rig["lights"], strict=True):
                    assert lamp["cm"] == mounted(body, socket)
                    assert all(lamp[k] == v for k, v in socket.items() if k != "cm")
            globe = court["approach"]
            assert not any(r["mesh"] == globe["mesh"] for r in rows)
            assert (
                WORLD / "outlook" / globe["texture"]
            ).resolve() == WORLD / "passage/Orisune_C.png"
            assert (
                read(WORLD / "outlook/material.json")["Ref_Orisune"]["base"]
                == globe["texture"]
            )
        if "ringfall" in kits:
            from collections import Counter
            from math import dist

            event = rules["events"]["h8_brood_release"]
            cave = read(WORLD / "brut/hoehle.json")
            old = event["caveIndices"]
            assert old == [133, 134, 135, 136]
            assert all(cave["instances"][i]["mesh"] == "SM_Brut_Ringbruch" for i in old)
            lights = [cave["lights"][i] for i in event["caveLightIndices"]]
            assert Counter(l["ownerIndex"] for l in lights) == {i: 6 for i in old}
            assert (
                not event["physics"] and not event["collision"] and not event["damage"]
            )
            assert event["durationSec"] <= 1.6 and event["releaseClipSec"] == 0.4
            assert Counter(t["sourceIndex"] for t in event["tracks"]) == {
                i: 3 for i in old
            }
            assert sum(r["mesh"] == "SM_Ringfall_Rest" for r in rows) == 4
            assert not any(
                r.get("useUCX") for r in rows if r["mesh"].startswith("SM_Ringfall_")
            )
            rocks = [
                r["cm"]
                for r in cave["instances"]
                if r["mesh"] == "SM_Brut_Deckungsfels"
            ]
            eggs = [
                r["cm"] for r in cave["instances"] if r["mesh"] == "SM_Brut_Eigruppe"
            ]
            assert len(rocks) == 3 and len(eggs) == 4
            targets = []
            for track in event["tracks"]:
                falling = rows[track["instanceIndex"]]
                ground = rows[track["groundIndex"]]
                assert (
                    falling["switch"] == "ring_falling"
                    and ground["switch"] == "ring_ground"
                )
                frames = track["keys"]
                assert all(
                    a["timeSec"] < b["timeSec"] and a["cm"][2] > b["cm"][2]
                    for a, b in pairwise(frames)
                )
                assert frames[0]["timeSec"] == 0 and frames[0]["cm"] == falling["cm"]
                assert event["bodyContactClipSec"] < frames[-1]["timeSec"] + 0.4 <= 2
                assert frames[-1]["cm"][:2] == ground["cm"][:2]
                x, y, z = ground["cm"]
                assert z == -2600 and abs(y - 1800) > 520
                (x0, y0), (x1, y1) = event["bodyBoundsCm"]
                assert x < x0 - 105 or x > x1 + 105 or y < y0 - 105 or y > y1 + 105
                assert all(dist((x, y), r[:2]) > 435 for r in rocks)
                assert all(dist((x, y), r[:2]) > 285 for r in eggs)
                assert all(dist((x, y), r) > 210 for r in targets)
                targets.append((x, y))
            flags = states.copy()
            for step in (
                "after",
                "reset",
                "release",
                "reset",
                "release",
                "after",
                "reset",
            ):
                apply(flags, event[step])
                assert flags["ring_falling"] == (step == "release")
                assert flags["ring_ground"] == (step == "after")
                assert flags["ring_torn"] == (step != "reset")
                assert event[step]["intact"] == (step == "reset")
            from ring_state import sample

            reset = sample(event, -1)
            assert (
                not any(reset["visible"].values())
                and reset["intact"]
                and not reset["poses"]
            )
            assert sample(event, 2) == sample(event, event["durationSec"])
            for i in range(193):
                frame = sample(event, i / 120)
                assert frame["torn"] and not frame["intact"]
                for track in event["tracks"]:
                    j = track["instanceIndex"]
                    assert frame["visible"][j] != frame["visible"][track["groundIndex"]]
                    assert (j in frame["poses"]) == frame["visible"][j]
            assert sample(event, -1) == reset
            assert not sample(event, 1.6)["poses"]
        if "props" in kits:
            from collections import Counter
            from math import dist

            props = rules["props"]
            flags = states.copy()
            assert flags["a2_gear"] and not flags["a2_plate"]
            apply(flags, props["events"]["a2_welded"])
            assert flags["a2_plate"] and not flags["a2_gear"]
            assert not flags["stores"]
            apply(flags, props["phases"]["fertig"])
            assert flags["stores"]
            assert not flags["streaks"]
            apply(flags, props["events"]["overflight"])
            assert flags["streaks"] and props["effects"]["streaks"]["durationSec"] == 2
            assert props["effects"]["smoke"]["topCm"] == [38000, -6400, 14000]
            counts = Counter(
                r["mesh"] for r in rows if r["mesh"].startswith("SM_Props_")
            )
            for key, number in {
                "Maske": 2,
                "Reparatur": 1,
                "Sanitaet": 6,
                "Brett": 1,
                "Stange": 2,
                "Bruchschale": 18,
                "Panzertier": 28,
                "Polster": 54,
                "Fasern": 35,
                "Spur": 2,
                "Fluss": 38,
                "Pfeiler": 1,
                "Abriss": 2,
                "Steilwand": 30,
            }.items():
                assert counts["SM_Props_" + key] == number
            nests = [
                r
                for r in read(WORLD / "brut/hoehle.json")["instances"]
                if r["mesh"] == "SM_Brut_Eigruppe"
            ]
            assert len(nests) == 4
            for j, nest in enumerate(nests):
                tag = f"shell_{j}"
                assert not flags[tag]
                apply(flags, props["events"][f"egg_group_{j}"])
                assert flags[tag]
                shards = [r for r in rows if r.get("switch") == tag]
                assert len(shards) == (5 if j < 2 else 4)
                assert all(
                    dist(r["cm"], nest["cm"]) < 100 and not r.get("useUCX")
                    for r in shards
                )
            remote = [
                i
                for i, r in enumerate(rows)
                if r["zone"] == "ferne" and r["mesh"] == "SM_Outlook_Lastwagen"
            ]
            assert len(remote) == 2
            owners = Counter(l["ownerIndex"] for l in d["lights"] if "ownerIndex" in l)
            assert all(rows[i]["minLOD"] == 2 and owners[i] == 4 for i in remote)
            for i, r in enumerate(rows):
                if r.get("switch") in {"stores", "a2_gear", "streaks"}:
                    assert owners[i] == (
                        2
                        if r["mesh"] == "SM_Props_Brett"
                        else int(
                            r["mesh"]
                            in {
                                "SM_Landing_Bodenlicht",
                                "SM_Lager_Feldlicht",
                                "SM_Props_Spur",
                            }
                        )
                    )
            # The same candle sockets exist in the early and final shrine.
            # Check only active lamps, including the phase-dependent field gear.
            phase_flags = states.copy()
            for phase in ("ruine", "vorposten", "fertig"):
                for name in kits:
                    change = rules.get(name, {}).get("phases", {}).get(phase)
                    if change:
                        apply(phase_flags, change)
                court = read(
                    (world if phase == "fertig" else WORLD) / f"zustaende/{phase}.json"
                )
                active = [
                    lamp
                    for lamp in d["lights"] + court["lights"]
                    if lamp.get("kind") == "point"
                    and phase_flags.get(lamp.get("switch"), not lamp.get("hidden"))
                ]
                sockets = Counter(tuple(lamp["cm"]) for lamp in active)
                assert len(sockets) == len(active), (phase, sockets.most_common(1))
                sources = Counter(lamp["source"] for lamp in active)
                assert sources["Treppenlicht"] == 14
                if phase != "ruine" and "altar" in kits:
                    assert sources["Kerze"] == 28
                assert sources["SM_Props_Brett"] == 2 * int(phase == "fertig")
                assert sum(lamp.get("switch") == "stores" for lamp in active) == (
                    20 if phase == "fertig" else 0
                )
        from daylight import setup

        assert rules["sky"] == setup()
        assert "fog" not in d and "suns" not in d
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
    check(
        sys.argv[1:] or ["service", "altar", "passage", "outlook", "ringfall", "props"]
    )
