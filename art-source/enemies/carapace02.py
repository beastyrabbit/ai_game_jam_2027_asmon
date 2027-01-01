"""Second beetle family. Preserve the articulated base and add new materials and relief."""

from pathlib import Path
import sys, bpy, numpy as np
from mathutils import Vector

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parent / "beetles")]
import workshop as workshop, blkit as bk, meshkit as mk, variants, delivery as delivery, husk02


def engrave(parts):
    # Raised midribs and lateral veins trace the existing sensor surface.
    ribs = []
    for p in parts:
        c = p.chart
        if c.name in ("vane", "sac_wing1", "sac_wing2", "nose", "crown", "brow"):
            grid = p.P[2:-2, 2:-2]
            for j in (0, -1):
                line = grid[:, j]
                r = 0.66 if c.name == "vane" else 0.45
                ch = mk.tube(
                    "lip",
                    line,
                    np.linspace(r, 0.18, len(line)),
                    len(line),
                    5,
                    mk.HORN,
                    close=(False, False),
                )
                ribs.append(
                    mk.Piece(
                        ch,
                        ch.P,
                        {next(iter(p.weights)): np.ones(ch.P.shape[:2])},
                        False,
                        p.group,
                    )
                )
        if c.mat == mk.MOSS:
            rnd = np.random.default_rng(c.seed)
            for x in range(6):
                a, b = p.P.shape[:2]
                u, v = rnd.integers([1, 1], [a - 1, b - 1])
                point = p.P[u, v]
                d = np.array([0.32, np.sign(point[1]), 0.32])
                line = [
                    point,
                    point + d * 0.78,
                    point + d * 1.1 + [rnd.uniform(-1, 1), 0, -rnd.uniform(1, 4)],
                ]
                ch = mk.tube(
                    "lichen",
                    line,
                    [0.55, 0.47, 0.12],
                    3,
                    4,
                    mk.MOSS,
                    close=(False, False),
                )
                ribs.append(
                    mk.Piece(
                        ch,
                        ch.P,
                        {next(iter(p.weights)): np.ones(ch.P.shape[:2])},
                        False,
                        p.group,
                    )
                )
        if c.name not in ("fan", "leaf"):
            continue
        grid = p.P[2:-2, 2:-2]
        n, m = grid.shape[:2]
        v = m // 2
        lines = [grid[:, v]]
        for k in range(1, n - 3, 2):
            for end in (0, m - 1):
                lines.append(
                    [grid[k, v], grid[k + 1, (v + end) // 2], grid[k + 2, end]]
                )
        for i, line in enumerate(lines):
            r = 0.59 if not i else 0.37
            pts = np.array(line)
            if np.linalg.norm(pts[-1] - pts[0]) < 0.1:
                continue
            chart = mk.tube(
                "rib" + str(i),
                pts,
                np.linspace(r, 0.14, len(pts)),
                max(3, len(pts)),
                5,
                mk.HORN,
                close=(False, False),
            )
            ribs.append(
                mk.Piece(
                    chart,
                    chart.P,
                    {next(iter(p.weights)): np.ones(chart.P.shape[:2])},
                    False,
                    p.group,
                )
            )
    parts.extend(ribs)


def throat(pieces, lod):
    # The folds ride with the inflatable throat so that the lip and the web dilate together.
    center = np.array([71.0, 0.0, 66.0])
    radius = np.array([18.0, 19.0, 21.0])

    def rib(key, pts, radii, mat, bone):
        c = mk.tube(key, pts, radii, len(pts), 6, mat, close=(False, False))
        pieces.append(mk.Piece(c, c.P, {bone: np.ones(c.P.shape[:2])}))

    def surface(t, a):
        return center + radius * np.array(
            [np.sin(t) * np.cos(a), np.sin(t) * np.sin(a), np.cos(t)]
        )

    for i, angle in enumerate(np.linspace(-np.pi, np.pi, 13)[:-1]):
        t = np.linspace(0.27, 2.93 if i % 2 else 2.53, 14)
        a = (
            angle
            + 0.112 * np.sin(2.46 * t + 0.94 * i)
            + 0.071 * np.cos(6.43 * t + 2.17 * i)
        )
        line = [surface(u, v) for u, v in zip(t, a)]
        width = np.interp(
            t, [0.27, 0.85, 1.51, 2.18, 2.93], [1.6, 1.3, 0.75, 0.49, 0.18]
        )
        rib("throatRib", line, width, mk.FLESH, "organ")
        if not lod and i % 3 != 0:
            branch = [
                surface(t[5] + q * 0.72, a[5] + q * 0.32 + 0.024 * np.sin(q * 7))
                for q in np.linspace(0, 1, 6)
            ]
            rib("vein", branch, np.linspace(0.56, 0.13, len(branch)), mk.CORE, "organ")
    if lod == 0:
        for i, p in enumerate([p for p in pieces if p.chart.name == "bell"]):
            for j in range(0, p.P.shape[1] - 1, 4):
                rib(
                    "flute",
                    p.P[:, j],
                    [0.32, 0.68, 0.96, 0.78, 0.62, 0.51, 0.42, 0.29],
                    mk.HORN,
                    "head",
                )


def object_for(kind, lod, name, materials, probe=False):
    a = variants.build(kind, 1 if lod == 0 else 0.55)
    size = variants.SIZES[kind]
    pieces = a.pieces
    if probe:
        pieces = [
            p
            for p in pieces
            if not p.group.startswith(("mid_leg", "rear_leg"))
            and not p.chart.name.startswith(("tail", "core_leg"))
        ]
    for p in pieces:
        if p.chart.name in ("core_vane_root", "sac_hinge"):
            p.P[:, :, 1] *= 0.72
            p.P[:, :, 2] += 8
        if p.group.startswith("vane") and not p.chart.name.startswith(
            ("core_", "sac_hinge")
        ):
            x, y, z = p.P.transpose(2, 0, 1)
            if kind == "Runner":
                # Lift the scalloped lower margin over the femurs. Preserve the points.
                a = np.clip((143 - z) / 67, 0, 1)
                y *= 1 - 0.29 * a
                y += np.sign(y) * np.clip((z - 133) * 0.22, 0, 9)
                z += a * (28 + 18 * np.clip((-x + 38) / 70, 0, 1))
                z += 6 * a * np.exp(-(((x + 10) / 21) ** 2))
                if lod < 3:
                    # Keep the inner vane broad at its root, with the mobile leg side cut high.
                    z -= a * 12 * np.clip((35 - abs(y)) / 13, 0, 1)
                    z -= (
                        np.clip((-x - 48) / 31, 0, 1)
                        * np.clip((140 - z) / 29, 0, 1)
                        * 8
                    )
                x -= np.clip((x - 3) / 36, 0, 1) * 26
            else:
                x[:] = x * 0.72 - 31
                y[:] = np.sign(y) * (
                    0.49 * abs(y) + 6 + np.clip((-x - 20) * 0.074, 0, 6)
                )
                outer = np.clip((abs(y) - 17) / 12, 0, 1)
                z[:] = (
                    0.69 * z
                    + 39
                    + np.clip((-x - 30) * 0.24, 0, 11)
                    - np.clip((x + 44) * 0.43, 0, 20)
                    + outer * (11 + np.clip((-x - 33) * 0.15, 0, 7))
                )
                z += 5.1 * np.clip((abs(y) - 17) / 7, 0, 1)
                z += 3.8 * np.exp(-(((x + 15) / 21) ** 2))
                x -= (
                    9 * np.clip((18 - abs(y)) / 13, 0, 1) * np.clip((x + 44) / 16, 0, 1)
                )
                y -= np.sign(y) * 2.65 * np.clip((24 - abs(y)) / 13, 0, 1)
        if p.chart.name == "sac_thorax":
            p.P[:, :, 0] -= 22
            p.P[:, :, 2] += np.clip((p.P[:, :, 2] - 60) * 0.34, 0, 10)
            p.P[:, :, 1] *= 0.83
        if p.chart.name in ("leaf", "leaf_in", "stem"):
            a = np.clip((abs(p.P[:, :, 1]) - 9) / 30, 0, 1)
            p.P[:, :, 0] += a * (21 + np.clip((abs(p.P[:, :, 1]) - 35) * 0.56, 0, 18))
            p.P[:, :, 2] += a * 9
            p.P[:, :, 1] *= 1 - 0.16 * a
        if p.chart.name == "sac_hinge":
            p.P[:, :, 0] -= 36
            p.P[:, :, 2] += 11
            p.P[:, :, 1] *= 0.84
    if kind == "Spitter" and lod <= 1:
        throat(pieces, lod)
    if lod == 0:
        engrave(pieces)
    seen = set()
    for piece in pieces:
        piece.P = piece.P * size
        c = piece.chart
        if c.name.startswith("valve"):
            piece.P[:, :, 1] += -0.02 if piece.mirrored else 0.02
        if id(c) in seen:
            continue
        seen.add(id(c))
        if c.mat not in (mk.AMBER, mk.EYE, mk.FAN):
            width = [72, 31, 16, 42, 18, 23, 33, 18, 16, 48][c.mat]
            c.uv = c.uv * c.size / width + np.random.default_rng(c.seed).random(2)
    ob = bk.to_object("SK_" + name, pieces, materials, angle=46)
    husk02.finish(ob, pieces, lod >= 2)
    return ob


def studio(samples, res):
    bk.studio(res, samples, (0.82, 0.74, 0.645), True, sun=0, strength=0.4)
    sc = bpy.context.scene
    sc.cycles.device = "CPU"
    for xyz, power, rgb, size in [
        ((215, 168, 285), 725000, (1, 0.85, 0.67), 115),
        ((-190, -40, 258), 937000, (0.99, 0.85, 0.67), 95),
        ((162, -150, 130), 275000, (0.76, 0.858, 1), 90),
    ]:
        area = bpy.data.lights.new("Softbox", "AREA")
        area.energy = power * 0.81
        area.size = size
        area.color = rgb
        ob = bpy.data.objects.new(area.name, area)
        sc.collection.objects.link(ob)
        ob.location = xyz
        ob.rotation_euler = (
            (Vector((0, 0, 66)) - Vector(xyz)).to_track_quat("-Z", "Y").to_euler()
        )


def picture(kind, target, width, out, angle=None):
    if angle is None:
        angle = (524, 556, 226) if kind == "Runner" else (428, 655, 80)
    bk.camera(np.array(target) + np.array(angle), target, 50, width)
    bk.shot(out)


if __name__ == "__main__":
    kind, dest = sys.argv[sys.argv.index("--") + 1 :][:2]
    out = Path(dest).resolve()
    out.mkdir(exist_ok=True, parents=True)
    bk.reset()
    mats = [husk02.material(i, out) for i in range(len(husk02.names))]
    obj = object_for(kind, 0, kind, mats, True)
    print("Probe", bk.tris(obj), flush=True)
    studio(10, (850, 702))
    picture(
        kind,
        (54, 12, 65) if kind == "Runner" else (52, 6, 92),
        221 if kind == "Runner" else 229,
        out / "probe.png",
    )
