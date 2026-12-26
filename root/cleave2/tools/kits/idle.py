"""BE RIGHT WITH YOU. A waiting room kept warm with wood and sewn by hand,
with crystal still showing in the joints. The designer chooses every cuttable panel, including
the speckled floor and the mended one-metre tiles, via keep or a whole side.

    box = idle.room(c, 2, 2, 2, 12, 16, 8, "workshop",
                    keep=[("n", 4, 3, 10, 7, "idle_mended")])
    idle.window(c, "e", 12, 6, 3)
    idle.furnish(c, box, "workshop", seed=3, avoid=[(4, 3, 6, 8)])
"""
from carve import SIDES, OPPOSITE
import kits

# Floor, wall, ceiling and frame around the light stone.
MOODS = {
    "hall": ("station_planks", "hotel_sage", "kernel_wood", "station_planks"),
    "shaft": ("grate", "station_planks", "kernel_wood", "grate"),
    "workshop": ("station_planks", "hotel_sage", "kernel_wood", "station_planks"),
    "loop": ("station_planks", "hotel_sage", "kernel_wood", "station_planks"),
}
FURNITURE = {
    "hall": ("plant", "stool", "plant"),
    "shaft": ("cable_drum", "plant"),
    "workshop": ("desk", "stool", "cable_drum", "wastebasket"),
    "loop": ("stool", "plant"),
}


def fixtures(c, box, seed, keep, sides):
    """One dark fixture per long row. Light protected ceiling bays indirectly
    and leave a small pool of amber at the working end of the room.
    """
    x0, y0, z0, x1, y1, z1 = box
    xs, ys = kits.centres(x0, x1, 5), kits.centres(y0, y1, 4)
    bays = [(x, y) for y in ys for x in xs]
    wide = min(x1-x0, y1-y0) >= 5
    for i, (x, y) in enumerate(bays):
        a = x - int(wide)
        if "up" in sides or any(s == "up" and u-1 <= x and a <= r and v-1 <= y <= t
                                for s, u, v, r, t, _ in keep):
            c.add(f"glow {x} {y+.5} {z1-.35} 3.5 3.7 3.9")
            continue
        dark = len(bays) >= 3 and i == seed % len(bays)
        amber = i == (seed+1) % len(bays)
        lamp = "amber" if amber else "lamp"
        if dark and wide:
            c.lamps(a, y, x, y+1, z1, "lamp")
            a = x
        c.lamps(a, y, x+1, y+1, z1, "idle_spent" if dark else lamp)
    c.add(f"glow {x0+.64} {ys[-1]+.5} {min(z1-.4,z0+2.2)} 1.05 .64 .19")


def room(c, x0, y0, z0, x1, y1, z1, mood="hall", seed=1, keep=(), **sides):
    """Fit out an empty puzzle box, then frame and restore its reserved faces.
    Shaft tiers are flush with the wall so the puzzle can supply its own ledges.
    """
    if mood not in MOODS:
        raise ValueError(f"{c.title}: expected an IDLE mood from {list(MOODS)}, got {mood!r}")
    box = (x0, y0, z0, x1, y1, z1)
    floor, wall, lid, trim = MOODS[mood]
    c.room(*box, floor=floor, walls=wall, ceil=lid)
    for i, side in enumerate("nesw"):
        if side in sides:
            continue
        a, _, b, _ = kits.bounds(box, side)
        if mood == "shaft":
            for z in range(z0+3, z1, 4):
                kits.patch(c, box, side, a, z, b, z+1, "grate")
                kits.patch(c, box, side, a+1, z, a+2, z+1, "amber" if i == seed % 4 else "crystal")
        if mood in ("workshop", "loop"):
            kits.patch(c, box, side, a, z1-1, b, z1, "station_planks")
        for u in range(a+1 + (seed+i) % 4, b-1, 6):
            strip = "pipes" if mood == "workshop" else "kernel_wood"
            kits.patch(c, box, side, u, z0, u+1, z1, strip)
            kits.patch(c, box, side, u, z0+1, u+1, z0+2, "crystal")
        if mood != "shaft":
            kits.patch(c, box, side, a, z0, b, z0+1, "station_planks")
    fixtures(c, box, seed, keep, sides)
    return kits.finish(c, box, keep, sides, trim)


