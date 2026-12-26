"""Two rooms sharing one floor. At the join, carpet unravels into grass,
snow settles on the beans, or the paper has lifted off the station brick.
The first place is at the low end of the chosen axis. The join can cross
the middle of a puzzle surface without dividing its cuttable stone.

    from kits import bridge
    box = bridge.room(c, 2, 2, 2, 18, 12, 7, "rose", axis="x", at=10,
                      keep=[("n", 8, 2, 12, 5, "hotel_plain")])
    bridge.doorway(c, 18, 5, 2, "e", style="wheel")
    bridge.furnish(c, box, "rose", avoid=[(6, 5, 18, 8)])
"""
import kits
from kits import hotel, hub, station, wheel

PAIRS = {"rose": ("hotel", "wheel"), "green": ("wheel", "station"),
         "ice": ("station", "hotel")}
KITS = {"hotel": hotel, "wheel": wheel, "station": station}
TRIM = {"rose": "hotel_brass", "green": "wheel_planks", "ice": "station_iron"}
# Floor, field, chair rail, ceiling and upright. No cuttable material occurs
# here. Only the puzzle author supplies stone through keep or a whole side.
FINISH = {
    "hotel": ("hotel_carpet", "hotel_wallpaper", "hotel_walnut", "hotel_ceiling", "hotel_walnut"),
    "wheel": ("wheel_grass", "wheel_hull", "wheel_planks", "wheel_planks", "wheel_padding"),
    "station": ("station_cobbles", "station_brick", "station_iron", "station_iron", "station_iron"),
}
FURNITURE = {"hotel": ("armchair", "suitcase", "grandfather_clock"),
             "wheel": ("tomato_plant", "watering_can", "wind_chime"),
             "station": ("steamer_trunk", "gas_lamp", "bench")}


def halves(box, mood, axis=None, at=None, reverse=False):
    """Return the axis, absolute coordinate and two named sub-boxes."""
    if mood not in PAIRS:
        raise ValueError(f"bridge: expected one of {list(PAIRS)}, got {mood!r}")
    if axis is None:
        axis = "x" if box[3]-box[0] >= box[4]-box[1] else "y"
    if axis not in ("x", "y"):
        raise ValueError(f"bridge: expected axis 'x' or 'y', got {axis!r}")
    i = "xy".index(axis)
    a, b = box[i], box[i+3]
    if at is None:
        at = (a+b)//2
    if not isinstance(at, int) or not a < at < b:
        raise ValueError(f"bridge: expected a whole metre strictly between {a} and {b} on {axis}, got {at!r}")
    low, high = list(box), list(box)
    low[i+3] = high[i] = at
    names = PAIRS[mood][::-1] if reverse else PAIRS[mood]
    return i, at, ((names[0], tuple(low)), (names[1], tuple(high)))


def field(c, box, place, omitted, seed, narrow):
    """Stop the cladding at the seam. Keep ribs and cornices off the open face."""
    floor, wall, band, ceiling, post = FINISH[place]
    if narrow:
        floor = {"hotel": "hotel_parquet", "station": "station_planks", "wheel": "wheel_planks"}[place]
    for side, tile in (("down", floor), ("up", ceiling)):
        c.side(*box, side, tile)
    for i, side in enumerate("nesw"):
        if side == omitted:
            continue
        a, z, end, top = kits.bounds(box, side)
        c.side(*box, side, wall)
        kits.patch(c, box, side, a, z, end, z+1, band)
        for u in range(a+1+(i+seed)%3, end-1, 6):
            kits.patch(c, box, side, u, z, u+1, top, post)
            if place == "wheel" and not narrow:
                kits.patch(c, box, side, u+1, z, u+2, top-1, "wheel_beans")
        if place == "hotel" and top-z > 4:
            kits.patch(c, box, side, a, top-1, end, top, "hotel_sage")


