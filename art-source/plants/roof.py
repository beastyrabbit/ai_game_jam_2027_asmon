"""Roof study. X points west on this south-facing set. Camera height +25.65."""

eye = V((250, -1990, 1213))
parapet()
for item in scene.objects:
    if item.name.startswith(("Parapet", "Lip")):
        item.location.y += 68
for ob in list(scene.objects):
    if ob.name.startswith(("Ridge", "Sunset")) or ob == disk or ob == moon:
        ob.location = eye + 4 * (ob.location - eye)
        ob.scale *= 4
        if ob.name.startswith("Ridge"):
            ob.location.z -= 3450
    if ob.name.startswith("MarshPlant"):
        x, y, z = ob.location - eye
        if abs(ob.location.x + 825) < 1 and abs(ob.location.y + 372) < 1:
            ob.location.x -= 228
        if abs(ob.location.x + 1560) < 1 and abs(ob.location.y + 1420) < 1:
            ob.scale.z *= 0.80
        if abs(ob.location.x + 1100) < 1 and abs(ob.location.y - 782) < 1:
            ob.scale.z *= 0.76
        if abs(ob.location.x + 744) < 1 and abs(ob.location.y + 32) < 1:
            ob.scale.z *= 0.76
        if abs(ob.location.x - 780) < 1 and abs(ob.location.y + 370) < 1:
            ob.scale *= 1.24
        if y > 3600:
            ob.scale.z *= 0.65
        if y > 1800 and -0.42 < x / y < -0.035:
            ob.scale.z *= 0.54
        if y > 2200 and x / y > 0.06:
            ob.scale.z *= 0.8
# This low sun otherwise produces a pale specular band on the dark canopy.
for light in scene.objects:
    if light.type == "LIGHT" and light.data.energy > 9:
        light.visible_glossy = False
disk.location = eye + V((-23900, 71400, 5500))
moon.location = eye + V((-16200, 71400, 9260))
with bpy.data.libraries.load(str(src / "Wahrzeichen.blend"), link=False) as (a, b):
    b.meshes = ["SM_Totholz_LOD1"]
tree = link("Old", b.meshes[0])
tree.location = eye + V((-8500, 43884, -3765))
# Lower the far bank towards the landmark.
bpy.ops.mesh.primitive_cone_add(
    vertices=64,
    radius1=30000,
    radius2=6000,
    depth=2150,
    location=tree.location - V((0, 0, 1075)),
)
bpy.context.object.data.materials.append(surface("Mud", (0.056, 0.026, 0.014)))
scene.objects["Plane"].scale = (0.51, 0.51, 1)
for i in range(430):
    y = rand(11000, 41700)
    x = rand(-y * 0.72, y * 0.72)
    name = rng.choice(forest) if i % 4 else 0
    item = place(name, x, y, rand(0.38, 0.68), 2)
    item.location.z = -0.077 * (y - 11000)
cam = camera(eye, eye + V((0, 10000, -960)), 1)
cam.data.type = "PERSP"
cam.data.lens = 25.5
cam.data.clip_end = 160000
if "dusk" in sys.argv:
    exec((src / "dusk.py").read_text())
scene.render.filepath = str(
    docs
    / "bilder"
    / ("Abendprobe.png" if "dusk" in sys.argv else "Wahrzeichen-Dach.png")
)
if "close" in sys.argv:
    exec((src / "close.py").read_text())
bpy.ops.render.render(write_still=True)
