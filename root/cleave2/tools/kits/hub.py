"""Common Ground. Keep broad surfaces dark and bring the eye back down to
the four colours in the glass. The station and workshop use the same wall
coordinates, reserved rectangles and furniture clearances as this hall.
"""
import math
import random

import kits

from carve import SIDES, OPPOSITE

SKY = (5, (0.046, 0.055, 0.091), (0.024, 0.028, 0.042))
FACING = {"w": 0, "s": 90, "e": 180, "n": 270}
FURNITURE = {
    "glass": ("bench", "shelf"),
    "gallery": ("shelf", "bench"),
}


def sill(x, y, z, side, width, height):
    """A flush doorway at a wall, measured from its low corner like kits.opening."""
    u, v = kits.axes(side)
    end = [x, y, z]
    end[u] += width
    end[v] += height
    return (x, y, z, *end)


def gate(c, side, reveal, number, destination=None, other=1):
    """Mark the far face of an opening. Only hub hall exits can be left unassigned."""
    face, axis, high = SIDES[side]
    at = [(reveal[i]+reveal[i+3])/2 for i in range(3)]
    at[axis] = reveal[axis+3*high]
    width = reveal[4-axis] - reveal[1-axis]
    height = reveal[5] - reveal[2]
    # The streamer skips the current region and never joins an end to itself.
    target = destination or "hub_hall"
    mate = other if destination else number
    c.add(f"gate at={at[0]:g},{at[1]:g},{at[2]:g} dir={OPPOSITE[face]} "
          f"p0={number} p1=@{target} p2={mate} p3=1 size={width:g},{height:g},0")


def prop_blocks(c):
    """Include earlier furniture when checking whether an entire group will fit."""
    costs = {spec["number"] + 1: spec["blocks"] for spec in kits.catalogue().values()}
    costs[0] = 0  # The crystal has its own renderer outside the prop catalogue.
    # The seated bench in things.c has four legs, a seat and a back.
    benches = 6 * sum(line.startswith("bench ") for line in c.lines)
    return benches + sum(costs[int(field[3:])] for line in c.lines if line.startswith("prop ")
                         for field in line.split() if field.startswith("p0="))


def _crowded(volume, clear):
    """Measure clearance from the corners of a reserved footprint as well as its sides."""
    x, y, end, far = kits.footprint(volume)
    return any(math.hypot(max(l-end, x-r, 0), max(b-far, y-t, 0)) < kits.CLEARANCE
               for l, b, r, t in clear)


def arrange(c, box, what, seed, avoid, choices):
    """Try wall positions for each group, reserving the whole footprint and a clear central aisle.

    Each entry is (span along wall, depth into room, height, draw). Draw receives
    the centre of the back edge, at floor level, and the inward yaw in degrees.
    """
    x, y, z, end, far, top = box
    rng = random.Random(seed)
    placed = []
    clear = [kits.footprint(a) for a in avoid]
    for name in what:
        if name not in choices:
            # The common placer accounts for catalogue models. Include the
            # usable seats here too, even on subsequent calls to furnish().
            first = len(c.lines)
            reserved = len(getattr(c, "_kit_clear", ()))
            items = kits.furnish(c, box, [name], rng.randrange(65536), avoid)
            # kits.furnish tests a radius. Keep the corners of its reservation
            # clear too, just as for rectangular groups placed below.
            if items and (prop_blocks(c) > kits.BLOCK_LIMIT or _crowded(c._kit_clear[-1], clear)):
                del c.lines[first:]
                del c._kit_clear[reserved:]
            else:
                placed.extend(items)
            continue
        span, depth, height, draw = choices[name]
        occupied = clear + [kits.footprint(a) for a in getattr(c, "_kit_clear", ())
                            if a[2] <= z+height and a[5] >= z]
        if height > top-z:
            continue
        slots = []
        for side, yaw in FACING.items():
            along = side in ("n", "s")
            lo, hi = (x, end) if along else (y, far)
            if depth + 1 > ((far-y) if along else (end-x))/2:
                continue
            for k in range(math.ceil(lo + span/2), math.floor(hi - span/2) + 1):
                slots.append((side, yaw, k))
        rng.shuffle(slots)
        for side, yaw, k in slots:
            a, b = {"w": (x, k), "e": (end, k), "s": (k, y), "n": (k, far)}[side]
            dx, dy = direction(yaw)
            u, v = a + depth*dx/2, b + depth*dy/2
            half_x, half_y = ((depth/2, span/2) if dx else (span/2, depth/2))
            left, right, low, high = u-half_x, u+half_x, v-half_y, v+half_y
            if _crowded((left, low, right, high), occupied):
                continue
            # Group painters append props, benches and their light in one transaction.
            first = len(c.lines)
            draw(c, a, b, z, yaw)
            if prop_blocks(c) > kits.BLOCK_LIMIT:
                del c.lines[first:]
                break
            kits.protect(c, (left, low, z, right, high, z+height))
            placed.append(name)
            break
    return placed


