"""
Small modelling kit used by props.py and characters.py. Runs inside Blender's Python.

Everything is modelled in Unreal space: centimetres, X forward, Y right, Z up.
An asset is a list of parts; save() bakes UVs, normals and ambient occlusion and writes JSON
that Tools/BuildArt.py turns into Unreal meshes.
"""
import json
import math
import os
import random

import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.geometry import tessellate_polygon

import overlap

OUT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/") + "/Saved/ArtSource"
WHITE = (1.0, 1.0, 1.0)


class Part:
    def __init__(self, verts, faces, mat, color=WHITE, angle=50, uv=None, weights=None, closed=True):
        self.v = np.array(verts, dtype=float)
        self.f = [tuple(f) for f in faces]
        self.mat = mat
        self.c = np.tile(np.array(color, dtype=float), (len(self.v), 1))
        self.angle = angle          # smooth edges flatter than this
        self.uv = uv                # optional per-vertex UV; otherwise box projection
        self.w = weights            # per-vertex {bone: weight}
        self.ao = True
        if closed and self.volume() < 0:
            self.f = [f[::-1] for f in self.f]

    def volume(self):
        total = 0.0
        center = self.v.mean(axis=0)
        for f in self.f:
            a = self.v[f[0]] - center
            for i in range(1, len(f) - 1):
                total += float(np.dot(a, np.cross(self.v[f[i]] - center, self.v[f[i + 1]] - center)))
        return total

    def move(self, x=0, y=0, z=0):
        self.v += (x, y, z)
        return self

    def scale(self, x=1, y=1, z=1):
        self.v *= (x, y, z)
        if x * y * z < 0:
            self.f = [f[::-1] for f in self.f]
        return self

    def rot(self, axis, degrees, about=(0, 0, 0)):
        a = math.radians(degrees)
        c, s = math.cos(a), math.sin(a)
        m = {"x": [[1, 0, 0], [0, c, -s], [0, s, c]], "y": [[c, 0, s], [0, 1, 0], [-s, 0, c]], "z": [[c, -s, 0], [s, c, 0], [0, 0, 1]]}[axis]
        about = np.array(about, dtype=float)
        self.v = (self.v - about) @ np.array(m).T + about
        return self

    def paint(self, fn):
        """fn(position, color) -> color"""
        for i in range(len(self.v)):
            self.c[i] = fn(self.v[i], self.c[i])
        return self

    def copy(self):
        p = Part.__new__(Part)
        p.__dict__.update(self.__dict__)
        p.v, p.c, p.f = self.v.copy(), self.c.copy(), list(self.f)
        p.w = None if self.w is None else [dict(w) for w in self.w]
        return p

    def mirror_x(self):
        """Mirrored copy; swaps _l and _r bones."""
        p = self.copy().scale(x=-1)
        if p.w:
            swap = {"_l": "_r", "_r": "_l"}
            p.w = [{(b[:-2] + swap[b[-2:]] if b[-2:] in swap else b): x for b, x in w.items()} for w in p.w]
        return p


# ------------------------------------------------------------------ primitives
def box(cx, cy, cz, sx, sy, sz, mat, color=WHITE, bevel=1.0):
    """Chamfered box, given by centre and size."""
    h = np.array([sx, sy, sz]) / 2
    b = min(bevel, *(h * 0.45))
    verts, index = [], {}
    for s in [(x, y, z) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]:
        for axis in range(3):
            p = [s[k] * (h[k] if k == axis else h[k] - b) for k in range(3)]
            index[s, axis] = len(verts)
            verts.append(p)
    faces = []

    def add(ids):
        pts = np.array([verts[i] for i in ids])
        n = np.cross(pts[1] - pts[0], pts[2] - pts[0])
        faces.append(ids if np.dot(n, pts.mean(axis=0)) > 0 else ids[::-1])

    for axis in range(3):
        u, w = [k for k in range(3) if k != axis]
        for side in (-1, 1):
            ring = []
            for a, c in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                s = [0, 0, 0]
                s[axis], s[u], s[w] = side, a, c
                ring.append(index[tuple(s), axis])
            add(ring)
        for a in (-1, 1):       # edges parallel to this axis
            for c in (-1, 1):
                lo, hi = [0, 0, 0], [0, 0, 0]
                lo[axis], hi[axis] = -1, 1
                lo[u] = hi[u] = a
                lo[w] = hi[w] = c
                add([index[tuple(lo), u], index[tuple(hi), u], index[tuple(hi), w], index[tuple(lo), w]])
    for s in {k[0] for k in index}:
        add([index[s, 0], index[s, 1], index[s, 2]])
    return Part(np.array(verts) + (cx, cy, cz), faces, mat, color)


