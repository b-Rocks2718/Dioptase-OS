"""The bridges: six chambers in which the rules of two places meet, two for each
pair. Every one is built of both places, one half each.

White stone takes cuts and nothing else does. Every chamber hangs between two
passages (way_in, way_out) that belong to one of its places; two that join are
alike. Those of the chambers in which one can change one's size lie a metre above
the floor: nobody leaves half as large as they came, and giants do not fit in at
all. A plumb that nobody sees rules in the passages, so one comes and goes upright.
Where the gates lead is in links.py.
"""
import kits
from carve import Place
from kits import bridge, hotel, station, wheel
from kits.ways import Way
from regions import region

PASSAGE = 4                          # metres from the door of a passage to its gate


# What passages and halves of rooms are made of: floor, wall, ceiling, the board at
# knee height, lamps, and the sill and sides of the frames of openings.
LOOKS = {
    "hotel": ("hotel_parquet", "hotel_sage", "hotel_ceiling", "hotel_walnut", "hotel_lamp", "hotel_green", "hotel_brass"),
    "wheel": ("wheel_planks", "wheel_hull", "wheel_hull", "wheel_padding", "wheel_lamp", "wheel_grate", "wheel_padding"),
    "station": ("station_planks", "station_brick", "station_iron", "station_iron", "station_lamp", "station_iron", "station_iron"),
}


class Passage(Way):
    """A passage in the look of one of the places."""

    def __init__(self, c, x, y, z, side, look):
        """x, y is the middle of the threshold, z the floor."""
        super().__init__(c, x, y, z, side)
        self.floor, self.wall, self.ceiling, self.board, self.lamp, self.sill, self.frame = LOOKS[look]

    def upright(self, a1, narrow):
        """The plumb nobody sees, as far as a1. Behind a narrow opening it begins where
        there is room to stand up."""
        a0 = .5 if narrow else 0
        self.c.add("plumb_bob at=%s size=%s p0=0" % (self.point((a0 + a1) / 2, 0, -1.5), self.size(a1 - a0, 4, 5.5)))


def shell(w, a0, a1):
    """A stretch of passage, 3 m wide and high, with a board at knee height and a lamp
    in the middle of its ceiling."""
    c = w.c
    box = w.cells(a0, a1, -1.5, 1.5, 0, 3)
    c.room(*box, floor=w.floor, walls=w.wall, ceil=w.ceiling)
    for side in w.walls()[:2]:
        c.side(*box[:5], box[2] + 1, side, w.board)
    middle = (a0 + a1) // 2
    lamp = w.cells(middle, middle + 1, -.5, .5, 0, 3)
    c.lamps(*lamp[:2], *lamp[3:5], w.z + 3, w.lamp)
    return box


def rib(w, a0, a1, wide=3, high=3, low=0):
    """The frame of an opening through a wall, by default as large as the passage."""
    box = w.cells(a0, a1, -wide / 2, wide / 2, low, high)
    w.c.room(*box, floor=w.sill, walls=w.frame, ceil=w.frame)
    return box


def pocket(w, a0, a1):
    """A sunk stretch of passage behind a narrow opening: a metre down from the
    passage, which is a step for everybody but those who are half as large."""
    box = w.cells(a0, a1, -1.5, 1.5, -1, 3)
    w.c.room(*box, floor=w.sill, walls=w.board, ceil=w.ceiling)
    w.c.side(*box[:2], box[2] + 1, *box[3:], w.BACK[w.side], w.wall)
    # Behind the curtain the step looked like more floor: black and ochre, as at every edge.
    w.c.side(*w.cells(a0, a1, -1.5, 1.5, -1, 0), w.side, "hazard")


def gate(w, a, number, on):
    """The end of a passage: an opening as large as itself; links.py says where to."""
    w.c.add("gate at=%s dir=%s p0=%d p1=@nowhere p2=0 p3=1 size=3,3,0 id=%s" % (w.point(a, 0, 1.5), w.LOOK[w.side], number, on))


def way_in(c, x, y, z, side, look, number=1, start=True, narrow=False):
    """Where one comes in: x, y is the middle of the threshold, in a wall on that side
    of the room, z the floor of the passage. Its door is open while there is
    something behind the gate. If it is narrow, the opening to the room is 1 m wide
    and begins a metre below z: giants do not fit through it, however they lie, and
    small people do not get up the step behind it."""
    w = Passage(c, x, y, z, side, look)
    on = "on%d" % number
    b = 2 if narrow else 0
    if narrow:
        rib(w, 0, 1, 1, 2, -1)
        pocket(w, 1, 2)
    rib(w, b, b + 1)
    shell(w, b + 1, b + 1 + PASSAGE)
    gate(w, b + 1 + PASSAGE, number, on)
    c.add("door at=%s size=%s in=%s" % (w.point(b + .5), w.size(.3, 3, 3), on))
    w.upright(b + 2 + PASSAGE, narrow)
    if start:
        c.add("start at=%s p0=%d p1=4" % (w.point(b + PASSAGE - .25), w.YAW[w.BACK[side]]))
    return w


