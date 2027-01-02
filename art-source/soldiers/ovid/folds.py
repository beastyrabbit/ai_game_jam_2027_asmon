"""Fitted underlayer, bodice and heavy robe for the stationary costume study."""

import bpy
import numpy as np
from math import pi, tau
from study import grid, high, drape
from stitch import sample, normal, refine, cord, run, unit


def ramp(x):
    a = np.clip(x, 0, 1)
    return a * a * (3 - 2 * a)


def shell(name, p, mats, tiles, thickness):
    o = grid(name, p, mats["Pearl"], True)
    o.data.materials.append(mats["Linen"])
    uv = o.data.uv_layers.active.data
    coords = np.empty((len(uv), 2), "f")
    uv.foreach_get("uv", coords.ravel())
    coords *= tiles
    uv.foreach_set("uv", coords.ravel())
    high(o, 2, thickness)
    return o


def gown(objs, mats, out):
    for key in ("Ovid_Robe", "Ovid_Tunic"):
        objs[key].hide_render = True
    for upper in (True, False):
        a, t = np.meshgrid(
            np.linspace(-pi, pi, 113 if upper else 145),
            np.linspace(0, 1, 39 if upper else 45),
        )
        c, s = np.cos(a), np.sin(a)
        # A piece fixed at the yoke and gathered under the belt, and a skirt hanging from that belt.
        if upper:
            z = 157.4 - 46.6 * t
            x = np.interp(
                z,
                [110, 128, 146, 151, 154, 156, 157.4],
                [14.5, 15, 16, 15, 12.5, 10, 7.9],
            )
            y = np.interp(
                z,
                [110, 125, 147, 153, 156, 157.4],
                [20.1, 21.5, 24.3, 23.5, 17.4, 8.35],
            )
            side = ramp((np.abs(a) - 0.49) / 0.42)
            weight = side * ramp((z - 112) / 4.5) * ramp((155 - z) / 12)
            tension = 1.28 * np.exp(-(((z - 118) / 6.7) ** 2))
            v = z + 6 * np.sin(a * 2.35 - 0.4) + 0.47 * np.cos(7 * a)
            phase = 14 * a + 0.094 * z + 1.1 * np.sin(4 * a + z * 0.049)
            pleat = 0.93 * np.sin(phase) + 0.42 * np.sin(phase * 2 + 0.4)
            fold = weight * (
                0.37
                + tension
                + pleat
                + 0.71 * np.sin(1.05 * v)
                + 0.31 * np.cos(1.62 * v + 0.9)
            )
            edge = weight * 0.57 * np.sin(phase + 2.42 * t)
            offset = 0
        else:
            z = 111.2 - 105.4 * t
            x = 14.32 + 13.8 * t
            y = 19.9 + 18.4 * t**1.19
            offset = -2.1 * t
            phase = (
                17 * a
                + 1.13 * np.sin(4 * a + 0.79)
                + 0.71 * np.sin(7 * a + 0.55 * t)
                + 1.23 * t * np.sin(5 * a)
            )
            fall = 1.05 + 3.45 * t + 0.26 * np.sin(7 * a + 3 * t)
            pleat = (
                0.66
                - 1.82 * (0.5 + 0.5 * np.cos(phase)) ** 2.7
                + 0.3 * np.cos(23 * a + 2.1 * t)
                + 0.18 * np.sin(32 * a - 2 * t)
            )
            fold = (
                fall
                * pleat
                * (0.4 + 0.68 * ramp((np.abs(a) - 0.19) / 0.58))
                * ramp(t * 16)
            )
            fold += 0.44 * np.sin(11 * a + 0.34 * z) * ramp(t * 8) * np.exp(-2.8 * t)
            edge = (
                1.03 * np.sin(11 * a) + 0.52 * np.cos(7 * a) + 0.38 * np.sin(19 * a)
            ) * t**3
        start = np.stack([(x + fold) * c + offset, (y + fold) * s, z + edge], 2)
        proxy = grid(
            "Linen form",
            np.stack([(x - 2.2) * c + offset, (y - 2.35) * s, z], 2),
            flip=True,
        )
        label = "Bodice" if upper else "Skirt"
        sim = drape(start, [proxy], out, label)
        bpy.data.objects.remove(proxy, do_unlink=True)
        if upper:
            w = 0.76 * weight
        else:
            w = 0.61 * ramp(18 * t) * (0.44 + 0.56 * ramp((np.abs(a) - 0.38) / 0.44))
        # Resist excess bias stretch and allow the two edges of the back seam to agree.
        delta = sim - start
        shift = delta * np.minimum(
            1, 3.8 / np.maximum(0.001, np.linalg.norm(delta, axis=2, keepdims=True))
        )
        p = start + shift * w[..., None]
        p[:, 0] = p[:, -1] = (p[:, 0] + p[:, -1]) * 0.5
        if not upper:
            p[..., 2] += np.maximum(0, 2.4 - p[..., 2])
        shell(label, p, mats, (16, 6) if upper else (21, 13), 0.154 if upper else 0.245)
        if upper:
            continue
        f = refine(p, 2)
        n = -normal(f)
        # One continuous facing over the gathered hem. Repairs follow the simulated surface.
        for bottom, width, key in [(0, 0.039, "Braid"), (0.047, 0.006, "Couching")]:
            u, v = np.meshgrid(
                np.linspace(0, 1, len(f[0])),
                np.linspace(1 - bottom - width, 1 - bottom, 8),
            )
            q = sample(f, u, v) + 0.104 * sample(n, u, v)
            high(grid("Hem", q, mats[key], True), 1, 0.1)
        for t0 in (0, 0.011, 0.033, 0.041):
            u = np.linspace(0, 1, len(f[0]))
            v = np.full_like(u, 1 - t0)
            up = sample(n, u, v)
            q = sample(f, u, v) + 0.15 * up
            cord(q, up, 0.118 if not t0 else 0.072, mats["Couching"])
            if t0 == 0.033:
                run(q + 0.04 * up, up, 0.05, mats["Pearl"], 0.46)
        for sign in (-1, 1):
            for a0 in (0.038, 0.86):
                v = np.linspace(0.01, 1, 180)
                u = np.full_like(v, 0.5 + sign * a0 / tau)
                up = sample(n, u, v)
                q = sample(f, u, v) + 0.085 * up
                cord(q, up, 0.159, mats["Braid"])
                run(q + 0.139 * up, up, 0.061, mats["Couching"], 0.55)
            # A second, shorter side panel drawn from the same weighted folds.
            u, v = np.meshgrid(
                np.linspace(0.5 + sign * 1.04 / tau, 0.5 + sign * 0.49, 78),
                np.linspace(0, 1, 38),
            )
            v *= 0.72 + 0.1 * np.sin(9 * u + 0.34)
            q = sample(f, u, v) + sample(n, u, v) * (0.37 + v[..., None] * 2.73)
            if sign < 0:
                q = q[:, ::-1]
            shell("Side fall", q, mats, (8, 9), 0.164)
            d = refine(q, 2)
            up = -normal(d)
            cord(d[-1], up[-1], 0.23, mats["Braid"])
            i = 0 if sign == 1 else -1
            cord(d[:, i], up[:, i], 0.18, mats["Braid"])
        for a0, z0, count in [(-0.62, 13, 9), (0.46, 20, 6), (-0.88, 27, 5)]:
            v = 1 - (z0 + np.arange(count) * 0.92 - 5.8) / 105.4
            u = 0.5 + (a0 + np.arange(count) * 0.039) / tau
            up = sample(n, u, v)
            q = sample(f, u, v) + 0.128 * up
            cord(q, up, 0.092, mats["Hide"])
            for p0, b, d in zip(q, up, unit(np.gradient(q, axis=0))):
                axis = np.cross(d, b)
                path = np.array(
                    [
                        p0 + j * axis + (1 - j * j) * 0.14 * b
                        for j in np.linspace(-0.82, 0.82, 8)
                    ]
                )
                cord(path, np.broadcast_to(b, path.shape), 0.105, mats["Couching"])


