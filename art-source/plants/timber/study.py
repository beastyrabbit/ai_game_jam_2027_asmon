"""Render one representative trunk and root assembly per recipe from its real meshes."""

from math import radians
from mathutils import Euler

bpy.ops.wm.open_mainfile(filepath=str(src / "Baumgarten.blend"), load_ui=False)
scene = bpy.context.scene
mat = bpy.data.materials[f"Borke_{family:02d}"]
for ob in scene.objects:
    ob.hide_render = True
tree_name = next(iter(trees))
meshes = {}
for name, part in zip(records[tree_name]["meshes"], trees[tree_name]["parts"]):
    if not name.startswith("SM_Holz_"):
        continue
    level = records[tree_name]["lod"][name][0]
    if name not in meshes:
        ob = wood_shape(name[8:], level).mesh(name, 100)
        meshes[name] = ob.data
    else:
        ob = link(name, meshes[name])
    x, y, z = part["cm"]
    ob.location = x, -y, z
    ob.rotation_euler = Euler(
        tuple(map(radians, (part["roll"], -part["pitch"], -part["yaw"])))
    )
    ob.scale = part["scale"]
scene.objects[tree_name].location = (0, 0, 0)
for ob in scene.objects[tree_name].children:
    if ob.name.startswith(("SM_Dach_", "SM_P_Harz")):
        ob.hide_render = False
# The frame shows the portion above grade, including the cast shadows.
bpy.ops.mesh.primitive_plane_add(size=80000, location=(0, 0, -0.5))
soil = bpy.data.materials.new("Ground")
soil.diffuse_color = (0.105, 0.087, 0.06, 1)
bpy.context.object.data.materials.append(soil)
scene.view_layers[0].update()
camera = link("Study", bpy.data.cameras.new("Study"))
scene.camera = camera
camera.data.type = "ORTHO"
camera.data.clip_end = 64000
scene.render.resolution_x = 720
scene.render.resolution_y = 720
scene.render.resolution_percentage = 100
scene.cycles.samples = 6
scene.cycles.max_bounces = 4
scene.cycles.use_denoising = True
scene.view_settings.exposure = -3.2
scene.render.film_transparent = True
h = trees[tree_name]["height_cm"]
for view in ("Tree", "Root"):
    target = Z * h * 0.49
    width = h * (1.96 if family == 9 else 1.47)
    if view == "Root":
        target = Z * h * 0.18
        width = h * 0.61
        if family == 6:
            target = Z * h * 0.32
        if family == 9:
            arc = next(
                o
                for o in scene.objects
                if not o.hide_render and o.name.startswith("SM_Holz_Bogen")
            )
            target = arc.matrix_world @ V((52, 0, 12))
    axis = V((0.39, -1, 0.12)).normalized()
    camera.location = target + axis * 4900
    camera.rotation_euler = (-axis).to_track_quat("-Z", "Y").to_euler()
    camera.data.ortho_scale = width
    scene.render.filepath = str(Path(sys.argv[-2]).resolve() / f"{species}{view}.png")
    bpy.ops.render.render(write_still=True)
