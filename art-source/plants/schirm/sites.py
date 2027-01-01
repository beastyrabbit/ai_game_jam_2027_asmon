"""Find new seats on all three close levels of each welded bole."""

exec((src / "living/contacts.py").read_text())
items = {}
with bpy.data.libraries.load(str(Path(sys.argv[-1]) / "Schirm.blend"), link=False) as (
    a,
    b,
):
    b.meshes = [
        m
        for m in a.meshes
        if m.startswith(("SM_Schirm_Stamm_LOD", "SM_Schirm_Bogen_LOD"))
    ]
for key in ("Stamm", "Bogen"):
    name = "SM_Schirm_" + key
    surfaces = []
    for level in range(3):
        m = bpy.data.meshes[f"{name}_LOD{level}"]
        surfaces.append(
            surface([v.co for v in m.vertices], [p.vertices[:] for p in m.polygons])
        )
    items[name] = sockets(surfaces, 1, 1200, name)
    assert len(items[name]) == 6
(out / "schirm/Auflage.json").write_text(json.dumps(items, indent=2) + "\n")
print("Supports", sum(map(len, items.values())))
