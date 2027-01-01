"""Populate both study trees from the same local transforms as the game."""

exec((src / "living/material.py").read_text())
flora = json.loads((src.parent / "export/plants/living/Aufsitzer.json").read_text())
labels = sorted({item["mesh"] for rows in flora.values() for item in rows})
with bpy.data.libraries.load(str(src / "Aufsitzer.blend"), link=False) as (_, library):
    library.meshes = [name + "_LOD0" for name in labels]
living_mat = growth_material("//../../export/plants/living/")
residents = {}
for label, m in zip(labels, library.meshes):
    part = m.copy()
    part.materials.clear()
    part.materials.append(living_mat)
    residents[label] = part
examples = {}
for host, key in [
    (trunk, "SM_Nah_Hohlstamm_1600"),
    (gold_tree, "SM_Nah_Schirmbaum_1200"),
]:
    for row in flora[key]:
        x, y, z = row["cm"]
        k = row["mesh"]
        obj = place(
            residents[k],
            (x, -y, z),
            -math.radians(row["yaw"]),
            tuple(row["scale"]),
            (math.radians(row["roll"]), -math.radians(row["pitch"])),
        )
        obj.parent = host
        if host == trunk and k not in examples:
            examples[k] = obj
