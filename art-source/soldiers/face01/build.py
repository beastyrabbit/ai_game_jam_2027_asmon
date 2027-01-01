"""Build the two compatible heads and two unisex hairstyles, including helmet fits."""

from pathlib import Path
import bpy, sys, json
import numpy as np

here = Path(__file__).resolve().parent
sys.path[:0] = [str(here), str(here.parent / "fit01")]
import proportions as fit
import blkit as bk, delivery, rigkit, forms
from mathutils import Vector

out = Path(sys.argv[sys.argv.index("--") + 1])
out.mkdir(parents=True, exist_ok=True)
scene = bk.reset()
arm = rigkit.armature(fit.B)
quick = "quick" in sys.argv
meta = dict(
    files={},
    head_replaces="SK_Spare_Head",
    helmet_replaces="head and loose hair",
    color="Pigment",
    face_material=dict(base="Pigment.rgb", roughness=0.525),
    hair_material=dict(
        base="Pigment.rgb * Tint", roughness=0.575, default_linear=[0.105, 0.044, 0.022]
    ),
    morph_range=[0, 1],
    hair_multiplier="Tint",
    targets=["Jaw", "Cheeks", "Nose"],
    base_crown_cm=190,
)


def material(key, tint, rough):
    mat = bpy.data.materials.new(key)
    mat.use_nodes = True
    nd = mat.node_tree
    bs = nd.nodes["Principled BSDF"]
    bs.inputs["Roughness"].default_value = rough
    attr = nd.nodes.new("ShaderNodeVertexColor")
    attr.layer_name = "Pigment"
    attr.location = (-900, 260)
    mult = nd.nodes.new("ShaderNodeMixRGB")
    mult.name = mult.label = "Tint"
    mult.location = (-610, 250)
    mult.blend_type = "MULTIPLY"
    mult.inputs[0].default_value = 1
    mult.inputs[2].default_value = (*tint, 1)
    nd.links.new(attr.outputs[0], mult.inputs[1])
    nd.links.new(mult.outputs[0], bs.inputs["Base Color"])
    noise = nd.nodes.new("ShaderNodeTexNoise")
    noise.location = (-850, -100)
    noise.inputs["Scale"].default_value = 225
    noise.inputs["Detail"].default_value = 3
    bump = nd.nodes.new("ShaderNodeBump")
    bump.location = (-450, -90)
    bump.inputs["Strength"].default_value = 0.32
    bump.inputs["Distance"].default_value = 0.046
    nd.links.new(noise.outputs["Fac"], bump.inputs["Height"])
    nd.links.new(bump.outputs[0], bs.inputs["Normal"])
    return mat


skin = material("M_Portrait", (1, 1, 1), 0.525)
hair = material("M_Hair", (0.105, 0.044, 0.022), 0.575)
objects = {}


def arrays(parts):
    points = []
    colors = []
    neck = []
    uv = []
    faces = []
    offset = 0
    for p, c, loop, reverse, n in parts.items:
        h, w = p.shape[:2]
        ix = np.arange(h * w).reshape(h, w)
        if loop:
            ix[:, -1] = ix[:, 0]
        used, inv = np.unique(ix, return_inverse=True)
        ids = inv.reshape(h, w) + offset
        points.append(p.reshape(-1, 3)[used])
        colors.append(c.reshape(-1, 3)[used])
        neck.extend(ids[:n, :-1].ravel().tolist())
        offset += len(used)

        def quads(a):
            f = np.stack([a[:-1, :-1], a[:-1, 1:], a[1:, 1:], a[1:, :-1]], 2)
            return f[:, :, ::-1] if reverse else f

        faces.append(quads(ids).reshape(-1, 4))
        uv.append(quads(np.stack(forms.grid(w - 1, h - 1), -1)).reshape(-1, 2))
    return (
        np.concatenate(points),
        np.concatenate(colors),
        np.concatenate(faces),
        np.concatenate(uv),
        neck,
    )


def make(name, parts, mat, sex=None):
    p, c, f, uv, neck = arrays(parts)
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(p.tolist(), [], f.tolist())
    mesh.materials.append(mat)
    mesh.polygons.foreach_set("use_smooth", np.ones(len(f), bool))
    mesh.uv_layers.new(name="Local").data.foreach_set("uv", uv.astype("f").ravel())
    mesh.color_attributes.new(
        name="Pigment", type="FLOAT_COLOR", domain="POINT"
    ).data.foreach_set(
        "color", np.column_stack([c, np.ones(len(p))]).astype("f").ravel()
    )
    assert not mesh.validate()
    mesh.update()
    ob = bpy.data.objects.new(name, mesh)
    scene.collection.objects.link(ob)
    ob.vertex_groups.new(name="head").add(
        sorted(set(range(len(p))) - set(neck)), 1, "REPLACE"
    )
    if neck:
        ob.vertex_groups.new(name="neck_02").add(neck, 1, "REPLACE")
    rigkit.bind(ob, arm)
    if sex:
        ob.shape_key_add(name="Basis")
        for key, w in zip(meta["targets"], np.eye(3)):
            q = arrays(forms.head(sex, *w))[0]
            keydata = ob.shape_key_add(name=key, from_mix=False)
            keydata.data.foreach_set("co", q.astype("f").ravel())
    objects[name] = ob
    if not quick:
        file = out / ("SK_" + name + ".fbx")
        delivery.fbx(str(file), [arm, ob], {"ARMATURE", "MESH"})
        meta["files"][name] = dict(
            bytes=file.stat().st_size, triangles=bk.tris(ob), vertices=len(p)
        )
    print(name, len(p), bk.tris(ob), flush=True)


