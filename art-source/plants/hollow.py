"""A single living bole for the 16 m hollow tree. Local coordinates in metres."""

from math import atan2
import bmesh


def hollow_tree(items):
    verts, faces, hulls = [], [], []

    def grow(profile, phase, collision=False):
        controls = [V(k) for k in profile]

        def sample(i, t):
            a, b, c, d = (
                controls[max(i - 1, 0)],
                controls[i],
                controls[i + 1],
                controls[min(i + 2, len(controls) - 1)],
            )
            return b + 0.5 * t * (
                (c - a)
                + t * ((2 * a - 5 * b + 4 * c - d) + t * (3 * b - a - 3 * c + d))
            )

        steps = 8
        path = [
            sample(i, j / steps) for i in range(len(controls) - 1) for j in range(steps)
        ] + [controls[-1]]
        sides = 48
        axis = V((1, 0, 0))
        rings = []
        for i, k in enumerate(path):
            center = k.xyz
            tangent = (
                path[min(len(path) - 1, i + 1)].xyz - path[max(0, i - 1)].xyz
            ).normalized()
            across = tangent.cross(axis).normalized()
            axis = across.cross(tangent)
            row = []
            for j in range(sides):
                u = tau * j / sides
                a = u + 0.18 * sin(center.z * 1.14 + phase) + 0.083 * center.z + phase
                r = k.w * (
                    1
                    + 0.113 * sin(5 * a)
                    + 0.086 * sin(9 * a + 0.4 * center.z)
                    + 0.054 * cos(3 * u + phase)
                    + 0.057 * sin(17 * a)
                )
                row.append(len(verts))
                verts.append(center + r * (axis * cos(u) + across * sin(u)))
            if rings:
                prev = rings[-1]
                for j in range(sides):
                    faces.append((prev[j - 1], prev[j], row[j], row[j - 1]))
            rings.append(row)
        faces.extend((tuple(reversed(rings[0])), tuple(rings[-1])))
        if collision:
            if controls[-1].z < 0:
                # Two tapered segments follow each low buttress.
                hulls.extend(
                    (controls[a].xyz, controls[b].xyz, controls[r].w * 0.84)
                    for a, b, r in [(1, 3, 1), (3, 4, 3)]
                )
            else:
                for i in range(0, len(controls) - 2, 2):
                    a, b = controls[i], controls[i + 2]
                    hulls.append((a.xyz, b.xyz, min(a.w, controls[i + 1].w) * 0.88))

    # Heartwood rises from one foot and divides above the soil.
    grow(
        [
            (0, 0, -0.55, 2.14),
            (-0.07, 0, 0.62, 1.94),
            (-0.15, 0.12, 1.98, 1.55),
            (0.08, 0.14, 3.04, 1.43),
            (-0.15, 0.19, 3.84, 1.13),
            (-0.57, 0.22, 4.78, 0.24),
        ],
        0.8,
        True,
    )
    grow(
        [
            (-0.32, 0.1, 1.55, 1.25),
            (-0.78, 0.07, 3.43, 1.07),
            (-1.62, 0.18, 4.77, 1.15),
            (-2.12, 0.36, 6.34, 1.09),
            (-2.64, 0.27, 7.53, 0.91),
            (-2.29, -0.13, 9.37, 0.67),
            (-1.37, -0.31, 10.79, 0.61),
            (0.04, -0.2, 11.94, 0.62),
            (0.12, 0.02, 13.43, 0.46),
            (0, 0, 14.57, 0.14),
        ],
        1.9,
        True,
    )
    grow(
        [
            (0.36, 0.1, 1.38, 1.23),
            (0.86, 0.06, 3.16, 1.14),
            (1.72, -0.16, 4.45, 1.04),
            (2.64, -0.42, 5.75, 0.91),
            (2.76, -0.44, 7.15, 0.78),
            (2.06, -0.55, 8.35, 0.94),
            (1.58, -0.38, 9.88, 0.79),
            (0.62, -0.36, 11.46, 0.65),
            (0.07, -0.12, 12.25, 0.48),
        ],
        3.3,
        True,
    )
    for sign in (-1, 1):
        grow(
            [
                (sign * 1.17, -0.28, 11, 0.51),
                (sign * 2.08, -0.14, 12.15, 0.42),
                (sign * 3.49, -0.13, 12.65, 0.34),
                (sign * 4.49, -0.1 - sign * 0.17, 13.52, 0.17),
            ],
            sign,
        )
    for j, (a, length, high, rad) in enumerate(
        [
            (-1.75, 3.65, 3.51, 0.59),
            (-0.89, 4.55, 4.07, 0.75),
            (-0.19, 3.97, 3.2, 0.69),
            (0.78, 4.26, 3.75, 0.66),
            (1.56, 3.58, 2.93, 0.64),
            (2.34, 4.31, 3.93, 0.64),
            (3.23, 4.88, 4.03, 0.86),
            (3.96, 3.21, 2.9, 0.55),
        ]
    ):

        def point(d, z, k, bend):
            x, y, _ = ray(a + bend) * d
            return (x, y, z, rad * k)

        bias = 0.18 * sin(j * 4)
        grow(
            [
                point(0.91, high, 0.44, 0),
                point(1.37, high * 0.67, 0.83, bias * 0.4),
                point(1.96, high * 0.33, 1, bias),
                point(length * 0.76, 0.49, 0.79, bias * 0.8),
                point(length, -0.19, 0.47, 0),
                point(length + 0.32, -1.06, 0.16, -0.08),
            ],
            a,
            True,
        )

    # Asymmetric ridges run from the root fans up into the fork.
    for j in range(15):
        a = j * 2.399
        d = ray(a)
        side = Z.cross(d)
        sign = 1 if d.x > 0 else -1
        profile = []
        for z, r, w in [
            (0.06, 2.44, 0.13),
            (0.74, 1.97, 0.26),
            (1.64, 1.71, 0.21),
            (2.62, 1.55, 0.18),
            (3.75, 1.35, 0.19),
            (4.76, 1.14, 0.12),
            (5.85, 0.67, 0.075),
        ]:
            p = (
                d * r
                + side * 0.12 * sin(j + z * 1.35)
                + V((sign * max(0, z - 2.6) * 0.57, 0.07, z))
            )
            profile.append((*p, w * (1 + 0.29 * sin(j))))
        grow(profile, a)
    m = bpy.data.meshes.new("Heartwood")
    m.from_pydata(verts, [], faces)
    ob = link("Heartwood", m)
    bpy.context.view_layer.objects.active = ob
    ob.select_set(True)
    m.remesh_voxel_size = 0.058
    m.use_remesh_preserve_volume = False
    bpy.ops.object.voxel_remesh()
    smooth = ob.modifiers.new("Soften forks", "SMOOTH")
    smooth.factor = 0.81
    smooth.iterations = 9
    bpy.ops.object.modifier_apply(modifier=smooth.name)
    # Only the main limbs reach the shoulder. Keep the existing crown forks.
    canopy = [it for it in items if it[1].z > 12]
    for key, p, rot, sc in items:
        if key == "Pilz":
            p = p.copy()
            p.x *= 0.91 if p.z < 9 else (0.84 if p.x > 0 else 0.78)
            canopy.append((key, p, rot, sc))
    result = []
    for level, target in enumerate((42800, 9900, 2350, 670)):
        copy = ob
        bpy.context.view_layer.objects.active = copy
        reduce = copy.modifiers.new("Bark detail", "DECIMATE")
        reduce.ratio = min(1, target / len(copy.data.loop_triangles))
        bpy.ops.object.modifier_apply(modifier=reduce.name)
        shell = copy.data
        bm = bmesh.new()
        bm.from_mesh(shell)
        bmesh.ops.triangulate(bm, faces=list(bm.faces))
        seed = max(bm.verts, key=lambda v: v.co.z)
        keep = {seed}
        pending = [seed]
        while pending:
            v = pending.pop()
            for e in v.link_edges:
                u = e.other_vert(v)
                if u not in keep:
                    keep.add(u)
                    pending.append(u)
        bmesh.ops.delete(
            bm, geom=[v for v in bm.verts if v not in keep], context="VERTS"
        )
        assert not any(not e.is_manifold for e in bm.edges)
        bm.to_mesh(shell)
        print("Trunk", level, len(shell.vertices), len(shell.polygons), flush=True)
        bm.free()
        if level < 3:
            shape = assemble(canopy, level)
        else:
            shape = Shape(3)
            for name, p, rot, scale in canopy:
                if name.startswith("Mantel"):
                    k = scale.x
                    shape.tube(
                        [p, p + Z * 0.09 * k, p + Z * 0.19 * k],
                        [k * 0.36, k * 0.684, k * 0.475],
                        6,
                        4,
                        wind=[0, 0.17, 0.34],
                        bark=True,
                    )
        start = len(shape.points)
        for v in shell.vertices:
            x, y, z = v.co
            shape.point(v.co.copy(), 0, (atan2(y, x) + pi) / tau, (z + 0.74) / 16.2)
        shape.faces.extend(tuple(start + i for i in f.vertices) for f in shell.polygons)
        shape.hulls = hulls
        result.append(shape)

    bpy.data.objects.remove(ob, do_unlink=True)
    bpy.data.meshes.remove(m)
    return result
