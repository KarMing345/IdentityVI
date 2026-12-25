"""
Anime-style school characters built around the UE mannequin skeleton, so all its animations keep working.
Mesh space: +X = the character's left, +Y = forward, Z up. Bone positions are SKM_Manny's reference pose.
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *

SHOULDER, ELBOW, WRIST, KNUCKLE = (18.5, -2.5, 143), (35, -1.9, 121), (47.8, 15.7, 104.5), (51.2, 21, 99)
HEAD = np.array([0, 2.0, 182.0])
RADII = np.array([16.5, 15.5, 18.0])
B = {n: {n: 1.0} for n in ("pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05", "neck_01", "neck_02", "head", "clavicle_l", "upperarm_l", "lowerarm_l", "hand_l",
                           "thigh_l", "calf_l", "foot_l", "ball_l")}


def shade(c, k):
    return tuple(x * k for x in c)


def spine(z):
    """Smooth weights up the torso."""
    marks = [(88, "pelvis"), (97, "pelvis"), (101, "spine_01"), (108, "spine_02"), (115, "spine_03"), (126, "spine_04"), (141, "spine_05"), (200, "spine_05")]
    for (z0, a), (z1, b) in zip(marks, marks[1:]):
        if z <= z1:
            return blend(B[a], B[b], max(0, min(1, (z - z0) / (z1 - z0))))
    return B["spine_05"]


def torso(rings, mat, color, seg=24, power=0.85):
    """rings: (z, centre y, half width, half depth)"""
    p = loft([(0, y, z, rx, ry) for z, y, rx, ry in rings], mat, color, seg, 4, up=(0, 1, 0), power=power)
    p.w = [spine(v[2]) for v in p.v]
    return p


def on_head(x, z, lift=0.0):
    """Point on the front of the head at offset (x, z) from its centre."""
    k = max(0, 1 - (x / RADII[0]) ** 2 - (z / RADII[2]) ** 2)
    return HEAD + (x, RADII[1] * math.sqrt(k) + lift, z)


def rigid(parts, bone="head"):
    out = [p for p in _flat(parts)]
    for p in out:
        p.w = [{bone: 1.0}] * len(p.v)
    return out


def linear(rgb):
    """sRGB 0-255 to the linear colour the materials use; must match paint.ps1."""
    return tuple(((c / 255 + 0.055) / 1.055) ** 2.4 for c in rgb)


def head(name, skin):
    """Smooth skull with a small chin; eyes and mouth are painted on by paint.ps1 and projected from the front."""
    skull = ellipsoid(*HEAD, *RADII, f"Face{name}", WHITE, 48, 34)
    for v in skull.v:
        d = (HEAD[2] - v[2]) / RADII[2]
        front = v[1] > HEAD[1]
        if d > 0:
            v[0] *= 1 - 0.36 * d ** 2.2
            v[1] += (1.6 * d if front else 3.0 * d * d)
        if front:
            x, z = v[0], v[2] - HEAD[2]
            v[1] += 1.0 * math.exp(-(x / 2.0) ** 2 - ((z + 7.4) / 2.6) ** 2)       # tip of the nose
            v[1] -= 0.8 * math.exp(-((abs(x) - 6.4) / 3.2) ** 2 - ((z + 2.5) / 3.6) ** 2)      # eye sockets
    # the back of the head uses the plain skin at the edge of the picture
    skull.uv = [(0.5 + (v[0] / 34 if v[1] > HEAD[1] - 1 else math.copysign(0.495, v[0])), 0.5 - (v[2] - HEAD[2]) / 38) for v in skull.v]
    skull.ao = False
    ears = [ellipsoid(s * 16.0, 1, 178.5, 1.6, 3.0, 4.2, "Skin", shade(skin, 0.95), 12, 8) for s in (-1, 1)]
    return rigid([skull] + ears)

def neck(skin):
    p = loft([(0, -1.5, 146, 5.6, 5.4), (0, -0.6, 156, 4.6, 4.6), (0, 0.6, 168, 5.2, 5.2)], "Skin", shade(skin, 0.75), 14, 3, up=(0, 1, 0),
             weights=[B["spine_05"], blend(B["neck_01"], B["neck_02"], 0.5), B["head"]])
    return p


def arm(sleeve, skin, cuff, mat="Cloth", loose=1.0, short=False):
    """Left arm; the caller mirrors it."""
    mid = (np.array(ELBOW) + WRIST) / 2
    U, F, H = B["upperarm_l"], B["lowerarm_l"], B["hand_l"]
    s = np.array(SHOULDER)
    e = np.array(ELBOW)
    w = np.array(WRIST)
    pts = [(*(s + (-8, 0.6, -2.5)), 3.6, 5.0), (*(s + (-1, 0, 0)), 5.9, 6.4), (*(s * 0.5 + e * 0.5), 4.9, 5.0), (*(e * 0.88 + s * 0.12), 4.5, 4.6), (*e, 4.5, 4.6), (*(e * 0.86 + w * 0.14), 4.5, 4.6)]
    wts = [blend(B["clavicle_l"], B["spine_05"], 0.4), blend(U, B["clavicle_l"], 0.25), U, blend(U, F, 0.2), blend(U, F, 0.5), blend(U, F, 0.85)]
    if short:
        pts, wts = pts[:3] + [(*(s * 0.3 + e * 0.7), 5.6, 5.6)], wts[:3] + [U]
        parts = [loft([(x, y, z, a * loose, b * loose) for x, y, z, a, b in pts], mat, sleeve, 16, 4, wts)]
        fore = [(*(s * 0.4 + e * 0.6), 3.3, 3.3), (*(e * 0.88 + s * 0.12), 3.2, 3.2), (*e, 3.2, 3.2), (*mid, 3.0, 3.0), (*w, 2.6, 2.6)]
        parts.append(loft(fore, "Skin", skin, 12, 4, [U, blend(U, F, 0.2), blend(U, F, 0.5), F, blend(F, H, 0.5)]))
    else:
        pts += [(*mid, 4.3, 4.3), (*(w * 0.94 + e * 0.06), 4.6, 4.6)]
        wts += [F, blend(F, H, 0.25)]
        parts = [loft([(x, y, z, a * loose, b * loose) for x, y, z, a, b in pts], mat, sleeve, 16, 4, wts)]
        d = (w - e) / np.linalg.norm(w - e)
        parts.append(loft([(*(w - d * 3.4), 4.9 * loose, 4.9 * loose), (*(w - d * 0.4), 5.1 * loose, 5.1 * loose), (*(w + d * 0.3), 3.8, 3.8)], mat, cuff, 16, 2, [F, blend(F, H, 0.4), blend(F, H, 0.5)]))
    # palm, thumb and four slightly bent fingers
    k = np.array(KNUCKLE)
    d = (k - w) / np.linalg.norm(k - w)
    across = np.array((0.5, -0.75, 0.3))
    across -= d * np.dot(across, d)
    across /= np.linalg.norm(across)
    palm = np.cross(across, d)
    palm *= -np.sign(palm[0])       # towards the body
    hand = [loft([(*(w - d * 2.5), 2.3, 2.5), (*(w + d * 2), 2.2, 3.4), (*k, 2.0, 4.1), (*(k + d * 1.6), 1.5, 3.8)], "Skin", skin, 14, 3, up=across)]
    for f, length in ((-2.9, 6.2), (-1.0, 7.4), (1.0, 7.0), (2.9, 5.4)):
        base = k + across * f
        hand.append(loft([(*base, 1.05, 1.05), (*(base + d * length * 0.5 + palm * 0.4), 1.0, 1.0), (*(base + d * length + palm * 1.6), 0.8, 0.8), (*(base + d * (length + 0.9) + palm * 2.0), 0.15, 0.15)], "Skin", skin, 8, 3))
    thumb = w + d * 1.6 - across * 2.6
    hand.append(loft([(*thumb, 1.4, 1.4), (*(thumb + d * 3 - across * 2.2 + palm * 1), 1.2, 1.2), (*(thumb + d * 6 - across * 2.6 + palm * 2), 0.9, 0.9), (*(thumb + d * 7 - across * 2.5 + palm * 2.3), 0.15, 0.15)], "Skin", skin, 8, 3))
    return parts + rigid(hand, "hand_l")

def leg(color, shoe, sock=None, bare=None, radius=1.0, sole=(0.05, 0.04, 0.04), mat="Cloth", knee_patch=None):
    T, C, F, P = B["thigh_l"], B["calf_l"], B["foot_l"], B["pelvis"]
    parts = []
    hip = [(8.2, 1.6, 97, 8.4, 9.4), (9.6, 2.2, 86, 8.0, 8.6), (11, 2.6, 68, 6.8, 7.0)]
    if bare:        # shorts, bare knees, long socks
        parts.append(loft([(x, y, z, a * radius, b * radius) for x, y, z, a, b in hip + [(11.6, 2.6, 58, 7.6, 7.8)]], mat, color, 18, 4, [blend(P, T, 0.5), blend(P, T, 0.85), T, T], up=(0, 1, 0)))
        parts.append(loft([(11.2, 2.6, 66, 4.6, 4.8), (12.0, 2.6, 56, 4.2, 4.4), (12.3, 2.7, 50, 4.3, 4.6), (12.6, 2.2, 42, 4.0, 4.2)], "Skin", bare, 14, 4, [T, blend(T, C, 0.2), blend(T, C, 0.5), C], up=(0, 1, 0)))
        parts.append(loft([(12.4, 2.5, 44.5, 4.9, 5.1), (12.5, 2.3, 42, 4.7, 4.9), (13, 1.2, 30, 4.3, 4.7), (13.7, -0.4, 15, 3.6, 3.8), (14, -0.9, 7, 3.7, 4.0)], "Cloth", sock, 16, 3, [C, C, C, blend(C, F, 0.2), F], up=(0, 1, 0)))
    else:
        pts = hip + [(12, 2.6, 55, 6.0, 6.2), (12.3, 2.7, 50, 5.9, 6.1), (12.6, 2.2, 44, 5.8, 6.0), (13.3, 0.6, 26, 5.4, 5.6), (13.9, -0.4, 11, 5.6, 6.2)]
        parts.append(loft([(x, y, z, a * radius, b * radius) for x, y, z, a, b in pts], mat, color, 18, 4,
                          [blend(P, T, 0.5), blend(P, T, 0.85), T, blend(T, C, 0.15), blend(T, C, 0.5), blend(T, C, 0.85), C, blend(C, F, 0.3)], up=(0, 1, 0)))
        if knee_patch:
            q = box(12.3, 2.7 + 6.0 * radius, 50, 6, 1, 7, "Cloth", knee_patch, 0.4)
            q.w = [blend(T, C, 0.5)] * len(q.v)
            parts.append(q)
    foot = loft([(14, -8.0, 4.2, 1.5, 1.5), (14, -6.5, 4.6, 4.4, 4.4), (14.2, 0, 5.4, 5.0, 5.2), (15, 9, 4.8, 5.4, 4.6), (16, 17, 4.2, 5.6, 4.4), (16.4, 22, 3.8, 4.4, 3.5), (16.5, 24.5, 3.5, 0.8, 0.8)], "Leather", shoe, 18, 3, up=(0, 0, 1))
    foot.v[:, 2] = np.maximum(foot.v[:, 2], 1.0)
    under = loft([(14, -8.6, 1.1, 1.2, 1.1), (14, -7, 1.1, 5.0, 1.2), (14.2, 0, 1.1, 5.3, 1.2), (15, 9, 1.1, 6.0, 1.2), (16, 17, 1.1, 6.2, 1.2), (16.4, 23, 1.1, 4.8, 1.2), (16.5, 25.4, 1.1, 0.8, 1.0)], "Leather", sole, 14, 3, up=(0, 0, 1))
    for p in (foot, under):
        p.w = [blend(F, B["ball_l"], max(0, min(1, (v[1] - 10) / 6))) for v in p.v]
    laces = rigid([box(14.8, 6 + k * 3, 10.4 - k * 0.55, 6, 0.8, 0.7, "Cloth", (0.8, 0.76, 0.66), 0.2) for k in range(3)], "foot_l")
    return parts + [foot, under] + laces


def both(parts):
    parts = list(_flat(parts))
    return parts + [p.mirror_x() for p in parts]


def skirt_weights(v, top, bottom):
    k = max(0, min(1, (top - v[2]) / (top - bottom)))
    side = max(0, min(1, 0.5 + v[0] / 18))
    side = side * side * (3 - 2 * side)
    legs = 0.85 * k ** 0.8
    return {b: x for b, x in (("pelvis", 1 - legs), ("thigh_l", legs * side), ("thigh_r", legs * (1 - side))) if x > 0.001}


def cape(profile, a0, a1, mat, color, cols=40, fold=0.0, folds=8, thick=1.2, lining=None):
    """Open cloth around the body between angles a0 and a1 (0 = front, degrees). profile: (z, rx, ry, centre y)."""
    rows = spline(profile, 5)
    out = []
    for inner in (False, True):
        verts, faces = [], []
        for z, rx, ry, cy in rows:
            t = (rows[0][0] - z) / (rows[0][0] - rows[-1][0])
            for i in range(cols + 1):
                a = math.radians(a0 + (a1 - a0) * i / cols)
                k = 1 + fold * t * math.sin(a * folds)
                verts.append(((rx * k - inner * thick) * math.sin(a), cy + (ry * k - inner * thick) * math.cos(a), z))
        for j in range(len(rows) - 1):
            for i in range(cols):
                a = j * (cols + 1) + i
                f = (a, a + 1, a + cols + 2, a + cols + 1)
                faces.append(f if inner else f[::-1])
        out.append(Part(verts, faces, mat, lining if inner and lining else shade(color, 0.6 if inner else 1), 75, closed=False))
    # orient by the first face: outside must point away from the axis
    for p, want in zip(out, (1, -1)):
        n, _ = corner_normals(p)
        c = p.v[list(p.f[0])].mean(axis=0) - (0, profile[0][3], 0)
        if np.dot(n[0][:2], c[:2]) * want < 0:
            p.f = [f[::-1] for f in p.f]
    return out


def lock(points, r, color, flat=0.6, mat="Hair"):
    """One tapered strand of hair."""
    n = len(points)
    rad = [r * (0.55 + 0.45 * math.sin(math.pi * min(1, 0.25 + i / (n - 1) * 0.6))) if i < n - 1 else 0.15 for i in range(n)]
    return loft([(*p, a, a * flat) for p, a in zip(points, rad)], mat, color, 9, 4)


def around(angle, height, lift=1.0):
    """Point just outside the head: angle 0 = front, 90 = character's left, height -1..1."""
    a, h = math.radians(angle), max(-1, min(1, height))
    r = math.sqrt(1 - h * h) + 0.0
    return HEAD + (RADII[0] * lift * r * math.sin(a), RADII[1] * lift * r * math.cos(a), RADII[2] * lift * h)


