"""One eye-level render per area from a specified source tree, never writing manifests there."""

import importlib
import sys
from pathlib import Path

source, cache, dest, group = sys.argv[sys.argv.index("--") + 1 :]
sys.path.insert(0, source)
sys.path.insert(1, str(Path(__file__).resolve().parent))
import brood
import common
import finish
import journey
import kit
import raeumer
import states
from preview_kit import render

out = Path(dest)
plants = Path(cache)
scratch = out / "check"
scratch.mkdir(exist_ok=True)
common.NOTES = str(scratch)
if group == "deck":
    import json

    import bpy
    import landing

    journey.LIB["Landing"] = landing.KIT
    journey.LIB["Bastion"] = importlib.import_module("bastion").KIT
    site = journey.Site("landing")
    from scene import setup

    setup(site.scene, 14, 1440)
    for folder in ("landing", "bastion"):
        for row in json.loads((journey.ROOT / folder / "szene.json").read_text())["instances"]:
            x, y, z = journey.metres(row["cm"])
            if row.get("hidden"):
                continue
            if (folder == "bastion" and y < -24) or (
                folder == "landing"
                and row["zone"] in ("aussen_deck", "aussen_zufahrt")
                and 87 <= y <= 201
                and -45 <= x <= 30
            ):
                site.rows.append(row)
    site.load(plants)
    for key, eye, target, lens in (
        ("eye-new", (-32.65, 195.47, 9.65), (-26.74, 190.54, 9.18), 27),
        ("side-new", (-29.375, 192.094, 9.448), (-27.94, 190.54, 9.387), 35),
    ):
        common.camera(site.scene, eye, target, lens)
        site.scene.render.resolution_y = 900
        site.scene.render.filepath = str(out / (key + ".png"))
        bpy.ops.render.render(write_still=True)
elif group in ("bastion", "descent", "landing", "halle", "unten"):
    selected = group
    if group in ("halle", "unten"):
        group = "descent"
    module = importlib.import_module(group)
    journey.LIB[group.title()] = module.KIT
    journey.LIB["Landing"] = importlib.import_module("landing").KIT
    site = journey.Site(group)
    module.build(site)
    if group == "bastion":
        import json

        site.rows = (
            list(site.rows) + json.loads((journey.ROOT / "landing/szene.json").read_text())["instances"]
        )
    site.load(plants)
    module.check(site)
    if selected == "unten":
        site.view("rippe", (-53.084, -1.032, -4.35), (-55.043, -2.382, -4.258), 28)
    site.show(
        out,
        12,
        {
            "bastion": ["bolzen", "eingang"],
            "descent": ["porter", "anlauf", "schleuse", "schacht"],
            "landing": ["luke"],
            "halle": ["porter", "anlauf"],
            "unten": ["schleuse", "schacht", "rippe", "wandwulst"],
        }[selected],
    )
elif group in ("hof", "licht", "handwerk", "wege", "lampen", "kerzen"):
    import shutil

    states.ROOT = scratch
    (scratch / "graybox").mkdir(exist_ok=True)
    shutil.copy(journey.ROOT / "graybox/graybox.json", scratch / "graybox")
    (scratch / "quartier").mkdir(exist_ok=True)
    (scratch / "zustaende").mkdir(exist_ok=True)
    shutil.copy(journey.ROOT / "quartier/Weg.png", scratch / "quartier")

    def capture(sc, filename, w, n):
        if group == "kerzen" and Path(filename).stem == "schrein":
            from forms import polar

            bulbs = [obj for obj in sc.objects if obj.type == "LIGHT" and obj.name.startswith("Kerze")]
            assert len(bulbs) == 28 and all(not bulb.hide_render for bulb in bulbs)
            common.camera(sc, polar(18.47, 315, 1.53, -1.02), polar(19.88, 315, 1.104, -0.5), 36)
            for hidden, suffix in ((True, "aus"), (False, "an")):
                for bulb in bulbs:
                    bulb.hide_render = hidden
                render(sc, str(out / ("kerzen-" + suffix + ".png")), 1200, 20)
        elif group in ("handwerk", "lampen") and Path(filename).stem == "fertig":
            common.camera(sc, (-6.48, -12.93, 1.65), (-13.78, -7.95, 3.54), 21)
            render(sc, str(out / "treppe.png"), 1200, n)
        elif group == "lampen" and Path(filename).stem in ("werkstatt", "schrein"):
            render(sc, filename, 1200 if Path(filename).stem == "werkstatt" else 1440, n)
        elif group == "handwerk" and Path(filename).stem == "werkstatt":
            render(sc, filename, 1200, n)
        elif group == "licht" and Path(filename).stem == "fertig":
            common.camera(sc, (1.48, -18.48, 1.66), (-2.3, 0, 4.55), 18.6)
            render(sc, str(out / "hoflicht.png"), 1440, n)
        elif group == "licht" and Path(filename).stem == "schrein":
            render(sc, filename, 1440, n)
        elif group == "hof" and Path(filename).stem in ("kueche", "werkstatt"):
            render(sc, filename, 1200, n)

    states.render = capture
    for mode in ("ruine", "vorposten", "fertig") if group == "wege" else ("fertig",):
        states.build(mode, plants, out, 1200, 12)
else:
    module = {"nest": brood, "rest": raeumer}[group]
    sc = common.reset()
    mats = kit.materials(module.PALETTE)
    finish.apply(mats)
    layout = list(module.layout())
    parts = kit.create(module.KIT, mats)
    kit.place(parts, layout)
    import shutil

    for filename in ("teile.json", "material.json"):
        shutil.copy(journey.ROOT / module.NAME / filename, scratch)
    module.assemble(sc, parts, layout, mats, scratch)
    module.verify(sc)
    if group == "rest":
        common.camera(sc, (6.6, -4.5, 1.65), (0, 0, 2.1), 29)
    render(sc, str(out / (group + ".png")), 1280, 12)
    if group == "nest":
        common.camera(sc, brood.at(310, 10, 1.65), brood.at(312, 17, 1.3), 27)
    else:
        common.camera(sc, (-5.4, -3.7, 1.65), (-1.7, -1.2, 2.1), 29)
    render(sc, str(out / (group + "-nah.png")), 1280, 12)
