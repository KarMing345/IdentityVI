"""
The characters' own movements. A pose says where hands, feet, hips and head are; two-bone IK turns that into bone rotations.
Run in Blender, it writes Saved/ArtSource/Anims/*.json for import_anims.py. moves_preview.py draws the same poses.

Component space of the characters: +Y forward, +Z up, the right hand is on -X. Centimetres, degrees.
Rotation about X: positive leans back / swings a hanging limb forward. About Z: positive turns to the character's right.
Values of the right and left limb use "out" (away from the body) instead of X, so the same numbers mirror.
"""
import json
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import chibi  # noqa: E402

FPS = 60
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../Saved/ArtSource/Anims").replace("\\", "/")
P = {k: np.array(v, float) for k, v in chibi.positions().items()}
SPINE = ["spine_01", "spine_02", "spine_03", "spine_04", "spine_05"]
DRIVEN = ["pelvis"] + SPINE + ["head"] + [b + s for s in ("_r", "_l") for b in ("clavicle", "upperarm", "lowerarm", "hand", "thigh", "calf", "foot")]
RULER_AXIS = np.array([0, 1, 0.12])      # in the reference pose, see RULER_GRIP in build_maps.py
DEFAULT = dict(
    root=(0, 0, 0), hip=(0, 0, 0), chest=(0, 0, 0), head=(0, 0, 0),
    ar=(5, 2, -26), al=(5, 2, -26),             # hand from shoulder, in the chest's frame: out, forward, up
    er=(0.7, -0.8, -0.1), el=(0.7, -0.8, -0.1), # where the elbow points
    hr=(0, 0, 0), hl=(0, 0, 0),                 # extra hand rotation
    aim=(0, 0, 0),                              # where the ruler in the right hand points; zero = follows the forearm
    fr=(0, 0, 0), fl=(0, 0, 0),                 # foot from its standing place: out, forward, up
    pr=0, pl=0,                                 # foot pitch, positive = toes down
    kr=0.12, kl=0.12,                           # knee outwards
    turn=0,                                     # the finished pose, turned on the spot; positive = to the right
)


# ------------------------------------------------------------------ maths
def unit(v):
    return v / max(np.linalg.norm(v), 1e-9)


def axis_rot(axis, degrees):
    a = math.radians(degrees)
    x, y, z = unit(np.array(axis, float))
    k = np.array([[0, -z, y], [z, 0, -x], [-y, x, 0]])
    return np.eye(3) + math.sin(a) * k + (1 - math.cos(a)) * k @ k


def euler(e, side=1):
    return axis_rot((0, 0, 1), e[2] * side) @ axis_rot((0, 1, 0), e[1] * side) @ axis_rot((1, 0, 0), e[0])


def frame(direction, normal):
    d = unit(direction)
    n = unit(normal - d * d.dot(normal))
    return np.column_stack([d, n, np.cross(d, n)])


def quat(m):
    """x, y, z, w"""
    w = math.sqrt(max(0, 1 + m[0, 0] + m[1, 1] + m[2, 2])) / 2
    if w > 1e-3:
        return np.array([(m[2, 1] - m[1, 2]) / (4 * w), (m[0, 2] - m[2, 0]) / (4 * w), (m[1, 0] - m[0, 1]) / (4 * w), w])
    values, vectors = np.linalg.eigh(m + m.T)       # half turn: the axis is the eigenvector of eigenvalue 1
    return np.append(vectors[:, -1], w)


def limb(start, target, l1, l2, pole):
    """Middle joint, end joint and hinge normal."""
    line = target - start
    length = min(np.linalg.norm(line), (l1 + l2) * 0.999)
    length = max(length, abs(l1 - l2) + 0.5)
    d = unit(line)
    p = unit(pole - d * d.dot(pole))
    along = (l1 * l1 - l2 * l2 + length * length) / (2 * length)
    mid = start + d * along + p * math.sqrt(max(0, l1 * l1 - along * along))
    return mid, start + d * length, np.cross(p, d)


# ------------------------------------------------------------------ pose -> bones
def solve(pose):
    """Bone -> rotation relative to the reference pose (component space), and pelvis position."""
    q = {**DEFAULT, **pose}
    rot, pos = {}, {}
    pos["pelvis"] = P["pelvis"] + np.array(q["root"], float)
    rot["pelvis"] = euler(q["hip"])
    parent = "pelvis"
    for i, b in enumerate(SPINE):
        pos[b] = pos[parent] + rot[parent] @ (P[b] - P[parent])
        rot[b] = euler(np.array(q["chest"]) * (i + 1) / 5) @ rot["pelvis"]
        parent = b
    chest = rot["spine_05"]
    for b, before in (("neck_01", "spine_05"), ("neck_02", "neck_01"), ("head", "neck_02")):
        pos[b] = pos[before] + chest @ (P[b] - P[before])
        rot[b] = chest
    # the big head mostly keeps level by itself
    rot["head"] = euler(q["head"]) @ euler(np.array(q["chest"]) * 0.3 + np.array(q["hip"]) * (0.15, 0.3, 1))
    for s, side in (("r", -1), ("l", 1)):
        out = np.array([side, 1, 1.0])
        clav, upper, lower, hand = (n + "_" + s for n in ("clavicle", "upperarm", "lowerarm", "hand"))
        pos[clav] = pos["spine_05"] + chest @ (P[clav] - P["spine_05"])
        rot[clav] = chest
        pos[upper] = pos[clav] + chest @ (P[upper] - P[clav])
        l1, l2 = np.linalg.norm(P[lower] - P[upper]), np.linalg.norm(P[hand] - P[lower])
        target = pos[upper] + chest @ (np.array(q["a" + s], float) * out)
        pos[lower], pos[hand], normal = limb(pos[upper], target, l1, l2, chest @ (np.array(q["e" + s], float) * out))
        d0, d1 = P[lower] - P[upper], P[hand] - P[lower]
        n0 = np.cross(d0, d1)
        rot[upper] = frame(pos[lower] - pos[upper], normal) @ frame(d0, n0).T
        rot[lower] = frame(pos[hand] - pos[lower], normal) @ frame(d1, n0).T
        rot[hand] = rot[lower] @ euler(q["h" + s], -side)
        if s == "r" and np.linalg.norm(q["aim"]) > 0.05:
            now, wish = rot[hand] @ unit(RULER_AXIS), unit(np.array(q["aim"], float) * out)
            turn = np.cross(now, wish)
            rot[hand] = axis_rot(turn, math.degrees(math.atan2(np.linalg.norm(turn), now.dot(wish)))) @ rot[hand] if np.linalg.norm(turn) > 1e-6 else rot[hand]
        thigh, calf, foot = (n + "_" + s for n in ("thigh", "calf", "foot"))
        pos[thigh] = pos["pelvis"] + rot["pelvis"] @ (P[thigh] - P["pelvis"])
        l1, l2 = np.linalg.norm(P[calf] - P[thigh]), np.linalg.norm(P[foot] - P[calf])
        target = P[foot] + np.array(q["f" + s], float) * out
        knee = np.array([side * q["k" + s], 1, 0.15]) + rot["pelvis"] @ np.array([0, 0.3, 0])
        pos[calf], pos[foot], normal = limb(pos[thigh], target, l1, l2, knee)
        n0 = np.array([-1.0, 0, 0])
        rot[thigh] = frame(pos[calf] - pos[thigh], normal) @ frame(P[calf] - P[thigh], n0).T
        rot[calf] = frame(pos[foot] - pos[calf], normal) @ frame(P[foot] - P[calf], n0).T
        rot[foot] = axis_rot((0, 0, 1), -side * -q["k" + s] * 20) @ euler((-q["p" + s], 0, 0))
        pos["ball_" + s] = pos[foot] + rot[foot] @ (P["ball_" + s] - P[foot])
        rot["ball_" + s] = rot[foot]
    if abs(q["turn"]) > 1e-6:
        spin = axis_rot((0, 0, 1), float(q["turn"]))
        rot, pos = {b: spin @ m for b, m in rot.items()}, {b: spin @ p for b, p in pos.items()}
    return rot, pos


# ------------------------------------------------------------------ building clips
def wave(t, turns=1.0, shift=0.0):
    return math.sin(2 * math.pi * (t * turns + shift))