def cap(color, limit, grow=1.06, wobble=0.0):
    """Hair shell: keeps the part of a slightly larger head where z > limit(angle)."""
    p = ellipsoid(*HEAD, *(RADII * grow), "Hair", color, 40, 30)
    keep = []

    def above(v):
        d = v - HEAD
        return d[2] / (RADII[2] * grow) - max(-0.60, limit(math.degrees(math.atan2(d[0], d[1]))))

    for f in p.f:
        if any(above(p.v[i]) > 0 for i in f):
            keep.append(f)
    # slide the lowest points up to the hairline, so the edge is a clean curve instead of steps
    for i in {i for f in keep for i in f}:
        x, y, z = p.v[i] - HEAD
        if above(p.v[i]) < 0:
            h = max(-0.98, min(0.98, max(-0.60, limit(math.degrees(math.atan2(x, y))))))
            k = math.sqrt(1 - h * h) / max(1e-6, math.hypot(x / RADII[0], y / RADII[1]) / grow)
            p.v[i] = HEAD + (x * k, y * k, h * RADII[2] * grow)
    p.f = keep
    rng = random.Random(5)
    return p.paint(lambda v, c: np.array(c) * (0.85 + 0.25 * math.sin(14 * math.atan2(v[0], v[1] + 0.01))))


