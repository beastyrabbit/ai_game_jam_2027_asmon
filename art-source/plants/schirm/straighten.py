"""Use the exported Schirm topology. Re-running voxel reduction may change its rim."""


def offset(z):
    t = min(1, max(0, (z - 1.6) / 5))
    return (Z * z - spine(z / head.z)) * t * t * (3 - 2 * t)


class VineStem:
    def __init__(self, m, hulls):
        self.source = m
        self.hulls = [(a + offset(a.z), b + offset(b.z), r) for a, b, r in hulls]

    def mesh(self, name, scale):
        m = self.source
        m.name = name
        m.materials[0] = mat
        normals = [None] * len(m.vertices)
        for loop, n in zip(m.loops, m.corner_normals):
            normals[loop.vertex_index] = n.vector.copy()
        for v, normal in zip(m.vertices, normals):
            z = v.co.z / scale
            if z <= 1.6:
                continue
            derivative = (offset(z + 0.001) - offset(z - 0.001)) * 500
            normal.z -= normal.dot(derivative)
            normal.normalize()
            v.co += offset(z) * scale
        m.update()
        m.normals_split_custom_set_from_vertices(normals)
        return link(name, m)


with bpy.data.libraries.load(str(cache / "Schirm.blend"), link=False) as (a, b):
    b.meshes = [f"SM_Schirm_Stamm_LOD{i}" for i in range(4)]
levels = [
    (VineStem(m, [h for h in hulls if (h[0].z + h[1].z) * 0.5 >= 0.92]), None)
    for m in b.meshes
]
