def instance(group, x, y, z, s, angle):
    ob = bpy.data.objects.new(group.name, None)
    sc.collection.objects.link(ob)
    ob.instance_type = "COLLECTION"
    ob.instance_collection = group
    ob.location = (x * 100, y * 100, z * 100)
    ob.scale = (s,) * 3
    ob.rotation_euler.z = angle
    return ob


for tag, x, y, s in trees:
    ob = instance(tree(tag, 1), x, y, height(x, y) - 0.12, s, rng.random() * 6.28)

    if hypot(x - eye.x / 100, y - eye.y / 100) < 24:
        bpy.context.view_layer.update()
        g = forms[tag]["growth"]
        for socket in g["sockets"][::3]:
            place(mesh(socket["mesh"], 1)).matrix_world = ob.matrix_world @ matrix(
                socket
            )
palette = {
    "Segel": (0.66, 0.021, 0.036),
    "Blase": (0.33, 0.041, 0.46),
    "Koralle": (0.035, 0.39, 0.33),
    "Knospe": (0.39, 0.75, 0.54),
    "Kelch": (0.52, 0.095, 0.075),
    "Harz": (0.9, 0.35, 0.025),
    "Funke": (0.78, 0.48, 0.06),
    "Pilz": (0.42, 0.075, 0.031),
    "Stein": (0.095, 0.076, 0.085),
    "Rinde": (0.082, 0.045, 0.027),
    "Moos": (0.114, 0.129, 0.027),
    "Laub": (0.165, 0.193, 0.041),
    "Feder": (0.093, 0.14, 0.036),
    "Welle": (0.25, 0.125, 0.043),
    "Rohr": (0.245, 0.159, 0.05),
}


@lru_cache(None)
def skin(role):
    color = palette[role]
    gloss = role in ("Blase", "Harz", "Koralle", "Segel")
    m = shader(role, color, 0.22 if gloss else 0.51)
    n = turbulence(19)
    cells = node("TexVoronoi", tile(8))
    cells.feature = "DISTANCE_TO_EDGE"
    setin(cells, "Scale", 1)
    line = remap(cells.outputs["Distance"], 0.004, 0.04)
    basecol = mix(
        remap(n, 0.29, 0.69),
        (*(v * 0.37 for v in color), 1),
        (*(v * 1.35 for v in color), 1),
    )
    rim = node("LayerWeight", 0.32).outputs["Facing"]
    col = mix(line, tint(basecol, (0.52, 0.46, 0.39)), basecol)
    if gloss:
        col = mix(mul(0.48, rim), col, (*(v * 2 + 0.09 for v in color), 1))
        setin(bs, "Coat Weight", 0.45)
    if role == "Segel":
        col = mix(
            node("LightPath").outputs["Is Glossy Ray"], col, (0.045, 0.065, 0.055, 1)
        )
    if role in ("Blase", "Harz", "Funke", "Segel", "Knospe"):
        setin(bs, "Emission Color", col)
        setin(bs, "Emission Strength", 0.24 if role != "Funke" else 1.1)
    if role == "Blase":
        setin(bs, "Transmission Weight", 0.27)
    setin(bs, 0, col)
    setin(
        bs,
        "Normal",
        relief(line, 0.043 if gloss else 0.13, relief(turbulence(2), 0.034)),
    )
    return m


@lru_cache(None)
def part(key, lod):
    if key == "SM_P_Segel":
        key = "SM_Dach_Segel_0"
    data = models(key)[key + "_LOD" + str(lod)]
    vs = coords(data)
    fs = np.array(val(data, b"PolygonVertexIndex"), "i").reshape(-1, 3)
    fs[:, 2] = ~fs[:, 2]
    return vs, fs


@lru_cache(None)
def plant(name, lod):
    vs = []
    fs = []
    slots = []
    roles = []
    offset = 0
    for row in catalog["SM_" + name]["parts"]:
        key = row["mesh"]
        role = key[5:]
        if name == "Tuerkisgabel" and role == "Zweig":
            role = "Koralle"
        if role not in palette:
            role = (
                "Laub"
                if role in ("Lanze", "Schuppe", "Tellerblatt", "Ried", "Polster")
                else "Rinde"
            )
        if role not in roles:
            roles.append(role)
        v, f = part(key, lod)
        t = np.array(matrix(row))
        vs.append(v @ t[:3, :3].T + t[:3, 3])
        fs.append(f + offset)
        slots.extend([roles.index(role)] * len(f))
        offset += len(v)
    v = np.vstack(vs)
    data = surface_mesh(
        name + str(lod), v.tolist(), np.vstack(fs).tolist(), skin(roles[0])
    )
    for r in roles[1:]:
        data.materials.append(skin(r))
    data.polygons.foreach_set("material_index", np.array(slots, "i"))
    return data, np.hypot(v[:, 0], v[:, 1]).max() / 100, v[:, 2].max() / 100


