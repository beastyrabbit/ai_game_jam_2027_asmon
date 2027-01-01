"""Motion of the six-legged beetle family, written as curves instead of hand-set keys.

A clip is a function frame -> channels. solve() turns channels into one rigid
transform per bone (rest pose to pose). Legs use two-bone IK, so feet stay
planted; ground speed follows from stride length and is stored with the clip.

Pitch is positive nose down. Units: centimetres, degrees, 30 frames per second.
"""
import numpy as np

FPS = 30
FEET = [f"{n}_{s}" for n in ("front", "mid", "rear") for s in "lr"]


def rot(axis, deg):
    a = np.asarray(axis, float)
    a = a / np.linalg.norm(a)
    t = np.radians(deg)
    K = np.array([[0, -a[2], a[1]], [a[2], 0, -a[0]], [-a[1], a[0], 0]])
    M = np.eye(4)
    M[:3, :3] = np.eye(3) + np.sin(t) * K + (1 - np.cos(t)) * K @ K
    return M


def trans(v):
    M = np.eye(4)
    M[:3, 3] = v
    return M


def about(p, R):
    return trans(p) @ R @ trans(-np.asarray(p))


def ypr(yaw=0, pitch=0, roll=0):
    return rot((0, 0, 1), yaw) @ rot((0, 1, 0), pitch) @ rot((1, 0, 0), roll)


def curve(f, keys):
    """Eased interpolation through (frame, value) keys with flat holds at both ends."""
    fr = np.array([k[0] for k in keys], float)
    v = np.array([k[1] for k in keys], float)
    if f <= fr[0]:
        return v[0]
    if f >= fr[-1]:
        return v[-1]
    i = int(np.searchsorted(fr, f, "right") - 1)
    t = (f - fr[i]) / (fr[i + 1] - fr[i])

    def slope(k):
        if k == 0 or k == len(v) - 1:
            return 0.0
        a, b = (v[k] - v[k - 1]) / (fr[k] - fr[k - 1]), (v[k + 1] - v[k]) / (fr[k + 1] - fr[k])
        return 0.0 if a * b <= 0 else 2 * a * b / (a + b)

    h = fr[i + 1] - fr[i]
    return ((2 * t ** 3 - 3 * t ** 2 + 1) * v[i] + (t ** 3 - 2 * t ** 2 + t) * h * slope(i)
            + (-2 * t ** 3 + 3 * t ** 2) * v[i + 1] + (t ** 3 - t ** 2) * h * slope(i + 1))