def mix(a, b, k):
    out = {}
    for key in set(a) | set(b):
        x, y = np.array(a.get(key, DEFAULT[key]), float), np.array(b.get(key, DEFAULT[key]), float)
        out[key] = x + (y - x) * k
    return out


def add(pose, **extra):
    out = dict(pose)
    for key, value in extra.items():
        out[key] = np.array(out.get(key, DEFAULT[key]), float) + np.array(value, float)
    return out


def keys(*frames):
    """(time 0..1, pose) list -> flowing in-betweens: passes through a pose without stopping, unless the movement turns round there."""
    times = [t for t, _ in frames]
    names = sorted(set().union(*(p for _, p in frames)))
    tracks = {}
    for n in names:
        v = [np.array(p.get(n, DEFAULT[n]), float) for _, p in frames]
        slopes = [(v[i + 1] - v[i]) / (times[i + 1] - times[i]) for i in range(len(v) - 1)]
        tangents = [v[0] * 0]
        for x, y in zip(slopes, slopes[1:]):
            same = x * y > 0
            tangents.append(np.where(same, 2 * x * y / np.where(same, x + y, 1), 0))
        tracks[n] = (v, tangents + [v[0] * 0])

    def at(t):
        i = next((k for k in range(len(times) - 2) if t <= times[k + 1]), len(times) - 2)
        d = times[i + 1] - times[i]
        u = min(1, max(0, (t - times[i]) / d))
        return {n: (2 * u**3 - 3 * u * u + 1) * v[i] + (u**3 - 2 * u * u + u) * d * m[i] + (3 * u * u - 2 * u**3) * v[i + 1] + (u**3 - u * u) * d * m[i + 1]
                for n, (v, m) in tracks.items()}
    return at


CLIPS = {}


def clip(name, seconds, fn):
    CLIPS[name] = (max(2, round(seconds * FPS)), fn)


def step(p, reach, lift, stance=0.5, toe=35):
    """One foot over a cycle: forward offset, height, toe pitch."""
    p %= 1
    if p < stance:
        u = p / stance
        return reach * (1 - 2 * u), 0.0, -12 * max(0, 1 - 4 * u) + toe * max(0, u - 0.65) / 0.35
    u = (p - stance) / (1 - stance)
    return -reach * math.cos(math.pi * u), lift * math.sin(math.pi * u) ** 0.8, toe * (1 - u) * (1 if u < 0.9 else 0.5) - 12 * u


def gait(reach, lift, stance, bounce, base, arms, sway=2.0, twist=8, toe=35, back=0.0, low=0.0):
    """Walk or run cycle. arms(swing) -> hand pose, swing = -1..1 with + = right hand forward."""
    def at(t):
        ry, rz, rp = step(t, reach, lift, stance, toe)
        ly, lz, lp = step(t + 0.5, reach, lift, stance, toe)
        swing = -math.cos(2 * math.pi * (t - 0.02))        # right foot is in front at t = 0, so the right hand is behind
        # running: highest while both feet are in the air; walking: highest over the standing leg
        peak = (stance + 0.5) / 2 if stance < 0.5 else stance / 2
        beat = math.cos(4 * math.pi * (t - peak))
        up = 0.5 + 0.5 * beat
        pose = dict(root=(sway * wave(t, 1, 0.12) * -1, 0, low + bounce * up), hip=(0, 1.5 * wave(t), twist * -swing * 0.5), chest=(-0.45 * bounce * math.cos(4 * math.pi * (t - peak - 0.06)), 0, twist * swing),
                    fr=(-1.5, ry + back, rz), fl=(-1.5, ly + back, lz), pr=rp, pl=lp, head=(0.5 * bounce * math.cos(4 * math.pi * (t - peak - 0.1)), 0, 0))
        pose.update(arms(swing))
        return add(pose, **base)
    return at


def bent_arms(size, fwd=6, up=-15, out=5):
    def arms(swing):
        def hand(k):
            return (out - 3 * max(0, k), fwd + size * k, up + 0.45 * size * k + 2 * abs(k))
        return dict(ar=hand(swing), al=hand(-swing), er=(0.5, -1, -0.3), el=(0.5, -1, -0.3), hr=(-size * swing, 0, 0), hl=(size * swing, 0, 0))
    return arms


# ------------------------------------------------------------------ everybody
def breathe(base, amount=1.0, turns=1):
    def at(t):
        w = wave(t, turns)
        return add(base, root=(0, 0, 0.5 * amount * (w - 1)), chest=(0.9 * amount * w, 0, 0), ar=(0.4 * w, 0, 0.6 * w), al=(0.4 * w, 0, 0.6 * w), head=(-0.8 * amount * wave(t, turns, -0.1), 0, 0))
    return at


STAND = dict(ar=(7, 3, -25), al=(7, 3, -25), fr=(1, 0, 0), fl=(1, 0, 0))


def resting(t):
    """Breathing twice while the weight goes from one leg to the other."""
    side = wave(t)
    return add(breathe(STAND, 1.0, 2)(t), root=(1.8 * side, 0, -0.4 * abs(side)), hip=(0, 2.2 * side, 2 * side), chest=(0, -3 * side, -2 * side), head=(0, 1.5 * side, 3 * wave(t, 1, -0.1)), ar=(0, 1.2 * side, 0), al=(0, -1.2 * side, 0))


clip("Idle", 4.8, resting)
clip("Walk", 0.8, gait(13, 6, 0.55, 1.6, dict(hip=(-2, 0, 0)), bent_arms(8, 3, -22, 7), low=-1.2))
clip("Run", 0.36, gait(23, 16, 0.36, 6, dict(hip=(-9, 0, 0), chest=(-5, 0, 0), head=(5, 0, 0)), bent_arms(13), low=-2.5, toe=50))

SNEAK = dict(root=(0, -3, -10), hip=(-20, 0, 0), chest=(-16, 0, 0), head=(14, 0, 0), ar=(4, 13, -9), al=(4, 13, -9), hr=(35, 0, 0), hl=(35, 0, 0), kr=0.4, kl=0.4, fr=(2, 3, 0), fl=(2, -4, 0))
clip("Sneak", 2.0, lambda t: add(breathe(SNEAK)(t), head=(0, 0, 22 * wave(t))))
clip("SneakWalk", 0.50, gait(16, 11, 0.5, 2.2, dict(root=(0, -3, -9), hip=(-20, 0, 0), chest=(-15, 0, 0), head=(14, 0, 0)),
                            lambda s: dict(ar=(4, 13 + 3 * s, -9 + 3 * s), al=(4, 13 - 3 * s, -9 - 3 * s), hr=(35, 0, 0), hl=(35, 0, 0), kr=0.3, kl=0.3), toe=30))


def typing(t):
    tap = lambda f, s: 1.6 * max(0, wave(t, f, s))
    return dict(root=(0, 1, -1.5 + 0.4 * wave(t, 2)), hip=(-7, 0, 0), chest=(-6, 0, 2 * wave(t, 1)), head=(-1, 2 * wave(t, 1), 5 * wave(t, 1, 0.2)),
                ar=(-3 + 1.5 * wave(t, 1), 23, 1 + tap(7, 0)), al=(-3 - 1.5 * wave(t, 1, 0.3), 23, 1 + tap(6, 0.4)), er=(1, -0.3, -0.7), el=(1, -0.3, -0.7), fr=(1, 2, 0), fl=(1, -3, 0))


clip("Hack", 2.0, typing)


def helping(t):
    """On one knee, both hands patting."""
    return dict(root=(0, -2, -19), hip=(-10, 0, 0), chest=(-14, 0, 4 * wave(t)), head=(-8, 0, 0), ar=(-3, 18, -12 + 3 * wave(t, 2)), al=(-3, 18, -12 + 3 * wave(t, 2, 0.5)), er=(1, -0.4, -0.5), el=(1, -0.4, -0.5),
                fr=(1, -20, 1), pr=55, fl=(2, 11, 0), kr=0.1, kl=0.1)


clip("Help", 1.2, helping)
clip("Keypad", 1.2, lambda t: dict(chest=(-3, 0, -8), head=(4, 0, 4), al=(6, 3, -24), ar=(-2, 21 + 4 * max(0, wave(t, 3)), 8 + 3 * wave(t, 1, 0.1)), er=(1, -0.2, -0.8), hr=(10, 0, 0), root=(0, 0.6 * max(0, wave(t, 3)), 0)))


