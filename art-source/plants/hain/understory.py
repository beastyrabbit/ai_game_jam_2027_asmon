palette = {
    "Segel": (0.66, 0.021, 0.036),
    "Blase": (0.33, 0.041, 0.46),
    "Koralle": (0.035, 0.39, 0.33),
    "Knospe": (0.39, 0.75, 0.54),
    "Kelch": (0.76, 0.132, 0.053),
    "Harz": (0.9, 0.35, 0.025),
    "Funke": (0.78, 0.48, 0.06),
    "Pilz": (0.42, 0.075, 0.031),
    "Stein": (0.095, 0.076, 0.085),
    "Rinde": (0.082, 0.045, 0.027),
    "Moos": (0.205, 0.268, 0.041),
    "Laub": (0.21, 0.28, 0.052),
    "Feder": (0.23, 0.31, 0.045),
    "Welle": (0.16, 0.215, 0.035),
    "Rohr": (0.085, 0.29, 0.135),
}


# Each entry addresses one padded tile, ordered from the upper left.
tiles = dict(
    Wegstahl=15,
    Laub=0,
    Feder=1,
    Welle=2,
    Petrol=3,
    Rohr=4,
    Blase=5,
    Kelch=6,
    Segel=7,
    Harz=8,
    Funke=8,
    Knospe=9,
    Koralle=9,
    Rinde=10,
    Moos=11,
    Stein=12,
    Pilz=13,
    Streulaub=14,
    Schilf=1,
    Schatten=3,
    Salbei=2,
    Rost=13,
    Ocker=6,
)


def organ_uv(role, coords):
    i = tiles[role]
    return (np.asarray(coords) * 239 + 8.5 + np.array((i % 4, 3 - i // 4)) * 256) / 1024


def coat(key):
    def image(suffix):
        n = node("TexImage")
        n.image = bpy.data.images.load(
            str(dest / (key + suffix + ".png")), check_existing=True
        )
        return n

    color = image("")
    normals = image("_NormalDX")
    normals.image.colorspace_settings.name = "Non-Color"
    # DirectX green points down. Blender's tangent green points up.
    channels = node("SeparateXYZ", normals.outputs[0])
    tangent = node(
        "CombineXYZ",
        channels.outputs[0],
        op("SUBTRACT", 1, channels.outputs[1]),
        channels.outputs[2],
    )
    setin(bs, "Normal", node("NormalMap", 1, tangent.outputs[0]).outputs[0])
    setin(bs, "Roughness", color.outputs["Alpha"])
    return color.outputs[0]


@lru_cache(None)
def skin(role):
    color = palette[role]
    if "field" in sys.argv and role in ("Moos", "Laub", "Feder"):
        color = tuple(c * 0.59 for c in color)
    m = shader(role)
    m["organ"] = role
    col = tint(coat("T_Organe"), tuple(c * 2.7 for c in color))
    if role in ("Blase", "Harz", "Koralle", "Segel", "Rohr"):
        setin(bs, "Coat Weight", 0.32)
    if role in ("Blase", "Harz", "Funke", "Segel", "Knospe"):
        setin(bs, "Emission Color", col)
        setin(bs, "Emission Strength", 0.24 if role != "Funke" else 1.1)
    if role in ("Laub", "Feder", "Welle", "Kelch", "Segel", "Schilf", "Salbei"):
        trans = node("BsdfTranslucent", col)
        nt.links.new(
            node("MixShader", 0.29, bs.outputs[0], trans.outputs[0]).outputs[0],
            nt.nodes["Material Output"].inputs[0],
        )
    setin(bs, 0, col)
    return m


def patch_uv(mesh):
    # For free-form clusters without a source unwrap, project each face on its dominant plane.
    if not mesh.materials or not mesh.materials[0].get("organ") or mesh.uv_layers:
        return mesh
    coords = np.asarray([v.co[:] for v in mesh.vertices])
    coords = (coords - coords.min(0)) / np.maximum(np.ptp(coords, axis=0), 0.001)
    ids = np.empty(len(mesh.loops), "i")
    mesh.loops.foreach_get("vertex_index", ids)
    normals = np.empty((len(mesh.polygons), 3), "f")
    mesh.polygons.foreach_get("normal", normals.ravel())
    counts = np.empty(len(normals), "i")
    mesh.polygons.foreach_get("loop_total", counts)
    slots = np.empty(len(normals), "i")
    mesh.polygons.foreach_get("material_index", slots)
    slots = np.repeat(slots, counts)
    axes = np.repeat(abs(normals).argmax(1), counts)
    uv = np.column_stack(
        (coords[ids, np.where(axes == 0, 1, 0)], coords[ids, np.where(axes == 2, 1, 2)])
    )
    for j, m in enumerate(mesh.materials):
        uv[slots == j] = organ_uv(m["organ"], uv[slots == j])
    mesh.uv_layers.new().data.foreach_set("uv", uv.astype("f").ravel())
    return mesh


@lru_cache(None)
def part(key, lod):
    data = models(key)[key + "_LOD" + str(lod)]
    vs = coords(data)
    fs = np.array(val(data, b"PolygonVertexIndex"), "i").reshape(-1, 3)
    fs[:, 2] = ~fs[:, 2]
    layer = next(e for e in data.elems if e.id == b"LayerElementUV")
    uv = np.array(val(layer, b"UV"), "f").reshape(-1, 2)[val(layer, b"UVIndex")]
    uv = (uv - uv.min(0)) / np.maximum(np.ptp(uv, axis=0), 1e-6)
    return vs, fs, uv


@lru_cache(None)
def plant(name, lod):
    vs = []
    fs = []
    slots = []
    roles = []
    uvs = []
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
        v, f, uv = part(key, lod)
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
        mapped = organ_uv(role, uv)
        if role == "Segel":
            ribs = np.repeat(f[:, 0] >= limit, 3)
            mapped[ribs] = organ_uv("Rinde", uv[ribs])
        uvs.append(mapped)
        offset += len(v)
    v = np.vstack(vs)
    data = surface_mesh(
        name + str(lod), v.tolist(), np.vstack(fs).tolist(), skin(roles[0])
    )
    for r in roles[1:]:
        data.materials.append(skin(r))
    data.polygons.foreach_set("material_index", np.array(slots, "i"))
    data.uv_layers.new().data.foreach_set("uv", np.vstack(uvs).astype("f").ravel())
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
    return patch_uv(surface_mesh("Kissen", vs, fs, skin("Moos"))), 0.30, 0.065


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
    return patch_uv(surface_mesh("Rush", vs, fs, skin("Feder")))


exec((src / "hain/colonies.py").read_text(encoding="utf-8"))
