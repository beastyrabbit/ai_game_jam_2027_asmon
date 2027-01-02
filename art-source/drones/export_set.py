"""Write a modular skeletal follower set for Unreal. Run with Blender in the project."""

import json
import sys
from math import cos, pi, sin
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix as M
from mathutils import Vector as V

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parent / "lib"), str(here.parent / "drone")]
sys.dont_write_bytecode = True
import blkit as bk
import delivery
import flight
import hangar as h
import rigkit
from kit import geo, mesh, reset, scene
from studies import OUT, shot

plan = flight.select(sys.argv)
pilot = plan is flight.airframe
prefix = "WB" if pilot else plan.prefix
title = "Watchbill" if pilot else plan.title
extent = 181 if pilot else plan.extent
scene.unit_settings.system = "METRIC"
scene.unit_settings.scale_length = 0.01
scene.unit_settings.length_unit = "CENTIMETERS"
scene.render.fps = 30


def select(objs):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]


def join(objects, name):
    select(objects)
    if len(objects) > 1:
        bpy.ops.object.join()
    obj = objects[0]
    obj.name = name
    bpy.ops.object.material_slot_remove_unused()
    return obj


def skin(o, key):
    o.data.transform(o.matrix_basis)
    o.matrix_basis = M.Identity(4)
    o.vertex_groups.clear()
    o.vertex_groups.new(name=key).add(list(range(len(o.data.vertices))), 1, "REPLACE")
    o.data.uv_layers.active.name = "Stock"
    colors = o.data.color_attributes.get("Wear")
    if colors:
        a = np.empty((len(colors.data), 4), "f")
        colors.data.foreach_get("color", a.ravel())
        a[:, 0] = np.minimum(a[:, 0], 0.36 if key.startswith("Drive") else 0.61)
        colors.data.foreach_set("color", a.ravel())
    else:
        o.data.color_attributes.new(name="Wear", type="FLOAT_COLOR", domain="POINT")
    return o


def group_meshes():
    reset()
    plan.assemble()
    props = h.weapon(5, study_adapter=False) if pilot else []
    _pts, _info = mesh(prefix, extent, 0, extent)
    assert abs(bpy.data.objects[prefix + "_chassis"].location.z - plan.datum) < 0.005
    bones = {
        k: ((V(p) + V((0, 0, plan.datum))).to_tuple() if parent else (0, 0, 0), parent)
        for k, (p, parent) in geo.hinges.items()
    }
    # Avoid a connected child on FBX import. The chassis must translate independently.
    rig = rigkit.armature(
        {
            key: (
                V(p),
                V(p) + V((0, 0, 2) if parent else (0, 2, 0)),
                V((1, 0, 0)),
                parent,
            )
            for key, (p, parent) in bones.items()
        }
    )
    grouped = {slot: [] for slot in plan.parts}
    for key in bones:
        if key in ("root", "payload"):
            continue
        obj = bpy.data.objects[prefix + "_" + key]
        grouped[plan.slot(key)].append(skin(obj, key))
    for obj in props:
        obj.location.z += plan.datum
        if obj.name.startswith("Ammo_"):
            obj.data.materials[0] = h.stocks[h.L]
        if bk.tris(obj) > 1000:
            delivery.decimate(obj, int(0.62 * bk.tris(obj)))
        grouped["Weapon"].append(skin(obj, "payload"))
    return rig, bones, grouped


def bounds(obj):
    pts = np.array([v.co[:] for v in obj.data.vertices])
    return np.array([pts.min(0), pts.max(0)]).round(4).tolist()


def low_meshes():
    geo.pieces.clear()
    plan.low()
    mesh("Low", extent, 0, extent)
    assert abs(bpy.data.objects["Low_chassis"].location.z - plan.datum) < 0.005
    groups = {slot: [] for slot in plan.parts}
    for key in geo.hinges:
        if key != "root":
            groups[plan.slot(key)].append(skin(bpy.data.objects["Low_" + key], key))
    return groups


