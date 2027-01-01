"""Second Shepherd. Build the actual production-resolution surface for inspection."""

from pathlib import Path
import sys
import bpy
import numpy as np
from mathutils import Vector

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here))
import stance as st, workshop as w, blkit as bk
import anatomy02 as frog, hide02 as hide

args = st.args
out = st.out
scene = st.scene
quick = st.fast
hide.prepare()
body = st.torso(frog.hands)
head = frog.face()
frog.finish_skin(head, out, 7300, True)
frog.finish_skin(body, out, 11750, False)
frog.features(head)
sight = w.mesh("Sight02", out, hide.finish)
w.parts.clear()
if "body" not in args:
    import armour02 as gear

    gear.build()
    import relic02

    relic02.build()
    ob = w.mesh("Equipment02", out, hide.finish)
    import delivery, contact

    print("SOURCE", bk.tris(ob), flush=True)
    if "dense" not in args:
        delivery.decimate(ob, 40850 - bk.tris(sight))
    for vertex in ob.data.vertices:
        if vertex.co.z < 0.25:
            vertex.co.z = 0
    ob.data.update()
    survey = contact.Survey(ob)
    survey.test(survey.raw, "Rest", 0)
    survey.report()
    from mathutils.bvhtree import BVHTree

    hand = BVHTree.FromPolygons(
        [v.co[:] for v in body.data.vertices],
        [t.vertices[:] for t in body.data.loop_triangles],
        all_triangles=True,
    )
    for k in ("gear", "capsule", *[f"hose{i}" for i in range(16)]):
        prop = BVHTree.FromPolygons(
            survey.source[k].tolist(), survey.groups[k][1].tolist(), all_triangles=True
        )
        assert not hand.overlap(prop), k
    print("SHAPES", [(x.name, bk.tris(x)) for x in (head, body, ob, sight)], flush=True)
    if "dense" not in args:
        assert sum(bk.tris(x) for x in (head, body, ob, sight)) <= 60000
        assert set(survey.groups) >= {
            "capsule",
            "gear",
            *[f"hose{i}" for i in range(16)],
        }
        for tag in ("foot_l", "foot_r"):
            assert survey.source[tag][:, 2].min() == 0
        # The apron, socket and two couplings are fitted joints.
        mounts = {
            ("chest", "apron"),
            ("chest", "capsule"),
            ("chest", "hose0"),
            ("gear", "hose15"),
        }
        for a, b in survey.count:
            linked = (
                a.startswith("hose")
                and b.startswith("hose")
                and abs(int(a[4:]) - int(b[4:])) == 1
            )
            assert linked or (a, b) in mounts, (a, b)
        assert not any(
            m in ("Glass", "Amber") for _, m in survey.detail["chest", "capsule"]
        )
        for obj in (head, body, ob, sight):
            assert obj.data.color_attributes.get("Wear") and obj.data.uv_layers.get(
                "Stock"
            )
        assert len([im for im in bpy.data.images if im.packed_files]) == len(
            hide.palette
        )
    scene.render.filepath = "//"
    for screen in bpy.data.screens:
        for area in screen.areas:
            s = area.spaces.active
            if area.type == "FILE_BROWSER" and s.params:
                s.params.directory = b"/" * 1023
                s.params.directory = b"//"
            if area.type == "VIEW_3D":
                s.overlay.show_overlays = False
                s.region_3d.view_distance = 264
                s.region_3d.view_location = (14, 10, 82)
                s.region_3d.view_rotation = Vector((-1, 0.19, -0.08)).to_track_quat(
                    "-Z", "Y"
                )
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.object.select_all(action="DESELECT")
    bpy.ops.wm.save_as_mainfile(
        filepath=str(out / "Shepherd02.blend"),
        compress=True,
        copy=True,
        relative_remap=False,
    )


def shoot(name, target, location, width, res):
    if "mesh-only" in args:
        return
    bk.camera(np.array(target) + np.array(location) * 5, target, 50, width)
    scene.render.resolution_x, scene.render.resolution_y = res
    bk.shot(out / (name + ".png"))


bk.studio(
    (800, 900), 6 if quick else 22, (0.74, 0.676, 0.62), True, sun=0, strength=0.5
)
scene.cycles.device = "CPU"
scene.cycles.max_bounces = 7
scene.view_settings.look = "AgX - Medium High Contrast"
for pos, power, width, height, color in [
    ((167, -105, 242), 594000, 59, 61, (1, 0.881, 0.734)),
    ((-117, 121, 209), 489000, 72, 108, (0.841, 0.919, 1)),
    ((162, 117, 127), 149000, 60, 106, (0.82, 0.91, 1)),
    ((139, -11, 78), 24000, 62, 18, (1, 0.79, 0.64)),
]:
    area = bpy.data.lights.new("Box", "AREA")
    area.shape = "RECTANGLE"
    area.energy = power
    area.size = width
    area.size_y = height
    area.color = color
    obj = bpy.data.objects.new("Box", area)
    scene.collection.objects.link(obj)
    obj.location = pos
    obj.rotation_euler = (
        (Vector((10, 0, 96)) - Vector(pos)).to_track_quat("-Z", "Y").to_euler()
    )
if "detail" in args:
    shoot(
        "relic", (-6, 38, 143), (100, -13, 8), 48, (493, 616) if quick else (932, 1165)
    )
if "side" in args:
    shoot("side", (20, 0, 82), (-20, 100, 12), 192, (772, 925))
    shoot("back", (7, 0, 82), (-100, 9, 9), 191, (772, 925))
if "body" in args or "detail" in args:
    shoot(
        "head", (31, 0, 115), (100, -22, 14), 67, (876, 655) if quick else (1550, 1160)
    )
shoot("front", (7, 11, 82), (100, -23, 10), 187, (761, 951) if quick else (1304, 1630))
