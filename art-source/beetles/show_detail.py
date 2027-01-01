"""In-place review of eye, jaw, antenna, valve and claw movements at 24 fps."""

import os
import subprocess
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "lib"))
import bpy
import blkit as bk
import rigkit

source, out = sys.argv[sys.argv.index("--") + 1 :]
os.makedirs(out, exist_ok=True)
shots = [
    ("runner", 1, "Idle", 0, 52, (251, 109, 72), (84, 0, 43), 49),
    ("runner", 1, "Idle", 48, 73, (201, -193, 50), (100, -78, 20), 54),
    ("runner", 1, "Run", 0, 42, (164, 476, 116), (0, 0, 66), 46),
    ("spitter", 1.08, "Spit", 0, 45, (325, 142, 288), (75, 0, 105), 49),
    ("porter", 2.05, "Idle", 0, 51, (268, 116, 35), (70, 0, 35), 50),
    ("porter", 2.05, "ChargeWarn", 0, 24, (421, 304, 156), (0, 0, 63), 47),
    ("porter", 2.05, "ChargeRun", 0, 24, (421, 304, 156), (0, 0, 63), 47),
]
count = 0
for kind, size, name, start, end, pos, target, lens in shots:
    bpy.ops.wm.open_mainfile(filepath=os.path.abspath(os.path.join(source, "beetle_" + kind + ".blend")))
    bk.studio((864, 520), samples=5, bg=(0.35, 0.38, 0.42), strength=0.84, sun=4.2)
    bk.camera([v * size for v in pos], [v * size for v in target], lens=lens)
    action = bpy.data.actions[name]
    rigkit.play(bpy.data.objects["Armature"], action)
    for i in range(round((end - start) * 24 / 30)):
        f = (start + i * 30 / 24) % int(action.frame_range[1])
        bpy.context.scene.frame_set(int(f), subframe=f % 1)
        bk.shot(os.path.join(out, f"detail{count:04d}.png"))
        count += 1
subprocess.run(
    [
        "ffmpeg",
        "-loglevel",
        "error",
        "-y",
        "-framerate",
        "24",
        "-i",
        os.path.join(out, "detail%04d.png"),
        "-frames:v",
        str(count),
        "-map_metadata",
        "-1",
        "-c:v",
        "libx264",
        "-preset",
        "medium",
        "-crf",
        "16",
        "-pix_fmt",
        "yuv420p",
        "-movflags",
        "+faststart",
        os.path.join(out, "kaefer-details.mp4"),
    ],
    check=True,
)
