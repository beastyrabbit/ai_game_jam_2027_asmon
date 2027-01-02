"""Refit the workshop sample in the relaxed pose, with its embroidery attached."""

from math import sin, cos, atan2, pi
from mathutils import Vector as V
import bpy


def ease(a):
    t = min(1, max(0, a))
    return t * t * (3 - 2 * t)


def cut(base, Cloth, angles, *, inset=False):
    for name in (
        "Ovid_Mantle",
        "Ovid_Epaulette",
        "Ovid_Tunic",
        "Ovid_Sleeve_l",
        "Ovid_Sleeve_r",
    ):
        ob = bpy.data.objects[name]
        for v in ob.data.vertices:
            weights = [
                base[ob.vertex_groups[g.group].name] * g.weight for g in v.groups
            ]
            m = sum(weights[1:], weights[0])
            x, y, z = m @ v.co
            s = 1 if y > 0 else -1
            r = abs(y)
            if name == "Ovid_Tunic":
                a = atan2(r, x)
                w = ease((a - 0.49) / 0.5) * ease((z - 114) / 4) * ease((144 - z) / 19)
                ridge = z + 4 * sin(3 * a + 0.3 * s) + 1.4 * cos(6 * a)
                bulge = w * (0.82 + 0.95 * sin(0.87 * ridge) + 0.48 * cos(1.7 * ridge))
                x += bulge * cos(a)
                y += s * bulge * sin(a)
            elif "Sleeve" in name:
                side = name[-1]
                elbow = (
                    base["lowerarm_" + side]
                    @ bpy.data.objects["Armature"]
                    .data.bones["lowerarm_" + side]
                    .head_local
                )
                t = ease((z - 111) / 5) * ease((135 - z) / 6)
                u = min(1, max(0, (z - 106) / 18))
                dx = x - (10.4 * (1 - u) + elbow.x * u)
                dy = r - 30.5
                a = atan2(dy, dx)
                f = z + 1.6 * sin(2 * a + 0.42 * s) + 0.85 * sin(3 * a + 0.25 * z)
                d = t * (
                    1.55
                    + 1.05 * sin(f * 1.03)
                    + 0.36 * cos(f * 1.79)
                    + 0.38 * cos(7 * a + 0.46 * z)
                )
                x += cos(a) * d
                y += s * sin(a) * d
                z -= t * (0.86 + 0.56 * sin(3 * a + 0.18 * z))
            else:
                short = name.endswith("Epaulette")
                front = ease((x + 1) / 14)
                outer = ease((r - 16) / 26)
                fall = ease((157 - z) / (17 if short else 29))
                # A bias cut, high at the placket, drops behind the elbow.
                lift = (8.1 if short else 13.6) * front * (1 - 0.59 * outer)
                z += fall * (lift - 4.9 * outer) - 1.9 * ease((r - 17) / 15)
                gather = sin(0.55 * r + 0.16 * z + 0.44 * s) + 0.42 * cos(
                    0.9 * r + 0.18 * z
                )
                x -= (
                    front
                    * ease((r - 14) / 15)
                    * (5.6 if short else 5.95)
                    * ease((158 - z) / 13)
                )
                x += front * fall * gather * (0.62 if short else 1.67)
                y -= s * outer * (6.85 if short else 5.15)
                y += s * 0.84 * outer * fall * sin(0.48 * x + 0.11 * z)
            v.co = m.inverted() @ V((x, y, z))
        ob.data.update()
    # Restrained weave, allowing the broad folds to read from a distance.
    for o in bpy.context.scene.objects:
        if o.type != "MESH" or not o.data.uv_layers:
            continue
        uv = o.data.uv_layers.active.data
        for f in o.data.polygons:
            key = o.data.materials[f.material_index].name
            if key.endswith(("Pearl", "Ink")):
                for idx in f.loop_indices:
                    uv[idx].uv *= 1.83 if key.endswith("Pearl") else 2.4
    for s, k in ((1, "l"), (-1, "r")):
        p = Cloth("Ovid_Cuff_" + k, "lowerarm_" + k)

        def cuff(a, t, d=0):
            r = 6.01 + 0.57 * t + 0.24 * cos(2 * pi * t) + 0.21 * cos(3 * a) + d
            arm = bpy.data.objects["Armature"]
            wrist = base["hand_" + k] @ arm.data.bones["hand_" + k].head_local
            elbow = base["lowerarm_" + k] @ arm.data.bones["lowerarm_" + k].head_local
            q = wrist.lerp(elbow, t * 0.42) + V(
                (r * cos(a), s * r * sin(a), 0.42 * sin(a) + 0.9 * t * cos(2 * a))
            )
            inv = base["lowerarm_" + k].inverted() @ q
            return q + base["lowerarm_" + k].to_3x3() @ V(
                (0.47, s * 1.48, -2.36)
            ) * ease((121 - inv.z) / 10)

        for t in (0.23, 0.75):
            p.tube("Couching", [cuff(a, t) for a in angles(24)], 0.145, 5, False)
        # Turn the study cords under the binding at both ends.
        span = (0.105, 0.27, 0.5, 0.73, 0.895) if inset else (0, 0.25, 0.5, 0.75, 1)
        for a in (-0.43, 0.37):
            p.tube("Couching", [cuff(a, t) for t in span], 0.135, 5)
        for t in (0.34, 0.65):
            p.tube(
                "Gilt",
                [cuff(-0.04, t, d) for d in (-0.16, 0.22, 0.46, 0.54)],
                [0.72, 0.87, 0.68, 0.34],
                10,
            )
            p.tube("Niello", [cuff(-0.04, t, d) for d in (0.5, 0.61)], 0.29, 8)
        p.finish()