def way_out(c, x, y, z, side, look, number=2, puzzle="", lock=3, narrow=False, slot=None, up="+z"):
    """Where one goes on. The door listens to the signal `puzzle`; without one the
    way is open. Behind it are a curtain that keeps boxes and open ends inside, the
    place where the chamber counts as solved, and after `lock` metres a second door
    that is open while the next region is there. Once solved, always open. narrow as
    for way_in, with the door in the narrow opening and the curtain before the step.
    slot makes the opening one for people of another down only: from b0 to b1 across
    and from h0 to h1 up, with a door, if any, that stands as they do, `up`."""
    w = Passage(c, x, y, z, side, look)
    on = "on%d" % number
    b = 2 if narrow else 0
    if narrow:
        rib(w, 0, 1, 1, 2, -1)
        pocket(w, 1, 2)
        door, size, curtain = w.point(.5, 0, -1), w.size(.3, 1, 3), (w.point(1.4, 0, -1), w.size(.2, 3, 4))
    else:
        b0, b1, h0, h1 = slot or (-1.5, 1.5, 0, 3)
        door, size, curtain = w.point(.5, (b0 + b1) / 2, h0), w.size(.3, b1 - b0, h1 - h0), (w.point(1.3), w.size(.2, 3, 3))
    if slot:
        c.room(*w.cells(0, 1, *slot), floor=w.sill, walls=w.frame, ceil=w.frame)
    else:
        rib(w, b, b + 1)
    shell(w, b + 1, b + 1 + lock)
    rib(w, b + 1 + lock, b + 2 + lock)
    shell(w, b + 2 + lock, b + 2 + lock + PASSAGE)
    gate(w, b + 2 + lock + PASSAGE, number, on)
    if puzzle:
        c.add("logic at=1,1,1 p0=2 in=%s,solved id=open" % puzzle)
        c.add("door at=%s size=%s in=open up=%s" % (door, size, up))
    c.add("flush at=%s size=%s" % curtain)
    c.add("done at=%s size=%s p1=1 id=over" % (w.point(b + lock - .1), w.size(1.2, 3, 3)))
    c.add("logic at=1,1,1 in=over p0=1 p4=1 id=solved")
    c.add("door at=%s size=%s in=%s" % (w.point(b + 1.5 + lock), w.size(.3, 3, 3), on))
    w.upright(b + 3 + lock + PASSAGE, narrow or slot)
    return w


def patch(c, box, side, a, b, end, top, material):
    """Cover part of a side of a room: metres of the region along its two axes."""
    kits.patch(c, box, side, a, b, end, top, material)


@region("b1_both", "BOTH AT ONCE", style="hotel")
def both():
    """A long room whose ceiling is like its floor: there is a small white place and a
    large one in each. A plate for something large is on the ceiling above the way
    out, seven metres from where a box lands that has been dropped through the floor.
    So one has to go along with it: what the passage does to one it does to both."""
    c = Place("BOTH AT ONCE", 34, 13, 13, exposure=1.32, ambient=(.064, .056, .054), plumb="own")
    box = 7, 2, 2, 23, 10, 10
    # The two large places are so far apart that whoever drops out of the one above is
    # not drawn into the one below again.
    bridge.room(c, *box, "rose", axis="x", at=15, seed=1, keep=[
        ("down", 8, 2, 10, 4, "hotel_plain"), ("down", 8, 4, 12, 8, "hotel_coarse"),
        ("up", 14, 4, 18, 8, "wheel_coarse"), ("up", 8, 8, 10, 10, "hotel_plain")])
    # The queue turns the corner at the skirting. Nobody has moved
    # the washing out of the way of the receptionist.
    patch(c, box, "n", 11, 2, 18, 8, "wheel_planks")
    patch(c, box, "down", 10, 8, 15, 10, "hotel_runner")
    patch(c, box, "n", 10, 2, 15, 6, "hotel_runner")
    c.prop("rope_barrier", 14.28, 8.21, 2)
    c.prop("rope_barrier", 14.28, 10, 3.79, 0, "up=-y")
    c.prop("reception", 15.3, 10, 5.1, 180, "up=-y")
    c.prop("clothes_line", 16.25, 10, 5.1, 180, "up=-y")
    c.prop("key_rack", 9.5, 10, 3.08, 270)
    c.prop("suitcase", 9.34, 9.39, 2, 251)
    c.add("glow 13.2 8.8 4.1 5.4 .44 1.4")
    c.add("glow 16.5 9.1 5.7 .45 5.2 1.3")

    # The laundry orbits a pair of drawing room windows.
    for x in (10, 16):
        bridge.window(c, "s", x, 2, 5, 4, 3, style="hotel", view="wheel")
        patch(c, box, "s", x-1, 4, x, 9, "hotel_curtain")
        patch(c, box, "s", x+4, 4, x+5, 9, "hotel_curtain")
    c.prop("chandelier", 20, 3.5, 10)
    c.add("glow 20 3.5 8.5 3.5 .72 .88")
    c.add("glow 21.75 7.25 5.6 .48 2.7 1.08")
    kits.yarn(c, "yield", [(7.5, 10, 2.5), (13.5, 10, 2.5)], look="+y", end=True)
    kits.yarn(c, "spin", [(22.5, 2, 2.5), (17.5, 2, 2.5), (17.5, 2, 3.5),
                          (14.5, 2, 3.5)], look="-y", end=True)
    way_in(c, 7, 6.5, 3, "w", "hotel")
    way_out(c, 23, 6.5, 3, "e", "wheel", puzzle="weight")
    # Two low steps up to the sill: from across the lawn it looks level.
    for x, wide, high in ((22.7, .6, 1), (22.85, .3, 2)):
        c.add("lift at=%g,6.5,%.3f size=%g,3,.333 to=%g,6.5,%.3f in=never" % (x, 2 + high/3, wide, x, 2.01 + high/3))
    c.add("""
box at=18.5,3.5,2
plate at=21.5,6.5,10 up=-z scale=1 id=weight ev=10
trigger at=15,6,7 size=16,8,3 ev=11
trace weight +x 23,6.5,10 23,6.5,6
decal -y 98 9.5 2 3.4 scale=.8
decal -y 102 8.5 2 3.4 scale=.8
""")
    return c, """
wait 40
go 7 6.5
turn 0 5
wait 40
shot door
turn 0 42
wait 40
shot up
cam queue 11.13 5.52 3.25 44 14
cam orbit 14.8 8 5.6 270 4
# a passage from the small place to the large one
go 7.5 5.6
aim 9 3 2
wait 10
fire 0
aim 10 6 2
wait 10
fire 1
expect linked
wait 20
shot ends
# the box, and down there with it
go 17.4 3.4
aim 18.5 3.5 2.4
use
expect holding
go 12 3
go 11.4 3
turn 180 -20
wait 20
shot carry
push f 40
until ground
expect size 1
expect up 5
expect holding
wait 40
shot giant
go 18.7 6.5
aim 21.5 6.5 10
wait 20
shot plate
use
wait 60
expect sig weight
aim 23 6.5 4.5
wait 20
shot open
# as below, so above
go 19 6
aim 16 6 10
wait 10
fire 0
aim 9 9 10
wait 10
fire 1
expect linked
wait 20
shot back
go 17.6 6
push f 30
until ground
expect size 0
expect up 4
turn 0 0
wait 20
shot home
go 26.4 6.5
expect done
"""


