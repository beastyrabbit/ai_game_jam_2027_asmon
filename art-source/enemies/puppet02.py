"""Shared marsh-folk rig. Bake complete takes at 30 Hz."""

from pathlib import Path
import sys
import bpy
import numpy as np

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here))
from workshop import A, X, Y, Z, unit, interp, pi, sin, cos
from gesture import aim, point, clips
from motion import about, trans, ypr, curve
import blkit as bk

sides = [(1, "r"), (-1, "l")]
grip = A([69.0, 48.0, 70.0])
can = A([-6.0, 38.0, 144.0])
lamp = dict(
    bone="capsule",
    type="point",
    rest_position_cm=[-23, 33, 138],
    color_srgb=[255, 153, 49],
    intensity_lm=375,
    attenuation_radius_cm=115,
    source_radius_cm=4,
    inverse_squared=True,
    disable_on_break=True,
)
socket = grip + unit(A([0.105, 0.085, 1])) * 14 + Y * 9.7


def route(end=socket, flow=0, action=0):
    route = [
        can - Z * 22.3 + Y * 9,
        [-4, 53, 119],
        [9, 57, 110],
        [25, 60, 96],
        [43, 62, 81],
        [58, 65, 73],
        [67, 65, 76],
        socket + Y * 5,
        socket,
    ]
    line = interp(route, np.linspace(0, 1, 65))[::4]
    t = np.linspace(0, 1, 17)
    line += (end - socket) * (0.5 - 0.5 * np.cos(pi * t))[:, None]
    line += (np.sin(pi * t) ** 2)[:, None] * A(
        [-1 * action, flow + 10 * action, flow * 0.7 + 29 * action]
    )
    return line


rest = route()


def arm(s):
    return A(
        [[13, 30, 109], [33, 37, 93], [58, 43, 69]]
        if s > 0
        else [[4, -29, 117], [5, -44, 99], [34, -41, 84]],
        float,
    )


def leg(s):
    return A(
        [
            [-10, 18.5 * s, 64],
            [5 if s > 0 else 15, 26 * s, 41],
            [-17 if s > 0 else -4, 33 * s, 13],
        ],
        float,
    )


def eye(s):
    return A([48.17, 1 + 12.43 * s, 118.12])


def skeleton():
    sk = {}

    def add(k, p, parent, end=None):
        p = A(p, float)
        sk[k] = (p, p + X * 3 if end is None else end, Z, parent)

    add("root", [0, 0, 0], None)
    add("pelvis", [-9, 0, 62], "root")
    add("chest", [-5, 0, 73], "pelvis")
    add("head", [23, 0, 116], "chest")
    add("throat", [32, 0, 108], "head")
    add("gear", grip, "chest")
    add("breech", grip + Z * 10, "gear")
    add("capsule", can, "chest")
    add("apron", [13, 0, 71], "chest")
    for s, tag in sides:
        add("lid_" + tag, eye(s), "head")
        for keys, parent, pts in [
            (("arm", "wrist", "hand"), "chest", arm(s)),
            (("thigh", "shin", "foot"), "pelvis", leg(s)),
        ]:
            for i, k in enumerate(keys):
                add(
                    k + "_" + tag,
                    pts[i],
                    parent,
                    pts[i + 1] if i < 2 and k != "shin" else None,
                )
        add("finger_" + tag, arm(s)[2] + [7, 1, -7], "hand_" + tag)
    for j in range(16):
        add("hose" + str(j), rest[j], "chest", rest[j + 1])
    return sk


def clamp(v):
    return max(0.0, min(1.0, v))


