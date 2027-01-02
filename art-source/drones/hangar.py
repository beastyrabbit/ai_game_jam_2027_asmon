"""Look development. Assemble from project assets in memory, never save over a source."""

import json
import sys
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Vector as V
from mathutils.bvhtree import BVHTree

here = Path(__file__).resolve().parent
sys.dont_write_bytecode = True
sys.path[:0] = [str(here), str(here.parent / "drone")]
import drive_set
import forge as f
import kit
import thrust
from forge import B, C, D, E, G, I, L, O, R, S, T, box, cap, link
from kit import OUT, geo, mesh, quick, scene, shot, stocks
from motion import check_rotors


def check_structure():
    """Catch detached details on the static airframe before attaching imported props."""
    parts = [p for p in geo.pieces if "_spin_" not in p[0]]
    boxes = np.array(
        [[np.min(vs, axis=0), np.max(vs, axis=0)] for _, _, vs, _ in parts]
    )
    trees = [
        BVHTree.FromPolygons(vs, faces, epsilon=0.035) for _, _, vs, faces in parts
    ]
    todo = [0]
    for key in geo.hinges:
        if key.startswith("Shard"):
            todo.append(next(i for i, p in enumerate(parts) if p[0] == key))
    seen = np.zeros(len(trees), bool)
    seen[0] = 1
    while todo:
        i = todo.pop()
        for j in np.nonzero(
            ~seen
            & np.all(
                (boxes[:, 1] >= boxes[i, 0] - 0.05)
                & (boxes[:, 0] <= boxes[i, 1] + 0.05),
                axis=1,
            )
        )[0]:
            if trees[i].overlap(trees[j]):
                seen[j] = 1
                todo.append(j)
    # Each complete module may touch the body but must clear its neighbours.
    for i, (owner, _, _, _) in enumerate(parts):
        if not owner.startswith(("Drive_", "Shard")):
            continue
        for j in np.nonzero(
            np.all(
                (boxes[:i, 1] >= boxes[i, 0]) & (boxes[:i, 0] <= boxes[i, 1]), axis=1
            )
        )[0]:
            other = parts[j][0]
            if other != owner and (
                owner.startswith("Shard") or other.startswith("Drive_")
            ):
                assert not trees[i].overlap(trees[j]), (owner, other)
    assert seen.all(), [(parts[j][:2], boxes[j].mean(0)) for j in np.nonzero(~seen)[0]]


def surface(key, source, tint, rough, metal):
    mat = stocks[source].copy()
    mat.name = "DCH_" + key
    tree = mat.node_tree
    bs = tree.nodes["Principled BSDF"]
    base = bs.inputs["Base Color"]
    mult = tree.nodes.new("ShaderNodeMixRGB")
    mult.blend_type = "MULTIPLY"
    mult.inputs[0].default_value = 1
    mult.inputs[2].default_value = (*tint, 1)
    tree.links.new(base.links[0].from_socket, mult.inputs[1])
    tree.links.new(mult.outputs[0], base)
    for k, val in [("Roughness", rough), ("Metallic", metal)]:
        slot = bs.inputs[k]
        for edge in list(slot.links):
            tree.links.remove(edge)
        slot.default_value = val
    stocks[key] = mat


surface(D, S, (0.27, 0.316, 0.38), 0.39, 0.7)
surface(T, C, (0.154, 0.214, 0.255), 0.37, 0.64)
surface(E, S, (2, 2, 2), 0.36, 0.74)
surface(G, S, (0.065, 0.16, 0.215), 0.134, 0.58)
surface(O, C, (1.35, 0.565, 0.146), 0.54, 0.34)
stocks[I] = stocks[L].copy()
stocks[I].name = "DCH_Ion"
for key, col, power in [(L, (1, 0.398, 0.033, 1), 5.4), (I, (0.23, 0.86, 1, 1), 3.7)]:
    bs = stocks[key].node_tree.nodes["Principled BSDF"]
    bs.inputs["Base Color"].default_value = col
    bs.inputs["Emission Color"].default_value = col
    bs.inputs["Emission Strength"].default_value = power

scene.world.color = (0.32, 0.33, 0.365)
scene.view_settings.exposure = 0.83
scene.cycles.max_bounces = 5
for ob in list(scene.objects):
    if ob.type == "LIGHT":
        bpy.data.objects.remove(ob, do_unlink=True)