def fastener(p, mats):
    # A saddle of stitched hide wraps the loose tip into the black stole.
    a = np.linspace(0, tau, 49)[:, None]
    axis = unit(np.array([0.887, -0.274, 0.41]))
    side = unit(np.cross([0, 0, 1], axis))
    up = np.cross(axis, side)
    center = p[1, 2] + axis * 1.67 + np.array([0.22, 0.91, -0.73])

    def button(origin, profile, key):
        ring = side * np.cos(a) + up * np.sin(a)
        return grid(
            "Shoulder catch",
            np.stack([origin + axis * h + ring * r for h, r in profile]),
            mats[key],
        )

    u, v = np.meshgrid(np.linspace(-1, 1, 13), np.linspace(-1, 1, 23))
    tab = (
        center
        + side * (4.08 * v + 0.46 * u)[..., None]
        + up * (1.34 * u * (1 - 0.29 * v * v) - 0.73 * v)[..., None]
        + axis * (0.28 - 1.25 * v * v - 0.22 * u * u)[..., None]
    )
    high(grid("Keeper", tab, mats["Hide"], True), 2, 0.35)
    for i in (1, -2):
        run(
            tab[:, i] + axis * 0.031,
            np.broadcast_to(axis, tab[:, i].shape),
            0.052,
            mats["Couching"],
            0.31,
        )
    for j in (2, -3):
        button(
            tab[j, 6], [(-0.45, 0.29), (0.1, 0.33), (0.21, 0.25), (0.24, 0.01)], "Gilt"
        )
    button(
        center,
        [(-2.01, 0.91), (0.27, 1.35), (0.46, 1.38), (0.58, 1.24), (0.64, 0.02)],
        "Brass",
    )
    button(center, [(0.57, 1.095), (0.674, 1.04), (0.68, 0.012)], "Niello")
    button(
        center, [(0.639, 0.73), (0.749, 0.71), (0.823, 0.536), (0.857, 0.01)], "Gilt"
    )
    button(center, [(0.834, 0.278), (0.868, 0.256), (0.875, 0.004)], "Niello")


