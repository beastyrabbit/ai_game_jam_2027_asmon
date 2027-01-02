"""Revisit the game route from eye level. Render only, never rewrite a placement list."""

import importlib
import sys
from pathlib import Path

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parent)]
import corekit
import journey
from preview_kit import render


def table_light(site):
    """Include the passage overlay in the refectory view without changing descent."""
    import field_stock
    import remnants
    from forms import Part

    scene = corekit.read("passage/szene.json")
    key = "SM_Passage_Pendelleuchte"
    (lamp,) = [item for item in scene["lights"] if item.get("source") == key]
    row = scene["instances"][lamp["ownerIndex"]]
    part = Part(0)
    field_stock.capture(part)
    remnants.pendant(part)
    bank = corekit.coating.materials(corekit.root / "beschlaege")
    obj = part.object(key, field_stock.add(bank, {}, corekit.root / "service"))
    field_stock.project(part, obj.data)
    obj.hide_render = True
    site.parts[key] = (obj, [])
    site.rows = [*site.rows, row]
    return {"lights": [lamp], "instances": scene["instances"]}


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
    overlay = table_light(site) if group == "descent" else None
    site.load(plants)
    if overlay:
        site.bulbs.extend(corekit.fixtures.preview(overlay))
    module.check(site)
    site.show(out, samples, views)


if __name__ == "__main__":
    group, plants, out, width, samples, *views = sys.argv[sys.argv.index("--") + 1 :]
    inspect(group, Path(plants), Path(out), int(width), int(samples), views)
