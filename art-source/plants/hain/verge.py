"""Instanced tufts on soil beyond both shoulders. Dimensions in cm."""

from math import degrees, hypot


@lru_cache(None)
def tuft(seed, level):
    rng = Random(708 + seed)
    vs, fs, slots = [], [], []
    n = (155, 63, 18)[level]
    for j in range(n):
        a = rng.random() * 2 * pi
        d = V((cos(a), sin(a), 0))
        v = V((-d.y, d.x, 0))
        root = V((rng.uniform(-53, 53), rng.uniform(-54, 54), -7))
        h = rng.uniform(12, 33) * (1 if seed % 2 else 0.74)
        w = rng.uniform(0.51, 1.76) * (1, 1.71, 3.8)[level]
        k = len(vs)
        bend = d * rng.uniform(4, 16) + V((3, 1, h * 0.49))
        tip = root + bend * 1.94 + V((0, 0, rng.uniform(-7, 7)))
        slot = rng.randrange(2)
        if level == 2:
            vs.extend((root - v * w, root + v * w, tip))
            fs.append((k, k + 1, k + 2))
            slots.append(slot)
        else:
            mid = root + bend * 0.55 + V((0, 0, h * 0.36))
            vs.extend(
                (
                    root - v * w,
                    root + v * w,
                    mid + v * w * 0.69,
                    mid - v * w * 0.69,
                    tip,
                )
            )
            fs.extend(((k, k + 1, k + 2, k + 3), (k + 3, k + 2, k + 4)))
            slots.extend([0, slot])
    m = surface_mesh("Saum", vs, fs, skin("Schatten" if seed < 2 else "Moos"))
    m.materials.append(skin(("Feder", "Salbei", "Schilf", "Laub")[seed]))
    m.polygons.foreach_set("material_index", np.array(slots, "i"))
    return m


def banks():
    rng = Random(11994)
    for rid, (route, margin) in enumerate(read(dest / "Wege.json")):
        if not rid:
            continue
        length, frame = route_frame(route)
        for side in (-1, 1):
            for j in range(int(length * 1.72)):
                s = j / 1.72 + rng.uniform(-0.28, 0.28)
                if s < (0, 44, 69, 23, 20)[rid] or s > length - 3:
                    continue
                p, d = frame(s)
                reach = rng.uniform(margin + 0.58, margin + 4.5)
                for k in range(10):
                    x = 2.24 + 0.64 * k + rng.uniform(-0.33, 0.33)
                    if x > reach or rng.random() < 0.14:
                        continue
                    a = p.x - side * x * d.y
                    b = p.y + side * x * d.x
                    if any(
                        w - 1 < a < e + 1 and s0 - 1 < b < n + 1
                        for w, e, s0, n in terrain.PADS
                    ):
                        continue
                    h, weights = terrain.sample(a, b)
                    if weights["path"] > 0.87 and x < 3:
                        continue
                    yaw = rng.randrange(360)
                    slope = V(
                        (
                            terrain.height(a - 0.5, b) - terrain.height(a + 0.5, b),
                            terrain.height(a, b - 0.5) - terrain.height(a, b + 0.5),
                            1,
                        )
                    ).normalized()
                    rot = (
                        V((0, 0, 1)).rotation_difference(slope)
                        @ Euler((0, 0, -radians(yaw))).to_quaternion()
                    ).to_euler()
                    scale = rng.uniform(0.77, 1.26)
                    seed = rng.randrange(4)
                    yield dict(
                        mesh="SM_Saum_" + str(seed),
                        cm=[round(a * 100), round(-b * 100), round(h * 100, 2)],
                        yaw=round(-degrees(rot.z), 3),
                        pitch=round(-degrees(rot.y), 3),
                        roll=round(degrees(rot.x), 3),
                        scale=[round(scale, 3)] * 3,
                        zone="wegsaum",
                        useUCX=False,
                    )


def bank_lod(row, point, q):
    d = hypot(point[0] - row["cm"][0], point[1] - row["cm"][1]) / 100
    return sum(
        d > threshold for threshold in ((6, 14, 32), (9, 23, 48), (12, 32, 72))[q]
    )
