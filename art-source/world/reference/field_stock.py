"""One atlas, one slot. Map each separate formed piece to the edges of its own finish."""

import bpy
import common
from mathutils import Vector

order = [
    "Casting",
    "Parker",
    "Vermilion",
    "Bone",
    "Stripe",
    "Bright",
    "Boot",
    "Brass",
    "Burnt",
    "Grease",
    "Duck",
    "Lint",
    "Locker",
    "Tag",
    "Order",
    "Badge",
]
aliases = {
    "Iron": "Casting",
    "Plate": "Parker",
    "Primer": "Vermilion",
    "Enamel": "Bone",
    "Ochre": "Stripe",
    "Zinc": "Bright",
    "Rubber": "Boot",
}
name = "Ref_Mill"


def add(bank, specs, folder):
    specs[name] = {
        "base": "../service/Mill_C.png",
        "control": "../service/H_Mill.png",
        "colorLinear": [1, 1, 1],
        "repeatM": 4,
        "bumpM": 0.0012,
        "bumpStrength": 0.45,
    }
    m = common.material(name, (0.15, 0.14, 0.12))
    nodes = m.node_tree.nodes
    link = m.node_tree.links.new
    bs = next(q for q in nodes if q.type == "BSDF_PRINCIPLED")
    for key in ("base", "control"):
        t = nodes.new("ShaderNodeTexImage")
        t.image = bpy.data.images.load(
            str(folder / specs[name][key]), check_existing=True
        )
        if key != "base":
            t.image.colorspace_settings.name = "Non-Color"
        if key == "base":
            link(t.outputs[0], bs.inputs["Base Color"])
        if key == "control":
            n = nodes.new("ShaderNodeSeparateColor")
            link(t.outputs[0], n.inputs[0])
            bump = nodes.new("ShaderNodeBump")
            bump.inputs["Strength"].default_value = 0.45
            bump.inputs["Distance"].default_value = 0.0012
            link(n.outputs[0], bump.inputs["Height"])
            link(bump.outputs[0], bs.inputs["Normal"])
            link(n.outputs[1], bs.inputs["Roughness"])
            link(n.outputs[2], bs.inputs["Metallic"])
    return {**bank, **dict.fromkeys(order + list(aliases), m)}


def capture(p):
    solid = p.solid
    p.ranges = []

    def save(rows, mat, collision=False):
        p.ranges.append((len(p.v), len(p.f), len(rows[0]), len(rows)))
        solid(rows, mat, collision)

    p.solid = save


def project(p, mesh):
    data = mesh.uv_layers.active.data
    for first, start, width, count in p.ranges:
        pts = list(map(Vector, p.v[first : first + width * count]))
        lo = Vector([min(v[k] for v in pts) for k in range(3)])
        size = Vector([max(max(v[k] for v in pts) - lo[k], 0.000001) for k in range(3)])
        for face in range(start, start + width * (count - 1) + 2):
            key = aliases.get(p.slots[face], p.slots[face])
            if key not in order:
                continue
            tile = order.index(key)
            poly = mesh.polygons[face]
            drop = max(range(3), key=lambda j: abs(poly.normal[j]))
            a, b = ((1, 2), (0, 2), (0, 1))[drop]
            for loop in poly.loop_indices:
                idx = mesh.loops[loop].vertex_index - first
                xyz = pts[idx] - lo
                u, v = xyz[a] / size[a], xyz[b] / size[b]
                # Two equal circular sections. One full turn, one seam.
                if count == 2 and width >= 6 and face < start + width:
                    u = idx // width
                    v = (face - start + int(idx % width != (face - start))) / width
                if key in ("Tag", "Order"):
                    u, v = v, u
                if key == "Badge" and poly.normal[0] < 0:
                    u = 1 - u
                data[loop].uv = (
                    (tile % 4 + (0.012 + 0.976 * u)) * 0.25,
                    1 - (tile // 4 + (0.988 - 0.976 * v)) * 0.25,
                )
    # Merge slots without changing the UV islands or other surface assignments.
    slots = list(mesh.materials)
    unique = list(dict.fromkeys(slots))
    indices = [unique.index(slots[f.material_index]) for f in mesh.polygons]
    mesh.materials.clear()
    for mat in unique:
        mesh.materials.append(mat)
    mesh.polygons.foreach_set("material_index", indices)
