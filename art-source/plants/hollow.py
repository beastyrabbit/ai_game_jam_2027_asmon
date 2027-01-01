"""A single living bole for the 16 m hollow tree. Local coordinates in metres."""

from math import atan2
import bmesh
from mathutils import noise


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
            for i in range(0, len(controls) - 2, 2):
                a, b = controls[i], controls[i + 2]
                hulls.append((a.xyz, b.xyz, min(a.w, controls[i + 1].w) * 0.88))

    # A shared saddle, above the landing points of all three root fans.
    grow(
        [
            (0, 0, 2.38, 0.16),
            (-0.07, 0, 2.95, 0.87),
            (0.08, 0.14, 3.54, 1.04),
            (-0.15, 0.19, 4.04, 0.91),
            (-0.57, 0.22, 4.78, 0.24),
        ],
        0.8,
        True,
    )
    grow(
        [
            (-0.85, 0.1, 2.64, 0.37),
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
            (0.97, 0.1, 2.51, 0.32),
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
    collar(grow)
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
    canopy = [it for it in items if it[1].z > 12 and it[0] != "Pilz"]
    result = []
    for level, target in enumerate((68200, 14800, 3900, 1460)):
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
        trim(bm, level)
        shell = bpy.data.meshes.new("Cut")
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
        shape.grain = {}
        shape.patches = {}
        for v in shell.vertices:
            x, y, z = v.co
            grain = V(
                (x * 2.6 + 0.32 * sin(1.8 * z), y * 2.6 + 0.27 * cos(2.2 * z), z * 0.63)
            )
            crack = abs(noise.noise(grain, noise_basis="PERLIN_NEW"))
            h = (
                0.121 * min(crack, 0.62)
                - 0.032 * max(0, 1 - crack * 6)
                + 0.016 * noise.noise(grain * 3.5)
            )
            j = min(
                range(len(SEATS)), key=lambda i: (center(i, z) - v.co).length_squared
            )
            if z >= SEATS[j][2] - 0.15 or (v.co - center(j, z)).length > 1.04:
                j = -1
            shape.patches[len(shape.points)] = (
                j,
                0 if abs(x) < 0.85 else (1 if x > 0 else -1),
            )
            shape.point(
                v.co
                + v.normal
                * h
                * (1, 0.7, 0.25, 0)[level]
                * min(1, max(0, (z - CUT - 0.17) * 3)),
                0,
                (atan2(y, x) + pi) / tau,
                (z + 0.74) / 16.2,
            )
        shape.faces.extend(tuple(start + i for i in f.vertices) for f in shell.polygons)
        shape.hulls = hulls
        result.append(shape)
        bpy.data.meshes.remove(shell)

    bpy.data.objects.remove(ob, do_unlink=True)
    bpy.data.meshes.remove(m)
    return result