def lights(extent, center):
    for ob in list(scene.objects):
        if ob.type == "LIGHT":
            bpy.data.objects.remove(ob, do_unlink=True)
    for xyz, power, w, h, col in [
        ((0.63, 0.4, 1.34), 5.55, 1.19, 0.45, (1, 0.87, 0.71)),
        ((-0.62, -0.89, 0.71), 6.4, 1.08, 0.24, (0.52, 0.72, 1)),
        ((0.76, -0.88, -0.21), 3.4, 0.74, 0.34, (1, 0.57, 0.27)),
        ((-0.26, 1, 0.28), 1.85, 0.64, 0.32, (0.73, 0.85, 1)),
        ((0.24, 0.63, -0.65), 2.27, 0.54, 0.32, (0.88, 0.75, 0.72)),
    ]:
        light = bpy.data.lights.new("Bay", "AREA")
        light.energy = power * extent**2
        light.shape = "RECTANGLE"
        light.color = col
        light.size = w * extent
        light.size_y = h * extent
        obj = bpy.data.objects.new("Panel", light)
        scene.collection.objects.link(obj)
        obj.location = V(center) + V(xyz) * extent
        obj.rotation_euler = V(xyz).to_track_quat("Z", "Y").to_euler()


# x trim, vertical offset and location of rear latch on the existing concept assets.
guns = {
    5: ("Patience", -12, -48),
    1: ("Linie", -6, -45),
    9: ("Meridian", -24, -49),
    10: ("Brennofen", -12, -49),
    4: ("Schleuse", -7, -44),
    3: ("Fernwacht", -11, -52),
}


def trim(obj, cut, num):
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    # The handle, guard and their fasteners are separate islands in the original hull.
    remaining = set(bm.verts)
    discard = []
    while remaining:
        group = {remaining.pop()}
        todo = list(group)
        while todo:
            v = todo.pop()
            for e in v.link_edges:
                u = e.other_vert(v)
                if u in remaining:
                    remaining.remove(u)
                    group.add(u)
                    todo.append(u)
        xyz = np.array([v.co[:] for v in group])
        lo, hi = xyz.min(0), xyz.max(0)
        if (
            (lo[0] >= -8 and hi[0] < 8.2 and hi[2] < 1.6)
            or (num == 10 and (hi[2] > 17 or lo[2] > 14))
            or (num == 3 and lo[2] > 8.30 and hi[0] < 35)
        ):
            discard.extend(group)
    bmesh.ops.delete(bm, geom=discard, context="VERTS")
    result = bmesh.ops.bisect_plane(
        bm,
        geom=list(bm.verts) + list(bm.edges) + list(bm.faces),
        plane_co=(cut, 0, 0),
        plane_no=(1, 0, 0),
        clear_inner=True,
    )
    edges = [
        e
        for e in result["geom_cut"]
        if isinstance(e, bmesh.types.BMEdge) and e.is_boundary
    ]
    if edges:
        bmesh.ops.holes_fill(bm, edges=edges)
    bm.normal_update()
    bm.to_mesh(obj.data)
    bm.free()


def weapon(num, *, study_adapter=True):
    _title, cut, z = guns[num]
    offset = V((0, 0, z))
    with bpy.data.libraries.load(
        str(here.parent / "weapons/arsenal.blend"), link=False
    ) as (source, dest):
        prefix = f"W{num:02}_"
        dest.objects = [
            name
            for name in source.objects
            if (name.startswith(prefix) and not name.endswith("Trigger"))
            or name == "Ammo_" + prefix[:-1]
        ]
    objects = []
    for obj in dest.objects:
        # The stock-mounted spare rounds of Schleuse are left out with the stock.
        if obj.name.endswith("_Feed") and num == 4:
            continue
        if obj.name.endswith("_Hull"):
            trim(obj, cut, num)
        scene.collection.objects.link(obj)
        obj.location = offset
        obj.hide_render = False
        objects.append(obj)
        for mat in obj.data.materials:
            if mat.name.startswith("M_Ammo_"):
                ramp = next(
                    n.color_ramp for n in mat.node_tree.nodes if n.type == "VALTORGB"
                )
                for i, e in enumerate(ramp.elements):
                    e.color = (0.6 + i * 0.55, 0.18 + i * 0.22, 0.013, 1)
            if mat.name.startswith("M_Study_13"):
                s = mat.node_tree.nodes["Principled BSDF"].inputs["Emission Color"]
                for edge in list(s.links):
                    mat.node_tree.links.remove(edge)
                s.default_value = (1, 0.45, 0.04, 1)
    if not study_adapter:
        return objects
    link("shoe", None)
    top = {5: 14.5, 1: 10.4, 9: 13.9, 10: 12, 4: 8, 3: 9}[num] + z
    box(D, (1, 0, (top - 31) * 0.5), (16, 10, -31 - top + 1.6), 0.5)
    box(T, (cut, 0, z + 5), (2, 10.8, 13), 0.44)
    for s in (-1, 1):
        cap(B, cut, 5.51 * s, z + 6, 1.43, 0.68, "Y", 10)
        cap(R, cut, 5.9 * s, z + 6, 0.76, 0.43, "Y", 6)
        f.pipe(
            S, [(-16, 6 * s, -40), (cut - 2, 5 * s, z + 6), (cut, 4 * s, z + 6)], 1.26
        )
    return objects


