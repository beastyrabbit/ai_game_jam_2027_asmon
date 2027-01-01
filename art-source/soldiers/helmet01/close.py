"""Build the 50 cm study, export detachable pieces and reassemble from FBX."""

import sys, json
from pathlib import Path
import numpy as np
import bpy
from mathutils import Vector, Matrix

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent), str(HERE.parents[1] / "lib")]
import close_forms as form, forms, stock, coating, blkit as bk, delivery, rigkit, spare, kit, check_kit
from meshkit import vnoise

out = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
out.mkdir(parents=True, exist_ok=True)
export = HERE.parents[1] / "export/spare"
base = form.SHELL
scene = bk.reset()
pivots, grids = form.build()
size = 2048


def axis(p, a):
    length = np.linalg.norm(np.diff(p, axis=a), axis=-1).mean(axis=1 - a)
    return np.r_[0, np.cumsum(length)]


def layout():
    # Matched hardware shares its UV island. Long profiles get proportionally more pixels.
    tiles = {}
    for _, key, mat, p, mark in grids:
        if key in tiles:
            continue
        u, v = axis(p, 1), axis(p, 0)
        tiles[key] = (u, v, p, mat, mark)
    for density in range(19, 5, -1):
        x = y = h = 0
        rects = {}
        for key, (u, v, *_) in sorted(tiles.items(), key=lambda kv: -kv[1][1][-1]):
            w, l = [max(16, int(q[-1] * density)) for q in (u, v)]
            if x + w + 8 > size:
                y += h
                x = h = 0
            if y + l + 8 > size or w + 8 > size:
                break
            rects[key] = (x + 4, y + 4, w, l)
            x += w + 8
            h = max(h, l + 8)
        else:
            print("density", density)
            return tiles, rects
    raise ValueError("atlas overflow")


