"""Read back the actual luminous LOD0 surfaces and test each socket in world space."""

import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import bpy
import fixtures
from check_states import ART, read
from mathutils import Euler, Matrix, Vector
from mathutils.bvhtree import BVHTree


def luminous_surface(path, names):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(path), use_image_search=False, use_anim=False)
    obj = bpy.data.objects.get(path.stem + "_LOD0") or bpy.data.objects[path.stem]
    mesh = obj.data
    slots = {i for i, mat in enumerate(mesh.materials) if mat.name.split(".")[0] in names}
    faces = [list(f.vertices) for f in mesh.polygons if f.material_index in slots]
    if not faces:
        return None
    return BVHTree.FromPolygons([obj.matrix_world @ v.co for v in mesh.vertices], faces)


def check():
    surfaces = {}
    exceptions = {"SM_Hoch_" + name for name in ("Ring", "RingAussen", "Spindel", "Lichtrippe")}
    exceptions.add("SM_Descent_Deckenkranz")
    # These are glowing organic materials and road markings, not lamp lenses.
    excluded = {"M_Blase", "M_Nesthaut", "M_Harzfaden", "M_Eihaut", "M_Markierung"}
    organic = {"SM_Brut_Ei": "M_Eihaut", "SM_Brut_Eigruppe": "M_Eihaut", "SM_Brut_Harzfaeden": "M_Harzfaden"}
    samples = 0
    for path in sorted(ART.glob("*/*.json")):
        data = read(path)
        if not isinstance(data, dict) or "instances" not in data:
            continue
        nest = path.stem == "hoehle"
        extra = {}
        for light in data.get("lights", []):
            if light.get("kind") == "point" and light["source"].startswith("SM_"):
                extra.setdefault(light["ownerIndex"], []).append(light)
        for index, row in enumerate(data["instances"]):
            key = row["mesh"]
            if key in exceptions or (key in organic and not nest):
                continue
            if key not in surfaces:
                files = list(ART.glob("*/" + key + ".fbx"))
                if not files or files[0].parent.name == "graybox":
                    surfaces[key] = None
                else:
                    file = files[0]
                    recipes = read(file.parent / "material.json")
                    names = {m for m, spec in recipes.items() if spec.get("emission")} - excluded
                    if key in organic:
                        names.add(organic[key])
                    raw = file.read_bytes()
                    surfaces[key] = (
                        luminous_surface(file, names)
                        if any(m.encode() + b"\0" in raw for m in names)
                        else None
                    )
            tree = surfaces[key]
            lamps = list(fixtures.sockets(row, in_nest=nest))
            if not tree and not lamps and index not in extra:
                continue
            angles = Euler(tuple(math.radians(v) for v in (row["roll"], -row["pitch"], -row["yaw"])))
            x, y, z = row["cm"]
            scale = Vector(row.get("scale", (1, 1, 1)))
            matrix = Matrix.LocRotScale(Vector((x, -y, z)) / 100, angles, scale)
            for light in extra.get(index, []):
                x, y, z = light["cm"]
                assert key == light["source"]
                lamps.append((key, matrix.inverted() @ (Vector((x, -y, z)) / 100)))
            assert tree and lamps, (key, len(lamps))
            for name, pos, *_ in lamps:
                x, y, z = fixtures.world_cm(row, pos)
                # Blender matrices use float32. At 7 km the next representable step is about 0.5 mm.
                tolerance = 0.001 if key.startswith("SM_Horizon_") else 0.0001
                assert (matrix @ Vector(pos) - Vector((x, -y, z)) / 100).length < tolerance, name
                hit, _, _, distance = tree.find_nearest(pos)
                limit = {"Kerze": 0.026, "Treppenlicht": 0.07, "Flutlicht": 0.43}.get(name, 0.21)
                if key in organic:
                    # Organic light spreads through the shell or the hanging resin.
                    limit = {"Gelege": 0.41, "Harz": 0.46, "Eilicht": 0.32}[name]
                if key.startswith("SM_Horizon_"):
                    # Giant lanterns in the distant skyline, measured in metres.
                    limit = {"Stadtlicht": 4.1, "Grubenschein": 14}.get(name, 4.2)
                assert hit is not None and distance < limit, (key, name, pos, distance)
                samples += 1
    print("Socket checks OK", samples, "sockets on", sum(bool(t) for t in surfaces.values()), "meshes")


check()
