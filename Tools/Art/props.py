"""Furniture, props and architecture. Run through Tools/BuildArt.ps1."""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import layout as L
from kit import *

BOOKS = [(0.62, 0.10, 0.09), (0.08, 0.28, 0.58), (0.10, 0.42, 0.26), (0.85, 0.50, 0.08), (0.36, 0.16, 0.46), (0.06, 0.40, 0.46), (0.86, 0.80, 0.66), (0.80, 0.26, 0.32), (0.45, 0.62, 0.78)]
GOLD = (1.0, 0.78, 0.40)
RED = (0.70, 0.07, 0.06)
STEEL = (0.75, 0.77, 0.80)
BLUE = (0.10, 0.38, 0.68)
MINT = (0.36, 0.66, 0.54)
OFFWHITE = (0.95, 0.91, 0.82)
GREY = (0.6, 0.6, 0.6)


def shade(c, k):
    return tuple(x * k for x in c)


def shelved_book(x, y, d, t, h, color):
    """Rounded spine at x facing +X; only the faces a player can see."""
    v = []
    for z in (0, h):
        v += [(x - d, y, z), (x - 1.1, y, z), (x, y + t * 0.3, z), (x, y + t * 0.7, z), (x - 1.1, y + t, z), (x - d, y + t, z)]
    faces = [(i, i + 1, i + 7, i + 6) for i in range(5)] + [(6, 7, 8, 9, 10, 11)]
    return Part(v, faces, "Book", color, 50, closed=False)


def row_of_books(rng, length, height, depth, tilt=True):
    """Books standing along Y from 0 to length, spine towards +X, front of the books at x = 0."""
    parts, y = [], 0.0
    while y < length - 3:
        if rng.random() < 0.06:
            y += rng.uniform(4, 12)     # a gap where a book was taken
            continue
        run = rng.random() < 0.3
        color = shade(rng.choice(BOOKS), rng.uniform(0.7, 1.35))
        h0, t0 = height * rng.uniform(0.62, 0.93), rng.uniform(3, 7)
        for _ in range(rng.randint(3, 5) if run else 1):       # sets share a size and colour
            t = t0 if run else rng.uniform(2.6, 7.5)
            if y + t > length:
                return parts
            d = depth * rng.uniform(0.8, 0.97)
            x = -rng.uniform(0, 1.5)
            parts.append(shelved_book(x, y, d, t - 0.25, h0, color))
            if t > 4:
                for z in (0.2, 0.8):
                    g = Part([(x + 0.08, y + 0.8, h0 * z), (x + 0.08, y + t - 1, h0 * z), (x + 0.08, y + t - 1, h0 * z + 0.9), (x + 0.08, y + 0.8, h0 * z + 0.9)],
                             [(0, 1, 2, 3)], "Brass", GOLD, closed=False)
                    g.ao = False
                    parts.append(g)
            y += t
        if tilt and y < length - 36 and rng.random() < 0.08:
            t, h = 4, height * 0.7
            parts.append(box(-depth * 0.42, 0, h / 2, depth * 0.8, t, h, "Book", rng.choice(BOOKS), 0.7).rot("x", -14).move(0, y + 3, 0))
            y += 4 + h * 0.27
    return parts


def lying_book(rng, x, y, z, w=16, d=23, h=4):
    yaw = rng.uniform(-25, 25)
    c = shade(rng.choice(BOOKS), rng.uniform(0.8, 1.3))
    return [p.rot("z", yaw).move(x, y, z) for p in (
        box(0, 0, h - 0.4, w, d, 0.8, "Book", c, 0.3), box(0, 0, 0.4, w, d, 0.8, "Book", c, 0.3),
        box(-w / 2 + 0.4, 0, h / 2, 0.8, d, h, "Book", c, 0.3), box(0.3, 0, h / 2, w - 1.6, d - 1.4, h - 1.4, "Paper", (0.8, 0.72, 0.55), 0.1))]


def book_pile(rng, x, y, z, n):
    out = []
    for _ in range(n):
        h = rng.uniform(3, 5.5)
        out.append(lying_book(rng, x + rng.uniform(-2, 2), y + rng.uniform(-2, 2), z, rng.uniform(13, 17), rng.uniform(20, 25), h))
        z += h
    return out


def open_book(x, y, z, yaw=0):
    parts = []
    for s in (-1, 1):
        page = [(0, 0), (4, 2.2), (9, 2.4), (15, 1.2), (15, 0)]
        p = extrude([(px * s, pz) for px, pz in page], 21, "Paper", (0.82, 0.74, 0.58), "y")
        parts.append(p)
        for k in range(6):
            line = box(s * 8, -7.5 + k * 3, 2.55, 9, 0.5, 0.2, "Ink", (0.1, 0.08, 0.07), 0.02)
            line.ao = False
            parts.append(line)
    parts.append(box(0, 0, -0.3, 32, 23, 0.8, "Book", BOOKS[0], 0.3))
    return [p.rot("z", yaw).move(x, y, z) for p in parts]


def panel(cx, cy, z0, w, h, axis, side, mat="Wood", color=WHITE):
    """Raised frame-and-panel, facing side * axis."""
    out = []

    def slab(du, dz, su, sz, off, t, c):
        p = (cx + side * off, cy + du, z0 + dz, t, su, sz) if axis == "x" else (cx + du, cy + side * off, z0 + dz, su, t, sz)
        out.append(box(*p, mat, c, 0.8))

    f = min(w, h) * 0.13
    slab(0, f / 2, w, f, 0.6, 3, color)
    slab(0, h - f / 2, w, f, 0.6, 3, color)
    slab(-w / 2 + f / 2, h / 2, f, h - 2 * f, 0.6, 3, color)
    slab(w / 2 - f / 2, h / 2, f, h - 2 * f, 0.6, 3, color)
    slab(0, h / 2, w - 3.4 * f, h - 3.4 * f, 0.2, 2.6, shade(color, 1.15))
    slab(0, h / 2, w - 2 * f, h - 2 * f, -0.6, 1.5, shade(color, 0.7))
    return out


