"""Runner A1, the base body of the beetle family.

build(q) returns every placed piece for a detail factor q (1 = full detail).
Variants change the numbers in SPEC and keep skeleton, motion and textures.
"""
import numpy as np
from meshkit import (AMBER, CORE, DARK, EYE, FAN, FLESH, HORN, SHELL, SHELL_IN, Chart, Piece, Surface,
                     ellipsoid, frame_matrix, grid_normals, interp, moss_pad, place, plate, tube, vnoise)

V = lambda *a: np.array(a, float)
MIR = V(1, -1, 1)

# Rest joints of the left legs: hip, knee, ankle, toe direction, girth
LEGS = {
    "front": dict(hip=V(35, 44, 44), knee=V(59, 83, 55), ankle=V(92, 82, 16), toe=V(1, 0.12, 0), girth=1.28, foot=1.22),
    "mid": dict(hip=V(-10, 32, 46), knee=V(-12, 72, 60), ankle=V(-7, 96, 13), toe=V(0.45, 1, 0), girth=1.0, foot=1.0),
    "rear": dict(hip=V(-55, 27, 49), knee=V(-78, 64, 62), ankle=V(-103, 72, 13), toe=V(-0.9, 0.55, 0), girth=1.1, foot=1.0),
}
FEMUR, TIBIA, FOOT = 34.0, 52.0, 26.0  # canonical segment lengths


def skeleton():
    """Bones of the left side and centre: name -> (head, tail, up, parent)."""
    b = {
        "root": (V(0, 0, 0), V(20, 0, 0), V(0, 0, 1), None),
        "body": (V(-25, 0, 56), V(12, 0, 56), V(0, 0, 1), "root"),
        "chest": (V(12, 0, 56), V(46, 0, 53), V(0, 0, 1), "body"),
        "tail": (V(-25, 0, 56), V(-76, 0, 54), V(0, 0, 1), "body"),
        "head": (V(50, 0, 52), V(100, 0, 32), V(0, 0, 1), "chest"),
        "jaw": (V(62, 0, 39), V(86, 0, 27), V(0, 0, 1), "head"),
        "organ": (V(14, 0, 72), V(-32, 0, 100), V(0, 0, 1), "body"),
        "vane_l": (V(34, 20, 58), V(-98, 16, 150), V(0, 1, 0), "body"),
        "tusk_l": (V(78, 14, 36), V(103, 15, 11), V(0, 0, 1), "head"),
        "lid_l": (V(80, 14.6, 43), V(87.2, 12.2, 41), V(0, 0, 1), "head"),
        "fan_l": (V(66, 13, 58), V(60, 48, 75), V(0, 0, 1), "head"),
    }
    for k in ("head", "jaw", "tusk_l", "fan_l", "lid_l"):
        h, t, u, p = b[k]
        H = head_matrix(k == "jaw")
        b[k] = (H[:3, :3] @ h + H[:3, 3], H[:3, :3] @ t + H[:3, 3], u, p)
    for n, L in LEGS.items():
        par = {"front": "chest", "mid": "body", "rear": "tail"}[n]
        t = L["toe"] / np.linalg.norm(L["toe"])
        toe = L["ankle"] + t * FOOT * L["foot"] * 0.8 - V(0, 0, L["ankle"][2] - 3)
        out = L["knee"] - (L["hip"] + L["ankle"]) / 2
        b[f"{n}_femur_l"] = (L["hip"], L["knee"], V(0, 0, 1), par)
        b[f"{n}_tibia_l"] = (L["knee"], L["ankle"], out, f"{n}_femur_l")
        b[f"{n}_foot_l"] = (L["ankle"], toe, V(0, 0, 1), f"{n}_tibia_l")
        sole = frame_matrix(L["ankle"] - V(0, 0, 1), t, (0, 0, 1), [L["foot"]] * 3)
        for i, y in enumerate((6, 0, -6)):
            base = (sole @ [10.5, y, -5, 1])[:3]
            tip = base + (sole @ [19, y * 1.3, -4, 0])[:3]
            b[f"{n}_toe{i}_l"] = (base, tip, V(0, 0, 1), f"{n}_foot_l")
    full = {}
    for k, (h, t, u, p) in b.items():
        full[k] = (h, t, u, p)
        if k.endswith("_l"):
            full[k[:-2] + "_r"] = (h * MIR, t * MIR, u * MIR, p[:-2] + "_r" if p and p.endswith("_l") else p)
    return full