@lru_cache(None)
def cushion():
    # Prostrate spiral of overlapping folded leaves.
    vs = []
    fs = []
    for j in range(53):
        a = j * 2.39996
        u = V((cos(a), sin(a), 0))
        v = V((-sin(a), cos(a), 0))
        p = u * (j * 0.38) - V((0, 0, 1.6))
        k = len(vs)
        for i, w in enumerate((0.3, 2.4, 2.7, 0.1)):
            c = p + u * (2.9 * i) + V((0, 0, (0, 3.8, 5.1, 4.2)[i] + 1.6 * sin(j)))
            vs.extend([c - v * w, c + V((0, 0, w * 0.45)), c + v * w])
            if i:
                l = k + 3 * i
                fs.extend([(l - 3, l, l + 1, l - 2), (l - 2, l + 1, l + 2, l - 1)])
    return surface_mesh("Kissen", vs, fs, skin("Moos")), 0.30, 0.065


@lru_cache(None)
def species(name, lod):
    if name == "Kissen":
        return cushion()
    if name.startswith(("fern", "moss", "bark", "single", "rock")):
        data = bpy.data.meshes[name]
        v = np.array([p.co[:] for p in data.vertices])
        return data, np.hypot(v[:, 0], v[:, 1]).max() / 100, v[:, 2].max() / 100
    return plant(name, lod)


# Make the lower tiers strict subsets by consuming all draws before filtering.
counts = Counter()
records = []
ranges = [[11, 16, 24], [24, 34, 48], [42, 60, 78]]
stages = [0, 0, 0]


def sow(name, x, y, s, angle, rank):
    if name.startswith("Segel") and not (
        x > 9
        and int(y) % 4 == 0
        or -6 < x < -4
        and -4 < y < 2
        or -9 < x < -5
        and 1 < y < 8
        or x < 0
        and (int(x * 0.5) + int(y * 0.5)) % 4 == 0
    ):
        return
    if name == "Kissen" and clear(x, y) < 0.05:
        return
    if name.startswith("bark") and abs(x - path(y)) < 1.1 and angle > 1.3:
        return
    if bank(x, y) < 0.62 and name != "Schwimmteller":
        return
    if (
        -4 < x < path(y)
        and 4 < y < 13
        and name
        not in (
            "fern_022",
            "Kriechwurzel",
            "Funkenmoos",
            "Schieferbruch",
            "Schwimmteller",
        )
        and not name.startswith(("moss", "bark"))
    ):
        return
    if max(abs(x), abs(y)) > 19.95:
        return
    z = height(x, y)
    if name == "Schwimmteller":
        if z > -0.06:
            return
        z = 0.009
    elif z < 0.012:
        return
    dist = hypot(x - eye.x / 100, y - eye.y / 100)
    lod = 0 if dist < 9 else 1 if dist < 21 else 2
    data, r, h = species(name, 0)
    data = species(name, lod)[0]
    if h * s > 0.085 and clear(x, y) < r * s:
        return
    if h * s > 0.45 and bank(x, y) < min(1.45, r * s + 0.37):
        return
    if name == "Schlingenbusch" and y > 9 and abs(x) < 6:
        return
    if h * s > 1.8 and abs(x - (path(17) + (17 - y) * 0.37)) < r * s + 1.55:
        return
    tier = 0 if h * s < 0.18 else 1 if h * s < 0.8 else 2
    records.append(
        (
            name,
            round(x * 100),
            round(-y * 100),
            round(z * 100),
            round(s, 4),
            round(-angle * 180 / pi, 2),
            rank,
            tier,
        )
    )
    for q in range(rank, 3):
        stages[q] += 1
    if rank > quality:
        return
    if not over and dist > ranges[tier][quality]:
        return
    ob = place(
        data,
        (
            x * 100,
            y * 100,
            z * 100 - (0 if name == "Schwimmteller" else min(3, h * s * 12)),
        ),
    )
    ob.scale = (s,) * 3
    ob.rotation_euler.z = angle
    counts[name] += 1


