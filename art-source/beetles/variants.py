"""Common A1 anatomy with two independent silhouettes and attacks."""

from functools import lru_cache
import numpy as np
import runner, motion
from meshkit import AMBER, HORN, FLESH, DARK, SHELL, MOSS, FAN, Chart, plate, tube, ellipsoid, moss_pad

V = runner.V
SIZES = {"Runner": 1.0, "Spitter": 1.08, "Porter": 2.05}


def orb(B, name, xyz, r, mat, bone, both=False, group="body", seed=100):
    B.add(
        ellipsoid(name, xyz, np.diag(r), B.n(12, 5), B.n(18, 7), mat, seed=seed, density=0.83),
        bone,
        both=both,
        group=group,
    )


def mantle(B, porter=False):
    """Overlapping, independently breakable left and right shell halves."""
    n = B.n
    prefix = "gate" if porter else "sac"
    factor = 1.28 if porter else 1
    for i, (front, rear, w, z, drop) in enumerate(
        [(0, -96, 44, 95, 35), (29, -66, 48, 103, 36), (53, -29, 48, 109, 34)]
    ):
        rows = []
        for t in (0, 0.26, 0.56, 0.81, 1):
            row = []
            for v in (0, 0.23, 0.5, 0.75, 1):
                side = w * factor * (0.96 + 0.12 * np.sin(t * np.pi))
                y = 1 + side * np.sin(v * 1.35)
                x = front + t * (rear - front) + t * (14 * v + 3 * np.cos(v * 10))
                h = (
                    z * factor**0.38
                    - drop * (1 - np.cos(v * 1.49))
                    - t**2 * (35 if i == 0 else 17)
                    + 5 * np.sin(t * np.pi)
                )
                if porter:
                    x += 10
                    h += 7 * t + 5 * (1 - t) * i
                    if i == 0:
                        h += 14 * t
                row.append((x, y, h))
            rows.append(row)
        name = prefix + "_wing" + str(i)
        plates, surface = plate(
            name,
            rows,
            n(13, 5),
            n(10, 4),
            5.2,
            (0, 1, 1),
            bevel=1.5,
            jag_u1=0.088,
            jag_v1=0.069,
            seed=126 + i,
            facet=1.4,
            facet_cell=13,
            density=0.74,
            in_density=0.24,
            notches=9,
        )
        B.add(plates, "vane_l", both=True, group="vane_l")
        for j, (u, v) in enumerate([(0.53, 0.43), (0.37, 0.73)]):
            pad = moss_pad(
                name + "m" + str(j),
                surface,
                (0, 1, 1),
                u - 0.16,
                u + 0.25,
                v - 0.14,
                v + 0.18,
                n(10, 4),
                n(7, 4),
                4.3,
                seed=72 + i * 3 + j,
                lift=1,
                density=0.56,
            )
            B.add(pad, "vane_l", both=True, group="vane_l")
    orb(B, prefix + "_thorax", (-9, 0, 66), (64, 39 * factor, 25 if not porter else 38), FLESH, "body")
    orb(B, prefix + "_hinge", (12, 31, 76), (22, 9, 13), DARK, "vane_l", True, "vane_l")
    orb(B, prefix + "_socket", (12, 27, 73), (22, 7, 10), runner.CORE, "body", True)


