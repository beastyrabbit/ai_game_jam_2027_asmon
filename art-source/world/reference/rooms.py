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


def quarters(site, out):
    # Object overrides keep the shared ceiling, corridor and other rooms unmodified.
    import bpy

    mat = site.mats["Stein"].copy()
    mat.name = "Ref_Quarters"
    tree = mat.node_tree
    add, link = tree.nodes.new, tree.links.new
    bs = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
    base = bs.inputs["Base Color"].links[0].from_socket
    uv = add("ShaderNodeVectorMath")
    uv.operation = "MULTIPLY_ADD"
    uv.inputs[1].default_value = (1 / 16, 1 / 32, 0)
    uv.inputs[2].default_value = (80 / 16, 13 / 32, 0)
    link(add("ShaderNodeNewGeometry").outputs["Position"], uv.inputs[0])
    wear = add("ShaderNodeTexImage")
    wear.image = bpy.data.images.load(str(out.parent / "Wear.png"))
    wear.image.colorspace_settings.name = "Non-Color"
    wear.image.alpha_mode = "CHANNEL_PACKED"
    wear.extension = "EXTEND"
    link(uv.outputs[0], wear.inputs[0])
    mul = add("ShaderNodeVectorMath")
    mul.operation = "MULTIPLY"
    link(base, mul.inputs[0])
    link(wear.outputs[0], mul.inputs[1])
    scale = add("ShaderNodeVectorMath")
    scale.operation = "SCALE"
    scale.inputs["Scale"].default_value = 2
    link(mul.outputs[0], scale.inputs[0])
    link(scale.outputs[0], bs.inputs["Base Color"])
    link(wear.outputs["Alpha"], bs.inputs["Roughness"])
    positions = []
    for obj, row in zip(site.objects, site.rows, strict=True):
        if row["zone"] == descent.QUARTERS and row["mesh"] == "SM_Hoch_Boden" and row["cm"][2] == 0:
            slot = next(s for s in obj.material_slots if s.material == site.mats["Stein"])
            slot.link = "OBJECT"
            slot.material = mat
            positions.append(row["cm"])
    assert len(positions) == 24
    common.write_json(
        str(out / "descent/quarters.json"),
        {
            "Ref_Quarters": {
                "parent": "M_Stein",
                "positionsCm": positions,
                "mesh": "SM_Hoch_Boden",
                "linearRGBA": "../../Wear.png",
                "uvScaleWorldCm": [1 / 1600, 1 / 3200],
                "uvOffset": [80 / 16, 19 / 32],
                "rgbMultiply": 2,
                "alpha": "roughness",
                "metallic": 0,
            }
        },
    )


def main(out, plants, *views):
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
    quarters(site, out)
    site.show(out, 14, [str(v) for v in views] or ["quartier", "porter", "spinde"])
    if views:
        return

    def courtyard(scene, filename, w, n):
        if Path(filename).stem in ("quartier", "fertig"):
            journey.render(scene, str(out / ("hof-" + Path(filename).name)), w, n)

    states.render = courtyard
    states.ROOT = out
    shutil.copy(journey.ROOT / "quartier/Weg.png", out / "quartier")
    states.build("fertig", plants, out, 1440, 14)


if __name__ == "__main__":
    main(*map(Path, sys.argv[sys.argv.index("--") + 1 :]))