def solve(skel, ch):
    """channels -> {bone: 4x4 rest-to-pose transform}"""
    g = lambda k: ch.get(k, 0.0)
    H = {k: v[0] for k, v in skel.items()}
    D = {"root": np.eye(4)}
    c = np.array([-8.0, 0, 56.0])
    D["body"] = trans((g("x"), g("y"), g("z"))) @ about(c, ypr(g("yaw"), g("pitch"), g("roll")))
    D["chest"] = D["body"] @ about(H["chest"], ypr(g("chest_yaw"), g("chest_pitch"), g("chest_roll")))
    D["tail"] = D["body"] @ about(H["tail"], ypr(g("tail_yaw"), g("tail_pitch"), 0))
    hp = g("head_pitch")
    for _ in range(6):  # lift the snout when tusks or jaw would dig into the ground
        D["head"] = D["chest"] @ about(H["head"], ypr(g("head_yaw"), hp, g("head_roll")))
        D["jaw"] = D["head"] @ about(H["jaw"], ypr(0, g("jaw"), 0))
        low = min([(D["head"] @ [*skel[f"tusk_{s_}"][1], 1])[2] - 8 for s_ in "lr"] + [(D["jaw"] @ [*skel["jaw"][1], 1])[2] - 8])
        if low > 1.5:
            break
        hp -= np.degrees((1.7 - low) / 72.0)
    s = 1 + g("organ")
    D["organ"] = D["body"] @ about((-9, 0, 88), np.diag([s, s, s, 1.0]))
    for side, m in (("l", 1), ("r", -1)):
        D[f"vane_{side}"] = D["body"] @ about(H[f"vane_{side}"], ypr(-m * (g("vane_open") + g(f"vane_open_{side}")),
                                                                    -(g("vane_drop") + g(f"vane_drop_{side}")), m * g("vane_roll")))
        D[f"tusk_{side}"] = D["head"] @ about(H[f"tusk_{side}"], ypr(m * g("tusk"), 0, 0))
        D[f"fan_{side}"] = D["head"] @ about(H[f"fan_{side}"], ypr(m * g("fan_sweep"), g("fan_pitch"), m * (g("fan_lift") + g("flutter_" + side))))
        lid = f"lid_{side}"
        D[lid] = D["head"] @ about(H[lid], rot(skel[lid][1] - H[lid], -m * 122 * g("blink_" + side)))
    for foot in FEET:
        n, side = foot.split("_")
        m = 1 if side == "l" else -1
        par = {"front": "chest", "mid": "body", "rear": "tail"}[n]
        h0, k0, a0 = (H[f"{n}_{seg}_{side}"] for seg in ("femur", "tibia", "foot"))
        P = D[par]
        h1 = P[:3, :3] @ h0 + P[:3, 3]
        o = np.asarray(ch.get(foot, (0, 0, 0)), float)
        a1 = a0 + o[:3] * np.array([1, m, 1])
        free = ch.get("leg_free", 0.0)  # 1 = the foot hangs from the body instead of standing
        if free:
            hang = P[:3, :3] @ (a0 + o[:3] * np.array([1, m, 1])) + P[:3, 3]
            a1 = a1 * (1 - free) + hang * free
        l1, l2 = np.linalg.norm(k0 - h0), np.linalg.norm(a0 - k0)
        v = a1 - h1
        d = np.linalg.norm(v)
        lim = (l1 + l2) * 0.985
        if d > lim:
            a1 = h1 + v / d * lim
            v, d = a1 - h1, lim
        lo = abs(l1 - l2) * 1.15 + 1
        if d < lo:
            a1 = h1 + v / max(d, 1e-6) * lo
            v, d = a1 - h1, lo
        u = v / d
        v0 = a0 - h0
        u0 = v0 / np.linalg.norm(v0)
        pole0 = (k0 - h0) - u0 * np.dot(k0 - h0, u0)
        pole0 /= np.linalg.norm(pole0)
        # Keep each knee in its own lane, even when the ankle passes under the hip.
        pole = P[:3, :3] @ np.array({"front": (0.25, 1.0*m, 0.84),
                                         "mid": (-0.24 * g("pace"), 0.8*m, 1.0),
                                         "rear": (-0.3, 0.95*m, 1.0)}[n])
        pole = pole - u * np.dot(pole, u)
        pole /= np.linalg.norm(pole)
        ca = np.clip((l1 * l1 + d * d - l2 * l2) / (2 * l1 * d), -1, 1)
        k1 = h1 + u * l1 * ca + pole * l1 * np.sqrt(1 - ca * ca)

        def align(p0, q0, p1, q1, pol0, pol1):
            def fr(p, q, w):
                x = (q - p) / np.linalg.norm(q - p)
                z = np.cross(x, w)
                z /= np.linalg.norm(z)
                return np.stack([x, np.cross(z, x), z], 1)
            M = np.eye(4)
            M[:3, :3] = fr(p1, q1, pol1) @ fr(p0, q0, pol0).T
            M[:3, 3] = p1 - M[:3, :3] @ p0
            return M

        D[f"{n}_femur_{side}"] = align(h0, k0, h1, k1, pole0, pole)
        D[f"{n}_tibia_{side}"] = align(k0, a0, k1, a1, pole0, pole)
        # the foot keeps its heading and only rolls over the toes
        t = H_toe(skel, n, side) - a0
        lat = np.cross((0, 0, 1), t)
        R = rot(lat, (o[3] if len(o) > 3 else 0.0))
        if free:
            tib = D[f"{n}_tibia_{side}"].copy()
            tib[:3, 3] = 0
            R = tib if free > 0.5 else R
        sole = D[f"{n}_foot_{side}"] = trans(a1) @ R @ trans(-a0)
        # Outer digits fold independently on the upswing, then spread before contact.
        swing = min(1.0, max(0.0, o[2] / 14.0))
        for i in range(3):
            k = f"{n}_toe{i}_{side}"
            axis = np.cross((0, 0, 1), skel[k][1] - H[k])
            bend = swing * ((14, 23, 18)[i] - 0.53 * (o[3] if len(o) > 3 else 0))
            bend += g("curl_" + foot) * (0.65, 1, 0.84)[i]
            D[k] = sole @ about(H[k], ypr((i - 1) * m * 7 * swing) @ rot(axis, bend))
    return D