def lathe(profile, mat, color=WHITE, seg=20, angle=40, at=(0, 0, 0)):
    """profile: [(radius, z)] from bottom to top."""
    verts, faces = [], []
    for r, z in profile:
        for i in range(seg):
            a = 2 * math.pi * i / seg
            verts.append((r * math.cos(a), r * math.sin(a), z))
    for j in range(len(profile) - 1):
        for i in range(seg):
            k = (i + 1) % seg
            faces.append((j * seg + i, j * seg + k, (j + 1) * seg + k, (j + 1) * seg + i))
    faces.append(tuple(range(seg))[::-1])
    faces.append(tuple((len(profile) - 1) * seg + i for i in range(seg)))
    return Part(verts, faces, mat, color, angle).move(*at)


def ellipsoid(cx, cy, cz, rx, ry, rz, mat, color=WHITE, seg=20, rings=12, weights=None):
    prof = [(math.sin(math.pi * i / rings), -math.cos(math.pi * i / rings)) for i in range(rings + 1)]
    prof[0], prof[-1] = (0.02, -1), (0.02, 1)
    p = lathe(prof, mat, color, seg, 80).scale(rx, ry, rz).move(cx, cy, cz)
    if weights:
        p.w = [weights] * len(p.v)
    return p


def spline(points, steps):
    """Catmull-Rom through points of any dimension."""
    pts = np.array(points, dtype=float)
    pts = np.vstack([2 * pts[0] - pts[1], pts, 2 * pts[-1] - pts[-2]])
    out = []
    for i in range(1, len(pts) - 2):
        p0, p1, p2, p3 = pts[i - 1:i + 3]
        for k in range(steps):
            t = k / steps
            out.append(0.5 * (2 * p1 + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (3 * p1 - p0 - 3 * p2 + p3) * t ** 3))
    out.append(pts[-2])
    return np.array(out)


def blend(a, b, t):
    out = {k: v * (1 - t) for k, v in a.items()}
    for k, v in b.items():
        out[k] = out.get(k, 0) + v * t
    return {k: v for k, v in out.items() if v > 0.001}


def loft(points, mat, color=WHITE, seg=12, steps=3, weights=None, up=None, power=1.0, angle=70):
    """
    Tube through points [(x, y, z, radius_a, radius_b)], smoothed.
    weights: one bone dict per point, interpolated along the tube.
    power < 1 makes the section boxier.
    """
    rows = spline(points, steps)
    rows[:, 3:] = np.maximum(rows[:, 3:], 0.02)
    path = rows[:, :3]
    verts, wts = [], []
    side = None
    for j, row in enumerate(rows):
        t = path[min(j + 1, len(path) - 1)] - path[max(j - 1, 0)]
        t /= np.linalg.norm(t) + 1e-9
        ref = np.array(up, dtype=float) if up is not None else (side if side is not None else (np.array([0, 1.0, 0]) if abs(t[1]) < 0.9 else np.array([1.0, 0, 0])))
        b = ref - t * np.dot(ref, t)
        b /= np.linalg.norm(b) + 1e-9
        side = b
        a = np.cross(b, t)
        for i in range(seg):
            ang = 2 * math.pi * i / seg
            c, s = math.cos(ang), math.sin(ang)
            c, s = math.copysign(abs(c) ** power, c), math.copysign(abs(s) ** power, s)
            verts.append(path[j] + a * c * row[3] + b * s * row[4])
        if weights:
            u = j / steps
            k = min(int(u), len(weights) - 2)
            wts += [blend(weights[k], weights[k + 1], u - k)] * seg
    faces = []
    for j in range(len(rows) - 1):
        for i in range(seg):
            k = (i + 1) % seg
            faces.append((j * seg + i, j * seg + k, (j + 1) * seg + k, (j + 1) * seg + i))
    faces += [tuple(range(seg))[::-1], tuple((len(rows) - 1) * seg + i for i in range(seg))]
    return Part(verts, faces, mat, color, angle, weights=wts or None)


