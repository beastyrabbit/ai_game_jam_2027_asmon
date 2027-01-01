"""One clock for the Blender preview and Unreal. Rings turn about their inclined local Z axes."""

import math
import bpy
from forms import polar

FPS = 24
PERIOD = {"Ring": 90, "RingAussen": -140, "Spindel": 720}
MINT = (0.29, 1, 0.76)
WARM = (1, 0.64, 0.34)
SKY = (0.58, 0.8, 1)


def animate(objects):
    scene = bpy.context.scene
    scene.render.fps = FPS
    scene.frame_start, scene.frame_end = 1, 12 * FPS
    for name, obj in objects:
        if name in PERIOD:
            # Blender XYZ would rotate the tilt with the ring. Use Y * Z instead.
            obj.rotation_mode = "XZY"
            angle = obj.rotation_euler.z
            drive = obj.driver_add("rotation_euler", 2).driver
            drive.expression = f"{angle}+(frame-1)*{math.tau / FPS / PERIOD[name]}"
    scene.frame_set(1)


def lights():
    # Source, position, target, linear colour, power W, cutoff m, emitter size m.
    for a in (45, 135, 225):
        yield "Lichtrippe", polar(17.14, a, 2.4), polar(16.1, a, 1.3), MINT, 125, 4, 1.3
    yield "Spindel", (0, 0, 4.52), (0, 0, 0), MINT, 590, 7, 0.58
    for a in (0, 120, 240):
        yield "Ring", polar(6.9, a, 8.52), polar(2, a, 6), MINT, 88, 7, 2.1
        yield "RingAussen", polar(9.2, a, 11.1), polar(16, a, 7), MINT, 110, 10, 2.4
    yield "Kuppel", (0, 3, 19), (0, -1, 0), SKY, 5400, 34, 8
    yield "Kuppel", (-5, -10, 17), (-11, -9, 4), WARM, 1900, 25, 5
    for a in (60, 180):
        yield "Tor", polar(23, a, 2.8), polar(5, a, 0), WARM, 2950, 26, 4


def manifest(placements):
    def cm(p):
        return [round(100 * p[0], 3), round(-100 * p[1], 3), round(100 * p[2], 3)]

    motion = {}
    for key, period in PERIOD.items():
        mesh = "SM_Hoch_" + key
        first = next(p for p in placements if p["mesh"] == mesh)
        motion[mesh] = dict(
            pivotCm=first["cm"], axis="localZ", periodSeconds=abs(period), degreesPerSecond=-360 / period
        )
    return dict(
        instances=placements,
        motion=motion,
        daylight=dict(
            direction=[-12, 2, -21], colorLinear=[1, 0.75, 0.49], strength=7.5, angularDiameterRad=0.034
        ),
        lights=[
            dict(
                source=name,
                cm=cm(pos),
                aimCm=cm(target),
                colorLinear=color,
                powerW=power,
                rangeCm=distance * 100,
                diameterCm=width * 100,
            )
            for name, pos, target, color, power, distance, width in lights()
        ],
    )


def check_sweep(parts):
    # A full revolution stays inside these radial bounds, even with either ring tilted.
    bounds = {}
    for key, tilt in (("Spindel", 0), ("Ring", 5), ("RingAussen", 6)):
        v = [pt.co for pt in parts[key][0].data.vertices]
        maximum = max(p.length for p in v)
        minimum = min(
            math.hypot(p.x, p.y) * math.cos(math.radians(tilt)) - abs(p.z) * math.sin(math.radians(tilt))
            for p in v
        )
        if key == "Spindel":
            maximum = max(math.hypot(p.x, p.y) for p in v)
            assert min(p.z for p in v) > 4.59
        bounds[key] = (minimum, maximum)
    assert bounds["Spindel"][1] < bounds["Ring"][0]
    assert bounds["Ring"][1] < bounds["RingAussen"][0]
    assert bounds["RingAussen"][1] < 10  # inner stair edge 12 m, gallery 17 m


def verify_turns(scene):
    """Check all segments after reopening the saved scene, including the direction."""
    from mathutils import Matrix

    objects = [(obj, obj.name.split(".")[0]) for obj in scene.objects if obj.name.split(".")[0] in PERIOD]
    assert len(objects) == 29
    scene.frame_set(1)
    original = {obj: obj.matrix_world.copy() for obj, key in objects}
    for seconds in (3, 6, 12):
        scene.frame_set(1 + FPS * seconds)
        for obj, key in objects:
            expected = original[obj] @ Matrix.Rotation(math.tau * seconds / PERIOD[key], 4, "Z")
            assert all((a - b).length < 0.0001 for a, b in zip(expected, obj.matrix_world)), (key, seconds)
    scene.frame_set(1)
