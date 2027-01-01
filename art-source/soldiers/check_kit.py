"""Re-import every part and examine all interchangeable pairs, without keying animations."""

import sys, json, itertools, math
from pathlib import Path
from collections import Counter
import bpy
import numpy as np
from mathutils import Vector as V, Matrix as M
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree
from mathutils.geometry import intersect_ray_tri

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / "lib")]
import spare, portrait, kit, mounts, finish
from check_finish import check_finish
from check_ground import import_fbx, lowest_z, MAX_DEPTH_CM

bones = spare.skeleton()


def posture(turns):
    pose = {}
    for k, (p, _, _, parent) in bones.items():
        local = M.Identity(4)
        for axis, deg in turns.get(k, {}).items():
            pivot = M.Translation(p)
            local = local @ pivot @ M.Rotation(math.radians(deg), 4, axis) @ pivot.inverted()
        pose[k] = pose.get(parent, M.Identity(4)) @ local
    return pose


def aim():
    # Carry the original finger curl into the paired socket frames. Solve both
    # elbows without stretching, in a single static test of the actual rifle.
    pose = posture({"head": {"Z": 35}})
    tr, prop = portrait.grasp(bones)
    gun = kit.PAD @ mounts.BUTT.inverted()
    for side, drop in (("l", -1.5), ("r", 0)):
        suffix = "_" + side
        upper, lower, hand = ["upperarm" + suffix, "lowerarm" + suffix, "hand" + suffix]
        a, b, c = [V(bones[k][0]) for k in (upper, lower, hand)]
        change = gun @ M.Translation((0, 0, drop)) @ prop.inverted()
        for k in tr:
            if k.endswith(suffix) and k.startswith(("hand", "thumb", "index", "middle", "ring", "pinky")):
                pose[k] = change @ tr[k]
        wrist = pose[hand] @ c
        d = wrist - a
        u, v = (b - a).length, (c - b).length
        assert abs(u - v) < d.length < u + v
        pole = V((0, 23, -35) if side == "l" else (0, -0.92, -0.39))
        along = (d.length**2 + u * u - v * v) / (2 * d.length)
        elbow = (
            a
            + d.normalized() * along
            + (pole - pole.project(d)).normalized() * math.sqrt(u * u - along * along)
        )
        for k, x, y, p, q in ((upper, a, b, a, elbow), (lower, b, c, elbow, wrist)):
            rot = (y - x).rotation_difference(q - p).to_matrix().to_4x4()
            pose[k] = M.Translation(p) @ rot @ M.Translation(-x)
    return pose, gun


def samples():
    yield "stand", posture({}), None
    yield (
        "run",
        posture(
            {
                "spine_01": {"Y": 9},
                "thigh_r": {"Y": -40},
                "calf_r": {"Y": 55},
                "thigh_l": {"Y": 23},
                "calf_l": {"Y": 34},
                "upperarm_l": {"Y": -37},
                "lowerarm_l": {"Y": -43},
                "upperarm_r": {"Y": 30},
                "lowerarm_r": {"Y": -48},
            }
        ),
        None,
    )
    yield (
        "dodge",
        posture(
            {
                "spine_02": {"X": 18},
                "head": {"X": -13},
                "thigh_l": {"X": 20, "Y": -25},
                "thigh_r": {"Y": -17},
                "calf_l": {"Y": 34},
                "calf_r": {"Y": 29},
                "upperarm_l": {"X": 20},
                "upperarm_r": {"X": -19},
            }
        ),
        None,
    )
    yield "aim", *aim()
    for name, pitch, hip, knee, arm in [("crouch", 22, -62, 91, -57), ("prone", 80, -8, 15, -127)]:
        turns = {
            "spine_01": {"Y": pitch if name == "crouch" else 9},
            "head": {"Y": -20 if name == "crouch" else -28},
        }
        if name == "prone":
            turns["pelvis"] = {"Y": 90}
        for side in ("_l", "_r"):
            turns["thigh" + side] = {"Y": hip, "X": 10 if side == "_l" else -10}
            turns["calf" + side] = {"Y": knee}
            turns["foot" + side] = {"Y": -hip - knee}
            turns["upperarm" + side] = {"Y": arm}
            turns["lowerarm" + side] = {"Y": -37}
        yield name, posture(turns), None
    # Keep the reach stress test above, then lower the chest onto the ground.
    turns = {"pelvis": {"Y": 90}, "spine_01": {"Y": -1}, "head": {"Y": -27}}
    for side, sign in (("_l", 1), ("_r", -1)):
        turns["thigh" + side] = {"Y": -7, "X": 8 * sign}
        turns["calf" + side] = {"Y": 11}
        turns["foot" + side] = {"Y": 36}
        turns["upperarm" + side] = {"Y": -150, "X": -12 * sign}
        turns["lowerarm" + side] = {"Y": -24}
    yield "resting", posture(turns), None


