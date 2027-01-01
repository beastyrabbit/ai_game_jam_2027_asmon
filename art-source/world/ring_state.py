"""Reference playback for h8_brood_release. All times are relative to claw release."""

from bisect import bisect_right


def sample(event, seconds):
    """Absolute poses and visibility. Negative time resets even a partially played fall."""
    phase = (
        "reset"
        if seconds < 0
        else "after"
        if seconds >= event["durationSec"]
        else "release"
    )
    state = event[phase]
    visible = {}
    poses = {}
    for track in event["tracks"]:
        frames = track["keys"]
        j = bisect_right(frames, seconds, key=lambda pose: pose["timeSec"])
        flying = track["instanceIndex"]
        visible[flying] = 0 < j < len(frames)
        visible[track["groundIndex"]] = j == len(frames)
        if visible[flying]:
            a, b = frames[j - 1 : j + 1]
            t = (seconds - a["timeSec"]) / (b["timeSec"] - a["timeSec"])
            pose = {k: a[k] + (b[k] - a[k]) * t for k in ("pitch", "yaw", "roll")}
            pose["cm"] = [
                x + (y - x) * t for x, y in zip(a["cm"], b["cm"], strict=True)
            ]
            poses[flying] = pose
    return {
        "intact": state["intact"],
        "torn": "ring_torn" in state["show"],
        "visible": visible,
        "poses": poses,
    }
