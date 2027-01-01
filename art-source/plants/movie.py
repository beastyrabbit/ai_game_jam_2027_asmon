"""Combine the animated 3D foreground with the project's bank still."""

from pathlib import Path
import cv2 as cv, numpy as np, subprocess, sys

cv.setNumThreads(3)
folder = Path(__file__).resolve().parents[2] / "_bmad-output/pflanzen/bilder"
bg = cv.imread(str(folder / "Sumpf.webp"))
work = Path(sys.argv[1])
W, H = 1280, 720


def composite(i):
    t = (i - 1) / 24
    approach = np.exp(-(((t - 5) / 1.4) ** 2))
    zoom = 0.74 + 0.034 * approach
    matrix = np.array(
        [
            [zoom, 0, W / 2 - bg.shape[1] * zoom / 2 - 9 * np.sin(t * 0.4)],
            [0, zoom, H / 2 - bg.shape[0] * zoom / 2 + 3 * np.sin(t * 0.94)],
        ]
    )
    base = cv.warpAffine(bg, matrix, (W, H)).astype(np.float32)
    frame = cv.imread(str(work / f"{i:04d}.png"), cv.IMREAD_UNCHANGED)
    alpha = frame[:, :, 3:4].astype(np.float32) / 255
    rgb = frame[:, :, :3].astype(np.float32)
    # Premultiply before filtering to preserve the edges of fine ribbons.
    fg = cv.GaussianBlur(
        (rgb * 0.93 + np.array([6, 8, 13], np.float32)) * alpha, (5, 5), 0.82
    )
    weight = cv.GaussianBlur(alpha, (5, 5), 0.82)[:, :, None]
    halo = cv.GaussianBlur(cv.resize(np.maximum(fg - 110, 0), (320, 180)), (17, 17), 4)
    return np.clip(
        base * (1 - weight * 0.94) + fg + cv.resize(halo, (W, H)) * 0.35, 0, 255
    ).astype(np.uint8)


if len(sys.argv) > 2:
    for n in sys.argv[2:]:
        cv.imwrite(str(work / (n + ".jpg")), composite(int(n)))
else:
    pipe = subprocess.Popen(
        [
            "ffmpeg",
            "-v",
            "error",
            "-y",
            "-f",
            "rawvideo",
            "-pix_fmt",
            "bgr24",
            "-s",
            "1280x720",
            "-r",
            "24",
            "-i",
            "-",
            "-an",
            "-threads",
            "3",
            "-c:v",
            "libx264",
            "-crf",
            "17",
            "-pix_fmt",
            "yuv420p",
            "-map_metadata",
            "-1",
            "-movflags",
            "+faststart",
            str(folder / "Schwebesaat.mp4"),
        ],
        stdin=subprocess.PIPE,
    )
    for i in range(1, 241):
        pipe.stdin.write(composite(i).tobytes())
    pipe.stdin.close()
    assert pipe.wait() == 0