class Part:
    def __init__(self, obj, slot):
        self.slot = slot
        mesh = obj.data
        mesh.calc_loop_triangles()
        self.v = [obj.matrix_world @ v.co for v in mesh.vertices]
        self.f = [tuple(t.vertices) for t in mesh.loop_triangles]
        self.w = [
            [(obj.vertex_groups[g.group].name, g.weight) for g in v.groups if g.weight > 0]
            for v in mesh.vertices
        ]
        assert all(0 < len(w) <= 4 for w in self.w)
        self.rings = []
        tree = KDTree(len(self.v))
        for i, p in enumerate(self.v):
            tree.insert(p, i)
        tree.balance()
        edges = {tuple(sorted(e.vertices)) for e in mesh.edges}
        for seam, bone, ring, axis, item in kit.seam_rows():
            if slot not in item["parts"]:
                continue

            def matches(point):
                return [i for _, i, _ in tree.find_range(point, 0.002) if self.w[i] == [(bone, 1.0)]]

            for side, owner in enumerate(item["parts"]):
                if owner != slot:
                    continue
                delta = axis * item["depth"][side] * (2 * side - 1)
                # Check both ends of each strip and the edges joining them.
                strip = []
                for point in ring:
                    pairs = [
                        (i, j)
                        for i in matches(point)
                        for j in matches(point + delta)
                        if tuple(sorted((i, j))) in edges
                    ]
                    assert len(pairs) == 1, ("gap", slot, seam, bone, point)
                    i, j = pairs[0]
                    self.rings.extend([(bone, point, [i]), (bone, point + delta, [j])])
                    strip.append((i, j))
                for n, pair in enumerate(strip):
                    assert all(tuple(sorted(edge)) in edges for edge in zip(pair, strip[n - 1])), (
                        "open ring",
                        slot,
                        seam,
                        bone,
                    )

    def move(self, pose):
        self.xyz = [sum((pose[k] @ p * w for k, w in groups), V()) for p, groups in zip(self.v, self.w)]
        for bone, p, hits in self.rings:
            assert all((self.xyz[i] - pose[bone] @ p).length < 0.003 for i in hits), ("gap", bone, p)
        self.tree = BVHTree.FromPolygons(self.xyz, self.f, all_triangles=True)