HEAD_PIVOT, HEAD_SCALE, HEAD_LIFT, JAW_OPEN = V(50, 0, 52), 1.24, V(3, 0, 6), np.radians(0)


def head_matrix(jaw=False):
    M = np.eye(4)
    M[:3, :3] *= HEAD_SCALE
    M[:3, 3] = HEAD_PIVOT * (1 - HEAD_SCALE) + HEAD_LIFT
    if jaw:
        c, s_ = np.cos(JAW_OPEN), np.sin(JAW_OPEN)
        R, h = np.eye(4), V(60, 0, 40)
        R[:3, :3] = [[c, 0, s_], [0, 1, 0], [-s_, 0, c]]
        R[:3, 3] = h - R[:3, :3] @ h
        M = M @ R
    return M


class Builder:
    def __init__(self, q):
        self.q, self.charts, self.pieces = q, {}, []

    def n(self, k, lo=2):
        return max(int(round(k * self.q)), lo)

    def add(self, charts, bone, M=None, both=False, group="body", one_side=None):
        """Place charts rigidly on a bone. both=True also places the mirrored side."""
        if group == "head":
            H = head_matrix(bone == "jaw")
            M = H if M is None else H @ M
        for c in charts if isinstance(charts, list) else [charts]:
            self.charts.setdefault(c.name, c)
            c = self.charts[c.name]
            sides = (False, True) if both else (False,)
            for m in sides:
                P = place(c, M, m)
                w = bone
                g = group
                if m and isinstance(bone, str) and bone.endswith("_l"):
                    w = bone[:-2] + "_r"
                if m and group.endswith("_l"):
                    g = group[:-2] + "_r"
                self.pieces.append(Piece(c, P, w if isinstance(w, dict) else {w: np.ones(P.shape[:2])}, m, g))


def _smooth(x, a, b):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def body_weights(P):
    x = P[..., 0]
    chest = _smooth(x, 4, 26)
    tail = 1 - _smooth(x, -42, -20)
    head = _smooth(x, 50, 62)
    return {"body": np.clip(1 - chest - tail, 0, 1), "chest": chest * (1 - head), "tail": tail, "head": head}


VANE = V(
    [(52, 14, 64), (51, 17, 60), (50, 19.5, 56), (49, 21, 51)],
    [(27, 14, 87), (24, 29, 80), (20, 42, 67), (16, 49, 50)],
    [(-3, 15, 110), (-7, 35, 99), (-11, 51, 80), (-14, 59, 56)],
    [(-35, 17, 131), (-40, 37, 116), (-46, 53, 93), (-51, 62, 64)],
    [(-66, 18, 149), (-70, 32, 133), (-78, 46, 109), (-88, 56, 80)],
    [(-94, 15.5, 163), (-95, 20, 155), (-95, 25, 145), (-94, 28, 134)],
    [(-122, 7, 171), (-122, 8, 169.5), (-121.5, 9, 168), (-121, 9.5, 166)],
).reshape(7, 4, 3)
SCALLOPS = [0.0, 0.17, 0.36, 0.55, 0.70]  # torn points along the lower edge


def scallop(u):
    """Bat-wing outline: arcs between hard points, clean towards the horn tip."""
    out = np.zeros_like(u)
    for a, b in zip(SCALLOPS[:-1], SCALLOPS[1:]):
        t = np.clip((u - a) / (b - a), 0, 1)
        out = np.maximum(out, np.where((u >= a) & (u <= b), 0.15 * np.sin(np.pi * t) ** 0.7, 0))
    return out


