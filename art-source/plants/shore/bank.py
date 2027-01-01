stump = scan("tree_stump_01", 1, 8700)[0]
root = scan("single_root", 1, 3250)[0]
clump = scan("root_cluster_01", 1, 12300)[0]
rock = scan("rock_moss_set_01", 4, 1450)
fern = scan("fern_02", 3, 3000)
flecks = scan("moss_01", 3, 300)
debris = scan("bark_debris_01", 3, 520)
pads = lily()
place(clump, (-253, 136, 9), 0.53, (0.68, 0.64, 0.48))
place(clump, (214, 295, 4), -2.1, (0.77, 0.7, 0.54))
place(stump, (-157, -185, 15), 1.2, 0.83)
place(stump, (164, -68, 17), -1.6, 0.59)
for x, y, a in [
    (-239, 109, 1.13),
    (-228, 157, 2.1),
    (-180, -150, 1.1),
    (-179, -185, 0.68),
    (179, 222, -0.98),
    (192, 252, -1.62),
    (188, -76, -0.85),
]:
    place(root, (x, y, ground(x, y) - 1), a, (1.12, 1.06, 1.27), (0.32, 0.09))
for i in range(150):
    x, y = R(-490, 490), R(-490, 490)
    h = ground(x, y)
    if h < -13:
        continue
    k = R(0.02, 0.15) if i % 7 else R(0.18, 0.37)
    place(
        rng.choice(rock),
        (x, y, h - 4 * k),
        R(0, tau),
        (k, k * R(0.6, 1.1), k * R(0.84, 1.71)),
        (R(-0.26, 0.26), R(-0.18, 0.18)),
    )
for i in range(106):
    x, y = R(-475, 475), R(-475, 475)
    if ground(x, y) < 4:
        continue
    for j in range(rng.randint(1, 4)):
        a, b = x + R(-31, 31), y + R(-31, 31)
        if ground(a, b) > 2:
            place(rng.choice(fern), (a, b, ground(a, b) - 2), R(0, tau), R(0.25, 1.08))
for i in range(320):
    x, y = R(-487, 487), R(-487, 487)
    h = ground(x, y)
    if h > 0:
        place(
            rng.choice(debris),
            (x, y, h - 0.52),
            R(0, tau),
            R(0.12, 0.76),
            (R(-0.16, 0.16), R(-0.14, 0.14)),
        )
    elif -15 < h < -4:
        for j in range(5):
            a, b = x + R(-31, 31), y + R(-31, 31)
            if ground(a, b) < -3:
                place(pads, (a, b, 0), R(0, tau), R(0.27, 1.08))
for i in range(94):
    x, y = R(-470, 470), R(-470, 470)
    if ground(x, y) < 5:
        continue
    for j in range(18):
        a, b = x + R(-15, 15), y + R(-15, 15)
        place(rng.choice(flecks), (a, b, ground(a, b) - 0.4), R(0, tau), R(1.1, 3.8))
# Fractured collars along the exposed roots, and vegetation on the splash line.
for i in range(56):
    y = R(-431, 470)
    x = 44 * sin(y / 103) + 0.09 * y + rng.choice([-1, 1]) * R(89, 142)
    z = ground(x, y)
    if -7 < z < 26:
        place(rng.choice(rock), (x, y, z - 2), R(0, tau), R(0.027, 0.124))
        for j in range(3):
            place(
                rng.choice(fern),
                (x + R(-6, 6), y + R(-6, 6), z - 3),
                R(0, tau),
                R(0.15, 0.55),
            )
        for j in range(3):
            a, b = x + R(-33, 33), y + R(-33, 33)
            if ground(a, b) < -4:
                place(pads, (a, b, 0), R(0, tau), R(0.39, 1.17))
# Curving root grafts and rolled scales follow the actual split trunk surfaces.
from mathutils import bvhtree

sc.view_layers[0].update()
for tree in [o for o in sc.objects if o.data in (gold, hollow)]:
    data = tree.data
    matrix = tree.matrix_world
    surface = bvhtree.BVHTree.FromPolygons(
        [matrix @ v.co for v in data.vertices],
        [p.vertices[:] for p in data.polygons if p.material_index == 0],
    )
    for j in range(360):
        # Apply accents only where a ray actually hits wood.
        a = R(0, tau)
        d = V((cos(a), sin(a), 0))
        start = tree.location + V((R(-130, 130), R(-90, 90), R(45, 590))) + d * 375
        p, n, index, dist = surface.ray_cast(start, -d, 560)
        if p is None:
            continue
        if n.dot(d) < 0:
            n = -n
        part = rng.choice(debris)
        k = R(0.42, 1.22)
        o = place(part, p - n * 1.1, 0, (k, k * 1.48, k))
        o.rotation_euler = n.to_track_quat("Z", "Y").to_euler()
        if tree.data == hollow and j % 5 == 1 and 200 < p.z < 366:
            place(root, p - n * 5, a, (0.45, 0.44, 0.47), (1.4, R(-0.22, 0.22)))
        if n.z > -0.03 and j % 2:
            place(rng.choice(fern), p - n * 2, a, R(0.29, 0.74))


# Tufts of narrow, individually bent blades at the water's edge.
def tuft():
    verts = []
    uv = []
    faces = []
    for j in range(37):
        a = j * 2.4
        h = R(9, 43)
        w = R(0.18, 0.85)
        r = R(0.4, 9)
        for i in range(6):
            t = i / 5
            l = r * (1 + 1.6 * t * t) + h * t * 0.16
            for b in (-1, 1):
                u = b * w * (1 - 0.98 * t**2)
                verts.append(
                    (
                        l * cos(a) - u * sin(a),
                        l * sin(a) + u * cos(a),
                        h * (t - 0.32 * t**4),
                    )
                )
                uv.append((0.5 + 0.052 * b, t))
            k = len(verts) - 1
            if i:
                faces.append((k - 3, k - 2, k, k - 1))
    return mesh("Rushes", verts, faces, surfaces[3], uv)


rush = tuft()
for i in range(330):
    x, y = R(-466, 466), R(-476, 476)
    z = ground(x, y)
    if -5 < z < 28:
        place(rush, (x, y, z - 3), R(0, tau), R(0.46, 1.36))
# Moss follows exposed top faces of the actual stump, not the height of the soil.
for o in [o for o in sc.objects if o.data == stump]:
    mat = o.matrix_world
    for i in range(380):
        face = rng.choice(stump.polygons)
        if face.normal.z < 0.48:
            continue
        p = mat @ face.center
        if p.z > 9 and sin(p.x * 0.11) + cos(p.y * 0.35) > 0.14:
            for j in range(3):
                place(
                    rng.choice(flecks),
                    p + V((R(-0.66, 0.66), R(-0.66, 0.66), -0.36)),
                    R(0, tau),
                    R(0.8, 2),
                )
for i in range(95):
    x, y = R(-422, -102), R(-391, 180)
    z = ground(x, y)
    if z > 5:
        place(rush, (x, y, z - 1.6), R(0, tau), R(0.26, 0.65))
