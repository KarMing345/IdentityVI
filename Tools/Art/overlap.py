"""
Finds faces that lie in the same plane, face the same way and overlap: the graphics card cannot decide which one is in front, so they flicker.
separate() moves such faces apart inside one model (used by kit.save); run as a script it checks whole maps from the placements build_maps.py writes.
"""
import json
import math
import os
import sys

import numpy as np

NEAR = 0.12         # cm; closer than this counts as the same plane
MIN_AREA = 1.5      # cm2


def clip_area(p, q):
    """Overlap area of two convex counter-clockwise 2D polygons."""
    out = [tuple(x) for x in p]
    for i in range(len(q)):
        a, b = q[i], q[(i + 1) % len(q)]
        src, out = out, []
        if not src:
            return 0.0
        side = [(b[0] - a[0]) * (v[1] - a[1]) - (b[1] - a[1]) * (v[0] - a[0]) for v in src]
        for k in range(len(src)):
            n = (k + 1) % len(src)
            if side[k] >= 0:
                out.append(src[k])
            if (side[k] >= 0) != (side[n] >= 0):
                t = side[k] / (side[k] - side[n])
                out.append((src[k][0] + t * (src[n][0] - src[k][0]), src[k][1] + t * (src[n][1] - src[k][1])))
    return 0.5 * abs(sum(out[k][0] * out[(k + 1) % len(out)][1] - out[(k + 1) % len(out)][0] * out[k][1] for k in range(len(out)))) if len(out) > 2 else 0.0


class Shape:
    """Triangles (n, 3, 3) with outward normals; only faces big enough to see are kept."""

    def __init__(self, tris):
        tris = np.asarray(tris, dtype=float).reshape(-1, 3, 3)
        cross = np.cross(tris[:, 1] - tris[:, 0], tris[:, 2] - tris[:, 0])
        double = np.linalg.norm(cross, axis=1)
        keep = double > 2 * 0.7
        self.t, self.n = tris[keep], cross[keep] / double[keep][:, None]
        self.d = np.einsum("ij,ij->i", self.t[:, 0], self.n) if len(self.t) else np.zeros(0)
        self.low, self.high = (self.t.min(axis=(0, 1)), self.t.max(axis=(0, 1))) if len(self.t) else (np.full(3, 1e9), np.full(3, -1e9))
        self.tl, self.th = self.t.min(axis=1), self.t.max(axis=1)

    def near(self, low, high):
        return np.nonzero((self.tl <= high + NEAR).all(axis=1) & (self.th >= low - NEAR).all(axis=1))[0]


def shared_planes(a, b):
    """[(normal, plane offset, overlap area, a point in the overlap)] between two shapes."""
    if (a.low > b.high + NEAR).any() or (b.low > a.high + NEAR).any():
        return []
    ia, ib = a.near(b.low, b.high), b.near(a.low, a.high)
    if not len(ia) or not len(ib):
        return []
    found = {}
    for start in range(0, len(ia), 2000):
        part = ia[start:start + 2000]
        same = (a.n[part] @ b.n[ib].T > 0.9995) & (np.abs(a.d[part][:, None] - b.d[ib][None]) < NEAR)
        for i, j in zip(*np.nonzero(same)):
            p, q = part[i], ib[j]
            if (a.tl[p] > b.th[q] + NEAR).any() or (b.tl[q] > a.th[p] + NEAR).any():
                continue
            n = a.n[p]
            u = np.cross(n, (1, 0, 0) if abs(n[0]) < 0.8 else (0, 1, 0))
            u /= np.linalg.norm(u)
            v = np.cross(n, u)
            area = clip_area(np.stack([a.t[p] @ u, a.t[p] @ v], 1), np.stack([b.t[q] @ u, b.t[q] @ v], 1))
            if area > 0.05:
                key = (*np.round(n, 2), round(a.d[p] * 2) / 2)
                old = found.get(key, (n, a.d[p], 0.0, None))
                middle = (np.maximum(a.tl[p], b.tl[q]) + np.minimum(a.th[p], b.th[q])) / 2
                found[key] = (n, a.d[p], old[2] + area, middle)
    return [f for f in found.values() if f[2] > MIN_AREA]


def part_shape(part):
    return Shape([[part.v[f[0]], part.v[f[i]], part.v[f[i + 1]]] for f in part.f for i in range(1, len(f) - 1)] or np.zeros((0, 3, 3)))


