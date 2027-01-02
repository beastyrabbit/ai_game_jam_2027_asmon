"""Read the actual material parameters from the packed Revision 02 source."""

import json
import sys
from pathlib import Path

import bpy

source, out = sys.argv[-2:]
bpy.ops.wm.open_mainfile(filepath=source, load_ui=False)
table = {}
for m in {
    o.data.materials[0]
    for o in bpy.context.scene.objects
    if o.type in ("MESH", "CURVE")
}:
    nodes = m.node_tree.nodes
    bs = nodes["Principled BSDF"]
    dye = next(n for n in nodes if n.type == "MIX_RGB")
    paths = [n.image.name for n in nodes if n.type == "TEX_IMAGE"]
    scan = next((x.split("_Diffuse")[0] for x in paths if "_Diffuse" in x), None)
    baked = any("_ACTR" in x for x in paths)
    key = m.name.replace("ä", "ae").replace("ß", "ss").replace("ü", "ue")
    foliage = m.name in (
        "Huelle",
        "Nessel",
        "Faltenblatt",
        "Lanzette",
        "Halme",
        "Segge",
        "Schichtpilz",
        "Porensaum",
        "Leitgefäß",
    )
    water = m.name == "Regen"
    data = {
        "source": m.name,
        "scan": scan,
        "baked": baked,
        "tint": [round(x / 1.52, 5) for x in dye.inputs[2].default_value[:3]],
        "metallic": round(bs.inputs["Metallic"].default_value, 4),
        "roughness": round(bs.inputs["Roughness"].default_value, 4),
        "model": "SingleLayerWater"
        if water
        else "TwoSidedFoliage"
        if foliage
        else "DefaultLit",
        "twoSided": True,
        "normal": "DirectX",
        "colorSpace": "sRGB",
        "dataSpace": "linear",
        "subsurface": next(
            (
                round(n.inputs[0].default_value, 3)
                for n in nodes
                if n.type == "MIX_SHADER" and not n.inputs[0].is_linked
            ),
            0,
        ),
        "specular": round(bs.inputs["Specular IOR Level"].default_value, 3),
        "size": 4096 if key in ["Platten", "Borke", "Boden"] else 2048,
    }
    if baked and foliage:
        data["subsurface"] = next(
            round(n.inputs[0].default_value, 3)
            for n in nodes
            if n.type == "MATH" and n.operation == "MULTIPLY"
        )
    if water:
        data.update(ior=1.333, transmission=0.32, coat=0.59)
    data["maps"] = {
        name: f"T_{key}_{name}.png" for name in ["Color", "NormalDX", "ACTR"]
    }
    data["channels"] = {
        "ao": "ACTR.R",
        "curvature": "ACTR.G",
        "thickness": "ACTR.B",
        "roughness": "ACTR.A",
        "metallic": "scalar",
    }
    table[key] = data
Path(out, "Materials.json").write_text(
    json.dumps(table, sort_keys=True, indent=2) + "\n"
)