def vanes(B):
    n = B.n
    thick = lambda u, v: (2.2 + 4.6 * (1 - v) ** 2.2) * (0.35 + 0.65 * np.sin(np.pi * np.clip(u * 0.92 + 0.06, 0, 1)) ** 0.6)
    main, S = plate("vane", VANE, n(24, 7), n(9, 3), thick, (0, 1, 0.4), bevel=1.3, jag_v1=0.035, seed=3,
                    facet=1.3, facet_cell=17, notches=17, in_density=0.55, v1_fn=scallop)
    B.add(main, "vane_l", both=True, group="vane_l")
    # second armour layer that shows below the torn lower edge
    u = np.linspace(0.08, 0.62, 6)[:, None]
    P, N, s = S.frame(np.repeat(u, 3, 1), np.repeat(np.array([[0.72, 0.9, 1.0]]), 6, 0), (0, 1, 0.3))
    low = P - N * 3.4
    low[:, 2] += V(-2, 1.5, -10) * np.array([0.5, 0.9, 1.15, 1.1, 0.9, 0.5])[:, None]
    skirt, _ = plate("vane_skirt", low, n(12, 4), n(3, 2), 1.9, (0, 1, 0.3), bevel=0.9, jag_v1=0.3, seed=8,
                     facet=0.8, facet_cell=13, notches=7, density=0.9, in_density=0.3)
    B.add(skirt, "vane_l", both=True, group="vane_l")
    # a raised ridge blade along the top makes the outline heavier
    u = np.linspace(0.05, 0.86, 7)[:, None]
    P, N, s = S.frame(np.repeat(u, 3, 1), np.repeat(np.array([[0.0, 0.16, 0.36]]), 7, 0), (0, 1, 0.4))
    lift = np.array([0.3, 1.5, 2.0, 2.2, 2.0, 1.6, 0.4])[:, None, None] * np.array([1.0, 1.25, 0.6])[None, :, None]
    ridge, _ = plate("vane_ridge", P + N * (lift + 0.8), n(13, 4), n(3, 2), 2.0, (0, 1, 0.4), bevel=0.9, jag_v1=0.35,
                     seed=12, facet=0.7, facet_cell=12, notches=5, density=1.0, in_density=0.15)
    B.add(ridge, "vane_l", both=True, group="vane_l")
    root = ellipsoid("core_vane_root", (2, 33, 74), [V(-20, 0, 9), V(4, 4, 7), V(0, 5, -3)], n(6, 4), n(8, 5), CORE, density=0.5,
                     seed=54, noise=0.22)
    B.add(root, "vane_l", both=True, group="vane_l")
    if B.q > 0.3:
        for i, (a, b, c, d, h) in enumerate([(0.24, 0.50, 0.10, 0.40, 5.0), (0.42, 0.60, 0.34, 0.60, 4.8),
                                             (0.56, 0.71, 0.60, 0.92, 4.0), (0.10, 0.30, 0.42, 0.72, 3.8),
                                             (0.62, 0.80, 0.06, 0.40, 4.0), (0.30, 0.46, 0.74, 0.98, 3.8)]):
            pad = moss_pad(f"moss{i}", S, (0, 1, 0.4), a, b, c, d, n(13, 4), n(9, 4), h, seed=20 + i, lift=0.9, density=0.7)
            B.add(pad, "vane_l", both=True, group="vane_l")
    return S