def paint(obj, head, scout=False):
    groups = {}
    for v in obj.data.vertices:
        x, y, z = v.co
        tag = "r" if y > 0 else "l"
        if head:
            a, b, w = "head", "throat", clamp((111 - z) / 6) * clamp((x - 27) / 12)
        elif scout and z > 65 and (x > 30 or abs(y) > 26 or x > 16 and y > 9):
            import marksman02

            a, b, w = marksman02.weights(x, y, z)
        elif (x > 30 and z > 54) or (abs(y) > 29 and z > 68):
            if tag == "r":
                a, b, w = (
                    ("arm_r", "wrist_r", clamp((x - 22) / 20))
                    if x < 46
                    else ("wrist_r", "hand_r", clamp((x - 48) / 15))
                )
            elif x < 19:
                a, b, w = "arm_l", "wrist_l", clamp((x + 3) / 16)
            elif x < 39 or z > 80:
                a, b, w = "wrist_l", "hand_l", clamp((x - 26) / 12)
            else:
                a, b, w = "hand_l", "finger_l", clamp((79 - z) / 7)
            if z > 104 or (abs(y) < 30 and x < 24):
                a, b, w = "chest", "arm_" + tag, clamp((abs(y) - 27) / 11)
        elif z < 69:
            if z < 25:
                a, b, w = "foot_" + tag, "shin_" + tag, clamp((z - 12) / 12)
            elif z < 54:
                a, b, w = "shin_" + tag, "thigh_" + tag, clamp((z - 35) / 12)
            else:
                a, b, w = "thigh_" + tag, "pelvis", clamp((z - 54) / 14)
        else:
            a, b, w = "pelvis", "chest", clamp((z - 69) / 13)
        for k, r in [(a, 1 - w), (b, w)]:
            if r < 0.0001:
                continue
            if k not in groups:
                groups[k] = obj.vertex_groups.new(name=k)
            groups[k].add([v.index], r, "REPLACE")


def assemble(name):
    objs = bpy.context.scene.objects
    body = objs["Crouch"]
    head = objs["Head02"]
    gear = objs["SK_Equipment02"]
    lining = body.data.materials[1].copy()
    lining.name = "M_Fen_Lining"
    body.data.materials[1] = lining
    paint(body, False)
    paint(head, True)
    bpy.ops.object.select_all(action="DESELECT")
    for obj in [body, head, gear, objs["SK_Sight02"]]:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = gear
    bpy.ops.object.join()
    gear.name = "SK_" + name
    gear.data.name = name
    gear.data.validate()
    gear.data.update()
    assert all(v.groups for v in gear.data.vertices)
    return gear


