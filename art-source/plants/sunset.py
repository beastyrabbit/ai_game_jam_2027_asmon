import numpy as np
import bpy


def sunset(draft, ceiling, sun=(-0.315, 0.066), companion=(-0.205, 0.166), width=1):
    w, h = (1600, 560) if draft else (3600, 1260)
    x = np.linspace(-width, width, w, dtype="f")[None, :]
    z = np.linspace(-0.28, ceiling, h, dtype="f")[:, None]
    seed = np.random.default_rng(42)

    def clouds(u, v):
        result = 0
        for i in range(9):
            a, b = u * (2**i), v * (2**i)
            l, k = np.floor(a).astype("i"), np.floor(b).astype("i")
            f, g = a - l, b - k
            f, g = f * f * (3 - 2 * f), g * g * (3 - 2 * g)
            t = seed.standard_normal((256, 256), dtype="f")

            def corner(j, m):
                return t[(k + j) % 256, (l + m) % 256]

            result += (
                (1 - g) * ((1 - f) * corner(0, 0) + f * corner(0, 1))
                + g * ((1 - f) * corner(1, 0) + f * corner(1, 1))
            ) * 0.57**i
        return result.astype("f")

    def sat(v):
        return np.clip(v, 0, 1)

    def blend(a, b, t):
        return a + (np.array(b, dtype="f") - a) * sat(t)[..., None]

    p = clouds(x * 4, z * 13)
    q = clouds(x * 8 + p * 0.23, z * 38 - x * x * 5 + p * 0.46)
    d = np.hypot(x - sun[0], z - sun[1])
    r = np.hypot(x - companion[0], z - companion[1])
    color = blend(np.array([1.7, 0.58, 0.21]), [0.133, 0.033, 0.098], (z - 0.012) * 5.7)
    color = blend(color, [0.048, 0.025, 0.075], (z - 0.15) * 6)
    color = color + np.exp(-d * 10)[..., None] * [2.2, 0.46, 0.075]
    color += sat((0.049 - d) * 2300)[..., None] * [6, 2.1, 0.19]
    color += sat((0.019 - r) * 2300)[..., None] * [3, 0.12, 0.17]
    mass = q * 0.42 + p * 0.29 + z * 2.7 - 0.41 - 0.84 * sat(1 - r * 16)
    rim = blend(np.array([1.7, 0.32, 0.11]), [0.32, 0.046, 0.069], z * 4 + p * 0.16)
    shadow = blend(
        np.array([0.34, 0.097, 0.097]), [0.049, 0.026, 0.057], z * 5 + q * 0.17
    )
    color = blend(color, blend(rim, shadow, mass * 3.1), mass * 6 - 0.35)
    if width > 1:
        color = blend(color, [4.6, 0.18, 0.55], sat((0.019 - r) * 1800))
    pixels = np.ones((h, w, 4), dtype="f")
    pixels[:, :, :3] = color
    im = bpy.data.images.new("Dusk sky", w, h, float_buffer=True)
    im.pixels.foreach_set(pixels.ravel())
    return im