# ------------------------------------------------------------------ furniture
def shelf(length, height, seed):
    """Double-sided bookcase along Y, 60 deep, honey-coloured wood."""
    rng = random.Random(seed)
    parts, half, tall = [], length / 2, height > 200
    top = height - 5
    parts.append(box(0, 0, 5, 60, length, 10, "Wood", shade(WHITE, 0.7), 1))
    parts.append(box(0, 0, top / 2, 2.5, length - 6, top, "Wood", shade(WHITE, 0.85), 0.2))
    bays = max(2, round(length / 100))
    bay = length / bays
    for i in range(bays + 1):
        y = max(-half + 2.5, min(half - 2.5, -half + i * bay))
        parts.append(box(0, y, top / 2 + 4, 60, 5, top - 8, "Wood", WHITE, 0.8))
    rows = 5 if tall else 2
    level = (top - 12) / rows
    for r in range(rows + 1):
        parts.append(box(0, 0, 11 + r * level, 58, length - 4, 3.2, "Wood", shade(WHITE, 0.95), 0.6))
    parts.append(box(0, 0, height - 2.5, 64, length + 4, 5, "Wood", shade(WHITE, 1.1), 1.4))
    for s in (-1, 1):       # coloured subject card on both ends
        if tall:
            color = BOOKS[seed % 6]
            parts += [box(0, s * (half + 0.9), 165, 34, 1.4, 44, "Gloss", color, 0.4), box(0, s * (half + 1.7), 172, 26, 0.6, 5, "Gloss", OFFWHITE, 0.2), box(0, s * (half + 1.7), 160, 26, 0.6, 3, "Gloss", OFFWHITE, 0.2)]
    if not tall:
        parts.append(book_pile(rng, 0, rng.uniform(-half * 0.7, half * 0.7), height, 3))
        parts.append(open_book(4, rng.uniform(-half * 0.6, half * 0.6), height + 0.8, 80))
    for r in range(rows):
        for i in range(bays):
            for s in (-1, 1):
                for b in row_of_books(rng, bay - 8, level - 7, 23):
                    b.move(26, -half + i * bay + 4, 12.6 + r * level)
                    parts.append(b if s > 0 else b.rot("z", 180))
    save(f"SM_Shelf_{length}_{height}", parts, ao=0.55, ao_distance=30)


def metal_leg(x, y, h, r=1.6, color=STEEL):
    return [lathe([(r, 2), (r, h)], "Gloss", color, 10, at=(x, y, 0)), lathe([(r * 1.35, 0), (r * 1.35, 3)], "Gloss", (0.15, 0.16, 0.18), 10, at=(x, y, 0))]


def desk_chair(x, y, yaw, color):
    """Ordinary moulded school chair."""
    parts = [box(0, 0, 45, 40, 41, 3, "Gloss", color, 1.4)]
    for sx in (-1, 1):
        for sy in (-1, 1):
            parts += metal_leg(sx * 16, sy * 17, 44, 1.3)
    for s in (-1, 1):
        parts.append(tube([(-16, s * 17, 44), (-21, s * 17, 60), (-24, s * 16, 82)], 1.3, "Gloss", STEEL, 8, 3))
    back = [(-19, 2), (-20, 14), (-18, 27), (-10, 31), (10, 31), (18, 27), (20, 14), (19, 2), (10, 0), (-10, 0)]
    parts.append(extrude(back, 2.6, "Gloss", color).rot("y", -9).move(-21.6, 0, 60))
    return [p.rot("z", yaw).move(x, y, 0) for p in parts]


def pencil_cup(x, y, z, color):
    parts = [lathe([(3.4, 0), (3.6, 9.5), (3.0, 9.5), (2.9, 2)], "Gloss", color, 14, at=(x, y, z))]
    for k, c in enumerate(((0.95, 0.65, 0.08), RED, BLUE)):
        parts.append(tube([(x + 0.6 * k - 0.6, y, z + 2), (x + 2.4 * math.cos(2.1 * k), y + 2.4 * math.sin(2.1 * k), z + 15)], 0.4, "Gloss", c, 6, 1))
    return parts


def reading_desk():
    rng = random.Random(3)
    parts = [box(0, 0, 73.5, 184, 94, 4, "Wood", shade(WHITE, 1.1), 1.4), box(0, 0, 69, 168, 78, 5, "Gloss", OFFWHITE, 0.8)]
    for sx in (-1, 1):
        for sy in (-1, 1):
            parts += metal_leg(sx * 82, sy * 38, 70, 2.6, OFFWHITE)
        parts.append(box(sx * 82, 0, 16, 3, 74, 3, "Gloss", OFFWHITE, 0.8))
    parts += [open_book(-52, -24, 76.4, 5), open_book(46, 25, 76.4, 172), book_pile(rng, 4, 6, 75.5, 4), book_pile(rng, 76, -26, 75.5, 2), pencil_cup(-14, 14, 75.5, MINT)]
    parts += [box(-40, 26, 76, 15, 21, 0.8, "Paper", (0.95, 0.95, 0.92), 0.2).rot("z", 8, about=(-40, 26, 0)), box(50, -20, 77.2, 11, 5, 3, "Cloth", (0.95, 0.62, 0.15), 1)]
    colors = (BLUE, (0.95, 0.62, 0.15), MINT, BLUE)
    for i, (s, x) in enumerate((s, x) for s in (-1, 1) for x in (-45, 45)):
        parts.append(desk_chair(x + rng.uniform(-6, 6), s * (72 + rng.uniform(-4, 8)), -90 * s + rng.uniform(-12, 12), colors[i]))
    save("SM_ReadingDesk", parts, ao=0.55)