def shove(t):
    """Leaning into something heavy: book carts, climbing, chairs."""
    k = 0.5 + 0.5 * wave(t)
    return dict(root=(0, 3 + 2 * k, -8 + k), hip=(-22 - 3 * k, 0, 0), chest=(-10 - 3 * k, 0, 0), head=(12, 0, 3 * wave(t, 2)), ar=(1, 21 + 3 * k, 2), al=(1, 21 + 3 * k, 2), er=(1, -0.3, -0.4), el=(1, -0.3, -0.4), hr=(50, 0, 0), hl=(50, 0, 0),
                fr=(2, -17, 0), pr=22, fl=(2, 8, 0))


clip("Push", 0.9, shove)


# ---- climbing over a counter or a fallen shelf. The capsule really moves (FIVManeuver::GetLocation); hands and feet stay on the obstacle.
CLIMB_EDGE, CLIMB_FAR, CLIMB_HEIGHT, CLIMB_TOP = 62.0, -100.0, 88.0, 110.0


def smooth(a, b, t):
    u = min(1, max(0, (t - a) / (b - a)))
    return u * u * (3 - 2 * u)


def climb_path(t):
    """Distance still to go to the middle of the obstacle (negative = past it) and height above the floor, same as FIVManeuver::GetLocation."""
    return CLIMB_EDGE + (CLIMB_FAR - CLIMB_EDGE) * smooth(0.2, 0.85, t), CLIMB_HEIGHT * (smooth(0.08, 0.38, t) - smooth(0.62, 0.92, t))


def reach(pose, side, target):
    """Hand position for a point in component space."""
    rot, pos = solve(pose)
    s = -1 if side == "r" else 1
    return rot["spine_05"].T @ (np.array(target, float) - pos["upperarm_" + side]) * np.array([s, 1, 1.0])


CLIMB_BODY = keys((0, dict(STAND)), (0.09, dict(root=(0, -2, -11), hip=(-14, 0, 0), chest=(-8, 0, 0), head=(12, 0, 0), ar=(3, 14, 6), al=(3, 14, 6))),
                  (0.24, dict(root=(0, 0, 3), hip=(-10, 0, 0), chest=(-10, 0, 0), head=(12, 0, 0), ar=(3, 14, 16), al=(3, 14, 16))),
                  (0.40, dict(root=(0, 4, 0), hip=(-34, 0, 5), chest=(-22, 0, 4), head=(20, 0, 0), ar=(4, 14, -18), al=(4, 14, -18), kr=0.55, kl=0.5)),
                  (0.54, dict(root=(0, 0, 4), hip=(-26, 0, -8), chest=(-14, 0, -6), head=(14, 0, 0), ar=(6, 6, -24), al=(10, 4, -20), kr=0.5, kl=0.5)),
                  (0.70, dict(root=(0, -2, 3), hip=(6, 0, -5), chest=(-4, 0, 0), head=(-4, 0, 0), ar=(17, -2, -4), al=(17, 2, 0), kr=0.3, kl=0.3)),
                  (0.90, dict(root=(0, -2, -12), hip=(-16, 0, 0), chest=(-12, 0, 0), head=(8, 0, 0), ar=(14, 8, -12), al=(14, 8, -12), kr=0.4, kl=0.4)), (1, dict(STAND)))
# (distance to the middle, height) of each foot in the room
FOOT_R = keys(*((t, dict(fr=(0, x, z))) for t, x, z in ((0, 62, 0), (0.12, 62, 0), (0.26, 50, 45), (0.36, 14, 114), (0.44, 8, 110), (0.56, 6, 110), (0.70, -48, 118), (0.86, -92, 18), (0.92, -98, 0), (1, -100, 0))))
FOOT_L = keys(*((t, dict(fl=(0, x, z))) for t, x, z in ((0, 62, 0), (0.15, 62, 0), (0.30, 56, 50), (0.45, 36, 96), (0.56, 2, 126), (0.66, -52, 110), (0.80, -95, 28), (0.88, -106, 0), (1, -100, 0))))


def climbing(t):
    left, height = climb_path(t)
    pose = CLIMB_BODY(t)
    for side, feet, ball in (("r", FOOT_R, "pr"), ("l", FOOT_L, "pl")):
        x, z = feet(t)["f" + side][1:]
        pose["f" + side] = np.array([2, left - x, z - height])
        off = min(1, max(0, z / 40)) * (1 - smooth(0.34, 0.40, t) * (1 - smooth(0.54, 0.62, t)) * (side == "r"))
        pose[ball] = 35 * off
    # both palms on the top; they walk forward once, the left one lets go last
    for side, start, end in (("r", 0.13, 0.50), ("l", 0.13, 0.58)):
        k = smooth(start, start + 0.08, t) * (1 - smooth(end, end + 0.09, t))
        if k > 0:
            palm = 26 - 48 * smooth(0.36, 0.46, t)
            goal = reach(pose, side, (-14 if side == "r" else 14, left - palm, CLIMB_TOP + 5 - height))
            pose["a" + side] = np.array(pose["a" + side], float) * (1 - k) + goal * k
            pose["e" + side] = np.array([1, -0.6, 0.1])
            pose["h" + side] = np.array([50 * k, 0, 0])
    return pose


clip("ClimbOver", 0.9, climbing)
SHOVE = dict(root=(0, 9, -10), hip=(-26, 0, 0), chest=(-14, 0, 0), head=(16, 0, 0), ar=(1, 28, 4), al=(1, 28, 4), er=(1, -0.3, -0.4), el=(1, -0.3, -0.4), hr=(60, 0, 0), hl=(60, 0, 0), fr=(3, -20, 0), pr=30, fl=(2, 12, 0))
clip("PushOver", 0.6, keys((0, STAND), (0.12, dict(root=(0, -5, -7), hip=(4, 0, 0), chest=(6, 0, 0), ar=(3, 9, -3), al=(3, 9, -3), er=(1, -0.7, -0.4), el=(1, -0.7, -0.4), hr=(60, 0, 0), hl=(60, 0, 0), fr=(3, -10, 0), pr=12, fl=(2, 4, 0))),
                           (0.32, SHOVE), (0.55, add(SHOVE, root=(0, 3, -2), chest=(-5, 0, 0), ar=(0, 2, -3), al=(0, 2, -3))), (1, STAND)))
clip("Vault", 0.42, keys((0, dict(root=(0, 0, -8), hip=(-15, 0, 0), ar=(2, 18, -12), al=(2, 18, -12))),
                         (0.45, dict(root=(0, 0, 4), hip=(-28, 0, 0), chest=(-10, 0, 0), head=(14, 0, 0), ar=(3, 12, -24), al=(3, 12, -24), fr=(6, 12, 24), fl=(6, 2, 26), pr=25, pl=30, kr=0.5, kl=0.5)),
                         (1, dict(root=(0, 0, -7), hip=(-10, 0, 0), ar=(10, 4, -16), al=(10, 4, -16)))))
HIT = dict(root=(0, -5, -3), hip=(12, 0, 0), chest=(16, 0, 10), head=(8, 10, 12), ar=(16, 14, 2), al=(16, 12, 4), fr=(3, -9, 0), fl=(2, 6, 3), pl=-15)
clip("Hit", 0.6, keys((0, STAND), (0.16, HIT), (0.45, add(HIT, root=(0, 1, 1), chest=(-8, 0, -4), head=(-6, -14, -8))), (1, STAND)))

DOWN = dict(root=(0, -8, -33), hip=(10, 0, 0), chest=(-16, 0, 0), head=(-10, 0, 0), ar=(9, 1, -21), al=(9, 1, -21), fr=(5, 24, 1), fl=(5, 24, 1), pr=-55, pl=-55, kr=0.5, kl=0.5)


def dizzy(t):
    a, b = wave(t), wave(t, 1, 0.25)
    pose = add(DOWN, chest=(1.5 * b, 5 * a, 0), head=(5 * b, 13 * a, 4 * a))
    pose["ar"] = (4, 10, 14 + wave(t, 3))       # rubbing the sore head
    pose["er"] = (1, 0.1, -0.6)
    return pose


