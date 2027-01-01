"""Two cloth studies in metres. Only the settled vertices are used for static geometry."""

import json
import sys
from math import cos, isfinite, pi, sin
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import bpy
import common
from forms import Part
from metal import block


def bed(t, v):
    # The first 18 centimetres turn back over the quilt.
    x = 1.101 - 1.67 * t
    z = 0.742 + 0.037 * sin(17 * t + 3 * v) + 0.022 * cos(13 * v - 14 * t) + 0.028 * sin(21 * v + 7 * t)
    if t > 0.882:
        angle = min(pi, (t - 0.882) * pi / 0.052)
        x = 1.101 - 1.67 * 0.882 - 0.026 * sin(angle) + max(0, t - 0.934) * 1.67
        z += 0.049 * (1 - cos(angle))
    return (x + 0.019 * sin(8 * v), 1.216 * (v - 0.54) + 0.025 * sin(9 * t), z)


def curtain(t, v):
    # Material gathered along a bar. The narrow scallops are free between the rings.
    a = 16 * pi * t + 0.46 * sin(14 * t + v) + v * sin(8 * t + 2 * v)
    x = 0.059 * sin(a) + v * (0.045 * cos(21 * t + 4 * v) + 0.088 * sin(9 * t - 4 * v))
    y = 0.78 + 1.62 * t + 0.093 * sin(4 * t + v) * v
    return (x, y, 2.52 - 2.32 * v - 0.034 * sin(8 * pi * t) ** 2)


def solve(out, name, point, nx, ny, frames):
    sc = common.reset()
    sc.render.fps = 30
    sc.frame_end = frames
    if name == "bed":
        p = Part(0)
        block(p, "Pad", (0, 0, 0.446), (2, 0.8, 0.142), radius=0.057)
        pad = p.object("Pad", {"Pad": common.material("Pad", (0.3, 0.3, 0.3))})
        pad.modifiers.new("Collision", "COLLISION")
        pad.collision.thickness_outer = 0.012
        pad.collision.cloth_friction = 14
    w = nx + 1
    pts = [point(i / nx, j / ny) for j in range(ny + 1) for i in range(w)]
    faces = [(q, q + 1, q + 1 + w, q + w) for j in range(ny) for i in range(nx) for q in (i + j * w,)]
    obj = common.mesh_object(name, pts, faces)
    mod = obj.modifiers.new("Cloth", "CLOTH")
    mod.point_cache.frame_end = frames
    s = mod.settings
    s.quality = 7
    s.mass = 0.21
    s.tension_stiffness = 33
    s.compression_stiffness = 29
    s.shear_stiffness = 12
    s.bending_stiffness = 0.44 if name == "bed" else 0.18
    s.air_damping = 3 if name == "bed" else 9
    c = mod.collision_settings
    c.use_collision = name == "bed"
    c.collision_quality = 4
    c.distance_min = 0.008
    c.use_self_collision = True
    c.self_distance_min = 0.009 if name == "bed" else 0.003
    if name == "curtain":
        group = obj.vertex_groups.new(name="Rings")
        group.add(list(range(0, nx + 1, nx // 8)), 1.0, "REPLACE")
        s.vertex_group_mass = group.name
        s.pin_stiffness = 1
    for frame in range(1, frames + 1):
        sc.frame_set(frame)
        dg = bpy.context.evaluated_depsgraph_get()
        evaluated = obj.evaluated_get(dg)
        if frame % 10 == 0:
            print(name, frame, flush=True)
    data = [list(v.co) for v in evaluated.data.vertices]
    assert len(data) == len(pts) and all(isfinite(x) and abs(x) < 4 for p in data for x in p)
    assert min(p[2] for p in data) > 0
    print(name, [(min(k), max(k)) for k in zip(*data, strict=True)], flush=True)
    # Downsample the settled surface on its original grid. Keep the hem and every ring.
    grid = [
        [[round(x, 5) for x in data[i + j * w]] for i in range(0, nx + 1, 2)] for j in range(0, ny + 1, 2)
    ]
    (out / (name + ".json")).write_text(json.dumps(grid, separators=(",", ":")) + "\n")


if __name__ == "__main__":
    out = Path(sys.argv[-1]).resolve()
    assert not out.is_relative_to(Path(common.ROOT))
    out.mkdir(exist_ok=True, parents=True)
    solve(out, "bed", bed, 72, 48, 42)
    solve(out, "curtain", curtain, 96, 60, 88)
