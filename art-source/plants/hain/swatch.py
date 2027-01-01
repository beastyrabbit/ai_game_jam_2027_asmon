"""Frame a small patch of each actual upper stem at the same physical scale."""

from pathlib import Path

exec((Path(__file__).parent / "geometry.py").read_text())
exec((src / "hain/material.py").read_text())
bpy.ops.wm.open_mainfile(filepath=str(src / "shore/Ufer.blend"), load_ui=False)
sc = bpy.context.scene
for ob in sc.objects:
    ob.hide_render = True
plain = next(
    o for o in sc.objects if o.name.startswith("SM_Nah_Hohlstamm_")
).data.materials[0]
sc.view_settings.exposure = -3.11
sc.cycles.samples = 6
sc.render.resolution_x = 456
sc.render.resolution_y = 496
sc.render.resolution_percentage = 100
cam = sc.camera = sc.objects["Ufer"]
cam.data.type = "ORTHO"
cam.data.ortho_scale = 77
cam.data.clip_end = 16000
from mathutils.bvhtree import BVHTree

for family in profiles:
    key = "SM_" + family + "_Stamm"
    m = geometry(models(key)[key + "_LOD0"], key)
    m.materials.append(bark(plain, family))
    ob = bpy.data.objects.new(key, m)
    sc.collection.objects.link(ob)
    sc.view_layers[0].update()
    tree = BVHTree.FromObject(ob, bpy.context.evaluated_depsgraph_get())
    z = {
        "Windtreppe": 224,
        "Hohl": 410,
        "Netzbogen": 204,
        "Stelzknolle": 241,
        "Segelbaum": 199,
    }.get(family, 326)
    # Choose the face with the broadest forward-facing neighbourhood.
    hits = []
    for i in range(-600, 600, 4):
        hit, normal, _, _ = tree.ray_cast(V((i, -900, z)), V((0, 1, 0)))
        if hit:
            hits.append((i, hit, normal))
    line = {i: v.y for i, v, n in hits}

    def score(row):
        i, p, n = row
        return (
            sum(abs(line.get(i + j, 999) - p.y) < 30 for j in range(-40, 44, 4)) - n.y
        )

    _, target, _ = max(hits, key=score)
    cam.location = target + V((0, -80, 0))
    cam.rotation_euler = V((0, 1, 0)).to_track_quat("-Z", "Y").to_euler()
    sc.render.filepath = str(cache / (family + "-skin.png"))
    bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(ob, do_unlink=True)