clip("Down", 2.4, dizzy)


def crawl(t):
    def limbs(p):
        y, z, _ = step(p, 8, 5, 0.55)
        return y, z
    ry, rz = limbs(t)
    ly, lz = limbs(t + 0.5)
    return dict(root=(1.2 * wave(t), -10, -21), hip=(-72, 0, 5 * wave(t)), chest=(-4, 0, -5 * wave(t)), head=(-4, 4 * wave(t), 0),
                # in the chest's frame "down to the floor" is forward once the back is level
                ar=(3, 22 - lz, 6 + ly), al=(3, 22 - rz, 6 + ry), er=(1, -0.6, 0), el=(1, -0.6, 0), hr=(50, 0, 0), hl=(50, 0, 0),
                fr=(1, -27 + ry, rz * 0.6), fl=(1, -27 + ly, lz * 0.6), pr=75, pl=75)


clip("Crawl", 0.8, crawl)


def carried(t):
    """Tucked under the teacher's right arm like a parcel: face down, legs kicking behind."""
    a, b = wave(t, 2), wave(t, 2, 0.5)
    return dict(root=(-3, -13, 21), hip=(-80, 0, 3 * wave(t)), chest=(8, 0, 4 * wave(t, 1, 0.2)), head=(-14 + 4 * wave(t), 6 * wave(t, 1, 0.3), 0),
                ar=(5, 22, 6 + 7 * a), al=(5, 22, 6 + 7 * b), er=(1, -0.3, 0.2), el=(1, -0.3, 0.2),
                fr=(1, -44, 50 + 9 * a), fl=(1, -44, 50 + 9 * b), pr=70, pl=70)


clip("Carried", 1.2, carried)


def detained(t):
    """Standing on the red chair, hands behind the back, looking down and shuffling."""
    a = wave(t)
    return dict(root=(1.8 * a, 0, -0.6), hip=(0, 2 * a, 0), chest=(-7, -2 * a, 0), head=(-15, 4 * a, 7 * wave(t, 1, 0.2)), ar=(-7, -9, -20), al=(-7, -9, -20), er=(1, -0.5, 0), el=(1, -0.5, 0),
                fr=(-1.5, 0, 2.5 * max(0, a)), fl=(-1.5, 0, 2.5 * max(0, -a)))


clip("Detained", 3.0, detained)


# hurt: one hand holds the sore arm, and one leg takes less weight
SORE = dict(al=(-9, 13, -13), el=(1, -0.2, -0.6), ar=(4, 3, -24), er=(0.6, -1, 0))
clip("Hurt_Idle", 2.0, lambda t: add(breathe(dict(SORE, root=(-2, -1, -3.5), hip=(-5, -4, 0), chest=(-12, 3, 5), head=(-3, 5, -4), fr=(2, 0, 0), fl=(3, 6, 0), pl=10), 2.2)(t), head=(0, 0, 3 * wave(t))))


def limping(good, sore, stance_good, stance_sore, lift, dip, lean):
    """The right leg carries the weight; the left one only touches the floor for a moment and the body drops onto it.
    Both feet must have the same speed on the floor: reach / stance is equal."""
    def at(t):
        ry, rz, rp = step(t, good, lift, stance_good, 40)
        ly, lz, lp = step(t + 0.5, sore, lift * 0.45, stance_sore, 18)
        over = math.cos(2 * math.pi * (t - stance_good / 2))        # 1 over the good leg, -1 over the sore one
        drop = max(0, -over) ** 1.5
        swing = -math.cos(2 * math.pi * (t - 0.02))
        return dict(SORE, root=(-1.5 - 1.5 * over, 0, -4 + dip * over), hip=(lean * 0.5 - 3 * drop, -9 * drop + 2, -3 * swing), chest=(lean - 9 * drop, 9 * drop - 2, 5 + 4 * swing),
                    head=(-lean * 0.7 + 5 * drop, 4 - 5 * drop, -3), al=(-9, 13, -13 - 2 * drop), ar=(8 + 7 * drop, 3 + 9 * swing, -21 + 7 * drop),
                    fr=(0, ry, rz), fl=(1, ly, lz), pr=rp, pl=lp + 8, kr=0.15, kl=0.05)
    return at


# speed over the floor = 2 * reach / (stance * seconds), used in IVAnimInstance.cpp
clip("Hurt_Run", 0.44, limping(26, 17, 0.42, 0.275, 13, 3.6, -10))
clip("Hurt_Walk", 0.90, limping(13, 8.5, 0.55, 0.36, 6, 2.6, -8))

# single movements between two states
KNEEL = dict(root=(0, -4, -20), hip=(-8, 0, 0), chest=(-18, 0, 0), head=(-6, 0, 0), ar=(9, 14, -17), al=(9, 14, -17), fr=(2, -16, 1), pr=55, fl=(3, 9, 0), kr=0.3, kl=0.3)
clip("Fall", 0.75, keys((0, add(HIT, root=(0, -2, 2))), (0.22, dict(HIT, root=(0, -9, -8), chest=(22, 0, 8), head=(14, 0, 8), ar=(20, 6, 8), al=(20, 6, 8), fr=(4, 10, 6), fl=(4, 4, 0))),
                        (0.50, add(DOWN, root=(0, 0, -2), hip=(12, 0, 0), chest=(14, 0, 0), head=(16, 0, 0), ar=(6, -6, 4), al=(6, -6, 4), fr=(0, 4, 12), fl=(0, 2, 9))), (0.72, add(DOWN, chest=(-8, 0, 0), head=(-8, 0, 0))), (1, DOWN)))
clip("GetUp", 0.7, keys((0, DOWN), (0.35, KNEEL), (0.6, add(KNEEL, root=(0, 3, 8), hip=(-8, 0, 0), fr=(0, 8, 0), pr=-25)), (0.85, add(STAND, root=(0, 0, 1), chest=(5, 0, 0), ar=(3, 0, 3), al=(3, 0, 3))), (1, STAND)))
clip("Freed", 0.9, keys((0, dict(STAND, root=(0, 0, 6), chest=(-7, 0, 0), ar=(-7, -9, -20), al=(-7, -9, -20), fr=(1, 0, 6), fl=(1, 0, 6))), (0.2, dict(STAND, root=(0, 3, -9), hip=(-14, 0, 0), chest=(-10, 0, 0), head=(8, 0, 0), ar=(14, 4, -14), al=(14, 4, -14))),
                         (0.5, dict(STAND, root=(0, 0, 2), chest=(9, 0, 0), head=(7, 0, 0), ar=(17, 2, 16), al=(17, 2, 16), er=(1, -0.3, 0), el=(1, -0.3, 0), pr=12, pl=12)), (0.68, dict(STAND, root=(0, 0, 1), chest=(7, 0, 0), head=(5, 0, 0), ar=(17, 0, 13), al=(17, 0, 13), er=(1, -0.3, 0), el=(1, -0.3, 0))), (1, STAND)))
YES = dict(STAND, ar=(10, 7, 20), al=(10, 7, 20), er=(1, 0, -0.4), el=(1, 0, -0.4), chest=(6, 0, 0), head=(7, 0, 0))
clip("Cheer", 1.0, keys((0, STAND), (0.17, dict(STAND, root=(0, 0, -9), hip=(-10, 0, 0), chest=(-8, 0, 0), head=(4, 0, 0), ar=(8, 0, -14), al=(8, 0, -14), kr=0.35, kl=0.35)), (0.38, dict(YES, root=(0, 0, 13), fr=(4, -4, 16), fl=(4, -9, 18), pr=35, pl=45)),
                         (0.56, dict(YES, root=(0, 0, -6), ar=(9, 9, 12), al=(9, 9, 12), kr=0.35, kl=0.35)), (0.72, dict(YES, root=(0, 0, 1))), (1, STAND)))