def torso(B):
    n = B.n
    body = tube("body", [(58, 0, 51), (42, 0, 53), (18, 0, 57), (-10, 0, 59), (-38, 0, 60), (-62, 0, 57), (-80, 0, 50)],
                [(12, 11), (21, 17), (29, 24), (33, 27), (31, 26), (22, 20), (7, 7)],
                n(22, 7), n(20, 8), FLESH, density=0.62, seed=2, noise=2.2, noise_scale=13, power=2.3)
    B.charts[body.name] = body
    B.pieces.append(Piece(body, body.P, body_weights(body.P)))
    # Ribbed shoulders carry the forward sockets out past the cheeks.
    B.add(tube("shoulder", [(28, 12, 51), (33, 25, 49), (35, 37, 45), (35, 45, 44)],
               [(16, 13), (15, 13), (11, 11), (8, 9)], n(9, 5), n(14, 7), FLESH, seed=76),
          "chest", both=True)
    # raised sinew ring that cradles the organ
    cradle = ellipsoid("cradle", (-9, 0, 76), [V(-0.88, 0, 0.47) * 40, V(0, 24, 0), V(-0.47, 0, -0.88) * 17],
                       n(10, 5), n(14, 6), FLESH, density=0.55, seed=5, noise=0.12)
    B.add(cradle, "body")
    organ = ellipsoid("organ", (-9, 0, 88), [V(-0.84, 0, 0.54) * 35, V(0, 17, 0), V(-0.54, 0, -0.84) * 20],
                      n(16, 6), n(18, 8), AMBER, density=1.0, seed=6)
    B.add(organ, "organ", group="organ")

    def band(name, x0, x1, w0, w1, z0, z1, drop, point, thick, seed, k=12, off=0.0, dens=0.9):
        """Arched plate across the back with a pointed trailing edge."""
        ys = np.array([-1, -0.72, -0.36, 0, 0.36, 0.72, 1.0])
        rows = []
        for t in np.linspace(0, 1, 3):
            x, w, z = x0 + (x1 - x0) * t, w0 + (w1 - w0) * t, z0 + (z1 - z0) * t + off * np.sin(np.pi * t)
            rows.append([(x - point * t * (1 - abs(y)) ** 1.0 * np.sign(x0 - x1), y * w, z - drop * abs(y) ** 1.8) for y in ys])
        p, S = plate(name, rows, n(4, 2), n(k, 4), thick, (0, 0, 1), bevel=0.9, jag_u1=0.16, seed=seed, facet=0.7,
                     facet_cell=11, density=dens, in_density=0.25, notches=9)
        return p, S

    p, _ = band("neck2", 60, 42, 17, 23, 67, 73, 22, 4, 2.6, 31, off=2)
    B.add(p, "chest")
    p, _ = band("neck1", 46, 22, 15, 15, 73, 80, 9, 5, 2.4, 32, k=8, off=1)
    B.add(p, "chest")
    for i, (x0, x1, w0, w1, z0, z1, d) in enumerate([(-36, -62, 23, 27, 92, 86, 22), (-54, -77, 25, 24, 83, 69, 24),
                                                     (-69, -88, 21, 15, 68, 47, 22)]):
        p, _ = band(f"tail{i}", x0, x1, w0, w1, z0, z1, d, 9, 2.6, 40 + i, k=10, off=3)
        B.add(p, "tail" if i else {"body": np.full(1, .5)} and "body")
    # torn sockets that only show once a plate or a leg is gone
    for name, c, ax, bone in [("core_vane", V(-8, 25, 70), [V(-26, 0, 13), V(5, 5, 9), V(0, 6, -4)], "body")]:
        B.add(ellipsoid(name, c, ax, n(6, 4), n(8, 5), CORE, density=0.4, seed=51, noise=0.2), bone, both=True)
    for leg, L in LEGS.items():
        d = L["knee"] - L["hip"]
        M = frame_matrix(L["hip"] - d / np.linalg.norm(d) * 2.5, d, (0, 0, 1), (1, L["girth"], L["girth"]))
        c = ellipsoid("core_leg", (0, 0, 0), [V(5, 0, 0), V(0, 8.2, 0), V(0, 0, 8.2)], n(6, 4), n(8, 5), CORE,
                      density=0.6, seed=52, noise=0.25)
        B.add(c, {"front": "chest", "mid": "body", "rear": "tail"}[leg], M, both=True)


