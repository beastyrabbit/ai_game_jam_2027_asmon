def camera(pos, target, width):
    cam = link("Camera", bpy.data.cameras.new("Camera"))
    cam.location = pos
    cam.rotation_euler = (V(target) - V(pos)).to_track_quat("-Z", "Y").to_euler()
    scene.camera = cam
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = width
    cam.data.clip_end = 100000
    return cam


def sun(direction, energy, color):
    light = link("Sun", bpy.data.lights.new("Sun", "SUN"))
    light.data.energy = energy
    light.data.color = color
    light.data.angle = 0.13
    light.rotation_euler = V(direction).to_track_quat("-Z", "Y").to_euler()


scene.render.engine = "CYCLES"
scene.cycles.samples = 6
scene.cycles.max_bounces = 3
scene.cycles.use_denoising = True
scene.render.resolution_x = 1500
scene.render.resolution_y = 800
scene.render.resolution_percentage = 100
scene.render.use_stamp = False
scene.world = bpy.data.worlds.new("Sky")
scene.world.color = (0.32, 0.33, 0.41)
scene.view_settings.view_transform = "AgX"
scene.view_settings.look = "AgX - Medium High Contrast"
sun((0.5, 0.4, -0.8), 2.65, (1, 0.78, 0.54))
sun((-0.3, -0.64, -0.42), 3.25, (1, 0.59, 0.22))


def person(p, h):
    # Reference figure, 1.80 m including head.
    ink = bpy.data.materials.get("Ink") or bpy.data.materials.new("Ink")
    ink.diffuse_color = (0.026, 0.018, 0.02, 1)

    def segment(a, b, r):
        a, b = p + V(a) * h, p + V(b) * h
        bpy.ops.mesh.primitive_cone_add(
            vertices=8,
            radius1=r * h,
            radius2=0.69 * r * h,
            depth=(b - a).length,
            location=(a + b) / 2,
        )
        ob = bpy.context.object
        ob.rotation_euler = (b - a).to_track_quat("Z", "Y").to_euler()
        ob.data.materials.append(ink)

    segment((0, 0, 0.81), (0, 0, 0.43), 0.126)
    segment((0, 0, 0.79), (0, 0, 1), 0.069)
    for k in (-1, 1):
        segment((k * 0.055, 0, 0.5), (k * 0.105, 0, 0), 0.052)
        segment((k * 0.112, 0, 0.79), (k * 0.17, 0, 0.432), 0.039)


def sheet():
    scene.render.film_transparent = True
    scene.render.resolution_x = 2200
    scene.render.resolution_y = 1900
    scene.cycles.samples = 4
    camera((0, -16000, 2200), (0, 0, 0), 11000)
    for ob, spec in zip(models, specs):
        if not spec["sheet"]:
            ob.hide_render = True
            continue
        i = spec["number"] - 1
        verts = [v.co for v in ob.data.vertices]
        xs = [v.x for v in verts]
        zs = [v.z - 0.1375 * v.y for v in verts]
        x = (i % 5 - 2) * 2200
        z = (2 - i // 5) * 1900 - 732
        scale = min(1440 / (max(zs) - min(zs)), 1480 / (max(xs) - min(xs)))
        anchor = ob.parent or ob
        anchor.location = (
            x + 132 - (max(xs) + min(xs)) * 0.5 * scale,
            0,
            z - min(zs) * scale,
        )
        anchor.scale = (scale,) * 3
        person(V((x - 817, -20, z)), min(1410, 180 * scale))
    scene.render.filepath = str(docs / "Arten.png")
    bpy.ops.render.render(write_still=True)


if "evening" in sys.argv or "land" in sys.argv:
    exec((src / "evening.py").read_text())
else:
    sheet()