clip("Look", 2.6, keys((0, STAND), (0.18, add(STAND, head=(0, 0, 38), chest=(0, 0, 12), root=(-1, 0, 0))), (0.36, add(STAND, head=(2, 4, 40), chest=(0, 0, 12), root=(-1, 0, 0))),
                        (0.58, add(STAND, head=(0, 0, -38), chest=(-2, 0, -12), root=(1, 0, 0), al=(-4, 10, 28), el=(0.3, 0.8, -0.3))), (0.78, add(STAND, head=(3, -4, -42), chest=(-2, 0, -12), root=(1, 0, 0), al=(-4, 10, 29), el=(0.3, 0.8, -0.3))), (1, STAND)))


# ------------------------------------------------------------------ the three students
def straps(swing):
    """The scholar runs holding the straps of the school bag."""
    return dict(ar=(-4, 9, -8 + swing), al=(-4, 9, -8 - swing), er=(1, -0.2, -0.5), el=(1, -0.2, -0.5))


def flutter(swing):
    """The monitor runs lightly, hands low and out to the sides."""
    return dict(ar=(15, -3 + 5 * swing, -18 + 2 * swing), al=(15, -3 - 5 * swing, -18 - 2 * swing), er=(0.3, -1, 0.2), el=(0.3, -1, 0.2), hr=(0, 35, 0), hl=(0, 35, 0))


clip("Scholar_Run", 0.36, gait(23, 14, 0.36, 5.5, dict(hip=(-7, 0, 0), chest=(-9, 0, 0), head=(6, 0, 0)), straps, twist=5, low=-2.5, toe=45))
clip("Athlete_Run", 0.36, gait(23, 20, 0.36, 7, dict(hip=(-13, 0, 0), chest=(-6, 0, 0), head=(8, 0, 0)), bent_arms(16, 6, -13, 4), low=-3, twist=14, toe=60))
clip("Monitor_Run", 0.36, gait(23, 16, 0.36, 6.5, dict(hip=(-6, 0, 0), chest=(-3, 0, 0), head=(3, 0, 0)), flutter, twist=9, low=-2, toe=50))

GLASSES = dict(STAND, ar=(2, 17, 14), er=(1, 0.2, -0.8), head=(-5, 0, 0), chest=(-2, 0, 0), hr=(20, 0, 0))
PUMP = dict(STAND, ar=(8, 8, 16), er=(1, 0.2, -0.6), al=(6, 2, -16), chest=(5, 0, -8), head=(5, 0, 0), root=(0, 0, 2))
CHEER = dict(STAND, ar=(12, 9, 21), al=(12, 9, 21), er=(1, 0, -0.4), el=(1, 0, -0.4), chest=(4, 0, 0), head=(5, 0, 0))
clip("Scholar_Ability", 0.9, keys((0, STAND), (0.3, GLASSES), (0.45, add(GLASSES, ar=(0, 1, 2), head=(6, 0, 0))), (0.7, GLASSES), (1, STAND)))
clip("Athlete_Ability", 0.7, keys((0, STAND), (0.25, dict(STAND, root=(0, 0, -5), ar=(5, 8, -10), chest=(-8, 0, 8))), (0.5, PUMP), (0.75, PUMP), (1, STAND)))
clip("Monitor_Ability", 0.9, keys((0, STAND), (0.25, CHEER), (0.4, add(CHEER, ar=(0, 0, -7), al=(0, 0, -7))), (0.55, CHEER), (0.75, CHEER), (1, STAND)))

# menu and lobby: longer idles with a little character
clip("Scholar_Menu", 5.0, lambda t: add(keys((0, STAND), (0.45, STAND), (0.55, GLASSES), (0.60, add(GLASSES, ar=(0, 1, 2), head=(5, 0, 0))), (0.68, GLASSES), (0.8, STAND), (1, STAND))(t), chest=(0.9 * wave(t, 2), 0, 0), head=(0, 3 * wave(t), 5 * wave(t, 1, 0.1))))


def bouncing(t):
    k = abs(wave(t, 2))
    s = wave(t, 2)
    return dict(root=(0, 0, -3 + 4 * k), chest=(-3, 0, 6 * s), head=(2, 3 * wave(t), 0), ar=(4, 12 + 5 * s, -6 + 4 * s), al=(4, 12 - 5 * s, -6 - 4 * s), er=(0.6, -0.8, -0.5), el=(0.6, -0.8, -0.5),
                fr=(2, 0, max(0, 5 * s)), fl=(2, 0, max(0, -5 * s)), pr=22 * max(0, s), pl=22 * max(0, -s))


clip("Athlete_Menu", 2.4, bouncing)


def waving(t):
    k = min(1, max(0, 6 * (0.5 - abs(t - 0.45)) - 1.1))
    k = k * k * (3 - 2 * k)
    up = dict(STAND, ar=(17 + 4 * wave(t, 8), 8, 17), er=(1, 0, -0.6), head=(3, -7, 0), chest=(1, -2, 0))
    return add(mix(STAND, up, k), root=(1.2 * wave(t), 0, 0), hip=(0, 1.5 * wave(t), 0), chest=(0.8 * wave(t, 2), 0, 0))


clip("Monitor_Menu", 4.0, waving)

# ------------------------------------------------------------------ the teacher: ruler right, record book left
BOOK = dict(al=(-2, 13, -13), el=(1, -0.4, -0.7), hl=(0, 0, 0))
T_STAND = dict(BOOK, ar=(9, 4, -24), aim=(0.15, 1, -0.55), chest=(2, 0, 0), fr=(3, 1, 0), fl=(3, -1, 0))


def looming(t):
    side = wave(t)
    return add(breathe(T_STAND, 1.2, 2)(t), root=(1.4 * side, 0, 0), hip=(0, 1.6 * side, 2 * side), chest=(0, -2 * side, 0), head=(0, 0, 7 * wave(t, 1, -0.12)), aim=(0, 0, 0.12 * wave(t, 2)))


clip("Teacher_Idle", 5.2, looming)


def march(size, up=-18):
    return lambda s: dict(BOOK, ar=(8, 4 + size * s, up + 0.3 * size * s), er=(0.6, -1, 0), aim=(0.15, 1, -0.35 + 0.3 * s))


clip("Teacher_Walk", 0.8, gait(14, 7, 0.55, 1.8, dict(chest=(2, 0, 0)), march(8, -22), low=-1.2, twist=7))
clip("Teacher_Run", 0.40, gait(25, 16, 0.38, 6, dict(hip=(-10, 0, 0), chest=(-6, 0, 0), head=(4, 0, 0)), march(13), low=-2.5, twist=10, toe=50))
UPWARD = dict(BOOK, root=(0, -3, 1), hip=(4, 0, 0), chest=(12, 0, 14), head=(-2, 0, -6), ar=(18, -3, 20), er=(1, -0.5, 0), aim=(0.55, -0.75, 0.9), fr=(3, -7, 0), fl=(3, 5, 2))
DOWNWARD = dict(BOOK, root=(0, 7, -9), hip=(-16, 0, 0), chest=(-24, 0, -16), head=(8, 0, 6), ar=(1, 27, -6), er=(1, -0.3, 0), aim=(0, 1, -0.45), fr=(3, -14, 0), pr=25, fl=(3, 14, 0))
# the rule decides the hit 0.35 s after the click: 0.35 / 1.0 is where the ruler comes down
clip("Attack", 1.0, keys((0, T_STAND), (0.20, UPWARD), (0.27, add(UPWARD, chest=(3, 0, 3), ar=(0, -2, 1), aim=(0, -0.2, -0.1))), (0.36, DOWNWARD), (0.45, add(DOWNWARD, root=(0, 0, -1), chest=(-3, 0, 0))), (0.62, DOWNWARD), (1, T_STAND)))
# held up while the attack charges; only the upper body is used, so the teacher can keep walking
clip("Charge", 0.8, lambda t: add(UPWARD, chest=(4 + wave(t), 0, 4), ar=(0.4 * wave(t, 4), -3, 1 + 0.5 * wave(t, 4, 0.25)), aim=(0, -0.35 + 0.04 * wave(t, 4), 0)))
WHISTLE = dict(T_STAND, al=(3, 19, 4), el=(1, 0, -0.8), ar=(18, 6, 19), er=(1, 0, -0.5), aim=(0.35, 0.1, 1), chest=(5, 0, 0), head=(-4, 0, 0))
clip("RollCall", 1.2, keys((0, T_STAND), (0.22, WHISTLE), (0.4, add(WHISTLE, ar=(4, 0, -4), head=(0, 0, 14))), (0.58, add(WHISTLE, head=(0, 0, -14))), (0.78, WHISTLE), (1, T_STAND)))
POINT = dict(T_STAND, ar=(1, 28, 2), er=(1, -0.2, -0.4), aim=(0, 1, 0.12), chest=(-8, 0, -14), hip=(-5, 0, 0), root=(0, 4, -3), head=(6, 0, 10), fl=(3, 9, 0), fr=(3, -6, 0))
clip("NoRunning", 0.9, keys((0, T_STAND), (0.2, dict(T_STAND, ar=(6, 2, -2), chest=(4, 0, 10), root=(0, -2, 0))), (0.36, POINT), (0.5, add(POINT, ar=(0, -2, 3))), (0.62, POINT), (0.75, POINT), (1, T_STAND)))
clip("Grab", 0.6, keys((0, dict(T_STAND, root=(0, 2, -14), hip=(-20, 0, 0), chest=(-18, 0, -12), ar=(5, 18, -16), aim=(0.6, 1, -0.3))), (0.35, dict(T_STAND, root=(0, 2, -15), hip=(-20, 0, 0), chest=(-20, 0, -12), ar=(3, 18, -18))), (1, T_STAND)))
clip("Carry", 1.0, lambda t: dict(BOOK, ar=(13, 13, -13 + 0.6 * wave(t)), er=(1, -0.6, 0.1), chest=(3, 5, 0), head=(0, -3, 0)))


