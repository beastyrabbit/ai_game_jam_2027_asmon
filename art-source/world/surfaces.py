"""Tileable channel maps for the Unreal world materials. No image inputs."""

import bpy
import finish
import numpy as np


def maps(directory, palette):
    result = {}
    for i, (name, (color, roughness, metal, glow)) in enumerate(palette.items()):
        if name in finish.RECIPES:
            continue
        size = 256
        rng = np.random.default_rng(i + 105)

        def noise(nx, ny):
            a = rng.uniform(-1, 1, (ny, nx))

            def interp(n, axis):
                u = np.arange(size) * n / size
                k = u.astype(int)
                t = u - k
                t = t * t * (3 - 2 * t)
                return k, (k + 1) % n, t.reshape((-1, 1) if axis else (1, -1))

            x, x1, u = interp(nx, False)
            y, y1, v = interp(ny, True)
            b = a[:, x] * (1 - u) + a[:, x1] * u
            return b[y] * (1 - v) + b[y1] * v

        grain = sum(noise(n, n) * 0.76**j for j, n in enumerate((4, 8, 16, 32, 64, 128, 256)))
        streaks = noise(48, 4)
        wear = np.maximum(0, streaks + grain * 0.25 - 0.36)
        face = np.clip(0.64 + grain * 0.14 - wear * 0.3, 0.13, 0.98)
        rough = np.clip(roughness * (1 + grain * 0.31 + 0.35 * wear), 0, 1)
        if name in ("Kante", "Rille"):
            rough = np.clip(rough, 0.90 * roughness, 1.10 * roughness)
        height = np.clip(0.5 + grain * 0.085 + noise(size // 2, size // 2) * 0.06, 0.08, 0.92)
        image = bpy.data.images.new("T_" + name, size, size, alpha=False)
        image.colorspace_settings.name = "Non-Color"
        image.pixels.foreach_set(
            np.stack((face, rough, height, np.ones_like(face)), axis=-1).astype("float32").ravel()
        )
        file = directory / ("T_" + name + ".png")
        image.filepath_raw = str(file)
        image.file_format = "PNG"
        image.save()
        bpy.data.images.remove(image)
        result["M_" + name] = {
            "map": file.name,
            "baseLinear": color,
            "metallic": metal,
            "emission": glow,
            "bytes": file.stat().st_size,
        }
    return result
