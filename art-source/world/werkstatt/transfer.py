"""Centimetre FBX export, cold reimport and area checks on every triangle."""

import json
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix


def export(out, lod, maps, recipes, lights):
    scene = bpy.context.scene
    scene.unit_settings.scale_length = 0.01
    models = {}
    for obj in scene.objects:
        obj.data.transform(Matrix.Scale(100, 4))
        models[obj.name] = {
            "slots": [m.name for m in obj.data.materials],
            "triangles": len(obj.data.polygons),
        }
    path = out / f"Court_LOD{lod}.fbx"
    bpy.ops.export_scene.fbx(
        filepath=str(path),
        object_types={"MESH"},
        axis_forward="Y",
        axis_up="Z",
        apply_scale_options="FBX_SCALE_NONE",
        use_mesh_modifiers=False,
        mesh_smooth_type="FACE",
        bake_anim=False,
        path_mode="STRIP",
        use_metadata=False,
    )
    blob = path.read_bytes()
    assert b".png" not in blob and str(Path.home()).encode() not in blob
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(path), use_image_search=False, use_anim=False)
    assert set(models) == {o.name for o in bpy.context.scene.objects}
    for obj in bpy.context.scene.objects:
        mesh = obj.data
        spec = models[obj.name]
        assert [m.name for m in mesh.materials] == spec["slots"]
        assert len(mesh.polygons) == spec["triangles"]
        n = len(mesh.polygons)
        assert len(mesh.loops) == 3 * n
        vert = np.empty(len(mesh.vertices) * 3, "f")
        idx = np.empty(n * 3, "i")
        slot = np.empty(n, "i")
        uv = np.empty(n * 6, "f")
        mesh.vertices.foreach_get("co", vert)
        mesh.loops.foreach_get("vertex_index", idx)
        mesh.polygons.foreach_get("material_index", slot)
        mesh.uv_layers.active.data.foreach_get("uv", uv)
        xyz = vert.reshape(-1, 3)[idx].reshape(-1, 3, 3).astype(float) * obj.scale.x
        tex = uv.reshape(-1, 3, 2).astype(float)
        size = np.array([maps[recipes[m]["set"]]["metres"] for m in spec["slots"]])[slot]
        a, b = tex[:, 1] - tex[:, 0], tex[:, 2] - tex[:, 0]
        real = np.linalg.norm(np.cross(xyz[:, 1] - xyz[:, 0], xyz[:, 2] - xyz[:, 0]), axis=1)
        mapped = np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]) * size**2
        ratio = mapped / np.maximum(real, 1e-18)
        bad = (ratio < 0.25) | (ratio > 1.16) | ~np.isfinite(ratio)
        print(
            obj.name,
            n,
            "UV range",
            ratio.min(),
            ratio.max(),
            "bad",
            bad.sum(),
            xyz[bad][:2],
            flush=True,
        )
        assert not bad.any()
        if obj.name == "Floor":
            assert np.allclose(np.ptp(xyz, axis=(0, 1))[:2], 6, atol=0.001)
        spec["uvAreaRange"] = [round(ratio.min(), 4), round(ratio.max(), 4)]
        spec["extentMetres"] = np.ptp(xyz, axis=(0, 1)).round(5).tolist()
        extra = {}
        if obj.name == "Shrine":
            channel = mesh.color_attributes["Heat"]
            heat = np.empty(len(channel.data) * 4, "f")
            channel.data.foreach_get("color", heat)
            heat = heat.reshape(-1, 4)[:, 0]
            if channel.domain == "POINT":
                heat = heat[idx]
            fire = heat.reshape(-1, 3)[slot == spec["slots"].index("Fire")]
            assert fire.min() < 0.01 and fire.max() > 0.99 and len(np.unique(fire)) >= 12
            extra["heat"] = np.rint(heat * 255).astype("u1")
        np.savez(
            out.parent / "hoch" / f"{obj.name}_{lod}.npz",
            xyz=vert,
            indices=idx,
            uv=uv,
            slots=slot,
            **extra,
        )
    for key, info in maps.items():
        info["maps"] = {ch: f"{key}_{ch}.png" for ch in ["C", "DX", "ACTR"]}
        for f in info["maps"].values():
            assert (out / f).is_file()
    data = {
        "models": models,
        "materials": recipes,
        "surfaces": maps,
        "lightsMetres": lights,
        "channels": {
            "C": "sRGB",
            "DX": "DirectX linear",
            "ACTR": "linear RGBA: local occlusion, curvature, relative relief thickness, roughness",
        },
        "bytes": len(blob),
    }
    path.with_suffix(".json").write_text(json.dumps(data, indent=2))