@region("b2_letterbox", "LETTERBOX", style="wheel")
def letterbox():
    """Two rooms, and in the wall between them a slot as wide as a giant is tall and
    not half as high. The plate behind it lies on the eastern wall and wants somebody
    large. Whoever looks west while cutting the floor comes out of it lying down. The
    way out is opposite the slot: seen through it from the beginning, shut, and right
    ahead of whoever stands on the plate when it opens."""
    c = Place("LETTERBOX", 13, 38, 12, exposure=1.36, ambient=(.062, .063, .055), plumb="own")
    near, far = (2, 9, 2, 10, 17, 8), (2, 18, 2, 10, 25, 8)
    c.room(*near, floor="wheel_grass", e="wheel_kitchen", ceil="wheel_planks", n="wheel_hull", s="wheel_hull", w="void")
    c.room(*far, floor="hotel_carpet", walls="hotel_wallpaper", ceil="hotel_ceiling", w="void", n="void")
    patch(c, far, "e", 18, 2, 25, 3, "hotel_walnut")
    patch(c, far, "s", 2, 2, 10, 3, "hotel_walnut")
    patch(c, near, "down", 5, 12, 10, 16, "wheel_planks")
    patch(c, near, "down", 6, 13, 10, 15, "wheel_coarse")
    patch(c, near, "n", 2, 2, 5, 5, "wheel_padding")
    patch(c, near, "n", 3, 2, 4, 4, "wheel_plain")
    patch(c, near, "n", 5, 2, 10, 5, "hotel_walnut")
    c.room(6, 17, 2, 10, 18, 4, floor="hotel_brass", walls="hotel_brass", ceil="hotel_brass")
    c.write("+y", 6.1, 17, 4.25, "LETTERS", .75, face="hotel")
    # Once upright through the slot, turn back to read the reverse of
    # the partition. Leave a full metre between the slate and the void.
    c.log("-y", 6, 18, 3)
    c.lamps(5, 12, 7, 14, 8, "wheel_lamp")
    c.lamps(5, 20, 7, 22, 8, "hotel_lamp")
    # A pair of identical kitchen stools on opposite sides of the post.
    # Breakfast in exchange for the very first crop.
    patch(c, near, "n", 5, 5, 10, 6, "hotel_brass")
    patch(c, near, "n", 5, 6, 10, 8, "wheel_beans")
    patch(c, near, "down", 5, 16, 10, 17, "hotel_runner")
    patch(c, near, "n", 4, 2, 5, 5, "wheel_beans")
    c.prop("tomato_plant", 4.6, 16.45, 2, 245)
    c.prop("stool", 5.43, 16.39, 2, 278, "scale=1")
    c.prop("cloche", 5.43, 16.39, 2.98, 278, "scale=1")
    c.prop("breakfast_trolley", 8.69, 9.8, 2, 157)
    c.prop("wall_fan", 10, 12.8, 5.37, 180, "scale=1")
    c.prop("wall_lamp", 5.49, 17, 4.14, 270)
    c.add("glow 5.51 16.4 4.62 4.4 1.1 1.28")
    c.add("glow 4.74 15.88 5.62 .65 3.3 1.14")
    c.add("glow 8.9 15.8 3.16 2.8 .44 .7")

    patch(c, far, "s", 6, 4, 10, 5, "hotel_walnut")
    patch(c, far, "s", 6, 5, 10, 7, "wheel_beans")
    patch(c, far, "down", 2, 18, 3, 25, "hotel_walnut")
    patch(c, far, "down", 3, 22, 7, 25, "wheel_planks")
    patch(c, far, "down", 2, 24, 10, 25, "hotel_walnut")
    c.prop("stool", 5.18, 22.87, 2, 287, "scale=1")
    c.prop("armchair", 3.76, 22.96, 2, 306)
    c.prop("slippers", 4.16, 22.08, 2, 319)
    c.prop("watering_can", 5.87, 23.1, 2, 223)
    c.prop("chandelier", 4.6, 22.6, 8, 32, "scale=1")
    c.add("glow 4.6 22.6 4.95 4.4 1.4 1.4")
    c.add("glow 7.65 18.62 5.4 .6 3.4 1.24")
    c.prop("wall_lamp", 10, 23.49, 4.16, 180)
    c.add("glow 9.52 23.49 4.65 3.7 .66 1.23")
    # The yarn from the kitchen has followed the meal through the slot.
    # Turn both strands around the feet of the matching stools.
    kits.yarn(c, "spin", [(5.5, 9.5, 2), (5.5, 15.5, 2), (6.5, 15.5, 2),
                          (6.5, 21.5, 2), (5.5, 21.5, 2), (5.5, 22.5, 2)], end=True)
    kits.yarn(c, "yield", [(9.5, 23.5, 2), (4.5, 23.5, 2), (4.5, 20.5, 2),
                           (7.5, 20.5, 2), (7.5, 16.5, 2), (5.5, 16.5, 2)], end=True)
    way_in(c, 4.5, 9, 3, "s", "wheel", narrow=True)
    patch(c, far, "n", 7, 2, 10, 6, "hotel_walnut")
    patch(c, far, "n", 8, 5, 9, 6, "hotel_brass")
    c.add("glow 8.5 24.3 4.6 3.2 2.0 1.1")
    way_out(c, 8.5, 25, 3, "n", "hotel", puzzle="opened", narrow=True)
    c.add("""
plate at=10,20,3.2 up=-x scale=1 id=press ev=10
logic at=1,1,1 p0=1 in=press id=opened
trace opened +x 10,20.9,3.2 10,25,3.2
trace opened +y 10,25,3.2 9,25,3.2
""")
    # The delivery appears once the letterbox has been used.
    c.prop("tomato_crate", 5.18, 22.87, 2.98, 278, "while=opened")
    c.prop("tomato_plant", 5.93, 23.84, 2, 309, "while=opened")
    return c, """
wait 40
go 4.5 8.6
wait 20
shot door
go 4.5 9.6
wait 20
shot near
cam breakfast 5.69 13.07 3.75 79 1
# upright into the wall, out of the floor with the head in the west
go 9.4 12.6
aim 8 14 2
wait 20
turn 180 -30
aim 7.6 14 2
wait 20
shot patch
fire 1
go 8.4 11.6
go 3.5 11
aim 3.5 17 3
wait 10
fire 0
expect linked
wait 20
shot ends
go 3.5 15.9
turn 90 0
push f 30
expect size 1
expect up 1
wait 30
shot lying
go 10 14 3
aim 6 25 3
wait 20
shot slot
go 10 17.5 3
shot through
go 10 19.9 3.2
wait 10
expect sig opened
aim 8.5 25 3
wait 40
shot opens
aim 7 14 2
wait 20
shot back
# back the way one came
go 10 14.2 4
aim 6.8 14.2 2
push f 60
print
expect size 0
expect up 4
wait 30
go 7.5 16
go 7.5 19
cam tomatoes 6.33 20.98 3.37 132 -11
cam letter 4.5 20.3 3.56 270 -1
aim 8.5 25 3.5
wait 20
shot open
go 8.5 23.6
go 8.5 26.4
hop 6 8.5 28.4
go 8.5 30.4
expect done
"""


