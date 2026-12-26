"""Back in Five. Work lights run in short rows over worn lino. The last
bay of the room is quieter, with cables up one wall and yellow light against
the night. Put the keep rectangles in region coordinates, just as in carve.
"""
import kits
from kits import hub

SKY = (4, (.21, .35, .72), (.10, .17, .42))
FURNITURE = {
    "office": ("desk", "coat", "wastebasket"),
    "machine": ("server_rack", "server_rack", "cable_drum"),
    "landing": ("coat", "cable_drum"),
}


def _shell(c, box, mood, seed, keep, sides):
    """Set the light and skirting before the walls receive any panels."""
    floor, trim = {"office": ("kernel_lino", "kernel_wood"),
                   "machine": ("kernel_raised", "kernel_concrete"),
                   "landing": ("kernel_concrete", "kernel_channel")}[mood]
    c.room(*box, floor=floor, ceil="kernel_concrete", walls="kernel_concrete")
    for i, side in enumerate("nesw"):
        a, z, end, top = kits.bounds(box, side)
        if mood == "office":
            kits.patch(c, box, side, a, z, end, z+1, "kernel_wood")
        if (seed+i) % 2 and end-a >= 4:
            at = a+1 if (i+seed)%4 == 1 else end-2
            kits.patch(c, box, side, at, z, at+1, top, "kernel_cables")
        if mood == "machine" and i == seed % 4:
            kits.patch(c, box, side, a+1, z, end-1, min(top, z+2), "kernel_rack")
    kits.lights(c, box, "kernel_lamp", seed, keep, sides)
    return trim


def room(c, x0, y0, z0, x1, y1, z1, mood="office", seed=1, keep=(), **sides):
    """Dress an office, a machine room or a landing. Return the box for furnish()."""
    box = x0, y0, z0, x1, y1, z1
    trim = _shell(c, box, mood, seed, keep, sides)
    return kits.finish(c, box, keep, sides, trim)


def corridor(c, x0, y0, z0, x1, y1, z1, seed=1, keep=(), mood="landing", **sides):
    """A run of workshop doors can alternate with shelves, printouts and cable risers."""
    box = x0, y0, z0, x1, y1, z1
    trim = _shell(c, box, mood, seed, keep, sides)
    along = y1-y0 > x1-x0
    for i, a in enumerate(range((y0 if along else x0)+1, y1 if along else x1, 4)):
        side = ("we" if along else "ns")[(i+seed)%2]
        kit = ("kernel_books", "kernel_listing", "kernel_cables")[(i+seed)%3]
        kits.patch(c, box, side, a, z0+1, a+2, z0+3, kit)
    return kits.finish(c, box, keep, sides, trim)


def doorway(c, x, y, z, side, wide=2, high=3, style="office"):
    """Cut a lit opening starting at the low end of a wall, with a flush threshold."""
    jamb = {"office": "kernel_wood", "machine": "kernel_cables", "landing": "kernel_concrete"}[style]
    return kits.doorway(c, x, y, z, side, wide, high, jamb, "kernel_raised", "kernel_lamp")


def window(c, side, x, y, z, wide=4, high=3):
    """The other lit attic is visible through a north-facing opening."""
    if not any(line.startswith("sky ") for line in c.head):
        c.sky(*SKY)
    kits.window(c, side, x, y, z, wide, high, "kernel_wood")


def desk(c, x, y, z, yaw):
    """A desk against a wall, viewed from the chair. The model top is 77 cm high."""
    dx, dy = hub.direction(yaw)
    u, v = x+.52*dx, y+.52*dy
    c.prop("desk", u, v, z, yaw)
    c.prop("monitor", u, v, z+.77, yaw)
    c.prop("desk_lamp", u+.63*dy-.18*dx, v-.63*dx-.18*dy, z+.77, yaw+18)
    c.prop("mug", u+.57*dy+.23*dx, v-.57*dx+.23*dy, z+.77, yaw)
    c.prop("papers", u-.64*dy, v+.64*dx, z+.77, yaw+90)
    c.prop("wooden_chair", x+1.42*dx-.09*dy, y+1.42*dy+.09*dx, z, yaw+172)
    c.add(f"glow {u+.63*dy} {v-.63*dx} {z+1.14} 1.53 1.17 .63")
    c.add(f"glow {u+.27*dx} {v+.27*dy} {z+1.04} .055 .24 .10")


def coat(c, x, y, z, yaw):
    """Hook the coat to the wall with its hem clear of the skirting."""
    dx, dy = hub.direction(yaw)
    c.prop("coat_hook", x+.02*dx, y+.02*dy, z+.76, yaw)


def furnish(c, box, what="office", seed=1, avoid=()):
    """Ask for a room mood, a desk group, a coat or a list of names from props.py."""
    names = FURNITURE.get(what, (what,)) if isinstance(what, str) else what
    return hub.arrange(c, box, names, seed, avoid, {"desk": (2.16, 1.92, 1.4, desk),
                                                  "coat": (1.15, .45, 2, coat)})


def nights(c, look, x, y, z, count):
    """A count scratched out with chalk, a cross stroke on every fifth night."""
    from carve import READING
    dx, dy = READING[look]
    for i in range(count):
        group, stroke = divmod(i, 5)
        along = .73*group + .14*stroke
        if stroke != 4:
            c.write(look, x+dx*along, y+dy*along, z+.013*((3*i)%5),
                    "/", .5, "cef", face="kernel")
        else:
            for j in range(5):
                a = .73*group + .14*j - .07
                c.write(look, x+dx*a, y+dy*a, z+.02*j+.038,
                        "-", .5, "cef", face="kernel")
