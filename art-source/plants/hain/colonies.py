"""Eight endemic plants, sharing the same growth shapes at every distance."""

flora = {
    # radius, height (cm), pigment, tip pigment, habit
    "Kupferkelch": (65, 88, "Ocker", "Kelch", "cup"),
    "Nebelspindel": (78, 192, "Schilf", "Knospe", "spire"),
    "Glasbeere": (83, 106, "Petrol", "Blase", "pod"),
    "Faltpalme": (138, 166, "Schatten", "Feder", "fan"),
    "Aschenstern": (79, 52, "Salbei", "Ocker", "star"),
    "Flutband": (96, 139, "Petrol", "Schilf", "ribbon"),
    "Polsterkoralle": (71, 47, "Rost", "Ocker", "coral"),
    "Dornschopf": (99, 124, "Schilf", "Rost", "thorn"),
}
palette.update(
    Ocker=(0.49, 0.22, 0.038),
    Schilf=(0.27, 0.263, 0.056),
    Petrol=(0.022, 0.135, 0.109),
    Schatten=(0.036, 0.094, 0.035),
    Salbei=(0.174, 0.28, 0.19),
    Rost=(0.31, 0.064, 0.043),
)


def growth_shape(vs, fs, slots, root, r, h, habit, detail, rand, paint):
    def polygon(points, slot):
        k = len(vs)
        vs.extend(points)
        fs.append(tuple(range(k, k + len(points))))
        slots.append(slot)

    # Split the outline between a dominant head and uneven satellites.
    n = {
        "pod": 5,
        "coral": 9,
        "cup": 3,
        "spire": 7,
        "thorn": 14,
        "fan": 8,
        "ribbon": 9,
        "star": 12,
    }[habit]
    count = max(2, round(n * detail))
    z = V((0, 0, h))
    phase = rand(0, 6.28)
    for j in range(count):
        a = phase + j * 2.4 + rand(-0.25, 0.25)
        d = V((cos(a), sin(a), 0)) * r
        v = V((-sin(a), cos(a), 0)) * r
        tall = 1 if not j else rand(0.46, 0.93)
        p = root + d * rand(0, 0.14)
        if habit in ("cup", "pod", "coral"):
            offset = d * (0.04 if not j else rand(0.32, 0.61))
            w = (0.31 if habit == "cup" else 0.19 if habit == "pod" else 0.14) * tall
            rings = {
                "cup": [(0, 0.22), (0.53, 0.4), (0.85, 1.12), (1, 1.02), (0.78, 0.61)],
                "pod": [(0, 0.14), (0.62, 0.27), (0.78, 1), (0.94, 0.74), (1, 0.11)],
                "coral": [(0, 0.34), (0.57, 0.48), (0.9, 1), (1, 0.56)],
            }[habit]
            sides = max(3, round(10 * detail))
            prev = []
            for q, (level, rad) in enumerate(rings):
                ring = []
                for l in range(sides):
                    angle = l * 2 * pi / sides
                    ring.append(
                        p
                        + offset * level
                        + z * level * tall * (0.94 + 0.045 * sin(angle * 3))
                        + (d * cos(angle) + v * sin(angle)) * w * rad
                    )
                if q:
                    for l in range(sides):
                        polygon(
                            (prev[l - 1], prev[l], ring[l], ring[l - 1]),
                            paint[int(q >= len(rings) - 2)],
                        )
                prev = ring
            polygon(prev, paint[0])
            continue
        profiles = {
            "fan": [
                (0, 0, 0.026),
                (0.34, 0.61, 0.039),
                (0.68, 0.93, 0.29),
                (0.85, 0.76, 0.22),
                (0.84, 0.5, 0.006),
            ],
            "star": [
                (0, 0, 0.04),
                (0.22, 0.38, 0.16),
                (0.61, 0.57, 0.17),
                (0.93, 0.88, 0.004),
            ],
            "thorn": [(0, 0, 0.075), (0.3, 0.34, 0.108), (0.84, 1, 0.005)],
            "ribbon": [
                (0, 0, 0.04),
                (0.33, 0.56, 0.095),
                (0.56, 1, 0.105),
                (0.76, 0.67, 0.075),
                (0.62, 0.31, 0.012),
            ],
            "spire": [
                (0, 0, 0.031),
                (0.47, 0.67, 0.037),
                (0.52, 0.77, 0.128),
                (0.54, 0.91, 0.099),
                (0.53, 1, 0.005),
            ],
        }
        profile = profiles[habit]
        # Rounded blades with continuous folds. Retain the low-poly outline for distant islands.
        steps = 4 if detail > 0.9 else 2 if detail > 0.6 else 1
        span = 12 if habit == "fan" and detail > 0.9 else 4 if detail > 0.6 else 1
        for q in range((len(profile) - 1) * steps + 1):
            t = q / steps
            k = int(t)
            f = t - k
            a0, a1, a2, a3 = [
                V(profile[min(len(profile) - 1, max(0, k + i))]) for i in (-1, 0, 1, 2)
            ]
            radius, level, width = a1 + 0.5 * f * (
                (a2 - a0)
                + f * ((2 * a0 - 5 * a1 + 4 * a2 - a3) + f * (3 * (a1 - a2) + a3 - a0))
            )
            mid = root + d * radius * tall + z * level * tall
            if habit == "ribbon":
                mid += v * (0.18 * sin(level * 6 + a))
            row = []
            for l in range(span + 1):
                u = 2 * l / span - 1
                fold = (
                    0.19 * u * u + 0.058 * sin(15 * u + a)
                    if habit == "fan"
                    else 0.23 * u * u
                )
                row.append(
                    mid
                    + v * width * u
                    + (z - d * 0.34) * (width * fold)
                    + d * (0.09 * width * sin(a + 4 * u))
                )
            if q:
                for l in range(span):
                    polygon(
                        (old[l], row[l], row[l + 1], old[l + 1]),
                        paint[int(t > len(profile) - 2 or j % 5 == 1)],
                    )
            old = row


@lru_cache(None)
def endemic(name, lod):
    r, h, one, two, habit = flora[name]
    vs, fs, slots = [], [], []
    growth_shape(
        vs,
        fs,
        slots,
        V((0, 0, 0)),
        r,
        h,
        habit,
        (1, 0.66, 0.36)[lod],
        Random(name).uniform,
        [0, 1],
    )
    m = surface_mesh(name, vs, fs, skin(one))
    m.materials.append(skin(two))
    m.polygons.foreach_set("material_index", np.array(slots, "i"))
    return patch_uv(m), r / 100, h / 100