# ------------------------------------------------------------------ gameplay props (pivot = actor origin)
def terminal():
    """Library computer; the user stands on the +X side."""
    rng, dark = random.Random(8), (0.045, 0.05, 0.06)
    parts = [box(0, 0, 73, 84, 94, 4, "Wood", shade(WHITE, 1.1), 1.4), box(-30, 0, 45, 3, 86, 50, "Gloss", BLUE, 0.6)]
    for s in (-1, 1):
        parts.append(box(-2, s * 43.5, 36, 74, 4, 71, "Gloss", OFFWHITE, 0.8))
    parts.append(box(2, 28, 40, 62, 26, 58, "Gloss", OFFWHITE, 1))
    for z in (20, 40, 60):
        parts += [box(33.6, 28, z, 1.6, 23, 17, "Gloss", (0.80, 0.82, 0.84), 0.6), box(35, 28, z + 4, 1.6, 9, 1.6, "Gloss", STEEL, 0.4)]
    parts += [box(-4, -30, 24, 44, 19, 44, "Gloss", dark, 1.4), box(18.4, -30, 38, 0.8, 5, 5, "KeypadGlow", WHITE, 0.2)]        # computer case
    # monitor on a stand, keyboard and mouse
    parts += [box(-14, 0, 76, 20, 28, 1.6, "Gloss", dark, 0.6), box(-17, 0, 86, 4, 7, 20, "Gloss", dark, 1), box(-4, 0, 107, 5, 63, 40, "Gloss", dark, 1.4), box(-8, 0, 107, 5, 40, 24, "Gloss", dark, 2)]
    parts.append(box(22, -4, 76, 15, 45, 1.8, "Gloss", (0.82, 0.84, 0.87), 0.6))
    for r in range(4):
        for k in range(12):
            parts.append(box(17 + r * 3.4, -23 + k * 3.45, 77.2, 2.7, 2.8, 1, "Gloss", (0.97, 0.97, 0.97) if (r + k) % 7 else BLUE, 0.3))
    parts += [box(23, 27, 75.4, 20, 18, 0.6, "Cloth", BLUE, 0.2), ellipsoid(23, 27, 76, 5, 3.2, 2.2, "Gloss", (0.90, 0.91, 0.93), 14, 8)]
    parts += [box(-0.9, 25 - k * 7, 122, 0.4, 6, 6, "Paper", c, 0.1) for k, c in enumerate(((1, 0.84, 0.25), (1, 0.55, 0.6)))]       # sticky notes
    parts += [book_pile(rng, 14, -37, 75, 3), pencil_cup(-10, 38, 75, (0.95, 0.62, 0.15))]
    save("SM_Terminal", parts, ao=0.55)
    # a mesh of its own, so the game can switch the picture
    save("SM_TerminalScreen", [Part([(-1.1, -29, 89.5), (-1.1, 29, 89.5), (-1.1, 29, 125.5), (-1.1, -29, 125.5)], [(0, 1, 2, 3)], "Screen", WHITE, uv=[(1, 1), (0, 1), (0, 0), (1, 0)], closed=False)], ao=0)


def picture(name, y0, z0, w, h, x=0.0, flip=False):
    """Textured rectangle centred on (y0, z0), facing +X (or -X when flipped)."""
    v = [(x, y0 - w / 2, z0 - h / 2), (x, y0 + w / 2, z0 - h / 2), (x, y0 + w / 2, z0 + h / 2), (x, y0 - w / 2, z0 + h / 2)]
    uv = [(1, 1), (0, 1), (0, 0), (1, 0)]
    if flip:
        uv = [(1 - a, b) for a, b in uv]
    p = Part(v, [(3, 2, 1, 0) if flip else (0, 1, 2, 3)], name, WHITE, uv=uv, closed=False)
    p.ao = False
    return p


def detention_chair():
    """Big red chair on a small stage; the student has to stand on it."""
    parts = [box(0, 0, 3, 78, 78, 6, "Wood", shade(WHITE, 0.9), 1.2)]
    for s in (-1, 1):       # yellow edge tape
        parts += [box(s * 36.5, 0, 6.2, 4, 76, 0.6, "Gloss", (0.98, 0.75, 0.08), 0.1), box(0, s * 36.5, 6.2, 69, 4, 0.6, "Gloss", (0.98, 0.75, 0.08), 0.1)]
        for x in (-26, 26):
            parts += [p.move(z=6) for p in metal_leg(x, s * 26, 44, 2.4)]
        parts.append(tube([(-26, s * 26, 48), (-29, s * 26, 80), (-31, s * 26, 128)], 2.2, "Gloss", STEEL, 10, 3))
    parts += [box(0, 0, 52.5, 62, 62, 5, "Gloss", RED, 2.2)]
    parts += [box(-30.5, 0, 82, 4, 56, 16, "Gloss", RED, 1.6), box(-31, 0, 120, 4, 72, 38, "Gloss", RED, 1.6), picture("Detention", 0, 120, 66, 33, -28.8)]
    save("SM_DetentionChair", parts, ao=0.5)


def counter():
    rng = random.Random(4)
    parts = [box(0, 0, 4, 60, 230, 8, "Gloss", (0.30, 0.33, 0.38), 1), box(0, 0, 46, 62, 234, 78, "Gloss", OFFWHITE, 1.5), box(0, 0, 87.5, 74, 244, 5, "Wood", shade(WHITE, 1.1), 1.6)]
    for s in (-1, 1):
        parts += [box(s * 31.4, 0, 66, 1.4, 226, 7, "Gloss", BLUE, 0.4), box(s * 31.4, 0, 55, 1.4, 226, 3, "Gloss", (0.98, 0.75, 0.08), 0.3)]
        for y in (-58, 58):
            parts.append(box(s * 31.2, y, 30, 1, 1.4, 44, "Gloss", (0.70, 0.72, 0.74), 0.2))
    parts += [open_book(4, -58, 90.8, 88), book_pile(rng, -6, 82, 90, 3), pencil_cup(-14, 40, 90, MINT)]
    parts.append(lathe([(6, 0), (6, 1.2), (5.4, 1.4), (5, 3.6), (3, 5.4), (0.8, 6), (0.8, 7.2), (0.2, 7.5)], "Brass", STEEL, 16, at=(14, 18, 90)))
    save("SM_Counter", parts, ao=0.5)


