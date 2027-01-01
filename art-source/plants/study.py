"""Close views and eye-height views, using the same evening and geometry."""


def soil():
    m = surface("Silt", (0.11, 0.06, 0.044))
    tree = m.node_tree
    add = tree.nodes.new
    link = tree.links.new
    image = add("ShaderNodeTexImage")
    image.image = bpy.data.images.load(str(src / "photos/forest_floor_diff_1k.png"))
    scale = add("ShaderNodeVectorMath")
    scale.operation = "SCALE"
    scale.inputs["Scale"].default_value = 2.8
    link(add("ShaderNodeTexCoord").outputs["UV"], scale.inputs[0])
    link(scale.outputs[0], image.inputs[0])
    mix = add("ShaderNodeMixRGB")
    mix.blend_type = "MULTIPLY"
    mix.inputs[0].default_value = 1
    mix.inputs[2].default_value = (0.27, 0.23, 0.245, 1)
    link(image.outputs[0], mix.inputs[1])
    bs = tree.nodes["Principled BSDF"]
    link(mix.outputs[0], bs.inputs[0])
    bump = add("ShaderNodeBump")
    bump.inputs["Distance"].default_value = 2.8
    bump.inputs["Strength"].default_value = 0.56
    link(image.outputs[0], bump.inputs["Height"])
    link(bump.outputs[0], bs.inputs["Normal"])
    return m


for obj in scene.objects:
    if obj.type == "LIGHT":
        obj.hide_render = True
for model in models:
    model.hide_render = True
sun((0.57, 0.79, -0.67), 3.4, (1, 0.72, 0.56))
sun((0.36, -0.94, -0.295), 7.3, (1, 0.47, 0.14))
sun((-0.68, 0.77, 0.15), 1.95, (0.71, 0.78, 1))
scene.world.color = (0.47, 0.38, 0.49)
scene.render.resolution_x = 1200
scene.render.resolution_y = 828
scene.cycles.samples = 6
backdrop(10900)
scene.objects["Plane"].location.z = -6
cam = camera((0, -2600, 163), (0, 0, 800), 1000)
cam.data.type = "PERSP"
cam.data.dof.use_dof = True
ground = soil()
rng = Random(76)
byid = {s["id"]: ob for ob, s in zip(models, specs)}


def instance(name, x, y, z, scale, angle):
    obj = link("Groep", byid[name].data)
    obj.location = (x, y, z)
    obj.scale = (scale,) * 3
    obj.rotation_euler.z = angle
    return obj


def bank(x, y, w):
    bpy.ops.mesh.primitive_ico_sphere_add(
        subdivisions=3, radius=1, location=(x, y, -w * 0.132)
    )
    stone = bpy.context.object
    stone.scale = (w, 0.83 * w, 0.15 * w)
    stone.data.materials.append(ground)
    for f in stone.data.polygons:
        f.use_smooth = True


bank(0, 0, 536)
for i in range(7):
    a = tau * i / 7
    x, y = 384 * cos(a), 298 * sin(a)
    bank(x, y, 167)
    for j in range(12):
        instance(
            rng.choice(("Rosette", "Schieferbruch", "Funkenmoos", "Schuppenbusch")),
            x + rng.uniform(-119, 119),
            y + rng.uniform(-95, 95),
            0,
            rng.uniform(0.22, 0.71) * (0.36 if y < 0 else 1),
            rng.random() * tau,
        )
for i in range(24):
    x = rng.choice((-1, 1)) * rng.uniform(1200, 4200)
    y = rng.uniform(1140, 3630)
    bank(x, y, 535)
    instance(
        rng.choice(("Schirmbaum_1200", "Segelstaude_540", "Stelzknolle")),
        x,
        y,
        0,
        rng.uniform(0.57, 0.98),
        rng.random() * tau,
    )


def photo(title, pos, target, lens, aperture):
    cam.location = pos
    direction = V(target) - V(pos)
    cam.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
    cam.data.lens = lens
    cam.data.dof.aperture_fstop = aperture
    cam.data.dof.focus_distance = direction.length
    scene.render.filepath = str(docs / "bilder" / (title + ".png"))
    bpy.ops.render.render(write_still=True)


for number, name, eye, target, close, detail, zoom in [
    (
        "01",
        "Schirmbaum_1800",
        (160, -2970, 163),
        (120, 0, 868),
        (322, -1040, 1085),
        (258, -243, 1455),
        38,
    ),
    (
        "05",
        "Schleierbaum",
        (-355, -2880, 163),
        (-428, 0, 720),
        (655, -971, 623),
        (67, 32, 782),
        38,
    ),
    (
        "11",
        "Segelstaude_540",
        (-116, -880, 163),
        (0, 0, 252),
        (126, -433, 315),
        (64, 0, 392),
        42,
    ),
]:
    if any(n in sys.argv for n in ("01", "05", "11")) and number not in sys.argv:
        continue
    ob = byid[name]
    ob.hide_render = False
    anchor = ob.parent or ob
    anchor.location = (0, 0, 0)
    photo(number + "-Nah", close, detail, zoom, 1.25)
    if number == "01":
        photo("01-Rinde", (276, -398, 578), (44, 0, 657), 54, 1.8)
    old = set(scene.objects)
    if number == "11":
        anchor.rotation_euler.z = 0.46
    human(V((-506 if number == "01" else 531 if number == "05" else -215, -144, 4)))
    photo(number + "-Spiel", eye, target, 32, 5.6)
    for obj in set(scene.objects) - old:
        obj.hide_render = True
    ob.hide_render = True
