"""Synthesises all game sounds procedurally using Python standard library only.

Existing legacy weapon & combat WAVs in Content/Sounds/*.wav are preserved byte-for-byte
unless --regenerate-legacy is explicitly passed (weapon feel is user-approved).
All T1 sounds are written under Content/Sounds/T1/*.wav at 22050 Hz 16-bit mono
with multiple pitch/timbre/level variants per sound and seamless crossfaded loops
for area ambience, keeping total audio size well below the 12 MB budget.
"""
import argparse
import math
import random
import struct
import wave
from pathlib import Path

LEGACY_RATE = 48000
T1_RATE = 22050
OUT = Path(__file__).resolve().parent.parent / "Content" / "Sounds"
T1_OUT = OUT / "T1"


# ---------------------------------------------------------------------------
# Legacy generator (kept verbatim for reference; never overwrites by default)
# ---------------------------------------------------------------------------

def render_legacy(seconds, voice, drive=1.0, seed=1):
    rng = random.Random(seed)
    low = 0.0
    out = []
    for i in range(int(seconds * LEGACY_RATE)):
        t = i / LEGACY_RATE
        noise = rng.uniform(-1, 1)
        low += 0.12 * (noise - low)
        out.append(math.tanh(drive * voice(t, noise, low)))
    fade = int(0.01 * LEGACY_RATE)
    for i in range(fade):
        out[-1 - i] *= i / fade
    peak = max(abs(x) for x in out) or 1
    return [x / peak * 0.9 for x in out]


def env(t, decay, start=0.0):
    return 0.0 if t < start else math.exp(-(t - start) / decay)


def ad(t, attack, decay, start=0.0):
    if t < start:
        return 0.0
    dt = t - start
    if attack > 0.0 and dt < attack:
        return dt / attack
    return math.exp(-(dt - attack) / max(1e-5, decay))


def shot(bass, crack, tail):
    def voice(t, noise, low):
        sweep = math.sin(2 * math.pi * (bass * t + 1.6 * (1 - math.exp(-t * 45))))
        return 1.5 * noise * env(t, crack) + 1.3 * sweep * env(t, 0.055) + 1.6 * low * env(t, tail)
    return voice


def click(times, pitch):
    def voice(t, noise, low):
        return sum((0.7 * noise + math.sin(2 * math.pi * pitch * t)) * env(t, 0.006, s) for s in times)
    return voice