def exit_door():
    """300 x 300 double door; local +X is outside, so the players see the -X side."""
    color = (0.08, 0.36, 0.42)

    def leaf(s):
        out = [box(0, s * 74.5, 52, 7, 145, 102, "Gloss", color, 0.8), box(0, s * 74.5, 284, 7, 145, 26, "Gloss", color, 0.8)]
        for y in (14, 135):
            out.append(box(0, s * y, 187, 7, 24, 170, "Gloss", color, 0.8))
        out.append(box(0, s * 74.5, 187, 2, 100, 170, "Glass", WHITE, 0.2))
        for f in (-1, 1):
            out += [box(f * 9, s * 74, 104, 3, 118, 6, "Gloss", STEEL, 1.2), box(f * 5.5, s * 22, 104, 6, 5, 8, "Gloss", STEEL, 0.8), box(f * 5.5, s * 126, 104, 6, 5, 8, "Gloss", STEEL, 0.8),
                    box(f * 4, s * 74.5, 20, 1.4, 138, 26, "Gloss", STEEL, 0.4)]
        return out

    def keypad():
        out = [box(-15, 176, 125, 6, 32, 50, "Gloss", (0.10, 0.11, 0.13), 2), box(-18.4, 176, 141, 1.2, 25, 9, "KeypadGlow", WHITE, 0.4)]
        for r in range(4):
            for c in range(3):
                out.append(box(-18.6, 167 + c * 9, 131 - r * 8, 2, 6.8, 6, "Gloss", (0.92, 0.93, 0.94), 0.8))
        return out

    def frame():
        out = [box(0, s * 155.4, 152.5, 28, 12, 305, "Gloss", OFFWHITE, 1.2) for s in (-1, 1)] + [box(0, 0, 305, 28, 323, 12, "Gloss", OFFWHITE, 1.2)]
        for f in (-1, 1):       # lit exit sign over the door
            out += [box(f * 17.2, 0, 338, 7, 106, 38, "Gloss", STEEL, 1), picture("Exit", 0, 338, 100, 31, f * 21.2, f < 0)]
        return out

    save("SM_ExitDoor", leaf(1) + leaf(-1) + frame() + keypad(), ao=0.45)
    opened = [p.rot("z", 95 * -s, about=(0, s * 148, 0)) for s in (1, -1) for p in _flat(leaf(s))]
    save("SM_ExitDoorOpen", opened + frame() + keypad(), ao=0.45)


# ------------------------------------------------------------------ decoration
def light_panel():
    """Flat ceiling light, hangs from z = 0 down."""
    lamp = box(0, 0, -5.4, 114, 54, 1.4, "LampWhite", WHITE, 0.3)
    lamp.ao = False
    save("SM_LightPanel", [box(0, 0, -2.5, 122, 62, 5, "Gloss", OFFWHITE, 1), lamp], ao=0.3)


def desk_lamp():
    """Reading lamp; its light is placed by build_maps.py."""
    coral = (0.86, 0.20, 0.13)
    save("SM_DeskLamp", [lathe([(8.5, 0), (8.5, 1.4), (6.5, 2.4), (1.4, 3.0)], "Gloss", coral, 28), tube([(0, 0, 2), (0, 0, 20), (0, 1.5, 32), (0, 9, 38.5), (0, 14, 37)], 1.0, "Gloss", STEEL, 10, 5),
                         lathe([(13.0, 0), (12.2, 5), (9.0, 10), (4.0, 13), (2.0, 14.5)], "Gloss", coral, 32).move(0, 15, 25), lathe([(11.6, -0.5), (11.6, 0.4)], "LampWarm", WHITE, 32).move(0, 15, 25)], ao=0.3)


def wall_art():
    """Posters, notice board and wall clock; wall at x = 0, facing +X, centred on z = 0."""
    for i in range(3):
        save(f"SM_Poster{i}", [box(1, 0, 0, 2, 78, 102, "Wood", shade(WHITE, 1.1), 0.6), picture(f"Poster{i}", 0, 0, 72, 96, 2.2)], ao=0)
    save("SM_NoticeBoard", [box(1.5, 0, 0, 3, 200, 128, "Wood", WHITE, 1), picture("Board", 0, 0, 190, 118, 3.2)], ao=0)
    parts = [lathe([(23, 0), (24, 2), (24, 5), (21.5, 6)], "Gloss", BLUE, 32).rot("y", 90), lathe([(21.5, 4.6), (0.3, 4.9)], "Gloss", (0.97, 0.97, 0.95), 32).rot("y", 90)]
    for k in range(12):
        parts.append(box(5.4, 0, 18, 0.6, 1.4, 4 if k % 3 else 6, "Gloss", (0.10, 0.12, 0.16), 0.1).rot("x", 30 * k))
    parts += [box(6, 0, 5.5, 0.6, 1.8, 13, "Gloss", (0.10, 0.12, 0.16), 0.1).rot("x", 60), box(6.4, 0, 8, 0.6, 1.2, 18, "Gloss", RED, 0.1).rot("x", -30)]
    save("SM_WallClock", parts, ao=0)