def stunned(t):
    a, b = wave(t), wave(t, 1, 0.25)
    return dict(BOOK, al=(12, 4, -18), root=(3 * a, 2 * b, -5), hip=(4 * b, 4 * a, 0), chest=(-6 + 5 * b, 6 * a, 0), head=(9 * b, 16 * a, 6 * a), ar=(12, 5, -19), aim=(0.5, 1, -0.6 + 0.2 * a), fr=(5, 0, 0), fl=(5, 0, 0), kr=0.4, kl=0.4)


clip("Stunned", 1.4, stunned)


def tapping(t):
    """Menu: tapping the ruler and one foot, waiting for somebody to make a noise."""
    beat = abs(wave(t, 2))
    return add(T_STAND, ar=(-2, 9, 9), aim=(-0.4, -0.35, 0.75 + 0.35 * beat), pr=-16 * beat, chest=(1, 0, 0), head=(-2 * beat, 2 * wave(t), 9 * wave(t)))


clip("Teacher_Menu", 3.2, tapping)


# a hit costs the teacher 2.5 s: wiping the ruler on the sleeve and looking pleased. The swing itself covers the first 0.65 s
WIPE = dict(T_STAND, al=(1, 15, -13), el=(1, -0.2, -0.6), ar=(3, 21, 0), er=(1, -0.3, -0.5), aim=(-0.75, 0.55, 0.5), chest=(-2, 0, 4), head=(-8, 0, -6))


def wiping(t):
    k = min(1, t / 0.2, (1 - t) / 0.14)
    k = k * k * (3 - 2 * k)
    stroke = wave(t, 5)
    return add(mix(T_STAND, add(WIPE, ar=(2.5 * stroke, 0, 1.5 * stroke), al=(1.5 * stroke, 0, 0), chest=(0, 0, 2 * stroke)), k), head=(6 * max(0, wave(t, 1, -0.45)), 5 * k * wave(t, 2), 0), root=(0, 0, 0.5 * wave(t, 5)))


clip("Teacher_Wipe", 2.5, wiping)
clip("Teacher_Look", 3.0, keys((0, T_STAND), (0.16, add(T_STAND, head=(-2, 0, 36), chest=(0, 0, 14))), (0.34, add(T_STAND, head=(-4, 5, 40), chest=(0, 0, 14))), (0.55, add(T_STAND, head=(-2, 0, -36), chest=(0, 0, -14))),
                                (0.68, add(T_STAND, head=(-4, -5, -40), chest=(0, 0, -14), ar=(-3, 9, 8), aim=(-0.4, -0.3, 1.2))), (0.76, add(T_STAND, head=(-4, -5, -38), chest=(0, 0, -14), ar=(-3, 9, 6), aim=(-0.4, 0, 0.9))), (1, T_STAND)))
clip("Place", 0.7, keys((0, dict(T_STAND, ar=(13, 13, -13), aim=(0, 0, 0.01))), (0.32, dict(T_STAND, root=(0, 5, -9), hip=(-16, 0, 0), chest=(-14, 0, -10), head=(8, 0, 4), ar=(4, 25, -8), aim=(0.3, 1, 0), fr=(3, -9, 0), pr=18, fl=(3, 9, 0))),
                         (0.6, dict(T_STAND, root=(0, 1, 0), chest=(6, 0, 4), head=(4, 0, 0))), (1, T_STAND)))
KICK_READY = dict(T_STAND, root=(2, -3, -4), hip=(-6, 0, 0), chest=(-4, 0, -8), fr=(3, -18, 10), pr=45, fl=(1, 0, 0), ar=(15, 8, -12), al=(6, 12, -10))
KICK_OUT = dict(T_STAND, root=(2, 1, -1), hip=(12, 0, 0), chest=(10, 0, 8), head=(-8, 0, 0), fr=(1, 27, 20), pr=-30, fl=(1, 0, 0), ar=(15, -6, -10), al=(4, 14, -8))
clip("Kick", 0.9, keys((0, dict(T_STAND)), (0.3, KICK_READY), (0.44, KICK_OUT), (0.55, add(KICK_OUT, fr=(0, -2, -2))), (0.8, dict(T_STAND, root=(0, 0, -2))), (1, dict(T_STAND))))


# ------------------------------------------------------------------ opening scene, one camera turn long (StudentIntroSeconds, TeacherIntroSeconds)
SCARED = dict(root=(0, -1, -7), hip=(-7, 0, 0), chest=(-9, 0, 0), head=(-3, 0, 0), ar=(-7, 13, -8), al=(-7, 13, -6), er=(0.9, -0.5, -0.9), el=(0.9, -0.5, -0.9), fr=(-2, 0, 0), fl=(-2, 0, 0), kr=-0.12, kl=-0.12)
GLANCES = keys((0, {}), (0.09, dict(head=(0, 0, 46), chest=(0, 0, 14))), (0.20, dict(head=(2, 4, 50), chest=(0, 0, 15))), (0.29, dict(head=(0, 0, -46), chest=(0, 0, -14))), (0.41, dict(head=(2, -4, -50), chest=(0, 0, -15))),
               (0.49, dict(head=(0, 0, 44), chest=(0, 0, 15))), (0.57, dict(head=(1, 3, 48), chest=(0, 0, 15))), (0.65, dict(head=(0, 0, -48), chest=(0, 0, -16))), (0.76, dict(head=(2, -4, -50), chest=(0, 0, -15))), (0.86, dict(head=(6, 0, 20), chest=(0, 0, 4))), (1, {}))


def trembling(t):
    """Hunched, hands together at the chest, looking over one shoulder and then the other."""
    look = GLANCES(t)
    turn = look.get("chest", (0, 0, 0))[2] / 15
    shake = wave(t, 45)
    k = min(1, (1 - t) / 0.08)      # ready to run at the end
    return mix(STAND, add(SCARED, head=np.array(look["head"]) + (0, 0.5 * shake, 0), chest=np.array(look["chest"]) + (0.7 * wave(t, 6), 0.4 * shake, 0), root=(1.8 * turn, 0, 0.7 * wave(t, 6)), hip=(0, 0, 4 * turn), ar=(0.35 * shake, 0, 0.3 * shake), al=(0.35 * shake, 0, -0.3 * shake)), k)


clip("Intro", 4.5, trembling)

# the record book is hidden meanwhile: the ruler lands on the open left hand
PALM = dict(T_STAND, al=(-9, 17, -13), el=(1, -0.5, -0.8), hl=(0, 70, 0), ar=(3, 13, -9), er=(1, -0.6, -0.3), aim=(-1, 0.55, -0.06), chest=(1, 0, 3), head=(-3, 0, 0))
RAISED = add(PALM, ar=(3, -1, 5), aim=(0.45, -0.2, 0.95), chest=(2, 0, -4), al=(0, 0, 1))
SWING_AT = 5.0 / 7


