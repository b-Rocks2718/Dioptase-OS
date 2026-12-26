"""Tools shared by the hotel and the wheel. All coordinates are region metres,
with the high corner exclusive as in carve.Place. Rectangles use the two axes
left on a surface in x, y, z order. Finish the architecture before furnishing
so the clearances of puzzle panels, doors and windows are known.

For example, in a Place extending past the box on every side,

    from kits import hotel
    box = hotel.room(c, 2, 2, 2, 14, 12, 7, "hall", seed=4,
                     keep=[("e", 5, 3, 10, 6, "hotel_plain")])
    hotel.window(c, "n", 5, 12, 3, wide=6)
    hotel.doorway(c, 6, 2, 2, "s")
    hotel.furnish(c, box, "hall", seed=4, avoid=[(6, 3, 8, 10)])

Window and door coordinates lie on the interior wall plane, at the low end
of the span. A door cuts the next cell outward and needs space beyond it.
Use avoid for walkways outside the central cross. Entries can be XY or XYZ
points, XY rectangles or XYZ boxes, with the low corner before the high.
"""
from functools import lru_cache
import json
import math
from pathlib import Path
import random

from carve import SIDES

CLEARANCE = 1.2  # Keep a body and its run-up clear of decorative furniture.
BLOCK_LIMIT = 250  # Count every detail level, even if only one is drawn.


# Decal ink is BGR, as packed in gen_decals.py. No luminous bit on wool.
YARN = {"idle": "CE3", "yield": "99F", "spin": "5F9", "halt": "FD9"}


def yarn(c, who, path, look="-z", *, end=False, knit=False, when=None):
    """Lay a strand through the centres of metre squares on a single surface.
    Use world XYZ at bends and ends, one axis per run, e.g.
    kits.yarn(c, "yield", [(3.5, 4.5, 2), (8.5, 4.5, 2), (8.5, 7.5, 2)], end=True).
    The dye is chosen by name. The thread continues half a metre past each
    end unless end=True coils the last square. For a wall give the direction
    one looks at it. With knit=True lay IDLE's broad scarf instead. If
    when is given the strand appears only while that signal is on.
    """
    if who not in YARN or look not in ("+x", "-x", "+y", "-y", "+z", "-z"):
        raise ValueError(f"{c.title}: unknown yarn owner {who!r} or face {look!r}")
    normal = "xyz".index(look[1])
    u, v = (a for a in range(3) if a != normal)
    flip = -1 if look in ("+x", "-y") else 1
    points, turns = [], []
    for a, b in zip(path, path[1:]):
        dx, dy = flip*(b[u]-a[u]), b[v]-a[v]
        n = round(abs(dx) + abs(dy))
        if (a[normal] != b[normal] or dx*dy or not n or
                not math.isclose(abs(dx)+abs(dy), n)):
            raise ValueError(f"{c.title}: yarn needs whole metre runs on {look}, got {a} to {b}")
        direction = 0 if dx > 0 else 2 if dx < 0 else 1 if dy > 0 else 3
        for i in range(n):
            points.append(tuple(x+(y-x)*i/n for x, y in zip(a, b)))
            turns.append(direction)
    if not points:
        raise ValueError(f"{c.title}: yarn needs at least two different points")
    if path[0] != path[-1]:
        points.append(path[-1])
        turns.append(turns[-1])
        turns.append(turns[0])  # no bend at the start of an open strand
    visible = " when="+when if when else ""
    for i, (x, y, z) in enumerate(points):
        rot, before = turns[i], turns[i-1]
        if rot != before:
            if (rot-before) % 4 == 2:
                raise ValueError(f"{c.title}: yarn doubles back at {points[i]}")
            # The unrotated corner enters from the left and leaves at the top.
            rot = before if (rot-before) % 4 == 1 else (rot+2) % 4
            picture = 335 if knit else 329
        elif knit:
            picture = 334
        elif end and i == len(points)-1:
            picture = 331
        elif who == "halt" and normal != 2 and rot % 2 == 0 and i % 3 != 1:
            picture, rot = 333, 0
        elif who == "spin" and i % 5 == 2:
            picture = 332
        elif who != "halt" and i % 6 == 3:
            picture = 330
        else:
            picture = 328
            if i % 3 == 1:
                rot = (rot+2) % 4
        ink = "" if knit else " ink=" + YARN[who]
        c.add(f"decal {look} {picture} {x:g} {y:g} {z:g} rot={rot}{ink}{visible}")


