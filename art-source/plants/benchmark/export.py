"""Run via plants.py -- benchmark CACHE, using the existing FBX LOD writer."""

import numpy as np

cache = Path(sys.argv[-1])
folder = out / "benchmark"
solid = bpy.data.materials.new("M_Krone")
cutout = bpy.data.materials.new("M_Bueschel")
billboard = bpy.data.materials.new("M_WaldBild")


class Baked:
    hulls = []

    def mesh(self, name, scale):
        with np.load(cache / (name + ".npz")) as file:
            data, tri, slots = file["data"], file["tri"], file["slots"]
        m = bpy.data.meshes.new(name)
        m.from_pydata(data[:, :3].tolist(), [], tri.tolist())
        assert not m.validate()
        uv = m.uv_layers.new(name="Surface")
        uv.data.foreach_set("uv", np.ascontiguousarray(data[tri.ravel(), 3:5]).ravel())
        colors = m.color_attributes.new(name="Wind", type="BYTE_COLOR", domain="POINT")
        colors.data.foreach_set("color", np.ascontiguousarray(data[:, 5:9]).ravel())
        if "Bild" in name:
            m.materials.append(billboard)
        else:
            m.materials.append(solid)
            m.materials.append(cutout)
            m.polygons.foreach_set("material_index", slots)
            m.polygons.foreach_set("use_smooth", slots == 0)
        return link(name, m)


for i in range(3):
    export("SM_Wald_Krone" + str(i), [Baked() for _ in range(4)], folder)
export("SM_Wald_Bild", [Baked()], folder)
(docs / "wald.json").write_text(json.dumps(report, indent=2) + "\n")
