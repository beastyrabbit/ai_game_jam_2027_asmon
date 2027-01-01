"""Confirm material bindings and UV extent against the four released FBXs."""

from pathlib import Path
import sys
import json
import bpy
import numpy as np

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parents[1] / "lib"))
from check_ground import import_fbx
import blkit as bk

out = Path(sys.argv[-1])
spec = json.loads((out / "MaterBudget.json").read_text())
src = here.parents[1] / "export/mater"
bk.reset()
with bpy.data.libraries.load(str(out / "MaterBudget.blend")) as (data, dest):
    dest.materials = list(data.materials)
assert {m.name for m in dest.materials} == set().union(
    *(s.values() for s in spec["overrides"].values())
)
for m in dest.materials:
    for node in m.node_tree.nodes:
        if node.type == "TEX_IMAGE":
            assert node.image.packed_file
for i in range(4):
    rig, (obj,) = import_fbx(src / f"SK_Mater_LOD{i}.fbx")
    assert len(rig.data.bones) == 55
    mesh = obj.data
    slots = [m.name.split(".")[0] for m in mesh.materials]
    assert slots == spec["slots"], slots
    assert mesh.color_attributes["Wear"]
    uv = mesh.uv_layers["Stock"].data
    coords = np.array(
        [
            uv[j].uv[:]
            for f in mesh.polygons
            if f.material_index == 7
            for j in f.loop_indices
        ]
    )
    coords[:, 1] = 1 - coords[:, 1]
    addr = coords * 0.5 + spec["M_Mater_Veil_Baked"]["ue_uv0_add"]
    assert np.allclose(addr.min(0), 0, atol=1e-5) and np.allclose(
        addr.max(0), 1, atol=1e-5
    )
    print("verified", i, len(slots), len(coords))