def separate(parts, step=0.2):
    """Pushes the later of two overlapping coplanar faces out by a hair. Returns how many faces moved."""
    shapes, moved = [part_shape(p) for p in parts], 0
    for _ in range(6):
        low, high = np.array([s.low for s in shapes]), np.array([s.high for s in shapes])
        changed = 0
        for j in range(1, len(parts)):
            close = np.nonzero((low[:j] <= high[j] + NEAR).all(axis=1) & (high[:j] >= low[j] - NEAR).all(axis=1))[0]
            planes = {}
            for i in close:
                for n, d, area, _point in shared_planes(shapes[i], shapes[j]):
                    planes[tuple(np.round(n, 2))] = (n, d)
            for n, d in planes.values():
                on = np.abs(parts[j].v @ n - d) < NEAR * 1.5
                parts[j].v[on] += n * step
                changed += 1
            if planes:
                shapes[j] = part_shape(parts[j])
                low[j], high[j] = shapes[j].low, shapes[j].high
        moved += changed
        if not changed:
            break
    return moved


def check_map(folder, name):
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
    cache, items = {}, []

    def mesh(key):
        if key not in cache:
            path = next((p for p in (f"{folder}/{d}/{key}.json" for d in ("Meshes", "Building")) if os.path.exists(p)), None)
            cache[key] = [(g["mat"], np.array(g["v"]).reshape(-1, 3), np.array(g["t"]).reshape(-1, 3)[:, ::-1]) for g in json.load(open(path))["parts"]] if path else []
        return cache[key]

    for p in json.load(open(f"{folder}/placements_{name}.json")):
        a = math.radians(p["yaw"])
        c, s = math.cos(a), math.sin(a)
        tris = []
        for _mat, v, t in mesh(p["mesh"]):
            w = v * p["scale"]
            w = np.stack([w[:, 0] * c - w[:, 1] * s + p["x"], w[:, 0] * s + w[:, 1] * c + p["y"], w[:, 2] + p["z"]], 1)
            tris.append(w[t])
        if tris:
            items.append((p["mesh"], Shape(np.concatenate(tris))))
    pts = np.concatenate([s.t.reshape(-1, 3) for _, s in items])
    tree = BVHTree.FromPolygons([Vector(x) for x in pts], [(3 * k, 3 * k + 1, 3 * k + 2) for k in range(len(pts) // 3)])
    low, high = np.array([s.low for _, s in items]), np.array([s.high for _, s in items])
    report = {}
    for j in range(len(items)):
        for i in np.nonzero((low[:j] <= high[j] + NEAR).all(axis=1) & (high[:j] >= low[j] - NEAR).all(axis=1))[0]:
            for n, d, area, point in shared_planes(items[i][1], items[j][1]):
                if area < 12:
                    continue        # corner of two equal mouldings
                # walk outwards: leaving more solids than are entered means the spot is buried; touching a surface means it is covered
                origin, way, inside, covered = Vector(point + n * 0.2), Vector(n), 0, False
                for step in range(60):
                    hit = tree.ray_cast(origin, way, 600)
                    if hit[0] is None:
                        break
                    leaving = hit[1].dot(way) > 0
                    covered |= step == 0 and not leaving and hit[3] < 0.6
                    inside += 1 if leaving else -1
                    origin = hit[0] + way * 0.02
                if inside > 0 or covered:
                    continue
                key = (items[i][0], items[j][0], tuple(int(x) for x in np.round(n)))
                old = report.get(key, (0, 0.0, None))
                report[key] = (old[0] + 1, old[1] + area, [round(float(x)) for x in point])
    print(f"OVERLAP {name}: {len(items)} models, {len(report)} kinds of visible overlap")
    for key, (count, area, point) in sorted(report.items(), key=lambda x: -x[1][1])[:40]:
        print(f"OVERLAP   {key[0]} / {key[1]} facing {key[2]}: {count}x, {area:.0f} cm2, e.g. at {point}")
    return len(report)


if __name__ == "__main__":
    bad = sum(check_map(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/") + "/Saved/ArtSource", n) for n in sys.argv[sys.argv.index("--") + 1:])
    print("OVERLAP CLEAN" if not bad else "OVERLAP FOUND")