def spitter(B):
    n = B.n
    mantle(B)
    # Revolved bell with a continuous turned lip and recessed, fluted interior.
    direction = V(0.80, 0, 0.60)
    up = V(-0.60, 0, 0.80)
    start = V(44, 0, 75)
    a = np.linspace(0, 2 * np.pi, n(48, 24) + 1)
    profiles = [
        (-15, 25),
        (0, 23),
        (14, 17),
        (31, 14),
        (49, 15),
        (60, 19),
        (72, 28),
        (76, 32),
        (78, 32),
        (79, 30),
        (76, 28),
        (69, 22),
        (55, 13),
        (37, 9),
        (31, 0.2),
    ]
    rings = []
    for length, radius in profiles:
        r = radius * (1 + 0.043 * np.cos(a * 12) + 0.024 * np.cos(a * 5))
        rings.append(
            start + direction * length + (np.cos(a) * r)[:, None] * V(0, 1, 0) + (np.sin(a) * r)[:, None] * up
        )
    for name, i, j, m in [("bell", 0, 8, HORN), ("bell_rim", 7, 11, SHELL), ("bell_inside", 10, 15, FLESH)]:
        B.add(Chart(name, np.array(rings[i:j]), m, 0.78, flip=True, seed=172 + i), "head")
    orb(B, "bell_hollow", start + direction * 40, (10, 10, 10), DARK, "head")
    orb(B, "throat", (71, 0, 66), (18, 19, 21), AMBER, "organ")
    B.add(
        tube(
            "sac_root", [(48, 0, 75), (65, 0, 86), (71, 0, 78)], [19, 16, 10], n(9, 4), n(15, 7), FLESH, seed=214
        ),
        "head",
    )
    B.add(
        tube(
            "stem", [(46, 9, 91), (37, 23, 103), (29, 38, 109)], [3.3, 2.4, 1.9], n(7, 4), n(8, 4), HORN, seed=199
        ),
        "fan_l",
        both=True,
    )
    leaves = [
        [(x + t * w, y + t * w * 0.32, z - abs(t) * 2) for t in (-1, -0.4, 0, 0.4, 1)]
        for x, y, z, w in [
            (33, 31, 106, 2),
            (26, 44, 113, 8),
            (18, 56, 117, 10),
            (10, 63, 117, 6),
            (6, 66, 115, 1),
        ]
    ]
    leaf, _ = plate("leaf", leaves, n(12, 6), n(7, 4), 1.4, (1, 0.3, 1), mat=FAN, in_mat=FAN, seed=181)
    B.add(leaf, "fan_l", both=True)
    # Two muscular halves close the spout and peel away just before the shot.
    for i, (radius, offset) in enumerate(((24.5, 71), (23.5, 70))):
        rows = []
        for u in np.linspace(-1.555, 1.555, n(18, 8)):
            rows.append(
                [
                    start
                    + direction * (offset + 2.8 * (1 - t * t) * np.cos(u))
                    + up * radius * np.sin(u)
                    + V(0, radius * np.cos(u) * t, 0)
                    for t in np.linspace(0, 1, n(7, 4))
                ]
            )
        B.add(Chart("valve" + str(i), rows, FLESH, 1.1, flip=i == 0, seed=232 + i), "tusk_l", both=True)
    eyes = runner.Builder(B.q)
    runner.head(eyes)
    for p in eyes.pieces:
        if p.chart.name in ("eye", "shutter"):
            p.P = (p.P - runner.skeleton()["lid_l" if not p.mirrored else "lid_r"][0]) * 0.78
            p.P += V(60, -16 if p.mirrored else 16, 86)
            B.pieces.append(p)
    for i in range(2):
        rim = [
            [(x - v * 7, y + v * 12, z - v * 5) for v in (0, 0.5, 1)]
            for x, y, z in [(63, 11, 101), (54, 17, 92), (48, 22, 82), (41, 27, 74)]
        ]
        cheek, _ = plate(
            "gill" + str(i),
            np.array(rim) * [1, 0.74, 1] + V(-7 * i, 2 * i, 8 - i),
            n(7, 4),
            n(5, 3),
            3,
            (1, 1, 0),
            seed=215 + i,
            facet=0.81,
        )
        B.add(cheek, "head", both=True)


def build(kind, q=1):
    if kind == "Runner":
        return runner.build(q)
    B = runner.Builder(q)
    runner.torso(B)
    B.pieces = [
        p
        for p in B.pieces
        if p.group != "organ" and not p.chart.name.startswith(("tail", "cradle", "neck", "core_vane"))
    ]
    runner.legs(B)
    skel = runner.skeleton()
    for p in B.pieces:
        if "_leg_" not in p.group:
            continue
        # Increase girth across the limb without displacing either endpoint.
        k = next(iter(p.weights))
        a, b = skel[k][:2]
        t = (b - a) / np.linalg.norm(b - a)
        radial = p.P - a - ((p.P - a) @ t)[..., None] * t
        if "_toe" in k:
            continue
        if "_foot_" in k:
            radial[..., 2] = 0
        p.P = p.P + radial * (0.12 if kind == "Porter" else 0.04)
    if kind == "Spitter":
        spitter(B)
    else:
        porter(B)
    B.charts = {p.chart.name: p.chart for p in B.pieces}
    return B