def H_toe(skel, n, side):
    return skel[f"{n}_foot_{side}"][1]


# ---------------------------------------------------------------- gaits
def step(ph, duty, stride, lift, toe):
    """Foot path over one cycle. Stance moves straight back at constant speed."""
    ph = ph % 1.0
    if ph < duty:
        t = ph / duty
        return stride * (0.5 - t), 0.0, toe * 0.9 * max(0.0, t - 0.6) / 0.4
    t = (ph - duty) / (1 - duty)
    # matches stance speed at lift-off and landing, so nothing snaps
    k = (1 - duty) / duty
    x = (2 * t ** 3 - 3 * t ** 2 + 1) * -0.5 + (t ** 3 - 2 * t ** 2 + t) * -k + (-2 * t ** 3 + 3 * t ** 2) * 0.5 + (t ** 3 - t ** 2) * -k
    z = lift * np.sin(np.pi * t ** 0.85) ** 1.2
    return stride * x, z, toe * (0.9 * (1 - t) ** 2 * (1 - t) + 1.0 * np.sin(np.pi * t) * (1 - t) - 0.5 * np.sin(np.pi * t) * t)


def gait(frames, duty, stride, lift, toe, phases, body, widen=0.0, reach=None):
    def fn(f):
        p = f / frames
        ch = body(p)
        for k in FEET:
            n = k.split("_")[0]
            r = (reach or {}).get(n, (1, 0, 1))
            x, z, a = step(p + phases[k], duty, stride, lift * r[2], toe)
            # Draw the front shins forward on recovery, clear of the middle knees.
            if n == "front" and frames <= 14:
                x += 13 * min(1.0, z / 15)
            ch[k] = (x + r[1], widen, z, a)
        ch["pace"] = (1.0 if frames == 12 else 0.62) if frames <= 14 else 0
        return ch
    return fn, stride / (duty * frames / FPS)


TRIPOD = {"front_l": 0, "mid_r": 0.04, "rear_l": 0.08, "front_r": 0.5, "mid_l": 0.54, "rear_r": 0.58}
# loping gallop: front claws grab nearly together, the rear pair drives half a beat later
GALLOP = {"front_l": 0.00, "front_r": 0.14, "mid_r": 0.30, "mid_l": 0.44, "rear_r": 0.56, "rear_l": 0.70}


def blink(f):
    close = curve(f, [(0, 0), (2, 1), (4, 1), (9, 0)])
    return {"blink_l": close, "blink_r": close}


def snap(f):
    v = curve(f, [(0, 0), (9, 1), (12, 0.93), (15, 0), (20, 0.22), (26, 0)])
    return dict(jaw=31*v, tusk=15*v, valve=38*v, pinch=-4*v)


