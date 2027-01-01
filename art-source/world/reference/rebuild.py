"""Rebuild one group into a scratch tree, comparing all gameplay hulls with the current delivery."""

import sys
from pathlib import Path

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here.parent), str(here)]
import bastion
import brood
import common
import cult
import descent
import finish
import hoch
import journey
import kit
import landing
import measure
import quarters
import raeumer
import states
from build_kit import parse_fbx, verify_fbx

kits = {
    "quartier": quarters.KIT,
    "cult": cult.KIT,
    "descent": descent.KIT,
    "bastion": bastion.KIT,
    "landing": landing.KIT,
    "hochkultur": hoch.KIT,
    "brut": brood.KIT,
    "lager": states.EXTRA,
    "raeumer": raeumer.KIT,
}
interior = {"Spind", "Stiefel", "Matratze", "Bett", "Gesuche", "Briefstapel"}
hall = {
    "Deckenkranz",
    "Rammstuetze",
    "Hallenbogen",
    "Torbogen",
    "Bodenplatte",
    "Bruchrand",
    "Bruchlippe",
    "Bruchsteg",
    "Schrammen",
}
deck = {"Gelenkfuss", "Kabel", "Kiste"}
groups = {
    "innen": {"quartier": set(quarters.KIT), "cult": {"Bank"}, "descent": interior},
    "landung": {"landing": set(landing.KIT), "bastion": set(bastion.KIT), "cult": deck},
    "hof": {"hochkultur": set(hoch.KIT), "lager": set(states.EXTRA), "cult": set(cult.KIT) - deck - {"Bank"}},
    "halle": {"descent": hall},
    "unten": {"descent": set(descent.KIT) - interior - hall},
    "nest": {"brut": set(brood.KIT)},
    "rest": {"raeumer": set(raeumer.KIT)},
}


def hulls(file):
    data, _ = parse_fbx.parse(str(file))
    sections = {s.id: s for s in data.elems}
    names = {n.props[0]: n.props[1].split(b"\0")[0] for n in sections[b"Objects"].elems if n.id == b"Model"}
    parents = {n.props[1]: n.props[2] for n in sections[b"Connections"].elems if n.props[0] == b"OO"}
    return {
        names[parents[n.props[0]]]: next(e.props[0] for e in n.elems if e.id == b"Vertices")
        for n in sections[b"Objects"].elems
        if n.id == b"Geometry" and names[parents[n.props[0]]].startswith(b"UCX_")
    }


def build(out, group, cache):
    out = out.resolve()
    assert not out.is_relative_to(Path(common.ROOT))
    common.reset()
    materials = kit.materials(journey.PALETTE)
    result = {}
    for folder, selection in groups[group].items():
        prefix = {"hochkultur": "Hoch", "brut": "Brut"}.get(folder, folder.title())
        destination = out / folder
        destination.mkdir(exist_ok=True, parents=True)
        picked = {k: v for k, v in kits[folder].items() if k in selection}
        levels = [kit.create(picked, materials, i) for i in range(3)]
        result[folder] = {}
        for key in picked:
            name = f"SM_{prefix}_{key}"
            lods = [row[key][0] for row in levels]
            boxes = levels[0][key][1]
            file = destination / (name + ".fbx")
            original = Path(common.EXPORT) / folder / file.name
            size = common.export_fbx(str(file), name, lods, boxes)
            assert size < 50_000_000
            verify_fbx(file, name, lods, boxes)
            measure.verify_layout(file, name, boxes)
            old = hulls(original)
            new = hulls(file)
            assert old.keys() == new.keys() and all(
                max(abs(a - b) for a, b in zip(old[k], new[k], strict=True)) < 0.001 for k in old
            ), name
            result[folder][key] = {
                "dreiecke": [common.triangles(o) for o in lods],
                "kollision": len(boxes),
                "bytes": size,
            }
        print(group, folder, len(picked), flush=True)
    # Write material recipes independently of FBX. Do not embed photo paths in meshes.
    common.EXPORT = str(out)
    finish.apply(materials)
    finish.write_recipes(out, materials, {})
    common.write_json(out / (group + ".json"), result)


if __name__ == "__main__":
    output, group, cache = sys.argv[sys.argv.index("--") + 1 :]
    build(Path(output), group, Path(cache))
