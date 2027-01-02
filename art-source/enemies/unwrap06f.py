"""Conformal UV islands for 06f game triangles, prioritising head/brow/snout/tusk texel density."""

import bpy
import numpy as np
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from grid06f import read, faces

root = Path(sys.argv[sys.argv.index("--") + 1])
bpy.ops.wm.read_factory_settings(use_empty=True)
verts = []
polys = []
names = []
marks = []
ids = []
offset = 0
for name, mat, p, c, holes, S in read(root, True):
    n, m = p.shape[:2]
    f = faces(name, p.shape, holes, 1)
    verts.append(p.reshape(-1, 3))
    ids.append(np.full(len(f), len(names), "i"))
    polys.append(f + offset)
    names.append(name)
    if not name.startswith("Tip") and mat in ("Fan", "Tusk", "Tooth"):
        # Split the thin fan/horns cleanly along their long seam for low distortion.
        mid = m // 2
        marks.extend(
            [(offset + i * m + mid, offset + (i + 1) * m + mid) for i in range(n - 1)]
        )
    offset += n * m
mesh = bpy.data.meshes.new("Parameterization")
verts = np.concatenate(verts)
polys = np.concatenate(polys)
ids = np.concatenate(ids)
mesh.from_pydata(verts.tolist(), [], polys.tolist())
mesh.update()
obj = bpy.data.objects.new("Atlas", mesh)
bpy.context.scene.collection.objects.link(obj)
bpy.context.view_layer.objects.active = obj
obj.select_set(True)
seams = set(marks)
for e in mesh.edges:
    if tuple(sorted(e.vertices)) in seams:
        e.use_seam = True
uv = mesh.uv_layers.new(name="Surface")


def mode(m):
    bpy.ops.object.mode_set(mode=m)


def select():
    mode("EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.select_all(action="SELECT")


def coords():
    mode("OBJECT")
    st = np.empty((len(mesh.loops), 2), "f")
    mesh.uv_layers[0].data.foreach_get("uv", st.ravel())
    return st.reshape(-1, 3, 2)


select()
method = "MINIMUM_STRETCH" if "slim" in sys.argv else "ANGLE_BASED"
bpy.ops.uv.unwrap(method=method, margin=0.0008, iterations=14, no_flip=True)
bpy.ops.uv.average_islands_scale()
st = coords()
for i, name in enumerate(names):
    # Give maximum 2K texel density to hero close-up zones (brow, eyes, crown, beak, tusks).
    w = (
        1.38
        if name.startswith(("Brow", "Temple", "Crown", "Beak"))
        else 1.15
        if name.startswith(("Tusk", "ChinTip"))
        else 0.72
        if name.startswith(("JawBack", "Palate", "Hinge", "Throat"))
        else 1.0
    )
    st[ids == i] *= w
mesh.uv_layers[0].data.foreach_set("uv", st.ravel())
select()
bpy.ops.uv.pack_islands(
    rotate=True,
    rotate_method="ANY",
    margin_method="FRACTION",
    margin=0.0022,
    shape_method="CONVEX",
)
st = coords()
np.save(root / "uv.npy", st)


def stats():
    e3 = verts[polys[:, 1:]] - verts[polys[:, :1]]
    a = np.linalg.norm(np.cross(e3[:, 0], e3[:, 1]), axis=1)
    e = st[:, 1:] - st[:, :1]
    d = np.linalg.det(e) * 2048**2
    print(
        "tris",
        len(d),
        "uv",
        st.min(),
        st.max(),
        "flat",
        (abs(d) < 1e-6).sum(),
        "back",
        (d < 0).sum(),
        "coverage",
        abs(d).sum() / 2 / 2048**2,
    )
    for i, name in enumerate(names):
        mask = ids == i
        if (d[mask] <= 1e-6).any():
            print(
                "UV", name, "bad", (d[mask] <= 1e-6).sum(), d[mask].min(), d[mask].max()
            )
    e = np.linalg.pinv(e)
    sv = np.linalg.svd(e @ e3, compute_uv=False)
    ratio = sv[:, 0] / np.maximum(sv[:, 1], 1e-8)
    seq = ratio.argsort()
    print(
        "UV stretch",
        np.interp(
            [0.5, 0.95, 0.99, 0.999, 1.0], np.cumsum(a[seq]) / a.sum(), ratio[seq]
        ),
    )


stats()