def plant():
    """Tall potted plant."""
    rng = random.Random(6)
    parts = [lathe([(15, 0), (17, 3), (21, 36), (22.5, 37), (22.5, 41), (19, 41), (18, 34)], "Gloss", (0.93, 0.93, 0.90), 24), lathe([(18.5, 33), (18.5, 35)], "Paper", (0.18, 0.10, 0.06), 20)]
    for k in range(17):
        a = k * 2.4
        reach, h = 20 + 26 * (k % 5) / 4, 128 - 5 * (k % 5) * 3 + rng.uniform(-8, 8)
        c, s = math.cos(a), math.sin(a)
        g = (0.12 + 0.10 * rng.random(), 0.42 + 0.16 * rng.random(), 0.13)
        parts.append(loft([(3 * c, 3 * s, 34, 0.6, 0.9), (reach * 0.3 * c, reach * 0.3 * s, h * 0.65, 0.6, 1.0), (reach * 0.6 * c, reach * 0.6 * s, h, 0.7, 7), (reach * c, reach * s, h + 4, 0.6, 8), (reach * 1.35 * c, reach * 1.35 * s, h - 8, 0.4, 4), (reach * 1.5 * c, reach * 1.5 * s, h - 18, 0.1, 0.2)],
                          "Leaf", g, 8, 4, up=(-s, c, 0)))
    save("SM_Plant", parts, ao=0.5)


def rugs():
    # 1 and 3 lie under the reading desks, which stand at least 350 apart, so these never overlap
    for i, (w, d, look) in enumerate(((620, 420, 0), (340, 290, 1), (900, 260, 0), (340, 290, 0))):
        p = Part([(-w / 2, -d / 2, 1.2), (w / 2, -d / 2, 1.2), (w / 2, d / 2, 1.2), (-w / 2, d / 2, 1.2)], [(0, 1, 2, 3)], f"Rug{look}", WHITE, uv=[(0, 0), (1, 0), (1, 1), (0, 1)], closed=False)
        p.ao = False
        save(f"SM_Rug{i}", [p], ao=0)


def emblem_rug():
    """Round rug, 460 across, with the library's emblem."""
    seg, r = 64, 230
    ring = [(math.cos(2 * math.pi * k / seg), math.sin(2 * math.pi * k / seg)) for k in range(seg)]
    p = Part([(r * c, r * s, 1.2) for c, s in ring], [tuple(range(seg))], "Emblem", WHITE, uv=[(0.5 + 0.5 * s, 0.5 - 0.5 * c) for c, s in ring], closed=False)
    p.ao = False
    save("SM_RugRound", [p], ao=0)


def fairy_lights():
    """A 400 long string of warm little lamps along Y; the wall is at x = 0 and the string hangs from z = 0."""
    droop = lambda y: -24 * (1 - (y % 200 / 100 - 1) ** 2)       # two arcs, so neighbours join up
    points = [(4, y, droop(y)) for y in range(0, 401, 25)]
    parts = [tube(points, 0.45, "Gloss", (0.05, 0.09, 0.10), 5, 1)]
    for k in range(10):
        y = 20 + 40 * k
        z = droop(y)
        bulb = ellipsoid(4, y, z - 4.6, 2.1, 2.1, 3.0, ("LampWarm", "BulbPink", "LampWarm", "BulbMint")[k % 4], WHITE, 8, 6)
        bulb.ao = False
        parts += [box(4, y, z - 1.2, 1.8, 1.8, 2.4, "Gloss", (0.05, 0.09, 0.10), 0.2), bulb]
    parts += [box(2, y, 0, 4, 1.6, 1.6, "Gloss", STEEL, 0.2) for y in (0.8, 200, 399.2)]
    save("SM_FairyLights", parts, ao=0)


# ------------------------------------------------------------------ architecture
def wall_face(u0, u1, windows, doors, vaults, thick, side, door_half):
    """
    One visible face of a wall: white paint above a mint-green dado. Local space: u along Y, wall core x in [-thick, 0], room on +X.
    windows / doors / vaults: centres along u. The vault counters are separate models that stand in their openings.
    """
    H, parts, dado = L.VISUAL_HEIGHT, [], 100

    def rect(a, b, z0, z1, mat="Paint", c=OFFWHITE, t=thick, x=0.0, bevel=0.05):
        if b - a > 0.5 and z1 - z0 > 0.5:
            parts.append(box(x - t / 2, (a + b) / 2, (z0 + z1) / 2, t, b - a, z1 - z0, mat, c, bevel))

    openings = [(w - L.WINDOW_WIDTH / 2, w + L.WINDOW_WIDTH / 2, L.WINDOW_SILL, L.WINDOW_TOP) for w in windows] + [(d - door_half, d + door_half, 0, L.DOOR_HEIGHT) for d in doors] + [(v - L.VAULT_HALF - 6, v + L.VAULT_HALF + 6, 0, L.DOOR_HEIGHT) for v in vaults]
    cursor = u0
    for a, b, sill, top in sorted(openings) + [(u1, u1, 0, 0)]:
        rect(cursor, a, 0, H)
        rect(cursor, a, 10, dado, c=MINT, t=1.2, x=1.2)
        rect(cursor, a, dado, dado + 4, "Gloss", OFFWHITE, 2.2, 2.2, 0.5)
        rect(cursor, a, 0, 10, "Gloss", (0.30, 0.33, 0.38), 2, 2, 0.5)
        if b > a:
            rect(a, b, top, H)
            if sill:
                rect(a, b, 0, sill)
                rect(a, b, 10, sill - 3, c=MINT, t=1.2, x=1.2)
                rect(a, b, 0, 10, "Gloss", (0.30, 0.33, 0.38), 2, 2, 0.5)
                rect(a - 6, b + 6, sill - 4, sill, "Gloss", OFFWHITE, 18, 12, 1)
            else:       # plain wooden door frame
                for e, s in ((a, 1), (b, -1)):
                    rect(min(e, e + s * 8), max(e, e + s * 8), 0, top, "Wood", WHITE, thick + 3, 3, 0.8)
                    rect(min(e, e - s * 8), max(e, e - s * 8), 0, top + 8, "Wood", WHITE, 3, 3, 0.8)
                rect(a - 8, b + 8, top, top + 8, "Wood", WHITE, 3, 3, 0.8)
        cursor = b
    rect(u0, u1, H - 8, H, "Gloss", OFFWHITE, 5, 5, 1)
    return parts


