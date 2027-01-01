"""Show the installed ramp and bastion behind the road, using the world FBX kit."""

root = cache / "arrival"
paths = {p.stem: p for p in root.glob("*/*.fbx")}


@lru_cache(None)
def imported(key, dark=False):
    path = paths[key]
    doc, _ = parse_fbx.parse(str(path))
    objects = next(e for e in doc.elems if e.id == b"Objects").elems
    src_mesh = models_from(path)[key + "_LOD0"]
    vs = coords(src_mesh)
    ids = np.array(val(src_mesh, b"PolygonVertexIndex"), "i")
    ends = np.nonzero(ids < 0)[0] + 1
    ids[ids < 0] = ~ids[ids < 0]
    fs = [ids[a:b].tolist() for a, b in zip([0, *ends[:-1]], ends)]
    m = bpy.data.meshes.new(key)
    m.from_pydata(vs.tolist(), [], fs)
    uv = next((e for e in src_mesh.elems if e.id == b"LayerElementUV"), None)
    if uv:
        coords_uv = np.asarray(val(uv, b"UV"), "f").reshape(-1, 2)[val(uv, b"UVIndex")]
        m.uv_layers.new().data.foreach_set("uv", coords_uv.ravel())
    colors = read(path.parent / "material.json")
    for e in objects:
        if e.id != b"Material":
            continue
        name = e.props[1].split(b"\0")[0].decode()
        info = colors.get(name, {})
        color = info.get("colorLinear", [0.18] * 3)
        mat = shader(name, color, info.get("roughness", 0.7))
        if "base" in info:
            texpath = path.parent / info["base"]
            if texpath.exists():
                t = node("TexImage")
                t.image = bpy.data.images.load(str(texpath), check_existing=True)
                if not uv:
                    setin(t, 0, tile(100 * info.get("repeatM", 3)))
                setin(
                    bs,
                    0,
                    tint(
                        t.outputs[0], (0.26, 0.3, 0.22) if dark else (0.65, 0.61, 0.53)
                    ),
                )
        if info.get("emission") and not dark:
            setin(bs, "Emission Color", (*color[:3], 1))
            setin(bs, "Emission Strength", info["emission"])
        if dark and info.get("emission"):
            setin(bs, 0, (0.067, 0.047, 0.024, 1))
        m.materials.append(mat)
    layer = next((e for e in src_mesh.elems if e.id == b"LayerElementMaterial"), None)
    if layer:
        ids = np.asarray(val(layer, b"Materials"), "i")
        if len(ids) == len(fs):
            m.polygons.foreach_set("material_index", ids)
    return m


for kit in ("landing", "bastion", "service"):
    for row in read(root / kit / "szene.json")["instances"]:
        x, y, z = row["cm"]
        k = row["mesh"]
        if k in catalog and abs(x + 3800) < 3700 and 8500 < -y < 16300:
            place(species(k[3:], 1)[0]).matrix_world = matrix(
                dict(dict(roll=0, pitch=0, yaw=0, scale=[1] * 3), **row)
            )
        if (
            k not in paths
            or row.get("hidden")
            or abs(x + 3800) > 4300
            or not 3200 < -y < 16300
        ):
            continue
        if not (
            k.startswith(
                (
                    "SM_Landing_",
                    "SM_Bastion_",
                    "SM_Cult_",
                    "SM_Hoch_",
                    "SM_Service_",
                    "SM_Brut_",
                )
            )
        ):
            continue
        place(imported(k)).matrix_world = matrix(
            dict(dict(roll=0, pitch=0, yaw=0, scale=[1] * 3), **row)
        )
live = "Kolonne" in sys.argv or "Dienst" in sys.argv
moving = {}
for idx, row in enumerate(approach["instances"]):
    if row.get("switch") and row["hidden"] != live:
        continue
    k = row["mesh"]
    obj = place(works[k] if k in works else imported(k, not live))
    obj.matrix_world = matrix(row)
    if k.startswith("SM_Outlook_"):
        moving[idx] = obj
for row in approach["lights"]:
    if row["hidden"] != live:
        continue
    lamp = bpy.data.lights.new("Mast", "POINT")
    lamp.energy = row["intensityCd"] * 4 * pi * 10000 / 683
    lamp.color = row["colorLinear"]
    lamp.shadow_soft_size = row["diameterCm"] / 2
    lamp.use_custom_distance = True
    lamp.cutoff_distance = row["rangeCm"]
    ob = bpy.data.objects.new("Licht", lamp)
    sc.collection.objects.link(ob)
    ob.location = local(row["cm"])
    if row["ownerIndex"] in moving:
        ob.parent = moving[row["ownerIndex"]]
        ob.matrix_parent_inverse = ob.parent.matrix_world.inverted()
