"""Generate the study and its modular exports from one welded surface."""

from mathutils.kdtree import KDTree

exec((src / "schirm/form.py").read_text())
cache = Path(sys.argv[-1]).resolve()
head = V((-1.724596, 0.18027, 9.780429))
compact = "compact" in sys.argv
family = sys.argv[sys.argv.index("compact") + 1] if compact else "Schirm"
shared = family == "Wickelbaum"
if shared:
    family = "Schirm"
if family == "Hohl":
    exec((src / "hollow.py").read_text())
elif family != "Schirm":
    exec((src / "schirm/catalog.py").read_text())
ob, hulls, lines, spine = sculpt(720, head, compact, family)
print("Ready", flush=True)
exec((src / "schirm/carve.py").read_text())
study = "draft" in sys.argv
budget = {
    "Schirm": 56000,
    "Hohl": 56000,
    "Netzbogen": 35500,
    "Windtreppe": 29000,
    "Schleierbaum": 27000,
}.get(family, 16000)
targets = (
    [budget, budget // 4, budget // 13, budget // 48]
    if budget != 56000
    else [56000, 14200, 4400, 1100]
)
levels = (
    []
    if shared
    else [
        sections(i, n)
        for i, n in enumerate(targets if compact else [86000, 22100, 7300, 1620])
        if not study or not i
    ]
)
bpy.data.objects.remove(ob, do_unlink=True)
mat = bpy.data.materials.new("M_Schirmrinde")
if shared:
    family = "Wickelbaum"
    exec((src / "schirm/straighten.py").read_text())
for i, name in enumerate(["Stamm", "Wurzel"]):
    if shared and i:
        root_name = "SM_Schirm_Wurzel"
        report[root_name] = json.loads((folder / "Schirm.json").read_text())[root_name]
        continue
    key = "SM_" + family + "_" + name
    if study:
        levels[0][i].mesh(key + "_LOD0", 100)
    else:
        folder = out / ("waldholz" if compact else "schirm")
        folder.mkdir(exist_ok=True)
        export(key, [pair[i] for pair in levels], folder)
if compact and not study:
    (folder / (family + ".json")).write_text(json.dumps(report, indent=2) + "\n")
elif not study:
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
save_scene(str(cache / (family + ".blend")), (0, 0, 340), 1120)
