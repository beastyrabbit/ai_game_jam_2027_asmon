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