@region("b3_level", "LEVEL STONE", style="wheel")
def level_stone():
    """A pit so long that it is a shaft for whoever falls east. The way out is a hole
    in its bottom for them, three metres beside the line they fall along, and all the
    rest of the bottom is missing. A still light crosses above it. It holds a faller
    where they cannot do anything; but it also holds a box, and what has fallen before
    somebody is a floor to them. Before the pit is a wall of glass with a hatch in it,
    too high up for anybody on the lawn: whoever falls beside it lands on the glass and
    goes on through the hatch, so that box and faller come down on one line.

    The light lies along the hatch, which is 1 m wide: nothing gets through the one
    and past the other, wherever it goes over the edge. Steering in the air gains
    2.5 m/s, and from the hatch to the bottom half a second is left for it: nobody
    gets into the hole without a floor to jump off."""
    c = Place("LEVEL STONE", 33, 13, 12, exposure=1.32, ambient=(.054, .063, .079), plumb="own")
    near, far = (8, 2, 4, 13, 10, 10), (13, 2, 2, 21, 10, 10)
    c.room(*near, floor="wheel_grass", walls="wheel_hull", ceil="wheel_planks", w="wheel_vegetables")
    c.room(*far, floor="void", walls="station_brick", ceil="station_iron", e="void")
    # High enough for a box on the lawn not to be a ledge under it.
    patch(c, near, "down", 8, 3, 10, 4, "wheel_plain")
    patch(c, near, "w", 3, 6, 4, 8, "wheel_plain")
    c.lamps(10, 5, 12, 7, 10, "wheel_lamp")
    c.lamps(17, 7, 19, 9, 10, "station_lamp")
    # The orchard has its own branch line. A little engine on the ceiling
    # carries an apple tree in place of coal.
    patch(c, near, "down", 12, 2, 13, 10, "wheel_hazard")
    patch(c, near, "n", 8, 4, 13, 5, "station_iron")
    patch(c, near, "n", 10, 5, 12, 9, "wheel_beans")
    patch(c, far, "up", 13, 2, 17, 10, "wheel_grass")
    patch(c, far, "up", 14, 2, 16, 10, "station_rails")
    patch(c, far, "n", 13, 7, 17, 10, "wheel_beans")
    c.prop("engine_front", 15, 5.84, 10, 180, "up=-z scale=-1")
    c.prop("tender", 15, 8.09, 10, 180, "up=-z scale=-1")
    c.prop("apple_tree", 15, 8.09, 8.63, 108, "up=-z scale=-1")
    c.prop("beehive", 16.51, 8.57, 10, 195, "up=-z")
    c.prop("gas_lamp", 12.36, 9.52, 4)
    c.prop("snow_shovel", 11.72, 9.8, 4, 252)
    c.add("glow 12.3 9.32 6.45 .55 3.7 1.12")
    c.add("glow 15 4.46 8.6 1.12 2.64 5.2")
    c.add("glow 15.8 8.2 8.68 .62 3.05 1.01")

    # The other bank is in winter. Keep the still light against brick.
    bridge.window(c, "s", 14, 2, 5, 4, 4, style="station")
    patch(c, near, "s", 11, 4, 12, 10, "wheel_beans")
    patch(c, far, "s", 18, 2, 21, 4, "station_iron")
    patch(c, far, "s", 18, 9, 21, 10, "wheel_beans")
    c.prop("pigeon", 15.83, 2.91, 6.32, 28)
    c.add("glow 11.5 2.7 5.6 .54 3.7 1.06")
    c.add("glow 18.5 2.8 7.5 .66 1.97 4.6")
    c.add("glow 20.32 9.1 8.27 1.2 2.9 5")
    kits.yarn(c, "spin", [(8.5, 10, 5.5), (11.5, 10, 5.5), (11.5, 10, 4.5),
                          (13.5, 10, 4.5)], look="+y", end=True)
    kits.yarn(c, "halt", [(20.5, 2, 4.5), (15.5, 2, 4.5), (15.5, 2, 3.5),
                          (13.5, 2, 3.5)], look="-y", end=True)
    c.fill(13, 2, 2, 14, 10, 10, "*")
    c.fill(13, 2, 5, 14, 5, 9, "station_iron")
    patch(c, near, "e", 2, 5, 5, 9, "wheel_padding")
    c.fill(13, 3, 6, 14, 4, 8, ".")
    w = way_in(c, 8, 8.5, 4, "w", "wheel")
    # Whoever stands on the glass needs the box, so it must not be left behind in there.
    c.add("flush at=%s size=%s" % (w.point(.1), w.size(.2, 3, 3)))
    way_out(c, 21, 7.5, 6, "e", "station")
    c.add("""
box at=11.8,5.6,4
still at=19.5,3.5,10 dir=-z
""")
    return c, """
wait 40
go 8.5 8.5
wait 20
shot door
go 12.4 8
turn 330 -12
shot pit
cam orchard 11.13 5.46 7.46 16 20
go 10.6 6.4
go 11.6 3.6
aim 8 3.5 6
wait 20
shot corner
aim 8 3.5 7
fire 1
aim 9 3.5 4
wait 10
fire 0
expect linked
wait 20
# the box first
aim 11.8 5.6 4.4
use
expect holding
go 11 3.6
go 10.6 3.5
aim 9.2 3.5 4.6
wait 20
use
go 11 4.6
turn 0 5
shot flies
until box 0 19 3.5 6.5 .8
wait 40
expect box 0 19 3.5 6.5 .8
go 12.3 7.6
aim 19 3.5 6.8
wait 20
shot stone
go 11 5.2
# and then whoever follows it
go 10.9 3.6
turn 180 0
push f 30
until ground
expect up 1
expect near 18.8 3.5 6.5 .9
wait 30
aim 21 7.5 7.5
wait 20
shot hole
hop 6 21 7.5 7.5
until up 4
until ground
go 24.5 7.5
expect done
"""


