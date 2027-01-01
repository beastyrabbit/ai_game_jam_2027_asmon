"""15 fps silent preview of the in-place attack clips. The game supplies FX and travel."""

import os
import sys
import subprocess

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "lib"))
import bpy, blkit as bk, rigkit

source, out = sys.argv[sys.argv.index("--") + 1 :]
os.makedirs(out, exist_ok=True)
i = 0
for name, scale, clips, pos in [
    ("spitter", 1.08, [("Spit", 45)], (306, 410, 158)),
    ("porter", 2.05, [("ChargeWarn", 24), ("ChargeRun", 12), ("RamStuck", 54)], (416, 316, 143)),
]:
    bpy.ops.wm.open_mainfile(filepath=os.path.abspath(os.path.join(source, "beetle_" + name + ".blend")))
    arm = bpy.data.objects["Armature"]
    bk.studio((864, 576), samples=6, bg=(0.44, 0.45, 0.47), strength=0.81, sun=4.2)
    bk.camera([v * scale for v in pos], (0, 0, 66 * scale), lens=43)
    for clip, duration in clips:
        rigkit.play(arm, bpy.data.actions[clip])
        for frame in range(0, duration, 2):
            bpy.context.scene.frame_set(frame)
            bk.shot(os.path.join(out, f"preview{i:03d}.png"))
            i += 1
subprocess.run(
    [
        "ffmpeg",
        "-loglevel",
        "error",
        "-y",
        "-framerate",
        "15",
        "-i",
        os.path.join(out, "preview%03d.png"),
        "-frames:v",
        str(i),
        "-map_metadata",
        "-1",
        "-c:v",
        "libx264",
        "-preset",
        "medium",
        "-crf",
        "17",
        "-pix_fmt",
        "yuv420p",
        "-movflags",
        "+faststart",
        os.path.join(out, "angriffe.mp4"),
    ],
    check=True,
)
