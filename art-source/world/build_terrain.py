"""Blender export and round trip of tiled core terrain. Run via reference/run.sh."""

import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import bpy
import common
import numpy as np
from landform import POOLS, fork, mountains, tile, tiles, water
from terrain import MASKS, ROOT, image_name

MATERIALS = {
    "M_MireGround": ([0.038, 0.046, 0.016], 0.93),
    "M_MireWater": ([0.022, 0.052, 0.059], 0.26),
    "M_MireFoothills": ([0.033, 0.048, 0.067], 0.96),
}


def materials():
    common.write_json(
        ROOT / "material.json",
        {
            k: {"colorLinear": v, "roughness": r, "metallic": 0, "emission": 0}
            for k, (v, r) in MATERIALS.items()
        },
    )
    common.write_json(
        ROOT / "masks.json",
        {
            "coverFunction": "cover.hlsl",
            "images": [image_name(k) for k in MASKS],
            "sRGB": False,
            "uv": 0,
            "address": "clamp",
            "floorCm": 164,
            "mossCm": 72,
            "roughnessDryWet": [0.93, 0.54],
            "bankCoat": 0.18,
            "coverRGB": image_name("cover"),
            "channels": ["wet", "rock", "grass"],
            "specularDryWet": [0.065, 0.33],
            "soilMultiply": [0.64, 0.77, 0.41],
            "rockCm": 340,
            "linearTint": {
                "litter": [0.84, 0.63, 0.46],
                "mud": [0.42, 0.32, 0.28],
                "moss": [1.05, 1.17, 0.33],
                "path": [0.42, 0.32, 0.28],
                "wet": [0.48, 0.55, 0.57],
            },
        },
    )


def build():
    common.reset()
    details = {}
    scene = {
        "instances": [],
        "nonBlocking": [],
        "collision": "LOD0, UseComplexAsSimple",
        "lodDistanceCm": {},
    }

    def export(tag, levels, center, material, solid):
        name = "SM_Terrain_" + tag
        path = ROOT / (name + ".fbx")
        x, y = center
        objects = []
        color, rough = MATERIALS[material]
        mat = common.material(material, color, rough)
        for verts, faces in levels:
            ob = common.mesh_object(
                "Ground", [(a - x, b - y, z) for a, b, z in verts], faces, [mat]
            )
            mesh = ob.data
            mesh.polygons.foreach_set("use_smooth", np.ones(len(faces), bool))
            if material == "M_MireGround":
                uv = np.array(
                    [((a + 221) / 442, (b + 521) / 842) for a, b, _ in verts], "f"
                )
                mesh.uv_layers.new(name="Ground").data.foreach_set(
                    "uv", uv[np.asarray(faces)].ravel()
                )
            objects.append(ob)
        size = common.export_fbx(str(path), name, objects, [])
        details[tag] = {
            "dreiecke": [len(f) for v, f in levels],
            "kollision": 0,
            "bytes": size,
        }
        scene["instances"].append(
            {
                "mesh": name,
                "zone": "terrain",
                "cm": [100 * x, -100 * y, 0],
                "pitch": 0,
                "roll": 0,
                "yaw": 0,
                "useUCX": solid,
            }
        )
        if not solid:
            scene["nonBlocking"].append(name)
        scene["lodDistanceCm"][name] = [16500, 32000] if solid else [42000, 96000]
        for ob in objects:
            bpy.data.objects.remove(ob, do_unlink=True)
        print(name, size, flush=True)

    for tag, b in tiles():
        export(
            tag,
            [tile(b, lod) for lod in range(3)],
            (b[0] + 55, b[1] + 60),
            "M_MireGround",
            True,
        )
    export("Fork", [fork(lod) for lod in range(3)], (-58, 160), "M_MireGround", False)
    export(
        "Foothills",
        [mountains(lod) for lod in range(3)],
        (0, 0),
        "M_MireFoothills",
        False,
    )
    bodies = []
    vertices = []
    tris = []
    for p in POOLS:
        v, f, spec = water(p)
        n = len(vertices)
        tris.extend(tuple(i + n for i in t) for t in f)
        vertices.extend(v)
        bodies.append(spec)
    export("Water", [(vertices, tris)], (0, -260), "M_MireWater", False)
    common.write_json(ROOT / "water.json", bodies)
    common.write_json(ROOT / "szene.json", scene)
    common.write_json(ROOT / "teile.json", scene["instances"])
    materials()
    common.write_json(
        Path(common.NOTES) / "messwerte-terrain.json",
        {"teile": details, "bytes": sum(r["bytes"] for r in details.values())},
    )
    print("FBX bytes", sum(r["bytes"] for r in details.values()))


def check():
    common.reset()
    tiles_by_key = dict(tiles())
    report = json.loads((Path(common.NOTES) / "messwerte-terrain.json").read_text())
    for tag, row in report["teile"].items():
        name = "SM_Terrain_" + tag
        path = ROOT / (name + ".fbx")
        assert path.stat().st_size == row["bytes"]
        bpy.ops.import_scene.fbx(
            filepath=str(path), use_anim=False, use_image_search=False
        )
        objects = sorted(
            (o for o in bpy.context.scene.objects if o.type == "MESH"),
            key=lambda o: o.name,
        )
        assert [common.triangles(o) for o in objects] == row["dreiecke"]
        if tag in tiles_by_key:
            b = tiles_by_key[tag]
            for i, ob in enumerate(objects):
                v, f = tile(b, i)
                assert ob.name == f"{name}_LOD{i}" and len(ob.data.uv_layers) == 1
                xyz = np.empty(len(v) * 3, "f")
                ob.data.vertices.foreach_get("co", xyz)
                expected = np.array(v) - [b[0] + 55, b[1] + 60, 0]
                assert (
                    np.max(
                        np.abs(
                            xyz.reshape(-1, 3) * ob.matrix_world.to_scale()[0]
                            - expected
                        )
                    )
                    < 0.00002
                )
                indices = np.empty(len(f) * 3, "i")
                ob.data.loops.foreach_get("vertex_index", indices)
                assert np.array_equal(indices, np.asarray(f).ravel())
        bpy.ops.object.select_all(action="SELECT")
        bpy.ops.object.delete()
    print("FBX OK", len(report["teile"]))


if __name__ == "__main__":
    if "materials" in sys.argv:
        materials()
    elif "check" not in sys.argv:
        build()
    check()
