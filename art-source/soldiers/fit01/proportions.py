"""A01 fitting study. All matrices act on the original Spare bind geometry in cm."""

import sys
from pathlib import Path
from functools import lru_cache
import numpy as np
from mathutils import Vector as V

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here.parent), str(here.parents[1] / "lib")]
import check_kit as ck

B = ck.bones
keys = list(B)
P = {k: np.array(v[0], float) for k, v in B.items()}
shapes = ("Thin", "Heavy", "Muscle")
controls = ("shoulder", "chest", "waist", "hip", "arms", "legs")
# The capsule is deliberately detached from the visual skeleton.
capsule = dict(parent="root", radius_cm=42, half_height_cm=96, center_cm=[0, 0, 96])
presets = [
    ("F", 155, (1, 0, 0), (-1, -1, -1, 0, -1, -1)),
    ("M", 168, (0, 1, 0), (0.1, 0.7, 1, 1, 0, 0.7)),
    ("F", 177, (0, 0.15, 1), (1, 0.5, -0.4, 0.4, 1, 0.6)),
    ("M", 185, (0.76, 0, 0.12), (-0.6, -0.6, -0.4, -0.7, -0.5, -0.4)),
    ("F", 194, (0, 0.95, 0.1), (0, 0.3, 0.85, 1, 0.2, 1)),
    ("M", 205, (0, 0.15, 1), (1, 1, -0.4, 0, 1, 1)),
]
finger = ("hand", "thumb", "index", "middle", "ring", "pinky")


def transform(r, t):
    m = np.eye(4)
    m[:3, :3] = r
    m[:3, 3] = t
    return m


