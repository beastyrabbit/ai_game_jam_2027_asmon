"""Isolated head and one raptorial arm, without a body or gameplay dependencies."""

from pathlib import Path
import sys, json
import bpy
import numpy as np
from mathutils import Vector as V

here = Path(__file__).resolve().parent
sys.path[:0] = [
    str(here),
    str(here.parents[1] / "lib"),
    str(here.parents[1] / "soldiers/helmet01"),
]
import sculpt as sc, surface, blkit as bk, rigkit, delivery

args = sys.argv[sys.argv.index("--") + 1 :]
out = Path(args[0]).resolve()
out.mkdir(parents=True, exist_ok=True)
scene = bk.reset()
sc.study = "study" in args
sc.face()
sc.claw()
mats = [surface.build(out, i) for i in range(len(surface.stocks))]
arm = rigkit.armature(
    {
        k: (V(p), V(p) + V((0, 0, 9)), V((1, 0, 0)), parent)
        for k, (p, parent) in sc.bones.items()
    }
)
report = {"parts": {}, "hinges_cm": {k: p.tolist() for k, (p, _) in sc.bones.items()}}


def make(part):
    vs, fs, uv, colors, idx = [], [], [], [], []
    binding = {}
    for module, owner, i, p, mask in sc.panels:
        if module != part:
            continue
        h, w = p.shape[:2]
        ids = np.arange(w * h).reshape(h, w)
        closed = np.max(abs(p[:, 0] - p[:, -1])) < 1e-4
        if closed:
            ids[:, -1] = ids[:, 0]
        used, inv = np.unique(ids, return_inverse=True)
        binding.setdefault(owner, []).extend(range(len(vs), len(vs) + len(used)))
        inv = inv.reshape(h, w) + len(vs)
        vs.extend(p.reshape(-1, 3)[used].tolist())
        colors.append(mask.reshape(-1, 4)[used])

        def quads(a):
            tri = np.stack([a[:-1, :-1], a[:-1, 1:], a[1:, 1:], a[1:, :-1]], 2)
            return tri[:, :, ::-1] if closed else tri

        fs.extend(quads(inv).reshape(-1, 4).tolist())
        idx.extend([i] * ((h - 1) * (w - 1)))
        dist = surface.stocks[i][3]
        length = np.cumsum(
            np.r_[0, np.linalg.norm(np.diff(p, axis=0), axis=-1).mean(axis=1)]
        )
        circum = np.linalg.norm(np.diff(p, axis=1), axis=-1).sum(axis=1).max()
        # Vary the starting point on adjacent plates to break up repeating cracks.
        phase = (p[0, 0, :2] * [0.073, 0.089]) % 1
        u = np.linspace(0, max(1, round(circum / dist)), w) + phase[0]
        grid = np.stack(np.meshgrid(u, length / dist + phase[1]), -1)
        if sc.study and i == sc.ivory:
            # One field per plate with an integer wrap at the seam.
            fraction = np.linspace(0, 1, w)[None, :]
            v = length[:, None] / max(length[-1], 1e-6)
            seed = p[0, 0] @ [0.079, 0.054, 0.143]
            grid[..., 0] = (
                fraction
                + phase[0]
                + 0.13 * np.sin(4 * v + seed)
                + 0.072 * np.sin(6.283185307 * fraction + v * 6 + seed)
            )
            grid[..., 1] = (
                phase[1]
                + v * (0.69 + 0.22 * np.cos(seed))
                + 0.16 * np.sin(6.283185307 * fraction + seed + 0.92 * v)
            )
        uv.append(quads(grid).reshape(-1, 2))
    mesh = bpy.data.meshes.new(part)
    mesh.from_pydata(vs, [], fs)
    slots = sorted(set(idx))
    for k in slots:
        mesh.materials.append(mats[k])
    mesh.polygons.foreach_set(
        "material_index", np.array([slots.index(i) for i in idx], "i")
    )
    mesh.polygons.foreach_set("use_smooth", np.ones(len(fs), bool))
    mesh.uv_layers.new(name="Stock").data.foreach_set(
        "uv", np.concatenate(uv).astype("f").ravel()
    )
    mesh.color_attributes.new(
        name="Wear", type="FLOAT_COLOR", domain="POINT"
    ).data.foreach_set("color", np.concatenate(colors).astype("f").ravel())
    assert not mesh.validate()
    obj = bpy.data.objects.new("SK_Silk_" + part, mesh)
    scene.collection.objects.link(obj)
    for k, verts in binding.items():
        obj.vertex_groups.new(name=k).add(verts, 1, "REPLACE")
    rigkit.bind(obj, arm)
    f = out / (obj.name + ".fbx")
    delivery.fbx(str(f), [arm, obj], {"ARMATURE", "MESH"})
    report["parts"][part] = dict(
        triangles=bk.tris(obj),
        vertices=len(vs),
        bounds_cm=[np.min(vs, axis=0).tolist(), np.max(vs, axis=0).tolist()],
        fbx_bytes=f.stat().st_size,
    )
    return obj


objects = [make(k) for k in ("Head", "Claw")]
import motion

clip = rigkit.action(arm, "Silk_Test", [motion.frame(i / 60) for i in range(61)], True)
rigkit.export_action(arm, clip, str(out / "AS_Silk_Test.fbx"))
report["clip"] = {
    "frames": 61,
    "fps": 30,
    "bytes": (out / "AS_Silk_Test.fbx").stat().st_size,
}
scene.frame_start, scene.frame_end = 0, 60
scene.frame_set(0)
scene.render.fps = 30
scene.render.filepath = "//"
for screen in bpy.data.screens:
    for area in screen.areas:
        s = area.spaces.active
        # Clear the file explorer history, including unused bytes after the terminator.
        if area.type == "FILE_BROWSER" and s.params:
            s.params.directory = b"/" * 1023
            s.params.directory = b"//"
        if area.type == "VIEW_3D":
            s.overlay.show_overlays = False
            s.region_3d.view_distance = 540
            s.region_3d.view_location = (0, 259, 346)
            s.region_3d.view_rotation = V((-1, 0, 0.14)).to_track_quat("-Z", "Y")
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.object.select_all(action="DESELECT")
bpy.ops.wm.save_as_mainfile(
    filepath=str(out / "Silk03.blend"), copy=True, compress=True, relative_remap=False
)
report["textures_bytes"] = sum(f.stat().st_size for f in out.glob("T_Silk*.png"))
report["total_bytes"] = (
    sum(f.stat().st_size for f in out.glob("*.fbx")) + report["textures_bytes"]
)
(out / "Silk03.json").write_text(json.dumps(report, indent=2) + "\n")
print(report["parts"], report["total_bytes"])