def join(c, box, i, at, mood, seed, reverse):
    """Step the boundary across both walls and the floor. A brass fold, a
    drift or the dark edge of a torn sheet follows each change in direction.
    """
    first, second = PAIRS[mood]
    if reverse:
        first, second = second, first
    floor_a, floor_b = FINISH[first][0], FINISH[second][0]
    wall_a, wall_b = FINISH[first][1], FINISH[second][1]
    zig = (0, 0, 1, 2, 1, 0, -1, -1, 0, 1, 0, -1)
    direction = -1 if reverse else 1
    for side in (("s", "n") if i == 0 else ("w", "e")):
        for z in range(box[2], box[5]):
            k = z + seed + (3 if side in "ne" else 0)
            edge = at + direction * zig[k % len(zig)]
            kits.patch(c, box, side, at-2, z, edge, z+1, wall_a)
            kits.patch(c, box, side, edge, z, at+2, z+1, wall_b)
            if mood == "green":
                accent = "station_snow" if z == box[2] else "wheel_beans"
            elif mood == "ice":
                accent = "station_brick" if k % 3 else "hotel_brass"
            else:
                accent = "hotel_brass" if k % 4 else "wheel_hull"
            col = edge - int(not reverse)
            kits.patch(c, box, side, col, z, col+1, z+1, accent)

    for u in range(box[1-i], box[4-i]):
        k = (u+seed) % len(zig)
        edge = at + direction * zig[k]
        pieces = [(at-2, edge, floor_a), (edge, at+2, floor_b)]
        if mood == "green":
            # The nursery continues under the snow on the platform side.
            bed = edge - int(not reverse)
            pieces.append((bed, bed+1, "wheel_vegetables"))
            drift = edge - int(reverse)
            pieces.append((drift, drift+1, "station_snow"))
        elif mood == "ice" and k % 3:
            lip = edge - int(reverse)
            pieces.append((lip, lip+1, "hotel_green"))
        for a, b, tile in pieces:
            rect = (a, u, b, u+1) if i == 0 else (u, a, u+1, b)
            kits.patch(c, box, "down", *rect, tile)


def room(c, x0, y0, z0, x1, y1, z1, mood="rose", seed=1, keep=(), *,
         axis=None, at=None, reverse=False, narrow=False, **sides):
    """Dress a continuous box. By default bisect the longer dimension. Pass
    reverse=True to swap the two places without moving the reserved panels.
    """
    box = x0, y0, z0, x1, y1, z1
    i, at, parts = halves(box, mood, axis, at, reverse)
    c.fill(*box, ".")
    for j, (place, part) in enumerate(parts):
        field(c, part, place, ("ew", "ns")[i][j], seed+j, narrow)
    join(c, box, i, at, mood, seed, reverse)
    for j, (place, part) in enumerate(parts):
        kits.lights(c, part, place+"_lamp", seed+j, keep, sides)
    if "sky" in sides.values() or any(p[-1] == "sky" for p in keep):
        sky(c, parts[0][0])
    if not hasattr(c, "_bridges"):
        c._bridges = {}
    c._bridges[box] = (mood, parts)
    return kits.finish(c, box, keep, sides, TRIM[mood])


def corridor(c, x0, y0, z0, x1, y1, z1, mood="rose", seed=1, keep=(), **options):
    """Use quiet wood on the approaches, with the same seam as a larger hall."""
    return room(c, x0, y0, z0, x1, y1, z1, mood, seed, keep, narrow=True, **options)


def doorway(c, x, y, z, side, wide=2, high=3, style="hotel"):
    """Cut the reveal and light it in the style of the room beyond."""
    return KITS[style].doorway(c, x, y, z, side, wide, high)


def sky(c, style):
    """The first window sets the sky. A region can have only one."""
    if style == "station":
        if not any(line.startswith("sky ") for line in c.head):
            c.sky(*station.SKY)
    else:
        KITS[style].sky(c)


def window(c, side, x, y, z, wide=4, high=3, style="hotel", view=None):
    """Frame a view of either place in the materials of the other."""
    sky(c, view or style)
    return KITS[style].window(c, side, x, y, z, wide, high)


def furnish(c, box, what=None, seed=1, avoid=()):
    """Use both palettes, reserving the walking cross through the whole room.
    Pass a bridge mood or a mapping from place to mood or list of prop names.
    """
    mood, parts = c._bridges[tuple(box)]
    if isinstance(what, str) and what != mood:
        raise ValueError(f"{c.title}: built a {mood} bridge, cannot furnish it as {what!r}")
    x, y, _, end, far, _ = box
    clear = [*avoid, ((x+end)/2, y, (x+end)/2, far), (x, (y+far)/2, end, (y+far)/2)]
    placed = []
    for j, (place, part) in enumerate(parts):
        names = what.get(place, ()) if isinstance(what, dict) else FURNITURE[place]
        if isinstance(names, str):
            names = KITS[place].FURNITURE.get(names, (names,))
        if place == "station":
            placed.extend(station.furnish(c, part, names, seed+j, clear))
        else:
            placed.extend(hub.arrange(c, part, names, seed+j, clear, {}))
    return placed