tiles, rects = layout()
mask = np.zeros((size, size, 4), "f")
mask[:, :, :2] = [1, 0.5]
for key, (u, v, p, mat, mark) in tiles.items():
    x, y, w, h = rects[key]
    # Interpolate geometry onto texels by surface distance, not by control point index.
    a, b = [
        np.interp(np.linspace(0, q[-1], n), q, np.arange(len(q)))
        for q, n in [(u, w), (v, h)]
    ]
    i, j = np.minimum(a.astype(int), len(u) - 2), np.minimum(b.astype(int), len(v) - 2)
    s, t = (a - i)[None, :, None], (b - j)[:, None, None]
    r = p[:, i] * (1 - s) + p[:, i + 1] * s
    q = r[j] * (1 - t) + r[j + 1] * t

    def bend(q, axis):
        d = forms.unit(np.diff(q, axis=axis))
        return np.linalg.norm(np.diff(d, axis=axis), axis=-1)

    curve = np.maximum(
        np.pad(bend(p, 0), ((1, 1), (0, 0))), np.pad(bend(p, 1), ((0, 0), (1, 1)))
    )
    r = curve[:, i] * (1 - s[:, :, 0]) + curve[:, i + 1] * s[:, :, 0]
    edge = np.clip((r[j] * (1 - t[:, :, 0]) + r[j + 1] * t[:, :, 0]) * 0.94, 0, 1)
    px, py, pz = q.transpose(2, 0, 1)
    grain = (
        0.51 * vnoise(q / 0.37, 451)
        + 0.36 * vnoise(q / 0.139, 23)
        + 0.13 * vnoise(q / 0.064, 27)
    )
    soil = np.zeros_like(edge)
    if key in ("shell", "bridgeCeramic"):
        edge *= 0.36
    elif key in ("chinCeramic", "cap", "ear", "lid", "filter"):
        edge *= np.clip((len(v) - 1 - b[:, None]) * 1.5, 0, 0.91)
    elif mat == "Rubber":
        edge *= 0.25
    if key in ("bridgeCeramic", "shell"):
        for cy, cz, radius in [
            (7.94, 185.11, 0.94),
            (9.46, 181.85, 0.32),
            (4.46, 182.27, 0.33),
            (4.1, 187.31, 0.29),
        ]:
            d = np.hypot(abs(py) - cy, pz - cz)
            soil += forms.bell(d - radius, 0.33) * (px > 8) * 0.62
            edge += forms.bell(d - radius - 0.29, 0.26) * (px > 8) * 0.61
        if key == "shell":
            soil += (
                0.48
                * forms.bell(
                    px - 4.1 - 0.58 * (pz - 185) + 1.2 * np.tanh((pz - 188) * 1.5), 0.40
                )
                * (abs(py) > 6.4)
            )
        else:
            edge += 0.56 * forms.bell(np.minimum(a, len(u) - 1 - a) - 2.4, 0.74)
    if key in ("socket", "fin", "intake"):
        soil += np.clip(b[:, None] - (len(v) - 3), 0, 1) * 0.84
    if key == "back mesh":
        soil += 0.81
    if key == "jaw":
        soil += 0.55 * forms.bell(pz - 171.39, 0.48)
    if key == "glass":
        soil += 0.32 * forms.bell(pz - 172.21, 0.6)
    wear = np.clip((grain + 0.47 * edge - 0.535) * 5.5, 0, 1) * np.clip(
        edge * 2.7, 0, 1
    )
    # Concentrate grazes on edges that protrude above the surrounding panels.
    if mat in ("Paint", "Ceramic", "Steel", "Visor"):
        rng = np.random.default_rng(sum(map(ord, key)))
        for _ in range(int(w * h / 3700) + 2):
            row, col = rng.integers([0, 0], [h, w])
            if edge[row, col] < 0.12 and rng.random() < 0.66:
                continue
            cut = np.s_[max(0, row - 45) : row + 46, max(0, col - 45) : col + 46]
            delta = q[cut] - q[row, col]
            d = delta @ forms.unit(rng.normal(size=3))
            line = forms.bell(d, 0.033) * np.exp(
                -np.sum(delta**2, axis=-1) / rng.uniform(0.1, 2.1)
            )
            wear[cut] = np.maximum(wear[cut], line * 0.54)
    if mat == "Visor":
        wear *= 0.43
    if key in ("chinCeramic", "lid"):
        wear *= np.clip((len(v) - 1 - b[:, None]) * 2.4, 0, 1)
    ink = (
        forms.markings(q) * (1 - np.clip(grain - 0.19, 0, 1) * 1.75)
        if mark
        else np.zeros_like(wear)
    )
    if key == "cap":
        # Matched bayonet lock witness lines at the base of each filter cap.
        band = forms.cut(abs(b[:, None] - 2.36) - 0.055, 0.052)
        dash = forms.cut(abs(b[:, None] - 2.78) - 0.092, 0.044)
        gap = forms.cut(abs(abs(pz - 169.44) - 1.54) - 0.94, 0.09)
        ink = np.maximum(band, dash * gap) * (1 - wear)
    if key == "shell":
        soil += (
            0.43
            * forms.bell(
                px - 4.1 - 0.58 * (pz - 185) + 1.2 * np.tanh((pz - 188) * 1.5), 0.125
            )
            * (abs(py) > 6.4)
        )
    rgba = np.stack((1 - 0.84 * np.clip(soil, 0, 1), 0.47 + 0.19 * edge, wear, ink), -1)
    mask[y - 4 : y + h + 4, x - 4 : x + w + 4] = np.pad(
        rgba, ((4, 4), (4, 4), (0, 0)), mode="edge"
    )
contact = coating.save(out, "T_H01_Close", np.clip(mask, 0, 1))
flat = coating.save(out, "T_H01_Flat", np.tile([0.5, 0.5, 1.0], (4, 4, 1)))
materials = {}
report = {"files": {}, "stocks": {}}
for name in stock.RECIPES:
    m, report["stocks"][name] = stock.material(out, name, contact, flat)
    materials[name] = m
    if name == "Visor":
        # Dark outer glazing with a recessed opaque inner screen.
        bs = m.node_tree.nodes["Principled BSDF"]
        bs.inputs["Transmission Weight"].default_value = 0.68
        bs.inputs["IOR"].default_value = 1.48
        nd = m.node_tree
        tint = nd.nodes.new("ShaderNodeMixRGB")
        tint.blend_type = "MULTIPLY"
        tint.inputs[0].default_value = 1
        tint.inputs[2].default_value = (2.8, 3.55, 3.95, 1)
        tint.location = (435, 1000)
        nd.links.new(bs.inputs["Base Color"].links[0].from_socket, tint.inputs[1])
        nd.links.new(tint.outputs[0], bs.inputs["Base Color"])
        bs.inputs["Specular IOR Level"].default_value = 0.255
        bs.inputs["Roughness"].links[0].from_node.inputs[1].default_value = 0.24
        rough = m.node_tree.nodes["Handling"].inputs[2]
        adjust = m.node_tree.nodes.new("ShaderNodeMath")
        adjust.operation = "SUBTRACT"
        adjust.inputs[1].default_value = 0.247
        adjust.location = (-615, 360)
        m.node_tree.links.new(rough.links[0].from_socket, adjust.inputs[0])
        m.node_tree.links.new(adjust.outputs[0], rough)
        report["stocks"][name].update(
            {
                "lens_mm": 3.2,
                "ior": 1.48,
                "transmission": 0.68,
                "minimum_lens_roughness": 0.24,
                "roughness_offset": -0.247,
                "rgb_scale": [2.8, 3.55, 3.95],
            }
        )
