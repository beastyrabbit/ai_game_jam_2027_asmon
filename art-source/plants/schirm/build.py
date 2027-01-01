"""Generate the study and its modular exports from one welded surface."""

from mathutils.kdtree import KDTree

exec((src / "schirm/form.py").read_text())
cache = Path(sys.argv[-1]).resolve()
head = V((-1.724596, 0.18027, 9.780429))
ob, hulls, lines, spine = sculpt(720, head)
print("Ready", flush=True)
exec((src / "schirm/carve.py").read_text())
study = "draft" in sys.argv
levels = [
    sections(i, n)
    for i, n in enumerate([86000, 22100, 7300, 1620])
    if not study or not i
]
bpy.data.objects.remove(ob, do_unlink=True)
mat = bpy.data.materials.new("M_Schirmrinde")
for i, name in enumerate(["Stamm", "Wurzel"]):
    key = "SM_Schirm_" + name
    if study:
        levels[0][i].mesh(key + "_LOD0", 100)
    else:
        folder = out / "schirm"
        folder.mkdir(exist_ok=True)
        export(key, [pair[i] for pair in levels], folder)
if not study:
    from copy import copy

    def alternate(pair, index):
        original = pair[index]
        new = copy(original)

        def shift(p):
            x, y, z = p
            if index:
                t = max(0, 1 - z / 0.61) ** 2
                return V((0.31 * sin(3 * y + 0.9 * x), 0.23 * cos(2 * x - y), 0)) * t
            t = min(1, max(0, (z - 1.6) / (head.z - 1.6)))
            return V((0.84 * sin(pi * t), 0.61 * sin(t * tau), 0)) * sin(pi * t)

        new.points = [
            p if i in original.locked else p + shift(p)
            for i, p in enumerate(original.points)
        ]
        new.hulls = [(a + shift(a), b + shift(b), r) for a, b, r in original.hulls]
        from mathutils import Matrix

        def normal(i, p, n):
            if i in original.locked:
                return n
            diff = Matrix(
                [
                    axis + (shift(p + axis * 0.001) - shift(p)) * 1000
                    for axis in (V((1, 0, 0)), V((0, 1, 0)), Z)
                ]
            )
            return tuple((diff.inverted_safe() @ V(n)).normalized())

        new.normals = [
            normal(i, p, n)
            for i, (p, n) in enumerate(zip(original.points, original.normals))
        ]
        return new

    for i, name in enumerate(["Bogen", "Flut"]):
        group, lods = export(
            "SM_Schirm_" + name, [alternate(pair, i) for pair in levels], folder
        )
        group.location.x = 740
    (docs / "schirm.json").write_text(json.dumps(report, indent=2) + "\n")
save_scene(str(cache / "Schirm.blend"), (0, 0, 340), 1120)
