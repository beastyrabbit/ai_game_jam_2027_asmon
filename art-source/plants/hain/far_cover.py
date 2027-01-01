"""One folded silhouette per distant patch. Never overlap the near representation."""


@lru_cache(None)
def silhouette(i, tier):
    t = data["templates"][i]
    vs = []
    fs = []
    slots = []
    rnd = Random(87 + i)
    radius = min(t["radius"] * 0.87, 1.86) * 100
    height = t["height"] * 92
    if i // 8 in (1, 7):
        # A scalloped dome with separate lobes catches light above the fern layer.
        sides = (7, 10, 14)[tier]
        for j in range(sides):
            a = 2 * pi * j / sides
            d = V((cos(a), sin(a), 0))
            for n, (rr, h) in enumerate(
                ((0.56, -0.1), (0.87, 0.44), (0.66, 0.71), (0.28, 0.86))
            ):
                vs.append(
                    d * radius * rr * rnd.uniform(0.88, 1.04)
                    + V((0, 0, height * h * rnd.uniform(0.84, 1.04)))
                )
            k = j * 4
            l = (j + 1) % sides * 4
            for n in range(3):
                fs.append((k + n, l + n, l + n + 1, k + n + 1))
                slots.append((n + j) % 3)
        fs.append(tuple(range(3, sides * 4, 4)))
        slots.append(2)
    for j in range((9, 15, 21)[tier]):
        a = j * 2.4
        d = V((cos(a), sin(a), 0))
        v = V((-sin(a), cos(a), 0))
        size = rnd.uniform(0.78, 1.04) if i // 8 in (1, 7) else rnd.uniform(0.56, 1)
        w = radius * rnd.uniform(0.12, 0.26)
        k = len(vs)
        z = V((0, 0, height * size))
        root = d * radius * 0.14 - V((0, 0, 14))
        tip = d * radius * size
        if t["rangeIndex"] == 3:
            tip *= 0.56
            w *= 0.57
        mid = tip * 0.58 + z * 0.61
        vs.extend(
            [
                root,
                mid - v * w,
                mid + V((0, 0, 9)),
                mid + v * w,
                tip + z * (0.73 if j % 3 else 0.96),
            ]
        )
        fs.extend(
            [
                (k, k + 1, k + 2),
                (k + 1, k + 4, k + 2),
                (k, k + 2, k + 3),
                (k + 2, k + 4, k + 3),
            ]
        )
        slots.extend([j % 3] * 4)
    result = surface_mesh("Silhouette", vs, fs, skin("Feder"))
    result.materials.append(
        skin("Segel" if t["rangeIndex"] == 3 else "Koralle" if i // 8 == 2 else "Moos")
    )
    result.materials.append(skin("Laub"))
    result.polygons.foreach_set("material_index", np.array(slots, "i"))
    return result