@region("b4_kept", "KEPT FALL", style="wheel")
def kept_fall():
    """A passage that is a shaft for whoever falls east, as long as no plumb hangs in
    it, and a hall beyond with a ledge too far away to jump to. One button gives both
    either to the plumb or to a still light just outside the shaft. Falling needs the
    plumb drawn in, landing needs it out, and the light keeps somebody at the end of
    the shaft, with all their speed, beside a second button that is out there on the
    wall for nobody else. The door is open only
    while the plumb hangs, or whoever tears loose without it could steer into it."""
    c = Place("KEPT FALL", 43, 14, 15, exposure=1.39, ambient=(.061, .071, .082), plumb="own")
    shaft, hall = (8, 2, 7, 17, 6, 11), (17, 2, 2, 32, 11, 13)
    station.room(c, *shaft, mood="hall", seed=1, keep=[
        ("down", 8, 5, 10, 6, "station_plain"), ("w", 5, 7, 6, 9, "station_plain")])
    wheel.room(c, *hall, mood="garden", seed=2, down="void", e="void")
    c.fill(24, 2, 2, 32, 11, 4, "wheel_soil")
    c.side(24, 2, 4, 32, 11, 13, "down", "wheel_grass")
    # The last station arch has started to sprout.
    patch(c, shaft, "n", 10, 7, 14, 8, "station_iron")
    patch(c, shaft, "n", 10, 8, 14, 10, "station_window")
    patch(c, shaft, "n", 14, 7, 15, 11, "wheel_beans")
    patch(c, shaft, "s", 9, 7, 13, 8, "wheel_planks")
    patch(c, shaft, "s", 10, 8, 12, 10, "wheel_beans")
    patch(c, shaft, "down", 16, 4, 17, 6, "wheel_grate")
    c.add("glow 10.45 2.76 8.25 .65 2.4 1.05")
    c.add("glow 15.38 5.25 9.08 1.12 2.94 5.62")
    bridge.window(c, "n", 20, 11, 6, 8, 6, style="station", view="wheel")
    patch(c, hall, "s", 21, 2, 25, 13, "station_brick")
    patch(c, hall, "s", 22, 6, 24, 10, "station_window")
    patch(c, hall, "s", 25, 4, 27, 13, "wheel_beans")
    patch(c, hall, "s", 27, 4, 32, 7, "wheel_planks")
    patch(c, hall, "n", 29, 4, 32, 7, "station_brick")

    # Snowbound kitchen garden. The two strands tangle under the lamp,
    # just round the corner from the log, away from the landing.
    garden = 24, 2, 4, 32, 11, 13
    patch(c, garden, "down", 24, 2, 25, 11, "wheel_grate")
    patch(c, garden, "down", 26, 8, 30, 11, "station_planks")
    patch(c, garden, "down", 27, 9, 32, 11, "station_snow")
    patch(c, garden, "down", 29, 10, 31, 11, "wheel_vegetables")
    c.prop("apple_tree", 26.91, 3.39, 4, 137)
    c.prop("gas_lamp", 27.51, 9.5, 4)
    c.prop("snow_shovel", 29.65, 10.7, 4, 284)
    c.prop("watering_can", 30.38, 10.15, 4, 237)
    c.prop("tomato_plant", 28.68, 10.24, 4, 280)
    c.add("glow 27.51 9.49 6.51 1.86 3.91 5.67")
    c.add("glow 26.81 2.77 6.6 .72 4.3 1.85")
    c.add("glow 30.38 10.24 5.25 .66 3.84 1.51")
    kits.yarn(c, "spin", [(31.5, 6.5, 4), (26.5, 6.5, 4), (26.5, 9.5, 4),
                          (28.5, 9.5, 4), (28.5, 8.5, 4)], end=True)
    kits.yarn(c, "halt", [(31.5, 9.5, 4), (29.5, 9.5, 4), (29.5, 7.5, 4),
                          (27.5, 7.5, 4), (27.5, 10.5, 4)], end=True)
    # A lane from the white floor to the mouth of the shaft, with glass above it and a
    # grating beside it, which one can cut through. It leads whoever
    # falls into the light and within reach of the button, whichever keys they hold; and
    # under it nobody can jump into the floor, or at the edge, or with that run-up they
    # would get over the pit upright.
    c.fill(8, 4, 9, 17, 6, 10, "*")
    c.fill(9, 4, 7, 15, 5, 9, "|")
    c.fill(17, 2, 9, 18, 6, 10, "*")
    # Up there is no way back: a plumb nobody sees sends them down.
    c.add("plumb_bob at=24.5,6.5,11 size=15,9.4,2.4 p0=0")
    way_in(c, 8, 3.5, 7, "w", "station")
    way_out(c, 32, 8.5, 4, "e", "wheel", puzzle="hangs")
    c.log("-y", 31, 2, 5)
    c.add("""
pedestal at=16.7,4.3,7 p0=20 id=here
pedestal at=17,6.8,8 up=+x p0=20 id=there
logic at=1,1,1 p0=2 in=here,there id=press
logic at=1,1,1 p0=6 in=press id=drawn
trace drawn -x 17,6.8,8.4 17,6.8,13
trace drawn +z 17,6.8,13 20.2,6.8,13 20.2,5.9,13
glow 18 6.8 9.2 1.8 1.1 .5
logic at=1,1,1 in=!drawn id=hangs
plumb_bob at=12.5,4,6 size=9,4.4,6 in=!drawn p0=0
plumb_bob at=24.5,6.5,2 size=15,9.4,11.4 in=!drawn p0=3.5
still at=20.2,5.4,13 dir=-z in=drawn
trigger at=28.5,6.5,4 size=7,9,2 ev=10
trace drawn -z 16.7,4,7 16.7,2,7
trace drawn -y 16.7,2,7 16.7,2,10 20.2,2,10 20.2,2,13
trace drawn +z 20.2,2,13 20.2,5,13
""")
    # The plumb itself is the pendulum. When the wire is wound in,
    # the two hands of the station clock stand still.
    c.prop("ticking_clock", 24.5, 6.5, 13, 180, "scale=1 p6=1 in=!drawn")
    c.prop("station_clock", 24.5, 6.5, 13, 180, "scale=1 p6=1 in=drawn")
    c.add("glow 23.85 6.5 11.5 1.42 3.6 5.8")
    return c, """
wait 40
go 8.5 3.5
wait 20
shot door
go 15.6 3.4
aim 27 8 5
wait 20
shot hall
cam pendulum 16.72 4.6 9.18 15 8
aim 16.7 4.3 8
use
wait 30
aim 22 5.5 9
wait 20
shot drawn
cam wound 16.72 4.6 9.18 15 8
go 15.7 3.6
go 15.7 5.5
go 12.6 5.5
aim 8 5.5 8
wait 10
fire 1
aim 9 5.5 7
wait 10
fire 0
expect linked
wait 20
shot shaft
push f 48
until held
wait 40
aim 27 7 4
wait 20
shot kept
aim 18 6.8 8
wait 20
shot button
use
turn 0 -16
shot thrown
until ground
expect near 29 5.5 4 3.5
wait 40
go 30 8.5
turn 180 10
wait 20
shot ledge
cam lamp 30.25 7.12 5.5 130 4
cam slate 29.5 4.18 5.61 270 -3
go 36 8.5
expect done
"""