arm = rigkit.armature(spare.skeleton())
objects = {}
points = {}


def make(part, pivot):
    verts, faces, charts, indices, slots = [], [], [[], []], [], []
    for owner, key, mat, p, _ in grids:
        if owner != part:
            continue
        if mat not in slots:
            slots.append(mat)
        h, w = p.shape[:2]
        ids = np.arange(w * h).reshape(h, w)
        if np.max(abs(p[:, 0] - p[:, -1])) < 1e-5:
            ids[:, -1] = ids[:, 0]
        if key == "glass":
            ids[-1] = ids[0]
        used, inv = np.unique(ids, return_inverse=True)
        inv = inv.reshape(h, w) + len(verts)

        def quads(q):
            return np.stack((q[:-1, :-1], q[:-1, 1:], q[1:, 1:], q[1:, :-1]), axis=2)

        verts.extend((p.reshape(-1, 3)[used] - pivot).tolist())
        faces.extend(quads(inv).reshape(-1, 4).tolist())
        indices.extend([slots.index(mat)] * ((h - 1) * (w - 1)))
        x, y, du, dv = rects[key]
        u, v = axis(p, 1), axis(p, 0)
        for dest, uv in zip(
            charts,
            [
                np.meshgrid(
                    (x + 0.5 + u / u[-1] * (du - 1)) / size,
                    (y + 0.5 + v / v[-1] * (dv - 1)) / size,
                ),
                np.meshgrid(u / stock.RECIPES[mat][1], v / stock.RECIPES[mat][1]),
            ],
        ):
            mapped = quads(np.stack(uv, -1))
            if key in ("chinCeramic", "chinRubber", "lid") and dest is charts[1]:
                # Planar mapping at the end of each broad cap prevents the grain
                # from converging towards a single point on the visible surface.
                flat = p[..., :2] if key == "lid" else p[..., 1:3]
                mapped[-1] = quads(flat / stock.RECIPES[mat][1])[-1]
            dest.append(mapped.reshape(-1, 2))
    m = bpy.data.meshes.new(part)
    m.from_pydata(verts, [], faces)
    for key in slots:
        m.materials.append(materials[key])
    m.polygons.foreach_set("material_index", np.array(indices, "i"))
    m.polygons.foreach_set("use_smooth", np.ones(len(faces), bool))
    for k, data in zip(("Bake", "Surface"), charts):
        m.uv_layers.new(name=k).data.foreach_set(
            "uv", np.concatenate(data).astype("f").ravel()
        )
    m.uv_layers.active_index = 0
    assert not m.validate()
    obj = bpy.data.objects.new(part, m)
    scene.collection.objects.link(obj)
    if part == base:
        obj.vertex_groups.new(name="head").add(list(range(len(verts))), 1, "REPLACE")
        seals = kit.Seals().build()
        seal = next(o for o in seals if o.name == "Helmet")
        for o in seals:
            if o != seal:
                bpy.data.objects.remove(o, do_unlink=True)
        seal.data.materials.clear()
        seal.data.materials.append(materials["Weave"])
        for layer in ("Bake", "Surface"):
            seal.data.uv_layers.new(name=layer)
        bpy.ops.object.select_all(action="DESELECT")
        seal.select_set(True)
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        bpy.ops.object.join()
        rigkit.bind(obj, arm)
    points[part] = np.array([tuple(v.co) for v in m.vertices])
    path = out / (part + ".fbx")
    if part == base:
        delivery.fbx(str(path), [arm, obj], {"MESH", "ARMATURE"})
    else:
        delivery.fbx(str(path), [obj], {"MESH"})
        obj.location = pivot
        bpy.context.view_layer.update()
        rest = obj.matrix_world.copy()
        obj.parent = arm
        obj.parent_type = "BONE"
        obj.parent_bone = "head"
        bpy.context.view_layer.update()
        obj.matrix_world = rest
    report["files"][part] = {
        "position_cm": pivot,
        "materials": [m.name for m in obj.data.materials],
        "bytes": path.stat().st_size,
        "triangles": bk.tris(obj),
    }
    objects[part] = obj