for sex in ["F", "M"]:
    make("Face_" + sex, forms.head(sex), skin, sex)
for style in ["Crop", "Long"]:
    for helmet in (False, True):
        make(style + ("_Fit" if helmet else ""), forms.hair(style, helmet), hair)
for k, o in objects.items():
    o.hide_render = o.hide_viewport = k not in ("Face_F", "Long")

if not quick:
    (out / "Face01.json").write_text(json.dumps(meta, indent=2) + "\n")
    scene.render.filepath = "//"
    for screen in bpy.data.screens:
        for area in screen.areas:
            space = area.spaces.active
            if area.type == "FILE_BROWSER" and space.params:
                space.params.directory = b"/" * 1023
                space.params.directory = b"//"
            if area.type == "VIEW_3D":
                space.overlay.show_overlays = False
                space.region_3d.view_distance = 46
                space.region_3d.view_location = (0, 0, 176)
                space.region_3d.view_rotation = Vector(
                    (-0.9, 0.43, -0.03)
                ).to_track_quat("-Z", "Y")
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(
        filepath=str(out / "Face01.blend"),
        copy=True,
        compress=True,
        relative_remap=False,
    )

bk.studio(
    (540, 620) if quick else (960, 1080),
    samples=6 if quick else 24,
    bg=(0.134, 0.167, 0.195),
    floor=False,
    sun=0,
    strength=0.7,
)
for loc, energy, size, color in [
    ((39, -38, 214), 26700, 41, (1, 0.857, 0.745)),
    ((43, 25, 176), 8400, 30, (0.76, 0.86, 1)),
    ((-24, 23, 201), 27200, 24, (0.68, 0.84, 1)),
    ((54, -9, 184), 1450, 9, (1, 0.97, 0.94)),
]:
    data = bpy.data.lights.new("Box", "AREA")
    data.size = size
    data.energy = energy
    data.color = color
    obj = bpy.data.objects.new("Box", data)
    scene.collection.objects.link(obj)
    obj.location = loc
    obj.rotation_euler = (
        (Vector((0, 0, 177)) - obj.location).to_track_quat("-Z", "Y").to_euler()
    )
with bpy.data.libraries.load(str(here.parent / "wardrobe.blend")) as (data, dest):
    dest.materials = ["M_Spare", "M_Health"]
mats = {m.name: m for m in dest.materials}


def load(name):
    source, (ob,) = fit.ck.import_fbx(
        here.parents[1] / ("export/spare/modules/SK_Spare_" + name + ".fbx")
    )
    for slot in ob.material_slots:
        slot.material = mats[slot.material.name.split(".")[0]]
    return ob


body = load("Torso")
helm = load("A01_Helmet")
scene.render.use_persistent_data = True


def show(name, sex, style, angle, tint, keys=(0, 0, 0), helmet=False):
    for k, o in objects.items():
        o.hide_render = o.hide_viewport = k not in (
            ("Face_" + sex if not helmet else ""),
            style,
        )
    helm.hide_render = not helmet
    hair.node_tree.nodes["Tint"].inputs[2].default_value = (*tint, 1)
    for k, w in zip(meta["targets"], keys):
        objects["Face_" + sex].data.shape_keys.key_blocks[k].value = w
    bk.camera(
        (104 * np.cos(angle), 104 * np.sin(angle), 181),
        (0, 0, 172.0 if name == "profile" else 175.8),
        lens=(83 if name == "profile" else 101) if not helmet else 73,
    )
    bk.shot(out / (name + ".png"))


show("f", "F", "Long", -0.34, (0.134, 0.044, 0.018))
show("m", "M", "Crop", 0.44, (0.044, 0.029, 0.022))
if not quick or "all" in sys.argv:
    show("f_alt", "F", "Crop", -0.34, (0.38, 0.22, 0.11), (1, 1, 1))
    show("m_alt", "M", "Long", 0.44, (0.098, 0.114, 0.137), (1, 1, 1))
    show("f_shape", "F", "Long", -0.34, (0.134, 0.044, 0.018), (1, 1, 1))
    show("m_shape", "M", "Crop", 0.44, (0.044, 0.029, 0.022), (1, 1, 1))
    show("profile", "F", "Long", -1.92, (0.134, 0.044, 0.018))
    show("helmet", "M", "Crop_Fit", -0.6, (0.066, 0.029, 0.022), helmet=True)
