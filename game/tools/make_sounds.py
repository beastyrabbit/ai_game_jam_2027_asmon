"""Synthesises the placeholder sounds for the shooting range. Standard library only."""
import math
import random
import struct
import wave
from pathlib import Path

RATE = 48000
OUT = Path(__file__).resolve().parent.parent / "Content" / "Sounds"


def render(seconds, voice, drive=1.0, seed=1):
    rng = random.Random(seed)
    low = 0.0
    out = []
    for i in range(int(seconds * RATE)):
        t = i / RATE
        noise = rng.uniform(-1, 1)
        low += 0.12 * (noise - low)
        out.append(math.tanh(drive * voice(t, noise, low)))
    fade = int(0.01 * RATE)
    for i in range(fade):
        out[-1 - i] *= i / fade
    peak = max(abs(x) for x in out) or 1
    return [x / peak * 0.9 for x in out]


def env(t, decay, start=0.0):
    return 0.0 if t < start else math.exp(-(t - start) / decay)


def shot(bass, crack, tail):
    def voice(t, noise, low):
        sweep = math.sin(2 * math.pi * (bass * t + 1.6 * (1 - math.exp(-t * 45))))
        return 1.5 * noise * env(t, crack) + 1.3 * sweep * env(t, 0.055) + 1.6 * low * env(t, tail)
    return voice


def click(times, pitch):
    def voice(t, noise, low):
        return sum((0.7 * noise + math.sin(2 * math.pi * pitch * t)) * env(t, 0.006, s) for s in times)
    return voice


SOUNDS = {
    "rifle": (0.55, shot(62, 0.012, 0.13), 2.6),
    "pistol": (0.42, shot(88, 0.009, 0.09), 2.2),
    "empty": (0.06, click([0.0], 2400), 1.0),
    "mag_out": (0.14, click([0.0, 0.05], 900), 1.0),
    "mag_in": (0.18, click([0.0, 0.09], 1400), 1.2),
    "hit": (0.07, lambda t, n, l: 0.9 * n * env(t, 0.008) + 0.5 * math.sin(2 * math.pi * 1500 * t) * env(t, 0.018), 1.4),
    "hit_weak": (0.16, lambda t, n, l: math.sin(2 * math.pi * 2600 * t) * env(t, 0.05) + 0.6 * n * env(t, 0.008), 1.4),
    "kill": (0.34, lambda t, n, l: 1.4 * math.sin(2 * math.pi * (150 - 170 * t) * t) * env(t, 0.09) + 2.0 * l * env(t, 0.07) + 0.5 * n * env(t, 0.01), 2.0),
    "crack": (0.20, lambda t, n, l: n * env(t, 0.014) + 0.8 * n * env(t, 0.01, 0.035) + 1.2 * l * env(t, 0.05), 1.8),
    "bite": (0.25, lambda t, n, l: 2.2 * l * env(t, 0.06) + 0.6 * math.sin(2 * math.pi * 110 * t) * env(t, 0.07), 1.8),
    "hurt": (0.22, lambda t, n, l: math.sin(2 * math.pi * 75 * t) * env(t, 0.08) + l * env(t, 0.05), 1.6),
    "land": (0.24, lambda t, n, l: math.sin(2 * math.pi * 58 * t) * env(t, 0.05) + 1.8 * l * env(t, 0.045) + 0.2 * n * env(t, 0.01), 1.8),
    "step": (0.10, lambda t, n, l: 1.6 * l * env(t, 0.02) + 0.5 * math.sin(2 * math.pi * 90 * t) * env(t, 0.018), 1.4),
    "slide": (0.75, lambda t, n, l: (1.3 * l + 0.25 * n) * math.sin(math.pi * min(1, t / 0.75)) ** 0.6 * (1 - 0.5 * t), 1.2),
    "dodge": (0.22, lambda t, n, l: 1.5 * l * math.sin(math.pi * min(1, t / 0.22)), 1.0),
}

if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    for index, (name, (seconds, voice, drive)) in enumerate(SOUNDS.items()):
        samples = render(seconds, voice, drive, seed=index + 1)
        with wave.open(str(OUT / f"{name}.wav"), "wb") as f:
            f.setnchannels(1)
            f.setsampwidth(2)
            f.setframerate(RATE)
            f.writeframes(b"".join(struct.pack("<h", int(x * 32767)) for x in samples))
