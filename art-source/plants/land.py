"""Soft Landing. Thirty umbrellas and fifty sails along a winding channel."""

rng = Random(513)
for ob in scene.objects:
    if ob.type == "LIGHT":
        ob.hide_render = True
for model in models:
    model.hide_render = True
sun((0.62, 0.38, -0.4), 2.65, (1, 0.57, 0.45))
sun((0.29, -1, -0.28), 5, (1, 0.45, 0.145))
scene.world.color = (0.52, 0.34, 0.43)
scene.render.resolution_x = 1800
scene.render.resolution_y = 1000
scene.cycles.samples = 6
cam = camera((0, -2500, 1650), (0, 4200, 765), 1)
cam.data.type = "PERSP"
cam.data.lens = 27
backdrop(17300)
scene.objects["Plane"].location.z = -9
island = surface("Silt", (0.073, 0.045, 0.039), 0.66)


def shoal(x, y, r, z=0):
    bpy.ops.mesh.primitive_ico_sphere_add(
        subdivisions=2, radius=1, location=(x, y, z - r * 0.165)
    )
    ob = bpy.context.object
    ob.scale = (r, r * 0.83, r * 0.19)
    ob.data.materials.append(island)
    for f in ob.data.polygons:
        f.use_smooth = True


def place(i, x, y, z, yaw, scale, lod=0):
    obj = models[i]
    if lod:
        obj = scene.objects[obj.name[:-1] + str(lod)]
    instance = link("Grove_" + str(i), obj.data)
    instance.location = (x, y, z)
    instance.rotation_euler.z = yaw
    instance.scale = (scale,) * 3


trees = [(-1040, -390, 1, 0.12), (-1980, 1540, 0, 1.9), (1930, 1450, 1, 2.1)]
for j in range(27):
    y = 3050 + (j // 5) * 1750 + rng.uniform(-545, 545)
    x = (j % 5 - 2.25) * (y + 2500) * 0.245 + rng.uniform(-522, 522)
    trees.append((x, y, rng.randrange(3), rng.uniform(0, tau)))
for i, (x, y, v, yaw) in enumerate(trees):
    size = 1.12 if i == 0 else rng.uniform(0.53, 0.84)
    shoal(x, y, 680 * size)
    place(v, x, y, 0, yaw, size, 0 if i < 3 else 1 if y < 7000 else 2)
for i in range(50):
    if i < 5:
        x, y = (875 + i * 127, -780 + i * 195)
    else:
        px, py, _, _ = trees[rng.randrange(18)]
        x, y = px + rng.uniform(-655, 655), py + rng.uniform(-540, 540)
    shoal(x, y, 235)
    place(
        3 + (i + 1) % 3,
        x,
        y,
        0,
        rng.uniform(0, tau),
        rng.uniform(0.83, 1.19),
        0 if i < 5 else 1 if y < 5000 else 2,
    )
for i in range(215):
    x, y, v, _ = trees[rng.randrange(11)]
    x += rng.uniform(-522, 522)
    y += rng.uniform(-360, 360)
    idx = rng.choice(
        [j for j, s in enumerate(specs) if s["number"] in (15, 17, 19, 23, 25)]
    )
    place(idx, x, y, 4, rng.uniform(0, tau), rng.uniform(0.86, 1.79))
shoal(-359, -780, 670)
human(V((-366, -790, 13)))
# Distance haze separates the far bank from the foreground.
bpy.ops.mesh.primitive_cube_add(size=2, location=(0, 5600, 1600))
volume = bpy.context.object
volume.scale = (15500, 7800, 2300)
haze = surface("Mist", (0.35, 0.25, 0.36))
node = haze.node_tree.nodes.new("ShaderNodeVolumeScatter")
node.inputs["Density"].default_value = 0.000063
node.inputs["Color"].default_value = (0.85, 0.54, 0.66, 1)
output = haze.node_tree.nodes["Material Output"]
haze.node_tree.links.remove(output.inputs[0].links[0])
haze.node_tree.links.new(node.outputs[0], output.inputs["Volume"])
volume.data.materials.append(haze)
scene.render.filepath = str(docs / "bilder/Sumpf.png")
bpy.ops.render.render(write_still=True)