def glasses(rx, rz, color, square=False, z=-2.8):
    parts = []
    for s in (-1, 1):
        pts = []
        for k in range(25):
            a = 2 * math.pi * k / 24
            c, q = math.cos(a), math.sin(a)
            if square:
                c, q = math.copysign(abs(c) ** 0.5, c), math.copysign(abs(q) ** 0.5, q)
            x = s * 6.4 + rx * c
            pts.append((x, HEAD[1] + 17.8 - 0.022 * x * x, HEAD[2] + z + rz * q))
        parts.append(tube(pts, 0.42, "Gloss", color, 8, 1))
        parts.append(tube([(s * (6.4 + rx), HEAD[1] + 14.6, HEAD[2] + z + 1), (s * 16.6, HEAD[1] + 6, HEAD[2] + z + 1.5), (s * 17.0, HEAD[1] - 3, HEAD[2] + z)], 0.4, "Gloss", color, 6, 3))
    parts.append(tube([(-6.4 + rx, HEAD[1] + 17.6, HEAD[2] + z + 0.8), (0, HEAD[1] + 18.2, HEAD[2] + z + 1.5), (6.4 - rx, HEAD[1] + 17.6, HEAD[2] + z + 0.8)], 0.42, "Gloss", color, 6, 2))
    return rigid(parts)

