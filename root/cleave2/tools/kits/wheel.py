"""ANY MOMENT NOW. Modular bays share a hull but acquire the colours of their
occupants at the edges. The main light follows the local ceiling. Supply keeps
as (side, a, b, end, top, material) using region x/y, x/z or y/z coordinates.
A window opens onto the same rotating sky from every floor.
"""
import font
import kits

MOODS = {
    "garden": ("wheel_grass", "wheel_hull", "wheel_planks"),
    "kitchen": ("wheel_planks", "wheel_kitchen", "wheel_hull"),
    "porch": ("wheel_planks", "wheel_hull", "wheel_beans"),
    "spoke": ("wheel_grate", "wheel_hull", "wheel_hull"),
    "corridor": ("wheel_planks", "wheel_hull", "wheel_grate"),
}
FURNITURE = {
    "garden": ("apple_tree", "watering_can", "tomato_crate", "tomato_plant"),
    "kitchen": ("kitchen_counter", "stove", "stool", "clothes_line"),
    "porch": ("hammock", "wind_chime", "plant", "radio"),
    "spoke": ("hose_reel", "bird_mobile", "tomato_crate"),
    "corridor": ("wind_chime", "watering_can"),
}


def sky(c):
    """Turn the stars about the wheel's axle. Preserve an author's own sky."""
    if not any(line.startswith("sky ") for line in c.head):
        c.sky(2, (.44, .52, .76), (.34, .38, .57))
        c.sky_turns("+y", 1.5)


def room(c, x0, y0, z0, x1, y1, z1, mood="garden", seed=1, keep=(), **sides):
    """Dress a garden, kitchen, porch, spoke or corridor. Whole sides replace
    the mood. Individual keeps receive a solid rim and are painted last.
    """
    box = (x0, y0, z0, x1, y1, z1)
    if mood not in MOODS:
        raise ValueError(f"{c.title}: expected a wheel mood from {list(MOODS)}, got {mood!r}")
    floor, field, lid = MOODS[mood]
    c.room(*box, walls=field, floor=floor, ceil=lid)
    for i, side in enumerate("nesw"):
        a, _, end, _ = kits.bounds(box, side)
        if z1-z0 >= 4:
            kits.patch(c, box, side, a, z1-1, end, z1, "wheel_hull")
        if mood == "garden" and (i+seed) % 2:
            kits.patch(c, box, side, a+1, z0, end-1, z1-1, "wheel_beans")
        # Padded frames set a rhythm in long passages. At the kitchen sink
        # the same bays are held between pale wooden cupboards.
        trim = "wheel_planks" if mood == "kitchen" else "wheel_padding"
        for u in range(a + (seed+i) % 3, end, 6):
            kits.patch(c, box, side, u, z0, u+1, z1, trim)
    if "sky" in sides.values() or any(p[-1] == "sky" for p in keep):
        sky(c)
    kits.lights(c, box, "wheel_lamp", seed, keep, sides)
    trim = "wheel_hull" if mood == "kitchen" else "wheel_planks"
    return kits.finish(c, box, keep, sides, trim)


def corridor(c, x0, y0, z0, x1, y1, z1, seed=1, keep=(), **sides):
    """A short passage with warm padded ribs between the garden rooms."""
    return room(c, x0, y0, z0, x1, y1, z1, "corridor", seed, keep, **sides)


def doorway(c, x, y, z, side, wide=2, high=3, style="padding"):
    """Cut a one-cell hatch outward from the low coordinate along the wall."""
    if style not in ("padding", "hull", "planks"):
        raise ValueError(f"{c.title}: expected padding, hull or planks for hatch, got {style!r}")
    return kits.doorway(c, x, y, z, side, wide, high, "wheel_"+style, "wheel_grate", "wheel_lamp")


def window(c, side, x, y, z, wide=4, high=3):
    """A bay of stars, rimmed with the same plates as the outer shell."""
    sky(c)
    kits.window(c, side, x, y, z, wide, high, "wheel_hull")


def furnish(c, box, what="garden", seed=1, avoid=()):
    """Fit a mood's props or an explicit list around the walking lanes.
    Avoid accepts points and rectangles or boxes in region coordinates.
    """
    names = FURNITURE.get(what, (what,)) if isinstance(what, str) else what
    return kits.furnish(c, box, names, seed, avoid)


def neighbours(c, box, **other):
    """Keep the four households in the same order round the axle. Looking north,
    the allotments are on the left, the warm kitchen on the right, the washhouse
    underfoot and the dark stargazing deck above. Leave pits to the room builder.
    """
    sky(c)
    floors = dict(w="wheel_grass", e="wheel_padding", down="wheel_hull", up="wheel_grate",
                  n="wheel_hull", s="wheel_hull")
    floors.update(other)
    c.room(*box, **floors)


def note(c, x, y, z, lines, *, sideways=False):
    """Centre a reminder on a north bulkhead. A reader on the kitchen
    floor has their head to the west, so their lines run up the wall.
    """
    for row, text in enumerate(lines):
        down = (row - (len(lines)-1)/2) * .45
        for i, ch in enumerate(text):
            if ch != " ":
                along = (i - (len(text)-1)/2) * .25
                dx, dz = (down, along) if sideways else (along, -down)
                picture = font.decal(ch, "kernel")
                c.add(f"decal +y {picture} {x+dx:g} {y:g} {z+dz:g} rot={int(sideways)} scale=.5 ink=123")
