"""Four second stems. Deformation goes to zero before the common root joint."""

from pathlib import Path

exec((Path(__file__).parent / "geometry.py").read_text())
from math import sin, pi
from copy import deepcopy

bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
sc.unit_settings.system = "METRIC"
sc.unit_settings.scale_length = 0.01
material = bpy.data.materials.new("M_Hain")
recipes = read(base / "waldholz/Baum-Rezepte.json")
forms = {}
stats = {}
for family in ("Netzbogen", "Schirm", "Hohl", "Windtreppe", "Schleierbaum"):
    a = deepcopy(recipes[family])
    a["family"] = family
    a["growth"] = read(base / "waldholz" / (family + "-Auflage.json"))
    forms[family] = a
    if family == "Schleierbaum":
        continue
    orig = a["wood"][0]
    key = orig + "_B"
    b = forms[family + "B"] = deepcopy(a)
    b["wood"][0] = b["growth"]["stem"] = key
    collar = (
        max(
            coords(obj)[:, 2].max()
            for n, obj in models(a["wood"][1]).items()
            if not n.startswith("UCX_")
        )
        + 2
    )

    def shift(x, y, z):
        h = {"Netzbogen": 706, "Schirm": 974, "Hohl": 1260, "Windtreppe": 782}[family]
        t = min(1, max(0, (z - collar) / (h - collar)))
        u = t * t * (3 - 2 * t)
        w = sin(pi * t) ** 2
        if family == "Netzbogen":
            return (116 * u, -136 * w + 48 * u, (0.20 * x + 76) * u)
        if family == "Schirm":
            return (318 * u, -122 * w, 48 * u)
        if family == "Hohl":
            return (136 * u - 0.37 * x * w, 112 * w + 0.29 * x * w, 62 * u)
        return (-203 * u + 141 * w, 94 * u - 84 * w, -49 * u)

    for row in b["canopy"] + b["growth"]["sockets"]:
        x, y, z = row["cm"]
        dx, dy, dz = shift(x, -y, z)
        row["cm"] = [round(float(v), 4) for v in (x + dx, y - dy, z + dz)]
        if "pivot_cm" in row:
            row["pivot_cm"] = row["cm"]
        if row["mesh"].startswith("SM_Dach_"):
            row["mesh"] = row["mesh"][:-1] + str(1 - int(row["mesh"][-1]))
        if family == "Hohl" and row["mesh"].startswith("SM_Wald"):
            row["mesh"] = "SM_Wald_Krone1"
            row["cm"] = [136, 0, 62]
    group = bpy.data.objects.new(key, None)
    sc.collection.objects.link(group)
    group["fbx_type"] = "LodGroup"
    members = [group]
    tris = []
    hulls = 0
    for name, obj in sorted(models(orig).items()):
        new = name.replace(orig, key)
        m = geometry(obj, new, shift)
        ob = bpy.data.objects.new(new, m)
        sc.collection.objects.link(ob)
        members.append(ob)
        if new.startswith("UCX_"):
            hulls += 1
        else:
            ob.parent = group
            m.materials.append(material)
            tris.append(len(m.polygons))
    bpy.ops.object.select_all(action="DESELECT")
    for ob in members:
        ob.select_set(True)
    path = dest / (key + ".fbx")
    bpy.ops.export_scene.fbx(
        filepath=str(path),
        use_selection=True,
        axis_forward="Y",
        axis_up="Z",
        apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_UNITS",
        use_metadata=False,
        bake_anim=False,
        colors_type="LINEAR",
        path_mode="STRIP",
        use_triangles=True,
    )
    stats[key] = dict(
        bytes=path.stat().st_size,
        triangles=tris,
        collision=hulls,
        height_cm=round(
            max(v.co.z for v in bpy.data.objects[key + "_LOD0"].data.vertices)
        ),
    )
    print(key, stats[key], flush=True)
(dest / "Stamm.json").write_text(json.dumps(stats, indent=2) + "\n")
(cache / "forms.json").write_text(json.dumps(forms))
