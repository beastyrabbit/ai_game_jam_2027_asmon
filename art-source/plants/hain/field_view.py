"""Both reference cameras on the actual NW-SE triangle grid."""

exec((src / "hain/beards.py").read_text())
exec((src / "hain/hollow_mist.py").read_text())
pts = []
faces = []
for j in range(terrain.ROWS):
    for i in range(terrain.WIDTH):
        x, y = -220 + i * 2, 320 - j * 2
        k = len(pts)
        pts.append((100 * x, 100 * y, terrain.height(x, y) * 100))
        if i < terrain.WIDTH - 1 and j < terrain.ROWS - 1:
            faces.extend([(k, k + 222, k + 1), (k, k + 221, k + 222)])
land = surface_mesh("Terrain", pts, faces, silt(True))
for key in terrain.MASKS:
    land.attributes.new(key, "FLOAT", "POINT").data.foreach_set(
        "value", (np.asarray(terrain.raster(key), "f") / 255).ravel()
    )
place(land)
exec((src / "hain/trails.py").read_text())
for key, center, road_mesh in track_sections():
    place(road_mesh, center * 100)
tiers = 0 if "low" in sys.argv else 1 if "medium" in sys.argv else 2
data = json.loads(gzip.decompress((dest / "Kernflecken.json.gz").read_bytes()))
if any(a in sys.argv for a in ("Zufahrt", "Kolonne", "Dienst")):
    exec((src / "hain/convoy.py").read_text())
    works, approach = military(cache / "arrival")
    exec((src / "hain/approach_view.py").read_text())
exec((src / "hain/verge.py").read_text())
for patch_row in banks():
    lod = bank_lod(patch_row, (eye.x, -eye.y), tiers)
    if lod < 3:
        place(tuft(int(patch_row["mesh"][-1]), lod)).matrix_world = matrix(patch_row)
hill_cover()
for row in brush:
    lod = brush_lod_index(row, (eye.x, -eye.y), tiers)
    if lod < 3:
        place(species(row["mesh"][9:], lod)[0]).matrix_world = matrix(row)
from mathutils.geometry import tessellate_polygon

water = backwater()
for pool in read(terrain.ROOT / "water.json"):
    for ring in pool["ringsCm"]:
        poly = [V((x, -y, pool["levelCm"])) for x, y in ring]
        triangles = tessellate_polygon([poly])
        if triangles:
            place(surface_mesh("Backwater", poly, triangles, water))
exec((src / "hain/far_cover.py").read_text())
count = 0
distant = 0
for x, y, i, yaw in data["rows"]:
    t = data["templates"][i]
    distance = hypot(x - eye.x, y + eye.y) / 100
    if "trail" in sys.argv and distance > 115:
        continue
    if distance > data["rangeM"][t["rangeIndex"]][tiers]:
        if distance <= data["farM"][t["rangeIndex"]][tiers]:
            distant += 1
            if (V((x, -y, 0)) - eye).dot(target - eye) > 0:
                ob = place(
                    silhouette(i, tiers),
                    (x, -y, 100 * terrain.height(x / 100, -y / 100)),
                )
                ob.rotation_euler.z = -radians(yaw)
        continue
    a = radians(yaw)
    for name, u, v, s, angle, rank in t["members"]:
        if rank > tiers:
            continue
        X = x + cos(a) * u - sin(a) * v
        Y = -y - sin(a) * u - cos(a) * v
        z = 100 * terrain.height(X / 100, Y / 100)
        if "levelCm" in t:
            z = t["levelCm"] + 2.5
        lod = (
            0
            if distance < 10 or name.startswith("Segel") and distance < 23
            else 1
            if distance < 27
            else 2
        )
        ob = place(species(name, lod)[0], (X, Y, z - 1.6))
        ob.scale = (s / 1000,) * 3
        ob.rotation_euler.z = -radians(yaw + angle)
        count += 1
print("Drawn understory", count, "Distant groups", distant, flush=True)
for band in read(dest / "Nebel.json"):
    u, v, z = local(band["cm"]) / 100
    ground_fog(u, v, z, *(k / 100 for k in band["radiusCm"]), peak=band["peakOpacity"])
exec((src / "hain/haze.py").read_text())