VIEW_SLICE = 762 / 4096     # one window of the painting in paint.ps1; keeps the proportions of the glass


def window():
    """White sliding window for one opening, in the wall plane at x = 0; the glass is a separate mesh because it must not block the sun."""
    w, sill, top = L.WINDOW_WIDTH, L.WINDOW_SILL, L.WINDOW_TOP
    mid = (sill + top) / 2
    parts = [box(0, 0, mid, 7, 6, top - sill, "Gloss", OFFWHITE, 0.8), box(0, 0, top - 62, 6, w, 5, "Gloss", OFFWHITE, 0.8)]
    parts += [box(0, s * (w / 2 - 3), mid, 9, 6, top - sill, "Gloss", OFFWHITE, 0.8) for s in (-1, 1)] + [box(0, 0, z, 9, w, 6, "Gloss", OFFWHITE, 0.8) for z in (sill + 3, top - 3)]
    save("SM_WindowFrame", parts, ao=0.2)
    # five slices of one wide painting, so neighbouring windows differ; only slice 0 has the moon
    for i in range(5):
        glass = picture("View", 0, mid, w, top - sill)
        glass.uv = [((i + 0.01 + 0.98 * u) * VIEW_SLICE, v) for u, v in glass.uv]
        save(f"SM_WindowGlass{i}", [glass], ao=0)
    outside = picture("View", 0, 0, 3000, 1500)
    outside.uv = [((1 + 3.9 * u) * VIEW_SLICE, v) for u, v in outside.uv]
    save("SM_Outside", [outside], ao=0)


def curtain():
    """Light curtains drawn to both sides of a window; wall at x = 0, room on +X."""
    w, top = L.WINDOW_WIDTH, L.WINDOW_TOP + 14
    parts = [tube([(12, -w / 2 - 34, top), (12, w / 2 + 34, top)], 1.6, "Gloss", STEEL, 10, 1)]
    for s in (-1, 1):
        verts, faces, cols, rows = [], [], 30, 8
        for j in range(rows + 1):
            t = j / rows
            for i in range(cols + 1):
                u = i / cols
                verts.append((12 + 4.2 * math.sin(u * math.pi * 9) * (0.7 + 0.3 * t), s * (w / 2 - 10 + u * 40), top - t * (top - 78)))
        for j in range(rows):
            for i in range(cols):
                a = j * (cols + 1) + i
                f = (a, a + 1, a + cols + 2, a + cols + 1)
                faces += [f, f[::-1]]
        front = Part(verts, faces[::2], "Velvet", (0.62, 0.80, 0.90), 80, closed=False)
        n, _ = corner_normals(front)
        if sum(x[0] for x in n) < 0:
            front.f = [f[::-1] for f in front.f]
        parts.append(front)
    save("SM_Curtain", parts, ao=0.35, ao_distance=10)

def cart_body(rng):
    """Standing trolley around the origin, 56 x 56 x 176."""
    parts = []
    for sx in (-1, 1):
        for sy in (-1, 1):
            parts.append(box(sx * 25, sy * 25, 92, 4, 4, 160, "Gloss", (0.30, 0.62, 0.80), 1))
            parts.append(ellipsoid(sx * 25, sy * 25, 174, 3.0, 3.0, 3.0, "Gloss", STEEL, 10, 8))
            parts.append(lathe([(1, -2), (5.5, -2), (5.5, 2), (1, 2)], "Iron", GREY, 14).rot("x", 90).move(sx * 25, sy * 25, 6))
    for z in (14, 54, 94, 134):
        parts.append(box(0, 0, z, 56, 56, 4, "Wood", WHITE, 1.2))
    parts.append(box(0, 0, 168, 58, 58, 4, "Wood", WHITE, 1.4))
    for z in (16, 56, 96, 136):
        for s in (-1, 1):
            books = row_of_books(rng, 46, 31, 24)
            parts += [b.move(25, -23, z) if s > 0 else b.move(25, -23, z).rot("z", 180) for b in books]
    return parts


def book_cart():
    rng = random.Random(21)
    parts = [p.move(0, 75, 0) for p in _flat(cart_body(rng) + book_pile(rng, 0, 0, 170, 2))]
    save("SM_BookCart", parts)
    # on its side across the doorway, books spilled over the rest of the gap
    fallen = [p.move(0, 0, -88).rot("x", 90).rot("y", 7).move(0, 18, 33) for p in _flat(cart_body(random.Random(21)))]
    for i in range(30):
        y = rng.uniform(-104, -58)
        reach = 1 - abs(y + 82) / 40
        c = shade(rng.choice(BOOKS), rng.uniform(0.7, 1.3))
        x, z = rng.uniform(-26, 26), rng.uniform(2, 14 + 62 * max(0, reach))
        fallen.append(box(0, 0, 0, rng.uniform(15, 20), rng.uniform(21, 28), rng.uniform(3, 6), "Book", c, 0.7)
                      .rot("x", rng.uniform(-40, 40)).rot("y", rng.uniform(-40, 40)).rot("z", rng.uniform(0, 180)).move(x, y, z))
    for i in range(12):
        fallen.append(box(0, 0, 0, 14, 20, 0.3, "Paper", (0.8, 0.74, 0.6), 0.05).rot("x", rng.uniform(-6, 6)).rot("z", rng.uniform(0, 180))
                      .move(rng.uniform(-60, 60), rng.uniform(-100, 100), rng.uniform(0.5, 1.4)))
    fallen.append(extrude([(-104, 0), (-58, 0), (-62, 40), (-80, 56), (-98, 36)], 42, "Book", shade(BOOKS[5], 0.6)))
    save("SM_BookCartDropped", fallen)