def clips(kind):
    c = motion.clips()
    c["Snap"] = (motion.snap, 26, False, 0, "Local additive, frame 0 reference, mandibles and jaw only")
    c["Blink"] = (motion.blink, 9, False, 0, "Local additive, frame 0 reference, lids only")
    if kind == "Runner":
        return c
    keep = ["Idle", "Walk", "Run", "HitFront", "HitLeft", "HitRight", "Stagger", "Death"]
    if kind == "Spitter":

        def spit(f):
            v = motion.curve(f, [(0, 0), (13, 0.55), (24, 1), (29, -0.25), (34, -0.16), (45, 0)])
            return dict(
                inflate=v,
                valve=motion.curve(f, [(0, 0), (15, 5), (24, 76), (28, 76), (36, 0), (45, 0)]),
                head_pitch=-11 * v,
                chest_pitch=-4 * v,
                fan_lift=16 * v,
                x=-6 * v,
                z=3 * v,
            )

        c["Spit"] = (spit, 45, False, 0, "Release at frame 26 from the flared lip")
        keep.append("Spit")
    else:

        def stuck(f):
            v = motion.curve(f, [(0, 0), (6, 1), (17, 0.72), (25, 0.97), (34, 0.66), (42, 1), (54, 0)])
            return dict(
                x=14 * v,
                z=-9 * v,
                pitch=6 * v,
                chest_pitch=4 * v,
                tail_pitch=8 * v,
                head_pitch=7 * v,
                vane_open=7 * v,
            )

        c["RamStuck"] = (stuck, 54, False, 0, "Gate lodged, expose rear")
        keep += ["ChargeWarn", "ChargeRun", "RamStuck"]
    return {k: c[k] for k in keep + ["Blink", "Snap"]}


@lru_cache(maxsize=3)
def contact_points(kind):
    clouds = {}
    for part in build(kind).pieces:
        if len(part.weights) == 1:
            clouds.setdefault(next(iter(part.weights)), []).append(part.P.reshape(-1, 3))
    return {k: np.concatenate(v) for k, v in clouds.items()}


def grounded(kind, skel, channels):
    """Keep the contact point of each claw on the floor and solve the knee again.
    The two heavy shells also limit collapse and pitch during impacts.
    """
    ch = channels.copy()
    ch["vane_drop"] = ch.get("vane_drop", 0) * 0.44
    ch["vane_open"] = ch.get("vane_open", 0) * 0.68
    if kind == "Porter":
        ch["head_pitch"] = ch.get("head_pitch", 0) * 0.22
        ch["head_yaw"] = ch.get("head_yaw", 0) * 0.18
        ch["head_roll"] = ch.get("head_roll", 0) * 0.26
    if kind == "Runner":
        ch["fan_lift"] = max(
            ch.get("fan_lift", 0),
            1.65 * abs(ch.get("head_yaw", 0)) + abs(ch.get("head_roll", 0)) + 0.9 * abs(ch.get("roll", 0)),
        )
        ch["fan_sweep"] = max(-12, ch.get("fan_sweep", 0))
        ch["head_yaw"] = ch.get("head_yaw", 0) * 0.8
    if kind == "Spitter":
        ch["head_roll"] = ch.get("head_roll", 0) * 0.32
        ch["head_yaw"] = ch.get("head_yaw", 0) * 0.40
        ch["fan_lift"] = max(ch.get("fan_lift", 0), 19 + 1.95 * abs(ch.get("roll", 0)))
    ch["jaw"] = max(0, ch.get("jaw", 0)) - 6.5
    for foot in motion.FEET:
        x, y, z, angle = (*ch.get(foot, (0, 0, 0)), 0)[:4]
        # Roll only as the foot leaves the ground, never under a planted toe.
        ch[foot] = [x, y, z + 0.17, min(angle, z * 0.98)]
    clouds = contact_points(kind)
    for _ in range(9):
        D = motion.solve(skel, ch)
        if kind == "Spitter":
            pulse = ch.get("inflate", 0) * 0.43 + ch.get("organ", 0) * 0.5
            D["organ"] = D["head"] @ motion.about((71, 0, 79), np.diag([1 + pulse, 1 + pulse, 1 + pulse, 1]))
            for side, m in [("l", 1), ("r", -1)]:
                D["fan_" + side] = D["head"] @ motion.about(
                    (46, 9 * m, 91), motion.ypr(0, 0, m * (ch.get("fan_lift", 0) + ch.get("flutter_" + side, 0)))
                )
        elif kind == "Porter":
            D["organ"] = D["tail"].copy()
            D["head"] = D["chest"] @ motion.about(
                (53, 0, 43), motion.ypr(ch["head_yaw"], ch["head_pitch"], ch["head_roll"])
            )
            D["jaw"] = D["head"] @ motion.about((61, 0, 33), motion.ypr(0, ch.get("jaw", 0) * 0.86, 0))
        for side, m in (("l", 1), ("r", -1)):
            tusk = "tusk_" + side
            lid = "lid_" + side
            eye = skel[lid][0]
            jaw = skel[tusk][0]
            if kind == "Porter":
                eye = (eye - [53, 0, 58]) * [0.69, 1.08, 0.64] + [53, 0, 43]
                jaw = (jaw - [53, 0, 58]) * [0.69, 1.08, 0.64] + [53, 0, 43]
            if kind == "Spitter":
                eye = V(60, 16 * m, 86)
                pivot = V(100.8, 23.8 * m, 117.6)
                # Fleshy folds gather against the side of the bell.
                size = 1 - 0.94 * ch.get("valve", 0) / 76
                D[tusk] = D["head"] @ motion.about(pivot, np.diag([size, size, size, 1]))
            else:
                sweep = max(-15, ch.get("tusk", 0) + ch.get(tusk, 0))
                D[tusk] = D["head"] @ motion.about(jaw, motion.ypr(m * sweep, ch.get("pinch", 0)))
            D[lid] = D["head"] @ motion.about(
                eye, motion.rot(skel[lid][1] - skel[lid][0], -122 * m * ch.get("blink_" + side, 0))
            )
        mins = {k: float((v @ D[k][2, :3] + D[k][2, 3]).min()) for k, v in clouds.items()}
        # Margin for interpolation between baked frames and the simplified tusk tips.
        for key in mins:
            if "_toe" in key:
                leg, _, side = key.split("_")
                lift = channels.get(leg + "_" + side, (0, 0, 0))[2]
                mins[key] -= 0.44 + 0.88 * ch.get("pace", 0) + min(1.9, lift * 0.6)
            elif "_femur_" in key:
                mins[key] -= 0.9
            elif key.startswith("tusk"):
                mins[key] -= 1.24 if kind == "Porter" else 0.18
        if min(mins.values()) >= -0.01:
            break
        lift = 0
        corrections = {}
        for k, z in mins.items():
            if z >= 0:
                continue
            if "_foot_" in k or "_tibia_" in k or "_toe" in k:
                leg, _, side = k.split("_")
                key = leg + "_" + side
                corrections[key] = max(corrections.get(key, 0), 0.12 - z)
            else:
                lift = max(lift, 0.08 - z)
        for key, delta in corrections.items():
            ch[key][2] += delta
        ch["z"] = ch.get("z", 0) + lift
    return D


