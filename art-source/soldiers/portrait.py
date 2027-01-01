"""A single, unexported fitting pose, based on the left figure in trupp-06."""

import os
import math
import bpy
import blkit as bk
from mathutils import Vector as V, Matrix as M


def studio(size, samples):
    bk.studio(size, samples=samples, bg=(0.68, 0.62, 0.58), strength=0.29, sun=1.55)
    s = bpy.context.scene
    # Keep only a shallow ground strip behind the boots in the low camera view.
    floor = bpy.data.objects["floor"]
    floor.scale = (0.008, 0.008, 1)
    floor.data.materials[0].node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (
        0.82,
        0.74,
        0.68,
        1,
    )
    for pos, power, w, h, color in [
        ((124, -165, 275), 265000, 130, 130, (1, 0.91, 0.82)),
        ((-74, 94, 248), 312000, 80, 105, (1, 0.86, 0.72)),
        ((155, 84, 171), 54000, 18, 112, (0.7, 0.82, 1)),
        ((160, -68, 192), 57000, 10, 87, (1, 0.93, 0.87)),
    ]:
        data = bpy.data.lights.new("Softbox", "AREA")
        data.shape = "RECTANGLE"
        data.energy = power
        data.color = color
        data.size = w
        data.size_y = h
        lamp = bpy.data.objects.new("Softbox", data)
        s.collection.objects.link(lamp)
        lamp.location = pos
        lamp.rotation_euler = (V((0, 0, 120)) - lamp.location).to_track_quat("-Z", "Y").to_euler()
    # A paper-coloured sweep behind the figure, independent of reflection lighting.
    nd = s.world.node_tree
    light = nd.nodes.new("ShaderNodeLightPath")
    mix = nd.nodes.new("ShaderNodeMixShader")
    wall = nd.nodes.new("ShaderNodeBackground")
    wall.inputs[0].default_value = (1, 0.904, 0.858, 1)
    wall.inputs[1].default_value = 1.96
    nd.links.new(light.outputs["Is Camera Ray"], mix.inputs[0])
    nd.links.new(nd.nodes["Background"].outputs[0], mix.inputs[1])
    nd.links.new(wall.outputs[0], mix.inputs[2])
    nd.links.new(mix.outputs[0], nd.nodes["World Output"].inputs[0])


def camera():
    return bk.camera((540, -179, 112), (0, 5, 96), ortho=207)


def frame(x, y):
    x = V(x).normalized()
    z = x.cross(V(y)).normalized()
    return M((x, z.cross(x), z)).transposed()


# Fitted around the solid surfaces of study 01. First three values are flexion
# in radians, followed by optional sideways spread and thumb opposition.
GRIP = {
    "thumb_r": [0.1597, 0.2121, -0.2972, 0.0954, 0.3377],
    "index_r": [-0.0895, 0.7374, 0.5057, 0.3693],
    "middle_r": [-0.1136, 0.8895, 0.5967],
    "ring_r": [0.2167, 0.5415, 0.7743],
    "pinky_r": [0.1563, 0.6879, 0.7334],
    "thumb_l": [-0.79, -0.3811, 0.2893, 0.86, 0.2118],
    "index_l": [-0.004, -0.6582, -0.8671],
    "middle_l": [0.1879, -1.0193, -0.6305],
    "ring_l": [-0.0078, -0.6879, -0.7626],
    "pinky_l": [0.1589, -0.9838, -0.7372],
}


