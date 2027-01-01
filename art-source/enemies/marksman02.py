"""Fitted forearms and single-shot long gun on the common marsh-folk bind pose."""

import sys
from pathlib import Path
import numpy as np, bpy

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here))
import puppet02 as frog, blkit as bk, publish
from puppet02 import A, clamp, eye, about, ypr, curve, trans, sides, point, aim


def weights(x, y, z):
    if x > 58 and y < -27 and z > 87:
        return "hand_r", "finger_r", clamp((z - 87) / 6)
    if 47 < x < 56 and y < -26 and z > 81:
        return "hand_l", "finger_l", clamp((z - 81) / 5)
    if x > 56 or (x > 30 and y > -11) or y >= 0:
        if x > 49 or y < 6:
            return "wrist_r", "hand_r", clamp((x - 47) / 11)
        if z > 99 or x < 20:
            return "chest", "arm_r", clamp((x - 10) / 15)
        return "arm_r", "wrist_r", clamp((x - 32) / 13)
    if x > 33:
        return "wrist_l", "hand_l", clamp((x - 33) / 4)
    if z > 97:
        return "chest", "arm_l", clamp((-y - 23) / 13)
    return "arm_l", "wrist_l", clamp((x - 9) / 13)


def upper(D, name, i, step, breath, hit, blink, death):
    aim_u = kick = load = cock = 0
    if name == "Aim":
        aim_u = curve(i, [(0, 0), (24, 0.97), (32, 1)])
    elif name == "Shot":
        aim_u = 1
        kick = curve(i, [(0, 0), (2, 1), (12, 0)])
    elif name == "Attack":
        aim_u = curve(i, [(0, 0), (25, 0.97), (32, 1), (41, 1), (56, 0)])
        kick = curve(i, [(0, 0), (32, 0), (34, 1), (44, 0)])
    elif name == "Reload":
        aim_u = curve(i, [(0, 1), (15, 0), (54, 0)])
        load = curve(i, [(0, 0), (16, 0.53), (30, 1), (46, 0.32), (54, 0)])
        cock = curve(i, [(0, 0), (14, 0), (22, 1), (38, 1), (42, 0), (54, 0)])
    torso = D["chest"]
    head = (
        trans([0, -4.1 * aim_u, 0.6 * aim_u])
        @ D["head"]
        @ about([25, 0, 115], ypr(-4 * aim_u, 2.4 * aim_u - 5 * kick, -6 * aim_u))
    )
    D["throat"] = head @ np.linalg.inv(D["head"]) @ D["throat"]
    D["head"] = head
    for s, tag in sides:
        center = (eye(s) - [31, 1, 117]) * [0.91, 0.956, 0.935] + [27, 0, 115]
        D["lid_" + tag] = head @ about(center, ypr(0, 168 * max(blink, death, kick)))
    stock = A([26.6, -24, 92])
    move = trans(
        [
            -4 * aim_u - 0.45 * kick + 3 * load,
            -7.8 * aim_u - 4 * load - 9 * death,
            12 * aim_u + 1.6 * breath + step + 2 * load,
        ]
    ) @ about(
        stock,
        ypr(
            1.7 * step + 4 * load - 28 * death,
            1.8 * step - 4.8 * kick - 13 * load - 3 * hit,
            20 * load,
        ),
    )
    gun = torso @ move
    D["gear"] = gun
    D["breech"] = gun @ about([44, -24, 100], ypr(0, -29 * cock + 10 * kick))
    for s, tag in sides:
        a, b, c = A(
            [[11, 26, 106], [40, 20, 78], [64, -14, 83]]
            if s > 0
            else [[5, -25, 112], [17, -43, 84], [36, -32, 82]]
        )
        D["arm_" + tag] = torso @ aim(a, b, a, point(move, b))
        D["wrist_" + tag] = gun
        D["hand_" + tag] = gun
        D["finger_" + tag] = gun @ (
            about([67, -29, 87], ypr(0, 0, 9 * cock + 2 * breath))
            if s > 0
            else trans([-0.5 * kick, -0.36 * cock, -0.37 * kick])
        )
    for j in range(16):
        D["hose" + str(j)] = torso


def fit(body, gear):
    # Displace the palms and cuffs around the stock, guard, flared grip and barrel.
    for v in body.data.vertices:
        x, y, z = v.co
        if 62 < z < 99 and y < -30 and 10 < x < 37:
            v.co.y -= 4.6 * clamp((37 - x) / 7) * clamp((x - 10) / 10)
        if z < 66 or x < 30:
            continue
        if x > 58 and z > 87 and y < -14:
            w = clamp((z - 87) / 3)
            v.co.y += np.sign(y + 24) * max(0, 4.62 - abs(y + 24)) * w
            if abs(y + 24) < 3.5:
                v.co.z = min(v.co.z, 89.55)
        if 35 < x < 58 and y < -13 and z > 69:
            d = y + 24
            if abs(d) < 4.4 and x > 45:
                v.co.x = max(49, x + 0.67)
            if abs(d) < 4.4:
                v.co.y = -24 + np.sign(d) * 4.4
            if z > 87 and x > 43:
                v.co.z = 87 + (z - 87) * 0.12
    body.data.update()
    for v in gear.data.vertices:
        k = gear.vertex_groups[v.groups[0].group].name
        if k == "gear" and 47.05 < v.co.x < 58 and v.co.z < 90.5:
            v.co.z = 90.5 + (v.co.z - 90.5) * 0.242
        if k == "wrist_l":
            v.co.y -= 5.9
            v.co.z -= 1.4
    gear.data.update()


def build():
    source, out = map(
        lambda x: Path(x).resolve(), sys.argv[sys.argv.index("--") + 1 :][:2]
    )
    out.mkdir(exist_ok=True, parents=True)
    bpy.ops.wm.open_mainfile(filepath=str(source))
    objects = bpy.context.scene.objects
    body, head, gear = [objects[k] for k in ("Scout", "Head02", "SK_Gun")]
    fit(body, gear)
    lining = body.data.materials[1].copy()
    lining.name = "M_Fen_Lining"
    body.data.materials[1] = lining
    frog.paint(body, False, True)
    frog.paint(head, True)
    bpy.ops.object.select_all(action="DESELECT")
    for obj in [body, head, gear]:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = gear
    bpy.ops.object.join()
    gear.name = "SK_" + out.name
    gear.data.name = out.name
    gear.data.validate()
    gear.data.update()
    assert bk.tris(gear) <= 45000
    frog.seq = frog.takes(gear, True)
    publish.export(
        out.name,
        out,
        frog.skeleton(),
        gear,
        frog.seq,
        dict(
            muzzle_rest_cm=[164.3, -24, 96],
            shot_frame=32,
            shot_bone="gear",
            single_shot=True,
        ),
        (16100, 7900),
        reduce=frog.lod,
    )


if __name__ == "__main__":
    build()