def shade(c, x, y, z):
    """Hang a folded shade from the ceiling and give the pool of light a warm edge."""
    c.prop("petal_shade", x, y, z)
    c.add(f"glow {x} {y} {z-1.65} 5.8 3.51 1.47")


def corridor(c, x0, y0, z0, x1, y1, z1, seed=1, keep=(), **sides):
    """Set a quiet wooden walk between the paired rows of coloured wall lights."""
    return room(c, x0, y0, z0, x1, y1, z1, "hall", seed, keep, **sides)


def doorway(c, x, y, z, side, wide=2, high=3, style="steel"):
    """Light the lintel and cut the one-cell reveal. The puzzle owns the door."""
    if style not in ("steel", "basalt", "crystal"):
        raise ValueError(f"{c.title}: expected steel, basalt or crystal doorway, got {style!r}")
    return kits.doorway(c, x, y, z, side, wide, high, style, "grate", "amber")


def window(c, side, x, y, z, wide=4, high=3):
    """The last lit window across the dark. Keep the view flush with the wall
    so that two puzzles can share a one-cell partition without sharing air.
    """
    pane = kits.opening(x, y, z, side, wide, high)
    lo, hi = list(pane[:3]), list(pane[3:])
    along, _ = kits.axes(side)
    for axis in (along, 2):
        lo[axis] = max(0, lo[axis]-1)
        hi[axis] = min(c.n[axis], hi[axis]+1)
    kits.surround(c, side, pane, (*lo, *hi), "steel")
    face = SIDES[side][0]
    c.paint(*pane, face, "idle_dark")
    # The bright horizontal strokes read as panes in a single bay at a distance.
    at = [x, y, z + high*.55]
    at[along] += wide*.55
    for offset in (-.23, .23):
        loc = at.copy()
        loc[along] += offset
        c.add(f"decal {OPPOSITE[face]} {ord('-')} {loc[0]} {loc[1]} {loc[2]} ink=88CF scale=2")
    kits.protect(c, pane)


def ledges(c, box, seed, avoid):
    """Bracket short shelves to the shaft above head height. Their plants
    share the same clearance and block budget as the floor furniture.
    """
    x0, y0, z0, x1, y1, z1 = box
    if y1-y0 < 5 or x1-x0 < 4:
        return []
    props = kits.catalogue()
    costs = {p["number"]+1: p["blocks"] for p in props.values()}
    left = kits.BLOCK_LIMIT - sum(costs.get(int(field[3:]), 0)
                                 for line in c.lines if line.startswith("prop ")
                                 for field in line.split() if field.startswith("p0="))
    pair = props["long_shelf"]["blocks"] + props["plant"]["blocks"]
    placed = []
    for i, z in enumerate(range(z0+3, z1-1, 4)):
        if left < pair:
            break
        sign = 1 if (seed+i) % 2 else -1
        x = x0+.01 if sign > 0 else x1-.01
        y = y0+2 + (seed*3+i*5) % (y1-y0-3)
        clear = [kits.footprint(p) for p in avoid]
        clear += [kits.footprint(p) for p in getattr(c, "_kit_clear", ()) if p[2] < z+1.5 and p[5] >= z]
        radius = props["long_shelf"]["side"]/100
        if any(kits.distance(x, y, rect) < kits.CLEARANCE+radius for rect in clear):
            continue
        c.prop("long_shelf", x, y, z, 0 if sign > 0 else 180)
        c.prop("plant", x+sign*.37, y+.72, z+.5)
        kits.protect(c, (min(x, x+sign*.8), y-1.5, z, max(x, x+sign*.8), y+1.5, z+1.5))
        placed.extend(("long_shelf", "plant"))
        left -= pair
    return placed


def furnish(c, box, what="hall", seed=1, avoid=()):
    """Choose a mood or a list of props. Keep the centre and marked routes free."""
    names = FURNITURE.get(what, (what,)) if isinstance(what, str) else what
    placed = ledges(c, box, seed, avoid) if what == "shaft" else []
    return placed + kits.furnish(c, box, names, seed, avoid)