def shirt_front(tie, z0=112, y=11.4, collar=(0.80, 0.77, 0.70), tie_mat="Cloth"):
    parts = []
    knot = extrude([(-1.9, 1.6), (1.9, 1.6), (1.2, -2), (-1.2, -2)], 2.2, tie_mat, tie, "y").move(0, 9.6, 147.4)
    blade = loft([(0, 10.0, 146, 1.2, 0.6), (0, 11.4, 138, 2.0, 0.6), (0, 11.9, 128, 2.6, 0.6), (0, y, z0 + 4, 3.0, 0.6), (0, y, z0, 0.3, 0.3)], tie_mat, tie, 10, 3, up=(0, 1, 0))
    parts += [knot, blade]
    for s in (-1, 1):
        c = extrude([(0, 0), (5.6, 2.2), (6.8, -2.2), (2.6, -5.2)], 1.0, "Cloth", collar, "y")
        c.scale(x=s).rot("z", -24 * s).rot("x", 22).move(s * 0.6, 8.8, 150.8)
        parts.append(c)
    ring = loft([(0, -1.6, 146.5, 8.2, 8.2), (0, -0.8, 151.5, 6.9, 7.0), (0, -0.4, 154.4, 6.3, 6.4)], "Cloth", collar, 20, 2, up=(0, 1, 0))
    parts.append(ring)
    for p in parts:
        p.w = [spine(v[2]) for v in p.v]
    return parts


BODY = [(90, 1.5, 12.5, 10), (97, 1.8, 13.2, 10.2), (106, 2.2, 12.2, 9.6), (116, 2.0, 13.2, 10), (128, 1.4, 15.2, 10.8), (138, 0.2, 16.4, 10.4), (145, -1.2, 14.2, 9.2), (149, -1.6, 9, 7.4), (151, -1.6, 6, 6)]


def grown(k, rows=BODY):
    return [(z, y, rx * k, ry * k) for z, y, rx, ry in rows]


def attach(parts, fn=None):
    out = list(_flat(parts))
    for p in out:
        p.w = [(fn or (lambda v: spine(v[2])))(v) for v in p.v]
    return out


def hair_shine(parts):
    """The light ring anime hair has."""
    for p in _flat(parts):
        if p.mat == "Hair":
            p.paint(lambda v, c: np.array(c) + (np.array((1.0, 0.92, 0.85)) - c) * 0.22 * math.exp(-((v[2] - HEAD[2] - 8.5 - 1.2 * math.sin(v[0] * 1.1)) / 1.5) ** 2))
    return parts


def save_figure(name, parts):
    """Sets the head to anime proportions, then wraps everything in a thin dark outline."""
    parts = list(_flat(parts))
    for p in parts:
        if all(w == {"head": 1.0} for w in p.w):
            p.v = (p.v - (0, 1, 163)) * 0.94 + (0, 1.2, 155.0)
    save(name, parts + [outline(p, 0.16 if p.mat.startswith("Face") or p.mat == "Hair" else 0.22) for p in parts if p.mat != "Gloss"], ao=0.30, ao_distance=8, folder="Characters")


