"""Small curled scales in a common coordinate space across the two modules."""

exec((src / "shore/surfaces.py").read_text())
material = material.copy()
material.name = "M_Schirmrinde"
nt = material.node_tree
bs = nt.nodes["Principled BSDF"]
geo = node("NewGeometry")
col = bs.inputs[0].links[0].from_socket
normal = bs.inputs["Normal"].links[0].from_socket


def vector_op(kind, a, b):
    v = node("VectorMath", a, b)
    v.operation = kind
    return v.outputs[0]


p = node("TexCoord").outputs["Object"]
if "profile" in globals():
    from math import radians

    w, h = profile["plateCm"]
    rot = node("VectorRotate")
    rot.rotation_type = "Y_AXIS"
    setin(rot, "Vector", p)
    setin(rot, "Angle", radians(profile["angle"]))
    uv = vector_op("MULTIPLY", rot.outputs[0], (1 / w, 1 / w, 1 / h))
    col = tint(col, tuple(profile["tint"]))
    flecks = node("TexNoise", vector_op("MULTIPLY", p, (0.031, 0.031, 0.018)))
    setin(flecks, "Scale", 1)
    setin(flecks, "Detail", 6)
    wet = profile["cover"]
    amount = remap(flecks.outputs[0], 0.71 - 0.37 * wet, 0.88 - 0.37 * wet)
    col = mix(mul(amount, 0.72), col, tint(col, tuple(x * 6 for x in profile["moss"])))
else:
    uv = vector_op("MULTIPLY", p, (0.164, 0.164, 0.038))
grain = node("TexNoise", uv)
setin(grain, "Detail", 5)
setin(grain, "Scale", 2.4)
offset = vector_op("MULTIPLY", grain.outputs["Color"], (0.94, 0.94, 0.31))
cell = node("TexVoronoi", vector_op("ADD", uv, offset))
cell.feature = "DISTANCE_TO_EDGE"
setin(cell, "Scale", 1)
edge = cell.outputs["Distance"]
ridge = remap(edge, 0.006, 0.084)
lip = mul(ridge, remap(edge, 0.053, 0.155, 1, 0))
strength = remap(grain.outputs[0], 0.28, 0.67, 0.19, 0.83)
shade = mix(ridge, tint(col, (0.24, 0.19, 0.13)), tint(col, (1.02, 1.03, 1.02)))
shade = mix(lip, shade, tint(col, (1.32, 1.23, 1.09)))
setin(bs, 0, mix(strength, col, shade))
setin(bs, "Normal", relief(mul(strength, plus(ridge, mul(0.45, lip))), 0.47, normal))