def axes(side):
    """Give the horizontal and vertical drawing axes of a side, x and y on a lid."""
    if side not in SIDES:
        raise ValueError(f"kit: expected n, e, s, w, up or down, got {side!r}")
    return ((1, 2), (0, 2), (0, 1))[SIDES[side][1]]


def bounds(box, side):
    """Project the interior onto the two axes used by keep rectangles."""
    u, v = axes(side)
    return box[u], box[v], box[u + 3], box[v + 3]


def patch(c, box, side, a, b, end, top, material):
    """Paint part of a wall, clipping borders where they meet another wall."""
    u, v = axes(side)
    lo, hi = list(box[:3]), list(box[3:])
    lo[u], lo[v] = max(lo[u], a), max(lo[v], b)
    hi[u], hi[v] = min(hi[u], end), min(hi[v], top)
    if lo[u] < hi[u] and lo[v] < hi[v]:
        c.side(*lo, *hi, side, material)


def reserve(c, box, side, a, b, end, top):
    """Keep the projection of a puzzle surface free of floor furniture."""
    u, v = axes(side)
    _, normal, high = SIDES[side]
    lo, hi = list(box[:3]), list(box[3:])
    lo[normal] = hi[normal] = box[normal + 3 * high]
    lo[u], lo[v], hi[u], hi[v] = a, b, end, top
    protect(c, (*lo, *hi))


def protect(c, volume):
    """Collect the occupied rectangles of this place for subsequent furnishing."""
    if not hasattr(c, "_kit_clear"):
        c._kit_clear = []
    c._kit_clear.append(volume)


def finish(c, box, keep, sides, trim):
    """Apply side overrides, then all frames, then all puzzle surfaces. A frame
    must never spill into the neighbouring panel, irrespective of input order.
    """
    for side, material in sides.items():
        rect = bounds(box, side)
        c.side(*box, side, material)
        reserve(c, box, side, *rect)
    for side, a, b, end, top, material in keep:
        x, y, r, t = bounds(box, side)
        if not (x <= a < end <= r and y <= b < top <= t):
            raise ValueError(f"{c.title}: {side} keep {(a,b,end,top)} outside {(x,y,r,t)}")
        patch(c, box, side, a - 1, b - 1, end + 1, top + 1, trim)
    for side, a, b, end, top, material in keep:
        patch(c, box, side, a, b, end, top, material)
        reserve(c, box, side, a, b, end, top)
        if side in ("n", "e", "s", "w"):
            remember(c, box, side, a, b, end, top, material)
    return box


