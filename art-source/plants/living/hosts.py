exec((src / "living/contacts.py").read_text())
records = {
    **json.loads((out / "plants.json").read_text()),
    **json.loads(gzip.decompress((out / "variants.json.gz").read_bytes())),
}
placements = {}
for tag, row in records.items():
    if row["number"] > 10:
        continue
    levels = [catalog(row, l) for l in range(3)]
    placements[tag] = sockets(levels, row["number"], row["height_cm"], tag)
    print(tag, len(placements[tag]), flush=True)
with bpy.data.libraries.load(str(src / "Nahmodelle.blend"), link=False) as (a, b):
    b.meshes = [
        m for m in a.meshes if m.startswith(("SM_Nah_Hohlstamm_", "SM_Nah_Schirmbaum_"))
    ]
for tag in (
    "SM_Nah_Hohlstamm_1600",
    "SM_Nah_Schirmbaum_1200",
    "SM_Nah_Schirmbaum_1800",
    "SM_Nah_Schirmbaum_2600",
):
    trees = []
    for l in range(3):
        m = bpy.data.meshes[tag + "_LOD" + str(l)]
        uv = m.uv_layers[0].data
        faces = [
            f.vertices[:]
            for f in m.polygons
            if uv[f.loop_start].uv.x < 0.5 and uv[f.loop_start].uv.y > 0.5
        ]
        trees.append(surface([v.co for v in m.vertices], faces))
    targets = (
        [(246, 571), (-226, 530), (173, 420), (-166, 376), (132, 816), (-258, 605)]
        if "Hohl" in tag
        else None
    )
    placements[tag] = sockets(trees, 1, 1200, tag, targets)
assert len(placements) == 84
(folder / "Aufsitzer.json").write_text(json.dumps(placements, indent=2) + "\n")
print("Trees", len(placements), "Sites", sum(map(len, placements.values())))