def check_floor(models, level):
    # Reuse the published joint test and ground limit for all modular meshes.
    scene = bpy.context.scene
    scene.render.fps = 30
    source, _ = import_fbx(HERE.parent / "export/spare/AS_Spare_Fit.fbx")
    clip = source.animation_data.action
    start, end = map(round, clip.frame_range)
    assert end - start == 30
    for arm, obj, buffer in models:
        anim = arm.animation_data_create()
        anim.action = clip
        anim.action_slot = source.animation_data.action_slot
    depth = float("inf")
    for frame in range(2 * (end - start) + 1):
        scene.frame_set(start + frame // 2, subframe=(frame % 2) * 0.5)
        graph = bpy.context.evaluated_depsgraph_get()
        for arm, obj, buffer in models:
            z = lowest_z(obj, graph, buffer)
            assert math.isfinite(z) and z >= -MAX_DEPTH_CM, (level, obj.name, frame / 2, z)
            depth = min(depth, z)
    print("PASS floor", level, len(models) * (frame + 1), round(depth, 5))


def reference(arm):
    # Compare complete transforms including roll, not only joint positions.
    return {
        b.name: (b.parent.name if b.parent else None, tuple(map(tuple, b.matrix_local)))
        for b in arm.data.bones
    }


def check_bounds(name, part):
    boxes = kit.ENVELOPES["slots"][part.slot]
    for v, w in zip(part.v, part.w):
        key = max(w, key=lambda g: g[1])[0].split("_")[0]
        if key in ("pelvis", "spine", "pouch", "strap", "cloth"):
            key = "core"
        if key in ("thumb", "index", "middle", "ring", "pinky"):
            key = "hand"
        low, high = boxes[key]
        for x, a, b in zip((v.x, abs(v.y), v.z), low, high):
            if not a - 0.003 <= x <= b + 0.003:
                raise ValueError((name, key, tuple(v), low, high))


def read(root, meta, level, gear=False):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = 0.01
    parts = {}
    master, _ = import_fbx(HERE.parent / "export/spare/SK_Spare.fbx")
    basis = reference(master)
    models = []
    for name, spec in meta["parts"].items():
        path = root / ("SK_Spare_" + name + (f"_LOD{level}" if level else "") + ".fbx")
        stats = spec["files"][path.name]
        assert path.stat().st_size == stats["bytes"]
        arm, (obj,) = import_fbx(path)
        assert set(arm.data.bones.keys()) == set(bones)
        current = reference(arm)
        assert current == basis, (path.name, "rest pose")
        for model in (obj, arm):
            assert max(abs(x) for row in model.matrix_world - M.Identity(4) for x in row) < 0.0001, (
                path.name,
                "scale or transform",
            )
        materials = [m.name.split(".")[0] for m in obj.data.materials]
        assert materials == spec["materials"], (name, materials, spec["materials"])
        assert set(materials) <= {"M_Spare", "M_Health"}
        check_finish(obj, meta["surface"], name)
        for b in arm.data.bones:
            assert (
                current[b.name][0] == bones[b.name][3]
                and (arm.matrix_world @ b.head_local - V(bones[b.name][0])).length < 0.003
            )
        slot = spec["slot"]
        assert spec["spread_deg"] == {"arms": 0, "legs": 0}, (name, "test non-neutral limb spread separately")
        if slot in kit.SLOTS:
            kind = name.split("_")[0] if spec["hides"] else "Base"
            assert kind in kit.OPTIONS[slot] and spec["weight"] == kit.WEIGHT[kind]
            assert spec["design"] == (kind[1:3] if kind != "Base" else None)
        assert bool(spec["hides"]) == (slot in kit.SLOTS and name != kit.BASE[slot])
        assert spec["seams"] == [k for k, v in kit.SPEC["seams"].items() if slot in v["parts"]]
        if spec["hides"]:
            assert spec["hides"] == [kit.BASE[slot]]
        models.append((arm, obj, np.empty((len(obj.data.vertices), 3), "f")))
        part = Part(obj, slot)
        check_bounds(name, part)
        assert len(part.f) == stats["triangles"], name
        if name.endswith("_Chest"):
            gauge = [
                p
                for p in obj.data.polygons
                if obj.data.materials[p.material_index].name.split(".")[0] == "M_Health"
            ]
            assert gauge and all(
                abs(
                    (part.v[obj.data.loops[i].vertex_index].z - 127) / 16
                    - obj.data.uv_layers.active.data[i].uv.x
                )
                < 0.001
                for p in gauge
                for i in p.loop_indices
            )
        if slot in kit.SLOTS or gear:
            parts[name] = part
    assert len(parts) == sum(map(len, kit.OPTIONS.values())) + (2 if gear else 0)
    check_floor(models, level)
    return parts


def overlaps(a, b, pose):
    # There is designed overlap between the lining and outer joint guards.
    # Check the actual line of intersection, not the triangle centres.
    hits = a.tree.overlap(b.tree)
    if not hits:
        return 0, Counter()
    slots = {a.slot, b.slot}
    centers = [
        (pose[k] @ V(bones[k][0]), radius)
        for k, radius in (
            [("spine_01", 23)]
            if slots == {"Chest", "Legs"}
            else [(f"lowerarm_{s}", 12) for s in "lr"]
            if slots == {"Chest", "Gloves"}
            else [(f"calf_{s}", 16) for s in "lr"]
            if slots == {"Boots", "Legs"}
            else []
        )
    ]
    alerts = Counter()
    for i, j in hits:
        tri = [[obj.xyz[t] for t in obj.f[index]] for obj, index in ((a, i), (b, j))]

        def outside():
            if slots == {"Chest", "Helmet"}:
                # The only acceptable neck overlap involves the cloth insert.
                for part, idx in ((a, i), (b, j)):
                    if all(all(k.startswith("neck_") for k, _ in part.w[t]) for t in part.f[idx]):
                        inv = pose["neck_02"].inverted()
                        return any(
                            (inv @ part.xyz[t]).xy.length > kit.ENVELOPES["soft_neck_radius"]
                            for t in part.f[idx]
                        )
                return True
            if not centers:
                return True
            if any(all((v - c).length < r for v in face) for c, r in centers for face in tri):
                return False
            for face, edges in (tri, tri[::-1]):
                for h in range(3):
                    d = edges[h] - edges[h - 1]
                    hit = intersect_ray_tri(*face, d, edges[h - 1], True)
                    if hit is None or (hit - edges[h - 1]).length > d.length + 0.001:
                        continue
                    if not any((hit - c).length < r for c, r in centers):
                        return True
            return False

        if outside():

            def label(obj, idx):
                return max(obj.w[obj.f[idx][0]], key=lambda t: t[1])[0]

            alerts[(label(a, i), label(b, j))] += 1
    return len(hits), alerts


def check_switches(path, meta):
    bpy.ops.wm.open_mainfile(filepath=str(path))
    scene = bpy.context.scene
    arm = scene.objects["Armature"]
    assert set(arm.data.bones.keys()) == set(bones)
    packed = [img for img in bpy.data.images if img.packed_file]
    assert len(packed) == 3 and all(tuple(img.size) == (finish.SIZE * 4,) * 2 for img in packed)
    assert meta["surface"] == finish.LAYOUT
    assert meta["tints_linear"] == {k: list(v) for k, v in finish.TINTS.items()}
    for name, socket in meta["ue_reference_sockets"].items():
        marker = scene.objects[name]
        assert marker.parent == arm and marker.parent_bone == socket["bone"]
        x, y, z = marker.matrix_world.translation
        assert (V((x, -y, z)) - V(socket["position_cm"])).length < 0.001
    assert meta["choices"] == list(kit.SETS)
    assert meta["slot_choices"] == {s: list(v) for s, v in kit.OPTIONS.items()}
    assert meta["mixed_tints_linear"] == {s: list(v) for s, v in finish.MIXED.items()}
    assert meta["emission_linear"] == {s: list(v) for s, v in finish.EMISSION.items()}
    for code in itertools.product(*(range(len(kit.OPTIONS[s])) for s in kit.SLOTS)):
        expected = set()
        for state, slot in zip(code, kit.SLOTS):
            arm[slot] = state
            expected.add(kit.BASE[slot] if not state else kit.OPTIONS[slot][state] + "_" + slot)
        arm.update_tag()
        bpy.context.view_layer.update()
        for attr in ("hide_render", "hide_viewport"):
            actual = {obj.name for obj in scene.objects if obj.type == "MESH" and not getattr(obj, attr)}
            assert actual == expected, (code, attr, actual)
    for slot in ("Pouches", "Holster"):
        arm[slot] = 1
        arm.update_tag()
        bpy.context.view_layer.update()
        assert not scene.objects["Gear_" + slot].hide_render
    print("PASS", math.prod(map(len, kit.OPTIONS.values())), "outfits and both gear switches")


def check_mixed_levels(levels):
    # The five parts of the trial outfit and the five parts of the starter suit
    # can change detail independently. Include both directions of every switch.
    pairs = [
        (x, y) for x, y in itertools.combinations(levels[0], 2) if levels[0][x].slot != levels[0][y].slot
    ]
    tested = 0
    for name, pose, _ in samples():
        for level in levels:
            for part in level.values():
                part.move(pose)
        for i, j in itertools.permutations(range(len(levels)), 2):
            for x, y in pairs:
                _, alerts = overlaps(levels[i][x], levels[j][y], pose)
                assert not alerts, (name, x, i, y, j, alerts)
                tested += 1
    print("PASS mixed detail levels", tested, flush=True)


def run(root, output, blend):
    meta = json.loads((root / "sizes.json").read_text())
    assert meta["interfaces"] == kit.SPEC and meta["envelopes"] == kit.ENVELOPES
    chain = kit.ENVELOPES["neck_chain"]
    assert all(bones[b][3] == a for a, b in zip(chain, chain[1:]))
    assert meta["skeleton"] == dict(
        bones=len(bones), root="root", scale=1, neck_centers_cm={k: list(bones[k][0]) for k in chain}
    )
    for name, spec in meta["parts"].items():
        assert json.loads((root / f"SK_Spare_{name}.json").read_text()) == spec, name
    assert {p.stem[9:] for p in root.glob("SK_Spare_*.json")} == set(meta["parts"])
    check_switches(blend, meta)
    report = {}
    trial = set(kit.outfit(kit.TRIAL)) | set(kit.outfit("11111"))
    assert len(trial) == 2 * len(kit.SLOTS)
    levels = []
    for level in range(4):
        parts = read(root, meta, level)
        levels.append({k: parts[k] for k in sorted(trial)})
        for name, pose, gun in samples():
            for part in parts.values():
                part.move(pose)
            if gun:
                _, objects = import_fbx(HERE.parent / "export/rifle/SK_Rifle.fbx")
                for obj in objects:
                    obj.matrix_world = gun @ obj.matrix_world
                    rifle = Part(obj, "Rifle")
                    rifle.move({k: M.Identity(4) for groups in rifle.w for k, _ in groups})
                    parts[obj.name.split(".")[0]] = rifle
            row = {}
            for (x, a), (y, b) in itertools.combinations(parts.items(), 2):
                if a.slot == b.slot:
                    continue
                total, alerts = overlaps(a, b, pose)
                if total:
                    row[x + "/" + y] = {"hits": total, "outside": {"/".join(k): v for k, v in alerts.items()}}
            report[f"{level}/{name}"] = row
            print(
                "CONTACT",
                level,
                name,
                [(k, v["outside"]) for k, v in row.items() if v["outside"]],
                flush=True,
            )
            parts = {k: v for k, v in parts.items() if v.slot != "Rifle"}
    output.write_text(json.dumps(report, indent=2) + "\n")
    failures = [(case, k) for case, row in report.items() for k, v in row.items() if v["outside"]]
    if failures:
        raise ValueError(f"Overlaps outside joint zones: {failures}")
    check_mixed_levels(levels)
    print("PASS rings, weights and skeleton. No contacts outside joint zones.")


if __name__ == "__main__":
    run(*[Path(s).resolve() for s in sys.argv[sys.argv.index("--") + 1 :]])