def targets(ob):
    """Use one field on garment and body, evaluated once per separate rigid plate."""
    mesh = ob.data
    p = np.array([v.co[:] for v in mesh.vertices])
    n = len(p)
    bones = np.array(
        [
            ob.vertex_groups[max(v.groups, key=lambda g: g.weight).group].name
            for v in mesh.vertices
        ]
    )
    # Connected islands in the original file identify individual buckles and plates.
    parent = np.arange(n)

    def root(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i

    for e in mesh.edges:
        i, j = e.vertices
        parent[root(i)] = root(j)
    _, island = np.unique([root(i) for i in range(n)], return_inverse=True)
    count = np.bincount(island)
    rigid = np.ones(len(count), bool)
    uv = mesh.uv_layers.active.data
    for f in mesh.polygons:
        u, v = uv[f.loop_start].uv
        if int(u * 4) + 4 * int(v * 4) in (2, 6, 7):
            rigid[island[f.vertices[0]]] = False
    lock = rigid[island]
    # Joint seals and the cloth beneath the plates take the entire displacement.
    a = np.stack([np.bincount(island, weights=x) / count for x in p.T], 1)[island]
    q = np.where(lock[:, None], a + 0.10 * (p - a), p)
    x, y, z = q.T
    chest = np.exp(-(((z - 142) / 15) ** 2))
    belly = np.exp(-(((z - 114) / 17) ** 2))
    hips = np.exp(-(((z - 94) / 15) ** 2))
    weight = np.clip((161 - z) / 10, 0, 1) * np.clip((z - 63) / 18, 0, 1)
    # Female base, thin, heavy and muscular deltas.
    delta = np.zeros((4, n, 3))
    for j, (cx, cy, w, h) in enumerate(
        (
            (0.14, -0.095, -0.125, 0.13),
            (-0.13, -0.126, -0.17, -0.10),
            (0.16, 0.105, 0.27, 0.15),
            (0.20, 0.17, -0.025, 0.057),
        )
    ):
        delta[j, :, 0] = (
            x * (cx * chest + w * belly + 0.58 * h * hips)
            + (2.4 * chest if j == 0 else 0)
            + (0.85 * belly if j == 2 else 0)
        ) * weight
        delta[j, :, 1] = y * (cy * chest + w * belly + h * hips) * weight
    for k in set(bones):
        ids = bones == k
        if k.startswith(finger + ("head", "neck", "foot", "ball")):
            delta[:, ids] = 0
        elif k.startswith(("upperarm", "lowerarm", "calf", "thigh")):
            d = np.array(B[k][1]) - P[k]
            d /= np.linalg.norm(d)
            rel = q[ids] - P[k]
            radial = rel - np.outer(rel @ d, d)
            leg = k.startswith(("calf", "thigh"))
            for j, strength in enumerate((0.072 if leg else -0.08, -0.14, 0.16, 0.22)):
                delta[j, ids] = radial * strength
        elif k.startswith("clavicle"):
            delta[:, ids, 0] *= 0.4
            delta[:, ids, 1] *= 0.76
    return p, delta, lock


@lru_cache(None)
def poses():
    return {
        s: (
            {k: np.array(m) for k, m in pose.items()},
            None if gun is None else np.array(gun),
        )
        for s, pose, gun in ck.samples()
        if s in ("stand", "run", "crouch", "aim")
    }


def rest(height, values, crown):
    shoulder, chest, waist, hip, arms, legs = values
    # Keep head and glove dimensions, vary the skeleton below the neck.
    scale = 1 + (height - crown) / 166
    dz = height - crown
    m = {}
    for k, p in P.items():
        r = np.eye(3)
        dest = p.copy()
        if k == "root":
            m[k] = np.eye(4)
            continue
        dest[2] *= scale
        if k.startswith(("head", "neck_02")):
            dest[2] = p[2] + dz
        elif k.startswith(("upperarm", "lowerarm") + finger):
            side = k[-1]
            a = P["upperarm_" + side]
            wrist = P["hand_" + side]
            length = 0.55 + 0.45 * scale + 0.04 * arms
            origin = a * [1, 1 + 0.12 * shoulder, scale]
            if k.startswith(finger):
                dest = origin + (wrist - a) * length + (p - wrist)
            else:
                dest = origin + (p - a) * length
                d = np.array(B[k][1]) - p
                d /= np.linalg.norm(d)
                width = 1 + arms * 0.10
                r = width * np.eye(3) + (length - width) * np.outer(d, d)
        elif k.startswith(("thigh", "calf", "foot", "ball")):
            dest[1] += np.sign(p[1]) * hip * 1.1
            r = np.diag([1 + 0.09 * legs, 1 + 0.09 * legs, scale])
        else:
            width = np.interp(
                p[2], [97, 111, 138, 149, 158], [hip, waist, chest, shoulder, 0]
            )
            r = np.diag([1 + 0.067 * width, 1 + 0.092 * width, scale])
        m[k] = transform(r, dest - r @ p)
    return m


def apply(m, x):
    return m[:3, :3] @ x + m[:3, 3]


def moved(restpose, name):
    pose, gun = poses()[name]
    joint = {k: apply(restpose[k], p) for k, p in P.items()}
    out = {}
    for k, (p, _, _, parent) in B.items():
        r = pose[k][:3, :3]
        dest = joint[k] if not parent else apply(out[parent], joint[k])
        out[k] = transform(r, dest - r @ joint[k])
    correction = 0
    if name == "aim":
        shift = np.eye(4)
        shift[:3, 3] = joint["upperarm_r"] - P["upperarm_r"]
        # The same two hand frames on the same rifle for every build. Move
        # the stock with the shoulder, then solve the elbows in world space.
        gun = shift @ gun
        for side in ("l", "r"):
            u, l, h = [k + "_" + side for k in ("upperarm", "lowerarm", "hand")]
            a, b, c = [joint[k] for k in (u, l, h)]
            target = apply(shift @ pose[h], P[h])
            d = target - a
            dist = np.linalg.norm(d)
            lengths = np.array([np.linalg.norm(b - a), np.linalg.norm(c - b)])
            # Roll the shoulder forward on shorter builds, keeping both arm
            # segments at their chosen lengths and the palm fixed on the rifle.
            start_shoulder = a
            if dist + 0.5 > lengths.sum():
                clav = "clavicle_" + side
                pivot = joint[clav]
                for deg in np.linspace(0.5, 42, 84):
                    angle = np.deg2rad(deg * (-1 if side == "l" else 1))
                    cs, sn = np.cos(angle), np.sin(angle)
                    turn = np.array([[cs, -sn, 0], [sn, cs, 0], [0, 0, 1]])
                    trial = pivot + turn @ (a - pivot)
                    if np.linalg.norm(target - trial) < dist:
                        out[clav] = transform(turn, pivot - turn @ pivot)
                        start_shoulder = trial
                        d = target - trial
                        dist = np.linalg.norm(d)
                    if dist + 0.5 <= lengths.sum():
                        break
            stretch = max(1, (dist + 0.05) / lengths.sum())
            correction = max(correction, stretch - 1)
            first, second = lengths * stretch
            along = (first**2 - second**2 + dist**2) / (2 * dist)
            normal = d / dist
            hint = np.array([0, 23, -35] if side == "l" else [0, -0.92, -0.39])
            pole = hint - normal * (hint @ normal)
            elbow = (
                start_shoulder
                + normal * along
                + pole / np.linalg.norm(pole) * np.sqrt(max(0, first**2 - along**2))
            )
            for k, x, y, start, end in [
                (u, a, b, start_shoulder, elbow),
                (l, b, c, elbow, target),
            ]:
                axis = (y - x) / np.linalg.norm(y - x)
                rot = np.array(V(y - x).rotation_difference(V(end - start)).to_matrix())
                r = rot @ (np.eye(3) + (stretch - 1) * np.outer(axis, axis))
                out[k] = transform(r, start - r @ x)
            for k in keys:
                if k.startswith(finger) and k.endswith("_" + side):
                    out[k] = shift @ pose[k] @ np.linalg.inv(restpose[k])
                if k.startswith(("upperarm_twist", "lowerarm_twist")) and k.endswith(
                    "_" + side
                ):
                    out[k] = out[u if k.startswith("upper") else l]
    return {k: out[k] @ restpose[k] for k in keys}, gun, correction
