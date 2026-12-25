"""
Chibi school characters, about two and a half heads tall, on the shortened mannequin skeleton from chibi.py.
Mesh space: +X = the character's left, +Y = forward, Z up.
The head is modelled in "head units" (radius about 17, the unit paint.ps1 paints the faces in) and enlarged by HEAD_SCALE.
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import chibi
from kit import *
from kit import _flat

P = {k: np.array(v) for k, v in chibi.positions().items()}
B = {n: {n: 1.0} for n in P}
HEAD = np.array([0.0, 0.0, 0.0])
RADII = np.array([15.6, 15.2, 16.8])
HEAD_SCALE = 1.62
HEAD_CENTER = np.array([0.0, P["head"][1] + 0.6, 110.5])
STEEL, SHIRT, NAVY, BLACK = (0.75, 0.77, 0.80), (0.88, 0.90, 0.94), (0.06, 0.11, 0.27), (0.045, 0.04, 0.05)


def shade(c, k):
    return tuple(x * k for x in c)


def linear(rgb):
    """sRGB 0-255 to the linear colour the materials use; must match paint.ps1."""
    return tuple(((c / 255 + 0.055) / 1.055) ** 2.4 for c in rgb)


# ------------------------------------------------------------------ weights
def spine(z):
    names = ("pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05")
    for a, b in zip(names, names[1:]):
        if z <= P[b][2]:
            return blend(B[a], B[b], max(0, min(1, (z - P[a][2]) / (P[b][2] - P[a][2]))))
    return B["spine_05"]


def on_spine(v):
    return spine(v[2])


def hem(v, top=47, bottom=26):
    """Skirts and coat tails follow both legs a little."""
    k = max(0, min(1, (top - v[2]) / (top - bottom)))
    if k == 0:
        return spine(v[2])
    side = max(0, min(1, 0.5 + v[0] / 16))
    side = side * side * (3 - 2 * side)
    legs = 0.7 * k ** 0.8
    return {b: x for b, x in (("pelvis", 1 - legs), ("thigh_l", legs * side), ("thigh_r", legs * (1 - side))) if x > 0.001}


def attach(parts, fn=on_spine):
    out = list(_flat(parts))
    for p in out:
        p.w = [fn(v) for v in p.v]
    return out


def rigid(parts, bone="head"):
    return attach(parts, lambda v: B[bone])


def both(parts):
    parts = list(_flat(parts))
    return parts + [p.mirror_x() for p in parts]


# ------------------------------------------------------------------ body
class Body:
    """Smooth torso from rings (z, centre y, half width, half depth); panels lie on its surface."""

    def __init__(self, rings):
        self.rings = rings
        self.rows = spline(rings, 6)

    def loft(self, mat, color, fn=hem):
        return attach(loft([(0, y, z, rx, ry) for z, y, rx, ry in self.rings], mat, color, 32, 5, up=(0, 1, 0)), fn)

    def surface(self, x, z, side=1):
        cy, rx, ry = (np.interp(z, self.rows[:, 0], self.rows[:, k]) for k in (1, 2, 3))
        return cy + side * ry * math.sqrt(max(0.0, 1 - (x / rx) ** 2))

    def panel(self, rows, mat, color, lift=0.5, side=1, cols=8, fn=hem):
        """Soft raised shape on the front (side=1) or back; rows: (z, left x, right x) from top to bottom."""
        rows = np.array(rows, dtype=float)
        t = np.linspace(0, len(rows) - 1, (len(rows) - 1) * 4 + 1)
        dense = np.stack([np.interp(t, range(len(rows)), rows[:, k]) for k in range(3)], axis=1)
        dense = np.vstack([dense[:1], dense, dense[-1:]])
        verts, faces = [], []
        for j, (z, a, b) in enumerate(dense):
            for i in range(cols + 3):
                x = a + (b - a) * min(max(i - 1, 0), cols) / cols
                rim = j in (0, len(dense) - 1) or i in (0, cols + 2)
                verts.append((x, self.surface(x, z, side) + side * (-0.8 if rim else lift), z))
        w = cols + 3
        for j in range(len(dense) - 1):
            for i in range(w - 1):
                f = (j * w + i, (j + 1) * w + i, (j + 1) * w + i + 1, j * w + i + 1)
                faces.append(f if side > 0 else f[::-1])
        p = Part(verts, faces, mat, color, 60, closed=False)
        n, _ = corner_normals(p)
        if sum(x[1] for x in n) * side < 0:
            p.f = [f[::-1] for f in p.f]
        return attach(p, fn)

    def grown(self, k, low=None, high=None):
        return Body([(z, y, rx * k, ry * k) for z, y, rx, ry in self.rings if (low is None or z >= low) and (high is None or z <= high)])


TORSO = Body([(37, 1.0, 9.5, 8.4), (41, 1.0, 12.0, 10.0), (47, 1.2, 12.4, 10.2), (54, 1.2, 11.6, 9.7), (62, 0.9, 11.4, 9.4), (69, 0.4, 10.6, 8.7), (74, 0.0, 8.2, 7.2), (78, 0.0, 5.6, 5.6)])


def neck(skin):
    return attach(loft([(0, 0, 73, 5.0, 5.0), (0, 0, 80, 4.8, 4.8), (0, 0.4, 90, 5.2, 5.2)], "Skin", shade(skin, 0.86), 16, 3, up=(0, 1, 0)), lambda v: B["spine_05"] if v[2] < 78 else B["head"])


def collar(color, body=TORSO, lift=1.2):
    parts = attach(loft([(0, 0, 74.6, 7.6, 7.0), (0, 0.1, 77.6, 6.6, 6.4), (0, 0.2, 80, 6.0, 6.0)], "Cloth", color, 24, 3, up=(0, 1, 0)))
    for s in (-1, 1):
        rows = [(77.0, 0.3, 3.6), (74.0, 0.8, 6.4), (71.4, 2.6, 6.0), (69.4, 4.4, 5.0)]
        parts += body.panel([(z, min(s * a, s * b), max(s * a, s * b)) for z, a, b in rows], "Cloth", color, lift)
    return parts


def tie(color, body=TORSO, bottom=54, lift=1.7):
    return body.panel([(74.6, -1.7, 1.7), (72.6, -2.1, 2.1), (71.0, -1.2, 1.2)], "Cloth", shade(color, 1.15), lift + 0.7, cols=6) + \
        body.panel([(71.6, -1.2, 1.2), (bottom + 5, -2.7, 2.7), (bottom + 2.6, -2.7, 2.7), (bottom, -0.2, 0.2)], "Cloth", color, lift, cols=6)


def arm(sleeve, skin, cuff=None, short=False, stripe=None, wide=1.0):
    """Left arm with a mitten hand; the caller mirrors it."""
    s, e, w = P["upperarm_l"], P["lowerarm_l"], P["hand_l"]
    U, F, H = B["upperarm_l"], B["lowerarm_l"], B["hand_l"]
    d = (w - e) / np.linalg.norm(w - e)
    root = blend(U, B["clavicle_l"], 0.5)
    parts = []
    if short:
        end = s * 0.42 + e * 0.58
        parts.append(loft([(*(s + (-5.0, 0.4, 0.2)), 4.0, 4.4), (*(s + (0.3, 0, 0.2)), 5.3, 5.3), (*(s * 0.7 + e * 0.3), 5.7, 5.7), (*end, 6.0, 6.0)], "Cloth", sleeve, 20, 4, [blend(B["clavicle_l"], B["spine_05"], 0.5), root, U, U]))
        parts.append(loft([(*(end + (e - s) * 0.02), 6.2, 6.2), (*(end - (e - s) * 0.10), 6.15, 6.15)], "Cloth", cuff or shade(sleeve, 0.92), 20, 1, [U, U]))
        parts.append(loft([(*(s * 0.55 + e * 0.45), 3.6, 3.6), (*e, 3.7, 3.7), (*((e + w) / 2), 3.5, 3.5), (*w, 3.1, 3.1)], "Skin", skin, 16, 4, [U, blend(U, F, 0.5), F, blend(F, H, 0.5)]))
    else:
        parts.append(loft([(*(s + (-5.0, 0.4, 0.2)), 4.0 * wide, 4.4 * wide), (*(s + (0.3, 0, 0.2)), 5.3 * wide, 5.3 * wide), (*((s + e) / 2), 5.2 * wide, 5.2 * wide), (*e, 5.1 * wide, 5.1 * wide), (*((e + w) / 2), 5.1 * wide, 5.1 * wide), (*(w - d * 0.4), 5.3 * wide, 5.3 * wide)],
                          "Cloth", sleeve, 20, 4, [blend(B["clavicle_l"], B["spine_05"], 0.5), root, U, blend(U, F, 0.5), F, blend(F, H, 0.35)]))
        parts.append(loft([(*(w - d * 2.6), 5.5 * wide, 5.5 * wide), (*(w + d * 0.3), 5.6 * wide, 5.6 * wide)], "Cloth", cuff or shade(sleeve, 0.8), 20, 1, [blend(F, H, 0.3), blend(F, H, 0.5)]))
        if stripe:
            out = np.array((0.70, 0.0, 0.71)) * 5.15 * wide
            parts.append(loft([(*(q + out), 0.6, 1.3) for q in (s * 0.72 + e * 0.28, (s + e) / 2, e, (e + w) / 2, w - d * 2.4)], "Cloth", stripe, 8, 4, [U, U, blend(U, F, 0.5), F, blend(F, H, 0.3)], up=(0, 1, 0)))
    # palm and closed fingers in one round shape, plus a thumb
    across = np.array((0.5, -0.75, 0.3))
    across = across - d * np.dot(across, d)
    across /= np.linalg.norm(across)
    hand = [loft([(*(w - d * 1.5), 2.8, 2.8), (*(w + d * 1.6), 3.3, 3.7), (*(w + d * 4.6), 3.5, 4.2), (*(w + d * 7.2), 2.8, 3.4), (*(w + d * 8.8), 0.8, 1.0)], "Skin", skin, 18, 4, up=across)]
    thumb = w + d * 2.2 - across * 3.0
    hand.append(loft([(*thumb, 1.7, 1.7), (*(thumb + d * 2.0 - across * 1.5), 1.6, 1.6), (*(thumb + d * 4.0 - across * 1.7), 0.4, 0.4)], "Skin", skin, 12, 4))
    return parts + rigid(hand, "hand_l")


def leg(color, shoe, sole, sock=None, skin=None, cuff=None):
    t, k, f = P["thigh_l"], P["calf_l"], P["foot_l"]
    T, C, F, Q = B["thigh_l"], B["calf_l"], B["foot_l"], B["pelvis"]
    ankle = f + (0, 0, 2.5)
    parts = []
    if skin:
        parts.append(loft([(*(t + (0, 0, 1)), 5.0, 5.2), (*((t + k) / 2), 4.8, 5.0), (*k, 4.4, 4.6), (*((k + ankle) / 2), 4.2, 4.4)], "Skin", skin, 18, 4, [blend(Q, T, 0.6), T, blend(T, C, 0.5), C], up=(0, 1, 0)))
        parts.append(loft([(*(k - (0, 0, 2.0)), 5.0, 5.2), (*(k * 0.8 + ankle * 0.2 - (0, 0, 2.0)), 4.8, 5.0), (*((k + ankle) / 2), 4.6, 4.8), (*ankle, 4.4, 4.7)], "Cloth", sock, 18, 4, [C, C, C, blend(C, F, 0.6)], up=(0, 1, 0)))
    else:
        parts.append(loft([(*(t + (-0.6, 0, 3.5)), 6.0, 7.6), (*(t + (-0.2, 0, -3)), 6.3, 7.2), (*((t + k) / 2), 6.1, 6.6), (*k, 5.8, 6.1), (*((k + ankle) / 2), 5.7, 5.9), (*ankle, 5.9, 6.2)], "Cloth", color, 22, 4,
                          [blend(Q, T, 0.45), blend(Q, T, 0.8), T, blend(T, C, 0.5), C, blend(C, F, 0.45)], up=(0, 1, 0)))
        if cuff:
            parts.append(loft([(*(ankle + (0, 0, 0.2)), 6.2, 6.5), (*(ankle + (0, 0, 2.6)), 6.15, 6.45)], "Cloth", cuff, 22, 1, [blend(C, F, 0.45), C], up=(0, 1, 0)))
    # round shoe with a thick sole
    x, y = f[0] + 0.6, f[1]
    upper = ellipsoid(x, y + 3.6, 4.6, 6.4, 10.6, 5.6, "Leather", shoe, 24, 14)
    upper.v[:, 2] = np.maximum(upper.v[:, 2] - 0.16 * np.maximum(0, upper.v[:, 1] - y - 3), 1.6)
    under = ellipsoid(x, y + 3.8, 1.6, 6.8, 11.1, 1.7, "Leather", sole, 24, 8)
    under.v[:, 2] = np.maximum(under.v[:, 2], 0.4)
    for p in (upper, under):
        p.w = [blend(F, B["ball_l"], max(0, min(1, (v[1] - y - 6) / 5))) for v in p.v]
    laces = rigid([loft([(x - 2.4, y + 5.6 + 2.2 * i, 8.5 - 0.85 * i, 0.5, 0.5), (x, y + 5.9 + 2.2 * i, 9.2 - 0.9 * i, 0.5, 0.5), (x + 2.4, y + 5.6 + 2.2 * i, 8.5 - 0.85 * i, 0.5, 0.5)], "Cloth", (0.92, 0.90, 0.84), 8, 3) for i in range(2)], "foot_l")
    return parts + [upper, under] + laces


def armband(color, stripe, wide=1.0):
    s, e = P["upperarm_l"], P["lowerarm_l"]
    out = []
    for a, b, r, c in ((0.36, 0.78, 6.0, color), (0.50, 0.64, 6.15, stripe)):
        out.append(loft([(*(s * (1 - a) + e * a), r * wide, r * wide), (*(s * (1 - b) + e * b), r * wide, r * wide)], "Cloth", c, 22, 2, [B["upperarm_l"], B["upperarm_l"]]))
    return out


# ------------------------------------------------------------------ head
def head(name, skin):
    """Round head with full cheeks; the face is painted by paint.ps1 and projected from the front."""
    skull = ellipsoid(0, 0, 0, *RADII, f"Face{name}", WHITE, 56, 40)
    for v in skull.v:
        d = -v[2] / RADII[2]
        if d > 0:
            v[0] *= 1 + 0.15 * math.sin(math.pi * min(1, d * 1.05))
            v[1] += 1.2 * d * d
            v[2] *= 1 - 0.03 * d
        if v[1] > 0:        # flatter front, so the big eyes do not wrap around the sides
            v[1] *= 1 - 0.07 * math.exp(-(v[0] / 11) ** 2 - ((v[2] + 1.5) / 9) ** 2)
            v[1] += 0.55 * math.exp(-(v[0] / 1.5) ** 2 - ((v[2] + 6.7) / 1.3) ** 2)
    skull.uv = [(0.5 + (v[0] / 38 if v[1] > -1 else math.copysign(0.495, v[0])), 0.5 - v[2] / 38) for v in skull.v]
    skull.ao = False
    ears = [ellipsoid(s * 15.6, -0.6, -3.6, 1.7, 2.9, 3.6, "Skin", shade(skin, 0.95), 16, 10) for s in (-1, 1)]
    return [skull] + ears


def around(angle, height, lift=1.0):
    """Point on the head: angle 0 = front, 90 = character's left, height -1..1."""
    a, h = math.radians(angle), max(-1, min(1, height))
    r = math.sqrt(1 - h * h)
    return np.array((RADII[0] * lift * r * math.sin(a), RADII[1] * lift * r * math.cos(a), RADII[2] * lift * h))


