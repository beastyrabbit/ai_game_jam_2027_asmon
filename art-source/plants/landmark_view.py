scene.render.resolution_y = 820
scene.world.color = (0.72, 0.47, 0.42)
scene.world.node_tree.nodes["Background"].inputs[0].default_value = (
    0.94,
    0.56,
    0.41,
    1,
)
bpy.ops.mesh.primitive_plane_add(size=160000)
ground = bpy.context.object
mud = bpy.data.materials.new("Mud")
mud.diffuse_color = (0.089, 0.051, 0.035, 1)
mud.use_nodes = True
mud.node_tree.nodes["Principled BSDF"].inputs[0].default_value = (0.048, 0.025, 0.02, 1)
ground.data.materials.append(mud)
person(V((1530, -135, 0)), 180)
for ob in scene.objects:
    if ob.name.startswith("SM_Totholz_LOD"):
        ob.hide_render = not ob.name.endswith("3")
cam = camera((8500, -43884, 3765), (1400, 0, 5000), 1)
cam.data.type = "PERSP"
cam.data.lens = 72
shot("Baum-Fern")
for ob in scene.objects:
    if ob.name.startswith("SM_Totholz_LOD"):
        ob.hide_render = not ob.name.endswith("0")
camera((-3500, -28300, 6580), (1500, 0, 5150), 20500)
shot("Baum")
sun((0.32, 0.81, -0.24), 3.7, (0.63, 0.71, 0.88))
cam = camera((1740, -1110, 170), (1750, 0, 358), 1)
cam.data.type = "PERSP"
cam.data.lens = 21
shot("Baum-Tunnel")