def export(rig, grouped):
    lods = {}
    for i, ratio in enumerate((1, 0.38, 1)):
        if i == 2:
            grouped = low_meshes()
        level = {}
        for slot, items in grouped.items():
            objs = []
            for original in items:
                obj = original.copy()
                obj.data = original.data.copy()
                scene.collection.objects.link(obj)
                if i == 1:
                    weight = 0.36 if pilot and slot == "Drive" else ratio
                    delivery.decimate(obj, max(16, round(bk.tris(obj) * weight)))
                    obj.data.validate()
                objs.append(obj)
            name = prefix + "_" + slot
            model = join(objs, name)
            rigkit.bind(model, rig)
            file = f"SK_{name}_LOD{i}.fbx"
            delivery.fbx(str(OUT / file), [rig, model], {"MESH", "ARMATURE"})
            level[slot] = {
                "file": file,
                "triangles": bk.tris(model),
                "bounds_cm": bounds(model),
                "materials": [m.name for m in model.data.materials],
            }
            bpy.data.objects.remove(model, do_unlink=True)
        total = sum(v["triangles"] for v in level.values())
        print("LOD", i, total, flush=True)
        assert total <= 40000 and (i == 0 or total < lods[f"LOD{i - 1}"]["triangles"])
        lods[f"LOD{i}"] = {"triangles": total, "parts": level}
    return lods


def traffic(empty=False):
    reset()
    plan.empty() if empty else plan.far()
    _pts, _ = mesh("Traffic", extent, 0, extent)
    obj = bpy.data.objects["Traffic_chassis"]
    obj.data.transform(M.Translation((0, 0, plan.datum + (34 if pilot else plan.lift))))
    obj.location = (0, 0, 0)
    return write_sky(obj, f"SM_{prefix}_Sky" + ("_Empty" if empty else "") + ".fbx")


def write_sky(obj, file):
    # The distant pass uses a single vertex-colour material across the whole craft.
    palette = {
        h.T: (0.08, 0.12, 0.15, 0),
        h.C: (0.57, 0.45, 0.32, 0),
        h.L: (1, 0.41, 0.035, 1),
        h.D: (0.038, 0.047, 0.061, 0),
        h.S: (0.2, 0.23, 0.26, 0),
        h.B: (0.54, 0.31, 0.085, 0),
        h.O: (0.68, 0.32, 0.065, 0),
        h.I: (0.23, 0.86, 1, 1),
        h.G: (0.02, 0.06, 0.08, 0),
        h.R: (0.016, 0.02, 0.022, 0),
        h.E: (0.37, 0.42, 0.48, 0),
        geo.P: (0.29, 0.033, 0.018, 0),
    }
    colors = obj.data.color_attributes["Wear"]
    colors.name = "SkyColor"
    for face in obj.data.polygons:
        material = obj.data.materials[face.material_index]
        key = next(k for k in palette if h.stocks[k] == material)
        for v in face.vertices:
            colors.data[v].color = palette[key]
    obj.data.materials.clear()
    obj.data.materials.append(
        bpy.data.materials.get("M_DCH_Sky") or bpy.data.materials.new("M_DCH_Sky")
    )
    delivery.fbx(str(OUT / file), [obj], {"MESH"})
    return {"file": file, "triangles": bk.tris(obj), "bounds_cm": bounds(obj)}


def reel(rig, actions):
    # A stationary test pad makes vertical travel and joint clearance easy to see.
    bpy.ops.mesh.primitive_plane_add(size=6000, location=(0, 0, -0.08))
    ground = bpy.data.materials.new("Pad")
    ground.use_nodes = True
    shader = ground.node_tree.nodes["Principled BSDF"]
    shader.inputs["Base Color"].default_value = (0.028, 0.043, 0.061, 1)
    shader.inputs["Roughness"].default_value = 0.57
    bpy.context.object.data.materials.append(ground)
    for r, w in ((97, 0.64), (119, 0.25)):
        bpy.ops.mesh.primitive_torus_add(
            major_radius=r,
            minor_radius=w,
            major_segments=100,
            minor_segments=6,
            location=(0, 0, -0.12),
        )
        bpy.context.object.data.materials.append(h.stocks[h.B])
    h.lights(200, (0, 0, 85))
    scene.render.film_transparent = False
    scene.render.resolution_x = 620
    scene.render.resolution_y = 442
    scene.cycles.samples = 2
    scene.cycles.max_bounces = 2
    scene.render.use_persistent_data = True
    cam = scene.camera
    cam.data.ortho_scale = 280
    frame = 0
    for name in ("Takeoff", "Hover", "Bank", "Brake", "Land"):
        rigkit.play(rig, actions[name])
        for i in range(0, plan.clips[name], 2):
            frame += 1
            if "sample" in sys.argv and frame not in (1, 18, 40, 75, 100, 141):
                continue
            if (OUT / f"{frame:03}.png").exists():
                continue
            angle = 1.04 - 0.6 * sin(pi * (frame - 1) / 141) ** 2
            view = V((cos(angle), sin(angle), 0.29)).normalized()
            cam.location = V((0, 0, 74)) + view * 750
            cam.rotation_euler = view.to_track_quat("Z", "Y").to_euler()
            scene.frame_set(i)
            scene.render.filepath = str(OUT / f"{frame:03}.png")
            bpy.ops.render.render(write_still=True)