def head(B):
    n = B.n
    skull = tube("skull", [(50, 0, 52), (62, 0, 51), (76, 0, 45), (90, 0, 36)], [(13, 12), (17, 13), (14, 10.5), (6, 5)],
                 n(9, 4), n(14, 6), FLESH, density=0.7, seed=61, noise=0.8, noise_scale=7, power=2.4)
    B.add(skull, "head", group="head")

    def kite(rows):
        out = []
        for x, w, ze, zr in rows:
            out.append([(x - 3, -w, ze - 2.5), (x - 1, -w * 0.55, ze + (zr - ze) * 0.55), (x, 0, zr),
                        (x - 1, w * 0.55, ze + (zr - ze) * 0.55), (x - 3, w, ze - 2.5)])
        return out

    nose, _ = plate("nose", kite([(58, 8, 63, 69), (70, 13, 58, 65), (82, 11.5, 50, 56.5), (92, 8, 40, 46.5), (98, 5, 33, 37.5), (102, 1.6, 26, 28.5)]),
                    n(10, 4), 5, 2.2, (0.3, 0, 1), vmode="linear", bevel=0.8, jag_v0=0.06, jag_v1=0.06, seed=62,
                    facet=0.5, facet_cell=9, density=1.5, in_density=0.5, vparams=[0.04, 0.27, 0.5, 0.73, 0.96])
    B.add(nose, "head", group="head")
    crown, _ = plate("crown", [[(64, 2, 69), (63, 11, 66), (61, 18, 57)], [(54, 1.5, 73), (53, 12, 69), (51, 20, 58)],
                               [(43, 2, 73), (43, 11, 70), (43, 19, 60)]],
                     n(5, 2), n(6, 3), 2.3, (0, 0.4, 1), bevel=0.9, jag_u1=0.15, jag_v1=0.12, seed=63, facet=0.8,
                     facet_cell=9, density=1.1, in_density=0.2)
    B.add(crown, "head", both=True, group="head")
    brow, _ = plate("brow", [[(96, 5, 41), (96, 8.5, 38), (95, 11, 35)], [(86, 9.5, 52), (88, 15.5, 49), (88, 19, 44.5)],
                             [(74, 12, 60), (75, 19.5, 57), (75, 23.5, 52)], [(60, 13, 62), (58, 19, 60), (57, 23, 55)]],
                    n(8, 3), n(4, 2), 2.2, (0.3, 0.5, 1), bevel=0.8, jag_v1=0.12, seed=64, facet=0.5, facet_cell=8,
                    density=1.4, in_density=0.5)
    B.add(brow, "head", both=True, group="head")
    cheek, _ = plate("cheek", [[(94, 6.5, 35), (93, 9, 31), (91, 8.5, 27)], [(82, 15.5, 37), (81, 17.5, 32), (79, 15, 26)],
                               [(66, 19, 45), (64, 20, 38), (62, 17, 31)], [(54, 17, 51), (52, 18, 44), (51, 15, 37)]],
                     n(7, 3), n(4, 2), 1.9, (0.1, 1, 0), bevel=0.7, jag_v1=0.25, seed=65, facet=0.5, facet_cell=8,
                     density=1.2, in_density=0.3)
    B.add(cheek, "head", both=True, group="head")
    eye = ellipsoid("eye", (80, 14.6, 43), [V(7.2, -2.4, -2.0), V(1.8, 5.2, 0.6), V(1.2, -0.6, 6.0)], n(9, 5), n(12, 6),
                    EYE, density=1.8, seed=66)
    B.add(eye, "head", both=True, group="head")
    # Curved protective shutters rotate over the compound eyes.
    axis = V(7.2, -2.4, -2.0)
    axis /= np.linalg.norm(axis)
    out = np.cross(V(0, 0, 1), axis)
    out /= np.linalg.norm(out)
    top = np.cross(axis, out)
    u, v = np.meshgrid(np.linspace(-1.48, 1.48, n(11, 6)),
                       np.linspace(0.84, 3.78, n(12, 6)), indexing="ij")
    hood = (V(80, 14.6, 43) + 8.15 * np.sin(u)[..., None] * axis
            + 6.7 * np.cos(u)[..., None] * (np.cos(v)[..., None] * out + np.sin(v)[..., None] * top))
    B.add(Chart("shutter", hood, HORN, 1.5, flip=True, seed=201), "lid_l", both=True, group="head")
    tusk = tube("tusk", [(76, 13, 36), (84, 21.5, 33), (94, 24.5, 25), (100.5, 21, 16), (103, 15, 11)],
                [(4.6, 5.0), (4.8, 5.3), (3.9, 4.2), (2.4, 2.5), (0.25, 0.25)], n(14, 5), n(12, 5), HORN, density=1.3, seed=67,
                close=(True, False), noise=0.3, noise_scale=5, ridge=lambda a: 0.12 * np.cos(3 * a))
    B.add(tusk, "tusk_l", both=True, group="head")
    jaw = tube("jaw", [(58, 0, 40), (70, 0, 33), (82, 0, 27), (90, 0, 25)], [(12, 6), (11.5, 5), (8.5, 3.6), (3.5, 2)],
               n(7, 3), n(10, 5), FLESH, density=0.9, seed=68, noise=0.5, noise_scale=5)
    B.add(jaw, "jaw", group="head")
    jawp, _ = plate("jaw_plate", [[(92, -3, 24), (93, 0, 21.5), (92, 3, 24)], [(84, -9, 27), (83, 0, 21.5), (84, 9, 27)],
                                  [(70, -12.5, 32), (68, 0, 26), (70, 12.5, 32)]],
                    n(5, 2), n(6, 3), 1.5, (0, 0, -1), bevel=0.6, seed=69, facet=0.4, facet_cell=7, density=0.9, in_density=0.3)
    B.add(jawp, "jaw", group="head")
    if B.q > 0.3:
        tooth = tube("tooth", [(0, 0, 0), (0.6, 0, 3.2), (2.0, 0, 6.2)], [1.35, 1.0, 0.12], n(3, 3), n(5, 4), HORN,
                     density=1.2, seed=70, close=(False, False))
        for i, (x, y, z, s) in enumerate([(93, 4.0, 33, 0.9), (88.5, 7.4, 33.5, 1.25), (83.5, 9.8, 34, 0.85), (78, 11.4, 35, 1.1), (72.5, 12.6, 36, 0.8)]):
            B.add(tooth, "head", frame_matrix((x, y, z), (1, 0.1, 0.25), (0.25, 0.12, -1), (s, s, s)), both=True, group="head")
        for i, (x, y, z, s) in enumerate([(89.5, 3.2, 25.5, 0.95), (85.5, 6.4, 26.5, 1.15), (80.5, 8.6, 28, 0.85), (75, 10.2, 30, 1.0)]):
            B.add(tooth, "jaw", frame_matrix((x, y, z), (1, -0.05, 0.2), (-0.15, 0.1, 1), (s, s, s)), both=True, group="head")
    stalk = tube("fan_stalk", [(66, 12, 58), (67, 19, 64), (65, 27, 68)], [2.0, 1.3, 1.1], n(4, 3), n(6, 4), DARK, density=0.9,
                 seed=71)
    B.add(stalk, "fan_l", both=True, group="head")
    d, w = V(-0.30, 0.90, 0.30), V(0.38, -0.20, 0.92)
    d, w = d / np.linalg.norm(d), w / np.linalg.norm(w)
    prof = [1.1, 4.8, 8.6, 10.2, 9.8, 7.0, 2.0]
    curl = [0, 1.0, 1.6, 1.4, 0.6, -0.8, -2.4]
    nrm = np.cross(d, w)
    rows = [[V(65, 26, 67.5) + d * 25 * t + w * p * s + nrm * c - nrm * 0.09 * p * abs(s) for s in (-1, -0.5, 0, 0.5, 1)]
            for t, p, c in zip(np.linspace(0, 1, 7), prof, curl)]
    fan, _ = plate("fan", rows, n(10, 5), n(6, 3), 0.7, (1, 0, 0.3), bevel=0.35, seed=72, mat=FAN, in_mat=FAN,
                   density=1.5, in_density=0.8)
    B.add(fan, "fan_l", both=True, group="head")