def tube(points, r, mat, color=WHITE, seg=8, steps=3, weights=None):
    return loft([(*p, r, r) for p in points], mat, color, seg, steps, weights)


def extrude(outline, depth, mat, color=WHITE, axis="x", bevel=False):
    """
    2D polygon extruded by depth, centred on 0. axis = extrusion direction;
    the polygon lies in (y, z) for x, (x, z) for y, (x, y) for z.
    """
    n = len(outline)

    def lift(p, d):
        return {"x": (d, p[0], p[1]), "y": (p[0], d, p[1]), "z": (p[0], p[1], d)}[axis]

    verts = [lift(p, -depth / 2) for p in outline] + [lift(p, depth / 2) for p in outline]
    tris = tessellate_polygon([[Vector((p[0], p[1], 0)) for p in outline]])
    area = sum(outline[i][0] * outline[(i + 1) % n][1] - outline[(i + 1) % n][0] * outline[i][1] for i in range(n))
    faces = []
    for t in tris:
        a, b, c = (outline[i] for i in t)
        ccw = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]) > 0
        t = tuple(t) if ccw else tuple(t)[::-1]
        faces.append(tuple(i + n for i in t))
        faces.append(t[::-1])
    for i in range(n):
        k = (i + 1) % n
        q = (i, k, k + n, i + n)
        faces.append(q if area > 0 else q[::-1])
    return Part(verts, faces, mat, color, 35)


# ------------------------------------------------------------------ baking
def corner_normals(part):
    v = part.v
    normals, areas = [], []
    for f in part.f:
        n = np.zeros(3)
        for i in range(1, len(f) - 1):
            n += np.cross(v[f[i]] - v[f[0]], v[f[i + 1]] - v[f[0]])
        length = np.linalg.norm(n)
        areas.append(length)
        normals.append(n / length if length > 1e-9 else np.array([0, 0, 1.0]))
    around = {}
    for i, f in enumerate(part.f):
        for x in f:
            around.setdefault(x, []).append(i)
    limit = math.cos(math.radians(part.angle))
    out = []
    for i, f in enumerate(part.f):
        row = []
        for x in f:
            total = np.zeros(3)
            for j in around[x]:
                if np.dot(normals[i], normals[j]) >= limit:
                    total += normals[j] * areas[j]
            length = np.linalg.norm(total)
            row.append(total / length if length > 1e-9 else normals[i])
        out.append(row)
    return normals, out


def outline(part, thickness, color=(0.055, 0.035, 0.045)):
    """Inside-out shell a little larger than the part: the classic cartoon outline."""
    normals, _ = corner_normals(part)
    push = np.zeros_like(part.v)
    for n, f in zip(normals, part.f):
        for x in f:
            push[x] += n
    push /= np.maximum(np.linalg.norm(push, axis=1, keepdims=True), 1e-6)
    shell = part.copy()
    shell.v = part.v + push * thickness
    shell.f = [f[::-1] for f in part.f]
    shell.mat, shell.uv, shell.ao = "Outline", None, False
    shell.c = np.tile(np.array(color), (len(shell.v), 1))
    return shell