def centres(start, stop, spacing):
    """Distribute whole-cell fixtures with a margin at both ends."""
    n = max(1, round((stop - start) / spacing))
    return [start + (2*i + 1) * (stop - start) // (2*n) for i in range(n)]


def lights(c, box, lamp, seed, keep, sides):
    """Space the lamps like those in the gallery. Use indirect light wherever
    a protected ceiling rules out a fixture, including the frame of a keep.
    """
    x0, y0, z0, x1, y1, z1 = box
    span = 2 if min(x1 - x0, y1 - y0) >= 5 else 1
    for x in centres(x0, x1, 6):
        for y in centres(y0, y1, 4):
            a = min(x1 - span, max(x0, x - (seed & 1))) if span == 2 else x
            if "up" in sides or any(s == "up" and u-1 < a+span and a <= r and v-1 <= y <= t
                                    for s, u, v, r, t, _ in keep):
                c.add(f"glow {a+span/2} {y+0.5} {z1-0.4} 3.5 3.2 2.8")
            else:
                c.lamps(a, y, a + span, y + 1, z1, lamp)
    # A warmer pool at one end leaves a quieter corner at the other.
    x = x0 + 0.65 if seed & 1 else x1 - 0.65
    c.add(f"glow {x} {(y0+y1)/2} {min(z0+2.1,z1-0.4)} 0.86 0.44 0.14")


def opening(x, y, z, side, wide, high):
    """The one-cell wall just outside a vertical face, starting at its lower
    coordinate, even when the viewer reads it from the other end.
    """
    if side not in ("n", "e", "s", "w") or wide <= 0 or high <= 0:
        raise ValueError(f"kit: expected a positive wall opening on n/e/s/w, got {side} {wide} x {high}")
    _, axis, positive = SIDES[side]
    lo = [x, y, z]
    if not positive:
        lo[axis] -= 1
    hi = lo.copy()
    hi[axis] += 1
    hi[1-axis] += wide
    hi[2] += high
    return (*lo, *hi)


def remember(c, box, side, a, b, end, top, material, picture=False):
    """Remember the wall cells of a keep or the ground beneath a framed picture.
    A doorway can remove cells on *both* faces of a shared wall.
    """
    if not hasattr(c, "_kit_panels"):
        c._kit_panels = {}
    _, axis, positive = SIDES[side]
    at = [a, a, b]
    at[axis] = box[axis + 3 * positive]
    slab = opening(*at, side, end-a, top-b)
    c._kit_panels[side, slab] = material, picture


def intersects(a, b):
    """Test two half-open cell boxes, allowing their edges to touch."""
    return all(a[i] < b[i+3] and b[i] < a[i+3] for i in range(3))


def surround(c, side, hole, rim=None, trim=None):
    """Clear whole pictures touched by an opening. Trim may meet a keep but
    must leave all its cells usable. Only a through door affects the far face.
    """
    panels = getattr(c, "_kit_panels", {})
    restore, remove = [], []
    for (wall, cells), (material, picture) in panels.items():
        if rim is not None and side != wall:
            continue
        if not intersects(cells, rim or hole):
            continue
        if picture:
            remove.append((wall, cells))
        elif intersects(cells, hole):
            raise ValueError(f"{c.title}: {side} opening {hole} cuts into {wall} keep {cells}")
        else:
            restore.append((cells, material))
    for wall, cells in remove:
        ground, _ = panels.pop((wall, cells))
        c.paint(*cells, SIDES[wall][0], ground)
    if rim is not None:
        c.paint(*rim, SIDES[side][0], trim)
        for cells, material in restore:
            c.paint(*cells, SIDES[side][0], material)


def doorway(c, x, y, z, side, wide, high, jamb, sill, lamp):
    """Carve through a one-cell partition. The reveals are the frame so that
    an adjacent puzzle wall can still be used right up to the opening.
    """
    hole = opening(x, y, z, side, wide, high)
    surround(c, side, hole)
    c.fill(*hole, ".")
    for edge in ("e", "w") if side in ("n", "s") else ("n", "s"):
        c.side(*hole, edge, jamb)
    c.side(*hole, "down", sill)
    c.side(*hole, "up", lamp)
    protect(c, hole)
    return hole


def window(c, side, x, y, z, wide, high, trim):
    """A bay in an existing solid wall. Allow one spare cell for the surround."""
    pane = opening(x, y, z, side, wide, high)
    lo, hi = list(pane[:3]), list(pane[3:])
    for axis in axes(side):
        lo[axis] = max(0, lo[axis] - 1)
        hi[axis] = min(c.n[axis], hi[axis] + 1)
    face = SIDES[side][0]
    surround(c, side, pane, (*lo, *hi), trim)
    c.paint(*pane, face, "sky")
    protect(c, pane)


def gate(c, x, y, z, side, number, to, other, frame, backing, *, wide=2, door=None):
    """A passage at floor height. A (style, lamp) door consumes a cell of
    wall depth. The gate then opens at the far end of this recess and signals
    the door to slide back when its neighbour has arrived.
    """
    wall = opening(x, y, z, side, wide, 3)
    lo, hi = list(wall[:3]), list(wall[3:])
    along, _ = axes(side)
    lo[along] -= 1
    hi[along] += 1
    hi[2] += 1
    surround(c, side, wall, (*lo, *hi), frame)
    face, axis, high = SIDES[side]
    direction = {"e": "+x", "w": "-x", "n": "+y", "s": "-y"}[side]
    middle = [x, y, z + 1.5]
    middle[along] += wide / 2
    signal = ""
    if door is None:
        c.paint(*wall, face, backing)
        protect(c, wall)
    else:
        style, lamp = door
        step = 1 if high else -1
        if not 0 < middle[axis] + step < c.n[axis]:
            raise ValueError(f"{c.title}: a recessed gate at {wall} needs a second cell of wall depth")
        doorway(c, x, y, z, side, wide, 3, frame, frame, lamp)
        c.side(*wall, side, backing)
        # An arrival 1.25 m inside the gate must be clear of a closed leaf.
        at = middle.copy()
        at[axis] += .35 * step
        size = f"{wide},.22,3" if axis else f".22,{wide},3"
        signal = f" id=ready{number}"
        c.add(f"door at={at[0]:g},{at[1]:g},{z} size={size} p0={style} in=ready{number}")
        middle[axis] += step
    c.add(f"gate at={middle[0]:g},{middle[1]:g},{middle[2]} dir={direction} "
          f"p0={number} p1=@{to} p2={other} p3=1 size={wide},3,0{signal}")


@lru_cache(maxsize=1)
def catalogue():
    """Use the same bounding radii, including moving parts, as the renderer."""
    with Path(__file__).resolve().parents[1].joinpath("props.json").open() as source:
        return json.load(source)


def footprint(item):
    """Accept XY or XYZ points, XY rectangles and XYZ boxes, all in region metres."""
    if len(item) in (2, 3):
        return (*item[:2], *item[:2])
    if len(item) == 4:
        return item
    if len(item) == 6:
        return (*item[:2], *item[3:5])
    raise ValueError(f"kit: expected a location, rectangle or box in avoid, got {item!r}")


def distance(x, y, rect):
    """Shortest plan distance from a prop centre to an exclusion rectangle."""
    a, b, r, t = rect
    return math.hypot(max(a-x, x-r, 0), max(b-y, y-t, 0))


def furnish(c, box, names, seed, avoid):
    """Try wall positions in seeded order and skip groups that won't fit. Reserve
    a two metre cross through the middle. Floor props are visual only, so this
    belongs after the author has marked all other walking routes in avoid.
    """
    x0, y0, z0, x1, y1, z1 = box
    rng = random.Random(seed)
    props = catalogue()
    costs = {spec["number"] + 1: spec["blocks"] for spec in props.values()}
    budget = BLOCK_LIMIT
    for line in c.lines:
        if line.startswith("prop "):
            for field in line.split():
                if field.startswith("p0="):
                    budget -= costs.get(int(field[3:]), 0)
    clear = [footprint(p) for p in avoid]
    placed = []
    # Tops measured in props.py. Place each group in one go so that an omitted
    # supporting surface can never leave a cup or a kettle in the air.
    tops = {"kitchen_counter": ("kettle", .92), "stool": ("cup", .49),
            "steamer_trunk": ("hatbox", .57)}
    candidates = []
    for side, yaw in (("w", 0), ("s", 90), ("e", 180), ("n", 270)):
        a, _, r, _ = bounds(box, side)
        candidates.extend((side, yaw, u + .5) for u in range(a, r))
    for name in names:
        if name not in props:
            raise ValueError(f"{c.title}: unknown furniture {name!r}, see tools/props.py list")
        group = [(name, 0)]
        if name in tops:
            group.append(tops[name])
        blocks = sum(props[k]["blocks"] for k, _ in group)
        if blocks > budget:
            continue
        radius = max(props[k]["side"] for k, _ in group) / 100
        high = max(h + props[k]["high"]/100 for k, h in group)
        drop = props[name]["low"] / 100
        z = z1 if drop else z0
        if z + high > z1 or (drop and z - drop < z0 + 2.25):
            continue
        nearby = [footprint(p) for p in getattr(c, "_kit_clear", ())
                  if p[2] <= z + high and p[5] >= z - drop]
        rng.shuffle(candidates)
        for side, yaw, u in candidates:
            _, normal, positive = SIDES[side]
            at = box[normal + positive * 3] + (radius + .06) * (-1 if positive else 1)
            x, y = (at, u) if normal == 0 else (u, at)
            if not (x0+radius <= x <= x1-radius and y0+radius <= y <= y1-radius):
                continue
            if not drop and min(abs(x - (x0+x1)/2), abs(y - (y0+y1)/2)) < 1 + radius:
                continue
            if any(distance(x, y, rect) < CLEARANCE + radius for rect in clear + nearby):
                continue
            for k, h in group:
                c.prop(k, x, y, z + h, yaw)
                placed.append(k)
            budget -= blocks
            occupied = (x-radius, y-radius, z-drop, x+radius, y+radius, z+high)
            protect(c, occupied)
            break
    return placed