def legs(B):
    """One canonical leg, built along +X per segment and placed six times."""
    n = lambda k, lo=2: B.n(k * 0.74, lo)
    parts = {"femur": [], "tibia": [], "foot": []}
    # hip ball, thigh and knee
    parts["femur"] += [ellipsoid("hip", (1, 0, 0), [V(10, 0, 0), V(0, 11.5, 0), V(0, 0, 11.5)], n(7, 4), n(12, 5), DARK, density=0.5, seed=80)]
    parts["femur"] += [tube("femur", [(4, 0, 0), (14, 0, 0.5), (25, 0, 0.5), (34, 0, 0)], [(9.5, 10), (10.5, 11), (9, 9.5), (7.5, 7.5)],
                            n(7, 3), n(11, 5), FLESH, density=0.6, seed=81, noise=0.7, noise_scale=6)]

    def wrap(name, rows, k, seed, thick=1.8, dens=0.9, jag=0.16, nu=6, a_lo=-1.0, out=(0, 0, 1), notches=7, facet=1.7, keel=0.16):
        """Armour sleeve: rows of (x, half angle in degrees, radius y, radius z)."""
        ctrl = []
        for x, half, ry, rz, *shift in rows:
            s = shift[0] if shift else 0
            a = np.radians(np.linspace(-half, half, 7))
            ctrl.append([(x - 3.0 * keel / 0.13 * abs(t) ** 1.5, np.sin(t) * ry, np.cos(t) * rz * (1 + keel * max(0.0, np.cos(t)) ** 8) + s) for t in a])
        p, _ = plate(name, ctrl, n(nu, 2), n(k, 4), thick, out, bevel=0.8, jag_u1=jag, seed=seed, facet=facet,
                     facet_cell=11, density=dens, in_density=0.25, notches=notches)
        return p

    parts["femur"] += wrap("femur_plate", [(3, 62, 12.5, 13), (13, 84, 14, 14.5), (25, 80, 13.2, 14), (37, 46, 12.5, 14.5)], 9, 82, 2.2)
    parts["tibia"] += [ellipsoid("knee", (0, 0, 0), [V(9, 0, 0), V(0, 9, 0), V(0, 0, 9)], n(6, 4), n(10, 5), DARK, density=0.5, seed=83)]
    parts["tibia"] += [tube("tibia", [(2, 0, 0), (16, 0, 0), (34, 0, 0), (52, 0, 0)], [(8, 8.5), (9.5, 10), (7.8, 8), (7, 7)],
                            n(8, 3), n(11, 5), FLESH, density=0.6, seed=84, noise=0.6, noise_scale=6)]
    parts["tibia"] += wrap("tibia_plate", [(-9, 40, 9, 11, 2.5), (-1, 76, 12, 13, 1), (12, 104, 13, 13), (27, 108, 12, 12), (41, 96, 14.5, 15)], 11, 85, 2.3, nu=8, jag=0.14)
    parts["tibia"] += wrap("tibia_cuff", [(34, 100, 10, 10.5), (43, 100, 11, 11.5), (50, 70, 13, 14)], 10, 86, 1.7, nu=3, jag=0.3, dens=0.8)
    # foot: wrist, a back plate and three clawed toes
    parts["foot"] += [ellipsoid("wrist", (0, 0, 0), [V(8, 0, 0), V(0, 8.2, 0), V(0, 0, 8)], n(6, 4), n(9, 5), DARK, density=0.5, seed=87)]
    parts["foot"] += [tube("palm", [(0, 0, 0), (7, 0, -3.5), (14, 0, -6.5)], [(8, 7.5), (9.5, 6), (8.5, 4.2)], n(4, 3), n(10, 5), FLESH,
                           density=0.7, seed=88, noise=0.4, noise_scale=5)]
    for i, (yaw, ln, y0) in enumerate([(24, 0.88, 6.0), (0, 1.0, 0.0), (-24, 0.88, -6.0)]):
        c, s = np.cos(np.radians(yaw)), np.sin(np.radians(yaw))
        R = np.eye(4)
        R[:3, :3] = np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]]) * ln
        R[:3, 3] = (10.5, y0, -5.0)
        toe = tube("toe", [(-4, 0, 1.0), (2, 0, 1.6), (8, 0, 0.0), (12, 0, -1.5)], [(4.3, 4.4), (5.0, 5.0), (4.6, 4.3), (3.6, 3.4)],
                   n(6, 3), n(8, 4), FLESH, density=0.9, seed=90, noise=0.4, noise_scale=4)
        claw = tube("claw", [(9, 0, 0.3), (14, 0, 1.0), (20, 0, -1.4), (25.5, 0, -6.6)], [(3.9, 4.4), (3.5, 4.0), (2.2, 2.6), (0.2, 0.2)],
                    n(6, 3), n(7, 4), HORN, density=1.2, seed=91, close=(True, False), ridge=lambda a: 0.14 * np.cos(3 * (a - np.pi / 2)))
        cap = wrap("toe_plate", [(-3, 62, 5.4, 6.2, 1), (4, 80, 6.0, 6.6, 0.6), (11, 52, 5.4, 6.3, -0.6)], 6, 92, 1.3, nu=3, jag=0.2, dens=1.0, facet=0.35, keel=0.05)
        for ch in [toe, claw] + cap:
            parts["foot"].append((ch, R, i))

    parts["femur"] += [ellipsoid("core_cap", (-7.0, 0, 0), [V(4.5, 0, 0), V(0, 7.6, 0), V(0, 0, 7.6)], n(6, 4), n(10, 6), CORE,
                                 density=0.6, seed=53, noise=0.22)]
    for name, L in LEGS.items():
        g, f = L["girth"], L["foot"]
        fd, td = L["knee"] - L["hip"], L["ankle"] - L["knee"]
        out = L["knee"] - (L["hip"] + L["ankle"]) / 2
        lf, lt = np.linalg.norm(fd) / FEMUR, np.linalg.norm(td) / TIBIA
        t = L["toe"] / np.linalg.norm(L["toe"])
        Ms = {"femur": frame_matrix(L["hip"], fd, (0, 0, 1), (lf, g, g)),
              "tibia": frame_matrix(L["knee"], td, out, (lt, g, g)),
              "foot": frame_matrix(L["ankle"] - V(0, 0, 1.0), t, (0, 0, 1), (f, f, f))}
        for seg, items in parts.items():
            for it in items:
                ch, R, digit = it if isinstance(it, tuple) else (it, np.eye(4), None)
                bone = seg if digit is None else f"toe{digit}"
                B.add(ch, f"{name}_{bone}_l", Ms[seg] @ R, both=True, group=f"{name}_leg_l")


def build(q=1.0):
    B = Builder(q)
    torso(B)
    vanes(B)
    head(B)
    legs(B)
    return B
