def camera(name, eye, target, lens):
    data = bpy.data.cameras.new(name)
    ob = place(data, eye)
    ob.rotation_euler = (V(target) - V(eye)).to_track_quat("-Z", "Y").to_euler()
    data.type = "PERSP"
    data.lens = lens
    data.clip_end = 22000
    return ob


eye = camera("Ufer", (0, -483, 167), (-26, 113, 348), 16.6)
close = camera("Wurzel", (-36, -354, 105), (-123, -135, 36), 46)
sc.camera = eye
sc.render.engine = "CYCLES"
sc.cycles.samples = 7 if "draft" in sys.argv else 22
sc.cycles.max_bounces = 5
sc.cycles.transparent_max_bounces = 10
sc.cycles.use_denoising = True
sc.render.resolution_percentage = 100
sc.render.resolution_x = 700 if "draft" in sys.argv else 1440
sc.render.resolution_y = 560 if "draft" in sys.argv else 1152
sc.render.use_stamp = False
sc.view_settings.view_transform = "AgX"
sc.view_settings.look = "None"
sc.view_settings.exposure = -3.49
sc.world = bpy.data.worlds.new("Sky")
sc.world.use_nodes = True
nt = sc.world.node_tree
sky = node("TexSky")
sky.sky_type = "MULTIPLE_SCATTERING"
sky.sun_elevation = 0.60
sky.sun_rotation = 4.08
sky.sun_size = 0.021
setin(nt.nodes["Background"], 0, sky.outputs[0])
fog = shader("Air")
out = nt.nodes["Material Output"]
nt.links.remove(out.inputs[0].links[0])
mist = node("VolumeScatter")
setin(mist, "Density", 0.000068)
setin(mist, "Color", (0.82, 0.89, 0.98, 1))
setin(mist, "Anisotropy", 0.18)
setin(out, "Volume", mist.outputs[0])
bpy.ops.mesh.primitive_cube_add(size=2, location=(0, 1400, 320))
volume = bpy.context.object
volume.name = "Haze"
volume.scale = (5300, 2100, 1600)
volume.data.materials.append(fog)
volume.display_type = "WIRE"
if "write" in sys.argv:
    bpy.ops.object.select_all(action="DESELECT")
    for screen in bpy.data.screens:
        for area in screen.areas:
            for space in area.spaces:
                if space.type == "VIEW_3D":
                    space.clip_end = 30000
                    space.region_3d.view_distance = 1480
                    space.region_3d.view_location = (0, 0, 290)
                if space.type == "FILE_BROWSER" and space.params:
                    space.params.directory = b"/" * 512
                    space.params.directory = b"//"
    bpy.ops.outliner.orphans_purge(do_recursive=True)
    objs = [o for o in sc.objects if o.type == "MESH" and o != volume]
    print(
        "MEASURE",
        len(objs),
        len({o.data for o in objs}),
        sum(len(o.data.loop_triangles) for o in objs),
        sum(len(m.loop_triangles) for m in {o.data for o in objs}),
        flush=True,
    )
    bpy.ops.wm.save_as_mainfile(
        filepath=str(cache / "Shore.blend"), compress=False, relative_remap=False
    )
if "test" in sys.argv:
    exec((base / "view.py").read_text())
