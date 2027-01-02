"""Overhead and eye-level base color and packed inputs for the Boden.hlsl comparison."""

from pathlib import Path

exec((Path(__file__).parent / "geometry.py").read_text())
sys.path.insert(0, str(cache / "art-source/world"))
import terrain

bpy.ops.wm.open_mainfile(filepath=str(src / "shore/Ufer.blend"), load_ui=False)
sc = bpy.context.scene
for ob in sc.objects:
    ob.hide_render = True
exec((src / "shore/surfaces.py").read_text())
images.update({im.name: im for im in bpy.data.images})
exec((src / "hain/silt.py").read_text())
mat = silt(True)
color = bs.inputs[0].links[0].from_socket
nt.links.new(
    node("Emission", color, 1).outputs[0], nt.nodes["Material Output"].inputs[0]
)
pts = [(x, y) for y in range(-140, -91, 2) for x in range(-62, -13, 2)]
faces = []
for j in range(24):
    for i in range(24):
        a = j * 25 + i
        faces.extend([(a, a + 1, a + 25), (a + 1, a + 26, a + 25)])
mesh = bpy.data.meshes.new("Boden")
mesh.from_pydata(
    [(x * 100, y * 100, terrain.height(x, y) * 100) for x, y in pts], [], faces
)
mesh.materials.append(mat)
for key in terrain.MASKS:
    mesh.attributes.new(key, "FLOAT", "POINT").data.foreach_set(
        "value", np.array([terrain.sample(x, y)[1][key] for x, y in pts], "f")
    )
sc.collection.objects.link(bpy.data.objects.new("Boden", mesh))
cam = sc.camera
cam.location = (-3700, -11700, 5000)
cam.rotation_euler = (0, 0, 0)
cam.data.type = "ORTHO"
cam.data.ortho_scale = 4000
cam.data.clip_end = 16000
sc.render.resolution_x, sc.render.resolution_y = 1024, 1024
sc.render.resolution_percentage = 100
sc.cycles.samples = 4
sc.view_settings.view_transform = "Standard"
sc.view_settings.look = "None"
sc.view_settings.exposure = 0
sc.view_settings.gamma = 1
sc.render.use_compositing = False
for key in ("forest_floor_diff.jpg", "moss_diff.jpg"):
    (cache / key).write_bytes(images[key].packed_file.data)
sc.render.image_settings.file_format = "PNG"
sc.render.filepath = str(cache / "ground.png")
bpy.ops.render.render(write_still=True)

cam.data.type = "PERSP"
cam.data.sensor_fit = "HORIZONTAL"
cam.data.sensor_width = 36
cam.data.lens = 27
cam.location = (-3800, -12200, terrain.height(-38, -122) * 100 + 160)
cam.rotation_euler = (np.deg2rad(64), 0, 0)
sc.render.resolution_y = 640
sc.render.filepath = str(cache / "ground-eye.png")
bpy.ops.render.render(write_still=True)
