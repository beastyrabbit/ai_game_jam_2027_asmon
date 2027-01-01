def instance(group, x, y, z, s, angle):
    ob = bpy.data.objects.new(group.name, None)
    sc.collection.objects.link(ob)
    ob.instance_type = "COLLECTION"
    ob.instance_collection = group
    ob.location = (x * 100, y * 100, z * 100)
    ob.scale = (s,) * 3
    ob.rotation_euler.z = angle
    return ob


rng = Random(5501)
for tag, x, y, s in trees:
    ob = instance(tree(tag, 1), x, y, height(x, y) - 0.12, s, rng.random() * 6.28)

    if hypot(x - eye.x / 100, y - eye.y / 100) < 24:
        bpy.context.view_layer.update()
        g = forms[tag]["growth"]
        for socket in g["sockets"][::3]:
            place(mesh(socket["mesh"], 1)).matrix_world = ob.matrix_world @ matrix(
                socket
            )
exec((src / "hain/understory.py").read_text())
# Make the lower tiers strict subsets by consuming all draws before filtering.
counts = Counter()
records = []
ranges = [[11, 16, 24], [24, 34, 48], [42, 60, 78]]
stages = [0, 0, 0]


def sow(name, x, y, s, angle, rank):
    if name in ("Blasenbusch", "Tuerkisgabel") and angle > 3.7:
        name = "fern_020"
    if name in ("Rosette", "Rostkonsole", "Schieferbruch"):
        s *= 0.61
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
    lod = 0 if dist < (24 if name.startswith("Segel") else 9) else 1 if dist < 21 else 2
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
for i in range(580):
    y = rng.uniform(-20, 20)
    x = path(y) - 4.5 + 0.95 * sin(y * 0.59) + rng.uniform(-1.9, 1.9)
    z = height(x, y)
    if -0.074 < z < 0.14 and clear(x, y) > 0.36:
        tuft = place(reeds(), (x * 100, y * 100, z * 100 - 3))
        tuft.scale = (rng.uniform(0.5, 1.1),) * 3
        tuft.rotation_euler.z = i
print(counts, stages, flush=True)
if "audit" in sys.argv:
    ext = {}
    for key in sorted({record[0] for record in records}):
        ext[key] = [float(max(species(key, l)[i] for l in range(3))) for i in [1, 2]]
    ext["Rush"] = [0.28, 0.6]
    (cache / "sizes.json").write_text(json.dumps(ext))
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
