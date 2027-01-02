"""Distance silhouettes use the local offsets and habit of the dominant members."""

from math import hypot


@lru_cache(None)
def silhouette(i, tier):
    t = data["templates"][i]
    vs, fs, slots = [], [], []
    rnd = Random(87 + i)
    family = i // 8 if i < 78 or i >= 86 else 7
    habits = {
        0: ("fan", "Schatten", "Feder"),
        1: ("fan", "Moos", "Laub"),
        2: ("pod", "Petrol", "Koralle"),
        3: ("star", "Rinde", "Rost"),
        4: ("ribbon", "Segel", "Kelch"),
        6: ("spire", "Schilf", "Moos"),
        7: ("thorn", "Schatten", "Moos"),
        8: ("star", "Salbei", "Feder"),
    }
    if i >= 86:
        _, _, one, two, habit = flora[t["members"][0][0]]
    else:
        habit, one, two = habits[family]
    height = t["height"] * 100
    radius = t["radius"] * 100
    chosen = [m for m in t["members"] if m[0] != "Kissen"]
    chosen = chosen[: (2, 3, 4)[tier]]
    for j, (name, u, v, s, angle, rank) in enumerate(chosen):
        head = habit
        if name.startswith("fern") and family != 0:
            head = "star"
        elif name == "Schuppenbusch":
            head = "fan"
        elif name in ("Roehrenhorst", "Schlingenbusch"):
            head = "spire" if name == "Roehrenhorst" else "ribbon"
        elif name == "Tuerkisgabel":
            head = "thorn"
        elif name == "Haengekelch":
            head = "cup"
        r = min(radius - hypot(u, v), radius * rnd.uniform(0.48, 0.78))
        h = height * (1 if not j else rnd.uniform(0.54, 0.97))
        if head == "star" and name.startswith("fern"):
            h = min(h, 58)
        growth_shape(
            vs,
            fs,
            slots,
            V((u, -v, -7)),
            r,
            h + 7,
            head,
            (0.19, 0.28, 0.41)[tier],
            rnd.uniform,
            [0, 1],
        )
    result = surface_mesh("Silhouette", vs, fs, skin(one))
    result.materials.append(skin(two))
    result.polygons.foreach_set("material_index", np.array(slots, "i"))
    return patch_uv(result)
