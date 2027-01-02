"""Revisit the game route from eye level. Render only, never rewrite a placement list."""

import importlib
import sys
from pathlib import Path

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parent)]
import corekit
import journey
from preview_kit import render


def inspect(group, plants, out, width, samples, views):
    out.mkdir(parents=True, exist_ok=True)
    module = importlib.import_module(group)

    def capture(scene, path, *_):
        render(scene, path, width, samples)

    if group == "passage":
        corekit.render = capture
        for key in views:
            corekit.build(module, (str(out / (key + ".png")), *module.views[key], str(plants)))
        return
    journey.render = capture
    journey.LIB[group.title()] = module.KIT
    journey.LIB["Landing"] = importlib.import_module("landing").KIT
    site = journey.Site(group)
    module.build(site)
    if group == "bastion":
        site.rows = list(site.rows) + corekit.read("landing/szene.json")["instances"]
    site.load(plants)
    module.check(site)
    site.show(out, samples, views)


if __name__ == "__main__":
    group, plants, out, width, samples, *views = sys.argv[sys.argv.index("--") + 1 :]
    inspect(group, Path(plants), Path(out), int(width), int(samples), views)