def cap(color, limit, grow=1.07):
    """Hair shell: the part of a slightly larger head above limit(angle), with a clean edge."""
    p = ellipsoid(0, 0, 0, *(RADII * grow), "Hair", color, 56, 40)

    def edge(v):
        return limit(abs(math.degrees(math.atan2(v[0], v[1]))))

    keep = [f for f in p.f if any(p.v[i][2] / (RADII[2] * grow) > edge(p.v[i]) for i in f)]
    for i in {i for f in keep for i in f}:
        x, y, z = p.v[i]
        h = max(-0.98, min(0.98, edge(p.v[i])))
        if z / (RADII[2] * grow) < h:
            k = math.sqrt(1 - h * h) / max(1e-6, math.hypot(x / RADII[0], y / RADII[1]) / grow)
            p.v[i] = (x * k, y * k, h * RADII[2] * grow)
    p.f = keep
    return p


def petal(points, r, color, flat=0.42, full=0.45):
    """Big smooth lock of hair that lies flat on the head and ends in a soft point. full = where it is widest."""
    n = len(points)
    middle = np.array(points[n // 2], dtype=float)
    up = middle / np.linalg.norm(middle)
    rad = []
    for i in range(n):
        t = i / (n - 1)
        rad.append(max(0.12, (0.55 + 0.45 * t / full) if t < full else math.cos(math.pi / 2 * (t - full) / (1 - full)) ** 0.75) * r)
    return loft([(*p, a, max(0.3, a * flat)) for p, a in zip(points, rad)], "Hair", color, 14, 5, up=up)


def sweep(a0, h0, a1, h1, r, color, lift=1.10, bulge=1.17, tip=1.12, **kw):
    """Petal that follows the head from (a0, h0) to (a1, h1)."""
    pts = []
    for t, l in ((0, lift), (0.33, bulge), (0.66, bulge), (1, tip)):
        pts.append(around(a0 + (a1 - a0) * t, h0 + (h1 - h0) * t, l))
    return petal(pts, r, color, **kw)


def shine(parts):
    """The light band anime hair has."""
    for p in _flat(parts):
        if p.mat == "Hair":
            p.paint(lambda v, c: np.array(c) + (np.array((1.0, 0.90, 0.82)) - c) * 0.20 * math.exp(-((v[2] - 8.6 - 1.1 * math.sin(v[0] * 0.8)) / 1.5) ** 2))
    return parts


def glasses(rx, rz, color, square=False, x0=6.6, z=-2.7):
    parts = []

    def front(x, h):
        return RADII[1] * math.sqrt(max(0.05, 1 - (x / RADII[0]) ** 2 - (h / RADII[2]) ** 2)) + 1.6

    for s in (-1, 1):
        ring = []
        for k in range(33):
            a = 2 * math.pi * k / 32
            c, q = math.cos(a), math.sin(a)
            if square:
                c, q = math.copysign(abs(c) ** 0.45, c), math.copysign(abs(q) ** 0.45, q)
            x, h = s * x0 + rx * c, z + rz * q
            ring.append((x, max(front(x, h), 8.8), h))
        parts.append(tube(ring, 0.5, "Gloss", color, 8, 1))
        parts.append(tube([(s * (x0 + rx), front(x0 + rx, z), z + 1), (s * 15.6, 5, z + 1.5), (s * 16.5, -1, z + 1)], 0.45, "Gloss", color, 8, 3))
    parts.append(tube([(-x0 + rx, front(x0 - rx, z), z + 0.8), (0, front(0, z) + 0.2, z + 1.4), (x0 - rx, front(x0 - rx, z), z + 0.8)], 0.5, "Gloss", color, 8, 3))
    return parts


def on_neck(parts):
    out = rigid(parts)
    for p in out:
        p.v = p.v * HEAD_SCALE + HEAD_CENTER
    return out


def save_figure(name, parts):
    parts = list(_flat(parts))
    save(name, parts + [outline(p, 0.34, (0.075, 0.045, 0.055)) for p in parts if p.mat != "Gloss"], ao=0.28, ao_distance=9, folder="Characters")


# ------------------------------------------------------------------ cast
def teacher():
    """Discipline teacher: navy blazer, red tie, rectangular glasses, red armband."""
    skin, black, coat, red = linear((240, 204, 176)), (0.052, 0.050, 0.075), (0.10, 0.19, 0.46), (0.58, 0.045, 0.05)
    hair = [cap(black, lambda a: 0.58 if a < 40 else 0.58 - 0.88 * min(1, (a - 40) / 60) - 0.62 * max(0, min(1, (a - 88) / 20)), 1.06)]
    for k, (a1, h1, r) in enumerate(((-28, 0.66, 5.2), (-54, 0.50, 5.6), (-80, 0.24, 5.4))):       # combed over from a parting
        hair.append(sweep(34, 0.80 + 0.05 * k, a1, h1, r, shade(black, 1 + 0.35 * (k % 2)), lift=1.08, bulge=1.20))
    hair.append(sweep(36, 0.82, 78, 0.22, 4.6, shade(black, 1.2), bulge=1.13))
    parts = on_neck([head("Teacher", skin), shine(hair), glasses(5.0, 3.9, (0.035, 0.035, 0.05), square=True)]) + neck(skin)
    blazer = Body([(33, 1.0, 14.2, 12.0), (38, 1.0, 14.2, 11.9), (46, 1.2, 13.4, 11.3), (54, 1.2, 12.6, 10.7), (62, 0.9, 12.5, 10.5), (69, 0.4, 11.7, 9.7), (74, 0.0, 9.0, 7.9), (77, 0.0, 6.6, 6.4)])
    shirt = (0.62, 0.76, 0.92)
    parts += blazer.loft("Cloth", coat)
    parts += blazer.panel([(77, -4.0, 4.0), (72, -4.8, 4.8), (62, -2.6, 2.6), (54, -0.2, 0.2)], "Cloth", shirt, 0.5)
    parts += collar(shade(shirt, 1.08), blazer, 1.5) + tie(red, blazer, 55.5, 1.3)
    for s in (-1, 1):
        rows = [(75.5, 4.6, 7.0), (71, 4.6, 9.2), (67.5, 4.0, 9.0), (66.5, 3.7, 7.6), (60, 1.9, 5.2), (53, -0.2, 0.9)]
        parts += blazer.panel([(z, min(s * a, s * b), max(s * a, s * b)) for z, a, b in rows], "Cloth", shade(coat, 1.75), 1.0)
        parts += blazer.panel([(45, *sorted((s * 5.6, s * 10.8))), (42.8, *sorted((s * 5.6, s * 10.8)))], "Cloth", shade(coat, 1.75), 0.7)
    parts += blazer.panel([(53, -0.3, 0.3), (34, -0.3, 0.3)], "Cloth", shade(coat, 0.45), 0.25, cols=2)
    parts += attach([ellipsoid(1.7, blazer.surface(1.7, z) + 0.5, z, 1.1, 0.6, 1.1, "Brass", (0.90, 0.74, 0.34), 12, 8) for z in (50, 44)], hem)
    parts += blazer.panel([(64.5, -9.6, -5.4), (62.6, -9.6, -5.4)], "Gloss", (0.92, 0.82, 0.40), 0.8)
    parts += both([arm(coat, skin, shirt, wide=1.04), leg((0.22, 0.24, 0.31), BLACK, (0.02, 0.02, 0.025))])
    parts += armband(red, (0.95, 0.76, 0.20), 1.04)
    save_figure("SKM_Teacher", parts)


def scholar():
    """Bookish boy: white shirt, navy tie, round glasses, blue backpack."""
    skin, brown = linear((255, 229, 210)), (0.30, 0.135, 0.062)
    hair = [cap(brown, lambda a: 0.50 if a < 48 else 0.50 - 1.0 * min(1, (a - 48) / 80), 1.08)]
    for k, a in enumerate((100, 128, 156, 180, 204, 232, 260)):
        hair.append(sweep(a, 0.55, a, -0.62, 6.2, shade(brown, 1 + 0.18 * (k % 2)), bulge=1.13, tip=1.08))
    for s in (-1, 1):
        hair.append(sweep(s * 60, 0.62, s * 78, -0.22, 4.8, shade(brown, 1.12), bulge=1.11, tip=1.07))
    for k, (a0, a1, h1) in enumerate(((-34, -50, 0.26), (-16, -26, 0.28), (4, -2, 0.33), (20, 24, 0.27), (36, 50, 0.26))):
        hair.append(sweep(a0, 0.90, a1, h1, 5.4, shade(brown, 1.0 + 0.22 * (k % 2)), bulge=1.19, tip=1.12))
    hair.append(petal([around(10, 0.96, 1.05), around(20, 0.98, 1.22), around(70, 0.93, 1.40)], 2.0, brown))
    parts = on_neck([head("Scholar", skin), shine(hair), glasses(5.4, 5.6, (0.06, 0.05, 0.07))]) + neck(skin)
    parts += TORSO.loft("Cloth", SHIRT)
    parts += TORSO.grown(1.04, high=48).loft("Cloth", NAVY)
    parts += attach(loft([(0, 1.2, 47.2, 13.0, 10.7), (0, 1.2, 50.0, 12.7, 10.5)], "Leather", (0.09, 0.05, 0.035), 32, 1, up=(0, 1, 0)))
    parts += TORSO.panel([(50.2, -1.8, 1.8), (47, -1.8, 1.8)], "Brass", (0.90, 0.80, 0.45), 1.3, cols=4)
    parts += collar((0.95, 0.96, 0.99)) + tie(NAVY)
    parts += TORSO.panel([(64, 4.0, 8.6), (59, 4.0, 8.6), (58, 4.6, 8.0)], "Cloth", shade(SHIRT, 0.90), 0.4)
    blue, dark, yellow = (0.07, 0.30, 0.70), (0.045, 0.19, 0.47), (1.0, 0.72, 0.16)
    bag = [ellipsoid(0, -14.6, 59, 13.0, 7.6, 14.0, "Cloth", blue, 28, 18), ellipsoid(0, -19.0, 53, 9.4, 4.8, 7.0, "Cloth", dark, 24, 14), ellipsoid(0, -23.6, 54, 1.7, 0.7, 1.7, "Brass", yellow, 12, 8),
           tube([(-3, -12, 72), (0, -12.5, 75.5), (3, -12, 72)], 0.9, "Cloth", dark, 10, 5)]
    bag[0].v[:, 2] = np.where(bag[0].v[:, 2] < 59, 59 + (bag[0].v[:, 2] - 59) * 0.92, bag[0].v[:, 2])
    parts += attach(bag, lambda v: B["spine_04"])
    for s in (-1, 1):
        path = [(s * 7.6, -8.5, 72), (s * 7.4, 0, 76.4), (s * 7.6, TORSO.surface(7.6, 69) + 0.6, 69), (s * 8.4, TORSO.surface(8.4, 61) + 0.6, 61), (s * 11.4, 2.5, 53), (s * 9.5, -9, 50)]
        parts += attach(loft([(*p, 0.8, 1.7) for p in path], "Cloth", dark, 10, 5, up=(1, 0, 0)))
    parts += both([arm(SHIRT, skin, short=True), leg(NAVY, (0.10, 0.055, 0.04), (0.04, 0.03, 0.03))])
    save_figure("SKM_Scholar", parts)


def athlete():
    """Sporty boy: spiky hair with a headband, blue and white tracksuit, whistle."""
    skin, hair_c, blue, white, orange = linear((246, 205, 172)), (0.21, 0.085, 0.040), (0.035, 0.25, 0.66), (0.92, 0.94, 0.97), (1.0, 0.45, 0.05)
    hair = [cap(hair_c, lambda a: 0.52 if a < 50 else 0.52 - 0.95 * min(1, (a - 50) / 75) - 0.48 * max(0, min(1, (a - 90) / 22)), 1.06)]
    for k in range(9):      # sides and back, short
        a = 90 + k * 22.5
        hair.append(sweep(a, 0.50, a + 4, -0.38, 5.2, shade(hair_c, 1 + 0.25 * (k % 2)), bulge=1.13, tip=1.10))
    for ring, (h, count, up, r) in enumerate(((0.62, 11, 1.40, 4.8), (0.86, 7, 1.46, 4.8))):       # spikes
        for k in range(count):
            a = 360 * k / count + 16 * ring
            hair.append(petal([around(a, h - 0.10, 1.0), around(a + 5, h + 0.02, 1.16), around(a + 16, min(0.98, h + 0.10), up)], r, shade(hair_c, 1 + 0.30 * (k % 2)), flat=0.6, full=0.35))
    hair.append(petal([around(0, 1.0, 0.95), around(0, 0.99, 1.2), around(40, 0.97, 1.5)], 5.0, hair_c, flat=0.7, full=0.3))
    band = [(*around(a, 0.40, 1.095), 2.1, 0.7) for a in range(0, 361, 15)]
    rim = []
    for p in band[:-1]:
        rim.append(p)
    band = lathe([(1.075, 0.27), (1.115, 0.31), (1.115, 0.50), (1.06, 0.54)], "Cloth", orange, 48, 60)
    for v in band.v:
        k = math.sqrt(1 - min(0.9, abs(v[2])) ** 2)
        v[:] = (v[0] * RADII[0] * k, v[1] * RADII[1] * k, v[2] * RADII[2])
    band.f = band.f[:-2]
    parts = on_neck([head("Athlete", skin), shine(hair), band]) + neck(skin)
    jacket = Body([(38, 1.0, 12.6, 10.6), (41, 1.0, 13.4, 11.2), (47, 1.2, 13.3, 11.1), (54, 1.2, 12.7, 10.7), (62, 0.9, 12.5, 10.4), (69, 0.4, 11.5, 9.5), (74, 0.0, 9.0, 7.9), (77, 0.0, 6.8, 6.6)])
    parts += jacket.loft("Cloth", blue)
    for side in (1, -1):
        parts += jacket.panel([(68, -10.6, 10.6), (64, -11.6, 11.6)], "Cloth", white, 0.35, side, cols=16)
    parts += attach(loft([(0, 1.0, 37.6, 13.0, 10.9), (0, 1.0, 40.6, 13.8, 11.5)], "Cloth", white, 32, 1, up=(0, 1, 0)), hem)
    parts += attach(loft([(0, 0, 74.5, 8.4, 7.9), (0, 0.1, 78, 7.7, 7.4), (0, 0.2, 80.4, 7.4, 7.2)], "Cloth", white, 26, 3, up=(0, 1, 0)))
    parts += jacket.panel([(76, -0.6, 0.6), (39, -0.6, 0.6)], "Gloss", (0.86, 0.88, 0.92), 0.7, cols=2)
    cord = [(s * x, jacket.surface(x, z) + 0.9, z) for s, x, z in ((-1, 5.6, 75), (-1, 3.8, 69), (1, 0, 60.5), (1, 3.8, 69), (1, 5.6, 75))]
    y = jacket.surface(0, 59) + 1.9
    parts += attach([tube(cord, 0.5, "Cloth", orange, 8, 6), ellipsoid(0, y, 58.6, 2.5, 1.6, 2.5, "Gloss", (1.0, 0.76, 0.12), 18, 12), box(2.7, y, 59.7, 3.4, 1.9, 1.7, "Gloss", (1.0, 0.76, 0.12), 0.5)])
    parts += both([arm(blue, skin, white, stripe=white, wide=1.05), leg(blue, (0.93, 0.94, 0.96), orange, cuff=white)])
    save_figure("SKM_Athlete", parts)


def monitor():
    """Class monitor: turquoise pinafore, white blouse, big ponytail with a red ribbon, yellow armband."""
    skin, hair_c, teal, ribbon = linear((255, 234, 221)), (0.27, 0.095, 0.075), (0.045, 0.42, 0.48), (0.92, 0.14, 0.16)
    hair = [cap(hair_c, lambda a: 0.48 if a < 46 else 0.48 - 1.0 * min(1, (a - 46) / 80), 1.08)]
    for k, a in enumerate((104, 130, 156, 180, 204, 230, 256)):       # combed up to the ponytail
        hair.append(sweep(a, -0.50, 180 + (a - 180) * 0.25, 0.52, 5.6, shade(hair_c, 1 + 0.16 * (k % 2)), lift=1.06, bulge=1.13, tip=1.10))
    for k, (a0, a1, h1) in enumerate(((-40, -48, 0.18), (-22, -30, 0.26), (-7, -10, 0.32), (8, 9, 0.32), (22, 29, 0.26), (40, 47, 0.18))):
        hair.append(sweep(a0, 0.88, a1, h1, 4.8, shade(hair_c, 1.0 + 0.20 * (k % 2)), bulge=1.18, tip=1.12, full=0.6))
    for s in (-1, 1):       # long strands in front of the ears
        hair.append(petal([around(s * 54, 0.66, 1.08), around(s * 68, 0.20, 1.12), around(s * 68, -0.35, 1.11), (s * 13.6, 7.0, -18.0)], 3.6, shade(hair_c, 1.1), full=0.55))
    root = around(180, 0.60, 1.12)
    tail = [root, root + (0, -5.5, 2.2), root + (0, -10.5, -4), root + (0.8, -10.5, -15), root + (2.0, -6.5, -25), root + (3.2, -7.5, -31)]
    hair.append(loft([(*p, r, r * 0.85) for p, r in zip(tail, (2.2, 5.0, 7.2, 6.6, 3.8, 0.2))], "Hair", hair_c, 20, 6, up=(1, 0, 0)))
    for s in (-1, 1):
        hair.append(loft([(*(p + (s * w, 0, 0)), r, r * 0.8) for p, w, r in zip(tail[1:5], (1.5, 4.4, 5.0, 4.0), (2.4, 3.8, 3.4, 0.2))], "Hair", shade(hair_c, 1.2), 14, 6, up=(1, 0, 0)))
    bow = root + (0, -2.4, 2.0)
    for s in (-1, 1):
        hair.append(ellipsoid(*(bow + (s * 5.6, 0, 1.6)), 5.4, 1.9, 3.6, "Cloth", ribbon, 20, 12).rot("y", -s * 18, about=bow))
        hair.append(loft([(*(bow + (s * 1.0, -1.0, -1)), 0.8, 1.6), (*(bow + (s * 4.6, -2.6, -6)), 0.8, 2.4), (*(bow + (s * 6.6, -2.0, -11)), 0.6, 2.6)], "Cloth", shade(ribbon, 0.85), 10, 4, up=(0, 1, 0)))
    hair.append(ellipsoid(*(bow + (0, -0.6, 0)), 2.3, 2.4, 2.4, "Cloth", shade(ribbon, 1.05), 14, 10))
    parts = on_neck([head("Monitor", skin), shine(hair)]) + neck(skin)
    parts += TORSO.loft("Cloth", SHIRT)
    bodice = TORSO.grown(1.055, low=47, high=66)
    parts += bodice.loft("Cloth", teal)
    for s in (-1, 1):
        path = [(s * 6.0, bodice.surface(6, 60) + 0.2, 60), (s * 6.6, TORSO.surface(6.6, 69) + 0.6, 69), (s * 7.2, 0.5, 75.6), (s * 6.6, TORSO.surface(6.6, 69, -1) - 0.6, 69), (s * 6.0, bodice.surface(6, 60, -1) - 0.2, 60)]
        parts += attach(loft([(*p, 0.8, 2.0) for p in path], "Cloth", teal, 10, 6, up=(1, 0, 0)))
    parts += collar((0.96, 0.97, 1.0))
    parts += attach([ellipsoid(s * 2.9, TORSO.surface(2.9, 70.5) + 2.2, 70.6, 2.9, 1.3, 1.9, "Cloth", ribbon, 16, 10).rot("y", -s * 14, about=(0, 0, 70.6)) for s in (-1, 1)] + [ellipsoid(0, TORSO.surface(0, 70.5) + 2.6, 70.6, 1.4, 1.3, 1.4, "Cloth", shade(ribbon, 0.8), 12, 8)])
    parts += attach(loft([(0, 1.2, 48.6, 13.4, 11.1), (0, 1.2, 51.6, 13.0, 10.8)], "Cloth", shade(teal, 0.6), 32, 1, up=(0, 1, 0)))
    # pleated skirt: closed underneath, so it never shows a hole
    seg, rows = 96, spline([(50, 12.7, 10.6, 1.2), (44, 15.6, 13.4, 1.1), (36, 18.6, 16.6, 1.0), (28, 20.2, 18.4, 1.0)], 4)
    verts, faces = [], []
    for z, rx, ry, cy in rows:
        t = (50 - z) / 22
        for i in range(seg):
            a = 2 * math.pi * i / seg
            k = 1 + 0.045 * t * math.sin(a * 16)
            verts.append((rx * k * math.sin(a), cy + ry * k * math.cos(a), z))
    n = len(rows)
    faces = [(j * seg + i, (j + 1) * seg + i, (j + 1) * seg + (i + 1) % seg, j * seg + (i + 1) % seg) for j in range(n - 1) for i in range(seg)]
    verts += [(v[0] * 0.55, v[1] * 0.55, 40) for v in verts[-seg:]]
    faces += [((n - 1) * seg + i, n * seg + i, n * seg + (i + 1) % seg, (n - 1) * seg + (i + 1) % seg) for i in range(seg)]
    skirt = Part(verts, faces, "Cloth", teal, 60)
    skirt.paint(lambda v, c: np.array(c) * (1.0 + 0.16 * math.sin(math.atan2(v[0], v[1] - 1) * 16)) * (0.5 if v[2] > 39 and math.hypot(v[0], v[1]) < 11.8 else 1))
    parts += attach(skirt, lambda v: hem(v, 47, 24))
    parts += both([arm(SHIRT, skin, short=True), leg(teal, (0.10, 0.045, 0.04), (0.04, 0.03, 0.03), sock=(0.94, 0.95, 0.98), skin=skin)])
    parts += armband((0.98, 0.72, 0.10), ribbon, 1.08)
    save_figure("SKM_Monitor", parts)


def held_items():
    """Pivot = hand_r / hand_l bone."""
    ruler = [box(0, 0, 14, 4.4, 1.1, 54, "Gloss", (0.95, 0.66, 0.24), 0.4)]
    for k in range(13):
        ruler.append(box(1.3 if k % 5 else 0.8, 0.62, -9 + k * 4, 1.8 if k % 5 else 2.8, 0.2, 0.45, "Ink", (0.12, 0.07, 0.05), 0.05))
    save("SM_Ruler", ruler, ao=0)
    blue = (0.06, 0.26, 0.60)
    book = [box(0, 1.9, 0, 17, 0.9, 22, "Book", blue, 0.4), box(0, -1.9, 0, 17, 0.9, 22, "Book", blue, 0.4), box(-8.2, 0, 0, 0.9, 4.2, 22, "Book", blue, 0.4), box(0.4, 0, 0, 15.6, 3.1, 20.6, "Paper", (0.95, 0.94, 0.90), 0.2)]
    for s in (-1, 1):
        book += [box(0, 2.4 * s, 3.4, 10.5, 0.4, 6.4, "Paper", (0.97, 0.97, 0.94), 0.2), box(0, 2.6 * s, 4.4, 7.6, 0.3, 1.2, "Ink", (0.85, 0.12, 0.12), 0.1), box(0, 2.6 * s, 2.2, 7.6, 0.3, 0.7, "Ink", (0.2, 0.2, 0.25), 0.1)]
    save("SM_RecordBook", book, ao=0)


if __name__ == "__main__":
    for build in (teacher, scholar, athlete, monitor, held_items):
        build()
    print("ART CHARACTERS DONE")