def threatening(t):
    """Slap, slap, slap on the palm; then a long cut from the top to the bottom."""
    if t >= SWING_AT:
        return SWING((t - SWING_AT) / (1 - SWING_AT))
    beats = 6
    u = t / SWING_AT * beats
    beat = u % 1
    up = 1 - min(1, beat / 0.12) if beat < 0.12 else 0      # already on the way down when a beat starts
    if beat > 0.30:
        k = min(1, (beat - 0.30) / 0.45)
        up = k * k * (3 - 2 * k)
    hit = max(0, 1 - abs(beat - 0.14) / 0.12)
    pose = mix(PALM, RAISED, up)
    slow = u / beats
    return add(pose, al=(0, 0, -2.2 * hit), ar=(0, 0, -1.5 * hit), head=(-1.5 * hit, 3 * wave(slow, 1.5), 14 * wave(slow, 1.5)), root=(1.2 * wave(slow, 1.5), 0, -0.4 * hit), pr=0)


HIGH = dict(UPWARD, al=(9, 9, -16), hl=(0, 0, 0), ar=(12, -3, 24), aim=(0.15, -0.8, 0.9), chest=(15, 0, 8), root=(0, -4, 2))
LOW = dict(DOWNWARD, al=(13, -4, -15), hl=(0, 0, 0), aim=(0, 1, -0.7), chest=(-26, 0, -12))
SWING = keys((0, RAISED), (0.20, HIGH), (0.31, add(HIGH, chest=(3, 0, 2), ar=(0, -2, 1))), (0.375, LOW), (0.43, add(LOW, root=(0, 0, -1), chest=(-3, 0, 0))), (0.60, LOW), (0.86, T_STAND), (1, T_STAND))
clip("Teacher_Intro", 7.0, threatening)


# ------------------------------------------------------------------ the last student is caught (FIVFinisher: 7.3 s, both start together, 105 cm apart)
# The times in seconds are shared with IVCameraManager.cpp and the sounds in IVMatchHUD.cpp.
FINISHER = 7.3
HAND_HIT, HEAD_HIT = 4.15, 5.55


def timed(seconds, *frames):
    return keys(*((t / seconds, p) for t, p in frames))


def on_forearm(pose, side, along=3.0):
    """The other hand holds this wrist."""
    other = "l" if side == "r" else "r"
    rot, pos = solve(pose)
    pose = dict(pose)
    wrist = pos["hand_" + side] + unit(pos["lowerarm_" + side] - pos["hand_" + side]) * along
    pose["a" + other] = reach(pose, other, wrist - np.array([0, 0, 2.0]))
    pose["e" + other] = np.array([0.8, -0.2, -0.8])
    return pose


T_GLARE = dict(T_STAND, hip=(2, 0, 0), chest=(-4, 0, 3), head=(-16, 0, 0), ar=(10, 5, -23), aim=(0.1, 1, -0.7))
T_POINT = dict(T_STAND, ar=(1, 20, 1), er=(1, -0.2, -0.4), aim=(-0.12, 1, -0.22), chest=(-9, 0, -14), hip=(-5, 0, 0), root=(0, 4, -3), head=(-4, 0, 9), fl=(3, 9, 0), fr=(3, -6, 0))
T_RAISE = dict(T_STAND, ar=(6, 8, 18), er=(1, -0.3, -0.2), aim=(0.1, -0.1, 1), chest=(5, 0, 4), hip=(-3, 0, 0), root=(0, 3, -2), head=(-10, 0, 0), fl=(3, 9, 0), fr=(3, -6, 0))
T_SLAP = dict(T_STAND, ar=(-3, 25, -13), er=(1, -0.3, 0), aim=(-0.12, 1, -0.42), chest=(-20, 0, -12), hip=(-12, 0, 0), root=(0, 6, -7), head=(4, 0, 6), fl=(3, 13, 0), fr=(3, -12, 0), pr=22)
T_WIND = dict(T_STAND, ar=(-6, 17, -6), er=(1, -0.2, 0), aim=(-1, 0.5, 0.1), chest=(-6, 0, 22), hip=(-4, 0, 8), root=(0, 0, -8), head=(-4, 0, -22), fl=(4, 6, 0), fr=(3, -5, 0), kr=0.3, kl=0.3)
T_WHIRL = dict(T_STAND, ar=(22, 8, 2), er=(0.4, -1, 0), aim=(1, 0.25, 0.1), al=(20, 3, -2), el=(0.4, -1, 0), chest=(3, 0, 10), root=(0, 0, 4), head=(0, 0, -16), fl=(-3, 0, 0), pl=30, fr=(5, -8, 14), pr=40)
T_CUT = dict(T_STAND, ar=(0, 27, 0), er=(1, -0.3, 0), aim=(-0.45, 1, -0.16), al=(14, -4, -12), el=(0.5, -1, 0), chest=(-12, 0, -24), hip=(-9, 0, -8), root=(0, 6, -7), head=(3, 0, 18), fr=(3, 12, 0), fl=(4, -14, 0), pl=24)
T_AWAY = dict(T_STAND, ar=(-12, 11, -17), er=(1, -0.2, -0.2), aim=(-0.75, -0.8, -0.25), head=(-3, 0, 0), chest=(1, 0, -5))


def spun(pose, degrees):
    return dict(pose, turn=degrees)


T_FINISH = timed(FINISHER, (0, T_STAND), (0.35, T_STAND), (0.8, T_GLARE), (1.45, add(T_GLARE, head=(-3, 0, 3), chest=(-2, 0, 0))), (1.62, dict(T_GLARE, ar=(8, 2, -6), chest=(3, 0, 9), aim=(0.1, 0.6, 0.5))), (1.84, T_POINT), (1.92, add(T_POINT, ar=(0, -2, 1))),
                 (2.05, T_POINT), (3.45, add(T_POINT, ar=(0, 0, 1), head=(-3, 0, 0))), (3.85, T_RAISE), (4.02, add(T_RAISE, ar=(0, -3, 2), chest=(3, 0, 0), aim=(0, -0.3, 0))), (HAND_HIT, T_SLAP), (HAND_HIT + 0.13, add(T_SLAP, ar=(0, 0, -0.5))),
                 (4.42, add(T_SLAP, ar=(0, -2, 7), chest=(6, 0, 3))), (4.62, spun(T_WIND, 14)), (4.90, spun(T_WHIRL, -95)), (5.16, spun(T_WHIRL, -215)), (5.38, spun(add(T_WHIRL, ar=(0, -4, 6), fr=(0, 12, -9)), -312)), (HEAD_HIT, spun(T_CUT, -360)), (HEAD_HIT + 0.14, spun(add(T_CUT, chest=(0, 0, -1)), -360)),
                 (5.90, spun(add(T_CUT, ar=(-10, -4, 0), aim=(-0.6, -0.3, 0), chest=(0, 0, -12)), -360)), (6.25, spun(T_STAND, -366)), (6.50, spun(add(T_STAND, fr=(0, 0, 5), fl=(0, 4, 0), root=(0, 0, 1)), -450)), (6.78, spun(add(T_STAND, root=(0, 0, -1)), -540)), (7.05, spun(T_AWAY, -540)), (FINISHER, spun(add(T_AWAY, head=(-3, 0, 0)), -540)))
clip("Teacher_Finisher", FINISHER, lambda t: T_FINISH(t))

