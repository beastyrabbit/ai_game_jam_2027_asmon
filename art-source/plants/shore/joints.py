"""Grow fluted shoulders across the cut ends of the old branch segments."""

import bmesh

bm = bmesh.new()
bm.from_mesh(hollow)
uv_layer = bm.loops.layers.uv.active
ends = [
    f
    for f in bm.faces
    if len(f.verts) >= 6 and f.calc_area() > 1240 and f.calc_center_median().z > 50
]
for end in ends:
    center = end.calc_center_median()
    normal = end.normal.copy()
    ring = list(end.verts)
    radius = sum((v.co - center).length for v in ring) / len(ring)
    bm.faces.remove(end)
    old = ring
    for distance, scale in ((0.24, 0.88), (0.53, 0.58), (0.73, 0.09)):
        new = []
        for i, v in enumerate(ring):
            offset = v.co - center
            ridge = 0.14 * sin(i * 2.7 + center.x * 0.2)
            new.append(
                bm.verts.new(
                    center
                    + offset * scale * (1 + ridge)
                    + normal * radius * (distance + ridge * 0.71)
                )
            )
        for i in range(len(ring)):
            f = bm.faces.new((old[i - 1], old[i], new[i], new[i - 1]))
            f.smooth = True
            for loop, coord in zip(
                f.loops, [(0.05, 0.6), (0.2, 0.6), (0.2, 0.8), (0.05, 0.8)]
            ):
                loop[uv_layer].uv = coord
        old = new
    cap = bm.faces.new(old)
    for loop in cap.loops:
        loop[uv_layer].uv = (0.18, 0.74)
bm.normal_update()
bm.to_mesh(hollow)
bm.free()
