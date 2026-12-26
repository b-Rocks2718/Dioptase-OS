"""AFTER YOU. Dark wood at hand height, framed pictures above, plaster flowers
overhead. Call room or corridor with the interior box, then cut doorways, add
windows and furnish the remaining space. A keep is (side, a, b, end, top, mat)
in region coordinates, using x/y on the floor and ceiling or x/z or y/z on walls.
"""
import math

import kits
from carve import READING

MOODS = {
    "lobby": ("hotel_parquet", "hotel_sage", "hotel_wallpaper"),
    "lounge": ("hotel_parquet", "hotel_wallpaper", "hotel_sage"),
    "hall": ("hotel_green", "hotel_sage", "hotel_walnut"),
    "corridor": ("hotel_parquet", "hotel_wallpaper", "hotel_sage"),
}
FURNITURE = {
    "lobby": ("grandfather_clock", "luggage_cart", "chandelier", "umbrella_stand"),
    "lounge": ("tea_table", "armchair", "plant", "breakfast_trolley"),
    "hall": ("coat_stand", "chandelier", "plant", "plant"),
    "corridor": ("suitcase", "slippers", "plant"),
}


def sky(c):
    """Let the painted sun just west of north throw light through the windows."""
    if not any(line.startswith("sky ") for line in c.head):
        c.sky(1, (3.1, 3.3, 3.65), (3.5, 3.0, 2.54), ((-.15, 1, .21), (4.8, 4, 2.7), 2))


def afternoon(c):
    """The same hotel later in the day. Call before the first window so
    that the sun comes in low and the warm light reaches across the floor.
    """
    c.sky(1, (1.6, 1.74, 2.05), (2.24, 1.79, 1.41),
          ((-.31, 1, .24), (3.1, 2.14, 1.24), 2))


def sconce(c, x, y, z, yaw, strength=1):
    """Anchor a shaded lamp to the wall and put the light inside its cup."""
    c.prop("wall_lamp", x, y, z, yaw)
    angle = math.radians(yaw)
    c.add("glow %g %g %g %g %g %g" % (x+.35*math.cos(angle), y+.35*math.sin(angle),
          z+.44, 3.35*strength, 2.08*strength, .96*strength))


def invitation(c, way, side=1):
    """Give every little exit the same lamp and pair of guest slippers.
    The light reaches back through the brass frame from the next landing.
    """
    yaw = way.YAW[way.BACK[way.side]]
    sconce(c, *way.at(-.02, 0, 2.15), yaw, 1.45)
    c.prop("slippers", *way.at(-.43, .86*side), yaw)
    c.add("glow %s 3.5 2.4 1.28" % way.point(1.5, 0, 2.62).replace(",", " "))


def stair(c, way):
    """Three low steps up to the landing: one walks up them without a jump, and sees
    them from across the room. They begin so far behind the frame that nobody of the
    ordinary size knocks their head on it."""
    for i in range(3):
        c.add("lift at=%s size=%s to=%s in=never" % (
            way.point(2.35 + i/8, 0, (i+1)/3), way.size(1.3 - i/4, 3, 1/3), way.point(2.35 + i/8, 0, (i+1)/3 + .01)))
    c.side(*way.cells(2, 3, -1.5, 1.5, 0, 1), way.side, "hotel_curtain")
    c.side(*way.cells(3, 4, -1.5, 1.5, 1, 2), "down", "hotel_brass")
    c.side(*way.cells(4, 5, -1.5, 1.5, 1, 2), "down", "hotel_carpet")
    c.add("glow %g %g %g 1.72 1.11 .52" % way.at(1.6, 0, 1.6))


def lettering(c, look, x, y, z, text, scale=.5):
    """Centre brass lettering about a point on the wall's baseline."""
    dx, dy = READING[look]
    inset = (len(text)*10-2)*scale/32
    c.write(look, x-dx*inset, y-dy*inset, z, text, scale, face="hotel")


