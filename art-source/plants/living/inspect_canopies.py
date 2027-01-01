"""Check the gallery against the FBX recipes and photograph crowns from two angles."""

from collections import Counter
import bpy, sys, json
from pathlib import Path
from mathutils import Vector as V

src = Path(__file__).resolve().parents[1]
cache = Path(sys.argv[sys.argv.index("--") + 1])
draft = "draft" in sys.argv
bpy.ops.wm.open_mainfile(filepath=str(src / "Baumgarten.blend"), load_ui=False)
sc = bpy.context.scene
sc.view_layers[0].update()
rows = json.loads((src.parent / "export/plants/living/Baeume.json").read_text())[
    "crowns"
]
assert len(rows) == 80 and not bpy.data.libraries
assert all(
    im.packed_file and im.filepath.startswith("//")
    for im in bpy.data.images
    if im.type == "IMAGE"
)
groups = {}
for name, parts in rows.items():
    host = sc.objects[name]
    members = [o for o in host.children if o.name.startswith("SM_Dach_")]
    assert members and Counter(o.data.name for o in members) == Counter(parts.values())
    assert all(
        o.material_slots[0].material.name.startswith("M_Baumdach_") for o in members
    )
    fans = [o for o in members if "Faecher" in o.name]
    if fans:
        drops = [o for o in host.children if o.name.startswith("SM_P_Harz")]
        for drop in drops:
            dist = min(
                (ob.matrix_local @ v.co - drop.location).length
                for ob in fans
                for v in ob.data.vertices
            )
            assert dist < 0.01, (name, dist)
    for o in host.children:
        o.hide_render = True
    groups.setdefault(round(host.location.y / 3000) + 1, (host, members))
print("Verified", len(rows), sum(map(len, rows.values())), flush=True)
camera = bpy.data.objects.new("Probe", bpy.data.cameras.new("Probe"))
sc.collection.objects.link(camera)
sc.camera = camera
camera.data.type = "ORTHO"
camera.data.clip_end = 16000
sc.render.resolution_x = 480 if draft else 960
sc.render.resolution_y = 390 if draft else 780
sc.render.resolution_percentage = 100
sc.cycles.samples = 5 if draft else 16
sc.cycles.max_bounces = 4
sc.cycles.use_denoising = True
sc.view_settings.exposure = -3.25
# A neutral background keeps the dark shapes readable below the sky horizon.
nt = sc.world.node_tree
bg = nt.nodes["Background"]
sky = bg.inputs[0].links[0].from_socket
mix = nt.nodes.new("ShaderNodeMixRGB")
nt.links.new(
    nt.nodes.new("ShaderNodeLightPath").outputs["Is Camera Ray"], mix.inputs[0]
)
nt.links.new(sky, mix.inputs[1])
mix.inputs[2].default_value = (3.8, 5.3, 6.1, 1)
nt.links.new(mix.outputs[0], bg.inputs[0])
for i, (host, members) in sorted(groups.items()):
    for o in host.children:
        o.hide_render = False
    for near in (False, True):
        if near and i not in (1, 3, 5, 8, 10):
            continue
        axis = V((0.39, -1, -0.43 if near else 0.26)).normalized()
        rotation = (-axis).to_track_quat("-Z", "Y")
        points = [
            rotation.inverted() @ (ob.matrix_world @ v.co)
            for ob in members
            for v in ob.data.vertices
        ]
        lo = V(tuple(min(p[j] for p in points) for j in range(3)))
        hi = V(tuple(max(p[j] for p in points) for j in range(3)))
        span = hi - lo
        width = max(span.x, span.y * 960 / 780)
        center = rotation @ ((hi + lo) / 2)
        if near:
            center = max(
                (ob.matrix_world @ V(v) for ob in members for v in ob.bound_box),
                key=lambda p: p.dot(axis) * 0.63 + p.z * 0.37,
            )
            center = center.lerp(rotation @ ((hi + lo) / 2), 0.35 if i == 10 else 0.59)
        camera.data.ortho_scale = width * (0.49 if near else 1.12)
        camera.location = center + axis * 4900
        camera.rotation_euler = rotation.to_euler()
        sc.render.filepath = str(
            cache / (("Detail" if near else "Dach") + str(i) + ".png")
        )
        bpy.ops.render.render(write_still=True)
    for o in host.children:
        o.hide_render = True