def box_uv(part, face_normals, rng):
    """1 UV unit = 1 metre; U follows the longest side so wood grain runs along planks."""
    size = part.v.max(axis=0) - part.v.min(axis=0)
    offset = rng.random(), rng.random()
    out = []
    for i, f in enumerate(part.f):
        axis = int(np.argmax(np.abs(face_normals[i])))
        a, b = [k for k in range(3) if k != axis]
        if size[b] > size[a]:
            a, b = b, a
        out.append([(part.v[x][a] / 100 + offset[0], part.v[x][b] / 100 + offset[1]) for x in f])
    return out


def save(name, parts, ao=0.75, ao_distance=45.0, folder="Meshes"):
    parts = [p for p in _flat(parts)]
    if all(p.w is None for p in parts):
        moved = overlap.separate(parts)
        if moved:
            print(f"ART {name}: moved {moved} faces that would flicker")
    rng = random.Random(name)
    tris, points = [], []
    for p in parts:
        if p.mat == "Outline":
            continue        # shells must not darken the surface below them
        base = len(points)
        points += [Vector(x) for x in p.v]
        for f in p.f:
            tris += [(base + f[0], base + f[i], base + f[i + 1]) for i in range(1, len(f) - 1)]
    tree = BVHTree.FromPolygons(points, tris) if ao else None
    golden = math.pi * (3 - math.sqrt(5))
    rays = [(math.sqrt(1 - z * z) * math.cos(golden * i), math.sqrt(1 - z * z) * math.sin(golden * i), z)
            for i, z in ((i, 1 - (i + 0.5) / 14) for i in range(14))]
    groups, count = {}, 0
    for p in parts:
        normals, corners = corner_normals(p)
        uvs = None if p.uv is not None else box_uv(p, normals, rng)
        g = groups.setdefault(p.mat, {"mat": p.mat, "v": [], "n": [], "uv": [], "c": [], "t": [], "w": []})
        seen = {}
        for fi, f in enumerate(p.f):
            ids = []
            for ci, x in enumerate(f):
                n = corners[fi][ci]
                uv = p.uv[x] if p.uv is not None else uvs[fi][ci]
                key = (x, round(n[0], 2), round(n[1], 2), round(n[2], 2), round(uv[0], 4), round(uv[1], 4))
                if key not in seen:
                    shade = 1.0
                    if tree and p.ao:
                        nv = Vector(n)
                        t1 = nv.orthogonal().normalized()
                        t2 = nv.cross(t1)
                        origin = Vector(p.v[x]) + nv * 0.4
                        hit = sum(1 for r in rays if tree.ray_cast(origin, t1 * r[0] + t2 * r[1] + nv * r[2], ao_distance)[0])
                        shade = 1 - ao * hit / len(rays)
                    seen[key] = len(g["v"]) // 3
                    g["v"] += [round(float(k), 3) for k in p.v[x]]
                    g["n"] += [round(float(k), 4) for k in n]
                    g["uv"] += [round(float(k), 4) for k in uv]
                    g["c"] += [round(float(k) * shade, 4) for k in p.c[x]]
                    if p.w is not None:
                        g["w"].append(p.w[x])
                ids.append(seen[key])
            for i in range(1, len(ids) - 1):
                g["t"] += [ids[0], ids[i + 1], ids[i]]      # Unreal winding
                count += 1
    os.makedirs(f"{OUT}/{folder}", exist_ok=True)
    with open(f"{OUT}/{folder}/{name}.json", "w") as out:
        json.dump({"name": name, "parts": list(groups.values())}, out, separators=(",", ":"))
    print(f"ART saved {name}: {count} triangles")
    return list(groups.values())


def _flat(parts):
    if isinstance(parts, Part):
        parts = [parts]
    for p in parts:
        if isinstance(p, Part):
            yield p
        else:
            yield from _flat(p)