def room(c, x0, y0, z0, x1, y1, z1, mood="lobby", seed=1, keep=(), **sides):
    """Dress a lobby, lounge, hall or corridor. Whole sides override the decor,
    then individual keeps win. The returned box can be passed to furnish.
    """
    box = (x0, y0, z0, x1, y1, z1)
    if mood not in MOODS:
        raise ValueError(f"{c.title}: expected a hotel mood from {list(MOODS)}, got {mood!r}")
    floor, field, band = MOODS[mood]
    c.room(*box, walls=field, floor=floor, ceil="hotel_ceiling")
    dado = z0 + (2 if z1-z0 >= 5 else 1)
    for i, side in enumerate("nesw"):
        a, _, end, _ = kits.bounds(box, side)
        kits.patch(c, box, side, a, z0, end, dado, "hotel_walnut")
        if z1-dado >= 3:
            kits.patch(c, box, side, a, z1-1, end, z1, band)
        # A full frame has its lower corner on even metres in both axes.
        bottom = dado + dado % 2
        if side in sides:
            continue
        if mood == "corridor" and bottom + 2 > z1 and end-a >= 5:
            # Low ceilings leave no room for a painting above the dado.
            for u in range(a + 1 + (i+seed) % 4, end-1, 6):
                kits.patch(c, box, side, u, z0, u+1, z1-1, "hotel_green")
                kits.patch(c, box, side, u, z1-1, u+1, z1, "hotel_brass")
        if mood in ("corridor", "lounge") and bottom + 2 <= z1:
            start = a + 1 + (a + 1) % 2 + 2 * ((i + seed) % 3)
            for u in range(start, end-2, 8):
                if any(s == side and l < u+3 and r > u-1 and b < bottom+3 and t > bottom-1
                       for s, l, b, r, t, _ in keep):
                    continue
                picture = ("hotel_porter", "hotel_queue")[(u//8 + i + seed) % 2]
                kits.patch(c, box, side, u, bottom, u+2, bottom+2, picture)
                kits.remember(c, box, side, u, bottom, u+2, bottom+2, field, picture=True)
    if mood == "corridor":
        # The runner follows y. Its woven borders meet the parquet at even x.
        x = x0 + (x0 % 2)
        if x1-x0 <= y1-y0 and x + 2 <= x1:
            kits.patch(c, box, "down", x, y0, x+2, y1, "hotel_runner")
    if "sky" in sides.values() or any(p[-1] == "sky" for p in keep):
        sky(c)
    kits.lights(c, box, "hotel_lamp", seed, keep, sides)
    return kits.finish(c, box, keep, sides, "hotel_brass")


def corridor(c, x0, y0, z0, x1, y1, z1, seed=1, keep=(), **sides):
    """Link rooms with an alternating picture gallery and a clear walking lane."""
    return room(c, x0, y0, z0, x1, y1, z1, "corridor", seed, keep, **sides)


def doorway(c, x, y, z, side, wide=2, high=3, style="brass"):
    """Cut one cell outward at the low end of a wall span. Style selects
    brass, walnut or green marble reveals and leaves the door to the puzzle.
    """
    if style not in ("brass", "walnut", "green"):
        raise ValueError(f"{c.title}: expected brass, walnut or green doorway, got {style!r}")
    return kits.doorway(c, x, y, z, side, wide, high, "hotel_"+style, "hotel_green", "hotel_lamp")


def window(c, side, x, y, z, wide=4, high=3):
    """Set a walnut-framed morning view in a wall, starting at the low corner."""
    sky(c)
    kits.window(c, side, x, y, z, wide, high, "hotel_walnut")


def furnish(c, box, what="lounge", seed=1, avoid=()):
    """Place a mood's furnishings or named props, avoiding points and boxes by
    at least 1.2 m. Return the names that fit outside the walking lanes.
    """
    names = FURNITURE.get(what, (what,)) if isinstance(what, str) else what
    return kits.furnish(c, box, names, seed, avoid)
