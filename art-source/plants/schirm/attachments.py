"""Write checked seats and an individual distance policy for the compact set."""

exec((src / "living/contacts.py").read_text())
cache = Path(sys.argv[-1])
dest = out / "waldholz"
for family in sys.argv[sys.argv.index("compact") + 1 : -1]:
    name = f"SM_{family}_Stamm"
    with bpy.data.libraries.load(str(cache / (family + ".blend")), link=False) as (
        a,
        b,
    ):
        b.meshes = [name + "_LOD" + str(i) for i in range(3)]
    surfaces = [
        surface([v.co for v in m.vertices], [p.vertices[:] for p in m.polygons])
        for m in b.meshes
    ]
    height = round(max(v.co.z for v in b.meshes[0].vertices))
    rows = sockets(surfaces, 2 if family == "Hohl" else 1, height, name)
    assert len(rows) >= 3
    data = dict(stem=name, sockets=rows, distance_cm=[90, 340, 900], max_lod0=1)
    (dest / (family + "-Auflage.json")).write_text(json.dumps(data, indent=2) + "\n")
    print(family, len(rows), flush=True)