patches = [
    ("fern_020 fern_021 fern_022 Saegefaecher Rosette", 0.8, 11, 1.3),
    ("Schuppenbusch Schlingenbusch Haengekelch Roehrenhorst", 0.87, 5, 1.74),
    ("Tuerkisgabel Tuerkisgabel Blasenbusch", 0.94, 5, 1.3),
    ("Kriechwurzel Funkenmoos Schieferbruch Lochstein Rostkonsole", 0.83, 6, 1.18),
    ("Segelstaude_300 Segelstaude_540 Segelstaude_700", 0.91, 3, 1.78),
    ("moss_010 moss_011 moss_012", 3.3, 17, 0.4),
    ("bark_debris_010 bark_debris_011 bark_debris_012", 0.85, 5, 0.65),
    ("Schwimmteller", 0.67, 2, 0.8),
    ("Kissen", 0.95, 6, 0.86),
]


def patch_at(idx, x, y, priority=0):
    names, size, n, radius = patches[idx]
    main = rng.choice(names.split())
    for i in range(n):
        name = main if i % 3 else rng.choice(names.split())
        d = rng.random() ** 0.59 * radius
        a = rng.random() * 6.28
        sow(
            name,
            x + cos(a) * d,
            y + sin(a) * d,
            size * rng.uniform(0.63, 1.28),
            rng.random() * 6.28,
            max(priority, i * 3 // n),
        )


for i in range(1180):
    x, y = rng.uniform(-20, 20), rng.uniform(-20, 20)
    patch_at(rng.choice([0, 0, 0, 0, 1, 2, 3, 4, 5, 5, 6]), x, y)
for _, x, y, s in trees:
    for i in range(13):
        a = i * 2.4
        patch_at(rng.choice([0, 0, 1, 2, 3, 5]), x + 2.35 * cos(a), y + 2.35 * sin(a))
for i in range(90):
    y = rng.uniform(-20, 20)
    x = path(y) - 4.5 + 0.95 * sin(y * 0.59)
    patch_at(7, x, y)
    patch_at(rng.choice([0, 0, 2, 3]), x + rng.choice([-1.32, 1.32]), y)
for i in range(57):
    y = rng.uniform(-20, 20)
    patch_at(6, path(y) + rng.uniform(-1.6, 1.6), y)
for x, y in [(-6, 7), (-7, 6), (-6, 8), (-4, -2), (-5, -1)]:
    sow("Segelstaude_540", x, y, 1.02, rng.random() * 6.28, 0)
for x, y in [(-7.3, 3), (-7.9, 2), (-7.3, 2.7), (-8.1, 3.5)]:
    sow("Segelstaude_540", x, y, 1.03, rng.random() * 6.28, 0)
for i in range(175):
    y = rng.uniform(-20, 20)
    x = path(y) + rng.choice([-1, 1]) * rng.uniform(0.96, 1.64)
    patch_at(5, x, y)
    sow("Kriechwurzel", x, y, 0.21, rng.random() * 6.28, 1)
for i in range(510):
    patch_at(8, rng.uniform(-20, 20), rng.uniform(-20, 20))
for x, y, s in [
    (-5.4, 0.1, 1.08),
    (-4.9, -1, 0.87),
    (-5.8, -1.7, 1.17),
    (-5.7, -2.5, 0.76),
]:
    sow("Segelstaude_540", x, y, s, rng.random() * 6.28, 0)
print(counts, stages, flush=True)
if "audit" in sys.argv:
    import gzip

    assert {
        catalog["SM_" + r[0]]["number"] for r in records if "SM_" + r[0] in catalog
    } == set(range(11, 26))
    for q in range(3):
        assert sum(r[6] <= q for r in records) == stages[q]
    sample = dict(
        columns=[
            "species",
            "eastCm",
            "southCm",
            "groundCm",
            "scale",
            "yawDeg",
            "minTier",
            "rangeIndex",
        ],
        collision=False,
        rangeM=ranges,
        totals=stages,
        patches=patches,
        rows=records,
    )
    (cache / "Flecken.json.gz").write_bytes(
        gzip.compress(json.dumps(sample, separators=(",", ":")).encode(), mtime=0)
    )
    print("wet grid", sum(v[2] < 0 for v in vs) / len(vs), flush=True)
    silt(True)