def vent():
    def base():
        out = [box(0, 0, 4, 104, 104, 8, "Stone", GREY, 2)]
        for s in (-1, 1):
            out += [box(s * 46, 0, 26, 8, 100, 40, "Iron", shade(GREY, 0.8), 1.5), box(0, s * 46, 26, 84, 8, 40, "Iron", shade(GREY, 0.8), 1.5)]
            for y in (-38, -13, 13, 38):
                out += [ellipsoid(s * 50, y, 38, 1.4, 1.8, 1.8, "Brass", GOLD, 6, 5), ellipsoid(y, s * 50, 38, 1.8, 1.4, 1.8, "Brass", GOLD, 6, 5)]
        return out

    def grate():
        out = [box(0, -44, 0, 96, 6, 5, "Iron", GREY, 1), box(0, 44, 0, 96, 6, 5, "Iron", GREY, 1), box(-45, 0, 0, 6, 84, 5, "Iron", GREY, 1), box(45, 0, 0, 6, 84, 5, "Iron", GREY, 1)]
        for i in range(7):
            out.append(box(-33 + i * 11, 0, 0, 3.4, 84, 3.4, "Iron", GREY, 0.8))
        out += [box(0, 0, 1, 84, 4, 4, "Iron", GREY, 0.8)]
        return out

    hole = box(0, 0, 14, 84, 84, 12, "Ink", (0.01, 0.01, 0.012), 0.5)
    save("SM_Vent", base() + [hole] + [p.move(z=47) for p in grate()])
    glow = box(0, 0, 24, 83, 83, 1, "VentGlow", (1.0, 0.45, 0.10), 0.1)
    glow.ao = False
    save("SM_VentOpen", base() + [hole, glow] + [p.rot("y", -68).move(-62, 0, 48) for p in grate()])


def globe():
    parts = []
    for k in range(3):
        a = 2 * math.pi * k / 3
        c, s = math.cos(a), math.sin(a)
        parts.append(loft([(30 * c, 30 * s, 2, 3, 3), (18 * c, 18 * s, 14, 2.6, 2.6), (22 * c, 22 * s, 40, 2.6, 2.6), (31 * c, 31 * s, 64, 2.4, 2.4)], "Wood", WHITE, 8, 4))
    ring = [(36 * math.cos(2 * math.pi * k / 28), 36 * math.sin(2 * math.pi * k / 28), 66) for k in range(29)]
    parts.append(loft([(*p, 3.4, 2) for p in ring], "Wood", WHITE, 8, 1, up=(0, 0, 1)))

    def land(p, c):
        x, y, z = (p - np.array([0, 0, 70])) / 30
        n = math.sin(3.1 * x + 1.3) * math.cos(2.7 * y - 0.6) + 0.7 * math.sin(4.3 * z + 2 * x) + 0.4 * math.sin(7 * y + 5 * z)
        return np.array((0.30, 0.62, 0.22) if n > 0.25 else (0.14, 0.46, 0.80))

    parts.append(ellipsoid(0, 0, 70, 30, 30, 30, "Paper", WHITE, 40, 26).paint(land).rot("x", 23, about=(0, 0, 70)))
    parts.append(tube([(0, 33 * math.cos(a), 70 + 33 * math.sin(a)) for a in [2 * math.pi * k / 28 for k in range(29)]], 1.1, "Brass", GOLD, 6, 1))
    save("SM_Globe", parts)


def floor_clutter():
    rng = random.Random(12)
    for i in range(3):
        parts = [book_pile(rng, 0, 0, 0, 7 - i), book_pile(rng, 20, 16, 0, 4), book_pile(rng, -16, 22, 0, 3)]
        parts.append(box(-6, -18, 12, 16, 24, 4, "Book", BOOKS[i], 0.7).rot("x", 58))
        save(f"SM_BookPile{i}", parts)
    papers = [box(0, 0, 0, 15, 21, 0.25, "Paper", (0.78, 0.71, 0.56), 0.04).rot("z", rng.uniform(0, 180)).move(rng.gauss(0, 45), rng.gauss(0, 45), 1.4 + k * 0.05) for k in range(16)]
    save("SM_Papers", papers, ao=0)


def ladder():
    """Library ladder leaning against a tall shelf face at x = 0, standing on the +X side."""
    parts = []
    for s in (-1, 1):
        parts.append(box(0, s * 21, 125, 5, 4, 250, "Wood", shade(WHITE, 1.3), 1))
    for k in range(8):
        parts.append(box(0, 0, 22 + k * 30, 6, 40, 3, "Wood", shade(WHITE, 1.4), 0.8))
    parts = [p.rot("y", -11) for p in parts]
    save("SM_Ladder", [p.move(50, 0, 0) for p in parts])