# ------------------------------------------------------------------ cast
STEEL = (0.75, 0.77, 0.80)
WHITE_SHIRT = (0.86, 0.88, 0.92)
NAVY = (0.07, 0.12, 0.27)


def belt(z=103.5):
    return attach([loft([(0, 2.1, z - 1.6, 13.0, 10.6), (0, 2.1, z + 1.6, 12.9, 10.5)], "Leather", (0.06, 0.04, 0.035), 28, 1, up=(0, 1, 0)), box(0, 12.6, z, 4.6, 1.2, 3.6, "Brass", STEEL, 0.5)])


def shirt(color, slim=0.98):
    """Tucked-in shirt with a button strip and a chest pocket."""
    parts = [torso(grown(slim, BODY[2:]), "Cloth", color)]
    pocket = [box(7.2, 12.0, 131, 6.2, 0.7, 6.6, "Cloth", shade(color, 0.93), 0.3), box(7.2, 12.3, 134.2, 6.4, 0.7, 1.4, "Cloth", color, 0.3)]
    return parts + attach(pocket)


def armband(color, stripe):
    U, s, e = B["upperarm_l"], np.array(SHOULDER), np.array(ELBOW)
    out = []
    for a, b, r, c in ((0.62, 0.34, 6.5, color), (0.51, 0.45, 6.65, stripe)):
        out.append(loft([(*(s * a + e * (1 - a)), r, r), (*(s * b + e * (1 - b)), r - 0.2, r - 0.2)], "Cloth", c, 18, 2, [U, U]))
    return out


def teacher():
    """Discipline teacher: navy blazer, tie, rectangular glasses, red armband."""
    skin, black, coat, red = linear((236, 198, 168)), (0.030, 0.026, 0.034), (0.085, 0.13, 0.25), (0.55, 0.045, 0.05)
    parts = [head("Teacher", skin), neck(skin)] + glasses(4.9, 3.4, (0.03, 0.03, 0.04), square=True)
    hair = [cap(black, lambda a: 0.60 if abs(a) < 50 else 0.52 - 1.7 * (abs(a) - 55) / 125, 1.05)]
    for k in range(9):      # combed over from a side parting
        hair.append(lock([around(38, 0.80 + 0.02 * k, 1.05), around(10 - k * 6, 0.86, 1.10), around(-40 - k * 7, 0.70, 1.08), around(-75 - k * 8, 0.42, 1.06)], 3.6, shade(black, 1.0 + 0.5 * (k % 2)), 0.55))
    for s in (-1, 1):
        for k in range(3):  # greying temples
            hair.append(lock([around(s * (70 + k * 9), 0.45, 1.02), around(s * (76 + k * 9), 0.18, 1.03), around(s * (80 + k * 9), -0.05, 1.01)], 1.5, (0.34, 0.34, 0.37), 0.5))
    parts += rigid(hair_shine(hair))
    parts += shirt((0.62, 0.74, 0.88), 0.94) + shirt_front(red, 106, 11.6, collar=(0.66, 0.78, 0.92))
    parts.append(torso([(90, 1.5, 12.4, 10), (97, 1.8, 12.8, 10.2), (105, 2.2, 12.0, 9.7)], "Cloth", (0.17, 0.17, 0.20)))
    parts += belt()
    chest = [(150, 7.5, 7.5, -1.6), (146, 14.0, 10.2, -1.2), (138, 17.6, 12.2, 0), (126, 16.8, 12.6, 1.2), (112, 14.8, 12.0, 2), (102, 15.0, 12.4, 2)]
    parts += attach(cape(chest, 26, 334, "Cloth", coat, 44, lining=(0.16, 0.20, 0.30)))
    parts += attach(cape([(103, 15.0, 12.4, 2), (94, 16.4, 13.6, 1.8), (82, 17.6, 14.8, 1.5)], 24, 336, "Cloth", coat, 48, lining=(0.16, 0.20, 0.30)), lambda v: skirt_weights(v, 100, 50))
    for s in (-1, 1):
        lapel = extrude([(2.0, 147.6), (6.6, 150.6), (11.6, 141.5), (8.6, 139.6), (10.2, 136.6), (5.8, 113.5)], 1.2, "Cloth", shade(coat, 1.5), "y")
        lapel.v[:, 0] *= s
        if s < 0:
            lapel.f = [f[::-1] for f in lapel.f]
        lapel.v[:, 1] += 12.7 - 0.028 * lapel.v[:, 0] ** 2 - np.maximum(0, lapel.v[:, 2] - 138) * 0.32
        parts += attach(lapel)
        parts += attach([box(s * 11.4, 13.0, 96, 7.6, 1.2, 1.8, "Cloth", shade(coat, 1.5), 0.4)])
    parts += attach([box(-9.6, 12.7, 131, 7, 0.8, 3.0, "Gloss", (0.88, 0.80, 0.42), 0.4)])       # name plate
    # staff card on a lanyard
    parts += attach(tube([(-6.6, 4.6, 152), (-4.4, 12.0, 141), (0, 13.6, 126), (4.4, 12.0, 141), (6.6, 4.6, 152)], 0.45, "Cloth", (0.10, 0.36, 0.70), 6, 4))
    parts += attach([box(0, 13.8, 120, 7, 0.6, 10, "Paper", (0.92, 0.94, 0.96), 0.4), box(0, 14.2, 122.4, 5, 0.3, 3, "Ink", (0.12, 0.40, 0.72), 0.1)])
    parts += both([arm(coat, skin, coat, loose=1.08), leg((0.17, 0.17, 0.20), (0.035, 0.028, 0.026), radius=0.94)])
    parts += armband(red, (0.92, 0.76, 0.20))
    save_figure("SKM_Teacher", parts)


