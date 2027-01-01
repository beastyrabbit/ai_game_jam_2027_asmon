"""Compare the same camera and light with two sets of assets."""

old = "baseline" in sys.argv
if not old:
    with bpy.data.libraries.load(str(src / "Nahmodelle.blend"), link=False) as (a, b):
        b.meshes = [
            m for m in a.meshes if m.startswith("SM_Nah_") and m.endswith("LOD0")
        ]
    lookup = {m.name.replace("SM_Nah_", "SM_"): m for m in b.meshes}
    lookup["SM_Hohlstamm_1600_source"] = lookup["SM_Hohlstamm_1600_LOD0"]
    for ob in scene.objects:
        if ob.name.startswith("MarshPlant") and ob.data.name in lookup:
            ob.data = lookup[ob.data.name]
        if ob.name.startswith("Parapet"):
            ob.hide_render = True
    exec((src / "rail.py").read_text())
    plates = rail()
    for i in range(-4, 5):
        link("Bank", plates[int(i % 3 == 1)]).location = (240 + 86 * i, -1756, 1050)
    link("Lamp", plates[2]).location = (172, -1760, 1115)
    lamp = link("Glow", bpy.data.lights.new("Glow", "POINT"))
    lamp.location = (172, -1767, 1126)
    lamp.data.energy = 380000
    lamp.data.shadow_soft_size = 6
    lamp.data.color = (1, 0.32, 0.065)
if "wall" in sys.argv:
    bpy.ops.mesh.primitive_cube_add(size=2, location=(240, -1905, 1047))
    slab = bpy.context.object
    slab.scale = (405, 158, 3)
    slab.data.materials.append(bpy.data.materials["Oxide"])
if "canopy" in sys.argv:
    cam.location = (-610, -1610, 850)
    cam.rotation_euler = (
        (V((-965, -372, 1320)) - cam.location).to_track_quat("-Z", "Y").to_euler()
    )
    cam.data.lens = 37
elif "wall" in sys.argv:
    cam.location = (260, -1936, 1163)
    cam.rotation_euler = (
        (V((203, -1756, 1094)) - cam.location).to_track_quat("-Z", "Y").to_euler()
    )
    cam.data.lens = 41
scene.cycles.samples = 4 if draft else 9
if not draft:
    scene.render.resolution_x, scene.render.resolution_y = 1504, 846
title = next((x for x in ("canopy", "wall") if x in sys.argv), "south")
scene.render.filepath = str(
    docs / "bilder" / (title + ("-alt" if old else "-neu") + ".png")
)
