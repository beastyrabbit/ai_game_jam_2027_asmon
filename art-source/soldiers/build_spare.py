"""Build Spare, equipment, fit check and views. Args: export_root source_root preview_root."""

import os, sys, math, json

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "..", "lib"), HERE]
import bpy
import numpy as np
from mathutils import Matrix
from check_ground import check_export
import blkit as bk, fieldkit, rigkit, delivery, spare, finish, portrait, mounts


def pose(bones, t):
    # Short fit check. World-space deltas propagate down the rest hierarchy.
    transforms = {}
    turns = {
        "head": ("Z", -31),
        "spine_03": ("Z", 10),
        "thigh_l": ("Y", -35),
        "calf_l": ("Y", 56),
        "foot_l": ("Y", -21),
        "upperarm_r": ("Y", -32),
        "lowerarm_r": ("Y", -65),
        "lowerarm_l": ("Y", -57),
    }
    for k, (p, q, up, parent) in bones.items():
        local = Matrix.Identity(4)
        if k in turns or k.startswith(("middle_", "ring_", "index_", "pinky_")):
            axis, angle = turns.get(k, ("X", -33 if k.endswith("_l") else 33))
            origin = Matrix.Translation(p)
            local = origin @ Matrix.Rotation(math.radians(angle * t), 4, axis) @ origin.inverted()
        transforms[k] = transforms.get(parent, np.eye(4)) @ np.array(local)
    return transforms


out, src, show = sys.argv[sys.argv.index("--") + 1 :]
for path in (out, src, show):
    os.makedirs(path, exist_ok=True)
scene = bk.reset()
suit = spare.Suit()
obs = suit.meshes()
mat = finish.surface(os.path.join(out, "spare"))
for o in obs:
    finish.coat(o, mat)
# U along world Z, face normal -X.
rows = [(127, 0.19), (132, 6.4), (137, 6.4), (141, 3.8), (143, 0.24)]
corners = [
    [(-25.58, -w, z), (-25.58, -r, h), (-25.58, r, h), (-25.58, w, z)] for (z, w), (h, r) in zip(rows, rows[1:])
]
health = fieldkit.gauge("Health", corners, (0.13, 0.74, 0.72))
for loop in health.data.loops:
    _, y, z = health.data.vertices[loop.vertex_index].co
    health.data.uv_layers.active.data[loop.index].uv = ((z - 127) / 16, (y + 6.4) / 12.8)
health.vertex_groups.new(name="spine_04").add(range(len(health.data.vertices)), 1, "REPLACE")
obs.append(health)
arm = rigkit.armature(suit.bones)
frames = [pose(suit.bones, 0.5 - 0.5 * math.cos(math.pi * i / 15)) for i in range(31)]
sockets = mounts.attach(arm, mounts.spare(*portrait.grasp(suit.bones)))
delivery.export_set(
    os.path.join(out, "spare"), "Spare", arm, obs, {"Fit": frames}, (1, 0.37, 0.145, 0.055), sockets
)
# Separate module files let Unreal swap parts even if the importer combines meshes.
modules = os.path.join(out, "spare", "modules")
os.makedirs(modules, exist_ok=True)
report = {}
for ob in obs:
    filename = "SK_Spare_" + ob.name + ".fbx"
    path = os.path.join(modules, filename)
    delivery.fbx(path, [arm, ob], {"ARMATURE", "MESH"})
    report[filename] = os.path.getsize(path)
with open(os.path.join(modules, "sizes.json"), "w") as f:
    json.dump(report, f, indent=2)
scene.render.filepath = "//"
# Save an ordinary editable project with a clean file browser and framed model.
bpy.ops.object.select_all(action="DESELECT")
mat.node_tree.nodes.active = next(
    n for n in mat.node_tree.nodes if n.type == "TEX_IMAGE" and n.image.name == "T_Spare_D"
)
for screen in bpy.data.screens:
    for area in screen.areas:
        space = area.spaces.active
        if area.type == "FILE_BROWSER" and space.params:
            # Blender retains the tail of the old directory in its fixed-size buffer.
            space.params.directory = b"/" * 1023
            space.params.directory = b"//"
        if area.type == "VIEW_3D":
            space.overlay.show_overlays = False
            space.shading.color_type = "TEXTURE"
            space.region_3d.view_distance = 265
            space.region_3d.view_location = (0, 0, 96)
            space.region_3d.view_rotation = (
                Matrix.Rotation(1.11, 4, "Z") @ Matrix.Rotation(1.48, 4, "X")
            ).to_quaternion()
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(
    filepath=os.path.abspath(os.path.join(src, "spare.blend")), compress=True, relative_remap=False, copy=True
)
portrait.studio((920, 1230), 16)
ps = []
for i, (x, y) in enumerate([(1, 0), (1, 0.72), (-1, 0.37), (0, 1), (1, -0.38)]):
    if i == 2:
        health.data.materials[0].node_tree.nodes["Fill"].outputs[0].default_value = 0.63
    if i == 4:
        scene.frame_set(15)
    bk.camera((500 * x, 500 * y, 111), (0, 0, 96), ortho=213)
    path = os.path.join(show, f"spare_{i}.png")
    bk.shot(path)
    ps.append(path)
bk.sheet(ps[:4], os.path.join(show, "spare_grid.png"))
scene.frame_set(0)
portrait.with_rifle(arm, suit.bones, HERE, obs)
scene.render.resolution_x, scene.render.resolution_y = 992, 1740
scene.cycles.samples = 28
portrait.camera()
bk.shot(os.path.join(show, "spare_pose.png"))
scene.render.resolution_x, scene.render.resolution_y = 1240, 1260
bk.camera((480, -303, 166), (6, 0, 146), ortho=114)
bk.shot(os.path.join(show, "spare_detail.png"))
check_export(os.path.join(out, "spare"))