def scholar():
    """Bookish boy: white shirt, navy tie and trousers, round glasses, blue backpack."""
    skin, brown = linear((252, 226, 206)), (0.10, 0.055, 0.035)
    parts = [head("Scholar", skin), neck(skin)] + glasses(4.9, 4.9, (0.05, 0.05, 0.07))
    rng = random.Random(2)
    hair = [cap(brown, lambda a: 0.46 if abs(a) < 50 else 0.46 - (abs(a) - 50) / 130 * 0.95, 1.08)]
    for k in range(11):     # fringe
        a = -58 + k * 11.6
        hair.append(lock([around(a * 0.5, 0.93, 1.08), around(a, 0.66, 1.16), around(a + rng.uniform(-6, 6), 0.30 + rng.uniform(-0.06, 0.08), 1.09)], 3.7, shade(brown, rng.uniform(0.85, 1.3)), 0.55))
    for k in range(16):     # untidy sides and back
        a = 66 + k * 15.2
        hair.append(lock([around(a, 0.72, 1.06), around(a, 0.25, 1.17), around(a + rng.uniform(-10, 10), -0.20 - 0.16 * (100 < a < 260), 1.13)], 4.2, shade(brown, rng.uniform(0.85, 1.3)), 0.6))
    for a, h in ((20, 1.36), (-60, 1.30)):
        hair.append(lock([around(a, 0.95, 1.05), around(a, 0.97, 1.2), around(a + 40, 0.86, h)], 1.8, brown))
    parts += rigid(hair_shine(hair))
    parts += shirt(WHITE_SHIRT) + shirt_front(NAVY, 114, 12.0, collar=(0.92, 0.94, 0.97))
    parts.append(torso([(90, 1.5, 12.4, 10), (97, 1.8, 13, 10.2), (105, 2.2, 12.2, 9.7)], "Cloth", NAVY))
    parts += belt()
    blue, dark = (0.075, 0.27, 0.62), (0.05, 0.17, 0.42)
    bag = [box(0, -17.5, 124, 27, 13, 36, "Cloth", blue, 4), box(0, -25, 117, 21, 5, 17, "Cloth", dark, 2), box(0, -24.6, 134, 17, 2, 2, "Brass", STEEL, 0.5),
           tube([(-4, -14, 142), (0, -14, 147), (4, -14, 142)], 0.8, "Cloth", dark, 8, 4), box(0, -27.8, 118, 5, 0.6, 5, "Paper", (0.98, 0.80, 0.25), 0.5)]
    for s in (-1, 1):
        bag.append(loft([(*p, 0.7, 2.1) for p in ((s * 10, -11, 141), (s * 10.4, -2, 149), (s * 10.4, 8, 143), (s * 11, 11.6, 130), (s * 13.6, 7, 116), (s * 11.5, -11, 110))], "Cloth", dark, 8, 4, up=(1, 0, 0)))
    parts += attach(bag, lambda v: B["spine_04"])
    parts += both([arm(WHITE_SHIRT, skin, WHITE_SHIRT, loose=1.05, short=True), leg(NAVY, (0.05, 0.045, 0.05), radius=0.92, sole=(0.12, 0.11, 0.11))])
    save_figure("SKM_Scholar", parts)