def direction(yaw):
    """Unit vector towards the room for a wall-mounted prop."""
    return ((1, 0), (0, 1), (-1, 0), (0, -1))[yaw//90]


def bench(c, x, y, z, yaw, style=0, width=2.4):
    """Place a usable seat facing into the room, with the long side across that direction."""
    dx, dy = direction(yaw)
    a, b = (.64, width) if dx else (width, .64)
    face = ("+x", "+y", "-x", "-y")[yaw//90]
    c.add(f"bench at={x+.36*dx},{y+.36*dy},{z} dir={face} size={a},{b},.92 p7={style}")


def stairs(c, x, y, z, rise, width, material):
    """Climb north, two metres of run per metre of rise, from the southwest foot.

    Whole-cell risers exceed the 0.35 m climb in body.h. Two stationary lift
    decks between stone treads keep the rise to a third of a metre. Equal
    endpoints leave the decks fixed even when the room's signals change.
    """
    for k in range(rise):
        base = y + 2*k
        if k:
            c.fill(x, base, z, x+width, base+1, z+k, material)
        c.fill(x, base+1, z, x+width, base+2, z+k+1, material)
        for i in (1, 2):
            point = f"{x+width/2:g},{base+i*.5-.25:g},{z+k+i/3:.5f}"
            c.add(f"lift at={point} size={width},.5,0 to={point} in=still_steps")


def _shell(c, box, mood, seed, keep, sides):
    """Leave the final pass over the puzzle surfaces until the corridor is dressed."""
    floor = {"glass": "hub_glass", "gallery": "hub_stone"}[mood]
    c.room(*box, floor=floor, ceil="hub_stone", walls="hub_stone")
    kits.lights(c, box, "hub_lamp", seed, keep, sides)


def room(c, x0, y0, z0, x1, y1, z1, mood="glass", seed=1, keep=(), **sides):
    """A mirrored room or a dry gallery with a high, weak pool of light."""
    box = (x0, y0, z0, x1, y1, z1)
    _shell(c, box, mood, seed, keep, sides)
    return kits.finish(c, box, keep, sides, "hub_stone")


def corridor(c, x0, y0, z0, x1, y1, z1, seed=1, keep=(), mood="gallery", **sides):
    """A dark approach with a metre of inlay at each turn of colour."""
    box = x0, y0, z0, x1, y1, z1
    _shell(c, box, mood, seed, keep, sides)
    long_y = y1-y0 > x1-x0
    for i, a in enumerate(range((y0 if long_y else x0)+1, y1 if long_y else x1, 4)):
        side = ("we" if long_y else "ns")[(i+seed)%2]
        colour = ("teal", "rose", "green", "ice")[(seed+i)%4]
        kits.patch(c, box, side, a, z0+1, a+1, z0+2, "hub_"+colour)
    return kits.finish(c, box, keep, sides, "hub_stone")


def doorway(c, x, y, z, side, wide=2, high=3, style="teal"):
    """One cell of dark threshold inside a coloured frame. Return the reveal for gate()."""
    return kits.doorway(c, x, y, z, side, wide, high, "hub_"+style, "hub_stone", "hub_lamp")


def window(c, side, x, y, z, wide=4, high=3):
    """A narrow view into the darkness outside the hall."""
    if not any(line.startswith("sky ") for line in c.head):
        c.sky(*SKY)
    kits.window(c, side, x, y, z, wide, high, "hub_stone")


def shelf(c, x, y, z, yaw):
    """A three-metre empty shelf for the objects that will be added later."""
    c.prop("long_shelf", x, y, z+.45, yaw)


def furnish(c, box, what="glass", seed=1, avoid=()):
    """Ask for a room mood, a bench, a shelf or a list of names from props.py."""
    names = FURNITURE.get(what, (what,)) if isinstance(what, str) else what
    return arrange(c, box, names, seed, avoid, {"bench": (2.5, .7, 1, bench), "shelf": (3, .6, 1, shelf)})