LEGACY_SOUNDS = {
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


# ---------------------------------------------------------------------------
# T1 DSP helpers (22050 Hz mono 16-bit, standard library only)
# ---------------------------------------------------------------------------

def write_wav(path, samples, rate):
    path.parent.mkdir(parents=True, exist_ok=True)
    pcm = bytearray(len(samples) * 2)
    for idx, x in enumerate(samples):
        val = max(-32767, min(32767, int(x * 32767.0)))
        struct.pack_into("<h", pcm, idx * 2, val)
    with wave.open(str(path), "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(rate)
        wf.writeframes(pcm)


def normalize(samples, target_peak=0.88):
    peak = max((abs(x) for x in samples), default=0.0)
    if peak < 1e-6:
        return samples
    scale = target_peak / peak
    return [x * scale for x in samples]


def apply_fade(samples, fade_in_s=0.004, fade_out_s=0.015, rate=T1_RATE):
    n = len(samples)
    fi = min(n // 2, int(fade_in_s * rate))
    fo = min(n // 2, int(fade_out_s * rate))
    for i in range(fi):
        samples[i] *= i / max(1, fi)
    for i in range(fo):
        samples[n - 1 - i] *= i / max(1, fo)
    return samples


def add_room_tail(samples, rate=T1_RATE, wet=0.34, delays_ms=(19, 31, 47, 73, 109), decay=0.48):
    """Lightweight multi-tap early reflections + Schroeder-like comb tail for spatial comparison."""
    n = len(samples)
    out = list(samples)
    for tap_idx, d_ms in enumerate(delays_ms):
        d = max(1, int(d_ms * 0.001 * rate))
        g = wet * (decay ** (tap_idx * 0.55)) * (1.0 if tap_idx % 2 == 0 else -0.88)
        lp = 0.0
        for i in range(d, n):
            lp += 0.28 * (samples[i - d] - lp)
            out[i] += g * lp
    return [math.tanh(x * 1.05) for x in out]


def make_seamless_loop(samples, overlap_s=0.35, rate=T1_RATE):
    """Equal-power crossfade overlap at the end into the start for click-free seamless looping."""
    ov = min(len(samples) // 4, int(overlap_s * rate))
    if ov < 32:
        return samples
    core_len = len(samples) - ov
    out = list(samples[:core_len])
    for i in range(ov):
        u = i / ov
        w_in = math.sin(u * math.pi * 0.5)
        w_out = math.cos(u * math.pi * 0.5)
        out[i] = out[i] * w_in + samples[core_len + i] * w_out
    return out


def render_t1(seconds, fn, drive=1.0, seed=1, peak=0.88, fade_in=0.004, fade_out=0.015, loop=False, room_wet=0.0):
    rng = random.Random(seed)
    n = int(seconds * T1_RATE)
    lp1 = 0.0
    lp2 = 0.0
    bp_prev = 0.0
    out = [0.0] * n
    for i in range(n):
        t = i / T1_RATE
        white = rng.uniform(-1.0, 1.0)
        lp1 += 0.14 * (white - lp1)
        lp2 += 0.035 * (white - lp2)
        bp = lp1 - lp2
        hp = white - lp1
        raw = fn(t, white, lp1, lp2, bp, hp, bp_prev)
        bp_prev = bp
        out[i] = math.tanh(drive * raw)
    if room_wet > 0.0:
        out = add_room_tail(out, T1_RATE, wet=room_wet)
    if loop:
        out = make_seamless_loop(out, overlap_s=0.40, rate=T1_RATE)
    else:
        out = apply_fade(out, fade_in_s=fade_in, fade_out_s=fade_out, rate=T1_RATE)
    return normalize(out, peak)


def variant_params(v):
    """Returns subtle (pitch_mult, level_mult, seed_offset) per variant index 0..2."""
    pitches = (0.96, 1.00, 1.05)
    levels = (0.85, 0.90, 0.87)
    return pitches[v % 3], levels[v % 3], (v + 1) * 137


# ---------------------------------------------------------------------------
# Sound definitions for T1
# ---------------------------------------------------------------------------

def build_t1_catalog():
    entries = []

    def add_variants(stem, count, builder, base_seed):
        for v in range(count):
            pm, lv, so = variant_params(v)
            samples = builder(pm, lv, base_seed + so)
            name = f"{stem}_{v + 1:02d}" if count > 1 else stem
            entries.append((name, samples))

    # 1. Spatial comparison versions of existing weapons (originals untouched!)
    add_variants(
        "rifle_room", 3,
        lambda pm, lv, sd: render_t1(
            0.78,
            lambda t, w, l1, l2, bp, hp, _: (
                1.45 * w * env(t, 0.012)
                + 1.30 * math.sin(2 * math.pi * (62 * pm * t + 1.6 * (1 - math.exp(-t * 45)))) * env(t, 0.055)
                + 1.60 * l1 * env(t, 0.14)
                + 0.45 * bp * env(t, 0.24, 0.02)
            ),
            drive=2.3, seed=sd, peak=lv, room_wet=0.42
        ),
        101
    )
    add_variants(
        "pistol_room", 3,
        lambda pm, lv, sd: render_t1(
            0.62,
            lambda t, w, l1, l2, bp, hp, _: (
                1.40 * w * env(t, 0.009)
                + 1.25 * math.sin(2 * math.pi * (88 * pm * t + 1.5 * (1 - math.exp(-t * 50)))) * env(t, 0.048)
                + 1.45 * l1 * env(t, 0.10)
                + 0.35 * bp * env(t, 0.18, 0.018)
            ),
            drive=2.0, seed=sd, peak=lv, room_wet=0.38
        ),
        131
    )

    # 2. Enemies — distinct identity + unmistakable attack telegraphs from behind
    # Runner: dry chittering idle, sharp hiss/snap windup, quick bite
    add_variants(
        "enemy_runner_idle", 3,
        lambda pm, lv, sd: render_t1(
            0.42,
            lambda t, w, l1, l2, bp, hp, _: (
                (0.75 * hp + 0.55 * math.sin(2 * math.pi * 680 * pm * t))
                * (ad(t, 0.005, 0.035, 0.02) + 0.8 * ad(t, 0.005, 0.03, 0.13) + 0.65 * ad(t, 0.006, 0.04, 0.25))
            ),
            drive=1.4, seed=sd, peak=lv * 0.78
        ),
        201
    )
    add_variants(
        "enemy_runner_windup", 3,
        lambda pm, lv, sd: render_t1(
            0.38,
            lambda t, w, l1, l2, bp, hp, _: (
                (1.1 * bp + 0.75 * math.sin(2 * math.pi * (380 + 520 * t) * pm * t)) * ad(t, 0.04, 0.14)
                + 0.9 * hp * ad(t, 0.004, 0.025, 0.20)
            ),
            drive=1.7, seed=sd, peak=lv
        ),
        211
    )
    add_variants(
        "enemy_runner_attack", 3,
        lambda pm, lv, sd: render_t1(
            0.24,
            lambda t, w, l1, l2, bp, hp, _: (
                1.8 * l1 * env(t, 0.055) + 0.95 * hp * env(t, 0.015)
                + 0.65 * math.sin(2 * math.pi * (145 - 80 * t) * pm * t) * env(t, 0.065)
            ),
            drive=1.8, seed=sd, peak=lv
        ),
        221
    )

    # Elder Runner (Alter Läufer): deep throat growl & heavy slam telegraph
    add_variants(
        "enemy_old_idle", 3,
        lambda pm, lv, sd: render_t1(
            0.65,
            lambda t, w, l1, l2, bp, hp, _: (
                (0.95 * math.sin(2 * math.pi * 68 * pm * t + 1.8 * math.sin(2 * math.pi * 19 * t))
                 + 0.85 * l2) * ad(t, 0.08, 0.30)
            ),
            drive=1.9, seed=sd, peak=lv * 0.85
        ),
        231
    )
    add_variants(
        "enemy_old_windup", 3,
        lambda pm, lv, sd: render_t1(
            0.58,
            lambda t, w, l1, l2, bp, hp, _: (
                (1.25 * math.sin(2 * math.pi * (82 + 45 * t) * pm * t + 2.2 * math.sin(2 * math.pi * 24 * t))
                 + 1.1 * l1 * (0.5 + 0.5 * math.sin(2 * math.pi * 16 * t))) * ad(t, 0.09, 0.24)
            ),
            drive=2.1, seed=sd, peak=lv
        ),
        241
    )
    add_variants(
        "enemy_old_attack", 3,
        lambda pm, lv, sd: render_t1(
            0.36,
            lambda t, w, l1, l2, bp, hp, _: (
                2.0 * l2 * env(t, 0.11) + 1.1 * math.sin(2 * math.pi * (95 - 55 * t) * pm * t) * env(t, 0.09)
                + 0.8 * w * env(t, 0.018)
            ),
            drive=2.2, seed=sd, peak=lv
        ),
        251
    )

    # Spitter (Spucker): wet gurgle windup (unmistakable from behind!) + acid spit
    add_variants(
        "enemy_spitter_idle", 3,
        lambda pm, lv, sd: render_t1(
            0.46,
            lambda t, w, l1, l2, bp, hp, _: (
                (0.7 * math.sin(2 * math.pi * (240 + 130 * math.sin(2 * math.pi * 11 * t)) * pm * t)
                 + 0.8 * bp) * (ad(t, 0.02, 0.09, 0.02) + 0.8 * ad(t, 0.02, 0.10, 0.20))
            ),
            drive=1.3, seed=sd, peak=lv * 0.80
        ),
        261
    )
    add_variants(
        "enemy_spitter_windup", 3,
        lambda pm, lv, sd: render_t1(
            0.54,
            lambda t, w, l1, l2, bp, hp, _: (
                # Wet rising gurgle: FM bubble pulses accelerating in frequency
                (1.15 * math.sin(2 * math.pi * (210 + 480 * t + 95 * math.sin(2 * math.pi * (14 + 18 * t) * t)) * pm * t)
                 + 0.95 * bp * (0.55 + 0.45 * math.sin(2 * math.pi * 22 * t)))
                * ad(t, 0.06, 0.22)
            ),
            drive=1.6, seed=sd, peak=lv
        ),
        271
    )
    add_variants(
        "enemy_spitter_spit", 3,
        lambda pm, lv, sd: render_t1(
            0.34,
            lambda t, w, l1, l2, bp, hp, _: (
                1.4 * hp * env(t, 0.075)
                + 0.9 * bp * env(t, 0.12)
                + 0.7 * math.sin(2 * math.pi * (620 - 380 * t) * pm * t) * env(t, 0.06)
            ),
            drive=1.5, seed=sd, peak=lv
        ),
        281
    )
    # The Choirboy (N39 elite spitter): unmistakable eerie high-pitched vocal tone before every attack
    add_variants(
        "enemy_choirboy_telegraph", 3,
        lambda pm, lv, sd: render_t1(
            0.58,
            lambda t, w, l1, l2, bp, hp, _: (
                (1.10 * math.sin(2 * math.pi * (1568.0 + 192.0 * t + 18.0 * math.sin(2 * math.pi * 6.5 * t)) * pm * t)
                 + 0.45 * math.sin(2 * math.pi * (3136.0 + 384.0 * t + 36.0 * math.sin(2 * math.pi * 6.5 * t)) * pm * t)
                 + 0.22 * math.sin(2 * math.pi * (4704.0 + 576.0 * t) * pm * t)
                 + 0.20 * hp * (0.65 + 0.35 * math.sin(2 * math.pi * 14.0 * t)))
                * ad(t, 0.045, 0.36)
            ),
            drive=1.2, seed=sd, peak=lv * 0.92, room_wet=0.22
        ),
        286
    )

    # Shooter (Schütze): metallic bolt-rack chambering telegraph (unmistakable from behind!) + sharp whip shot
    add_variants(
        "enemy_shooter_idle", 3,
        lambda pm, lv, sd: render_t1(
            0.32,
            lambda t, w, l1, l2, bp, hp, _: (
                (0.75 * math.sin(2 * math.pi * 1650 * pm * t) + 0.65 * hp)
                * (env(t, 0.015, 0.02) + 0.7 * env(t, 0.018, 0.14))
            ),
            drive=1.2, seed=sd, peak=lv * 0.72
        ),
        291
    )
    add_variants(
        "enemy_shooter_windup", 3,
        lambda pm, lv, sd: render_t1(
            0.46,
            lambda t, w, l1, l2, bp, hp, _: (
                # Crisp two-stroke metallic bolt rack: clack-slide-CLACK!
                (0.95 * hp + 0.85 * math.sin(2 * math.pi * 1950 * pm * t) + 0.55 * math.sin(2 * math.pi * 3120 * pm * t)) * env(t, 0.016, 0.01)
                + (0.75 * bp + 0.45 * math.sin(2 * math.pi * 880 * pm * t)) * ad(t, 0.015, 0.08, 0.06)
                + (1.25 * hp + 1.05 * math.sin(2 * math.pi * 2420 * pm * t) + 0.65 * math.sin(2 * math.pi * 4100 * pm * t)) * env(t, 0.022, 0.22)
            ),
            drive=1.6, seed=sd, peak=lv
        ),
        301
    )
    add_variants(
        "enemy_shooter_fire", 3,
        lambda pm, lv, sd: render_t1(
            0.44,
            lambda t, w, l1, l2, bp, hp, _: (
                1.65 * w * env(t, 0.008)
                + 1.15 * math.sin(2 * math.pi * (140 - 95 * t) * pm * t) * env(t, 0.045)
                + 1.2 * bp * env(t, 0.09)
            ),
            drive=2.2, seed=sd, peak=lv, room_wet=0.25
        ),
        311
    )

    # Shepherd (Hirte): warm resonant humming while reviving + rewarding crystalline capsule shatter!
    add_variants(
        "enemy_shepherd_idle", 3,
        lambda pm, lv, sd: render_t1(
            0.62,
            lambda t, w, l1, l2, bp, hp, _: (
                (0.85 * math.sin(2 * math.pi * 112 * pm * t)
                 + 0.45 * math.sin(2 * math.pi * 224 * pm * t)
                 + 0.35 * l2) * (0.65 + 0.35 * math.sin(2 * math.pi * 6.5 * t)) * ad(t, 0.08, 0.30)
            ),
            drive=1.3, seed=sd, peak=lv * 0.80
        ),
        321
    )
    add_variants(
        "enemy_shepherd_revive", 3,
        lambda pm, lv, sd: render_t1(
            0.85,
            lambda t, w, l1, l2, bp, hp, _: (
                # Distinct pulsing harmonic hum rising slightly during revive channel
                (0.95 * math.sin(2 * math.pi * (148 + 38 * t) * pm * t)
                 + 0.60 * math.sin(2 * math.pi * (296 + 76 * t) * pm * t)
                 + 0.35 * math.sin(2 * math.pi * (444 + 114 * t) * pm * t)
                 + 0.25 * bp)
                * (0.65 + 0.35 * math.sin(2 * math.pi * 9.5 * t))
                * ad(t, 0.12, 0.42)
            ),
            drive=1.35, seed=sd, peak=lv
        ),
        331
    )
    add_variants(
        "enemy_shepherd_capsule_break", 3,
        lambda pm, lv, sd: render_t1(
            0.64,
            lambda t, w, l1, l2, bp, hp, _: (
                # Rewarding capsule shatter: deep relief pop + crisp glass/amber shards + bright harmonic chime!
                1.45 * math.sin(2 * math.pi * (135 - 90 * t) * pm * t) * env(t, 0.075)
                + 1.35 * hp * env(t, 0.025)
                + 0.90 * hp * env(t, 0.020, 0.045)
                + 0.65 * hp * env(t, 0.018, 0.095)
                + 0.70 * math.sin(2 * math.pi * 1760 * pm * t) * env(t, 0.14, 0.01)
                + 0.55 * math.sin(2 * math.pi * 2640 * pm * t) * env(t, 0.16, 0.03)
                + 0.40 * math.sin(2 * math.pi * 3520 * pm * t) * env(t, 0.18, 0.06)
            ),
            drive=1.55, seed=sd, peak=lv, room_wet=0.22
        ),
        341
    )
    add_variants(
        "enemy_death", 3,
        lambda pm, lv, sd: render_t1(
            0.46,
            lambda t, w, l1, l2, bp, hp, _: (
                1.35 * math.sin(2 * math.pi * (128 - 115 * t) * pm * t) * env(t, 0.11)
                + 1.65 * l1 * env(t, 0.09)
                + 0.55 * hp * env(t, 0.022, 0.03)
            ),
            drive=1.8, seed=sd, peak=lv
        ),
        351
    )

    # 3. Combat feedback: armor, flesh, weakspot, kill, player hurt, low health, empty, 3-step reload
    add_variants(
        "hit_armor", 3,
        lambda pm, lv, sd: render_t1(
            0.14,
            lambda t, w, l1, l2, bp, hp, _: (
                1.1 * math.sin(2 * math.pi * 1240 * pm * t) * env(t, 0.028)
                + 0.75 * math.sin(2 * math.pi * 2180 * pm * t) * env(t, 0.018)
                + 0.9 * hp * env(t, 0.008)
            ),
            drive=1.5, seed=sd, peak=lv
        ),
        401
    )
    add_variants(
        "hit_flesh", 3,
        lambda t_pm, lv, sd: render_t1(
            0.12,
            lambda t, w, l1, l2, bp, hp, _: (
                1.5 * l1 * env(t, 0.026) + 0.85 * bp * env(t, 0.014)
                + 0.45 * math.sin(2 * math.pi * 210 * t_pm * t) * env(t, 0.024)
            ),
            drive=1.5, seed=sd, peak=lv
        ),
        411
    )
    add_variants(
        "hit_weakspot", 3,
        lambda pm, lv, sd: render_t1(
            0.20,
            lambda t, w, l1, l2, bp, hp, _: (
                1.05 * math.sin(2 * math.pi * 2480 * pm * t) * env(t, 0.055)
                + 0.65 * math.sin(2 * math.pi * 3720 * pm * t) * env(t, 0.040, 0.012)
                + 0.85 * hp * env(t, 0.009)
            ),
            drive=1.4, seed=sd, peak=lv
        ),
        421
    )
    add_variants(
        "hit_kill", 3,
        lambda pm, lv, sd: render_t1(
            0.34,
            lambda t, w, l1, l2, bp, hp, _: (
                1.35 * math.sin(2 * math.pi * (165 - 140 * t) * pm * t) * env(t, 0.09)
                + 1.65 * l1 * env(t, 0.075)
                + 0.65 * math.sin(2 * math.pi * 1320 * pm * t) * env(t, 0.06, 0.015)
            ),
            drive=1.8, seed=sd, peak=lv
        ),
        431
    )
    add_variants(
        "player_hurt", 3,
        lambda pm, lv, sd: render_t1(
            0.26,
            lambda t, w, l1, l2, bp, hp, _: (
                1.5 * math.sin(2 * math.pi * (86 - 35 * t) * pm * t) * env(t, 0.095)
                + 1.3 * l2 * env(t, 0.07)
                + 0.5 * bp * env(t, 0.018)
            ),
            drive=1.7, seed=sd, peak=lv
        ),
        441
    )
    add_variants(
        "low_health_pulse", 2,
        lambda pm, lv, sd: render_t1(
            0.48,
            lambda t, w, l1, l2, bp, hp, _: (
                # Calm muffled double heartbeat: lub-dub
                1.3 * math.sin(2 * math.pi * 54 * pm * t) * ad(t, 0.012, 0.075, 0.01)
                + 0.95 * math.sin(2 * math.pi * 48 * pm * t) * ad(t, 0.012, 0.065, 0.16)
                + 0.4 * l2 * ad(t, 0.01, 0.05, 0.01)
            ),
            drive=1.2, seed=sd, peak=lv * 0.72
        ),
        451
    )
    add_variants(
        "weapon_empty", 3,
        lambda pm, lv, sd: render_t1(
            0.08,
            lambda t, w, l1, l2, bp, hp, _: (
                (0.85 * hp + 0.95 * math.sin(2 * math.pi * 2350 * pm * t)) * env(t, 0.008)
            ),
            drive=1.1, seed=sd, peak=lv * 0.85
        ),
        461
    )
    # 3-step reload: mag out -> mag in -> bolt pull/release
    add_variants(
        "reload_out", 3,
        lambda pm, lv, sd: render_t1(
            0.18,
            lambda t, w, l1, l2, bp, hp, _: (
                (0.75 * hp + 0.8 * math.sin(2 * math.pi * 920 * pm * t)) * env(t, 0.010, 0.005)
                + (0.85 * bp + 0.5 * math.sin(2 * math.pi * 540 * pm * t)) * ad(t, 0.01, 0.045, 0.045)
            ),
            drive=1.2, seed=sd, peak=lv * 0.85
        ),
        471
    )
    add_variants(
        "reload_in", 3,
        lambda pm, lv, sd: render_t1(
            0.22,
            lambda t, w, l1, l2, bp, hp, _: (
                (0.75 * bp + 0.55 * math.sin(2 * math.pi * 680 * pm * t)) * env(t, 0.02, 0.01)
                + (1.05 * hp + 0.95 * math.sin(2 * math.pi * 1540 * pm * t)) * env(t, 0.014, 0.085)
                + 0.7 * l1 * env(t, 0.025, 0.085)
            ),
            drive=1.35, seed=sd, peak=lv * 0.90
        ),
        481
    )
    add_variants(
        "reload_bolt", 3,
        lambda pm, lv, sd: render_t1(
            0.28,
            lambda t, w, l1, l2, bp, hp, _: (
                (0.85 * hp + 0.75 * math.sin(2 * math.pi * 1850 * pm * t)) * env(t, 0.014, 0.01)
                + 0.65 * bp * ad(t, 0.015, 0.05, 0.04)
                + (1.15 * hp + 1.0 * math.sin(2 * math.pi * 2280 * pm * t)) * env(t, 0.018, 0.14)
            ),
            drive=1.45, seed=sd, peak=lv * 0.92
        ),
        491
    )

    # 4. World — 5 seamless area ambience loops (4.0s core, 0.4s equal-power crossfade)
    entries.append((
        "amb_swamp",
        render_t1(
            4.4,
            lambda t, w, l1, l2, bp, hp, _: (
                # Soft reed wind + low water murmur + subtle distant insect hum
                0.70 * l2 * (0.65 + 0.35 * math.sin(2 * math.pi * 0.25 * t))
                + 0.40 * bp * (0.55 + 0.45 * math.sin(2 * math.pi * 0.50 * t + 1.2))
                + 0.12 * math.sin(2 * math.pi * 190 * t) * (0.5 + 0.5 * math.sin(2 * math.pi * 1.5 * t))
            ),
            drive=1.0, seed=501, peak=0.42, loop=True
        )
    ))
    entries.append((
        "amb_courtyard",
        render_t1(
            4.4,
            lambda t, w, l1, l2, bp, hp, _: (
                # Open outpost wind along stone walls + gentle dry air bed
                0.85 * l2 * (0.70 + 0.30 * math.sin(2 * math.pi * 0.25 * t))
                + 0.30 * bp * (0.60 + 0.40 * math.sin(2 * math.pi * 0.75 * t + 0.6))
                + 0.08 * math.sin(2 * math.pi * 92 * t)
            ),
            drive=1.0, seed=502, peak=0.38, loop=True
        )
    ))
    entries.append((
        "amb_hall",
        render_t1(
            4.4,
            lambda t, w, l1, l2, bp, hp, _: (
                # Enclosed hall room tone + faint generator/pipe drone
                0.65 * l2
                + 0.32 * math.sin(2 * math.pi * 60 * t)
                + 0.16 * math.sin(2 * math.pi * 120 * t)
                + 0.14 * bp * (0.6 + 0.4 * math.sin(2 * math.pi * 0.5 * t))
            ),
            drive=1.0, seed=503, peak=0.36, loop=True
        )
    ))
    entries.append((
        "amb_lower",
        render_t1(
            4.4,
            lambda t, w, l1, l2, bp, hp, _: (
                # Heavier underground concrete drone + occasional soft water drip
                0.75 * l2
                + 0.38 * math.sin(2 * math.pi * 46 * t)
                + 0.18 * math.sin(2 * math.pi * 92 * t)
                + 0.45 * math.sin(2 * math.pi * (980 + 420 * (t % 2.0)) * t) * env(t % 2.0, 0.018, 0.85)
            ),
            drive=1.0, seed=504, peak=0.38, loop=True
        )
    ))
    entries.append((
        "amb_nest",
        render_t1(
            4.4,
            lambda t, w, l1, l2, bp, hp, _: (
                # Warm organic pulsing + distant chitin rustle
                0.70 * l2 * (0.6 + 0.4 * math.sin(2 * math.pi * 0.5 * t))
                + 0.36 * math.sin(2 * math.pi * 52 * t) * (0.65 + 0.35 * math.sin(2 * math.pi * 0.75 * t))
                + 0.22 * bp * (0.45 + 0.55 * math.sin(2 * math.pi * 1.25 * t + 0.9))
                + 0.14 * hp * env(t % 1.0, 0.025, 0.65)
            ),
            drive=1.05, seed=505, peak=0.40, loop=True
        )
    ))

    # 5. World objects & events: doors, elevator, bulldozer, clock+bell, speakers, candles, kitchen
    add_variants(
        "world_door_open", 2,
        lambda pm, lv, sd: render_t1(
            0.78,
            lambda t, w, l1, l2, bp, hp, _: (
                (1.1 * hp + 0.8 * math.sin(2 * math.pi * 420 * pm * t)) * env(t, 0.025, 0.01)
                + (0.95 * l1 + 0.65 * bp + 0.35 * math.sin(2 * math.pi * (115 + 40 * t) * pm * t)) * ad(t, 0.08, 0.38, 0.05)
            ),
            drive=1.5, seed=sd, peak=lv, room_wet=0.25
        ),
        601
    )
    add_variants(
        "world_door_close", 2,
        lambda pm, lv, sd: render_t1(
            0.62,
            lambda t, w, l1, l2, bp, hp, _: (
                (0.85 * l1 + 0.55 * bp) * ad(t, 0.04, 0.22, 0.01)
                + (1.5 * l2 + 1.1 * math.sin(2 * math.pi * 78 * pm * t) + 0.8 * hp) * env(t, 0.075, 0.30)
            ),
            drive=1.7, seed=sd, peak=lv, room_wet=0.28
        ),
        611
    )
    entries.append((
        "world_elevator_move",
        render_t1(
            2.4,
            lambda t, w, l1, l2, bp, hp, _: (
                0.70 * l2 + 0.55 * math.sin(2 * math.pi * 84 * t) + 0.30 * math.sin(2 * math.pi * 168 * t)
                + 0.35 * bp * (0.7 + 0.3 * math.sin(2 * math.pi * 7.5 * t))
            ),
            drive=1.25, seed=621, peak=0.72, loop=True
        )
    ))
    add_variants(
        "world_elevator_stop", 2,
        lambda pm, lv, sd: render_t1(
            0.55,
            lambda t, w, l1, l2, bp, hp, _: (
                1.3 * l2 * env(t, 0.09, 0.01)
                + 0.9 * hp * env(t, 0.018, 0.02)
                + 0.65 * math.sin(2 * math.pi * 660 * pm * t) * env(t, 0.22, 0.08)
            ),
            drive=1.4, seed=sd, peak=lv, room_wet=0.25
        ),
        631
    )
    add_variants(
        "world_bulldozer", 2,
        lambda pm, lv, sd: render_t1(
            1.45,
            lambda t, w, l1, l2, bp, hp, _: (
                # Heavy diesel chug + metal track clatter + gravel scrape
                (1.15 * math.sin(2 * math.pi * 44 * pm * t + 1.5 * math.sin(2 * math.pi * 14 * t))
                 + 1.05 * l2 * (0.65 + 0.35 * math.sin(2 * math.pi * 14 * t))
                 + 0.70 * bp * (0.55 + 0.45 * math.sin(2 * math.pi * 9 * t)))
                * ad(t, 0.14, 0.85)
            ),
            drive=2.0, seed=sd, peak=lv
        ),
        641
    )
    add_variants(
        "world_clock_tick", 2,
        lambda pm, lv, sd: render_t1(
            0.16,
            lambda t, w, l1, l2, bp, hp, _: (
                (0.9 * hp + 0.95 * math.sin(2 * math.pi * 1180 * pm * t) + 0.55 * math.sin(2 * math.pi * 2360 * pm * t))
                * env(t, 0.016)
            ),
            drive=1.2, seed=sd, peak=lv * 0.82
        ),
        651
    )
    add_variants(
        "world_clock_bell", 2,
        lambda pm, lv, sd: render_t1(
            2.40,
            lambda t, w, l1, l2, bp, hp, _: (
                # Rich bronze church/clocktower bell with inharmonic partials
                (0.95 * math.sin(2 * math.pi * 165 * pm * t) * env(t, 1.35)
                 + 0.75 * math.sin(2 * math.pi * 330 * pm * t) * env(t, 0.95)
                 + 0.55 * math.sin(2 * math.pi * 396 * pm * t) * env(t, 0.72)
                 + 0.40 * math.sin(2 * math.pi * 660 * pm * t) * env(t, 0.48)
                 + 0.28 * math.sin(2 * math.pi * 912 * pm * t) * env(t, 0.26)
                 + 0.65 * hp * env(t, 0.012))
            ),
            drive=1.35, seed=sd, peak=lv, room_wet=0.35
        ),
        661
    )
    add_variants(
        "world_speaker_hum", 2,
        lambda pm, lv, sd: render_t1(
            0.65,
            lambda t, w, l1, l2, bp, hp, _: (
                (1.1 * hp + 0.7 * math.sin(2 * math.pi * 1800 * pm * t)) * env(t, 0.012, 0.01)
                + (0.55 * bp + 0.35 * math.sin(2 * math.pi * 100 * t) + 0.22 * math.sin(2 * math.pi * 200 * t)) * ad(t, 0.04, 0.35, 0.03)
            ),
            drive=1.3, seed=sd, peak=lv * 0.80
        ),
        671
    )
    entries.append((
        "world_candles_loop",
        render_t1(
            2.6,
            lambda t, w, l1, l2, bp, hp, _: (
                0.35 * l2 + 0.25 * bp
                + 0.85 * hp * (env(t % 0.47, 0.004, 0.12) + 0.7 * env(t % 0.73, 0.003, 0.38))
            ),
            drive=1.1, seed=681, peak=0.45, loop=True
        )
    ))
    entries.append((
        "world_kitchen_loop",
        render_t1(
            3.0,
            lambda t, w, l1, l2, bp, hp, _: (
                # Gentle pot simmer + soft clink
                0.55 * l1 + 0.42 * bp * (0.65 + 0.35 * math.sin(2 * math.pi * 4.5 * t))
                + 0.35 * math.sin(2 * math.pi * (310 + 90 * math.sin(2 * math.pi * 9 * t)) * t) * env(t % 0.55, 0.03, 0.20)
                + 0.28 * math.sin(2 * math.pi * 2140 * t) * env(t % 1.4, 0.045, 0.90)
            ),
            drive=1.05, seed=691, peak=0.48, loop=True
        )
    ))

    # 6. UI sounds — quiet, tactile, never fatiguing
    add_variants(
        "ui_hover", 2,
        lambda pm, lv, sd: render_t1(
            0.045,
            lambda t, w, l1, l2, bp, hp, _: (
                (0.65 * math.sin(2 * math.pi * 840 * pm * t) + 0.35 * hp) * env(t, 0.009)
            ),
            drive=1.0, seed=701, peak=lv * 0.42
        ),
        701
    )
    add_variants(
        "ui_click", 2,
        lambda pm, lv, sd: render_t1(
            0.075,
            lambda t, w, l1, l2, bp, hp, _: (
                (0.85 * math.sin(2 * math.pi * 620 * pm * t) + 0.45 * math.sin(2 * math.pi * 1240 * pm * t) + 0.35 * hp)
                * env(t, 0.014)
            ),
            drive=1.0, seed=711, peak=lv * 0.58
        ),
        711
    )
    add_variants(
        "ui_back", 2,
        lambda pm, lv, sd: render_t1(
            0.09,
            lambda t, w, l1, l2, bp, hp, _: (
                (0.85 * math.sin(2 * math.pi * (460 - 140 * t) * pm * t) + 0.25 * l1) * env(t, 0.020)
            ),
            drive=1.0, seed=721, peak=lv * 0.55
        ),
        721
    )
    add_variants(
        "ui_bag_move", 2,
        lambda pm, lv, sd: render_t1(
            0.12,
            lambda t, w, l1, l2, bp, hp, _: (
                (0.95 * bp + 0.45 * l1) * ad(t, 0.012, 0.045)
            ),
            drive=1.1, seed=731, peak=lv * 0.55
        ),
        731
    )
    add_variants(
        "ui_bag_equip", 2,
        lambda pm, lv, sd: render_t1(
            0.16,
            lambda t, w, l1, l2, bp, hp, _: (
                (0.75 * bp + 0.55 * math.sin(2 * math.pi * 480 * pm * t)) * env(t, 0.022)
                + (0.85 * math.sin(2 * math.pi * 1160 * pm * t) + 0.45 * hp) * env(t, 0.018, 0.055)
            ),
            drive=1.15, seed=741, peak=lv * 0.65
        ),
        741
    )
    entries.append((
        "ui_bag_reject",
        render_t1(
            0.18,
            lambda t, w, l1, l2, bp, hp, _: (
                0.85 * math.sin(2 * math.pi * 240 * t) * env(t, 0.026, 0.005)
                + 0.80 * math.sin(2 * math.pi * 195 * t) * env(t, 0.032, 0.075)
            ),
            drive=1.1, seed=751, peak=0.58
        )
    ))
    entries.append((
        "ui_quest_update",
        render_t1(
            0.42,
            lambda t, w, l1, l2, bp, hp, _: (
                0.75 * math.sin(2 * math.pi * 523.25 * t) * ad(t, 0.008, 0.14, 0.005)
                + 0.80 * math.sin(2 * math.pi * 659.25 * t) * ad(t, 0.008, 0.20, 0.11)
                + 0.30 * math.sin(2 * math.pi * 1318.5 * t) * ad(t, 0.010, 0.16, 0.11)
            ),
            drive=1.0, seed=761, peak=0.62
        )
    ))
    add_variants(
        "ui_loot_pickup", 2,
        lambda pm, lv, sd: render_t1(
            0.28,
            lambda t, w, l1, l2, bp, hp, _: (
                0.70 * math.sin(2 * math.pi * 698.46 * pm * t) * ad(t, 0.005, 0.08, 0.005)
                + 0.85 * math.sin(2 * math.pi * 1046.5 * pm * t) * ad(t, 0.006, 0.13, 0.065)
                + 0.30 * hp * env(t, 0.008, 0.005)
            ),
            drive=1.05, seed=sd, peak=lv * 0.65
        ),
        771
    )

    return entries


def main():
    parser = argparse.ArgumentParser(description="Synthesize procedural game audio WAVs.")
    parser.add_argument(
        "--regenerate-legacy",
        action="store_true",
        help="Also regenerate legacy Content/Sounds/*.wav (disabled by default to keep approved weapon feel intact)."
    )
    args = parser.parse_args()

    OUT.mkdir(parents=True, exist_ok=True)
    if args.regenerate_legacy:
        for index, (name, (seconds, voice, drive)) in enumerate(LEGACY_SOUNDS.items()):
            samples = render_legacy(seconds, voice, drive, seed=index + 1)
            write_wav(OUT / f"{name}.wav", samples, LEGACY_RATE)

    T1_OUT.mkdir(parents=True, exist_ok=True)
    catalog = build_t1_catalog()
    for name, samples in catalog:
        write_wav(T1_OUT / f"{name}.wav", samples, T1_RATE)

    total_bytes = sum(p.stat().st_size for p in OUT.rglob("*.wav"))
    t1_bytes = sum(p.stat().st_size for p in T1_OUT.glob("*.wav"))
    print(f"Generated {len(catalog)} T1 WAVs ({t1_bytes / (1024 * 1024):.2f} MiB). Total Content/Sounds: {total_bytes / (1024 * 1024):.2f} MiB.")
    if total_bytes > 12 * 1024 * 1024:
        raise SystemExit(f"ERROR: Total sound size {total_bytes} exceeds 12 MB budget!")


if __name__ == "__main__":
    main()
