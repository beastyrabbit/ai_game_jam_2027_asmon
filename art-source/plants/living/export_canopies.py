exec((src / "living/canopies.py").read_text())
folder = out / "living"
mat = bpy.data.materials.new("M_Baumdach")
for part in crown_parts:
    for variant in range(2):
        group, _ = export(
            crown_name(part, variant),
            [canopy(part, variant, l) for l in range(4)],
            folder,
        )
        discard(group)
(docs / "baumkronen.json").write_text(json.dumps(report, indent=2) + "\n")
print(report)