@region("b5_under", "KEEP MY PLACE", style="hotel")
def keep_my_place():
    """The way out is open only while a giant stands on the mat, and is far too small
    for a giant. Still light keeps a mat down that has been pressed; and the passage
    that leads it there is the one that makes a giant small again, with room enough in
    it beside the light. The mat lies straight before the great wall: who walks home
    from it aslant comes out at the small end aslant, too, and into the light."""
    c = Place("KEEP MY PLACE", 30, 23, 16, exposure=1.38, ambient=(.076, .069, .073))
    west, east = (13, 9, 4, 20, 21, 14), (20, 9, 4, 28, 21, 14)
    bridge.room(c, 13, 9, 4, 28, 21, 14, "ice", axis="x", at=20, seed=2, reverse=True, keep=[
        ("w", 12, 4, 20, 8, "hotel_coarse"), ("n", 20, 4, 24, 12, "station_great")])
    # Somebody has reserved a seat. It has runners now, and has
    # travelled farther than the slippers on the rug.
    patch(c, west, "down", 14, 17, 18, 21, "hotel_carpet")
    patch(c, west, "down", 16, 18, 20, 21, "station_planks")
    patch(c, west, "down", 17, 18, 20, 21, "station_snow")
    patch(c, west, "down", 16, 19, 17, 21, "station_snow")
    patch(c, west, "n", 13, 4, 20, 6, "hotel_walnut")
    bridge.window(c, "n", 14, 21, 6, 5, 6, style="hotel", view="station")
    for x in (13, 19):
        patch(c, west, "n", x, 5, x+1, 13, "hotel_curtain")
    patch(c, west, "w", 12, 8, 20, 9, "hotel_walnut")
    patch(c, west, "w", 14, 10, 18, 12, "station_window")
    c.prop("sledge", 17.43, 19.36, 4, 346, "scale=1")
    c.prop("armchair", 17.28, 19.4, 4.6, 346)
    c.prop("slippers", 15.46, 18.2, 4, 346)
    c.prop("tea_table", 14.98, 19.59, 4, 298)
    c.prop("gas_lamp", 18.93, 20.42, 4)
    c.add("glow 19 20.19 6.54 1.45 3.9 6.1")
    c.add("glow 15.6 19.87 5.71 5.6 1.21 1.68")

    # A station ticket office with a bell on a velvet cushion.
    patch(c, east, "n", 24, 4, 25, 13, "station_iron")
    patch(c, east, "n", 25, 4, 28, 11, "hotel_sage")
    patch(c, east, "e", 9, 4, 21, 5, "hotel_walnut")
    station.window(c, "e", 28, 13, 7, 6, 5)
    patch(c, east, "e", 12, 6, 13, 13, "hotel_curtain")
    c.prop("ticket_window", 26.26, 21, 4.91, 270)
    c.prop("service_bell", 25.76, 20.71, 5, 270)
    c.prop("wall_lamp", 26.26, 21, 6.95, 270)
    c.add("glow 26.26 20.55 7.4 5.3 1.02 1.48")
    c.add("glow 24.84 20.19 5.31 1.34 3.52 5.96")
    patch(c, west, "s", 13, 4, 19, 5, "hotel_walnut")
    patch(c, west, "s", 14, 6, 18, 8, "station_window")
    patch(c, west, "s", 18, 4, 19, 12, "hotel_curtain")
    # The way out has to be found from the mat, thirteen metres away: brass round it,
    # a lamp above.
    patch(c, west, "w", 9, 4, 12, 9, "hotel_walnut")
    patch(c, west, "w", 9, 4, 12, 8, "hotel_brass")
    c.prop("station_bell", 13, 11.5, 6.2)
    c.prop("wall_lamp", 13, 10.5, 7.45)
    c.add("glow 13.5 10.5 7.9 5.74 2.4 1.47")
    c.add("glow 13.8 10.5 5.4 2.6 2.2 1.9")
    kits.yarn(c, "yield", [(13.5, 17.5, 4), (16.5, 17.5, 4),
                           (16.5, 18.5, 4), (18.5, 18.5, 4)], end=True)
    kits.yarn(c, "halt", [(28, 9.5, 5.5), (28, 18.5, 5.5),
                          (28, 18.5, 4.5), (28, 20.5, 4.5)], look="+x", end=True)
    way_in(c, 23.5, 9, 5, "s", "station", narrow=True)
    way_out(c, 13, 10.5, 5, "w", "hotel", puzzle="seat", narrow=True)
    # Please queue here: past the light on the way in, and out of it at the other end.
    for x in (21.4, 24.15):
        c.prop("rope_barrier", x, 19.75, 4, 0, "p7=1 size=.24,2.2,1.06")
    c.add("""
still at=20.06,9,4.42 dir=+y
plate at=22.5,16,4 scale=1 id=seat ev=10
trace seat -z 22.5,15,4 22.5,9.4,4 13.6,9.4,4 13.6,10.5,4 13.2,10.5,4
""")
    return c, """
wait 40
go 23.5 8.6
wait 20
shot door
go 23.5 9.6
turn 125 10
wait 20
shot room
cam sleigh 20.72 16.58 5.65 145 -4
cam ticket 25.12 17.81 5.61 68 4
# large, for the mat
go 23.5 15.4
aim 22 21 8
wait 10
fire 0
aim 13 13 6
wait 10
fire 1
expect linked
wait 20
shot light
go 21.6 16
hop 6 18.6 16
aim 13 13 6
wait 20
shot beside
go 15 15
hop 4 15 12.8
go 14 12.8
turn 180 0
push f 30
expect size 1
go 22.6 18.8
aim 22.5 16 4.2
wait 20
shot mat
go 22.7 16.2
wait 10
expect sig seat
aim 13 10.5 6
wait 20
shot open
# the light comes in there, and now goes out here, straight at the mat
aim 13 15 6
wait 10
fire 1
wait 30
go 22.6 18.6
expect sig seat
turn 210 -8
wait 20
shot kept
# and there is room beside it
turn 90 0
wait 20
shot back
push f 60
expect size 0
expect sig seat
turn 0 -5
wait 20
shot past
go 14.6 10.5
go 11.6 10.5
hop 6 9.6 10.5
go 7.6 10.5
expect done
"""


