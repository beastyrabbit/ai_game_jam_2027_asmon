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
    return patch_uv(m)


def grass_sites():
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
                phase = s * 0.24 + side * 2.7 + rid
                reach = (
                    margin
                    + 1.6
                    + 3.1 * sin(phase)
                    + 1.62 * cos(phase * 2.38)
                    + rng.uniform(-1.6, 1.6)
                )
                for k in range(15):
                    x = 2.24 + 0.78 * k + rng.uniform(-0.33, 0.33)
                    if x > reach or rng.random() < 0.18 + 0.23 * sin(
                        phase * 1.7 + x * 0.52
                    ):
                        continue
                    a = p.x - side * x * d.y
                    b = p.y + side * x * d.x
                    yield a, b, 1.0, "dienst" if rid == 4 and x < 3.65 else "wegsaum"
    # Small colonies around existing understory anchors, scattered along a local axis.
    for u, v, index, angle in data["rows"]:
        if rng.random() > 0.032 or "levelCm" in data["templates"][index]:
            continue
        d = radians(angle)
        for _ in range(rng.randint(3, 10)):
            x = rng.triangular(-3.9, 3.9, 0)
            y = rng.triangular(-1.6, 1.6, 0)
            a = u / 100 + x * cos(d) - y * sin(d)
            b = -v / 100 + x * sin(d) + y * cos(d)
            if -218 < a < 218 and -518 < b < 318:
                yield a, b, 1.24, "grasinsel"


def banks():
    rng = Random(70833)
    for a, b, size, zone in grass_sites():
        if any(
            w - 1 < a < e + 1 and s0 - 1 < b < n + 1 for w, e, s0, n in terrain.PADS
        ):
            continue
        h, weights = terrain.sample(a, b)
        if weights["path"] > 0.87 or weights["bank"] > 0.62:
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
        scale = rng.uniform(0.87, 1.42) * size
        seed = rng.randrange(4)
        factor = rng.uniform(0.6, 1.21)
        if zone == "dienst":
            continue
        yield dict(
            mesh="SM_Saum_" + str(seed),
            cm=[round(a * 100), round(-b * 100), round(h * 100, 2)],
            yaw=round(-degrees(rot.z), 3),
            pitch=round(-degrees(rot.y), 3),
            roll=round(degrees(rot.x), 3),
            scale=[round(scale, 3)] * 2 + [round(scale * factor, 3)],
            zone=zone,
            useUCX=False,
        )


def bank_lod(row, point, q):
    d = hypot(point[0] - row["cm"][0], point[1] - row["cm"][1]) / 100
    return sum(
        d > threshold for threshold in ((6, 14, 32), (9, 23, 48), (12, 32, 72))[q]
    )