def athlete():
    """Sporty boy: blue and white school tracksuit, whistle, bright trainers."""
    skin, hair_c, blue, white = linear((240, 199, 166)), (0.060, 0.034, 0.024), (0.045, 0.24, 0.58), (0.90, 0.92, 0.95)
    parts = [head("Athlete", skin), neck(skin)]
    rng = random.Random(9)
    hair = [cap(hair_c, lambda a: 0.44 if abs(a) < 60 else 0.44 - (abs(a) - 60) / 120 * 1.5, 1.06)]
    for ring, (h0, h1, lift, count) in enumerate(((0.30, 0.60, 1.20, 15), (0.62, 0.86, 1.28, 12), (0.86, 1.0, 1.34, 7))):
        for k in range(count):
            a = 360 * k / count + ring * 17
            if ring == 0 and abs((a + 180) % 360 - 180) < 60:
                continue        # keep the forehead free
            turn = rng.uniform(10, 26)
            hair.append(lock([around(a, h0, 0.98), around(a + turn * 0.4, (h0 + h1) / 2, 1.13), around(a + turn, h0 + 0.04, lift + rng.uniform(-0.04, 0.06))], 4.6, shade(hair_c, rng.uniform(0.85, 1.4)), 0.5))
    for k in range(8):      # short fringe swept to one side
        a = -50 + k * 13
        hair.append(lock([around(a * 0.7, 0.82, 1.06), around(a + 5, 0.62, 1.15), around(a + 18, 0.33 + 0.07 * (k % 2), 1.12)], 3.6, shade(hair_c, rng.uniform(0.9, 1.3)), 0.6))
    parts += rigid(hair_shine(hair))
    parts.append(torso(grown(1.06, BODY[3:]), "Cloth", blue, power=0.9))
    parts.append(torso(grown(1.07, [(90, 1.5, 12.7, 10.1), (98, 1.8, 13.1, 10.2), (108, 2.1, 12.4, 9.8), (117, 2.0, 13.2, 10.0)]), "Cloth", blue, power=0.9))
    parts += attach([loft([(0, 1.9, 116.4, 15.4, 11.9), (0, 1.9, 120.0, 15.6, 12.0)], "Cloth", white, 26, 1, up=(0, 1, 0)), loft([(0, 1.6, 90.6, 14.0, 11.2), (0, 1.6, 94, 14.2, 11.4)], "Cloth", blue, 26, 1, up=(0, 1, 0))])
    parts += attach([box(0, 12.5 + (0.6 if z > 118 else 0), z, 0.9, 1.0, 10.4, "Gloss", (0.8, 0.82, 0.86), 0.2) for z in (100, 110, 120, 130)])
    parts += attach(loft([(0, -1.2, 147.6, 8.6, 8.4), (0, -0.9, 151, 7.8, 7.7), (0, -0.4, 154, 7.4, 7.4)], "Cloth", white, 22, 2, up=(0, 1, 0)))
    parts += attach(tube([(-6.5, 4.6, 152), (-4, 11.8, 142), (0, 14.0, 131), (4, 11.8, 142), (6.5, 4.6, 152)], 0.4, "Cloth", (0.95, 0.60, 0.08), 6, 4))
    parts += attach([lathe([(2.0, -1.0), (2.2, 0), (2.0, 1.0)], "Gloss", (0.95, 0.70, 0.12), 14).rot("x", 90).move(0, 14.6, 129), box(2.2, 14.6, 130.2, 3.4, 1.6, 1.5, "Gloss", (0.95, 0.70, 0.12), 0.4)])
    s, e, w = np.array(SHOULDER), np.array(ELBOW), np.array(WRIST)
    U, F, T, C = B["upperarm_l"], B["lowerarm_l"], B["thigh_l"], B["calf_l"]
    out = np.array((0.72, 0.0, 0.69)) * 5.2
    stripe = loft([(*(s + out * 1.10), 0.4, 1.5), (*((s + e) / 2 + out * 0.95), 0.4, 1.5), (*(e + out * 0.87), 0.4, 1.5), (*((e + w) / 2 + out * 0.83), 0.4, 1.5), (*(w * 0.93 + e * 0.07 + out * 0.83), 0.4, 1.5)],
                  "Cloth", white, 6, 4, [blend(U, B["clavicle_l"], 0.25), U, blend(U, F, 0.5), F, F], up=(0, 1, 0))
    legs = leg(blue, (0.92, 0.93, 0.95), radius=0.98, sole=(0.95, 0.45, 0.06))
    legs.append(loft([(17.4, 2.2, 88, 0.5, 1.5), (17.7, 2.6, 68, 0.5, 1.5), (18.0, 2.7, 50, 0.5, 1.5), (18.4, 1, 28, 0.5, 1.5), (19.0, -0.4, 13, 0.5, 1.5)], "Cloth", white, 6, 4,
                     [blend(B["pelvis"], T, 0.85), T, blend(T, C, 0.5), C, C], up=(0, 1, 0)))
    parts += both([arm(blue, skin, white, loose=1.08), stripe, legs])
    save_figure("SKM_Athlete", parts)


