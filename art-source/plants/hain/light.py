sc.view_settings.exposure = 0
sc.cycles.use_denoising = True
if "trail" in sys.argv and not draft:
    sc.cycles.samples = 10
if roof and not draft:
    sc.cycles.samples = 32
world = sc.world.node_tree
bg = world.nodes.new("ShaderNodeBackground")
bg.inputs[0].default_value = (0.50, 0.46, 0.54, 1)

world.links.new(
    bg.outputs[0], next(n for n in world.nodes if n.type == "OUTPUT_WORLD").inputs[0]
)


camera_turn = radians(36) if "field" in sys.argv and not roof else 0
if "trail" in sys.argv:
    camera_turn = atan2(target.x - eye.x, eye.y - target.y)


def sun(az, el, rgb, power):
    a, e = radians(az), radians(el)
    d = V((sin(a) * cos(e), cos(a) * cos(e), sin(e)))
    light = bpy.data.lights.new("Sun " + str(az), "SUN")
    light.energy = power
    light.angle = 0.085
    light.color = rgb
    ob = bpy.data.objects.new(light.name, light)
    sc.collection.objects.link(ob)
    ob.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()
    d = Matrix.Rotation(-camera_turn, 3, "Z") @ d
    return (-d.x / -d.y, d.z / -d.y)


a = sun(156, 4, (1, 0.56, 0.19), 10)
b = sun(163, 7, (1, 0.18, 0.26), 1.25)


def surface_mesh(name, vs, fs, m):
    data = bpy.data.meshes.new(name)
    data.from_pydata(vs, [], fs)
    data.materials.append(m)
    data.polygons.foreach_set("use_smooth", np.ones(len(fs), bool))
    return data


quad = [(0, 1, 2, 3)]
if not over:
    exec((src / "sunset.py").read_text())
    mat = shader("Evening")
    texsky = node("TexImage")
    ceiling = 0.71 if camera_turn else 0.54
    texsky.image = sunset(draft, ceiling, a, b, 1.42)
    split = node("SeparateXYZ", node("TexCoord").outputs["Generated"])
    setin(
        texsky, 0, node("CombineXYZ", split.outputs[0], split.outputs[2], 0).outputs[0]
    )
    nt.links.new(
        node("Emission", texsky.outputs[0], 1.13).outputs[0],
        nt.nodes["Material Output"].inputs[0],
    )
    plate = place(
        surface_mesh(
            "Sky",
            [
                (x * 10000, -10000, z * 10000)
                for x, z in [(1, -0.28), (-1, -0.28), (-1, ceiling), (1, ceiling)]
            ],
            quad,
            mat,
        ),
        eye,
    )
    plate.visible_shadow = plate.visible_diffuse = False
    plate.scale.x = -1.42
    plate.rotation_euler.z = camera_turn
    plate.scale *= 17 if "field" in sys.argv else 0.7
    # Flip texture coordinates with the plane, keep the sun in the east.
exec((src / "hain/silt.py").read_text())