def controls(name, i, scout=False):
    u = i / clips(scout)[name]
    t = 2 * pi * u
    gait = name in ("Walk", "Run")
    walk = name == "Walk"
    step = sin(t) * gait
    breath = sin(t) * (0.46 if gait else 1)
    cover = name == "Cover"
    hit = curve(i, [(0, 0), (4, 1), (16, 0)]) if name == "Hit" else 0
    death = curve(i, [(0, 0), (7, 0.025), (39, 1)]) if name == "Death" else 0
    attack = (
        curve(i, [(0, 0), (22, 0.41), (31, 0.53), (35, 1), (40, 0.91), (56, 0)])
        if name == "Attack"
        else 0
    )
    channel = (
        curve(i, [(0, 0), (18, 1), (84, 1)])
        if name == "Revive"
        else curve(i, [(0, 1), (8, 0.39), (22, 0)])
        if name == "Cancel"
        else 0
    )
    act = 0 if scout else channel + attack
    blink = (
        curve(u, [(0, 0), (0.28, 0), (0.31, 1), (0.328, 1), (0.37, 0), (1, 0)])
        if name in ("Idle", "Cover", "Revive", "Attack")
        else hit
    )
    z = 0.47 * breath - 4 * cover - 1.6 * hit - gait * (1.8 - 1.45 * cos(2 * t))
    root = trans([0, 1.3 * step, z])
    torso = root @ about(
        [-6, 0, 70],
        ypr(1.46 * breath + 2.6 * step, 2 * cover + 2.1 * act - 6 * hit, 0.87 * step),
    )
    head = torso @ about(
        [23, 0, 116],
        ypr(-3.3 * sin(2 * t), 1.6 * breath + 4 * channel - 5 * hit, sin(3 * t)),
    )
    D = {
        "root": np.eye(4),
        "pelvis": root,
        "chest": torso,
        "head": head,
        "capsule": torso,
    }
    D["throat"] = head @ about(
        [34, 0, 111],
        np.diag([1 + 0.035 * breath, 1 + 0.046 * breath, 1 + 0.094 * breath, 1]),
    )
    D["apron"] = torso @ about(
        [13, 0, 71], ypr(0.96 * step, -2 - 2.1 * breath - 6 * abs(step), 1.15 * step)
    )
    for s, tag in sides:
        D["lid_" + tag] = head @ about(eye(s), ypr(0, 168 * max(blink, death)))
        a, b, c = leg(s)
        offset = np.zeros(3)
        if gait:
            phase = (u + (0.5 if s < 0 else 0)) % 1
            q = (phase - 0.5) * 2
            span = 11 if walk else 15
            offset = X * span * (1 - 4 * phase if q < 0 else -cos(pi * q)) + Z * (
                5 if walk else 8
            ) * max(0, sin(pi * q))
        hip = point(root, a)
        knee = b + 0.46 * offset + [max(0, -z) * 0.8, s * abs(step) * 1.1, z * 0.52]
        D["thigh_" + tag] = trans(
            [1.8 * abs(offset[0]) / 15, 0, -1.7 * abs(offset[0]) / 15 - 1.6 * cover]
        ) @ aim(a, b, hip, hip + (b - a) * 0.79 + (knee - hip) * 0.21)
        base = c + [4.1, -s * 1.6, 8.92]
        D["shin_" + tag] = trans(offset) @ about(
            base, np.diag([1, 1, 1 - 0.19 * cover - 0.07 * gait - 0.051 * offset[2], 1])
        )
        D["foot_" + tag] = trans(offset)
    if scout:
        import marksman02

        marksman02.upper(D, name, i, step, breath, hit, blink, death)
    else:
        turn = 102 * channel + 94 * attack + step * 4 - 7 * hit
        rot = ypr(-32 * act, turn) @ ypr(35 * act)
        weapon = trans(
            [6 * act, 17 * act, 23 * act + 5 * cover + 1.6 * breath + 4 * gait]
        ) @ about(grip, rot)
        D["gear"] = torso @ weapon
        D["breech"] = D["gear"]
        for s, tag in sides:
            a, b, c = arm(s)
            hand = (
                weapon
                if s > 0
                else trans([step * 5, -hit * 4, 5 * act + 2 * breath])
                @ about(c, ypr(0, step * 6))
            )
            end = point(hand, c)
            elbow = b + (end - c) * 0.39 + [0, s * abs(step) * 1.2, 0]
            D["arm_" + tag] = torso @ aim(a, b, a, elbow)
            D["wrist_" + tag] = torso @ aim(b, c, elbow, end)
            D["hand_" + tag] = torso @ hand
            D["finger_" + tag] = (
                torso
                @ hand
                @ about(c + [7, 1, -7], ypr(0, (6 * breath - 12 * act) if s < 0 else 0))
            )
        line = route(point(weapon, socket), 0.79 * sin(t * 2), act)
        for j in range(16):
            D["hose" + str(j)] = torso @ aim(rest[j], rest[j + 1], line[j], line[j + 1])
    if death:
        fall = about([0, 0, 4], ypr(0, -96 * death, 3 * death))
        D = {k: fall @ v for k, v in D.items()}
    return D


def takes(obj, scout=False):
    soles = {}
    for g in obj.vertex_groups:
        soles[g.name] = A(
            [
                v.co[:]
                for v in obj.data.vertices
                if len(v.groups) == 1 and v.groups[0].group == g.index
            ]
        ).reshape(-1, 3)
    seq = {}
    for clip, n in clips(scout).items():
        seq[clip] = []
        for i in range(n + 1):
            D = controls(clip, i, scout)
            if clip == "Death":
                h = min(
                    np.min(p @ D[k][2, :3]) + D[k][2, 3]
                    for k, p in soles.items()
                    if len(p)
                )
                for M in D.values():
                    M[2, 3] -= h
            seq[clip].append(D)
    return seq