def pictures(rig, grouped, actions):
    for objs in grouped.values():
        for o in objs:
            rigkit.bind(o, rig)
    if "reel" in sys.argv:
        reel(rig, actions)
        return
    for label, clip, idx, az, el in [
        ("Park", "Land", 60, 47, 10),
        ("Flight", "Hover", 0, 54, 10),
        ("Brake", "Brake", 21, 36, -11),
        ("Bank", "Bank", 30, 131, 12),
    ]:
        if "portrait" in sys.argv:
            if label != "Flight":
                continue
            az, el = plan.angle
        rigkit.play(rig, actions[clip])
        scene.frame_set(idx)
        graph = bpy.context.evaluated_depsgraph_get()
        points = np.array(
            [
                tuple(v.co)
                for objs in grouped.values()
                for o in objs
                for v in o.evaluated_get(graph).data.vertices
            ]
        )
        h.lights(extent, (points.max(0) + points.min(0)) * 0.5)
        shot(
            scene,
            points,
            az,
            el,
            label,
            *((760, 540, 5) if "quick" in sys.argv else (1480, 1000, 14)),
        )


def main():
    rig, bones, grouped = group_meshes()
    actions = {}
    report = {
        "schema": 1,
        "plan": "D12" if pilot else plan.code,
        "name": title,
        "units": "cm",
        "forward": "+X",
        "up": "+Z",
        "fps": 30,
        "leader": "Frame",
        "attachments": [
            {
                "slot": slot,
                "id": part,
                "bones": [k for k in bones if k != "root" and plan.slot(k) == slot],
            }
            for slot, part in plan.parts.items()
        ],
        "hinges_cm": bones,
        "clips": {},
    }
    if "pictures" not in sys.argv:
        report["lods"] = export(rig, grouped)
    if hasattr(plan, "reuse") and "pictures" not in sys.argv:
        source = OUT.parent / plan.reuse / (plan.reuse + ".json")
        shared = json.loads(source.read_text())
        assert shared["hinges_cm"] == json.loads(json.dumps(bones))
        report["skeleton_from"] = f"../{plan.reuse}/{plan.reuse}.json"
        for name, clip in shared["clips"].items():
            report["clips"][name] = {**clip, "file": f"../{plan.reuse}/" + clip["file"]}
    for name, n in flight.airframe.clips.items():
        if name in report["clips"]:
            continue
        key = prefix + "_" + name
        act = rigkit.action(
            rig,
            key,
            [plan.pose(name, i / n, bones) for i in range(n + 1)],
            name in ("Hover", "Bank"),
            complete=True,
        )
        actions[name] = act
        if "pictures" not in sys.argv:
            rigkit.export_action(rig, act, str(OUT / f"AS_{key}.fbx"))
        report["clips"][name] = {
            "file": f"AS_{key}.fbx",
            "frames": n + 1,
            "loop": name in ("Hover", "Bank"),
        }
    if "pictures" in sys.argv:
        pictures(rig, grouped, actions)
        return
    report["collision"] = {
        "mode": "query_only",
        "center_space": "offset_from_joint_in_rest_model_axes",
        "size_space": "full_extents_in_rest_model_axes",
        "traffic": "none",
        "boxes": [
            {"bone": k, "center_cm": mid, "size_cm": size}
            for k, mid, size in (
                plan.boxes(bones)
                if not pilot
                else [
                    ("chassis", [0, 0, 0], [138, 37, 29]),
                    ("brow", [3, 0, -1], [21, 23, 15]),
                    ("swivel", [0, 0, -9], [21, 19, 17]),
                    ("payload", [31.5, 0, -15], [90, 17, 34]),
                ]
                + [(k, [0, 0, -29], [6, 6, 58]) for k in bones if k.startswith("strut")]
                + [(k, [0, 0, 0], [28, 46, 27]) for k in bones if k.startswith("Drive")]
            )
        ],
    }
    report["sky"] = traffic()
    if hasattr(plan, "empty"):
        report["sky_empty"] = traffic(True)
    report["fbx_bytes"] = {p.name: p.stat().st_size for p in sorted(OUT.glob("*.fbx"))}
    print("FBX", sum(report["fbx_bytes"].values()))
    (OUT / (title + ".json")).write_text(json.dumps(report, indent=2) + "\n")


if __name__ == "__main__":
    main()