@region("b6_round", "ROUND BY ROUND", style="station")
def round_by_round():
    """A shaft in which every fall makes one half as large, until one is small enough
    for the door on the landing; but the door is up there, and one lands down here. A
    still light under the ceiling stops one after each round. While somebody hangs
    there they can choose where the next fall ends: high in the wall over the hall,
    from where all that speed carries them across. The cage of a lift keeps them over
    the hole: whoever came in with some speed sideways still has it after the light.
    Whoever has become too small finds a mouse hole beside it. Its other end is high up
    in the wall, for nobody should get small but by falling."""
    c = Place("ROUND BY ROUND", 41, 15, 15, exposure=1.33, ambient=(.059, .057, .065))
    hall, landing, well = (8, 2, 2, 15, 7, 13), (15, 2, 4, 24, 7, 13), (8, 7, 2, 12, 13, 13)
    station.room(c, *hall, mood="hall", seed=3, keep=[("w", 2, 6, 4, 10, "station_coarse")])
    hotel.room(c, *landing, mood="lounge", seed=1)
    station.room(c, *well, mood="hall", seed=2, keep=[("down", 10, 8, 12, 12, "station_coarse"), ("up", 10, 9, 11, 11, "station_plain")])
    patch(c, landing, "e", 3, 4, 6, 6, "hotel_walnut")
    patch(c, landing, "e", 4, 4, 5, 5, "hotel_brass")
    # At the landing a guest is only a quarter high. The skirting
    # board is where they will look for a message left for them.
    c.log("+y", 16, 7, 4)
    station.window(c, "s", 9, 2, 6, 5, 4)
    c.lamps(8, 12, 9, 13, 13, "station_lamp")
    c.lamps(11, 7, 12, 8, 13, "station_lamp")
    # The station has acquired the hotel's taste for curtains. Brass
    # lamps and pigeons mark the height of the long fall, clear of the beam.
    patch(c, hall, "s", 8, 5, 9, 11, "hotel_curtain")
    patch(c, hall, "s", 14, 5, 15, 11, "hotel_curtain")
    patch(c, hall, "n", 12, 3, 15, 4, "hotel_walnut")
    patch(c, well, "n", 9, 3, 11, 10, "hotel_sage")
    for z in (4, 7, 10):
        c.prop("wall_lamp", 9.46, 13, z, 270)
        c.add(f"glow 9.46 12.55 {z+.45} 4.3 .78 1.21")
        c.add(f"glow 11.26 12.48 {z+.28} .84 2.5 4.96")
    c.prop("pigeon", 9.46, 12.71, 7.76, 193)
    c.prop("pigeon", 11.32, 11.48, 9.66, 245)
    c.prop("station_clock", 12.98, 6.35, 13, 270, "scale=1")
    c.add("glow 12.9 5.71 10.78 1.52 3.3 5.45")
    c.add("glow 14.4 6.25 4.11 4.6 .83 1.42")

    # Three seats in decreasing sizes for a family travelling together.
    # Their abandoned slippers have caught up at last.
    patch(c, landing, "down", 15, 5, 19, 7, "station_planks")
    patch(c, landing, "down", 19, 5, 24, 7, "station_snow")
    patch(c, landing, "down", 20, 4, 24, 5, "hotel_runner")
    patch(c, landing, "s", 16, 6, 22, 8, "station_window")
    for x, scale in ((19.87, 0), (21.89, -1), (22.96, -2)):
        size = 2**scale
        c.prop("sledge", x, 6.07, 4, 0, f"scale={scale+1}")
        c.prop("armchair", x-.19*size, 6.07, 4+.6*size, 0, f"scale={scale}")
        c.prop("slippers", x+.47*size, 6.07, 4+.6*size, 0, f"scale={scale}")
    # A quarter-height ticket office on the skirting, with the same
    # bell the player saw at the full-size counter.
    c.prop("ticket_window", 20.84, 2, 4.22, 90, "scale=-2")
    c.prop("service_bell", 20.97, 2.073, 4.243, 90, "scale=-2")
    c.prop("wall_lamp", 20.84, 2, 4.75, 90, "scale=-2")
    c.add("glow 20.85 2.34 4.75 1.25 .43 .42")
    c.prop("gas_lamp", 23.7, 5.42, 4, 0, "scale=-2")
    c.prop("station_bell", 24, 4.51, 4.96, 180, "scale=-1")
    c.prop("chandelier", 21.64, 4.4, 13, 23, "scale=1")
    c.add("glow 21.63 4.42 10.52 6.32 1.83 1.96")
    c.add("glow 19.76 6.18 6.09 1.4 3.04 5.38")
    c.add("glow 22.83 6.19 5.18 4.93 .65 1.18")
    c.add("glow 23.71 5.42 4.61 .83 2.4 4.78")
    kits.yarn(c, "halt", [(15.5, 6.5, 4), (20.5, 6.5, 4), (20.5, 5.5, 4),
                          (23.5, 5.5, 4)], end=True)
    kits.yarn(c, "yield", [(15.5, 5.5, 4), (19.5, 5.5, 4), (19.5, 4.5, 4),
                           (21.5, 4.5, 4), (21.5, 6.5, 4), (23.5, 6.5, 4)], end=True)
    c.fill(9, 8, 2, 10, 12, 13, "|")
    c.fill(10, 7, 4, 12, 8, 13, "|")
    c.fill(10, 12, 4, 12, 13, 13, "|")
    # What is up there, for those who stand before the white floor and look ahead.
    c.add("""
decal +y 102 10.5 13 3.45 scale=.8
decal +y 110 11.5 13 3.45 scale=.8
glow 11 12.2 3.6 1.5 1.5 1.5
""")
    way_in(c, 8, 5.5, 3, "w", "hotel")
    c.room(26, 3, 4, 28, 6, 7, floor="hotel_parquet", walls="hotel_sage", ceil="hotel_ceiling")
    way_out(c, 28, 4.5, 4, "e", "station")
    c.add("""
still at=10.5,13,12.1 dir=-y
pair at=24,4.5,4.25 dir=+x scale=-2 p0=1
pair at=26,4.5,5 dir=-x scale=0 p0=1
pair at=12.6,7,2.25 dir=+y scale=-2 p0=2
pair at=13.5,7,8 dir=+y scale=0 p0=2
trigger at=19.5,4.5,4 size=9,5,2 ev=10
glow 23.6 4.5 5.3 1.6 1.0 .5
glow 10 12.4 4 1.0 1.2 1.6
""")
    return c, """
wait 40
go 7.6 5.5
wait 20
shot door
go 13 4.4
aim 10.5 10 9
wait 20
shot well
aim 8 3 8
wait 20
shot panel
go 11 6
aim 11 10 2
wait 10
fire 0
aim 10.5 10 13
wait 10
fire 1
expect linked
wait 20
shot loop
turn 90 -40
push f 60
until held
expect size -1
wait 20
shot one
jump
until loose
until held
expect size -2
wait 20
shot two
# from here one sees where else the fall could end
aim 8 3 8
wait 20
shot there
fire 1
aim 11 10 2
wait 20
shot below
jump
turn 0 -10
until ground
expect near 19 3 4 4
wait 20
shot across
cam family 21.14 2.8 4.89 87 -4
cam last 23.62 5.29 4.4 141 0
cam slate 17.5 4.86 4.39 90 4
go 23.2 4.5
wait 20
shot mouse
go 24.3 4.5
expect size 0
go 30.5 4.5
expect done
"""