def monitor():
    """Class monitor: turquoise pinafore over a white blouse, ponytail with a ribbon, monitor's armband."""
    skin, hair_c, teal, ribbon = linear((254, 231, 217)), (0.070, 0.038, 0.036), (0.055, 0.36, 0.44), (0.90, 0.20, 0.20)
    parts = [head("Monitor", skin), neck(skin)]
    hair = [cap(hair_c, lambda a: 0.42 if abs(a) < 48 else 0.42 - (abs(a) - 48) / 132 * 1.15, 1.08)]
    for k in range(9):      # soft fringe
        a = -48 + k * 12
        hair.append(lock([around(a * 0.7, 0.92, 1.08), around(a, 0.68, 1.15), around(a * 1.05 + 4, 0.30 + 0.05 * abs(k - 4) * 0.5, 1.09)], 4.0, shade(hair_c, 1 + 0.35 * (k % 2)), 0.5))
    for s in (-1, 1):       # strands in front of the ears
        hair.append(lock([around(s * 58, 0.75, 1.08), around(s * 64, 0.25, 1.17), around(s * 62, -0.40, 1.12), HEAD + (s * 13.5, 8.5, -20)], 2.8, hair_c, 0.55))
    root = HEAD + (0, -17.5, 9)
    for k in range(9):      # ponytail
        a = (k - 4) / 4
        hair.append(lock([root + (a * 1.5, 1, 1), root + (a * 5, -6, 1 - abs(a)), root + (a * 7.5, -9, -13), root + (a * 6.5, -7, -28), root + (a * 2.5 + 1.5, -4, -42 + abs(a) * 5)], 4.2, shade(hair_c, 1 + 0.3 * (k % 2)), 0.75))
    for s in (-1, 1):
        hair.append(ellipsoid(root[0] + s * 4.6, root[1] - 2.0, root[2] + 2.5, 4.6, 1.5, 2.9, "Cloth", ribbon, 14, 8).rot("y", s * 22, about=root))
        hair.append(loft([(*(root + (s * 1.2, -3, 1)), 0.5, 1.4), (*(root + (s * 4, -9.5, -5)), 0.5, 1.8), (*(root + (s * 5.5, -11, -12)), 0.4, 2.0)], "Cloth", ribbon, 8, 3))
    hair.append(ellipsoid(*(root + (0, -2.4, 2)), 2.0, 2.0, 2.2, "Cloth", ribbon, 10, 8))
    parts += rigid(hair_shine(hair))
    parts.append(torso(grown(0.90, BODY[2:]), "Cloth", WHITE_SHIRT))
    bodice = grown(0.94, [(98, 1.8, 13.0, 10.4), (106, 2.2, 12.2, 9.9), (116, 2.0, 13.2, 10.4), (128, 1.4, 15.0, 11.2), (134, 0.8, 15.6, 11.2)])
    parts.append(torso(bodice, "Cloth", teal))
    for s in (-1, 1):       # shoulder straps
        parts += attach(loft([(*p, 0.8, 2.6) for p in ((s * 8.2, 11.2, 131), (s * 8.4, 9.6, 141), (s * 8.6, 0, 148.6), (s * 8.4, -10, 141), (s * 8.2, -10.6, 131))], "Cloth", teal, 8, 5, up=(1, 0, 0)))
    parts += shirt_front(ribbon, 132, 11.6, collar=(0.93, 0.95, 0.98))
    parts += attach([box(-7.4, 11.4, 127, 5.4, 0.7, 2.2, "Gloss", (0.95, 0.95, 0.97), 0.3), loft([(0, 2.1, 101.4, 12.6, 10.4), (0, 2.1, 104.6, 12.4, 10.3)], "Cloth", shade(teal, 0.75), 28, 1, up=(0, 1, 0))])
    skirt = cape([(103, 12.4, 10.2, 2), (94, 14.8, 12.4, 1.8), (76, 18.6, 16.6, 1.6), (56, 21.6, 19.6, 1.4)], 0, 360, "Cloth", teal, 96, 0.045, 20)
    skirt[0].paint(lambda v, c: np.array(c) * (1.18 if int(math.degrees(math.atan2(v[0], v[1])) // 9) % 2 else 1.0))
    parts += attach(skirt, lambda v: skirt_weights(v, 100, 54))
    parts += both([arm(WHITE_SHIRT, skin, WHITE_SHIRT, loose=0.98, short=True), leg(shade(teal, 0.6), (0.05, 0.045, 0.05), sock=(0.92, 0.93, 0.95), bare=skin, radius=0.68, sole=(0.12, 0.11, 0.11))])
    parts += armband((0.92, 0.70, 0.10), ribbon)
    save_figure("SKM_Monitor", parts)


def held_items():
    """Pivot = hand_r / hand_l bone. In the reference pose the hand points along -X (right hand) of the bone."""
    ruler = [box(0, 0, 25, 5, 1.0, 92, "Gloss", (0.86, 0.60, 0.22), 0.4)]
    for k in range(22):
        ruler.append(box(1.5 if k % 5 else 1.0, 0.6, -14 + k * 4, 2 if k % 5 else 3, 0.2, 0.35, "Ink", (0.10, 0.06, 0.05), 0.05))
    save("SM_Ruler", ruler, ao=0)
    blue = (0.05, 0.22, 0.50)
    book = [box(0, 2.1, 0, 25, 0.9, 33, "Book", blue, 0.4), box(0, -2.1, 0, 25, 0.9, 33, "Book", blue, 0.4), box(-12.2, 0, 0, 0.9, 4.6, 33, "Book", blue, 0.4), box(0.6, 0, 0, 23, 3.4, 31, "Paper", (0.93, 0.92, 0.88), 0.2)]
    for s in (-1, 1):
        book += [box(0, 2.6 * s, 5, 15, 0.4, 9, "Paper", (0.95, 0.95, 0.92), 0.2), box(0, 2.8 * s, 6.6, 11, 0.3, 1.4, "Ink", (0.80, 0.10, 0.10), 0.1), box(0, 2.8 * s, 3.6, 11, 0.3, 0.8, "Ink", (0.2, 0.2, 0.25), 0.1)]
    save("SM_RecordBook", book, ao=0)


from kit import _flat  # noqa: E402

if __name__ == "__main__":
    for build in (teacher, scholar, athlete, monitor, held_items):
        build()
    print("ART CHARACTERS DONE")