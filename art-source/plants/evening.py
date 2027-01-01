"""Warm sunset study. All scene geometry, lighting and props are procedural."""


def surface(name, rgb, rough=0.65, light=0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    shader = m.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = (*rgb, 1)
    shader.inputs["Roughness"].default_value = rough
    shader.inputs["Emission Color"].default_value = (*rgb, 1)
    shader.inputs["Emission Strength"].default_value = light
    return m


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


def backdrop(width):
    wall = bpy.data.meshes.new("Dusk")
    wall.from_pydata(
        [
            V((x, 1.1, z)) * width
            for x, z in [(-2, -0.25), (2, -0.25), (2, 1.35), (-2, 1.35)]
        ],
        [],
        [(0, 1, 2, 3)],
    )
    sky = link("Sunset", wall)
    sky.visible_shadow = False
    m = surface("Dusk", (0.35, 0.07, 0.07))
    nodes = m.node_tree.nodes
    wire = m.node_tree.links.new
    coord = nodes.new("ShaderNodeTexCoord")
    xyz = nodes.new("ShaderNodeSeparateXYZ")
    wire(coord.outputs["Generated"], xyz.inputs[0])
    noise = nodes.new("ShaderNodeTexNoise")
    mapping = nodes.new("ShaderNodeVectorMath")
    mapping.operation = "MULTIPLY"
    mapping.inputs[1].default_value = (0.85, 1, 4.7)
    wire(coord.outputs["Generated"], mapping.inputs[0])
    wire(mapping.outputs[0], noise.inputs[0])
    noise.inputs["Scale"].default_value = 9
    noise.inputs["Detail"].default_value = 6
    cloud = nodes.new("ShaderNodeMath")
    cloud.operation = "MULTIPLY_ADD"
    wire(noise.outputs[0], cloud.inputs[0])
    cloud.inputs[1].default_value = 0.21
    wire(xyz.outputs[2], cloud.inputs[2])
    grad = nodes.new("ShaderNodeValToRGB")
    ramp = grad.color_ramp
    ramp.elements.remove(ramp.elements[1])
    ramp.elements[0].color = (0.42, 0.09, 0.16, 1)
    for v, c in [
        (0.29, (1, 0.25, 0.09)),
        (0.347, (1.6, 0.64, 0.18)),
        (0.389, (1, 0.26, 0.105)),
        (0.455, (0.44, 0.085, 0.12)),
        (0.534, (0.14, 0.033, 0.078)),
        (0.66, (0.032, 0.019, 0.058)),
    ]:
        ramp.elements.new(v).color = (*c, 1)
    wire(cloud.outputs[0], grad.inputs[0])
    emission = nodes.new("ShaderNodeEmission")
    wire(grad.outputs[0], emission.inputs[0])
    wire(emission.outputs[0], nodes.get("Material Output").inputs[0])
    wall.materials.append(m)
    bpy.ops.mesh.primitive_uv_sphere_add(
        segments=48,
        ring_count=24,
        radius=width * 0.046,
        location=(-0.332 * width, 0.92 * width, 0.171 * width),
    )
    disk = bpy.context.object
    disk.visible_shadow = False
    disk.data.materials.append(surface("Ember", (1, 0.47, 0.09), light=5))
    rng = Random(81)
    for i in range(5):
        row = bpy.data.meshes.new("Bank")
        verts = []
        for j in range(145):
            x = j / 144
            z = (
                0.124
                - 0.022 * i
                + 0.02 * sin(x * 15 + i)
                + 0.009 * sin(x * 39 + i * 14)
                + rng.uniform(-0.004, 0.003)
            )
            verts.extend(
                [V((x * 1.3 - 0.65, 0.87 - i * 0.13, b)) * width for b in (-0.03, z)]
            )
        row.from_pydata(
            verts, [], [(k, k + 2, k + 3, k + 1) for k in range(0, len(verts) - 2, 2)]
        )
        ob = link("Ridge", row)
        ob.visible_shadow = False
        row.materials.append(surface("Bank", (0.12, 0.046, 0.09), light=1.5 - i * 0.32))
    bpy.ops.mesh.primitive_plane_add(size=width * 3, location=(0, 0, -width * 0.004))
    water = bpy.context.object
    wet = surface("Water", (0.042, 0.019, 0.033), 0.29)
    nodes = wet.node_tree.nodes
    wire = wet.node_tree.links.new
    coord = nodes.new("ShaderNodeTexCoord")
    noise = nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 180
    mapping = nodes.new("ShaderNodeVectorMath")
    mapping.operation = "MULTIPLY"
    mapping.inputs[1].default_value = (0.6, 4, 1)
    wire(coord.outputs["Generated"], mapping.inputs[0])
    wire(mapping.outputs[0], noise.inputs[0])
    bump = nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.37
    bump.inputs["Distance"].default_value = 0.0008 * width
    wire(noise.outputs[0], bump.inputs["Height"])
    wire(bump.outputs[0], nodes["Principled BSDF"].inputs["Normal"])
    water.data.materials.append(wet)


def human(p):
    suit = surface("Explorer", (0.096, 0.048, 0.036))
    visor = surface("Glass", (0.92, 0.33, 0.06), light=0.5)

    def ball(x, y, z, a, b, c, material=suit):
        bpy.ops.mesh.primitive_uv_sphere_add(
            segments=14, ring_count=8, radius=1, location=p + V((x, y, z))
        )
        ob = bpy.context.object
        ob.scale = (a, b, c)
        ob.data.materials.append(material)
        for f in ob.data.polygons:
            f.use_smooth = True

    ball(0, 0, 165, 14, 13, 15)
    ball(1, -10, 167, 11, 5, 6, visor)
    ball(0, 0, 123, 24, 16, 34)
    ball(0, 13, 125, 23, 13, 30)
    ball(0, 0, 92, 20, 14, 17)
    for sign in (-1, 1):
        ball(13 * sign, 0, 68, 10, 12, 28)
        ball(16 * sign, 1, 28, 8, 9, 25)
        ball(16 * sign, -4, 6, 10, 16, 6)
        ball(24 * sign, 0, 140, 11, 13, 12)
        ball(27 * sign, 0, 125, 8, 9, 19)
        ball(31 * sign, -3, 100, 7, 8, 15)
        ball(32 * sign, -6, 86, 6, 7, 9)


def family(indices, positions, width, title, figure):
    for ob in scene.objects:
        if ob.type == "LIGHT":
            ob.hide_render = True
    for ob in models:
        ob.hide_render = True
    for i, x in zip(indices, positions):
        ob = models[i]
        ob.hide_render = False
        (ob.parent or ob).location = (x, 0, 0)
        if i in (3, 4, 5):
            (ob.parent or ob).rotation_euler.z = (0.02, 0.35, 0.48)[i - 3]
    human(V((figure, -width * 0.042, -width * 0.004)))
    sun((0.51, 0.64, -0.42), 2.6, (1, 0.59, 0.38))
    sun((0.45, -0.91, -0.22), 8.7, (1, 0.44, 0.115))
    scene.world.color = (0.31, 0.2, 0.29)
    scene.render.resolution_x = 1800
    scene.render.resolution_y = 990
    scene.cycles.samples = 6
    camera((0, -width * 1.5, width * 0.339), (0, 0, width * 0.217), width)
    backdrop(width)
    scene.render.filepath = str(docs / "bilder" / (title + ".png"))
    bpy.ops.render.render(write_still=True)


def singles():
    width = 1000
    for ob in scene.objects:
        if ob.type == "LIGHT":
            ob.hide_render = True
    for ob in models:
        ob.hide_render = True
    sun((0.51, 0.64, -0.42), 3.7, (1, 0.68, 0.49))
    sun((0.45, -0.91, -0.22), 8.7, (1, 0.44, 0.115))
    sun((-0.41, 0.65, -0.75), 1.65, (0.78, 0.82, 1.0))
    scene.world.color = (0.58, 0.49, 0.53)
    scene.render.resolution_x = 850
    scene.render.resolution_y = 550
    scene.cycles.samples = 4
    camera((0, -width * 1.5, width * 0.382), (0, 0, width * 0.259), width)
    backdrop(width)
    old = set(scene.objects)
    human(V())
    figure = link("Height", None)
    for ob in set(scene.objects) - old - {figure}:
        ob.parent = figure
    for ob, spec in zip(models, specs):
        number = spec["number"]
        if (
            number in (1, 5, 11)
            or not spec["sheet"]
            or (
                "group" in sys.argv
                and number not in map(int, sys.argv[sys.argv.index("group") + 1 :])
            )
            or ("ground" in sys.argv and number not in (2, 8, 9, 19, 21, 23, 25))
        ):
            continue
        ob.hide_render = False
        xs = [v.co.x for v in ob.data.vertices]
        zs = [v.co.z - v.co.y * 0.082 for v in ob.data.vertices]
        scale = min(510 / max(180, max(zs)), 630 / (max(xs) - min(xs)))
        ob.scale = (scale,) * 3
        ob.location = (75 - scale * (max(xs) + min(xs)) * 0.5, 0, 0)
        figure.scale = (scale,) * 3
        figure.location = (-356, -45, -4)
        scene.render.filepath = str(
            docs / "bilder" / ("%02d-" % number + spec["family"] + ".png")
        )
        bpy.ops.render.render(write_still=True)
        ob.hide_render = True


if "detail" in sys.argv:
    for ob in scene.objects:
        if ob.type == "LIGHT" or ob in models:
            ob.hide_render = True
    sun((0.6, 0.5, -0.65), 3.7, (1, 0.68, 0.49))
    sun((0.22, -0.92, -0.27), 8.7, (1, 0.48, 0.145))
    scene.world.color = (0.52, 0.47, 0.63)
    scene.render.resolution_x = 960
    scene.render.resolution_y = 596
    scene.cycles.samples = 6
    bpy.ops.mesh.primitive_plane_add(size=900, location=(0, 0, -1))
    plane = bpy.context.object
    ground = soil()
    ground.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.9
    plane.data.materials.append(ground)
    for spec, ob in zip(specs, models):
        if spec["number"] not in (19, 20, 21, 22, 23, 24, 25):
            continue
        ob.hide_render = False
        xs = [v.co.x for v in ob.data.vertices]
        ys = [v.co.y for v in ob.data.vertices]
        height = max(v.co.z for v in ob.data.vertices)
        ob.location = (-(min(xs) + max(xs)) * 0.5, -(min(ys) + max(ys)) * 0.5, 0)
        width = max(max(xs) - min(xs), max(ys) - min(ys), height * 1.7)
        plane.location.z = -width * 0.25 if spec["number"] == 22 else -1
        camera(
            (width * 0.35, -width * 1.65, width * 0.32)
            if spec["number"] == 24
            else (width * 0.31, -width * 1.65, width * 0.96),
            (0, 0, height * 0.4),
            width * 1.38,
        )
        scene.render.filepath = str(
            docs / "bilder" / ("%02d-Detail.png" % spec["number"])
        )
        bpy.ops.render.render(write_still=True)
        ob.hide_render = True
elif "fall" in sys.argv:
    for ob in scene.objects:
        if ob.type == "LIGHT":
            ob.hide_render = True
    sun((0.6, 0.5, -0.65), 3.7, (1, 0.68, 0.49))
    sun((0.22, -0.92, -0.27), 8.7, (1, 0.48, 0.145))
    scene.world.color = (0.54, 0.48, 0.66)
    scene.render.resolution_x = 1650
    scene.render.resolution_y = 795
    scene.cycles.samples = 6

    bpy.ops.mesh.primitive_plane_add(size=14000, location=(0, 0, -1))
    plane = bpy.context.object
    bpy.ops.mesh.primitive_cylinder_add(
        vertices=48, radius=220, depth=440, location=(-1020, 12, 0)
    )
    cutter = bpy.context.object
    cutter.hide_render = True
    cut = plane.modifiers.new("Root cavity", "BOOLEAN")
    cut.operation = "DIFFERENCE"
    cut.object = cutter
    ground = soil()
    next(n for n in ground.node_tree.nodes if n.type == "VECT_MATH").inputs[
        "Scale"
    ].default_value = 54
    ground.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.9
    plane.data.materials.append(ground)
    human(V((-814, -336, 0)))
    for label, pos, target, width in [
        ("A1-Baumsturz", (-822, -3650, 1980), (68, 0, 85), 3150),
        ("A1-Bruch", (256, -850, 470), (0, 0, 126), 691),
        ("A1-Grube", (-1720, -697, 560), (-978, 0, 168), 1320),
    ]:
        camera(pos, target, width)
        scene.render.filepath = str(docs / "bilder" / (label + ".png"))
        bpy.ops.render.render(write_still=True)
elif "study" in sys.argv:
    exec((src / "study.py").read_text())
elif "land" in sys.argv:
    exec((src / "land.py").read_text())
elif "veil" in sys.argv or "forest" in sys.argv:
    number = 5 if "veil" in sys.argv else int(sys.argv[-1])
    ids = [i for i, spec in enumerate(specs) if spec["number"] == number]
    if number != 5:
        ids.sort(key=lambda i: specs[i]["height"])
    bounds = [[v.co.x for v in models[i].data.vertices] for i in ids]
    width = sum(max(xs) - min(xs) + 230 for xs in bounds) + 400
    total = width
    width = max(width, max(specs[i]["height"] for i in ids) * 224)
    cursor = -total / 2 + 285
    positions = []
    for xs in bounds:
        positions.append(cursor - min(xs))
        cursor += max(xs) - min(xs) + 230
    family(
        ids,
        positions,
        width,
        f"{number:02d}-" + specs[ids[0]]["family"],
        positions[0] + max(bounds[0]) + 160,
    )
elif "tree" in sys.argv:
    family([0, 1, 2], [-2080, -707, 1150], 6350, "01-Schirmbaum", -1390)
elif "sail" in sys.argv:
    family([3, 4, 5], [-502, -30, 409], 1640, "11-Segelstaude", -245)
else:
    singles()