def grasp(bones):
    """Solve elbows at fixed wrist targets. The palm is oriented independently."""
    # Local X along the prop, Z upwards across the stock.
    offset, tip, twist, lean = 5.98103, 0.17082, -0.2, 0.19761
    polewidth = 52.81322
    tilt, pitch = 0.21, 0.49514
    gun = frame((tilt, 0.84, -pitch), (-0.84, tilt, 0))
    origin = V((25.96701, -5.02464, 133.80701))
    transforms = {}

    def align(name, rot, pt=None):
        p = V(bones[name][0])
        transforms[name] = M.Translation(p if pt is None else pt) @ rot.to_4x4() @ M.Translation(-p)

    align("head", M.Rotation(0.24, 3, "Z") @ M.Rotation(0.073, 3, "Y"))
    for suffix, angle in (("r", -0.24), ("l", 0.28)):
        align("foot_" + suffix, M.Rotation(angle, 3, "Z"))
    for side, sign in [("r", -1), ("l", 1)]:

        def key(part):
            return part + "_" + side

        def at(part):
            return V(bones[key(part)][0])

        a, b, c = map(at, ("upperarm", "lowerarm", "hand"))
        if side == "r":
            palm = origin + gun @ V((-1.6, -offset, -6.65))
            handframe = frame(gun.col[2] - tip * gun.col[0], gun.col[1] + twist * gun.col[0])
        else:
            palm = origin + gun @ V((30.4, -3.3, -4.1))
            handframe = frame(gun.col[0], -gun.col[2] - lean * gun.col[1])
        hand = handframe @ frame(V((1, 0, 0)), V((0, 1, 0.43 * sign))).transposed()
        target = palm - hand @ (at("middle_01") - c)
        d = target - a
        u, v = (b - a).length, (c - b).length
        length = min(d.length, u + v - 0.1)
        direction = d.normalized()
        wrist = a + length * direction
        hint = V((-3, sign * polewidth, 113)) - a
        pole = (hint - hint.project(direction)).normalized()
        along = (length**2 + u**2 - v**2) / (2 * length)
        elbow = a + direction * along + pole * math.sqrt(max(0, u * u - along * along))
        upper = (b - a).rotation_difference(elbow - a).to_matrix()
        lower = (c - b).rotation_difference(wrist - elbow).to_matrix()
        align(key("upperarm"), upper)
        turn = 0.1533 if side == "r" else -1.23
        lower = M.Rotation(turn, 3, (wrist - elbow).normalized()) @ lower
        align(key("lowerarm"), lower, elbow)
        align(key("hand"), hand, wrist)
        for finger in ("index", "middle", "ring", "pinky", "thumb"):
            rot = hand
            parent = key("hand")
            for j in range(1, 4):
                name = key(finger + f"_0{j}")
                angles = GRIP[finger + "_" + side]
                rot = rot @ M.Rotation(angles[j - 1], 3, "Z" if finger == "thumb" else "X")
                if j == 1 and len(angles) > 3:
                    rot = rot @ M.Rotation(angles[3], 3, "Y")
                    if len(angles) > 4:
                        rot = rot @ M.Rotation(angles[4], 3, "X")
                align(name, rot, transforms[parent] @ V(bones[name][0]))
                parent = name
    for k, (_, _, _, parent) in bones.items():
        transforms.setdefault(k, transforms.get(parent, M.Identity(4)))
    return transforms, M.Translation(origin) @ gun.to_4x4()


def with_rifle(arm, bones, source, parts):
    arm.animation_data_clear()
    transforms, place = grasp(bones)
    for k in bones:
        bone = arm.pose.bones[k]
        bone.matrix = transforms[k] @ bone.bone.matrix_local
        bpy.context.view_layer.update()
    with bpy.data.libraries.load(os.path.join(source, "..", "weapons", "arsenal.blend")) as (data, dest):
        dest.objects = [x for x in data.objects if x.startswith("W01_") or x == "Ammo_W01"]
    for ob in dest.objects:
        bpy.context.scene.collection.objects.link(ob)
        ob.matrix_world = place
    check_grip(parts, dest.objects)


def check_grip(parts, rifle):
    """Compare actual evaluated mesh triangles, including the fingers and the display."""
    from mathutils.bvhtree import BVHTree

    depsgraph = bpy.context.evaluated_depsgraph_get()

    def tree(obj):
        obj = obj.evaluated_get(depsgraph)
        mesh = obj.data
        mesh.calc_loop_triangles()
        return BVHTree.FromPolygons(
            [obj.matrix_world @ v.co for v in mesh.vertices],
            [tri.vertices[:] for tri in mesh.loop_triangles],
            all_triangles=True,
        )

    assert len(rifle) == 5 and len(parts) == 7
    props = [(obj.name, tree(obj)) for obj in rifle]
    for part in parts:
        surface = tree(part)
        for name, prop in props:
            assert not surface.overlap(prop), (part.name, name)
    print("PASS portrait: no intersections with the rifle")
