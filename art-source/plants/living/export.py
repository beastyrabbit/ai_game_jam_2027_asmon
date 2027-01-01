exec((src / "living/organisms.py").read_text())
exec((src / "living/material.py").read_text())
folder = out / "living"
folder.mkdir(exist_ok=True)
mat = bpy.data.materials.new("M_Aufsitzer")
for kind, label in enumerate(names):
    shapes = [build_organism(kind, l) for l in range(4)]
    group, lods = export("SM_Auf_" + label, shapes, folder)
    group.location = (0, (kind % 3 - 1) * 178, 150 if kind < 3 else 0)
mat.name = "Placeholder"
mat2 = growth_material("//../export/plants/living/")
for obj in bpy.data.objects:
    if obj.type == "MESH":
        obj.data.materials[0] = mat2
bpy.data.materials.remove(mat)
(docs / "aufsitzer.json").write_text(json.dumps(report, indent=2) + "\n")
print(report)
save_scene("Aufsitzer.blend", (0, 0, 85), 465)
