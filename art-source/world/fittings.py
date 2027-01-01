"""Static deck additions, in the same coordinates as the existing placement list."""

from pathlib import Path

WALL = "SM_Landing_Schutzwand"
BASE = "SM_Landing_Brust"
ROCK = "SM_Landing_Geroell"
PARTS = {
    WALL,
    WALL + "07",
    WALL + "09",
    ROCK,
    *(BASE + k for k in ("Salt", "Rust", "Base", "Beacon")),
    "SM_Landing_Deck",
    "SM_Landing_Bodenlicht",
    "SM_Cult_Kiste",
    "SM_Cult_Kabel",
    "SM_Cult_Gelenkfuss",
}


def place(data):
    rows = data["instances"]
    for row in rows:
        if row["mesh"] == WALL:
            row["mesh"] += {-2800: "07", -2000: "09"}.get(row["cm"][0], "")
    if any(row["mesh"] == ROCK for row in rows):
        return

    def add(key, cm, zone, yaw=0, scale=(1, 1, 1)):
        rows.append(
            {"mesh": key, "cm": cm, "zone": zone, "yaw": yaw, "pitch": 0, "roll": 0, "scale": list(scale)}
        )

    for i, x in enumerate((-2964, -2800, -2638, -2390, -2145)):
        add(ROCK, [x, -19112, 800.5], "aussen_deck", -i * 37, (0.29, 0.21, 0.23))
    for i in range(14):
        x = round((i - 6.5) * 1200 / 14, 5)
        add(BASE + "Base", [x, 2390, 2400], "aussen_dach")
        add(
            BASE + ("Rust" if i in (0, 4, 9, 13) else "Salt"),
            [x, 2392, 2433.25],
            "aussen_dach",
            -180,
            (12 / 14 / 0.86, 0.93, 1),
        )
        if i in (1, 5, 8, 12):
            add(BASE + "Beacon", [x, 2392, 2500], "aussen_dach")
    limits = data.setdefault("lodDistanceCm", {})
    for k in sorted(PARTS):
        limits.setdefault(k, [420, 1100] if k.startswith(BASE) else [620, 1550])


def preview(root, used, parts):
    """Use only the delivered LOD0, ignoring FBX preview materials and collision objects."""
    import bpy
    from reference import coating

    mats = coating.materials(root / "beschlaege")
    for key in sorted(used & PARTS):
        folder = "cult" if key.startswith("SM_Cult") else "landing"
        file = Path(root, folder, key + ".fbx")
        previous = parts.get(WALL if key.startswith(WALL) else key)
        boxes = previous[1] if previous else []
        bpy.ops.object.select_all(action="DESELECT")
        before = set(bpy.data.objects)
        bpy.ops.import_scene.fbx(filepath=str(file), use_image_search=False, use_anim=False)
        made = set(bpy.data.objects) - before
        lod = next(obj for obj in made if obj.name == key + "_LOD0")
        mesh = lod.data
        mesh.transform(lod.matrix_world)
        for i, m in enumerate(mesh.materials):
            mesh.materials[i] = mats[m.name.split(".")[0].removeprefix("Ref_")]
        for obj in made:
            bpy.data.objects.remove(obj, do_unlink=True)
        parts[key] = (bpy.data.objects.new(key + "_detail", mesh), boxes)


def sleeve(data):
    key = "SM_Descent_Pfeilerblende"
    if any(row["mesh"] == key for row in data["instances"]):
        return
    for x in (-5400, -6600):
        for side in (-1, 1):
            data["instances"].append(
                {
                    "mesh": key,
                    "cm": [x, 225 * side, -600],
                    "zone": "nest1_schleuse",
                    "yaw": 0 if side == 1 else 180,
                    "pitch": 0,
                    "roll": 0,
                }
            )
    data.setdefault("lodDistanceCm", {})[key] = [610, 1350]


def sluice(data):
    key = "SM_Descent_Schleusenrippe"
    if any(row["mesh"] == key for row in data["instances"]):
        sleeve(data)
        return
    for side in (-1, 1):
        for i in range(6):
            data["instances"].append(
                {
                    "mesh": key,
                    "cm": [-5350 - 300 * i, 250 * side, -600],
                    "zone": "nest1_schleuse",
                    "yaw": 0 if side == 1 else 180,
                    "pitch": 0,
                    "roll": 0,
                }
            )
    data.setdefault("lodDistanceCm", {})[key] = [580, 1340]

    sleeve(data)
