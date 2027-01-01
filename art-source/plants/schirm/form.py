"""One continuous sculpt. Local units are metres up to the FBX export."""

from math import atan2, exp
from mathutils import noise
import bmesh


def sculpt(seed, head, compact=False, family="Schirm"):
    rng = Random(seed)
    rand = rng.uniform
    trunk = Shape(0)
    traces = []

    def grow(controls, phase, detail=1, collision=False):
        pts = [V(k) for k in controls]

        def sample(i, t):
            a, b, c, d = (
                pts[max(0, i - 1)],
                pts[i],
                pts[i + 1],
                pts[min(len(pts) - 1, i + 2)],
            )
            return b + 0.5 * t * (
                c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * b - a - 3 * c + d))
            )

        if compact and pts[-1].z < 0:
            # Keep enough thickness through the voxel pass even below the mud line.
            for tip in pts[-3:]:
                tip.w = max(tip.w, 0.045)
            pts[-2].z = min(pts[-2].z, -0.035)
            pts[-1].z = -0.22
            pts[-1].xyz += (pts[-1].xyz - pts[-2].xyz).normalized() * 0.08
        steps = 6
        line = [
            sample(i, t / steps) for i in range(len(pts) - 1) for t in range(steps)
        ] + [pts[-1]]
        traces.append(line)
        if collision:
            hull_points = pts
            if family not in ("Schirm", "Hohl") and len(pts) > 6:
                stride = 3 if len(pts) > 16 or len(pts) == 9 else 2
                hull_points = pts[:-1:stride] + [pts[-1]]
            for a, b in zip(hull_points, hull_points[1:]):
                if min(a.w, b.w) > 0.105:
                    trunk.hulls.append((a.xyz, b.xyz, min(a.w, b.w) * 0.84))
        sides = 48 if detail else 14
        rings = []
        side = V((1, 0, 0))
        for i, k in enumerate(line):
            d = (
                line[min(i + 1, len(line) - 1)].xyz - line[max(0, i - 1)].xyz
            ).normalized()
            across = d.cross(side).normalized()
            side = across.cross(d)
            row = []
            for j in range(sides):
                u = tau * j / sides
                a = u + phase + 0.11 * sin(k.z * 1.83 + phase) + 0.089 * k.z
                r = k.w * (
                    1
                    + 0.086 * sin(5 * a)
                    + 0.046 * cos(9 * a + k.z)
                    + 0.034 * sin(17 * a)
                    + 0.06 * cos(3 * u - phase)
                )
                row.append(
                    trunk.point(k.xyz + r * (side * cos(u) + across * sin(u)), 0, 0, 0)
                )
            rings.append(row + [row[0]])
        trunk.strip(rings)
        trunk.faces.extend((tuple(reversed(rings[0][:-1])), tuple(rings[-1][:-1])))

    def spine(t):
        return V(
            (
                head.x * t**2.21 - 0.09 * sin(t * 9),
                head.y * t + 0.16 * sin(t * 6),
                t * head.z,
            )
        )

    if family == "Hohl":
        hollow_profiles(
            lambda path, phase, collision=False: grow(path, phase, 1, collision)
        )
    elif family == "Schirm":
        grow(
            [
                (*spine(t), r)
                for t, r in [
                    (0.136, 0.12),
                    (0.17, 0.49),
                    (0.213, 0.72),
                    (0.268, 0.682),
                    (0.35, 0.598),
                    (0.454, 0.508),
                    (0.57, 0.485),
                    (0.706, 0.401),
                    (0.79, 0.37),
                    (0.905, 0.325),
                    (1, 0.217),
                ]
            ],
            0.71,
            1,
            True,
        )
    else:
        crown_stems(family, grow)
    axes = list(traces)

    def fan(center, scale, turn, count):
        def base(t):
            return spine(t) if family == "Schirm" else Z * (t * head.z)

        def root(points, phase, detail=1, collision=False):
            grow(
                [(*(center + V(pt[:3]) * scale), pt[3] * scale) for pt in points],
                phase,
                detail,
                collision,
            )
            if detail:
                axes.append(traces[-1])

        # The outer buttresses grow from deep within the stem. Tangents flatten in the mud.
        for j in range(count):
            a = turn + j * tau / count - 1.42 + rand(-0.18, 0.18)
            d = ray(a)
            b = Z.cross(d)
            k = rand(0.82, 1.18)
            radius = rand(1.51, 2.14)
            height = rand(3.28, 5.21)
            if family not in ("Schirm", "Hohl", "Netzbogen"):
                height = rand(2.94, 3.39)
            twist = rand(-0.28, 0.28)

            def pos(t, z, s=0):
                if family == "Hohl" and z > 2.25:
                    # Follow the diverging sides of the opening instead of piercing it.
                    u = min(1, (z - 2.25) / (height - 2.25))
                    sign = 1 if center.x > 0 else -1
                    target = V((sign * min(1.11, 0.52 * (z - 2.25)), -sign * 0.14, z))
                    return (Z * z + d * t * radius + b * s).lerp(
                        target, u * u * (3 - 2 * u)
                    )
                if family not in ("Schirm", "Hohl", "Netzbogen") and z > 2.42:
                    # Steer the top into the central saddle, even on leaning trunks.
                    amount = min(1, (z - 2.42) / (height - 2.42))
                    return Z * min(z, 2.77) + (d * radius * t + b * s) * (1 - amount)
                return (
                    base(max(0, z / head.z))
                    + d * t * radius
                    + b * (s + twist * sin(t * 4.4) + 0.13 * sin(8 * t + j) * min(t, 1))
                    + Z * min(z, 0)
                )

            root(
                [
                    (*pos(t, z, s), r * k)
                    for t, z, s, r in [
                        (0.18, height, 0, 0.11),
                        (0.284, height * 0.815, 0, 0.225),
                        (0.36, 2.57, 0.021, 0.374),
                        (0.63, 2.02, 0.041, 0.328),
                        (0.842, 1.44, 0.015, 0.282),
                        (0.921, 0.92, -0.037, 0.246),
                        (1, 0.48, -0.12, 0.222),
                        (1.038, 0.246, 0.03, 0.19),
                        (1.13, 0.145, 0.34, 0.128),
                        (1.24, 0.088, 0.47, 0.103),
                        (1.365, -0.015, 0.43, 0.079),
                        (1.53, -0.21, 0.206, 0.023),
                    ]
                ],
                a,
                1,
                True,
            )
            for sign in (-1, 1):
                length = rand(0.59, 1.13)
                start = rand(0.72, 1.28)

                def fork(t, z, offset):
                    return pos(
                        0.932
                        + t * (0.25 + 0.125 * sin(5 * j + sign))
                        + 0.084 * sin(7 * t + sign) * t,
                        z,
                        sign * offset * length - 0.053 + 0.14 * sin(9 * t + j) * t,
                    )

                root(
                    [
                        (*fork(t, z, s), r * k)
                        for t, z, s, r in [
                            (0, start, 0, 0.11),
                            (0.08, start * 0.71, 0.12, 0.139),
                            (0.19, 0.38, 0.355, 0.108),
                            (0.47, 0.16, 0.507, 0.091),
                            (0.61, 0.071, 0.78, 0.068),
                            (0.8, 0.027, 0.96, 0.044),
                            (1, -0.16, 1.16, 0.019),
                        ]
                    ],
                    a + sign,
                    0,
                )
                for q in range(2):
                    v = ray(a + sign * (1.71 if q else 0.19))
                    origin = fork(0.47, 0.16, 0.507)
                    root(
                        [
                            (
                                *((origin + v * dist + b * offset * sign * 0.119).xy),
                                z,
                                r,
                            )
                            for dist, z, offset, r in [
                                (0, 0.16, 0, 0.055),
                                (0.16, 0.086, 0.39, 0.054),
                                (0.28, 0.054, 1, 0.04),
                                (0.46, 0.017, -0.25, 0.033),
                                (0.66, -0.09, 0, 0.015),
                            ]
                        ],
                        a + q,
                        0,
                    )

    if family == "Hohl":
        for sign in (-1, 1):
            fan(V((sign * 1.04, 0, 0)), 1.42, sign * 0.52, 5)
    elif family == "Schirm":
        fan(V(), 1, 0, 6)
    else:
        feet(family, fan)
    if family == "Schirm":
        # Long cambium folds and broken branch stubs, embedded before voxel fusion.
        for j in range(11):
            a = j * 2.399
            curve = []
            for t in grid(8):
                z = 2.21 + t * (2.63 + 1.21 * sin(j))
                p = spine(z / head.z) + ray(a + 0.32 * t + 0.116 * sin(5 * t + j)) * (
                    0.62 - 0.049 * (z - 2.6) - 0.25 * abs(2 * t - 1) ** 5
                )
                curve.append((*p, 0.077 + 0.079 * sin(pi * t)))
            grow(curve, a, 0)
        for h, a in [(3.3, -1.3), (4.14, 0.2), (6.09, 2.54), (7.7, -2.16)]:
            grow(
                [
                    (*(spine((h + lift) / head.z) + ray(a) * d), r)
                    for lift, d, r in [
                        (0, 0.19, 0.27),
                        (0.11, 0.51, 0.21),
                        (0.29, 0.683, 0.148),
                        (0.44, 0.726, 0.096),
                    ]
                ],
                a,
            )
    m = bpy.data.meshes.new("Sapwood")
    m.from_pydata(trunk.points, [], trunk.faces)
    ob = link("Union", m)
    bpy.context.view_layer.objects.active = ob
    ob.select_set(True)
    m.remesh_voxel_size = (
        0.027
        if family == "Schirm"
        else (
            0.039
            if family in ("Hohl", "Schleierbaum", "Zwillingskrone", "Stufenstamm")
            else 0.029
        )
    )
    m.use_remesh_preserve_volume = False
    bpy.ops.object.voxel_remesh()
    smooth = ob.modifiers.new("Grown forks", "SMOOTH")
    smooth.factor = 0.83
    smooth.iterations = 11
    bpy.ops.object.modifier_apply(modifier=smooth.name)
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    keep = {max(bm.verts, key=lambda v: v.co.z)}
    todo = list(keep)
    while todo:
        v = todo.pop()
        for e in v.link_edges:
            u = e.other_vert(v)
            if u not in keep:
                keep.add(u)
                todo.append(u)
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if v not in keep], context="VERTS")
    bmesh.ops.triangulate(bm, faces=list(bm.faces))
    bm.to_mesh(ob.data)
    bm.free()
    print("Fused", len(ob.data.vertices), flush=True)
    return ob, trunk.hulls, axes, spine
