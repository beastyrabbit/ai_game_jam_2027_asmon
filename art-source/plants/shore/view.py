# Repeated copies behind the 10 m boundary are scenery for the two cameras only.
rng = random.Random(243)
R = rng.uniform
for j in range(1, 5):
    for i in range(-j - 1, j + 2):
        place(floor, (1000 * i, 1000 * j, 0))
        place(water, (1000 * i, 1000 * j, 0))
        for t in range(3):
            place(
                gold if t % 3 != 0 else hollow,
                (i * 1000 + R(-410, 410), 1000 * j + R(-380, 380), -22),
                R(0, tau),
                R(0.16, 0.42),
            )
for i in [-1, 1]:
    place(floor, (i * 1000, 0, 0))
    place(water, (i * 1000, 0, 0))
    for j in range(2):
        place(gold, (i * R(640, 1230), R(-235, 477), 0), R(0, tau), R(0.27, 0.56))
for i in range(65):
    a, b = R(-2400, 2400), R(670, 3750)
    place(gold if i % 3 == 0 else hollow, (a, b, 0), R(0, tau), R(0.11, 0.29))
if "before" not in sys.argv:
    distant_parts = modules(3)
    groves = [bpy.data.collections.new("Krone" + str(i)) for i in range(3)]
    for i, group in enumerate(groves):
        canopy(distant_parts, i, collection=group)
for ob in list(sc.objects):
    if ob.data == hollow and ob != trunk:
        place(stilt, ob.location, ob.rotation_euler.z, ob.scale)
        if "before" not in sys.argv:
            instance = bpy.data.objects.new("Krone", None)
            sc.collection.objects.link(instance)
            instance.parent = ob
            instance.instance_type = "COLLECTION"
            instance.instance_collection = rng.choice(groves)
if "before" in sys.argv or "clay" in sys.argv:
    sc.render.resolution_x, sc.render.resolution_y = (800, 640)
    sc.cycles.samples = 10
if "clay" in sys.argv:
    exec((base / "clay.py").read_text())
if "crop" in sys.argv:
    sc.render.use_border = sc.render.use_crop_to_border = True
    sc.render.border_min_x, sc.render.border_max_x = 0.45, 0.90
    sc.render.border_min_y, sc.render.border_max_y = 0.11, 0.68
views = ("Ufer", "Wurzel")
if "macro" in sys.argv:
    sc.view_layers[0].update()
    mushrooms = [ob for ob in sc.objects if ob.data == cap]
    group = [ob for ob in mushrooms if ob.location.x < 0]
    if group:
        target = sum((ob.matrix_world.translation for ob in group), V()) / len(group)
        camera("Pilz", target + V((-133, -137, 72)), target + V((-11, -4, 4)), 49)
    camera("Rinde", (-30, -38, 129), (197, 252, 174), 43)
    views = ("Pilz", "Rinde") if group else ("Rinde",)
    sc.render.resolution_x, sc.render.resolution_y = (
        (760, 530) if "draft" in sys.argv else (1200, 840)
    )
if "distances" in sys.argv:
    sc.view_layers[0].update()
    for x in (-1000, 0, 1000):
        for y in (-1000, -2000):
            place(floor, (x, y, 0))
            place(water, (x, y, 0))
    target = trunk.matrix_world @ V((0, 0, 753))
    camera("Fern", target + V((0, -2000, 0)), target, 46)
    for name, height, distance, lens in [
        ("Mittel", 336, 300, 29),
        ("Nah", 430, 50, 40),
    ]:
        hit = wood_faces.ray_cast(
            V((145 if height > 400 else 30, -640, height)), V((0, 1, 0))
        )[0]
        assert hit is not None
        target = trunk.matrix_world @ hit
        camera(name, target + V((0, -distance, 0)), target, lens)
    views = ("Fern", "Mittel", "Nah")
    sc.render.resolution_x, sc.render.resolution_y = (
        (630, 510) if "draft" in sys.argv else (1100, 890)
    )
if "canopy" in sys.argv:
    sc.view_layers[0].update()
    target = trunk.matrix_world @ V((0, 0, 792))
    camera("Baum", target + V((0, -2000, 0)), target, 43)
    target = trunk.matrix_world @ V((532, -120, 1400))
    leaves = [ob for ob in trunk.children if ob.name.startswith("SM_Nah_Laub")]
    spray = min(leaves, key=lambda ob: (ob.matrix_world.translation - target).length)
    local = spray.matrix_world.inverted() @ target
    vertices = spray.data.vertices
    wind = spray.data.color_attributes["Wind"].data
    target = (
        spray.matrix_world
        @ min(
            (v for v in vertices if wind[v.index].color[1] > 0.5),
            key=lambda v: (v.co - local).length,
        ).co
    )
    camera("Laub", target + V((0, -292, -69)).normalized() * 300, target, 58)
    target = trunk.matrix_world @ V((162, 0, 1380))
    camera("Himmel", target + V((125, -124, -347)), target, 17)
    views = ("Baum", "Laub", "Himmel")
    sc.render.resolution_x, sc.render.resolution_y = (
        (660, 510) if "draft" in sys.argv else (1400, 1080)
    )
if "residents" in sys.argv:
    sc.view_layers[0].update()
    views = []
    sc.view_settings.exposure = -3.11
    for label, local, size, angle in [
        ("Sonnenkieme", (27, 0, 24), 1.68, (1, -0.38, 0.26)),
        ("Flutkelch", (31, 0, 10), 1.31, (1, -0.49, 0.53)),
        ("Sporenlicht", (30, 0, -8), 1.27, (1, -0.49, 0.05)),
        ("Sichelfarn", (32, 0, 17), 1.79, (1, -0.38, 0.58)),
        ("Trichterstern", (32, 0, 18), 1.69, (1, 0.48, 0.42)),
        ("Perlenbart", (40, 0, -42), 1.57, (1, -0.38, 0.03)),
    ]:
        ob = examples["SM_Auf_" + label]
        target = ob.matrix_world @ V(local)
        eye = ob.matrix_world @ V(angle) - ob.matrix_world.translation
        camera(label, target + eye.normalized() * 100 * size, target, 56)
        views.append(label)
    hit = wood_faces.ray_cast(V((270, -640, 506)), V((0, 1, 0)))[0]
    target = trunk.matrix_world @ hit
    camera("Borke", target + V((0, -50, 0)), target, 40)
    views.append("Borke")
    sc.render.resolution_x, sc.render.resolution_y = (
        (530, 430) if "draft" in sys.argv else (1120, 910)
    )
for view in views:
    if "only" in sys.argv and view not in sys.argv:
        continue
    sc.camera = sc.objects[view]
    label = "clay" if "clay" in sys.argv else "old" if "before" in sys.argv else "new"
    sc.render.filepath = str(cache / (view + label + ".png"))
    bpy.ops.render.render(write_still=True)
