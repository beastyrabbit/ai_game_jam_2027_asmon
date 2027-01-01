"""Rebuild one group into a scratch tree, comparing all gameplay hulls with the current delivery."""

import sys
from pathlib import Path

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here.parent), str(here)]
import shutil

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
import scene
import states
from build_kit import parse_fbx, verify_fbx
from check_states import read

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
    "lampen": {"hochkultur": {"Treppe"}, "quartier": {"Kran"}, "cult": {"Schrein"}},
    "innen": {"quartier": set(quarters.KIT), "cult": {"Bank"}, "descent": interior},
    "landung": {"landing": set(landing.KIT), "bastion": set(bastion.KIT), "cult": deck},
    "hof": {
        "bastion": {"Zeichen"},
        "quartier": {"Kran", "Kessel", "Fass", "Koffer"},
        "hochkultur": set(hoch.KIT),
        "lager": set(states.EXTRA),
        "cult": set(cult.KIT) - deck - {"Bank"},
    },
    "hof2": {
        "hochkultur": {
            "Treppe",
            "Bogenwand",
            "Rippe",
            "Lichtrippe",
            "Galerie",
            "GalerieOffen",
            "Sturz",
            "SturzOben",
        },
        "cult": {"Schrein", "Kerzenbrett", "Plane"},
        "quartier": {"Kerzen", "Kran"},
        "landing": {"Kapsel"},
    },
    "halle": {"descent": hall},
    "halle2": {
        "descent": {"Rammstuetze", "Torbogen", "Hallenbogen", "Schrammen", "Feuchte"},
        "cult": {"Geschuetzsockel", "Zifferblatt"},
    },
    "unten2": {
        "descent": {"Schleusenrippe", "Schacht", "Pfeilerblende", "Deckenkranz"},
        "brut": {"Wurzelbogen"},
    },
    "unten": {"descent": set(descent.KIT) - interior - hall},
    "nest": {"brut": set(brood.KIT)},
    "krone": {"brut": {"Deckungsfels"}},
    "rest": {"raeumer": set(raeumer.KIT)},
    "stoff": {
        "quartier": {"Vorhang", "Waesche"},
        "descent": {"Bett", "Matratze"},
        "cult": {"Plane"},
        "lager": {"Trage", "Leitungen"},
        "landing": {"Unterstand"},
    },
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
    materials["Splitterschale"] = materials["Keramik"].copy()
    materials["Splitterschale"].name = "M_Splitterschale"
    result = {}
    specials = {}
    if group == "landung":
        models, bank, rocks = scene.fittings(cache)
        for k, obj in models.items():
            name = {
                "7": "SM_Landing_Schutzwand07",
                "8": "SM_Landing_Schutzwand",
                "9": "SM_Landing_Schutzwand09",
            }.get(k, k)
            specials[name] = obj
        specials.update({"SM_Landing_Brust" + k: v for k, v in bank.items()})
        specials["SM_Landing_Geroell"] = rocks
        # Blender still writes an absolute FBX Video path with STRIP. Export only
        # material slots. The external recipes bind maps after import.
        for mat in {m for obj in specials.values() for m in obj.data.materials}:
            for node in list(mat.node_tree.nodes):
                if node.type == "TEX_IMAGE":
                    mat.node_tree.nodes.remove(node)
        shaders = read(cache / "material.json")
        maps = out / "beschlaege"
        maps.mkdir(exist_ok=True)
        for entry in shaders.values():
            for channel in ("base", "normal", "orm", "mask"):
                if channel in entry:
                    f = entry[channel]
                    shutil.copyfile(cache / "maps" / f, maps / f)
                    entry[channel] = "../beschlaege/" + f
        common.write_json(out / "beschlaege.json", shaders)
    for folder, selection in groups[group].items():
        prefix = {"hochkultur": "Hoch", "brut": "Brut"}.get(folder, folder.title())
        destination = out / folder
        destination.mkdir(exist_ok=True, parents=True)
        picked = {k: v for k, v in kits[folder].items() if k in selection}
        levels = [kit.create(picked, materials, i) for i in range(3)]
        result[folder] = {}
        extra = [
            k.split("_", 2)[2]
            for k in specials
            if k.startswith(f"SM_{prefix}_") and k.split("_", 2)[2] not in picked
        ]
        for key in [*picked, *extra]:
            name = f"SM_{prefix}_{key}"
            prototype = "Schutzwand" if key.startswith("Schutzwand") else key
            boxes = levels[0][prototype][1] if prototype in picked else []
            if name in specials:
                model = specials[name]
                if prototype in picked:
                    measure.check_size(model, levels[0][prototype][0])
                lods = [
                    model,
                    measure.reduce(model, 0.22),
                    measure.reduce(model, 0.048),
                ]
            else:
                lods = [row[key][0] for row in levels]
            file = destination / (name + ".fbx")
            original = Path(common.EXPORT) / folder / file.name
            size = common.export_fbx(str(file), name, lods, boxes)
            assert size < 50_000_000
            assert str(out).encode() not in file.read_bytes(), name
            verify_fbx(file, name, lods, boxes)
            measure.verify_layout(file, name, boxes)
            if prototype != key:
                original = original.with_name("SM_Landing_Schutzwand.fbx")
            old = hulls(original) if original.exists() else {}
            if prototype != key:
                old = {k.replace(b"Schutzwand", key.encode()): v for k, v in old.items()}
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
    if group == "halle2":
        import fractures

        common.write_json(out / "wasser.json", fractures.wet_recipe())
    common.write_json(out / (group + ".json"), result)


if __name__ == "__main__":
    output, group, cache = sys.argv[sys.argv.index("--") + 1 :]
    build(Path(output), group, Path(cache))