if __name__ == "__main__":
    targets = {
        "Watchbill": (f.watchbill, 49, 15, 5),
        "Sextant": (f.sextant, 9, 23, None),
    }
    targets["Skim"] = (f.skim, 39, 30, None)
    targets["Towline"] = (f.towline, 50, 18, None)
    if "reverse" in sys.argv:
        targets = {
            "Watchbill": (f.watchbill, 71, -9, 5 if "thrust" in sys.argv else 9),
            "Sextant": (f.sextant, 154, 2, None),
            "Skim": (f.skim, 147, 21, None),
            "Towline": (f.towline, 22, -7, None),
        }
    if "rack" in sys.argv:
        targets = {name: (None, 76, 6, num) for num, (name, _, _) in guns.items()}
    if "fit" in sys.argv:
        targets = {
            name: (f.watchbill, 49, 15, num) for num, (name, _, _) in guns.items()
        }
    if "series" in sys.argv:
        targets = drive_set.studies
    result = {}
    for name, (build, az, el, num) in targets.items():
        if "only" in sys.argv and name not in sys.argv:
            continue
        kit.reset()
        if "series" in sys.argv:
            link("chassis", (0, 0, 0), "root")
        if build:
            if "thrust" in sys.argv:
                build(thrust.drives[build.__name__])
                az, el = thrust.angles[build.__name__][int("reverse" in sys.argv)]
            else:
                build()
        else:
            link("chassis", (0, 0, 0), "root")
            f.cradle()
        count = check_rotors()
        if build:
            check_structure()
        if "detail" in sys.argv:
            group, az, el = thrust.details[build.__name__]
            geo.pieces[:] = [p for p in geo.pieces if p[0] == group]
            check_structure()
            num = None
        props = weapon(num) if num else []
        raw = np.array([v for _, _, vs, _ in geo.pieces for v in vs])
        floor = raw[:, 2].min()
        points, info = mesh(name, max(np.ptp(raw, axis=0)), 0)
        for obj in scene.objects:
            if obj.type != "MESH" or obj in props:
                continue
            layer = obj.data.color_attributes["Wear"].data
            rgba = np.empty((len(layer), 4), "f")
            layer.foreach_get("color", rgba.ravel())
            rgba[:, 0] = np.minimum(rgba[:, 0], 0.36 if "Drive_" in obj.name else 0.61)
            layer.foreach_set("color", rgba.ravel())
        if props:
            for obj in props:
                obj.location.z -= floor
                points = np.vstack(
                    [
                        points,
                        np.array(
                            [tuple(v.co + obj.location) for v in obj.data.vertices]
                        ),
                    ]
                )
            # Imported art uses a common origin. Keep its world pose when parenting.
            shoe = bpy.data.objects[name + "_shoe"]
            for obj in props:
                obj.location -= shoe.location
                obj.parent = shoe
            if count:
                bottom = min(
                    v[2] for key, _, vs, _ in geo.pieces if "_spin_" in key for v in vs
                )
                top = max(
                    v.co.z + obj.location.z + shoe.location.z + floor
                    for obj in props
                    for v in obj.data.vertices
                )
                info["rotor_clearance_cm"] = round(float(bottom - top), 2)
                assert bottom > top, name
            info["weapon"] = guns[num][0]
            info["weapon_triangles"] = sum(
                len(p.vertices) - 2 for obj in props for p in obj.data.polygons
            )
        info.update(
            rotors=count,
            dimensions=np.ptp(points, axis=0).round(2).tolist(),
            total=info["triangles"] + info.get("weapon_triangles", 0),
        )
        if "thrust" in sys.argv and build:
            info["parts"] = list(dict.fromkeys(p[0] for p in geo.pieces))
            info["drives"] = sum(key.startswith("Drive_") for key in info["parts"])
            assert count == 0 and info["drives"] == (
                1 if "detail" in sys.argv else thrust.stations[build.__name__]
            )
        assert info["total"] <= 40000, (name, info["total"])
        result[name] = info
        print(name, info, flush=True)
        if "check" in sys.argv:
            continue
        lights(max(np.ptp(points, axis=0)), (points.max(0) + points.min(0)) * 0.5)
        quality = (1240, 670, 12) if "rack" in sys.argv else (1824, 1220, 20)
        if "reverse" in sys.argv or "detail" in sys.argv:
            quality = (1060, 730, 12)
        if "detail" in sys.argv or "series" in sys.argv:
            quality = (840, 810, 14)
        shot(scene, points, az, el, name, *((814, 510, 4) if quick else quality))
    (
        OUT
        / (
            "fit.json"
            if "fit" in sys.argv
            else "rack.json"
            if "rack" in sys.argv
            else "hangar.json"
        )
    ).write_text(json.dumps(result, indent=2) + "\n")
