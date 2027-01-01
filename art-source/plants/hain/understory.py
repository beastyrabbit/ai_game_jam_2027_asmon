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
    "Moos": (0.205, 0.268, 0.041),
    "Laub": (0.21, 0.28, 0.052),
    "Feder": (0.23, 0.31, 0.045),
    "Welle": (0.16, 0.215, 0.035),
    "Rohr": (0.16, 0.205, 0.036),
}


@lru_cache(None)
def skin(role):
    color = palette[role]
    if "field" in sys.argv and role in ("Moos", "Laub", "Feder"):
        color = tuple(c * 0.59 for c in color)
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
            remap(n, 0.31, 0.72), (0.32, 0.006, 0.009, 1), (0.89, 0.065, 0.016, 1)
        )
        trans = node("BsdfTranslucent", col)
        nt.links.new(
            node("MixShader", 0.47, bs.outputs[0], trans.outputs[0]).outputs[0],
            nt.nodes["Material Output"].inputs[0],
        )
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
        if role == "Segel":
            # The first strip of Mesh.sail is membrane, the remaining faces are ribs.
            limit = (85 * 19, 23 * 7, 11 * 5)[lod]
            if "Rinde" not in roles:
                roles.append("Rinde")
            slots.extend(
                np.where(
                    f[:, 0] < limit, roles.index(role), roles.index("Rinde")
                ).tolist()
            )
        else:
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
    if name in flora:
        return endemic(name, lod)
    if name == "Rush":
        return reeds(), 0.28, 0.6
    if name == "Kissen":
        return cushion()
    if name.startswith(("fern", "moss", "bark", "single", "rock")):
        data = bpy.data.meshes[name]
        v = np.array([p.co[:] for p in data.vertices])
        return data, np.hypot(v[:, 0], v[:, 1]).max() / 100, v[:, 2].max() / 100
    return plant(name, lod)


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


@lru_cache(None)
def reeds():
    vs = []
    fs = []
    rr = Random(317)
    for j in range(31):
        a = j * 2.4
        u = V((sin(a), cos(a), 0))
        v = V((-cos(a), sin(a), 0))
        h = rr.uniform(17, 57)
        w = rr.uniform(0.5, 1.4)
        k = len(vs)
        for i in range(6):
            t = i / 5
            c = u * (j * 0.34 + 14 * t * t) + V((0, 0, h * (t - 0.21 * t**4)))
            vs.extend([c + v * w * (1.015 - t), c - v * w * (1.015 - t)])
            if i:
                m = k + i * 2
                fs.append((m - 2, m - 1, m + 1, m))
    return surface_mesh("Rush", vs, fs, skin("Feder"))


exec((src / "hain/colonies.py").read_text(encoding="utf-8"))
