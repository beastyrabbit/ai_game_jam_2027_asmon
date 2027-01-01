"""Displace the continuous skin before simplification, then cut on shared edges."""

from mathutils.bvhtree import BVHTree

paths = lines
tree = KDTree(sum(map(len, paths)))
samples = []
for j, path in enumerate(paths):
    length = 0
    side = V((1, 0, 0))
    for k, q in enumerate(path):
        if k:
            length += (q.xyz - path[k - 1].xyz).length
        axis = (
            path[min(k + 1, len(path) - 1)].xyz - path[max(0, k - 1)].xyz
        ).normalized()
        y = axis.cross(side).normalized()
        side = y.cross(axis)
        tree.insert(q.xyz, len(samples))
        samples.append((q.xyz, side, y, axis, length, j))
tree.balance()


def flow(p):
    _, idx, dist = tree.find(p)
    c, x, y, axis, h, j = samples[idx]
    v = p - c
    ang = atan2(v.dot(y), v.dot(x))
    return (ang / tau * (2 if not j else 1), (h + v.dot(axis)) / 1.86, j)


surface = BVHTree.FromObject(ob, bpy.context.evaluated_depsgraph_get())
scars = []
for z, x, r in [
    (2.86, -0.09, 0.12),
    (3.38, 0.12, 0.082),
    (4.59, -0.14, 0.17),
    (5.15, 0.25, 0.064),
    (6.67, 0.15, 0.14),
]:
    hit, n, _, _ = surface.ray_cast(
        V(
            (
                (spine(z / head.z).x if family == "Schirm" else (1.2 if z < 4 else 2.2))
                + x,
                -4,
                z,
            )
        ),
        V((0, 1, 0)),
    )
    if hit:
        scars.append((hit, r))
mesh = ob.data
mesh.update()
normals = [v.normal.copy() for v in mesh.vertices]
for vertex, normal in zip(mesh.vertices, normals):
    p = vertex.co.copy()
    x, y, z = p
    uv = flow(p)
    h = uv[1]
    # Elongated cells make recessed fissures with a raised, chipped shoulder.
    drift = V((x * 3.1 + 0.22 * sin(4 * h), y * 3.1 + 0.16 * cos(6 * h), z * 0.79))
    curl = noise.noise_vector(drift * 1.35, noise_basis="PERLIN_NEW")
    cell = drift * 1.92 + curl * 0.27
    d, _ = noise.voronoi(cell)
    edge = d[1] - d[0]
    split = abs(noise.noise(drift + curl * 0.19, noise_basis="PERLIN_NEW"))
    lift = 0.017 * noise.noise(drift * 1.9) + 0.014 * noise.noise(drift * 0.62)
    lift += 0.011 * exp(-(((edge - 0.18) / 0.12) ** 2)) - 0.021 * exp(
        -((edge / 0.065) ** 2)
    )
    lift += 0.011 * min(1, split * 3) - 0.027 * exp(-((split / 0.073) ** 2))
    lift *= min(1.04, max(0, (z + 0.01) * 2.45))
    for c, r in scars:
        delta = p - c
        if delta.length < r * 2.7:
            t = V((delta.x + 0.16 * delta.z, delta.y * 0.4, delta.z * 0.68)).length / r
            lift += r * (
                0.29 * exp(-(((t - 1.11) / 0.25) ** 2)) - 0.81 * exp(-((t / 0.61) ** 4))
            )
    vertex.co = p + normal * lift
mesh.update()


class Section(Shape):
    def mesh(self, name, scale):
        ob = super().mesh(name, scale)
        m = ob.data
        channel = m.uv_layers.new(name="Grain")
        blend = m.attributes.new("BarkBlend", "FLOAT", "POINT")
        for i, k in enumerate(self.weights):
            blend.data[i].value = k
        for face in m.polygons:
            u0 = self.flow[face.vertices[0]][0]
            for k, i in zip(face.loop_indices, face.vertices):
                u, v, _ = self.flow[i]
                channel.data[k].uv = (u - round(u - u0), v)
        m.normals_split_custom_set_from_vertices(self.normals)
        return ob


def sections(level, goal):
    modifier = ob.modifiers.new("Retain fissures", "DECIMATE")
    modifier.ratio = min(1, goal / len(ob.data.loop_triangles))
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.modifier_apply(modifier=modifier.name)
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    bmesh.ops.triangulate(bm, faces=list(bm.faces))
    print(
        "Non-manifold edges",
        [(len(e.link_faces), e.calc_length()) for e in bm.edges if not e.is_manifold][
            :8
        ],
        flush=True,
    )
    assert all(e.is_manifold for e in bm.edges)
    bm.normal_update()
    bm.verts.index_update()
    parts = [Section(level), Section(level)]
    ids = [{}, {}]
    tex = {v: flow(v.co) for v in bm.verts}
    borders = {
        v
        for e in bm.edges
        if tex[e.verts[0]][2] != tex[e.verts[1]][2]
        or abs(tex[e.verts[0]][0] - tex[e.verts[1]][0]) > 0.5
        for v in e.verts
    }
    for edge in bm.edges:
        a, b = edge.verts
        u, v, _ = tex[a]
        x, y, _ = tex[b]
        ratio = ((u - x) ** 2 + (v - y) ** 2) ** 0.5 / max(0.001, edge.calc_length())
        if ratio > 1.46 or ratio < 0.145:
            borders.update((a, b))
    if compact:
        # Project bark across folds when the cylindrical chart collapses or shears.
        for face in bm.faces:
            a, b, c = face.verts
            u, v, _ = tex[a]
            x, y, _ = tex[b]
            i, j, _ = tex[c]
            area = abs((x - u) * (j - v) - (y - v) * (i - u))
            if (
                area < 0.31 * face.calc_area()
                or area > 1.18 * face.calc_area()
                or any(e.calc_face_angle() > 0.91 for e in face.edges)
            ):
                borders.update(face.verts)
    kd = KDTree(len(borders))
    for v in borders:
        kd.insert(v.co, v.index)
    kd.balance()
    for part in parts:
        part.normals = []
        part.flow = []
        part.weights = []
    for f in bm.faces:
        idx = int(f.calc_center_median().z < 0.92)
        part = parts[idx]
        face = []
        for v in f.verts:
            if v not in ids[idx]:
                t = min(1, kd.find(v.co)[2] / 0.23)
                weight = t * t * (3 - 2 * t) * (0.83 if compact else 1)
                i = part.point(v.co.copy(), 0, 0.5, 0.5)
                ids[idx][v] = i
                part.wind[i] = (0, 0, 0, weight)
                part.flow.append(tex[v])
                part.normals.append(tuple(v.normal))
                part.weights.append(weight)
            face.append(ids[idx][v])
        part.faces.append(tuple(face))
    for a, b, r in hulls:
        parts[int((a.z + b.z) * 0.5 < 0.92)].hulls.append((a, b, r))
    shared = ids[0].keys() & ids[1].keys()
    assert len(shared) > 12
    print("Joint", level, len(shared), [len(p.faces) for p in parts], flush=True)
    for idx, part in enumerate(parts):
        part.locked = {ids[idx][v] for v in shared}
    bm.free()
    return parts