for key, pivot in pivots.items():
    make(key, pivot)
parts = list(objects.values())
bpy.context.view_layer.update()
head = arm.pose.bones["head"]
for o in parts[1:]:
    assert (o.matrix_world.translation - Vector(pivots[o.name])).length < 0.001
    report["files"][o.name]["bone"] = "head"
    report["files"][o.name]["relative_to_head"] = [
        list(r) for r in head.matrix.inverted() @ o.matrix_world
    ]
# Check that rigid parts actually follow the head in the editable source.
rest = head.matrix_basis.copy()
for angle in (-0.58, 0.58):
    head.matrix_basis = rest @ Matrix.Rotation(angle, 4, "Y")
    bpy.context.view_layer.update()
    for part in parts[1:]:
        rel = Matrix(report["files"][part.name]["relative_to_head"])
        diff = part.matrix_world - head.matrix @ rel
        assert max(abs(value) for row in diff for value in row) < 0.001
head.matrix_basis = rest
bpy.context.view_layer.update()
report["shared_stock_folder"] = "../helmet01-stock"
report["triangles"] = sum(k["triangles"] for k in report["files"].values())
report["fbx_bytes"] = sum(k["bytes"] for k in report["files"].values())
report["local_images_bytes"] = sum(p.stat().st_size for p in out.glob("T_H01_*.png"))
report["shared_stock_bytes"] = sum(p.stat().st_size for p in out.glob("T_Stock_*.png"))
report["helmet_bytes"] = report["fbx_bytes"] + report["local_images_bytes"]
report["total_bytes"] = report["helmet_bytes"] + report["shared_stock_bytes"]
scene.render.filepath = "//"
for screen in bpy.data.screens:
    for area in screen.areas:
        s = area.spaces.active
        if area.type == "FILE_BROWSER" and s.params:
            s.params.directory = b"/" * 1023
            s.params.directory = b"//"
        if area.type == "VIEW_3D":
            s.overlay.show_overlays = False
            s.region_3d.view_distance = 55
            s.region_3d.view_location = (2, 0, 179)
            s.region_3d.view_rotation = Vector((-4, 2, -1)).to_track_quat("-Z", "Y")
bpy.ops.object.select_all(action="DESELECT")
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(
    filepath=str(out / "Close01.blend"), compress=True, copy=True, relative_remap=False
)
bk.reset()
master, _ = check_kit.import_fbx(export / "modules" / (base + ".fbx"))
error = 0
for key, entry in report["files"].items():
    path = out / (key + ".fbx")
    if key == base:
        rig, (o,) = check_kit.import_fbx(path)
        assert check_kit.reference(master) == check_kit.reference(rig)
        check_kit.check_bounds("A01_Helmet", check_kit.Part(o, "Helmet"))
    else:
        bpy.ops.import_scene.fbx(filepath=str(path))
        (o,) = bpy.context.selected_objects
    assert [l.name for l in o.data.uv_layers] == ["Bake", "Surface"]
    assert [m.name.split(".")[0] for m in o.data.materials] == entry["materials"]
    assert bk.tris(o) == entry["triangles"]
    after = np.array([tuple(o.matrix_world @ v.co) for v in o.data.vertices])
    error = max(error, np.linalg.norm(after - points[key], axis=-1).max())
    if key != base:
        v = after + entry["position_cm"]
        assert (
            v[:, 0].min() >= -16
            and v[:, 0].max() <= 23
            and abs(v[:, 1]).max() <= 18
            and v[:, 2].min() >= 164
        )
assert error < 0.002
report["max_error_cm"] = float(error)
print("PASS", report["triangles"], report["total_bytes"], error)
(out / "Close01.json").write_text(json.dumps(report, indent=2) + "\n")