def animate(kind, clip):
    skel = runner.skeleton()
    frames = []
    for i in range(clip[1] + 1):
        D = grounded(kind, skel, clip[0](float(i)))
        for M in D.values():
            M[:3, 3] *= SIZES[kind]
        frames.append(D)
    return frames


def porter(B):
    n = B.n
    mantle(B, True)
    orb(B, "rear_cradle", (-69, 0, 66), (25, 30, 30), DARK, "tail")
    orb(B, "rear_organ", (-85, 0, 71), (19, 18, 24), AMBER, "organ")
    # Compact jaw and brow below the gate. The original head transform is baked in.
    skull = runner.Builder(B.q)
    runner.head(skull)
    for p in skull.pieces:
        if p.chart.mat in (FAN, AMBER) or "fan" in p.chart.name:
            continue
        p.P = (p.P - [53, 0, 58]) * [0.69, 1.08, 0.64] + [53, 0, 43]
        # Preserve the mandible and eye joints on the compressed skull.
        B.pieces.append(p)
    # Stronger outer roof descends around the door jambs.
    rows = []
    for x, z, w in [
        (89, 106, 61),
        (77, 121, 68),
        (48, 132, 74),
        (10, 132, 76),
        (-35, 124, 71),
        (-77, 105, 58),
        (-89, 83, 47),
    ]:
        rows.append(
            [
                (
                    x - abs(v - 0.5) * 8,
                    (9 if x < 0 else 3) + w * v,
                    z - (57 if x > 0 else 40) * v**1.93 + (9 if v == 0 else 0),
                )
                for v in (0, 0.23, 0.55, 0.81, 1)
            ]
        )
    roof, S = plate(
        "bastion",
        rows,
        n(23, 9),
        n(14, 6),
        6,
        (0, 1, 1),
        bevel=1.6,
        jag_v1=0.083,
        jag_u1=0.054,
        seed=332,
        facet=1.8,
        density=0.78,
        in_density=0.3,
    )
    B.add(roof, "vane_l", both=True, group="vane_l")
    for j, (u, v) in enumerate([(0.16, 0.3), (0.46, 0.13), (0.65, 0.39), (0.36, 0.79), (0.78, 0.73)]):
        pad = moss_pad(
            "roof_moss" + str(j),
            S,
            (0, 1, 1),
            u - 0.12,
            u + 0.14,
            v - 0.12,
            v + 0.13,
            n(12, 5),
            n(8, 4),
            5.5,
            seed=316 + j,
            lift=1.1,
            density=0.57,
        )
        B.add(pad, "vane_l", both=True, group="vane_l")

    for i in range(2):
        rim = [
            [(x - 5 * v, y + v * 6, z + v * 19) for v in (0, 0.4, 0.8, 1)]
            for x, y, z in [(-42, 52, 61), (-71, 41, 57), (-91, 20, 45), (-96, 15, 34)]
        ]
        overlap, _ = plate(
            "trailing" + str(i),
            np.array(rim) + V(i * 2, -i * 2, i * 15),
            n(10, 4),
            n(5, 3),
            4.4,
            (-1, 1, 1),
            bevel=0.96,
            jag_u1=0.08,
            facet=1.44,
            seed=711 + i,
            density=0.72,
        )
        B.add(overlap, "vane_l", both=True, group="vane_l")

    # One battered double gate with a single stripe across both halves.
    def gate(name, y0, y1, z0, z1, x, depth, m, both=False):
        pts = [[(x - 0.24 * (z - 51), y, z) for y in (y0, (y0 + y1) / 2, y1)] for z in (z0, (z0 + z1) / 2, z1)]
        panels, _ = plate(
            "door_" + name,
            pts,
            4,
            4,
            depth,
            (1, 0, 0.24),
            bevel=min(0.82, depth * 0.29),
            seed=344,
            mat=m,
            in_mat=10,
            density=1 if m == 11 else 0.69,
            in_density=0.22,
        )
        B.add(panels, "chest", both=both)

    gate("back", -51, 51, 48, 107, 93, 15, 10)
    gate("leaf", 0.75, 39, 55, 101, 96, 5, 11, True)
    for j, z in enumerate([49, 99]):
        gate("rail" + str(j), -48, 48, z, z + 6, 99, 8, 12)
        for k, y in enumerate([9, 29, 39]):
            orb(
                B,
                "rivet" + str(j) + str(k),
                (99 - 0.24 * (z + 3 - 51), y, z + 3),
                (1.6, 1.54, 1.54),
                12,
                "chest",
                True,
            )
    gate("post", 38, 48, 51, 105, 99, 6, 10, True)
    B.add(
        tube("cylinder", [(101, 43, 60), (93, 43, 94)], [2.65, 2.65], 4, n(12, 6), 12, up=(0, 1, 0), density=0.73),
        "chest",
        both=True,
    )
    for j, z in enumerate((55, 87)):
        gate("latch" + str(j), 37, 50, z, z + 11, 105, 9, 10, True)
        orb(B, "anchor" + str(j), (105 - 0.24 * (z + 5 - 51), 43, z + 5), (1.55, 2.06, 2.06), 12, "chest", True)
    for i, w in enumerate([50, 55]):
        B.add(
            tube(
                "seam" + str(i),
                [(69, w - 3, 108), (81, w, 98), (85, w + 5, 73), (88, w + 1, 49)],
                [8, 7, 5, 1],
                n(11, 5),
                n(10, 6),
                SHELL if i else MOSS,
                up=(0, 1, 0),
                noise=1.2,
                seed=370 + i,
                density=0.58,
            ),
            "vane_l",
            both=True,
            group="vane_l",
        )


def gate_paint(c, P, T, e, t, col, A, B):
    from texkit import ss, srgb, lerp, fbm

    grain = fbm(P / 2, 3, c.seed)
    stain = fbm(P / 9, 3, 378)
    wear = np.clip(0.53 + 0.33 * grain + 0.39 * stain, 0, 1)
    color = lerp(
        np.broadcast_to(srgb(31, 30, 28), P.shape), srgb(102, 90, 75) if c.mat != 12 else srgb(162, 149, 123), wear
    )
    if c.mat == 11:
        y, z = P[..., 1], P[..., 2]
        stripe = (np.abs(z - 77) < 8) & ((np.mod(y - z * 0.88, 19)) < 9.5)
        color = lerp(color, srgb(192, 139, 47), stripe * ss(wear, 0.18, 0.52))
    edge = np.exp(-np.maximum(e, 0) / 0.9)
    color = lerp(color, srgb(169, 127, 83), edge * 0.74)
    return color, 0.16 * grain + 0.18 * stain, 0.53 + 0.11 * stain, 0 * grain
