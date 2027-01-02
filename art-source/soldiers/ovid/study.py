"""Still study. All modelling dimensions in cm except the cloth solver in metres."""

import bpy, numpy as np
from math import sin, cos
from mathutils import Vector as V, Matrix as M
from pathlib import Path
import blkit as bk, rigkit, motion, tailor


def grid(name, p, material=None, flip=False):
    h, w, _ = p.shape
    k = (np.arange(h - 1)[:, None] * w + np.arange(w - 1)).ravel()
    f = np.stack([k, k + 1, k + w + 1, k + w], 1)
    if flip:
        f = f[:, ::-1]
    me = bpy.data.meshes.new(name)
    me.from_pydata(p.reshape(-1, 3).tolist(), [], f.tolist())
    me.polygons.foreach_set("use_smooth", np.ones(len(f), bool))
    me.update()
    o = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(o)
    if material:
        me.materials.append(material)
        uv = me.uv_layers.new()
        t = f.ravel()
        uv.data.foreach_set(
            "uv", np.stack([t % w / (w - 1), t // w / (h - 1)], 1).astype("f").ravel()
        )
    return o


def apply(o):
    dg = bpy.context.evaluated_depsgraph_get()
    new = bpy.data.meshes.new_from_object(
        o.evaluated_get(dg), depsgraph=dg, preserve_all_data_layers=True
    )
    o.modifiers.clear()
    o.parent = None
    o.data = new
    return o


def high(o, levels=2, thickness=0):
    if levels:
        m = o.modifiers.new("Silhouette", "SUBSURF")
        m.levels = m.render_levels = levels
    if thickness:
        m = o.modifiers.new("Lining", "SOLIDIFY")
        m.thickness = thickness
        m.offset = -1
        m.material_offset = 1
        m = o.modifiers.new("Turned edge", "BEVEL")
        m.width = thickness * 0.32
        m.segments = 3
    return o


def drape(p, place, out, label):
    cache = out / (label + ".npy")
    if cache.exists():
        return np.load(cache)
    sc = bpy.context.scene
    # The proxy body and cloth both use physical units. Pin the yoke and front seam.
    proxy = []
    for src in place:
        me = src.data.copy()
        o = bpy.data.objects.new("Form", me)
        sc.collection.objects.link(o)
        me.transform(M.Scale(0.01, 4))
        o.modifiers.new("Form", "COLLISION")
        o.collision.thickness_outer = 0.004
        o.collision.cloth_friction = 7
        proxy.append(o)
    cloth = grid("Muslin", p * 0.01)
    h, w, _ = p.shape
    g = cloth.vertex_groups.new(name="Pins")
    for j in range(h):
        for i in range(w):
            weight = max(1 - j / 5, 1 - i / 3, 1 - (w - 1 - i) / 3)
            if label == "Bodice":
                weight = max(weight, 1 - (h - 1 - j) / 3, 1 - abs(i - (w - 1) / 2) / 11)
            elif label == "Skirt":
                weight = max(weight, 0.18 * (1 - abs(i - (w - 1) / 2) / 16))
            if weight > 0:
                g.add([j * w + i], weight, "REPLACE")
    sim = cloth.modifiers.new("Silk", "CLOTH")
    st = sim.settings
    st.quality = 8
    st.vertex_group_mass = g.name
    st.mass = 0.032 if label in ("Bodice", "Skirt") else 0.07
    st.tension_stiffness = 38
    st.compression_stiffness = 32
    st.shear_stiffness = 14
    st.bending_stiffness = 1.4 if label == "Skirt" else 0.42
    st.air_damping = 3
    sim.collision_settings.distance_min = 0.003
    sim.collision_settings.collision_quality = 4
    sim.collision_settings.use_self_collision = True
    sim.collision_settings.self_distance_min = 0.0035
    sc.gravity = (0, 0, -9.81)
    sim.point_cache.frame_start = 1
    sim.point_cache.frame_end = 26
    for i in range(1, 27):
        sc.frame_set(i)
        dg = bpy.context.evaluated_depsgraph_get()
        q = (
            np.array([v.co[:] for v in cloth.evaluated_get(dg).data.vertices]).reshape(
                p.shape
            )
            * 100
        )
    print(
        label,
        "movement",
        np.percentile(np.linalg.norm(q - p, axis=2), [10, 50, 95, 100]),
        flush=True,
    )
    assert np.isfinite(q).all() and np.max(np.linalg.norm(q - p, axis=2)) < 36
    for o in [cloth, *proxy]:
        bpy.data.objects.remove(o, do_unlink=True)
    np.save(cache, q)
    return q


def stage(out, fast):
    sc = bpy.context.scene
    for o in list(sc.objects):
        if o.type == "LIGHT":
            bpy.data.objects.remove(o, do_unlink=True)
    bk.studio(
        (770, 790) if fast else (1800, 1840),
        samples=5 if fast else 32,
        floor=False,
        strength=0.275,
        sun=0,
    )
    sc.render.use_compositing = False
    sc.render.film_transparent = False
    sc.render.use_persistent_data = True
    sc.view_settings.exposure = -0.08
    tree = sc.world.node_tree

    def node(k):
        return tree.nodes.new("ShaderNode" + k)

    env = node("TexEnvironment")
    light = "studio_small_09_2k.hdr"
    local = out.parent / "light" / light
    if local.exists():
        env.image = bpy.data.images.load(str(local))
    else:
        with bpy.data.libraries.load(
            str(Path(__file__).with_name("Ovid_Study.blend"))
        ) as (source, dest):
            assert light in source.images
            dest.images = [light]
        env.image = dest.images[0]
    assert env.image.size[:] == (2048, 1024)
    tc = node("TexCoord")
    rot = node("Mapping")
    rot.inputs["Rotation"].default_value[2] = 1.75
    l = tree.links.new
    l(tc.outputs["Generated"], rot.inputs[0])
    l(rot.outputs[0], env.inputs[0])
    l(env.outputs[0], tree.nodes["Background"].inputs[0])
    mix = node("MixShader")
    wall = node("Background")
    wall.inputs[0].default_value = (0.105, 0.121, 0.133, 1)
    l(node("LightPath").outputs["Is Camera Ray"], mix.inputs[0])
    l(tree.nodes["Background"].outputs[0], mix.inputs[1])
    l(wall.outputs[0], mix.inputs[2])
    l(mix.outputs[0], tree.nodes["World Output"].inputs[0])
    for pos, power, size, col in [
        ((82, -119, 206), 206000, 73, (1, 0.9, 0.79)),
        ((-66, -54, 175), 116000, 52, (0.77, 0.88, 1)),
    ]:
        lamp = bpy.data.lights.new("Softbox", "AREA")
        lamp.shape = "DISK"
        lamp.energy = power
        lamp.size = size
        lamp.color = col
        o = bpy.data.objects.new("Softbox", lamp)
        sc.collection.objects.link(o)
        o.location = pos
        o.rotation_euler = (
            (V((10, -12, 125)) - o.location).to_track_quat("-Z", "Y").to_euler()
        )
    return sc


def shot(out, key, p, d, az, lens):
    target = V(p)
    loc = target + V((cos(az), sin(az), 0.045)).normalized() * d
    bk.camera(loc, target, lens=lens)
    bk.shot(out / (key + ".png"))


def create(arm, base, Cloth, angles, mats, out, flags):
    old = "old" in flags
    sc = bpy.context.scene
    if old:
        bpy.ops.wm.open_mainfile(filepath=str(Path(__file__).with_name("Ovid.blend")))
        sc = bpy.context.scene
        arm = bpy.data.objects["Armature"]
        rigkit.play(arm, bpy.data.actions["Idle"])
        sc.frame_set(10)
        render(out, flags)
        return
    if not old:
        tailor.cut(base, Cloth, angles, inset=True)
    frame = motion.pose(arm, base, "Idle", 10)
    act = rigkit.action(arm, "Pose", [frame, frame], False, complete=True)
    rigkit.play(arm, act)
    sc.frame_set(0)
    objs = {o.name: o for o in sc.objects if o.type == "MESH"}
    for o in objs.values():
        apply(o)
    objs["Seal_Source"].hide_render = True
    for part in ("Ovid_Stole_R", "Ovid_Stole_L"):
        for v in objs[part].data.vertices:
            if v.co.z < 110:
                v.co.x -= min(3.5, (110 - v.co.z) * 1.48)
    if not old:
        layers = []
        proxies = [objs[k] for k in ("Ovid_Sleeve_r", "Ovid_Tunic")]
        for label, h, w in [("Mantle", 19, 78), ("Epaulette", 14, 64)]:
            o = objs["Ovid_" + label]
            p = np.array([v.co[:] for v in o.data.vertices[: h * w]]).reshape(h, w, 3)
            assert p[..., 1].mean() < 0
            q = drape(p, proxies, out, label)
            q = p * 0.24 + q * 0.76
            q[:3, :, 2] -= np.array([1.54, 0.79, 0.34])[:, None]
            for _ in range(2):
                q[:, 1:-1] = (q[:, 2:] + 2 * q[:, 1:-1] + q[:, :-2]) * 0.25
                q[1:-1] = (q[2:] + 2 * q[1:-1] + q[:-2]) * 0.25
            push = np.clip((-q[..., 1] - 34) / 19, 0, 1)
            q[..., 1] += push * 6.2
            q[..., 2] -= push * 2.7
            q[:3, :14, 2] -= np.linspace(1.05, 0, 3)[:, None]
            if label == "Epaulette":
                # Ease the facing over the outer ridge of the long cape.
                z = np.clip((157 - q[..., 2]) / 13, 0, 1)
                side = np.clip((-q[..., 1] - 19) / 14, 0, 1)
                q[..., 0] += 3.8 * side * z * np.tanh(q[..., 0] / 6)
                q[..., 1] -= 1.6 * side * z
                q[..., 2] += 1.7 * side * z
                q[:4, :6, 2] -= np.linspace(0.92, 0, 4)[:, None]
            # Retain the opposite shoulder and remove the right pattern including the old facing.
            import bmesh

            bm = bmesh.new()
            bm.from_mesh(o.data)
            bm.verts.ensure_lookup_table()
            bmesh.ops.delete(
                bm, geom=list(bm.verts)[: len(bm.verts) // 2], context="VERTS"
            )
            bm.to_mesh(o.data)
            bm.free()
            panel = grid(label, q, mats["Pearl"])
            panel.data.materials.append(mats["Braid"])
            high(panel, 2, 0.205)
            layers.append((panel, q))
            proxies.append(panel)
        for k in (
            "Ovid_Tunic",
            "Ovid_Sleeve_r",
            "Ovid_Sleeve_l",
            "Ovid_Stole_R",
            "Ovid_Stole_L",
            "Ovid_Collar",
            "Ovid_Hands",
            "Ovid_Belt",
            "Ovid_Cuff_r",
            "Ovid_Oil",
        ):
            high(objs[k], 2)
        if "plain" not in flags:
            import couture

            couture.finish(
                objs,
                layers,
                mats,
                out,
                flags,
                M(frame["hand_r"]) @ base["hand_r"].inverted(),
            )
    import folds

    folds.gown(objs, mats, out)
    folds.fastener(layers[1][1], mats)
    folds.stain(sc)
    if "maps" in flags:
        import textile

        textile.transfer(out, layers, objs, mats)
    if "master" in flags:
        sc = stage(out, False)
        target = V((10, -20, 125))
        bk.camera(
            target + V((cos(-0.48), sin(-0.48), 0.045)).normalized() * 200,
            target,
            lens=92,
        )
        for o in list(sc.objects):
            if o.type == "ARMATURE" or o.hide_render:
                bpy.data.objects.remove(o, do_unlink=True)
        bpy.data.orphans_purge(do_recursive=True)
        for img in bpy.data.images:
            if img.source == "FILE" and img.users:
                if not img.packed_file:
                    img.pack()
                img.filepath_raw = "/" * 1023
                img.filepath_raw = "//" + img.name
                for f in img.packed_files:
                    f.filepath = "/" * 1023
                    f.filepath = img.filepath_raw
        for screen in bpy.data.screens:
            for a in screen.areas:
                space = a.spaces.active
                if a.type == "VIEW_3D":
                    space.overlay.show_overlays = False
                    space.region_3d.view_perspective = "CAMERA"
                if a.type == "FILE_BROWSER" and space.params:
                    space.params.directory = b"/" * 1023
                    space.params.directory = b"//"
        sc.render.filepath = "//"
        bpy.context.preferences.filepaths.save_version = 0
        bpy.ops.wm.save_as_mainfile(
            filepath=str(out / "Ovid_Study.blend"),
            copy=True,
            compress=True,
            relative_remap=False,
        )
        return
    if "onlymaps" not in flags:
        render(out, flags)


def render(out, flags):
    sc = stage(out, "quick" in flags)
    dg = bpy.context.evaluated_depsgraph_get()
    print(
        "triangles",
        sum(
            bk.tris(o.evaluated_get(dg))
            for o in sc.objects
            if o.type == "MESH" and not o.hide_render
        ),
        flush=True,
    )
    views = [
        ("body", (10, -20, 125), 200, -0.48, 92),
        ("near", (14, -29, 102), 50, -0.99, 46),
        ("detail", (15, -17, 140), 50, -0.45, 42),
        ("chest", (17, -2, 134), 50, -0.21, 54),
        ("fall", (6, -3, 79), 285, -0.41, 58),
    ]
    if "old" in flags:
        views = views[:4]
    for k, target, d, a, lens in views:
        if "roomonly" not in flags:
            shot(out, k, target, d, a, lens)
    if ("room" in flags or "roomonly" in flags) and "audit" not in flags:
        import workshop

        workshop.test(out, "quick" in flags)
        return
    if "audit" in flags:
        m = bpy.data.materials.new("Plaster")
        m.use_nodes = True
        b = m.node_tree.nodes["Principled BSDF"]
        b.inputs["Base Color"].default_value = (0.37, 0.37, 0.37, 1)
        b.inputs["Roughness"].default_value = 0.72
        bpy.context.view_layer.material_override = m
        sc.cycles.samples = 14
        for k, target, d, a, lens in views:
            shot(out, "grey-" + k, target, d, a, lens)
        edge = m.node_tree.nodes.new("ShaderNodeWireframe")
        edge.use_pixel_size = True
        edge.inputs[0].default_value = 0.63
        mix = m.node_tree.nodes.new("ShaderNodeMixRGB")
        mix.inputs[1].default_value = (0.55, 0.55, 0.55, 1)
        mix.inputs[2].default_value = (0.013, 0.018, 0.021, 1)
        m.node_tree.links.new(edge.outputs[0], mix.inputs[0])
        m.node_tree.links.new(mix.outputs[0], b.inputs[0])
        sc.cycles.use_denoising = False
        for k, target, d, a, lens in views[:3]:
            shot(out, "wire-" + k, target, d, a, lens)

        if "room" in flags:
            sc.cycles.use_denoising = True
            bpy.context.view_layer.material_override = None
            import workshop

            workshop.test(out, "quick" in flags)
