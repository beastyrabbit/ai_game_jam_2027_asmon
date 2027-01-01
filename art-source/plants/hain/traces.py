"""Small depressions and intermittent standing water on the test path."""

rr = Random(891)


def oval(x, y, z, a, b, angle, mat):
    vs = [(0, 0, 0)]
    fs = []
    for i in range(32):
        t = i * pi / 16
        k = 1 + 0.09 * sin(t * 5) + 0.07 * cos(t * 9)
        vs.append((a * cos(t) * k, b * sin(t) * k, 0))
        fs.append((0, i + 1, (i + 1) % 32 + 1))
    ob = place(surface_mesh("Trace", vs, fs, mat), (x * 100, y * 100, z * 100))
    ob.rotation_euler.z = angle


mud = shader("Tread", (0.038, 0.022, 0.011), 0.82)
for i in range(49):
    y = 16 - i * 0.68
    x = path(y) + 0.43 * sin(y * 0.38) + 0.126 * (-1) ** i
    for d, b in [(-0.07, 6), (0.07, 4)]:
        oval(x, y + d, height(x, y + d) + 0.003, 4.7, b, 0.24, mud)
for i in range(24):
    y = rr.uniform(-19, 19)
    x = path(y) + rr.uniform(-0.85, 0.85)
    if height(x, y) < 0.153 and y < 12:
        oval(x, y, 0.155, rr.uniform(19, 43), rr.uniform(22, 52), i, water)
for i in range(285):
    y = rr.uniform(-19, 19)
    x = path(y) + rr.choice([-1, 1]) * rr.uniform(0.87, 1.47)
    ob = place(
        bpy.data.meshes["rock_moss_set_012"], (x * 100, y * 100, height(x, y) * 100)
    )
    ob.name = "Gravel"
    ob.scale = (rr.uniform(0.013, 0.052),) * 3
    ob.rotation_euler.z = i
