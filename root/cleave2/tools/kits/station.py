"""Between Ticks. Riveted iron runs in bays along the sides of the room.
The gaslight over the benches has a different colour from the snow. Use
a keep or a whole side to introduce the only cuttable surface, white glaze.
"""
from functools import partial

import kits
from kits import hub

SKY = (3, (.86, 1.23, 1.86), (.69, .9, 1.3))
FURNITURE = {
    "hall": ("ticket_window", "bench", "station_clock", "suitcase", "bench"),
    "waiting": ("iron_stove", "bench", "steamer_trunk"),
    "platform": ("gas_lamp", "bench", "suitcase", "signal_mast"),
}


def _panel(c, box, side, rect, material, ground, keep, sides):
    """Keep a sash or sign whole, even if a doorway is cut later in this wall."""
    a, z, end, top = rect
    if side in sides or top > box[5]:
        return
    if any(s == side and u-1 < end and v-1 < top and r+1 > a and t+1 > z
           for s, u, v, r, t, _ in keep):
        return
    kits.patch(c, box, side, *rect, material)
    kits.remember(c, box, side, *rect, ground, picture=True)


def _shell(c, box, mood, seed, keep, sides, corridor=False):
    """Alternate solid piers and high frosted windows, keeping the floor quiet."""
    floor, wall = {"waiting": ("station_planks", "station_brick"),
                   "hall": ("station_cobbles", "station_brick"),
                   "platform": ("station_snow", "station_iron")}[mood]
    c.room(*box, floor=floor, walls=wall, ceil="station_iron")
    for i, side in enumerate("nesw"):
        a, z, end, top = kits.bounds(box, side)
        trim = "station_planks" if mood == "waiting" else "station_iron"
        kits.patch(c, box, side, a, z, end, z+1, trim)
        for u in range(a+(seed+i)%3, end, 6):
            kits.patch(c, box, side, u, z, u+1, top, "station_iron")
            # A whole sash occupies an even two-metre square.
            left, sill = u+2+u%2, z+2-z%2
            if not corridor and left+2 <= end and (i+seed)%2:
                _panel(c, box, side, (left, sill, left+2, sill+2),
                       "station_window", wall, keep, sides)
    kits.lights(c, box, "station_lamp", seed, keep, sides)
    return wall


def room(c, x0, y0, z0, x1, y1, z1, mood="hall", seed=1, keep=(), **sides):
    """Make a hall, a wooden waiting room or a sheltered platform."""
    box = x0, y0, z0, x1, y1, z1
    _shell(c, box, mood, seed, keep, sides)
    return kits.finish(c, box, keep, sides, "station_iron")


def corridor(c, x0, y0, z0, x1, y1, z1, seed=1, keep=(), mood="waiting", **sides):
    """Old enamel signs and banks of flaps lead down a narrow passage."""
    box = x0, y0, z0, x1, y1, z1
    wall = _shell(c, box, mood, seed, keep, sides, corridor=True)
    north = y1-y0 > x1-x0
    a, end = (y0, y1) if north else (x0, x1)
    for i, u in enumerate(range(a+(-a)%4, end-1, 4)):
        side = ("we" if north else "ns")[(seed+i)%2]
        if u+4 <= end and (seed+i)%2 == 0:
            _panel(c, box, side, (u, z0+2, u+4, z0+3), "station_sign", wall, keep, sides)
        else:
            sill = z0+z0%2
            _panel(c, box, side, (u, sill, u+2, sill+2), "station_board", wall, keep, sides)
    return kits.finish(c, box, keep, sides, "station_iron")


def doorway(c, x, y, z, side, wide=2, high=3, style="hall"):
    """A gaslight over the threshold. Return the one-cell reveal for a gate or door."""
    sill = {"hall": "station_cobbles", "waiting": "station_planks", "platform": "station_snow"}[style]
    return kits.doorway(c, x, y, z, side, wide, high, "station_iron", sill, "station_lamp")


def window(c, side, x, y, z, wide=4, high=3):
    """Frame the blue evening in iron. All the openings use the same stationary sky."""
    if not any(line.startswith("sky ") for line in c.head):
        c.sky(*SKY)
    kits.window(c, side, x, y, z, wide, high, "station_iron")


def snow(c, x, y, z, width, depth, height, count):
    """A flurry held in place. Unconnected inputs are on, hence the undriven signal."""
    c.add(f"motes at={x},{y},{z} size={width},{depth},{height} in=still_snow "
          f"p0={count} p1=1 p2=0xfed p3=132")


def lamp(c, x, y, z, yaw=0):
    """Match the warm light to the panes of a freestanding lantern."""
    c.prop("gas_lamp", x, y, z, yaw)
    c.add(f"glow {x} {y} {z+2.51} 4.45 2.86 1.32")


def _post(c, x, y, z, yaw):
    """Stand the lantern just far enough from the wall for the snow cap."""
    dx, dy = hub.direction(yaw)
    lamp(c, x+.43*dx, y+.43*dy, z, yaw)


def stove(c, x, y, z, yaw):
    """Return the flue into the wall and cast a low pool of firelight through the grate."""
    dx, dy = hub.direction(yaw)
    c.prop("iron_stove", x+.65*dx, y+.65*dy, z, yaw)
    c.add(f"glow {x+1.13*dx} {y+1.13*dy} {z+.65} 2.24 .78 .19")


def tickets(c, x, y, z, yaw):
    """Mount a shutter at counter height with two tickets on the ledge."""
    c.prop("ticket_window", x, y, z+.88, yaw)


def furnish(c, box, what="hall", seed=1, avoid=()):
    """Ask for a room mood, a bench, a stove or any list of names from props.py."""
    names = FURNITURE.get(what, (what,)) if isinstance(what, str) else what
    return hub.arrange(c, box, names, seed, avoid, {
        "bench": (2.5, .7, 1, partial(hub.bench, style=3)),
        "gas_lamp": (.62, .75, 3.1, _post),
        "iron_stove": (1, 1.1, 2.1, stove),
        "ticket_window": (1.8, .45, 2.46, tickets),
    })


def bracket(c, x, y, z, yaw):
    """Light the wall behind the glass and the floor below the projecting lantern."""
    dx, dy = hub.direction(yaw)
    c.prop("bracket_lamp", x, y, z, yaw)
    c.add(f"glow {x+.83*dx:g} {y+.83*dy:g} {z+.3:g} 4.8 2.56 .89")
