"""Review images and clip from the finished .blend.

blender -b --factory-startup -P show_runner.py -- BLEND OUTDIR stills|broken|swarm|video
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "..", "lib"), HERE]
import bpy
import numpy as np
from mathutils import Euler, Matrix, Vector

import blkit as bk
import motion
import rigkit

blend, out, mode = sys.argv[sys.argv.index("--") + 1:][:3]
os.makedirs(out, exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=os.path.abspath(blend))
s = bpy.context.scene
arm = bpy.data.objects["Armature"]
L = [bpy.data.objects[f"SK_Beetle_Runner_LOD{i}"] for i in range(4)]
C = motion.clips()


def ground(color=(0.17, 0.125, 0.085), bumps=True):
    """Bare trampled earth, only for judging contrast."""
    o = bpy.data.objects["floor"]
    m = o.data.materials[0]
    N, K = m.node_tree.nodes, m.node_tree.links
    b = N["Principled BSDF"]
    co = N.new("ShaderNodeNewGeometry")
    n1, r = N.new("ShaderNodeTexNoise"), N.new("ShaderNodeValToRGB")
    n1.inputs["Scale"].default_value = 0.012
    n1.inputs["Detail"].default_value = 9
    K.new(co.outputs["Position"], n1.inputs["Vector"])
    r.color_ramp.elements[0].position, r.color_ramp.elements[1].position = 0.35, 0.68
    r.color_ramp.elements[0].color = (*[c * 0.45 for c in color], 1)
    r.color_ramp.elements[1].color = (*[c * 1.5 for c in color], 1)
    K.new(n1.outputs["Fac"], r.inputs[0])
    K.new(r.outputs[0], b.inputs["Base Color"])
    bp = N.new("ShaderNodeBump")
    bp.inputs["Distance"].default_value = 9
    bp.inputs["Strength"].default_value = 0.8
    K.new(n1.outputs["Fac"], bp.inputs["Height"])
    K.new(bp.outputs[0], b.inputs["Normal"])


def baked(ob, clip, f, hide=()):
    """Frozen copy of a pose, optionally without torn-off bones."""
    rigkit.play(arm, bpy.data.actions[clip])
    s.frame_set(int(f))
    dg = bpy.context.evaluated_depsgraph_get()
    me = bpy.data.meshes.new_from_object(ob.evaluated_get(dg))
    if hide:
        import bmesh
        ids = {ob.vertex_groups[h].index for h in hide}
        bad = {v.index for v in ob.data.vertices if any(g.group in ids and g.weight > 0.5 for g in v.groups)}
        bm = bmesh.new()
        bm.from_mesh(me)
        bm.verts.ensure_lookup_table()
        bmesh.ops.delete(bm, geom=[bm.verts[i] for i in bad], context="VERTS")
        bm.to_mesh(me)
        bm.free()
    return me


def put(me, loc=(0, 0, 0), rz=0.0, sc=1.0, name="x"):
    o = bpy.data.objects.new(name, me)
    o.location, o.rotation_euler, o.scale = loc, (0, 0, rz), (sc, sc, sc)
    s.collection.objects.link(o)
    return o


if mode == "stills":
    bk.studio(res=(1280, 900), samples=64)
    rigkit.play(arm, bpy.data.actions["Idle"])
    s.frame_set(0)
    for n, a, b, l in [("dreiviertel", (330, 250, 125), (0, 0, 66), 50), ("kopf", (275, 110, 78), (78, 4, 52), 68),
                       ("hinten", (-330, 270, 160), (0, 0, 64), 50), ("spielerblick", (430, -110, 172), (0, 0, 72), 42),
                       ("seite", (20, 640, 75), (0, 0, 78), 65), ("oben", (1, 60, 620), (0, 0, 40), 60)]:
        bk.camera(a, b, lens=l)
        bk.shot(os.path.join(out, f"{n}.png"))
    bk.sheet([os.path.join(out, f"{n}.png") for n in ("dreiviertel", "kopf", "seite", "hinten", "spielerblick", "oben")],
             os.path.join(out, "sheet.png"), 2)

elif mode == "broken":
    bk.studio(res=(1280, 900), samples=64)
    me = baked(L[0], "Stagger", 7, ("vane_l", "front_femur_l", "front_tibia_l", "front_foot_l", "front_toe0_l", "front_toe1_l", "front_toe2_l"))
    put(me)
    L[0].hide_render = True
    for n, loc, r in [("vane_l", (10, 165, 6), (math.radians(-95), math.radians(15), 0.35)), ("front_leg_l", (150, 110, 14), (1.5, 0.4, -0.5))]:
        o = bpy.data.objects[f"SM_Beetle_Runner_{n}"]
        o.hide_render = False
        o.location, o.rotation_euler = loc, r
        R = Euler(r).to_matrix()
        o.location.z = 0.5 - min((R @ v.co).z for v in o.data.vertices)
    bk.camera((330, 440, 230), (30, 70, 42), lens=40)
    bk.shot(os.path.join(out, "bruch.png"))
    bk.camera((170, 260, 120), (10, 20, 66), lens=60)
    bk.shot(os.path.join(out, "bruch_nah.png"))

elif mode == "swarm":
    bk.studio(res=(1920, 1080), samples=48, bg=(0.50, 0.56, 0.60), sun=3.6, strength=0.7)
    ground()
    rng = np.random.default_rng(4)
    frames = [baked(L[2], "Run", f) for f in range(0, 14, 2)] + [baked(L[2], "ChargeRun", f) for f in range(0, 12, 3)]
    L[0].hide_render = True
    pts = []
    while len(pts) < 50:
        p = np.array([rng.uniform(2550, 3900), rng.uniform(-1500, 1500)])
        if all(np.linalg.norm(p - q) > 185 for q in pts):
            pts.append(p)
    for i, (x, y) in enumerate(pts):
        me = frames[rng.integers(len(frames))]
        face = math.atan2(-y, -x) + rng.uniform(-0.3, 0.3)
        put(me, (x, y, 0), face, rng.uniform(0.9, 1.08), f"r{i}")
    print("SWARM", len(pts), "mean distance m", round(float(np.mean([np.hypot(*p) for p in pts]) / 100), 1))
    bk.camera((0, 0, 172), (3000, 0, 60), lens=24)  # about 74 degrees across, a usual shooter view
    bk.shot(os.path.join(out, "schwarm_30m.png"))
    bk.camera((0, 0, 172), (3000, 0, 60), lens=60)  # aiming
    bk.shot(os.path.join(out, "schwarm_30m_zielen.png"))

elif mode == "video":
    # one continuous take per clip, feet stand still on the ground while the body travels
    bk.studio(res=(1280, 720), samples=10, bg=(0.50, 0.56, 0.60), sun=3.6, strength=0.7)
    ground()
    seq = [("Idle", 1), ("Walk", 2), ("Run", 5), ("ChargeWarn", 1), ("ChargeRun", 5), ("AttackLunge", 1), ("HitLeft", 1), ("HitRight", 1),
           ("Stagger", 1), ("Death", 1)]
    k, x = 0, 0.0
    cam = bk.camera((0, 0, 0), (1, 0, 0), lens=42)
    for n, reps in seq:
        cnt, loop, sp = C[n][1], C[n][2], C[n][3]
        rigkit.play(arm, bpy.data.actions[n])
        total = cnt * reps if loop else cnt + (22 if n == "Death" else 0)
        for f in range(total):
            s.frame_set(f % cnt if loop else min(f, cnt))
            arm.location = (x, 0, 0)
            cam.location = (x + 360, 300, 130)
            cam.rotation_euler = (Vector((x + 10, 0, 62)) - cam.location).to_track_quat("-Z", "Y").to_euler()
            bk.shot(os.path.join(out, f"f{k:04d}.png"))
            k += 1
            x += sp / 30
    print("VIDEO frames", k)
