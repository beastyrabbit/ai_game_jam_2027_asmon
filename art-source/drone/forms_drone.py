"""Small closed solids. Centimetres, X forward, Z up. Each item belongs to one rigid link."""

import numpy as np
from math import cos, sin, pi
from mathutils import Vector as V, Matrix as M
import bmesh

pieces = []
lod = 0
owner = "chassis"
hinges = {"root": ((0, 0, 0), None), "chassis": ((1, 0, 11), "root")}
C, S, B, R, P, G, A, L = "Ceramic Steel Brass Rubber Paint Glass Serum Light".split()


def link(key, center, parent="chassis"):
    global owner
    owner = key
    if key not in hinges:
        hinges[key] = (center, parent)


def solid(mat, points, faces, bevel=0):
    if lod:
        # Keep each remaining component closed. Small screw heads and bubbles vanish first.
        if max(np.ptp(np.array(points), axis=0)) < (0.50 if lod == 1 else 1.14):
            return
        if lod == 2 or bevel < 0.16:
            bevel = 0
    bm = bmesh.new()
    vs = [bm.verts.new(p) for p in points]
    for f in faces:
        bm.faces.new([vs[j] for j in f])
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
    if bevel:
        bm.normal_update()
        bmesh.ops.bevel(
            bm,
            # Keep the panel lip but skip nearly coplanar grid lines.
            geom=[e for e in bm.edges if e.calc_face_angle() > 0.48],
            offset=bevel,
            segments=1,
            affect="EDGES",
            clamp_overlap=True,
        )
    bm.verts.index_update()
    bm.normal_update()
    assert all(e.is_manifold for e in bm.edges)
    pieces.append(
        (
            owner,
            mat,
            [tuple(v.co) for v in bm.verts],
            [[v.index for v in f.verts] for f in bm.faces],
        )
    )
    bm.free()


def loft(mat, rows, loop=False, bev=0):
    n, w = len(rows), len(rows[0])
    faces = []
    for i in range(n if loop else n - 1):
        a, b = i * w, (i + 1) % n * w
        for j in range(w):
            k = (j + 1) % w
            faces.append([a + j, a + k, b + k, b + j])
    if not loop:
        for i in (0, (n - 1) * w):
            faces.append([i + j for j in range(w)])
    solid(mat, [p for row in rows for p in row], faces, bev)


def block(mat, c, size, bev=0.1, rot=None):
    if rot is None:
        rot = M.Identity(3)
    x, y, z = V(size) * 0.5
    loft(
        mat,
        [
            [
                V(c) + rot @ V((i * x, j * y, k * z))
                for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))
            ]
            for k in (-1, 1)
        ],
        bev=bev,
    )


def rod(mat, a, b, w, h, bev=0.075):
    d = V(b) - V(a)
    block(
        mat,
        (V(b) + V(a)) * 0.5,
        (d.length, w, h),
        bev,
        d.to_track_quat("X", "Z").to_matrix(),
    )


def turn(mat, c, profile, axis="Z", n=24, arc=None):
    rot = (
        V((0, 0, 1))
        .rotation_difference(V({"X": (1, 0, 0), "Y": (0, 1, 0), "Z": (0, 0, 1)}[axis]))
        .to_matrix()
    )

    def point(t, r, h):
        return V(c) + rot @ V((r * cos(t), r * sin(t), h))

    if lod:
        # The inner wall must enclose the entire fan even between sampled radial directions.
        fraction = 0.62 if lod == 1 else 0.36
        if arc:
            n = max(2, round(n * fraction))
            if arc[1] - arc[0] > 6:
                n = max(n, 20 if lod == 1 else 16)
            if len(profile) == 11:
                profile = [
                    profile[i]
                    for i in (
                        (0, 2, 3, 4, 5, 7, 9, 10)
                        if lod == 1
                        else (0, 2, 3, 5, 8, 9, 10)
                    )
                ]
        else:
            n = max(6, round(n * fraction))
            if lod == 2 and len(profile) > 4:
                profile = [profile[i] for i in (0, len(profile) // 2, -1)]
    if arc:
        loft(
            mat,
            [[point(t, r, h) for r, h in profile] for t in np.linspace(*arc, n + 1)],
        )
    else:
        loft(mat, [[point(2 * pi * i / n, r, h) for i in range(n)] for r, h in profile])


def pin(mat, c, r, h, axis="Z", n=12, lip=0.06):
    w = h / 2
    b = min(lip, w * 0.8, r * 0.4) if not lod else 0
    profile = (
        [(r - b, -w), (r, -w + b), (r, w - b), (r - b, w)] if b else [(r, -w), (r, w)]
    )
    turn(mat, c, profile, axis, n)


def hoop(mat, c, r, w, h, axis="X", n=32):
    b = min(0.09, w * 0.34, h * 0.25)
    z = h / 2
    p = [(r - w, -z), (r - b, -z), (r, -z + b), (r, z - b), (r - b, z), (r - w, z)]
    turn(mat, c, p, axis, n, (0.001, 2 * pi - 0.001))
