"""Hang tapered moss curtains from vertices retained by the far crown."""


@lru_cache(None)
def tassel(seed, lod):
    r = Random(4921 + seed)
    vs, fs = [], []
    for i in range((13, 7)[lod]):
        x = r.uniform(-81, 81)
        h = r.uniform(148, 369) - abs(x) * 0.75
        width = r.uniform(3, 10) * (1 + lod * 0.68)
        axis = V((cos(i * 2.4), sin(i * 2.4), 0))
        k = len(vs)
        for t in (0, 0.22, 0.68, 1):
            p = V((x * min(1, t * 3), sin(i) * 33 * t + 28 * t * t, -h * t))
            v = axis * width * (1.22 - t)
            vs.extend((p - v, p + v))
            if t:
                fs.append((k - 2, k - 1, k + 1, k))
            k += 2
    return patch_uv(surface_mesh("Faden", vs, fs, skin("Moos")))


def dress(tag, f):
    r = Random(tag + "moss")
    far = f["levels"][3]
    candidates = []
    for i, c in enumerate(f["canopy"]):
        key = c["mesh"]
        l = far["canopy"][key]
        if l < 0 or i in far["omit"]:
            continue
        mat = matrix(c)
        verts = coords(models(key)[key + "_LOD" + str(l)])
        candidates.extend(mat @ V(p) for p in verts[:: max(1, len(verts) // 96)])
    candidates = [p for p in candidates if p.z > 510]
    if not candidates:
        return
    radius = max(p.xy.length for p in candidates)
    r.shuffle(candidates)
    anchors = []
    for p in candidates:
        if p.xy.length < radius * 0.56 or any((q - p).length < 151 for q in anchors):
            continue
        anchors.append(p)
        key = "SM_Faden_" + str(r.randrange(2))
        scale = round(min((p.z - 275) / 370, r.uniform(0.79, 1.37)), 3)
        f["canopy"].append(
            dict(
                mesh=key,
                cm=[p.x, -p.y, p.z],
                yaw=r.randrange(360),
                pitch=0,
                roll=0,
                scale=[scale] * 3,
            )
        )
        for level, l in zip(f["levels"], (-1, -1, 0, 1)):
            level["canopy"][key] = l
            if l >= 0:
                level["triangles"] += (13, 7)[l] * 6
        if len(anchors) >= 11:
            break


for species_key, form in forms.items():
    dress(species_key, form)
