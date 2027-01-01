"""One eye-level render per area from a specified source tree, never writing manifests there."""

import importlib
import sys
from pathlib import Path

source, cache, dest, group = sys.argv[sys.argv.index("--") + 1 :]
sys.path.insert(0, source)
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
if group in ("bastion", "descent", "landing"):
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
    site.show(
        out,
        12,
        {
            "bastion": ["bolzen", "eingang"],
            "descent": ["porter", "anlauf", "schleuse", "schacht"],
            "landing": ["luke"],
        }[group],
    )
elif group == "hof":
    import shutil

    states.ROOT = scratch
    (scratch / "quartier").mkdir(exist_ok=True)
    (scratch / "zustaende").mkdir(exist_ok=True)
    shutil.copy(journey.ROOT / "quartier/Weg.png", scratch / "quartier")

    def capture(sc, filename, w, n):
        if Path(filename).stem in ("kueche", "werkstatt"):
            render(sc, filename, 1200, n)

    states.render = capture
    states.build("fertig", plants, out, 1200, 12)
else:
    module = {"nest": brood, "rest": raeumer}[group]
    sc = common.reset()
    mats = kit.materials(module.PALETTE)
    finish.apply(mats)
    layout = list(module.layout())
    parts = kit.create(module.KIT, mats)
    kit.place(parts, layout)
    module.assemble(sc, parts, layout, mats, scratch)
    if group == "rest":
        common.camera(sc, (6.6, -4.5, 1.65), (0, 0, 2.1), 29)
    render(sc, str(out / (group + ".png")), 1280, 12)