def lod(ob, limit):
    # Avoid cutting open connected skin at bone boundaries. Preferentially preserve eyelids and grip.
    xyz = A([v.co[:] for v in ob.data.vertices])
    anchors = set()
    for pose in seq["Death"]:
        row = pose["chest"][2, :3]
        anchors.add(np.argmin(xyz @ row))
    support = xyz[list(anchors)]
    weights = ob.vertex_groups.new(name="simplify")
    for v in ob.data.vertices:
        x, y, z = v.co
        k = ob.vertex_groups[v.groups[0].group].name
        detail = (
            (x > 44 and abs(y) < 18 and abs(z - 118) < 4.4)
            or (abs(x - 69) < 5.1 and abs(y - 48) < 5.2 and abs(z - 70) < 12)
            or (
                limit in (7900, 16100)
                and (
                    38 < x < 79
                    and -29.8 < y < -19
                    and 72 < z < 99
                    or (z < 1.6 and k.startswith("foot"))
                )
            )
            or k.startswith("lid_")
            or v.index in anchors
        )
        weights.add([v.index], 0.0 if detail else 1.0, "REPLACE")
    mod = ob.modifiers.new("Reduce", "DECIMATE")
    mod.ratio = limit / bk.tris(ob)
    mod.vertex_group = weights.name
    mod.vertex_group_factor = 34
    mod.use_collapse_triangulate = True
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.modifier_move_to_index(modifier=mod.name, index=0)
    bpy.ops.object.modifier_apply(modifier=mod.name)
    ob.vertex_groups.remove(ob.vertex_groups["simplify"])
    from delivery import limit_weights

    limit_weights(ob)
    pts = A([v.co[:] for v in ob.data.vertices])
    for q in support:
        idx = int(((pts - q) ** 2).sum(1).argmin())
        ob.data.vertices[idx].co = q
    # Keep simplified triangles within the support planes sampled in the falling take.
    bones = [
        ob.vertex_groups[max(v.groups, key=lambda a: a.weight).group].name
        for v in ob.data.vertices
    ]
    coords = A([v.co[:] for v in ob.data.vertices])
    for key in set(bones):
        ids = np.where(np.asarray(bones) == key)[0]
        p = coords[ids]
        for pose in seq["Death"]:
            normal = pose[key][2, :3]
            depth = p @ normal + pose[key][2, 3]
            p -= np.minimum(0, depth)[:, None] * normal / (normal @ normal)
        coords[ids] = p
    ob.data.vertices.foreach_set("co", coords.astype("f").ravel())
    for v in ob.data.vertices:
        k = ob.vertex_groups[max(v.groups, key=lambda a: a.weight).group].name
        if limit == 7900:
            if k == "gear" and v.co.x > 148:
                v.co.y = -24 + 1.18 * (v.co.y + 24)
                v.co.z = 96 + 1.18 * (v.co.z - 96)
                w = ob.data.color_attributes["Wear"].data[v.index]
                w.color[:3] = [1, 0.89, 0.66]
            if k == "chest" and abs(v.co.y) > 20 and v.co.z > 111:
                w = ob.data.color_attributes["Wear"].data[v.index]
                w.color[:3] = A(w.color[:3]) * 0.48 + A([0.32, 0.37, 0.31])
        if limit == 9700:
            x, y, z = v.co
            if k == "capsule":
                # Keep the foot of the lantern seated on the original saddle.
                a = clamp((z - 126) / 9)
                v.co = (
                    can
                    + (A(v.co) - can) * [1 + 0.19 * a, 1 + 0.19 * a, 1]
                    + Z * (z - 125) * 0.063 * a
                )
            elif (k == "head" and x > 18) or (k == "chest" and abs(y) > 18):
                w = ob.data.color_attributes["Wear"].data[v.index]
                a = clamp((z - 112) / 9) * (0.31 if k == "head" else 0.36)
                w.color[:3] = A(w.color[:3]) * (1 - a) + A([0.71, 0.61, 0.49]) * a
        if k.startswith("shin_"):
            v.co.z = max(21.54, v.co.z)
        if k.startswith("foot_"):
            v.co.z = min(21.29, v.co.z)
        if v.co.z < (0.04 if limit in (7900, 16100) else 0.35):
            v.co.z = 0


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1 :]
    out = Path(args[1]).resolve()
    out.mkdir(exist_ok=True, parents=True)
    name = out.name
    bpy.ops.wm.open_mainfile(filepath=str(Path(args[0]).resolve()))
    obj = assemble(name)
    seq = takes(obj)
    sk = skeleton()
    assert all(f.keys() == sk.keys() for frames in seq.values() for f in frames)
    if "inspect" in args:
        import rigkit

        rig = rigkit.armature(sk)
        rigkit.bind(obj, rig)
        for k, frames in seq.items():
            rigkit.action(
                rig, k, frames, k in ("Idle", "Walk", "Run", "Cover"), complete=True
            )
        bpy.context.preferences.filepaths.save_version = 0
        bpy.ops.wm.save_as_mainfile(
            filepath=str(out / (name + ".blend")),
            compress=True,
            copy=True,
            relative_remap=False,
        )
    else:
        import publish

        publish.export(
            name,
            out,
            sk,
            obj,
            seq,
            dict(capsule=can.tolist(), grip=grip.tolist(), capsule_light=lamp),
            (19300, 9700),
            reduce=lod,
        )