def clips():
    S = lambda x: np.sin(2 * np.pi * x)
    out = {}

    def idle(f):
        p = f / 144
        K = lambda *keys: curve(f, keys)
        # Breathing, listening, a brief threat display, then a smaller after-motion.
        breath = S(2*p) + 0.26*S(4*p - 0.1)
        look = K((0, 0), (11, 0), (22, 10), (34, 8), (57, -6), (81, -6), (89, -12), (119, 1), (144, 0))
        gape = K((0, 0), (12, 0), (25, 27), (32, 23), (38, 0), (43, 7), (50, 0),
                 (77, 0), (95, 14), (112, 0), (144, 0))
        ch = dict(z=-2 + 1.9*breath, pitch=1 + 0.8*S(2*p + .2), head_yaw=look,
                  head_pitch=-7 - gape*.29 + 2.2*S(2*p - .1), head_roll=2.8*S(3*p),
                  jaw=gape, vane_open=2.4*S(2*p + .1), vane_drop=1.6*S(2*p), organ=.057*breath,
                  tusk=gape*.48 - 4, tusk_l=5*S(3*p), tusk_r=6*S(4*p + .2),
                  pinch=4*S(3*p - .21), valve=gape*1.14, inflate=.12*breath,
                  fan_sweep=8*S(3*p), fan_lift=7 + 4*S(4*p + .2),
                  flutter_l=5*S(6*p), flutter_r=6*S(5*p + .3),
                  chest_pitch=-1.4*S(2*p - .1), tail_pitch=2.3*S(2*p + .6), roll=.9*S(p + .25))
        for side, delay in (("l", 0), ("r", 1)):
            ch["blink_" + side] = blink(f - 5 - delay)["blink_l"] + blink(f - 103 - delay)["blink_l"]
        for foot, start in (("front_r", 52), ("mid_l", 80), ("front_l", 119)):
            t = f - start
            lift = curve(t, [(0, 0), (6, 10), (10, 8), (17, 0)])
            ch[foot] = (lift*.9, lift*.22, lift, -lift*.6)
            ch["curl_" + foot] = curve(t, [(0, 0), (7, 9), (13, -7), (17, 0)])
        return ch
    out["Idle"] = (idle, 144, True, 0, "")

    def walk_body(p):
        return dict(z=-7 + 1.2 * S(2 * p), pitch=3, roll=1.8 * S(p), yaw=1.6 * S(p + .25), chest_yaw=-2.2 * S(p + .2), tail_yaw=2.2 * S(p + .2),
                    head_yaw=1.5 * S(p), head_pitch=-11 + 1.4 * S(2 * p + .2), jaw=5 + 5 * S(p), tusk=5*S(p - .2), valve=6 + 6*S(p), vane_open=1.2 * S(2 * p + .3),
                    vane_drop=1.2 * S(2 * p + .1), fan_sweep=5 * S(2 * p), fan_lift=4 * S(2 * p + .3), organ=0.02 * S(2 * p))
    fn, v = gait(28, 0.46, 46, 13, 30, TRIPOD, walk_body)
    out["Walk"] = (fn, 28, True, v, "")

    def run_body(p):
        return dict(z=-11 + 5.5 * S(p + .02), x=3 * S(p + .3), pitch=4 + 5.5 * S(p + .32), roll=2.2 * S(p + .1), yaw=1.5 * S(p),
                    chest_pitch=-4.0 * S(p + .22), tail_pitch=5.0 * S(p + .12), head_pitch=-16 - 5.0 * S(p + .30), jaw=9 + 6 * S(p + .1),
                    vane_open=3.0 + 1.8 * S(p + .45), vane_drop=3 + 3.4 * S(p + .55), fan_sweep=-26 + 5 * S(p + .5), fan_lift=7 * S(p + .6),
                    organ=0.03 * S(p), tusk=-2 + 7*S(p - .13), valve=9 + 6*S(p), flutter_l=4*S(p), flutter_r=4*S(p - .21))
    REACH = {"front": (1, 0, 1.35), "mid": (1, 0, 1.0), "rear": (1, 4, 0.9)}
    fn, v = gait(14, 0.34 * 51 / 78, 51, 19, 48, GALLOP, run_body, 2.0, REACH)
    out["Run"] = (fn, 14, True, v, "")

    def charge_body(p):
        ch = run_body(p)
        ch.update(z=ch["z"] - 5, pitch=ch["pitch"] + 3, vane_drop=ch["vane_drop"] + 9, vane_open=-2.5 + 0.8 * S(p + .45), head_pitch=-4 - 4 * S(p + .3),
                  jaw=18 + 5 * S(p + .1), tusk=-9)
        return ch
    fn, v = gait(12, 0.32 * 49 / 84, 49, 19, 50, GALLOP, charge_body, 4.0, REACH)
    out["ChargeRun"] = (fn, 12, True, v, "Back plates lowered, straight line")

    def warn(f):
        K = lambda *k: curve(f, k)
        sh = np.exp(-((f - 15) / 6.0) ** 2)
        ch = dict(z=K((0, -2), (7, 5), (14, -19), (24, -19)), x=K((0, 0), (7, 2), (15, -15), (24, -18)), pitch=K((0, 1), (7, -9), (14, 9), (24, 9)),
                  vane_drop=K((0, 0), (7, -11), (13, 13), (24, 13)) + 1.6 * sh * np.sin(f * 2.6), vane_open=K((0, 0), (7, 15), (13, -2.5), (24, -2.5)),
                  head_pitch=K((0, 0), (7, -16), (14, -8), (24, -8)), jaw=K((0, 4), (6, 22), (12, 5), (24, 16)), tusk=K((0, 0), (7, 16), (14, -9)),
                  fan_sweep=K((0, 0), (7, 18), (14, -28)), fan_lift=K((0, 0), (7, 24), (14, 0)), organ=K((0, 0), (7, 0.10), (14, 0.0)),
                  roll=1.2 * sh * np.sin(f * 2.2))
        ch.update({k: (0, 0, 0) for k in FEET})
        d = K((8, 0), (11, 9), (14, 0))
        ch["front_l"] = (K((8, 0), (14, 9), (24, 9)), 3, d, 0)
        ch["front_r"] = (K((8, 0), (14, 9), (24, 9)), 3, 0, 0)
        return ch
    out["ChargeWarn"] = (warn, 24, False, 0, "Readable warning: plates flare, then lock down at frame 13")

    def lunge(f):
        K = lambda *k: curve(f, k)
        ch = dict(x=K((0, 0), (7, -14), (11, 30), (14, 34), (26, 0)), z=K((0, -2), (7, 2), (10, 10), (13, -14), (18, -10), (26, -2)),
                  pitch=K((0, 1), (7, -13), (10, -10), (13, 12), (18, 7), (26, 1)), chest_pitch=K((0, 0), (7, -9), (13, 7), (26, 0)),
                  head_pitch=K((0, 0), (7, -18), (12, 10), (17, 2), (26, 0)), jaw=K((0, 4), (8, 30), (11, 32), (13, -8), (18, 2), (26, 4)),
                  tusk=K((0, 0), (8, 24), (11, 24), (13, -15), (19, -4), (26, 0)), vane_open=K((0, 0), (8, 11), (13, -2), (26, 0)),
                  vane_drop=K((0, 0), (8, -5), (13, 7), (18, 2), (26, 0)), fan_sweep=K((0, 0), (9, -24), (20, -8), (26, 0)),
                  organ=K((0, 0), (8, .07), (13, -.03), (26, 0)), tail_pitch=K((0, 0), (8, 7), (13, -5), (26, 0)))
        ch.update({k: (0, 0, 0) for k in FEET})
        for k, d in (("front_l", 0), ("front_r", 1)):
            ch[k] = (K((3 + d, 0), (8 + d, 12), (12 + d, 42), (18 + d, 42), (22 + d, 18), (26, 0)), K((3 + d, 0), (8 + d, 9), (12 + d, -3), (26, 0)),
                     K((3 + d, 0), (8 + d, 40), (10 + d, 33), (12 + d, 0), (18 + d, 0), (22 + d, 9), (26, 0)),
                     K((3 + d, 0), (8 + d, -32), (12 + d, 0), (18 + d, 0), (22 + d, 20), (26, 0)))
        return ch
    out["AttackLunge"] = (lunge, 26, False, 0, "Hit frame 12-13")

    def hit(dx, dy):
        def fn(f):
            k = curve(f, [(0, 0), (2, 1), (5, 0.45), (12, 0)])
            w = np.exp(-f / 4.0) * np.sin(f * 1.9) * (f < 12)
            ch = dict(x=-9 * k * dx, y=-9 * k * dy, z=-2 - 5 * k, pitch=1 - 7 * k * dx, roll=12 * k * dy, yaw=-5 * k * dy, head_pitch=-14 * k * dx,
                      head_yaw=-20 * k * dy, head_roll=14 * k * dy, jaw=4 + 20 * k, vane_open=9 * k + 4 * w, vane_drop=3 * w - 4 * k,
                      vane_open_l=7 * k * (dy > 0), vane_open_r=7 * k * (dy < 0), fan_sweep=-28 * k, fan_lift=12 * w, organ=0.09 * k, tusk=10 * k)
            ch.update(blink(f))
            ch.update({n: (0, 0, 0) for n in FEET})
            return ch
        return fn
    out["HitFront"] = (hit(1, 0), 12, False, 0, "Additive use possible")
    out["HitLeft"] = (hit(0.3, 1), 12, False, 0, "Shot comes from the left")
    out["HitRight"] = (hit(0.3, -1), 12, False, 0, "Shot comes from the right")

    def stagger(f):
        K = lambda *k: curve(f, k)
        w = np.exp(-f / 9.0) * np.sin(f * 1.1)
        ch = dict(x=K((0, 0), (4, -16), (12, -20), (30, 0)), z=K((0, -2), (4, -18), (9, -23), (18, -16), (30, -2)), pitch=K((0, 1), (4, -10), (10, 13), (19, 6), (30, 1)),
                  roll=K((0, 0), (4, 13), (11, -9), (20, 5), (30, 0)), yaw=K((0, 0), (6, 9), (18, 4), (30, 0)), head_pitch=K((0, 0), (4, -22), (10, 17), (20, 6), (30, 0)),
                  head_yaw=K((0, 0), (5, -20), (12, 16), (21, -6), (30, 0)), jaw=K((0, 4), (4, 30), (14, 12), (30, 4)), vane_open=K((0, 0), (4, 20), (14, 8), (30, 0)) + 3 * w,
                  vane_drop=4 * w, fan_sweep=-25 * np.exp(-f / 10) * (f > 0), fan_lift=14 * w, organ=K((0, 0), (4, .13), (12, 0), (18, .06), (30, 0)), tusk=14 * w)
        ch.update({k: (0, 0, 0) for k in FEET})
        ch["front_r"] = (K((4, 0), (9, -26), (18, -26), (25, 0)), K((4, 0), (9, 10), (18, 10), (25, 0)), K((4, 0), (6, 11), (9, 0), (19, 0), (22, 9), (25, 0)), 0)
        ch["mid_r"] = (K((6, 0), (11, -14), (20, -14), (27, 0)), 0, K((6, 0), (8, 8), (11, 0), (21, 0), (24, 7), (27, 0)), 0)
        return ch
    out["Stagger"] = (stagger, 30, False, 0, "Plate lost or weak point burst, weak point stays open")

    def death(f):
        K = lambda *k: curve(f, k)
        w = np.exp(-max(f - 12, 0) / 6.0) * np.sin(f * 1.4) * (f > 12)
        tw = (20 < f < 41) * np.sin((f - 20) * np.pi / 21) ** 2 * np.sin(f * 2.4)
        ch = dict(x=K((0, 0), (5, 8), (12, 26), (20, 34), (28, 35)), z=K((0, -4), (4, 1), (11, -24), (14, -20), (19, -27), (28, -28.5), (45, -29)),
                  pitch=K((0, 2), (5, 9), (10, 14), (16, 4), (22, 2), (45, 2)), roll=K((0, 0), (6, -6), (12, 9), (19, 15), (28, 14)),
                  yaw=K((0, 0), (10, 5), (22, 12), (45, 12)), chest_pitch=K((0, 0), (8, 8), (18, 3)), tail_pitch=K((0, 0), (8, 9), (16, -3), (28, -6)),
                  head_pitch=K((0, 0), (4, -18), (11, 4), (17, -14), (28, -12)), head_yaw=K((0, 0), (8, 10), (20, 22), (45, 24)),
                  head_roll=K((0, 0), (12, -8), (22, -15)), jaw=K((0, 5), (4, 30), (12, 8), (22, 15), (45, 18)),
                  vane_open=K((0, 0), (5, 16), (12, 6), (20, 13), (45, 14)) + 3 * w, vane_drop=K((0, 0), (6, -7), (13, 12), (18, 7), (26, 10)) + 2.5 * w,
                  vane_open_l=K((8, 0), (18, 7)), fan_sweep=K((0, 0), (5, -25), (20, -34)), fan_lift=K((0, 0), (5, 23), (8, 52), (16, 44), (25, 30)), tusk=K((0, 0), (5, 14), (20, 7)),
                  organ=K((0, 0), (5, .14), (10, -.08), (18, -.12), (45, -.18)), leg_free=0)
        ch["blink_l"] = ch["blink_r"] = K((0, 0), (7, 0), (11, 1), (45, 1))
        out_ = {"front_l": (4, 24, 11, 40), "front_r": (-30, 27, 2, 62), "mid_l": (18, 7, 22, 55), "mid_r": (-14, 14, 1, 25),
                "rear_l": (4, 4, 26, 60), "rear_r": (-14, 12, 1, 45)}
        st = {"front_l": 5, "front_r": 2, "mid_l": 9, "mid_r": 7, "rear_l": 12, "rear_r": 10}
        for k, (x, y, z, a) in out_.items():
            s = st[k]
            e = K((s, 0), (s + 11, 1))
            b = curve(f, [(s, 0), (s + 5, 1), (s + 11, 0)])
            j = tw * (3.5 if z > 10 else 1.2)
            ch[k] = (x * e + j, y * e, z * e + 9 * b + abs(j), a * e + j * 3)
        return ch
    out["Death"] = (death, 45, False, 0, "Last pose stays on the ground")
    return out


def bake(skel, clip):
    fn, n, loop, speed, note = clip
    return [solve(skel, fn(float(f))) for f in range(n + 1)]