def contact(x, y, z):
    def spot(u, r):
        return np.exp(-np.square(u / r))

    hem = ramp((21 - z + 1.93 * np.sin(y * 0.46) + 1.4 * np.sin(x * 0.68)) / 17)
    dust = 0.89 * hem**1.4
    dust += 0.29 * spot(z - 110.2, 4.45) * spot(abs(y) - 14, 12)
    # Dirt clings to the low folds. Darker oil sits where the hands, tools and stock rub.
    cuff = spot(z - 106 - 0.168 * (x - 9), 4.3) * spot(abs(y) - 31, 6.6)
    oil = 0.69 * cuff * (0.73 + 0.24 * np.sin(1.7 * y + 0.31 * z))
    oil += 0.49 * spot(z - 111 + 0.17 * y, 2.25) * spot(y - 11, 7) * ramp(x / 12)
    oil += (
        0.42 * spot(z - 137 + 0.86 * (y + 16), 6.2) * spot(y + 16, 6.75) * ramp(x / 9)
    )
    oil += 0.28 * spot(z - 117, 2.6) * spot(y + 16, 4.7) * ramp(x / 10)
    return dust, oil


def stain(sc):
    for ob in sc.objects:
        if ob.type != "MESH" or ob.hide_render:
            continue
        me = ob.data
        xyz = np.empty((len(me.vertices), 3), "f")
        me.vertices.foreach_get("co", xyz.ravel())
        x, y, z = xyz.T

        dust, oil = contact(x, y, z)
        attr = me.color_attributes.new(
            name="Handling", type="BYTE_COLOR", domain="POINT"
        )
        attr.data.foreach_set(
            "color",
            np.stack([dust, oil, 0 * x, np.ones(len(x))], 1).astype("f").ravel(),
        )
