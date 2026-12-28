"""Library floor plan, shared by the Blender modelling scripts and the Unreal map builder. Centimetres; X east, Y north-south."""
import math

WIDTH, DEPTH = 6000, 4500
WALL_HEIGHT = 400       # collision; keeps the camera inside
VISUAL_HEIGHT = 430     # what the player sees
DOOR_HEIGHT = 300
INNER_DOOR_HALF, EXIT_HALF = 110, 150     # half the width of a doorway between rooms, and of an exit
STARTS = (("Teacher", 3000, 1900), ("Student", 300, 3100), ("Student", 5600, 4200), ("Student", 5700, 300))
# (centre x, centre y, size x, size y): zones A-G of the design document
ZONES = [(1000, 3600, 1960, 1760), (3000, 3600, 1960, 1760), (5000, 3600, 1960, 1760),
         (1000, 1800, 1960, 1760), (3000, 1800, 1960, 1760), (5000, 1800, 1960, 1760), (3000, 450, 5960, 860)]
DESK = (180, 90)
TERMINALS = [(500, 4000), (2400, 3100), (3500, 4100), (4500, 4100), (5600, 3000), (350, 1300), (3000, 1500), (5600, 1300), (1500, 350)]
CHAIRS = [(1500, 3200), (2850, 3450), (5000, 3600), (1500, 1300), (3500, 2300), (4600, 1900), (4400, 400)]
# (x, y, yaw of the passage); all stand in doorways
CARTS = [(2000, 1800, 0), (2000, 3600, 0), (4000, 1500, 0), (4000, 3300, 0), (1000, 2700, 90),
         (3000, 2700, 90), (5000, 2700, 90), (600, 900, 90), (3000, 900, 90), (5400, 900, 90)]
# Counters built into the inner walls: a student climbs through, the teacher has to run to the nearest doorway.
VAULTS = [(2000, 4150, 0), (2000, 1250, 0), (4000, 3900, 0), (4000, 2150, 0), (1550, 2700, 90), (2450, 2700, 90), (4450, 2700, 90), (1250, 900, 90), (4650, 900, 90),
          (435, 3800, 90), (5565, 3800, 90)]      # the last two are gaps in a row of tall shelves
VAULT_HALF = 120        # half the width of the opening
VENTS = [(2300, 4200), (1800, 1100), (5750, 2400)]
DOORS = [(3000, 0, -90), (3000, 4500, 90)]      # local +X points outside
# (x, y, size x, size y, height)
SHELVES = [
    (2700, 4100, 60, 500, 250), (3100, 3300, 60, 500, 250), (3250, 3950, 60, 400, 250), (2500, 3600, 400, 60, 250), (3600, 3000, 400, 60, 250),
    (4500, 2300, 60, 400, 250), (4900, 1700, 60, 700, 250), (5300, 2200, 60, 600, 250), (5200, 1250, 400, 60, 250),
    (400, 3400, 60, 400, 120), (1050, 4100, 500, 60, 120), (1500, 3700, 60, 300, 120),
    (165, 3800, 300, 60, 250), (705, 3800, 300, 60, 250), (5835, 3800, 300, 60, 250), (5295, 3800, 300, 60, 250),
    (500, 2300, 300, 60, 120), (1500, 1800, 60, 300, 120), (3600, 1700, 60, 300, 120), (4700, 3100, 60, 400, 250), (900, 450, 60, 300, 120), (3800, 500, 60, 300, 120),
]
WINDOW_WIDTH, WINDOW_SILL, WINDOW_TOP = 190, 95, 350


def wall_runs():
    """(fixed coordinate, start, end, door centres, vertical, side the room is on: +1, -1 or 0 for both)"""
    return [
        (0, 0, WIDTH, [3000], False, 1), (DEPTH, 0, WIDTH, [3000], False, -1),
        (0, 0, DEPTH, [], True, 1), (WIDTH, 0, DEPTH, [], True, -1),
        (2000, 900, DEPTH, [1800, 3600], True, 0), (4000, 900, DEPTH, [1500, 3300], True, 0),
        (2700, 0, WIDTH, [1000, 3000, 5000], False, 0), (900, 0, WIDTH, [600, 3000, 5400], False, 0),
    ]


def vaults_on(run):
    """Positions along this wall where a vault counter is built in."""
    fixed, vertical = run[0], run[4]
    return [y if vertical else x for x, y, yaw in VAULTS if (yaw == 0) == vertical and (x if vertical else y) == fixed]


def wall_segments():
    """Collision boxes (centre x, centre y, size x, size y, is lintel)."""
    out = []
    for run in wall_runs():
        fixed, start, end, gaps, vertical, side = run
        cursor = start
        for gap, half in sorted([(g, EXIT_HALF if side else INNER_DOOR_HALF) for g in gaps] + [(v, VAULT_HALF) for v in vaults_on(run)]) + [(None, 0)]:
            stop = end if gap is None else gap - half
            if stop > cursor:
                mid, length = (cursor + stop) / 2, stop - cursor
                out.append((fixed, mid, 20, length, False) if vertical else (mid, fixed, length, 20, False))
            if gap is not None:
                out.append((fixed, gap, 20, half * 2, True) if vertical else (gap, fixed, half * 2, 20, True))
                cursor = gap + half
    return out


def window_centres(run):
    """Windows only in outer walls, clear of doors, partitions and corners."""
    fixed, start, end, gaps, vertical, side = run
    if side == 0:
        return []
    partitions = [900, 2700] if vertical else [2000, 4000]
    out = []
    at = start + 280
    while at < end - 200:
        if all(abs(at - g) > 330 for g in gaps) and all(abs(at - p) > 160 for p in partitions):
            out.append(at)
        at += 430
    return out


def check():
    """Placement rules of GDD section 8. Straight-line distances, so only a necessary condition."""
    escapes = [(x, y) for x, y, _ in CARTS + VAULTS]
    worst_escape = worst_chair = 0
    for x in range(100, WIDTH, 100):
        for y in range(100, DEPTH, 100):
            worst_escape = max(worst_escape, min(math.dist((x, y), p) for p in escapes))
            worst_chair = max(worst_chair, min(math.dist((x, y), p) for p in CHAIRS))
    if worst_escape > 1200 or worst_chair > 2000 or math.dist(DOORS[0][:2], DOORS[1][:2]) < 3500:
        raise RuntimeError("layout breaks the GDD distance rules")
    return worst_escape, worst_chair


def blocked_areas():
    """(x, y, half x, half y) of everything that already stands in the library."""
    out = [(x, y, sx / 2, sy / 2) for x, y, sx, sy, _ in wall_segments()]
    out += [(x, y, sx / 2, sy / 2) for x, y, sx, sy, _ in SHELVES]
    points = TERMINALS + CHAIRS + VENTS + [p[:2] for p in CARTS + VAULTS + DOORS] + [s[1:] for s in STARTS]
    return out + [(x, y, 120, 120) for x, y in points]


def desk_positions():
    """Open floor only, with room to walk on every side."""
    gap, blocked = 170, blocked_areas()
    half = (DESK[0] / 2, DESK[1] / 2 + 60)
    placed = []
    for y in range(200, DEPTH, 50):
        for x in range(200, WIDTH, 50):
            if all(abs(x - bx) > half[0] + hx + gap or abs(y - by) > half[1] + hy + gap for bx, by, hx, hy in blocked):
                placed.append((x, y))
                blocked.append((x, y, *half))
    return placed
