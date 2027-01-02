"""Reuse curved forest plants at the trail and on exposed hills."""

brush = []
brush_lod = [[7, 21, 75], [10, 32, 118], [14, 45, 165]]


def brush_lod_index(row, eye_cm, q):
    d = hypot(eye_cm[0] - row["cm"][0], eye_cm[1] - row["cm"][1]) / 100
    return sum(d > threshold for threshold in brush_lod[q])


def shrub(name, x, y, width, height, yaw, zone):
    _, r, h = species(name, 0)
    z = terrain.height(x, y)
    brush.append(
        dict(
            mesh="SM_Fleck_" + name,
            cm=[round(100 * x), round(-100 * y), round(100 * z - 3, 2)],
            yaw=yaw,
            roll=0,
            pitch=0,
            zone=zone,
            scale=[round(float(width / r), 4)] * 2 + [round(float(height / h), 4)],
            useUCX=False,
        )
    )


def undergrowth(lo, hi, width, pos, rng):
    # Test the entire footprint against the winding path, not just its closest cross section.
    path = np.array([pos(u, 0, 0)[:2] for u in np.arange(lo - 4, hi + 4, 0.12)])
    for side in (-1, 1):
        for j in range(round((hi - lo) * 3.2)):
            s = rng.uniform(lo, hi)
            reach = rng.random() ** 1.5
            x = side * (width(s) + 0.26 + reach * 2.52)
            p = pos(s, x, 0)
            available = np.linalg.norm(path - np.array(p[:2]), axis=1).min() - 0.44
            if available < 0.13:
                continue
            if reach < 0.24:
                name = rng.choice(
                    ("fern_020", "fern_021", "fern_022", "Rosette", "Aschenstern")
                )
                size = rng.uniform(0.22, 0.48)
            elif reach < 0.62:
                name = rng.choice(
                    (
                        "Saegefaecher",
                        "Faltpalme",
                        "Rosette",
                        "Haengekelch",
                        "Kriechwurzel",
                        "Tuerkisgabel",
                    )
                )
                size = rng.uniform(0.51, 1.1)
            else:
                name = rng.choice(
                    (
                        "Schlingenbusch",
                        "Schuppenbusch",
                        "Roehrenhorst",
                        "Faltpalme",
                        "Blasenbusch",
                        "Nebelspindel",
                    )
                )
                size = rng.uniform(0.84, 1.55)
            r = min(size, available * 0.88)
            shrub(
                name,
                p.x,
                p.y,
                r,
                r * rng.uniform(0.56, 1.23 + reach * 1.04),
                rng.randrange(360),
                "pfadsaum",
            )


def hill_cover():
    rng = Random(625071)
    for x0, y0, dx, dy in [
        (-181, 282, 30, 30),
        (-199, 218, 16, 42),
        (184, -31, 28, 63),
    ]:
        for i in range(39):
            u, v = x0 + rng.uniform(-dx, dx), y0 + rng.uniform(-dy, dy)
            for j in range(rng.randrange(4, 10)):
                x, y = u + rng.uniform(-4, 4), v + rng.uniform(-4, 4)
                z, w = terrain.sample(x, y)
                if z < 8.1 or w["path"] > 0.015 or w["bank"] > 0.1:
                    continue
                name = rng.choice(
                    (
                        "Schlingenbusch",
                        "Schuppenbusch",
                        "Kriechwurzel",
                        "Roehrenhorst",
                        "Faltpalme",
                    )
                )
                size = rng.uniform(1.05, 2.52)
                shrub(
                    name,
                    x,
                    y,
                    size,
                    size * rng.uniform(0.66, 1.63),
                    rng.randrange(360),
                    "hang",
                )
    # The final ten metres of the height field rise steeply. Plant into the face
    # and keep the roots just below its surface, outside the playable approaches.
    for i in range(156):
        region = i % 3
        t = rng.random()
        for j in range(rng.randint(3, 7)):
            across = rng.uniform(-4, 4)
            inset = rng.uniform(3.2, 12.5)
            if region == 0:
                x, y = -220 + inset, 177 + t * 132 + across
            elif region == 1:
                x, y = -212 + t * 120 + across, 320 - inset
            else:
                x, y = 220 - inset, -100 + 135 * t + across
            name = rng.choice(
                (
                    "Schlingenbusch",
                    "Schuppenbusch",
                    "Saegefaecher",
                    "Kriechwurzel",
                    "Faltpalme",
                )
            )
            r = rng.uniform(1.7, 3.8)
            shrub(name, x, y, r, r * rng.uniform(0.7, 1.8), rng.randrange(360), "hang")
