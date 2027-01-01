"""Rehearse the dry finishes and their Unreal recipes without writing the game export."""

import json
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import common
import descent
import journey
import kit
import landing
import states
import surfaces


def stage(out):
    original = journey.ROOT
    destination = out / "hochkultur"
    destination.mkdir(exist_ok=True)
    maps = surfaces.maps(destination, kit.PALETTE)
    # Material-only overlay. Keep all existing references, names and gameplay data.
    for source in sorted(original.glob("*/material.json")):
        data = json.loads(source.read_text())
        for key in ("Keramik", "Stein", "Rille", "Kante", "Blank", "Wachs"):
            name = "M_" + key
            if name not in data:
                continue
            entry = data[name]
            if "map" in entry:
                assert maps[name]["map"] == entry["map"]
                data[name] = maps[name]
            else:
                _, rough, metal, _ = journey.PALETTE[key]
                entry.update(roughness=rough, metallic=metal)
        common.write_json(str(out / source.parent.name / source.name), data)


def main(out, plants):
    if not out.is_absolute() or out.resolve().is_relative_to(Path(common.ROOT)):
        raise ValueError("Choose a scratch directory outside the project")
    assert (out / "fotos/H_Stahl.png").is_file()
    stage(out)
    # The scene manifest and route paint are unchanged. Only redirect the image and preview outputs.
    common.EXPORT = str(out)
    journey.LIB.update(Landing=landing.KIT, Descent=descent.KIT)
    site = journey.Site("descent")
    descent.build(site)
    site.load(plants)
    site.show(out, 14, ["quartier", "porter", "spinde"])

    def courtyard(scene, filename, w, n):
        if Path(filename).stem in ("quartier", "fertig"):
            journey.render(scene, str(out / ("hof-" + Path(filename).name)), w, n)

    states.render = courtyard
    states.ROOT = out
    shutil.copy(journey.ROOT / "quartier/Weg.png", out / "quartier")
    states.build("fertig", plants, out, 1440, 14)


if __name__ == "__main__":
    main(*map(Path, sys.argv[sys.argv.index("--") + 1 :]))