def architecture():
    walls, i = L.wall_runs(), 0
    for index, run in enumerate(walls):
        fixed, start, end, gaps, vertical, side = run
        windows = L.window_centres(run)
        # split long runs so the renderer can cull and light them piece by piece
        cuts = [start] + [c for c in ([900, 2700] if vertical else [2000, 4000]) if start < c < end] + [end]
        for a, b in zip(cuts, cuts[1:]):
            for face in ((side,) if side else (1, -1)):
                win, dr, vt = ([p for p in places if a <= p <= b] for places in (windows, gaps, L.vaults_on(run)))
                thick = 30 if side else 10
                parts = list(_flat(wall_face(a, b, win, dr, vt, thick, face, L.EXIT_HALF if side else L.INNER_DOOR_HALF)))
                base = 10 if side else 10
                for p in parts:
                    if vertical:
                        if face > 0:
                            p.move(x=base)
                        else:
                            p.scale(x=-1).move(x=-base)
                        p.move(x=fixed)
                    else:       # run along X: swap axes
                        x, y = p.v[:, 0].copy(), p.v[:, 1].copy()
                        p.v[:, 0], p.v[:, 1] = y, x + base
                        p.f = [f[::-1] for f in p.f]
                        if face < 0:
                            p.scale(y=-1)
                        p.move(y=fixed)
                save(f"SM_Wall_{i:02}", parts, ao=0.6, ao_distance=22, folder="Building")
                i += 1
    # suspended ceiling and floors
    H = L.VISUAL_HEIGHT
    for n, (x, y, sx, sy) in enumerate(L.ZONES):
        parts = [box(x, y, H + 6, sx + 40, sy + 40, 12, "Paint", OFFWHITE, 0.1)]
        nx, ny = round(sx / 120), round(sy / 120)
        for k in range(nx + 1):
            parts.append(box(x - sx / 2 + k * sx / nx, y, H - 0.4, 2.4, sy + 20, 1, "Gloss", (0.70, 0.71, 0.72), 0.1))
        for k in range(ny + 1):
            parts.append(box(x, y - sy / 2 + k * sy / ny, H - 0.4, sx + 20, 2.4, 1, "Gloss", (0.70, 0.71, 0.72), 0.1))
        save(f"SM_Ceiling_{n}", parts, ao=0, folder="Building")
        save(f"SM_Floor_{n}", [box(x, y, -5, sx + 40, sy + 40, 10, "Terrazzo" if n == 6 else "Parquet", WHITE, 0.05)], ao=0, folder="Building")
    save("SM_Column", [box(0, 0, H / 2, 44, 44, H, "Paint", OFFWHITE, 1.5), box(0, 0, 55, 46, 46, 90, "Paint", MINT, 1.5), box(0, 0, 5.5, 47, 47, 11, "Gloss", (0.30, 0.33, 0.38), 0.8)], ao=0.3)

def plan_walls(key):
    """Walls and floor of one of the four plans in plans.py, as SM_Map<key>_*."""
    import plans
    p, i = plans.PLANS[key](), 0
    runs = [(v, f, a, b, ex, [], win, side) for v, f, a, b, ex, side, win in plans.outer(p)]
    for v, f, a, b, gaps, kind in p.runs:
        if kind == "wall":
            runs.append((v, f * 100, a * 100, b * 100, [g * 100 for g, k in gaps if k != "W"], [g * 100 for g, k in gaps if k == "W"], [], 0))
    for vertical, fixed, start, end, doors, vaults, windows, side in runs:
        # long walls in pieces, cut where nothing is built in
        cuts, busy = [start], doors + vaults + windows
        for n in range(1, round((end - start) / 1500)):
            want = start + n * 1500
            free = [c for c in range(int(want) - 500, int(want) + 501, 20) if all(abs(c - o) > 175 for o in busy)]
            if free:
                cuts.append(min(free, key=lambda c: abs(c - want)))
        for a, b in zip(cuts, cuts[1:] + [end]):
            pieces = []
            for face in ((side,) if side else (1, -1)):
                inside = [[o for o in places if a <= o <= b] for places in (windows, doors, vaults)]
                parts = list(_flat(wall_face(a, b, *inside, 30 if side else 10, face, L.EXIT_HALF if side else L.INNER_DOOR_HALF)))
                for q in parts:
                    if vertical:
                        q.move(x=10) if face > 0 else q.scale(x=-1).move(x=-10)
                        q.move(x=fixed)
                    else:
                        x, y = q.v[:, 0].copy(), q.v[:, 1].copy()
                        q.v[:, 0], q.v[:, 1] = y, x + 10
                        q.f = [f[::-1] for f in q.f]
                        if face < 0:
                            q.scale(y=-1)
                        q.move(y=fixed)
                pieces += parts
            save(f"SM_Map{key}_Wall_{i:02}", pieces, ao=0.6, ao_distance=22)
            i += 1
    stone = {"A": [(22, 15, 38, 30)], "B": [(0, 0, 60, 5), (0, 14, 60, 17.6), (0, 27.6, 60, 31), (0, 40, 60, 45)], "C": [(0, 20, 60, 25)], "D": [(20, 0, 40, 45)]}[key]
    floor = [box(L.WIDTH / 2, L.DEPTH / 2, -5, L.WIDTH + 40, L.DEPTH + 40, 10, "Parquet", WHITE, 0.05)]
    floor += [box((a + c) * 50, (b + d) * 50, -4.8, (c - a) * 100, (d - b) * 100, 10, "Terrazzo", WHITE, 0.05) for a, b, c, d in stone]
    save(f"SM_Map{key}_Floor", floor, ao=0)


PLAN_SHELVES = (100, 140, 190, 240)     # short pieces beside the gaps; the longer ones come from L.SHELVES


def main():
    L.check()
    job = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "all"
    if job in ("all", "building"):
        architecture()
    if job == "building":
        return
    for key in "ABCD":
        if job in ("all", "plan" + key):
            plan_walls(key)
    for length in PLAN_SHELVES if job in ("all", "planshelves") else []:
        shelf(length, 250, seed=length + 250)
    if job.startswith("plan"):
        return
    for x, y, sx, sy, h in L.SHELVES if job in ("all", "shelves") else []:
        key = (max(sx, sy), h)
        if key not in done:
            done.add(key)
            shelf(*key, seed=key[0] + key[1])
    if job == "shelves":
        return
    for build in (reading_desk, terminal, detention_chair, book_cart, counter, vent, exit_door, light_panel, desk_lamp, wall_art, globe, plant, floor_clutter, ladder, rugs, window, curtain, emblem_rug, fairy_lights):
        build()


done = set()
from kit import _flat  # noqa: E402  (star import skips underscore names)

if __name__ == "__main__":
    main()
    print("ART PROPS DONE")