S_COWER = add(DOWN, root=(0, -2, 0), hip=(4, 0, 0), chest=(6, 0, 0), head=(26, 0, 0), ar=(1, -5, 2), al=(1, -5, 2))
S_PLEAD = dict(DOWN, root=(0, -6, -33), hip=(8, 0, 0), chest=(-4, 0, 5), head=(18, 0, 0), ar=(-7, 25, -8), er=(0.7, -0.1, -0.9), hr=(0, 80, 0), al=(-4, 20, -8), el=(0.8, -0.2, -0.8))
S_STUNG = add(S_PLEAD, chest=(-13, 0, 4), hip=(-4, 0, 0), ar=(2, -1, -13), al=(2, -3, -8), head=(-14, 0, 0))
S_HURT = dict(DOWN, root=(0, -7, -33), hip=(4, 0, 0), chest=(-8, 0, 0), head=(12, 0, 6), ar=(-7, 13, -9), al=(-7, 14, -11), er=(0.9, -0.5, -0.9), el=(0.9, -0.5, -0.9))
S_STRUCK = add(S_HURT, chest=(0, -18, -8), hip=(0, -8, 0), head=(-6, -26, -30), ar=(9, 2, 4), al=(9, 2, 4), root=(-2, 0, 0))
S_LYING = dict(root=(-6, -6, -34), hip=(0, -84, -10), chest=(-10, -8, 0), head=(-4, -12, 0), al=(-3, 17, -14), ar=(-9, 22, 2), el=(1, -0.3, 0), er=(0.2, -1, 0), fl=(20, 14, 9), fr=(-36, 22, 6), pr=20, pl=20, kr=0.3, kl=0.3)
S_FINISH = timed(FINISHER, (0, DOWN), (0.3, DOWN), (0.9, S_COWER), (1.7, S_COWER), (1.9, add(S_COWER, root=(0, -3, 0), chest=(5, 0, 0), ar=(5, 6, 6), al=(5, 6, 6))), (2.3, S_COWER), (2.65, S_PLEAD), (4.09, add(S_PLEAD, ar=(0, 1, 1))), (HAND_HIT + 0.02, S_STUNG), (HAND_HIT + 0.13, add(S_STUNG, ar=(0, 0, -1))),
                 (4.55, S_HURT), (HEAD_HIT - 0.06, add(S_HURT, head=(4, 0, 0))), (HEAD_HIT + 0.03, S_STRUCK), (HEAD_HIT + 0.14, add(S_STRUCK, head=(0, -3, -2))), (5.95, add(S_STRUCK, chest=(4, 14, 6), hip=(0, 6, 0), head=(6, 20, 20))), (6.20, add(S_STRUCK, chest=(0, -6, 0), hip=(0, -14, 0), head=(2, 0, 10))),
                 (6.48, S_LYING), (6.58, add(S_LYING, root=(0, 0, 2.5), chest=(0, 5, 0), head=(0, 6, 0))), (6.72, S_LYING), (FINISHER, S_LYING))


def begging(t):
    s = t * FINISHER
    pose = S_FINISH(t)
    shake = wave(s, 9)
    fear = smooth(0.4, 0.9, s) * (1 - smooth(5.4, 5.5, s))
    no = smooth(2.45, 2.75, s) * (1 - smooth(3.95, 4.1, s))
    pose = add(pose, head=(0, 0, 25 * no * wave(s, 1.9)), chest=(0.5 * fear * shake, 0, 3 * no * wave(s, 1.9, -0.06)), ar=(0, 0.3 * fear * shake, 0.5 * fear * shake))
    hold = smooth(2.45, 2.7, s) * (1 - smooth(4.25, 4.5, s))
    return mix(pose, on_forearm(pose, "r"), hold) if hold > 0 else pose


clip("Finisher", FINISHER, begging)

# ------------------------------------------------------------------ out of time on the red chair (ChairCollapseSeconds): faints, slides off and ends up on the floor with the head on the seat
# The feet start on the seat, whose top is at height 0; its front edge is 26 cm ahead and the floor 54 cm down.
COLLAPSE = 4.5
STIFF = dict(root=(0, 0, -0.6), chest=(-2, 0, 0), head=(9, 0, 0), ar=(-7, -9, -20), al=(-7, -9, -20), er=(1, -0.5, 0), el=(1, -0.5, 0), fr=(-1.5, 0, 0), fl=(-1.5, 0, 0))
REEL = dict(root=(0, 0, -5), chest=(4, 0, 0), head=(6, 0, 0), ar=(17, 4, -6), al=(17, 4, -6), er=(0.6, -1, 0), el=(0.6, -1, 0), kr=0.3, kl=0.3)
SLUMP = dict(root=(-1, 31, -74), hip=(0, -7, 78), chest=(13, 0, 0), head=(56, 0, 0), fr=(17, 45, -53), fl=(-33, 56, -53), pr=20, pl=35, kr=0.2, kl=0.2, er=(1, -0.2, 0.3), el=(0.6, 0.2, -0.5))
SLUMP["ar"], SLUMP["al"] = reach(SLUMP, "r", (-25, 4, 5)), reach(SLUMP, "l", (-20, 62, -48))
C_FALL = timed(COLLAPSE, (0, dict(STIFF, chest=(-7, 0, 0), head=(-15, 0, 0))), (0.16, STIFF), (0.5, STIFF), (0.72, add(REEL, root=(-4, 0, 0), hip=(0, -8, 0), chest=(0, -9, 0), head=(0, -14, 0))), (0.98, add(REEL, root=(4, 2, -1), hip=(0, 9, 0), chest=(0, 10, 0), head=(-8, 16, 0))),
               (1.22, add(REEL, root=(-4, 2, -2), hip=(4, -9, 0), chest=(6, -8, 0), head=(8, -16, 0))), (1.42, add(REEL, root=(0, 3, -8), hip=(6, 0, 0), chest=(4, 4, 0), head=(16, 6, 0), ar=(-3, 6, -4), al=(-3, 6, -4))),
               (1.66, dict(REEL, root=(0, 22, -34), hip=(14, 0, 14), chest=(-6, 0, 0), head=(-4, 0, 0), ar=(12, -6, 8), al=(12, -6, 8), fr=(2, 40, -30), fl=(2, 44, -26), pr=-10, pl=-10)),
               (1.92, dict(REEL, root=(0, 36, -81), hip=(4, 0, 46), chest=(-18, 0, 0), head=(-16, 0, 0), ar=(9, 6, -12), al=(9, 6, -12), fr=(9, 58, -53), fl=(-14, 64, -53), pr=-20, pl=-10)),
               (2.06, dict(REEL, root=(0, 36, -78), hip=(4, 0, 56), chest=(-10, 0, 0), head=(-6, 4, 0), ar=(9, 6, -10), al=(9, 6, -10), fr=(12, 54, -53), fl=(-20, 62, -53), pr=0, pl=0)),
               (2.28, dict(REEL, root=(0, 36, -81), hip=(0, 0, 66), chest=(-6, 0, 0), head=(-8, 0, 0), ar=(8, 8, -8), al=(8, 6, -14), fr=(15, 50, -53), fl=(-28, 60, -53), pr=10, pl=20)),
               (2.60, SLUMP), (2.70, add(SLUMP, chest=(-5, 0, 0), head=(-7, 0, 0))), (2.82, SLUMP), (COLLAPSE, SLUMP))


def fainting(t):
    s = t * COLLAPSE
    fear = smooth(0.1, 0.2, s) * (1 - smooth(0.5, 0.6, s))
    limp = smooth(3.0, 3.3, s) * (1 - smooth(4.2, 4.5, s))      # still breathing
    return add(C_FALL(t), chest=(0.8 * limp * wave(s, 0.8), 0.5 * fear * wave(s, 11), 0), root=(0.3 * fear * wave(s, 11), 0, 0))


clip("Collapse", COLLAPSE, fainting)


if __name__ == "__main__":
    ONLY = [n for n in sys.argv[1:] if n in CLIPS]      # moves.py ClimbOver PushOver: just these
    CLIPS = {n: CLIPS[n] for n in ONLY} if ONLY else CLIPS
    os.makedirs(OUT, exist_ok=True)
    for old in os.listdir(OUT):
        os.remove(f"{OUT}/{old}")
    for name, (frames, fn) in CLIPS.items():
        rotations, pelvis, last = [], [], {}
        for f in range(frames + 1):
            rot, pos = solve(fn(f / frames))
            pelvis += [round(float(x), 4) for x in pos["pelvis"]]
            for b in DRIVEN:
                q = quat(rot[b])
                if b in last and q.dot(last[b]) < 0:
                    q = -q
                last[b] = q
                rotations += [round(float(x), 6) for x in q]
        if not np.isfinite(rotations).all():
            raise SystemExit("ANIM bad numbers in " + name)
        json.dump(dict(name=name, fps=FPS, frames=frames, bones=DRIVEN, rotations=rotations, pelvis=pelvis), open(f"{OUT}/{name}.json", "w"))
    print(f"ANIM MOVES DONE {len(CLIPS)}")
