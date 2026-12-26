"""BACK IN FIVE: the chambers inside the machine, at night. Bare concrete, cables,
one lamp in each room. Here there are two of you.

Whitewash takes cuts and nothing else does, and most rooms have none. Every
chamber hangs between two passages that look the same (way_in, way_out), so that
nobody sees where one region ends and the next begins; in which order they come
is in links.py. The door out of a chamber has a curtain that is a wall for two.

A wait plate is a low volume (0.3 m): whoever jumps has left it. An arch is not a
wall while nobody waits, so every arch stands at the end of a dead end.
"""
from carve import Place
from kits import kernel as workshop
from materials import material
from regions import region

PASSAGE = 4                          # metres from the door of a passage to its gate
NIGHT = (.046, .048, .056)           # what light there is far from the lamp
CONCRETE = "kernel_concrete"


class Way:
    """A passage that leads out of a room: a runs along it from the inner side of
    the wall, b across it to the right of whoever leaves, h up from its floor."""

    TURN = {"n": (0, 1), "s": (0, -1), "e": (1, 0), "w": (-1, 0)}
    LOOK = {"n": "+y", "s": "-y", "e": "+x", "w": "-x"}
    YAW = {"n": 90, "s": 270, "e": 0, "w": 180}

    def __init__(self, c, x, y, z, side):
        """x, y is the middle of the threshold, z the floor."""
        self.c, self.x, self.y, self.z, self.side = c, x, y, z, side
        self.dx, self.dy = self.TURN[side]

    def at(self, a, b=0.0, h=0.0):
        """The place in the region of a point of the passage."""
        return self.x + a * self.dx + b * self.dy, self.y + a * self.dy - b * self.dx, self.z + h

    def point(self, a, b=0.0, h=0.0):
        """The same, as the text format writes it."""
        return "%g,%g,%g" % self.at(a, b, h)

    def cells(self, a0, a1, b0, b1, h0, h1):
        """The corners of a block of the passage."""
        p, q = self.at(a0, b0, h0), self.at(a1, b1, h1)
        lo = [int(round(min(u, v))) for u, v in zip(p, q)]
        hi = [int(round(max(u, v))) for u, v in zip(p, q)]
        return (*lo, *hi)

    def size(self, along, across, high):
        """The extent of something in it."""
        return "%g,%g,%g" % ((along, across, high) if self.dx else (across, along, high))

    def walls(self):
        """Its sides as seen when leaving: left, right."""
        return {"n": "we", "s": "ew", "e": "ns", "w": "sn"}[self.side]


def shell(w, a0, a1, lamp=True):
    """A stretch of passage, 3 m wide and high: concrete, a cable channel down the
    middle of the floor, a riser of cables on its left, one lamp."""
    c = w.c
    box = w.cells(a0, a1, -1.5, 1.5, 0, 3)
    c.room(*box, floor=CONCRETE, walls=CONCRETE, ceil=CONCRETE)
    c.side(*w.cells(a0, a1, -.5, .5, 0, 3), "down", "kernel_channel")
    left = w.walls()[0]
    c.side(*w.cells(a0 + 1, a0 + 2, -1.5, 1.5, 0, 3), left, "kernel_cables")
    if lamp:
        middle = (a0 + a1) // 2
        cell = w.cells(middle, middle + 1, -.5, .5, 0, 3)
        c.lamps(cell[0], cell[1], cell[3], cell[4], w.z + 3, "kernel_lamp")
    return box


def rib(w, a0, a1):
    """The wooden frame of an opening through a wall, 3 m wide and high."""
    box = w.cells(a0, a1, -1.5, 1.5, 0, 3)
    w.c.room(*box, floor="kernel_wood", walls="kernel_wood", ceil="kernel_wood")
    return box


def gate(w, a, number, on):
    """The end of a passage: an opening as large as itself; links.py says where to."""
    w.c.add("gate at=%s dir=%s p0=%d p3=1 size=3,3,0 id=%s" % (w.point(a, 0, 1.5), w.LOOK[w.side], number, on))


def way_in(c, x, y, z, side, number=1, start=True):
    """Where one comes in: x, y is the middle of the threshold, in a wall on that
    side of the room. Its door is open while there is something behind the gate."""
    w = Way(c, x, y, z, side)
    on = "on%d" % number
    rib(w, 0, 1)
    shell(w, 1, 1 + PASSAGE)
    gate(w, 1 + PASSAGE, number, on)
    c.add("door at=%s size=%s in=%s p0=4" % (w.point(.5), w.size(.3, 3, 3), on))
    if start:
        back = {"n": "s", "s": "n", "e": "w", "w": "e"}[side]
        c.add("start at=%s p0=%d p1=4" % (w.point(PASSAGE - .25), w.YAW[back]))
    return w


def way_out(c, x, y, z, side, number=2, puzzle="", lock=3, alone=True):
    """Where one goes on. The door listens to the signal `puzzle`; without one the
    way is open. Behind it are a curtain (a wall for two, if `alone`) that keeps
    boxes and open ends inside, the place where the chamber counts as solved, and
    after `lock` metres a second door that is open while the next region is
    there. Once solved, always open."""
    w = Way(c, x, y, z, side)
    on = "on%d" % number
    rib(w, 0, 1)
    shell(w, 1, 1 + lock, lamp=False)
    rib(w, 1 + lock, 2 + lock)
    shell(w, 2 + lock, 2 + lock + PASSAGE)
    gate(w, 2 + lock + PASSAGE, number, on)
    if puzzle:
        c.add("logic at=1,1,1 p0=2 in=%s,solved id=open" % puzzle)
        c.add("door at=%s size=%s in=open p0=4" % (w.point(.5), w.size(.3, 3, 3)))
    # For two the curtain is a wall, and it stands in the plane of the room's wall:
    # a doorway that somebody could step into would hold them there by its sides.
    c.add("flush at=%s size=%s%s" % (w.point(.1 if alone else 1.3), w.size(.2, 3, 3), " p0=1" if alone else ""))
    c.add("done at=%s size=%s p1=1 id=over" % (w.point(lock - .1), w.size(1.2, 3, 3)))
    c.add("logic at=1,1,1 in=over p0=1 p4=1 id=solved")
    c.add("door at=%s size=%s in=%s p0=4" % (w.point(1.5 + lock), w.size(.3, 3, 3), on))
    return w


def way_end(c, x, y, z, side, lock=3):
    """The way out of a room that hangs on a side way: the curtain, and the place
    where the room counts as solved, as way_out has them; then a bare cell of
    `lock` metres that ends in a wall. How one gets back from there is the
    room's affair."""
    w = Way(c, x, y, z, side)
    rib(w, 0, 1)
    c.room(*w.cells(1, 1 + lock, -1.5, 1.5, 0, 3), floor=CONCRETE, walls=CONCRETE, ceil=CONCRETE)
    # the frame is of finer stuff than the cell: they are drawn as two rooms
    c.add("split %s %d" % ("x" if w.dx else "y", round(w.at(1)[0 if w.dx else 1])))
    c.add("glow %g %g %g .5 .4 .24" % w.at(lock - .5, 0, 2.4))
    c.add("flush at=%s size=%s p0=1" % (w.point(.1), w.size(.2, 3, 3)))
    c.add("done at=%s size=%s p1=1 id=over" % (w.point(lock - .1), w.size(1.2, 3, 3)))
    c.add("logic at=1,1,1 in=over p0=1 p4=1 id=solved")
    return w


def wait_plate(c, x, y, z, wide=1.0, deep=1.0, look="+y", more="", high=0.3):
    """Where the one who went in waits; its number is read looking along `look`.
    Whoever is higher than `high` above it has left it."""
    c.add("join at=%g,%g,%g size=%g,%g,%g dir=%s p0=0 id=waits %s" % (x, y, z, wide, deep, high, look, more))


def arch(c, x, y, z, along="x", more=""):
    """Where the other one leaves, while somebody waits: 0.9 m wide between its
    posts, which stand along `along`."""
    size = "0.9,0.5,2.2" if along == "x" else "0.5,0.9,2.2"
    c.add("join at=%g,%g,%g size=%s p0=1 in=waits %s" % (x, y, z, size, more))


def hollow(c, x0, y0, x1, y1, z, keep=()):
    """Take the floor at height z out of a rectangle, except the cells of the
    rectangles in `keep`: what is left stands over unmapped memory, a metre
    down. The sides of what is left are concrete."""
    for x in range(x0, x1):
        for y in range(y0, y1):
            if any(a <= x < b and lo <= y < hi for a, lo, b, hi in keep):
                continue
            c.fill(x, y, z - 1, x + 1, y + 1, z, ".")
            c.fill(x, y, z - 2, x + 1, y + 1, z - 1, "_")
    for face in ("+x", "-x", "+y", "-y"):
        c.paint(x0 - 1, y0 - 1, z - 1, x1 + 1, y1 + 1, z, face, CONCRETE)


@region("k1_second_person", "SECOND PERSON")
def second_person():
    """Two lanes behind glass. A niche holds the one who has to wait while the
    other walks on along the glass, to the arch.

    Enemy's thoughts: straight on, the first stands at a curtain that is a wall
    for two and the other at a bare wall beside the arch; nothing is lost. The
    glass reaches the ceiling, so the wrong one never gets to the plate. With the
    first only half in the niche the plate counts, and the niche still holds it.
    There is nothing to cut, carry or climb."""
    c = Place("SECOND PERSON", 13, 28, 9, rock=CONCRETE, exposure=1.42, ambient=(.072, .095, .15))
    # the room before the fork, and the wall the fork is in
    c.room(3, 7, 2, 10, 9, 5, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    c.side(6, 7, 2, 7, 9, 5, "down", "kernel_channel")
    # One seat at a freshly cleared desk. A cup on each side of the keyboard.
    c.side(3, 7, 2, 4, 9, 5, "w", "kernel_books")
    c.side(3, 7, 2, 10, 8, 3, "s", "kernel_wood")
    c.prop("desk", 9.49, 8, 2, 180)
    c.prop("wooden_chair", 8.61, 7.95, 2, 8)
    c.prop("monitor", 9.52, 8, 2.77, 180)
    for y, yaw in ((7.42, 182), (8.58, 8)):
        c.prop("mug", 9.29, y, 2.77, yaw)
    c.prop("calendar", 9.98, 8.61, 3.38, 180)
    c.add("glow 8.96 8 3.25 .17 .82 .45")
    # two lanes, glass between them
    c.room(3, 10, 2, 6, 16, 5, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    c.room(7, 10, 2, 10, 16, 5, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    c.pane(6, 10, 2, 7, 16, 5, frame=CONCRETE)
    # In the glass, the other passes against an unbroken strip of blue sky.
    workshop.window(c, "e", 10, 11, 3, 4, 2)
    c.side(3, 10, 2, 4, 13, 3, "w", "kernel_rack")
    c.side(3, 10, 3, 4, 12, 4, "w", "kernel_monitor")
    c.side(3, 12, 3, 4, 13, 5, "w", "kernel_listing")
    for x in (5, 7):
        c.side(x, 10, 2, x+1, 16, 3, "down", "kernel_raised")
        c.side(x, 10, 4, x+1, 16, 5, "up", "kernel_wood")
    c.add("glow 8.9 13 3.64 .34 .77 1.66")
    c.add("glow 4.02 11 3.47 .16 .49 .27")
    # The lamp picks out the waiting place at the end of the warmer lane.
    c.room(2, 14, 2, 3, 15, 5, floor="kernel_raised", ceil=CONCRETE, walls=CONCRETE)
    c.lamps(2, 14, 3, 15, 5, "kernel_lamp")
    c.side(3, 13, 2, 4, 14, 5, "w", "kernel_cables")
    c.write("-x", 2, 14, 3.24, "here", .5, "cee", face="kernel")
    c.add("decal -x 98 2 14.5 2.77 scale=0.5")
    c.add("glow 7.88 11.19 3.8 .29 .58 1.14")
    # the dead end behind the arch, and what little light the arch gives
    c.room(7, 16, 2, 8, 17, 5, floor="kernel_raised", ceil=CONCRETE, walls=CONCRETE)
    c.add("glow 7.5 15.6 4.3 .30 .09 .14")
    c.side(7, 16, 2, 8, 17, 5, "n", "kernel_wood")
    c.side(8, 15, 2, 10, 16, 3, "n", "kernel_wood")
    c.write("+y", 8.18, 16, 3.38, "here 2", .5, "cee", face="kernel")
    c.add("glow 7.8 14.37 3.5 .18 .42 .75")
    c.add("glow 3.38 14.5 4.15 .95 .66 .29")
    c.add("""
fork at=6.5,9,3 dir=+y p0=1 p1=0
fork at=4.5,10,3 dir=-y p0=1 p1=1
fork at=8.5,10,3 dir=-y p0=1 p1=2
""")
    wait_plate(c, 2.5, 14.5, 2, look="-x")
    arch(c, 7.5, 16.3, 2, more="ev=10")
    way_in(c, 6.5, 7, 2, "s")
    way_out(c, 4.5, 16, 2, "n")
    return c, """
wait 20
shot door
go 6.5 7.6
wait 40
shot gate
go 6.5 9.6
wait 5
expect two
wait 50
shot two
turn 0 0
wait 40
shot glass
turn 90 0
# straight on: a curtain that has become a wall, and nothing for the other
go 4.5 15
wait 30
shot curtain
expect two
# back, and into the niche; the other walks into the glass
slide 4.5 14.5
turn 180 -10
wait 30
shot niche
slide 2.5 14.5
wait 20
expect sig waits
expect other 7.3 14.5 2 0.3
turn 0 0
wait 30
shot waiting
turn 90 0
push f 70
expect one
expect event 10
turn 0 0
wait 50
shot alone
go 4.5 14.5
go 4.5 19.4
expect done
cam plan 4.5 12 4.6 60 -40
cam lanes 4.5 10.6 3.6 80 -5
cam east 8.5 10.6 3.6 97 -5
cam cups 7.15 8.67 3.54 -16 -14
"""


@region("k2_pillar", "PILLAR")
def pillar():
    """One room, nine wide. The plate is in one far corner and the arch in the
    other, and the two of them come out two steps apart. Walls only ever bring
    them together; the pillar is the one thing that holds the one behind.

    Enemy's thoughts: without the pillar the largest distance is the one they
    start with. The frame of the way out is a notch in the north wall, and a body
    in it is held sideways, but its west side is 4 m from the west wall: it can
    part them by 4, and the arch needs 7.5. The arch stands against the wall
    and not in a niche, because a niche would hold the other one by itself. Any
    muddle is undone by running at the east wall, which brings them together.
    The pillar stands free, away from the arch, so that the arch is seen from
    where one comes out."""
    c = Place("PILLAR", 15, 31, 9, rock=CONCRETE, exposure=1.48, ambient=(.056, .085, .138))
    c.room(5, 7, 2, 10, 9, 5, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    c.side(7, 7, 2, 8, 9, 5, "down", "kernel_channel")
    c.room(3, 10, 2, 12, 19, 5, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    # The last five boxes have been tagged and wheeled to the threshold.
    c.prop("tidy_cart", 5.48, 8, 2)
    c.prop("list_board", 5.01, 8, 3.1)
    c.side(5, 7, 2, 6, 9, 3, "w", "kernel_wood")
    c.side(9, 7, 3, 10, 8, 4, "e", "kernel_monitor")
    c.add("glow 9.2 7.6 3.4 .16 .62 .32")
    c.add("glow 6.2 7.9 3.66 .16 .39 .28")
    # Two cable runs part at the fork. Only one reaches the riser.
    for x, end in ((6, 19), (8, 15)):
        c.side(x, 10, 2, x+1, end, 3, "down", "kernel_channel")
    c.side(8, 15, 2, 10, 16, 3, "down", "kernel_raised")
    workshop.window(c, "n", 8, 19, 3, 3, 2)
    c.side(3, 11, 2, 4, 14, 5, "w", "kernel_rack")
    c.side(3, 14, 2, 4, 15, 5, "w", "kernel_cables")
    c.side(3, 15, 3, 4, 17, 4, "w", "kernel_monitor")
    c.side(3, 15, 2, 4, 17, 3, "w", "kernel_raised")
    c.side(3, 18, 2, 5, 19, 3, "n", "kernel_wood")
    c.side(11, 10, 2, 12, 13, 4, "e", "kernel_books")
    c.side(11, 13, 2, 12, 14, 5, "e", "kernel_cables")
    c.add("glow 9.61 17.65 3.91 .44 .91 2.12")
    c.add("glow 4.15 16.08 3.46 .21 .77 .53")
    # The pillar is the only warm island between the screens and the window.
    c.fill(10, 15, 2, 11, 16, 5, CONCRETE)
    for side, face in (("-y", "kernel_cables"), ("+y", "kernel_cables"), ("-x", CONCRETE), ("+x", CONCRETE)):
        c.paint(10, 15, 2, 11, 16, 5, side, face)
    c.paint(10, 15, 2, 11, 16, 3, "-x", "kernel_wood")
    c.paint(10, 15, 3, 11, 16, 4, "-y", "kernel_monitor")
    c.lamps(9, 15, 10, 16, 5, "kernel_lamp")
    c.add("glow 9.45 15.46 4.27 1.32 .81 .32")
    c.write("+x", 10, 15.99, 3.4, "here", .5, "cee", face="kernel")
    c.write("+x", 10, 15.75, 2.75, "3", 1, "cee", face="kernel")
    c.write("+y", 3.13, 19, 3.23, "2+6 = 8", .5, "cfd", face="kernel")
    # the wall behind the arch is dark, and so is the floor before it and under the plate
    c.side(11, 18, 2, 12, 19, 5, "n", "kernel_wood")
    c.side(11, 18, 2, 12, 19, 5, "down", "kernel_raised")
    c.side(3, 18, 2, 4, 19, 5, "down", "kernel_raised")
    c.add("glow 11.5 18.2 4.2 .30 .09 .14")
    c.add("glow 3.73 18.15 3.32 .26 .51 .39")
    c.add("""
fork at=7.5,9,3 dir=+y p0=1 p1=0
fork at=6.5,10,3 dir=-y p0=1 p1=1
fork at=8.5,10,3 dir=-y p0=1 p1=2
""")
    wait_plate(c, 3.5, 18.5, 2, look="+y")
    arch(c, 11.5, 18.7, 2, more="ev=10")
    way_in(c, 7.5, 7, 2, "s")
    way_out(c, 6.5, 19, 2, "n")
    return c, """
wait 20
go 7.5 7.6
wait 30
shot door
go 7.5 9.6
wait 5
expect two
wait 40
shot room
# the plate is in the far left corner: go there, and the other comes along
go 3.6 18.4
wait 20
expect sig waits
expect other 5.6 18.4 2 0.3
turn 0 -5
wait 30
shot together
# the arch is eight steps away. Back, and run at the east wall: he is in front,
# and I catch up with him
go 5 12
turn 90 0
push r 130
expect other 11.7 12 2 0.2
expect near 11.1 12 2 0.2
turn 80 -8
wait 30
shot pillar
turn 90 0
# north, with the pillar in my way and nothing in his
push f 46
expect near 11.1 14.7 2 0.1
expect other 11.7 15.5 2 0.6
# now west: the pillar holds him, and I walk away
push l 60
turn 0 -3
wait 20
shot apart
turn 90 0
push l 80
expect near 3.3 14.7 2 0.1
expect other 11.3 15.5 2 0.6
expect two
push f 80
expect one
expect event 10
turn 0 -5
wait 40
shot alone
go 6.5 18
go 6.5 22.4
expect done
cam plan 7.5 11 4.7 90 -38
cam corner 4.2 17.6 3.6 -50 -8
cam tags 7.15 8.47 3.46 194 -10
cam count 8.1 14.9 3.58 15 -5
"""


@region("k10_the_one_who_waits", "THE ONE WHO WAITS")
def the_one_who_waits():
    """A cabin with a glass front, two metres up in the wall of a dark hall. The
    one who went in stays up there; everything that has to be done is done below,
    by the other, who will not come along: across a pit on a bridge the cabin
    switches on, to a barred window behind which is the way out, and one white
    tile, on the wall that faces the hall: the one in the cabin sees it across
    the pit and cannot cut it (glass stops a shot, bars do not), the one below
    can. The last cut is for the one who waits.

    The other comes out a quarter turn to the left of the first: when it walks
    north the first walks west, east: north (to the back of the cabin), south:
    east, west: south (to the glass). The plate lies along the east wall of the
    cabin. The arch stands at the tip of a ledge that runs west from the far
    floor along the south wall, over the pit: whoever walks out to it has put
    the first on its plate, at the glass, looking out over the hall, with the
    window and the arch before it. That is the picture one comes back to.

    Enemy's thoughts: the pit is 7 m, and 5 m from the near floor to the tip of
    the ledge. The bridge runs a metre beside the ledge; from it one can hop on
    to the ledge and leave at once, which is the mistake below, not a way round.
    Leaving through the arch before the cut ends in the cabin with one tile and
    nothing to pair it with: the gate is up there and makes another. The first
    may walk through the finished hole and look at the curtain, which is a wall
    for two. No white stone in the hall, and shots do not pass glass: the window
    has bars, the cabin has glass. A dotted line runs from under the cabin's
    button along the wall to where the bridge begins; event 21 is the other's
    arrival on the far floor, by which the hints go. The bridge carries the other without the
    first moving, so the two are not strictly in step; but the first's place
    along the cabin follows the other's north and south, where nothing carries,
    and the walk out along the ledge is longer than the cabin is deep."""
    c = Place("THE ONE WHO WAITS", 18, 30, 10, rock=CONCRETE, exposure=1.52, ambient=(.072, .094, .162))
    # the hall: a floor, a pit, a far floor, and the ledge to the arch
    c.room(3, 15, 2, 16, 20, 8, floor=CONCRETE, ceil=CONCRETE, walls=CONCRETE)
    c.fill(6, 15, 1, 13, 20, 2, ".")
    c.fill(6, 15, 0, 13, 20, 1, "_")
    c.fill(11, 15, 1, 13, 16, 2, CONCRETE)
    for side in "nesw":
        c.side(6, 15, 1, 13, 20, 2, side, CONCRETE)
    c.paint(11, 15, 1, 13, 16, 2, "+z", "kernel_raised")
    c.paint(11, 15, 1, 13, 16, 2, "+y", CONCRETE)
    c.paint(11, 15, 1, 13, 16, 2, "-x", CONCRETE)
    # The first night. An open terminal and a wastebasket full of attempts.
    c.side(3, 15, 2, 6, 20, 8, "down", "kernel_lino")
    c.side(13, 15, 2, 16, 20, 8, "down", "kernel_raised")
    for x in (5, 13):
        c.side(x, 15, 2, x+1, 20, 8, "down", "kernel_channel")
    workshop.window(c, "w", 3, 16, 4, 4, 4)
    c.side(3, 15, 2, 4, 16, 8, "w", "kernel_cables")
    c.side(3, 15, 2, 6, 16, 5, "s", "kernel_wood")
    c.side(3, 19, 2, 5, 20, 4, "n", "kernel_listing")
    c.prop("desk", 4.14, 19.47, 2, 270)
    c.prop("monitor", 4.13, 19.49, 2.77, 263)
    c.prop("papers", 4.78, 19.48, 2.77, 73)
    c.prop("mug", 3.63, 19.26, 2.77, 289)
    c.prop("cactus", 3.44, 19.69, 2.77, 265)
    c.prop("wooden_chair", 3.78, 18.63, 2, 53)
    c.prop("wastebasket", 5.33, 19.54, 2, 175)
    c.prop("papers", 5.53, 18.91, 2, 29)
    c.add("glow 4.11 18.94 3.43 .35 1.15 .62")
    c.add("glow 4.26 17.75 5.73 .54 1.16 2.27")
    # The old machine surrounds the glass. Keep the bridge and its two
    # landings empty. A gap behind the last two racks admits one visitor.
    c.side(5, 19, 2, 11, 20, 8, "n", "kernel_rack")
    for x in (5, 8, 10, 13):
        c.side(x, 19, 2, x+1, 20, 8, "n", "kernel_cables")
    c.side(11, 19, 2, 13, 20, 4, "n", "kernel_wood")
    c.side(11, 19, 7, 13, 20, 8, "n", "kernel_wood")
    c.side(6, 19, 4, 8, 20, 5, "n", "kernel_monitor")
    c.add("glow 7.36 18.89 4.67 .37 1.35 .77")
    c.side(13, 19, 2, 16, 20, 3, "n", "kernel_wood")
    c.side(14, 19, 4, 16, 20, 6, "n", "kernel_cork")
    c.prop("server_rack", 14.77, 18.44, 2, 270)
    c.prop("server_rack", 15.56, 18.44, 2, 270)
    c.prop("cable_drum", 15.49, 16.81, 2, 181)
    workshop.window(c, "e", 16, 16, 4, 3, 4)
    c.side(15, 15, 2, 16, 16, 8, "e", "kernel_cables")
    c.side(15, 16, 2, 16, 20, 3, "e", "kernel_rack")
    c.add("glow 14.72 17.44 4.75 .38 .86 2.04")
    c.add("glow 13.87 19.39 3.35 .19 .51 .34")
    workshop.window(c, "s", 6, 15, 3, 4, 4)
    c.side(10, 15, 2, 11, 16, 8, "s", "kernel_cables")
    c.side(11, 15, 2, 12, 16, 5, "s", "kernel_wood")
    c.side(12, 15, 2, 13, 16, 5, "s", "kernel_listing")
    c.side(13, 15, 2, 15, 16, 3, "s", "kernel_wood")
    c.side(15, 15, 2, 16, 16, 5, "s", "kernel_wood")
    c.write("-y", 14.52, 15, 7.16, "do not", 1, "cee", face="kernel")
    c.write("-y", 14.5, 15, 6.18, "touch,", 1, "cee", face="kernel")
    c.write("-y", 14.82, 15, 5.17, "it works", 1, "cee", face="kernel")
    c.add("glow 13.28 15.84 5.19 1.34 .88 .39")
    # the cabin, its glass, the white wall at its back
    c.room(11, 21, 4, 13, 23, 7, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    c.pane(11, 20, 4, 13, 21, 7, frame=CONCRETE)
    c.side(12, 22, 4, 13, 23, 6, "n", "kernel_plain")
    c.side(11, 21, 4, 12, 22, 5, "w", "kernel_wood")
    c.side(11, 21, 5, 12, 22, 6, "w", "kernel_monitor")
    c.side(11, 22, 4, 12, 23, 7, "w", "kernel_cables")
    c.side(12, 21, 4, 13, 23, 5, "e", "kernel_wood")
    c.side(12, 22, 5, 13, 23, 7, "e", "kernel_listing")
    c.add("glow 11.66 21.51 5.37 .27 .86 .47")
    c.add("glow 12.21 22 6.4 .39 .56 1.05")
    # the way into the cabin: a narrow door at the end of the passage
    c.room(11, 23, 4, 12, 24, 7, floor="kernel_wood", ceil="kernel_wood", walls="kernel_wood")
    c.room(10, 24, 4, 13, 28, 7, floor=CONCRETE, ceil=CONCRETE, walls=CONCRETE)
    c.side(11, 24, 4, 12, 28, 7, "down", "kernel_channel")
    # A coat still on its hook. Someone has swept up outside the cabin.
    c.side(10, 24, 4, 11, 28, 7, "w", "kernel_wood")
    c.side(10, 24, 4, 11, 25, 7, "s", "kernel_books")
    c.side(12, 24, 4, 13, 25, 7, "s", "kernel_cables")
    c.side(12, 24, 4, 13, 28, 7, "e", "kernel_rack")
    c.side(12, 25, 5, 13, 26, 6, "e", "kernel_monitor")
    c.prop("coat_and_hat", 10.02, 24.74, 4.73)
    c.prop("list_board", 10.02, 26.42, 5.04)
    c.prop("broom_bucket", 10.39, 25.92, 4, 15)
    c.add("glow 12.17 25.42 5.51 .27 1.18 .69")
    c.add("glow 10.81 26.16 5.96 .31 .59 1.18")
    # the alcove behind the bars, with the only lamp of the room over the way out
    c.room(12, 11, 2, 15, 14, 5, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    c.fill(13, 14, 3, 15, 15, 5, "|")
    for side in ("up", "down", "e", "w"):
        c.side(13, 14, 3, 15, 15, 5, side, "kernel_wood")
    c.lamps(13, 11, 14, 12, 5, "kernel_lamp")
    c.add("glow 11.4 15.5 4.2 .26 .08 .12")
    c.add("glow 8.49 16.6 5.79 .35 .71 1.48")
    c.side(14, 11, 2, 15, 14, 5, "e", "kernel_wood")
    # The white tile is on the wall that faces the hall through the bars: the
    # one in the cabin sees it across the pit, and the other from its own side
    # of the far floor
    c.side(14, 13, 2, 15, 14, 4, "e", "kernel_plain")
    c.prop("calendar", 14.98, 12.56, 3.36, 180)
    c.side(12, 13, 2, 13, 14, 5, "n", "kernel_cables")
    c.add("glow 13.11 12.44 3.93 .88 .62 .32")
    c.add("""
gate at=11.5,28,5.5 dir=+y p0=1 p3=1 size=3,3,0 id=on1
door at=11.5,23.15,4 size=1,0.3,3 in=on1 p0=4
start at=11.5,26.75,4 p0=270 p1=4
fork at=11,22.5,5 dir=-x p0=1 p1=0
fork at=13,21.5,5 dir=+x p0=1 p1=1
fork at=4.5,15,3 dir=-y p0=1 p1=2
pedestal at=11.5,21.25,4 p0=480 id=bridge
bus at=3,17.6,2.1 dir=+x in=bridge
trace bridge +y 11.5,20,3.8 3,20,3.8
trace bridge -x 3,20,3.8 3,17.6,3.8 3,17.6,2.5
trigger at=14.5,17.5,2 size=3,5,3 p0=1 ev=21
""")
    wait_plate(c, 12.5, 22, 4, deep=2, look="-y")
    arch(c, 11.25, 15.5, 2, along="y", more="ev=11")
    way_out(c, 13.5, 11, 2, "s")
    c.log("+y", 13, 20, 3)
    return c, """
wait 30
shot arrive
go 11.5 22.5
turn 270 -8
wait 40
shot hall
turn 290 -15
wait 30
shot window
# the console at the glass: a bridge of light, for a while
aim 11.5 21.25 5.0
wait 10
use
until sig bridge
slide 12.4 21.6
turn 235 -30
wait 40
shot bridge
until !sig bridge 600
# the gate
go 11.6 22.5
turn 180 0
wait 20
shot gate
go 10.6 22.5
wait 10
expect two
expect sig waits
wait 40
shot two
# through the other's eyes: up there, behind glass, stands the one who waits
swap
wait 20
turn 40 22
wait 30
shot up
cam terminal 5.72 17.27 3.44 126 -5
cam cabin 11.8 16.72 4.13 86 15
cam slate 13.76 18.47 3.44 72 2
# to the line of the bridge; the first is pushed along the cabin, to the console
turn 90 0
go 4.5 17.6
expect other 11.95 21.5 4 0.4
# the first presses it
swap
aim 11.5 21.25 5.0
wait 10
use
until sig bridge
swap
turn 0 0
wait 20
shot span
go 13.6 17.6
go 13.4 15.5
expect ground
turn 270 -5
wait 40
shot bars
# through the bars, to the left: one white tile. The last cut
aim 15 13.5 3.2
wait 30
shot tile
fire 1
wait 20
expect open 1
# and out: along the wall, on to the ledge; up there the first walks to the glass
turn 180 -5
wait 30
shot ledge
go 12.6 15.5
expect two
expect sig waits
wait 10
shot arch
push f 60
expect one
expect event 11
wait 70
shot waited
# the one who waited: the white wall at the back
turn 90 0
aim 12.5 23 5.2
wait 20
fire 0
wait 20
expect linked
shot hole
go 12.5 23.6
until ground
wait 30
shot out
go 13.5 12.2
go 13.5 7.4
expect done
"""


@region("k3_counter", "COUNTER")
def counter():
    """Two low rooms, one behind the other, and a hatch at table height in the
    wall between them. The box is on the side of the one who will leave; the
    plate that opens the niche of the one who waits is on the other side. Both
    hands close when E is pressed, and whoever looks at the box gets it: to
    hand it over one only has to turn both of them round.

    Enemy's thoughts: the far room is two metres deep, so the first is never
    more than an arm from the counter; the box on the near floor is three and a
    half metres from the far room and nobody reaches it through the hatch. A box that is
    held cannot be taken. The plate opens the niche only while something lies
    on it, and the first cannot be on the plate and in the niche. Both rooms
    have their side walls at the same x, so niche and arch stay in one line
    unless a box on the floor is in somebody's way; the walls line them up
    again."""
    c = Place("COUNTER", 14, 30, 9, rock=CONCRETE, exposure=1.42, ambient=(.076, .093, .146))
    c.room(4, 7, 2, 9, 9, 5, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    c.side(6, 7, 2, 7, 9, 5, "down", "kernel_channel")
    # the near room, the far room, and the hatch between them
    c.room(3, 10, 2, 10, 14, 5, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    c.room(3, 15, 2, 10, 17, 5, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    c.room(6, 14, 3, 7, 15, 4, floor="kernel_wood", ceil="kernel_wood", walls="kernel_wood")
    # One strip of walnut passes right through the partition. The lamp falls
    # on its near lip, with the other side lit green from the outgoing tray.
    for side, y in (("n", 13), ("s", 15)):
        c.side(4, y, 2, 9, y+1, 3, side, "kernel_wood")
        c.side(5, y, 3, 8, y+1, 5, side, "kernel_wood")
        c.side(4, y, 3, 5, y+1, 5, side, "kernel_listing")
        c.side(8, y, 2, 9, y+1, 5, side, "kernel_cables")
    c.write("+y", 6.24, 14, 4.2, "in", .5, "cef", face="kernel")
    c.write("-y", 6.87, 15, 4.2, "out", .5, "cef", face="kernel")
    c.lamps(6, 13, 7, 14, 5, "kernel_lamp")
    c.add("glow 6.5 13.24 4.02 .75 .46 .17")
    c.side(5, 15, 3, 6, 16, 4, "s", "kernel_monitor")
    c.add("glow 5.96 15.81 3.38 .16 .77 .44")
    workshop.window(c, "n", 5, 17, 3, 2, 2)
    c.side(9, 15, 2, 10, 17, 5, "e", "kernel_rack")
    c.side(9, 18, 2, 10, 19, 3, "n", "kernel_wood")
    c.write("+y", 9, 19, 3.24, "here", .5, "cef", face="kernel")
    c.add("glow 9.53 17.91 3.52 .13 .55 .32")
    # Printouts queued by a second window. The big stack has a pencil on top.
    workshop.window(c, "w", 3, 11, 3, 2, 2)
    c.prop("long_shelf", 3.02, 12, 2.5)
    c.prop("papers", 3.33, 11.31, 3, 4)
    c.prop("papers", 3.33, 11.98, 3, -5)
    c.prop("mug", 3.28, 12.49, 3, 16)
    c.prop("cactus", 3.29, 13.16, 3, 7)
    c.side(9, 10, 2, 10, 13, 4, "e", "kernel_books")
    c.side(4, 10, 2, 6, 11, 4, "s", "kernel_cork")
    c.write("-y", 8.43, 10, 3.33, "it works", .5, "cef", face="kernel")
    c.prop("calendar", 9.29, 10.02, 3.21, 90)
    c.add("glow 7.45 11.03 3.98 .23 .45 .88")
    c.add("glow 4.05 12.09 3.61 .26 .68 1.48")
    c.add("glow 6.06 16 3.93 .29 .56 1.04")
    c.side(4, 7, 2, 5, 9, 5, "w", "kernel_listing")
    c.side(8, 7, 2, 9, 9, 5, "e", "kernel_books")
    c.prop("coat_hook", 4.8, 8.98, 2.67, 270)
    # the niche of the one who waits, two deep, behind its door
    c.room(9, 17, 2, 10, 19, 5, floor="kernel_raised", ceil=CONCRETE, walls=CONCRETE)
    # the wall behind the arch
    c.side(9, 13, 2, 10, 14, 5, "n", "kernel_wood")
    c.side(9, 13, 2, 10, 14, 5, "down", "kernel_raised")
    c.add("glow 9.5 13.3 4.2 .26 .08 .12")
    c.add("""
fork at=6.5,9,3 dir=+y p0=1 p1=0
fork at=7.5,17,3 dir=+y p0=1 p1=1
fork at=7.5,14,3 dir=+y p0=1 p1=2
box at=6.5,11.2,2
plate at=3.5,15.5,2 id=weight ev=10
door at=9.5,17.15,2 size=1,0.3,3 in=weight p0=4
trace weight -z 4.1,15.5,2 9.5,15.5,2 9.5,16.9,2
""")
    wait_plate(c, 9.5, 18.3, 2, deep=1.4, look="+y")
    arch(c, 9.5, 13.7, 2, more="ev=11")
    way_in(c, 6.5, 7, 2, "s")
    way_out(c, 4.5, 17, 2, "n")
    # The log is above the pinboard, over the other one's shoulder.
    c.log("-y", 6, 10, 4)
    return c, """
wait 20
go 6.5 7.6
wait 30
shot door
go 6.5 9.6
wait 5
expect two
wait 40
shot far
swap
wait 30
shot near
cam slate 4.76 12.21 3.52 266 19
# the box is on this side
go 6.5 12.5
aim 6.5 11.2 2.4
wait 10
use
expect holding
# to the hatch with it
go 6.5 13.1
turn 90 0
wait 30
shot hatch
use
wait 40
expect box 0 6.5 14.4 3.35 0.45
expect empty
# press again, and the same hands take it back: the other looks at its far wall
use
expect holding
use
wait 40
expect box 0 6.5 14.4 3.35 0.45
# turn round. Now the other looks at the counter, and I look at an empty room
turn 270 0
swap
wait 30
shot back
use
expect holding
# to the plate with it
go 4.9 15.7
aim 3.5 15.5 2.4
wait 10
use
until sig weight
wait 20
shot plate
expect empty
# the niche is open. East, then north: I walk into it, the other to the arch
go 9.5 16.3
turn 90 0
wait 20
shot niche
push f 80
expect one
expect event 11
turn 270 0
wait 40
shot alone
go 9.5 16.3
go 4.8 16.3
go 4.8 20.4
expect done
cam incoming 6.38 11.23 3.6 87 -5
cam returns 5.92 16.64 3.54 290 -2
cam printouts 5.13 10.7 3.6 148 -13
"""


@region("k4_blind_side", "BLIND SIDE")
def blind_side():
    """A shut cell with one white tile in its far wall. Behind that wall, a long
    room with the plate and the way out; behind bars, a gallery from which the
    same tile is seen from its other side. One hole with two ends, cut by two
    pairs of eyes: each end where its cutter can see.

    The two come out facing each other's way: when one walks north the other
    walks south. So the first, walking to its plate in the north-east corner,
    sends the other to the south-west corner of the gallery, where the arch is.

    Enemy's thoughts: shots pass bars and not glass, hands and bodies pass
    neither. The cell has one tile and the gallery none: nobody cuts a pair
    alone, and the other never leaves the gallery. The hole stays when one has
    gone through, so walking back is possible."""
    c = Place("BLIND SIDE", 21, 23, 9, rock=CONCRETE, exposure=1.5, ambient=(.066, .088, .144))
    c.room(5, 7, 2, 8, 9, 5, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    c.side(6, 7, 2, 7, 9, 5, "down", "kernel_channel")
    # the cell, the long room, the gallery behind its bars
    c.room(5, 10, 2, 8, 13, 5, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    c.room(3, 14, 2, 10, 17, 5, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    c.room(3, 18, 2, 10, 20, 5, floor="kernel_raised", ceil=CONCRETE, walls=CONCRETE)
    c.fill(3, 17, 2, 10, 18, 5, "|")
    # one block of whitewash between cell and room, white on both faces
    c.paint(6, 13, 2, 7, 14, 4, "-y", "kernel_plain")
    c.paint(6, 13, 2, 7, 14, 4, "+y", "kernel_plain")
    c.lamps(6, 14, 7, 15, 5, "kernel_lamp")
    # The same patch of plaster gets the question once on the cool side
    # and twice on the warm side.
    c.side(5, 12, 2, 6, 13, 5, "n", "kernel_cables")
    c.side(7, 12, 2, 8, 13, 5, "n", "kernel_wood")
    c.side(6, 12, 4, 7, 13, 5, "n", "kernel_wood")
    c.write("+y", 7.14, 13, 3.21, "why", .5, "cee", face="kernel")
    c.add("decal +y 123 7.53 13 3.9 scale=.5")
    workshop.window(c, "w", 5, 10, 3, 2, 2)
    c.side(7, 10, 2, 8, 12, 3, "e", "kernel_rack")
    c.side(7, 10, 3, 8, 11, 4, "e", "kernel_monitor")
    c.side(7, 11, 3, 8, 12, 5, "e", "kernel_listing")
    c.add("glow 6.48 11.58 3.84 .37 .68 1.34")
    c.add("glow 7.15 10.85 3.55 .18 .77 .49")
    # A hat and the broom at the quiet end of the room, away from the plate.
    c.side(3, 14, 2, 4, 17, 3, "w", "kernel_wood")
    c.prop("broom_bucket", 3.42, 16.44, 2, -18)
    c.prop("coat_and_hat", 3.04, 15.36, 2.69)
    c.side(3, 14, 2, 5, 15, 5, "s", "kernel_rack")
    c.side(5, 14, 2, 6, 15, 5, "s", "kernel_wood")
    c.side(7, 14, 2, 8, 15, 5, "s", "kernel_cables")
    c.write("-y", 5.87, 14, 3.54, "why", .5, "cee", face="kernel")
    c.write("-y", 5.89, 14, 3.07, "why", .5, "cee", face="kernel")
    c.side(8, 14, 2, 10, 15, 4, "s", "kernel_cork")
    c.add("glow 6.44 14.7 4.05 1.18 .72 .31")
    c.add("glow 3.87 15.19 3.37 .15 .57 .35")
    # The bars stay in silhouette against the lights above the roofs.
    workshop.window(c, "n", 4, 20, 3, 2, 2)
    workshop.window(c, "n", 7, 20, 3, 2, 2)
    c.side(6, 19, 2, 7, 20, 5, "n", CONCRETE)
    c.side(9, 18, 2, 10, 20, 5, "e", "kernel_rack")
    c.side(3, 18, 2, 4, 20, 4, "w", "kernel_books")
    c.add("glow 5.03 18.42 3.72 .37 .82 2.06")
    c.add("glow 7.98 18.46 3.28 .32 .66 1.45")
    c.side(5, 7, 2, 6, 9, 5, "w", "kernel_books")
    c.side(7, 7, 2, 8, 9, 5, "e", "kernel_cables")
    c.side(3, 18, 2, 4, 19, 5, "w", "kernel_wood")
    c.add("glow 3.6 18.5 4.2 .26 .08 .12")
    c.add("""
fork at=6.5,9,3 dir=+y p0=1 p1=0
fork at=6.5,10,3 dir=-y p0=1 p1=1
fork at=6.5,20,3 dir=+y p0=1 p1=2
""")
    wait_plate(c, 9.5, 16.5, 2, look="+x")
    arch(c, 3.3, 18.5, 2, along="y", more="ev=11")
    way_in(c, 6.5, 7, 2, "s")
    way_out(c, 10, 15.5, 2, "e")
    return c, """
wait 20
go 6.5 7.6
wait 30
shot door
go 6.5 9.6
wait 5
expect two
wait 40
shot cell
# one white tile, and nothing to pair it with
aim 6.5 13 3
wait 10
fire 0
wait 20
expect open 0
turn 0 0
wait 20
turn 180 0
wait 20
turn 90 0
# through the other's eyes: bars, a long room, and the same tile from behind
swap
wait 40
shot gallery
cam other_side 8.3 15.69 3.55 153 2
aim 6.5 14 3
wait 10
fire 1
wait 30
expect linked
shot through
swap
wait 20
shot open
# through the wall
push f 60
expect near 6.5 15 2 1.6
wait 20
shot room
# to the plate in the corner; the other walks the other way, to the arch
swap
turn 225 -5
wait 30
shot arch
swap
go 9.4 16.4
expect one
expect event 11
turn 180 -5
wait 40
shot alone
go 9.4 15.5
go 13.4 15.5
expect done
cam brooms 5.75 14.48 3.59 153 -14
"""


@region("k5_quarter_turn", "QUARTER TURN")
def quarter_turn():
    """A platform in the corner of a hall without a floor. A catwalk leads north
    to the plate and the way out, a ledge east along the wall to the arch. One
    of the two comes out in front of the catwalk, the other in front of a
    pillar. Walking on, the first gets to its plate alone, and then the other
    cannot walk east without the first walking off. Unless the pillar's white
    tile is a way in, and the white tile on the west wall the way out: whoever
    walks north into the pillar comes out walking east, and stays turned.

    Enemy's thoughts: a fall puts both back where they last stood safely, turned
    as they were. Into the west tile and out of the pillar turns the other the
    wrong way (it then walks west when the first walks north); back through
    undoes it. Twice through is half a turn: the other walks into the south
    wall while the first walks up the catwalk, but then it only walks east when
    the first walks west, off the landing. After the turn nothing sends the
    other back into the hole but the first walking south. The pit is 5 m or
    more everywhere; neither tile can be reached from the catwalk."""
    c = Place("QUARTER TURN", 14, 30, 10, rock=CONCRETE, exposure=1.52, ambient=(.065, .093, .145))
    c.room(3, 7, 2, 6, 9, 5, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    c.side(4, 7, 2, 5, 9, 5, "down", "kernel_channel")
    c.room(3, 10, 2, 12, 19, 8, floor=CONCRETE, ceil=CONCRETE, walls=CONCRETE)
    hollow(c, 3, 10, 12, 19, 2, keep=[(3, 10, 6, 13), (6, 10, 12, 11), (5, 13, 6, 18), (4, 18, 7, 19), (3, 13, 4, 14)])
    c.side(3, 10, 2, 6, 13, 8, "down", "kernel_lino")
    c.side(5, 13, 2, 6, 18, 8, "down", "kernel_raised")
    c.side(6, 10, 2, 12, 11, 8, "down", "kernel_raised")
    # the pillar at the platform's edge, with a white tile towards the platform
    c.fill(3, 13, 2, 4, 14, 8, CONCRETE)
    for face in ("+x", "+y", "-y"):
        c.paint(3, 13, 2, 4, 14, 8, face, CONCRETE)
    c.paint(3, 13, 2, 4, 14, 4, "-y", "kernel_plain")
    # and one in the west wall, in the row of the ledge
    c.side(3, 10, 2, 4, 11, 4, "w", "kernel_plain")
    c.lamps(5, 17, 6, 18, 8, "kernel_lamp")
    # A working model with four gardens, hung over the unmapped part of the hall.
    c.prop("wheel_model", 9.04, 15.15, 7.99, 128, "scale=2")
    workshop.window(c, "n", 7, 19, 3, 5, 4)
    c.side(9, 18, 3, 10, 19, 7, "n", "kernel_wood")
    c.side(11, 12, 2, 12, 18, 7, "e", "kernel_rack")
    for y in (12, 15, 18):
        c.side(11, y, 2, 12, y+1, 8, "e", "kernel_cables")
    c.side(11, 13, 4, 12, 15, 5, "e", "kernel_monitor")
    c.side(11, 16, 4, 12, 18, 5, "e", "kernel_monitor")
    c.add("glow 8.67 15.92 6.43 .49 1.01 2.41")
    c.add("glow 10.65 15.35 4.66 .31 1.46 .82")
    c.add("glow 5.42 17.64 5.31 2.85 1.96 .87")
    # A bare band of concrete behind the companion's head. All the colour
    # and calculations run overhead, clear of both white surfaces.
    c.side(3, 11, 4, 4, 13, 6, "w", "kernel_cork")
    c.side(3, 14, 2, 4, 19, 6, "w", "kernel_rack")
    c.side(3, 14, 6, 4, 19, 7, "w", "kernel_cables")
    c.paint(3, 13, 4, 4, 14, 8, "-y", "kernel_cables")
    c.paint(3, 13, 2, 4, 14, 8, "+x", "kernel_wood")
    c.side(3, 10, 4, 4, 11, 8, "w", "kernel_cables")
    c.side(6, 10, 2, 12, 11, 3, "s", "kernel_wood")
    c.side(6, 10, 4, 12, 11, 5, "s", "kernel_listing")
    c.write("-y", 10.26, 10, 3.26, "90+90+90+90", .5, "cee", face="kernel")
    c.add("glow 4.61 11.55 4.25 .41 .88 1.36")
    c.add("glow 8.09 10.78 3.77 .32 .76 1.23")
    c.side(3, 7, 2, 4, 9, 5, "w", "kernel_books")
    c.side(5, 7, 3, 6, 9, 4, "e", "kernel_monitor")
    c.prop("binders", 3.02, 8, 3.64)
    c.add("glow 5.26 8.12 3.34 .13 .71 .41")
    c.side(11, 10, 2, 12, 11, 5, "e", "kernel_wood")
    c.add("glow 11.4 10.5 4.2 .26 .08 .12")
    c.add("""
fork at=4.5,9,3 dir=+y p0=1 p1=0
fork at=5.5,10,3 dir=-y p0=1 p1=1
fork at=3.5,10,3 dir=-y p0=1 p1=2
""")
    wait_plate(c, 5.5, 18.5, 2, wide=3, look="+y")
    arch(c, 11.7, 10.5, 2, along="y", more="ev=11")
    way_in(c, 4.5, 7, 2, "s")
    way_out(c, 5.5, 19, 2, "n")
    # Only the last metre of the landing runs close enough to read this.
    c.log("-x", 3, 16, 3)
    return c, """
wait 20
go 4.5 7.6
wait 30
shot door
go 4.5 9.6
wait 5
expect two
wait 40
shot hall
turn 15 -8
wait 30
shot ledge
turn 90 0
# a step forward; then the two white tiles: on the pillar, and low on the west wall
slide 5.5 11.4
aim 3.5 13 3
wait 20
shot pillar
fire 0
aim 3 10.5 3
wait 20
shot west
fire 1
wait 20
expect linked
# forward: the other walks north into the pillar and comes out of the west wall,
# walking east
turn 90 0
slide 5.5 13.2
wait 10
expect other 3.6 10.5 2 0.5
swap
wait 20
shot turned
swap
# and on, both: one up the catwalk, one along the ledge
slide 5.5 15.5
wait 5
shot both
cam gardens 5.34 13.56 3.61 14 9
cam across 5.39 15.73 3.62 -58 -8
slide 5.5 18.6
expect sig waits
push f 60
expect one
expect event 11
wait 40
shot alone
cam slate 5.25 18.54 3.59 201 -2
go 5.5 22.4
expect done
"""


def switch_cell(c):
    """Give the button and door the same light and follow the circuit under the pane."""
    c.prop("switch_diagram", 6.97, 11.5, 4.25, 180)
    c.prop("switch_run", 8.5, 11, 2)
    c.prop("relay_frame", 10.91, 11.5, 2, 0, "in=opened")
    c.prop("switch_hood", 8.5, 14.5, 2, 90, "in=opened")
    # A second, cold light reaches the lane only once the shutter slides away.
    c.lit_by("opened")
    c.add("""
glow 8.7 14.54 3.35 .86 .39 .09
glow 10.18 11.43 3.78 2.65 1.22 .34
glow 8.79 11.32 2.52 .65 .34 .11
glow 9.24 12.39 4.46 .62 .32 .16
glow 11.99 11.56 3.79 .39 4.2 3.18 2
glow 8.66 14.9 3.62 .18 2.2 1.78 2
glow 9.35 11.44 2.84 .12 1.25 1.12 2
""")
    # Safety paint marks the drop, high on the inside and below the hole.
    for y in (14.5, 17.5):
        c.add(f"decal +x 310 11 {y} 5.88 scale=1")
    c.add("decal -x 310 8 16.5 4.17 scale=1.5")
    c.side(8, 16, 2, 9, 17, 5, "w", "kernel_wood")
    c.add("glow 8.52 16.54 4.22 .96 .42 .19")
    # A coat with no way home, hung above its owner's bucket.
    c.prop("coat_hook", 10.38, 17.96, 2.74, 270)
    c.add("glow 10.6 17.17 4.75 .82 .35 .10")
    c.side(8, 14, 5, 11, 15, 6, "s", "kernel_concrete")
    c.add("glow 9.51 14.62 5.37 .45 .28 .11")
    # The last pool of lamplight is on the plate at the end of the lane.
    c.side(16, 12, 2, 18, 13, 3, "n", "kernel_wood")
    c.side(15, 12, 4, 17, 13, 5, "up", "kernel_wood")
    c.lamps(16, 11, 17, 12, 5, "kernel_lamp")
    c.add("glow 16.5 11.6 2.65 1.4 .74 .18")


@region("k6_again", "AGAIN")
def again():
    """A room with the gate in it. Behind its glass a lobby, and in the lobby's far
    wall, straight ahead of whoever looks through the glass, a door: behind it
    the lane, and at the lane's end the plate that opens the way out. The
    button for that door is in a cell beside the lobby, behind glass as well,
    and the only way into the cell is a hole in the lobby's wall that comes
    out three metres up the cell's wall: whoever goes in does not come back.
    There is an arch in the cell. So the other goes in, presses, and ends
    there; and the one who waited walks into the gate again, and the next one
    finds the lane open.

    The hole turns whoever goes through it a quarter. The button stands on
    the cell's south side, so the one in the cell looks south at it while the
    one in the room looks east, through the glass, at the door: what the
    button does is seen as it is pressed, by the eyes one looks through or in
    the small window of the other's. A chalk strip above the glass shows the
    drop hidden by the corner. Of the two dotted lines, the first runs from
    the button under the glass to the door, the second from the plate at the
    end of the lane to the way out.

    Enemy's thoughts: hands do not pass glass, and through the hole the button
    is more than 3 m off. The hole's far end is out of reach from the cell's
    floor. If the other ends in the cell without pressing, the next one has to
    go in as well: nothing is lost. The plate is the whole east side of the
    room: whatever the other does in the lobby or the lane moves the first
    along it or against the glass, and in the cell the other's south is the
    first's east, so it stays on it while the other walks to the button, and
    from there east and south into the arch. Whoever drops into the cell lands
    against its east wall, a metre and a half from the arch."""
    c = Place("AGAIN", 21, 24, 10, rock=CONCRETE, exposure=1.46, ambient=(.07, .087, .142))
    # the room with the gate, the lobby behind its glass, the doorway, the lane,
    # and the cell
    c.room(3, 10, 2, 7, 13, 5, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    c.room(8, 10, 2, 11, 13, 5, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    c.room(11, 10, 2, 12, 13, 5, floor="kernel_wood", ceil="kernel_wood", walls="kernel_wood")
    c.room(12, 10, 2, 18, 13, 5, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    c.room(8, 14, 2, 11, 18, 8, floor="kernel_raised", ceil=CONCRETE, walls=CONCRETE)
    c.pane(7, 10, 2, 8, 13, 5, frame=CONCRETE)
    for x in (8, 10):
        c.pane(x, 13, 2, x + 1, 14, 5, frame=CONCRETE)
    c.lamps(9, 16, 10, 17, 8, "kernel_lamp")
    # The room is as it was. The cupboards stop at the glass.
    c.side(3, 10, 2, 4, 13, 5, "w", "kernel_cables")
    c.side(6, 10, 2, 7, 11, 5, "s", "kernel_wood")
    c.side(6, 12, 2, 7, 13, 5, "n", "kernel_wood")
    c.side(3, 7, 2, 4, 9, 5, "w", "kernel_books")
    c.side(5, 7, 3, 6, 9, 4, "e", "kernel_listing")
    c.add("glow 5.3 11.5 4 .25 .46 .89")
    c.add("glow 9.5 11.5 4.2 .2 .3 .5")
    # the lane: racks along its south wall, a window in its north wall, a warm
    # light at its end
    c.side(13, 10, 2, 17, 11, 5, "s", "kernel_rack")
    c.side(14, 10, 3, 15, 11, 4, "s", "kernel_monitor")
    c.add("glow 14.5 10.75 3.64 .12 .71 .45")
    workshop.window(c, "n", 13, 13, 3, 3, 2)
    c.add("glow 14.4 12.3 3.8 .25 .53 1.15")
    c.side(17, 10, 2, 18, 13, 5, "e", "kernel_wood")
    c.add("glow 17.3 11.5 4.2 .5 .26 .2")
    # Count the nights over the arch. One bucket in here, no way to fetch it.
    workshop.window(c, "e", 11, 15, 3, 2, 4)
    c.side(8, 17, 2, 11, 18, 8, "n", "kernel_cables")
    c.side(8, 14, 5, 11, 15, 8, "s", "kernel_rack")
    workshop.nights(c, "-y", 10.84, 14, 5.11, 17)
    c.prop("broom_bucket", 10.59, 17.4, 2, 148)
    c.add("glow 10.3 16 4.1 .34 .56 1.26")
    c.add("glow 10.4 14.6 4.53 .82 .52 .22")
    c.add("glow 8.6 15 3.45 .14 .43 .27")
    switch_cell(c)
    c.add("""
fork at=3,11.5,3 dir=-x p0=1 p1=0
fork at=6.5,10,3 dir=-y p0=1 p1=1
fork at=9.5,10,3 dir=-y p0=1 p1=2
pair at=9.5,13,3 dir=+y p0=1
pair at=8,16.5,6 dir=-x p0=1
pedestal at=8.5,14.5,2 p0=4000 p1=90 id=opened ev=10
door at=11.15,11.5,2 size=0.3,3,3 in=opened p0=4
plate at=16.5,11.5,2 id=there ev=12
logic at=1,1,1 p0=1 in=there id=reached
trace opened -z 8.5,14.45,2 8.5,14,2
trace opened -z 8.5,13,2 8.5,11,2 11,11,2
trace reached -z 16,12.4,2 8,12.4,2
trace reached -z 7,12.4,2 4.5,12.4,2 4.5,13,2
""")
    wait_plate(c, 6.5, 11.5, 2, deep=3, look="+x")
    arch(c, 10.5, 14.3, 2, more="ev=11")
    arch(c, 17.7, 11.5, 2, along="y", more="ev=13")
    way_in(c, 4.5, 10, 2, "s")
    way_out(c, 4.5, 13, 2, "n", puzzle="reached")
    return c, """
wait 20
go 4.5 10.8
wait 30
shot room
turn 0 0
wait 40
shot glass
go 3.6 11.5
go 2.6 11.5
wait 10
expect two
wait 30
shot two
swap
wait 30
shot lobby
# the door is shut. Beside the lobby a cell with a button, and a hole in the wall
go 9.5 12.2
turn 90 0
wait 40
shot hole
# in: there is no way back from there
push f 25
wait 70
expect ground
expect two
expect near 10.5 16.5 2 0.9
go 8.6 15.7
aim 8.5 14.5 3
wait 30
shot button
# the one in the room looks at the door now
swap
wait 20
shot shut
use
until sig opened
wait 40
shot open
swap
# the lane is open now, for nobody. But there is an arch in here
turn 270 0
slide 10.5 15.5
wait 20
shot cell
cam tally 9.3 17.2 3.3 285 14
push f 40
expect one
expect event 11
wait 60
shot one
expect !sig reached
# again
go 3.6 11.5
go 2.6 11.5
wait 10
expect two
turn 0 0
wait 40
shot again
swap
go 9.5 11.5
go 16.5 11.5
wait 20
expect sig reached
expect two
shot plate
push f 40
expect one
expect event 13
wait 40
go 4.5 12.5
go 4.5 16.4
expect done
"""


@region("k7_what_he_takes", "WHAT HE TAKES WITH HIM")
def what_he_takes():
    """One box. The plate that opens the way out needs it, on this side; the
    other cannot walk its corridor without it, down which a red beam comes at
    the height of the chest. It goes through the hatch, down the corridor in
    the other's hands, and out through the arch with them: what is carried out
    is lost, and what is lost comes back where it belongs, on this side.

    The door wants both: the box on the plate, and somebody through the arch.
    Without the second wire whoever puts the box straight on to the plate would
    be out again before they have seen what the gate is for; with it they see
    the door stay shut, and a line that runs off under the counter to the other
    side and down the corridor.

    Enemy's thoughts: the corridor is 8 m of beam, twice what anybody stands;
    a jump does not get under or over it. A box put down at the end of the
    corridor and left there can be fetched by the next one, since it shades
    the corridor where it stands: the gate is in the first one's room. The
    plate is 4 m from the door, which shuts in a third of a second. The far
    room is 2 m deep, so that the other is never more than an arm from the
    counter when the first has put the box on it.

    The box drops out of its chute when somebody first comes into the room,
    before their eyes, and out of the same chute when it has been lost: so
    everybody has seen where it comes from before they have to count on it.
    The sign at the mouth of the corridor says what the red light does."""
    c = Place("WHAT HE TAKES WITH HIM", 20, 22, 9, rock=CONCRETE, exposure=1.46, ambient=(.072, .087, .145))
    # the near room with its corridor, the far room, the hatch
    c.room(3, 4, 2, 10, 8, 5, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    c.room(10, 4, 2, 18, 5, 5, floor="kernel_raised", ceil=CONCRETE, walls=CONCRETE)
    c.room(3, 9, 2, 10, 11, 5, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    c.room(7, 8, 3, 8, 9, 4, floor="kernel_wood", ceil="kernel_wood", walls="kernel_wood")
    # The same walnut counter as before. A box comes back to the warm side:
    # out of a chute in the ceiling, with the lamp at its top
    c.fill(7, 9, 5, 8, 10, 7, ".")
    c.lamps(7, 9, 8, 10, 7, "kernel_lamp")
    c.add("glow 7.55 9.74 4.03 .77 .49 .21")
    for side, y in (("s", 9), ("n", 7)):
        c.side(6, y, 2, 9, y+1, 3, side, "kernel_wood")
        c.side(7, y, 4, 8, y+1, 5, side, "kernel_wood")
        c.side(8, y, 3, 9, y+1, 5, side, "kernel_listing")
    c.write("-y", 7.87, 9, 4.22, "out", .5, "cef", face="kernel")
    c.write("+y", 7.23, 8, 4.22, "in", .5, "cef", face="kernel")
    c.side(3, 9, 2, 4, 10, 5, "s", "kernel_cables")
    c.side(4, 9, 2, 5, 10, 3, "s", "kernel_wood")
    c.side(4, 9, 3, 5, 10, 4, "s", "kernel_monitor")
    c.side(9, 9, 2, 10, 11, 5, "e", "kernel_rack")
    c.add("glow 4.54 9.81 3.63 .15 .87 .47")
    c.add("glow 9.38 9.95 3.9 .19 .48 1.07")
    c.side(3, 12, 2, 4, 14, 5, "w", "kernel_books")
    c.side(5, 12, 2, 6, 14, 4, "e", "kernel_cork")
    # A discarded lamp behind the last cabinet. Leave a way round its back.
    c.side(3, 5, 2, 4, 8, 5, "w", "kernel_wood")
    c.side(3, 6, 3, 4, 7, 4, "w", "kernel_monitor")
    c.prop("long_shelf", 3.01, 6.4, 2.54)
    c.prop("papers", 3.32, 5.48, 3.04, -6)
    c.prop("mug", 3.29, 5.96, 3.04, 6)
    c.keep("keep_bulb", 3.37, 7.28, 3.04, -13)
    c.prop("server_rack", 4.64, 6.36, 2, 0)
    c.prop("cable_drum", 4.22, 5.46, 2, 29)
    c.add("glow 3.92 6.86 3.62 .24 .89 .52")
    c.side(3, 7, 2, 4, 8, 5, "n", "kernel_cables")
    c.write("+y", 4.14, 8, 3.47, "it works?", .5, "cee", face="kernel")
    c.side(9, 5, 2, 10, 8, 5, "e", "kernel_rack")
    c.side(9, 5, 2, 10, 6, 5, "e", "kernel_cables")
    workshop.window(c, "s", 5, 4, 3, 4, 2)
    c.side(3, 4, 2, 4, 5, 5, "w", "kernel_cables")
    c.add("glow 6.52 5.14 3.79 .38 .72 1.62")
    # Red light runs against the blue of three more windows down the duct.
    c.side(10, 4, 2, 18, 5, 3, "n", "kernel_wood")
    c.side(10, 4, 3, 18, 5, 5, "n", "kernel_rack")
    for x in (10, 12, 14):
        workshop.window(c, "s", x, 4, 3, 1, 2)
        c.side(x+1, 4, 2, x+2, 5, 5, "n", "kernel_cables")
        c.add(f"glow {x+.52} 4.44 3.76 .096 .21 .44")
    c.side(17, 4, 2, 18, 5, 5, "e", "kernel_wood")
    c.add("glow 16.5 4.5 4.3 .35 .12 .10")
    c.add("""
fork at=3,9.5,3 dir=-x p0=1 p1=0
fork at=6.5,11,3 dir=+y p0=1 p1=1
fork at=6.5,8,3 dir=+y p0=1 p1=2
trigger at=6.5,10,2 size=7,2,3 p0=1 id=arrived
box at=7.5,9.5,5.6 p2=1 in=arrived
decal +x 114 10 5.5 3.6
plate at=4.5,9.5,2 id=weight ev=10
trace weight -z 5.1,9.5,2 7.9,9.5,2 7.9,10.2,2
emitter at=18,4.5,3.5 dir=-x
trigger at=16.4,4.5,2 size=1,.9,2.2 p0=1 id=through
trace through -z 16,4.5,2 8.7,4.5,2 8.7,8,2
trace through -z 8.7,9,2 8.7,10.2,2
logic at=1,1,1 in=weight,through id=both
""")
    # What the door waits for, at the ends of its two lines: a box, and that
    # somebody has left through the arch. The second line comes out from under
    # the counter below the same sign.
    c.add("decal -y 126 8.7 9 2.55 scale=.75 ink=b6f")
    for pic, x, done in ((2, 7.9, "weight"), (126, 8.7, "through")):
        c.add(f"decal -z {pic} {x} 10.56 2 scale=.75 ink=dde")
        c.add(f"decal -z {pic} {x} 10.56 2 scale=.75 ink=8fd8 when={done}")
    wait_plate(c, 9.5, 10, 2, deep=2, look="+x")
    arch(c, 16.5, 4.5, 2, along="y", more="ev=11")
    way_in(c, 4.5, 11, 2, "n")
    way_out(c, 8.5, 11, 2, "n", puzzle="both")
    return c, """
wait 20
go 4.5 10.4
turn 300 -5
wait 30
shot room
go 3.6 9.5
go 2.6 9.5
wait 10
expect two
wait 30
shot hatch
swap
turn 290 -5
wait 40
shot beam
cam workbench 9.24 5.53 3.45 154 -4
cam spare 4.37 7.38 3.31 196 -7
cam duct 9.41 4.5 3.58 0 0
swap
# the box is on this side. Take it; north until nothing moves; then to the hatch
aim 7.5 9.5 2.4
wait 10
use
expect holding
go 7.5 10.6
go 7.5 9.9
turn 270 0
wait 30
use
wait 40
expect empty
expect box 0 7.5 8.5 3.35 0.5
# turn round: the other one faces the counter now, an arm away
turn 90 0
swap
wait 20
shot counter
use
expect holding
# to the south row, sideways, with the box between the beam and me
go 8 6.2
turn 0 0
slide 8 4.5
wait 20
expect alive
shot shield
# down the corridor
slide 12 4.5
wait 10
shot corridor
expect other 9.7 9.3 2 0.5
expect sig waits
slide 15.4 4.5
expect two
wait 20
shot arch
push f 30
expect one
expect event 11
# it comes back
wait 30
turn 180 -15
until box 0 7.5 9.5 2.35 0.4 600
wait 30
shot back
go 8.6 9.6
aim 7.5 9.5 2.4
use
expect holding
go 5.8 9.6
aim 4.5 9.5 2.4
wait 10
use
until sig weight
wait 20
shot plate
go 8.5 10.4
go 8.5 14.4
expect done
"""


@region("k8_shoulders", "SHOULDERS")
def shoulders():
    """The first comes out on a deck three metres up, the other under it, two
    steps to the side. The deck ends; eight metres on is a ledge with the plate,
    two metres high, and nothing leads up to it. Whoever walks off the deck
    falls to the floor beside the other. But if the other is exactly underneath
    when the floor ends, one lands on its head, and since it walks as one walks,
    one stays there, all the way across.

    Enemy's thoughts: from the deck a jump carries 4.4 m, not 8. The other's
    head is 1.75 m up and a jump is 1.23: nobody gets on it from the floor, and
    it jumps when one jumps. From the head the ledge is a step of a quarter
    metre, which is walked; the deck is 1.25 m up, which a jump just does not
    do. The stair in the bay brings whoever fell back to the deck; from its
    steps nobody gets on anybody's head: the wall of the bay stops the one on
    the stair a metre east of where the stair stops the other.
    The west and south walls are flush from floor to ceiling: that is what
    lines the two up. Plate and arch are both in the column in which the two
    arrive, one above the other: the one who carried is at the arch when the
    one who was carried steps on its plate."""
    c = Place("SHOULDERS", 11, 34, 10, rock=CONCRETE, exposure=1.51, ambient=(.072, .11, .16))
    c.room(4, 7, 5, 7, 9, 8, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    c.side(5, 7, 5, 6, 9, 8, "down", "kernel_channel")
    c.room(3, 10, 2, 7, 24, 8, floor=CONCRETE, ceil=CONCRETE, walls=CONCRETE)
    # the deck: a slab one metre thick, two metres of room under it
    c.fill(3, 10, 4, 7, 14, 5, CONCRETE)
    c.paint(3, 10, 4, 7, 14, 5, "+z", "kernel_raised")
    c.paint(3, 10, 4, 7, 14, 5, "-z", CONCRETE)
    c.paint(3, 10, 4, 7, 14, 5, "+y", CONCRETE)
    # the ledge at the far end, two metres high
    c.fill(3, 22, 2, 7, 24, 4, CONCRETE)
    c.paint(3, 22, 2, 7, 24, 4, "+z", "kernel_lino")
    c.paint(3, 22, 2, 7, 24, 4, "-y", CONCRETE)
    # the bay with the stair back up: 1, 2, 3 metres, and between every two of
    # them two treads that stand still (a lift that goes nowhere), so that it
    # is walked and seen to be a stair
    c.room(7, 11, 2, 8, 16, 8, floor=CONCRETE, ceil=CONCRETE, walls=CONCRETE)
    for y, top in ((13, 3), (12, 4), (11, 5)):
        c.fill(7, y, 2, 8, y + 1, top, CONCRETE)
        c.paint(7, y, 2, 8, y + 1, top, "+z", "kernel_raised")
        c.paint(7, y, 2, 8, y + 1, top, "+y", CONCRETE)
        c.paint(7, y, 2, 8, y + 1, top, "-x", CONCRETE)
        for i in (1, 2):
            at = "7.5,%.5f,%.5f" % (y + 1.5 - (i - 1) / 3, top - 1 + i / 3)
            c.add("lift at=%s size=1,.34,0 to=%s in=still_steps" % (at, at))
    c.lamps(4, 22, 5, 23, 8, "kernel_lamp")
    # Two tapes run down this room, one above the other. At the edge
    # of the deck the carpenter has measured the height of both together.
    c.paint(3, 10, 4, 7, 14, 5, "+y", "kernel_wood")
    c.paint(3, 10, 4, 4, 14, 5, "+z", "kernel_lino")
    c.side(3, 10, 2, 4, 22, 8, "down", "kernel_lino")
    c.side(6, 10, 2, 7, 22, 8, "down", "kernel_channel")
    c.write("-y", 6.23, 14, 4.36, "1.75+1.75", .5, "cee", face="kernel")
    for z in (2, 5):
        c.side(3, 10, z, 4, 21, z+1, "w", "kernel_wood")
        c.write("-x", 3, 12.74, z+.34, "here", .5, "cee", face="kernel")
        c.side(3, 10, z, 4, 11, z+2, "w", "kernel_cables")
    for i in range(3):
        c.paint(7, 11+i, 4-i, 8, 12+i, 5-i, "+y", "kernel_wood")
        c.write("-y", 7.66, 12+i, 4.34-i, str(3-i), .5, "cee", face="kernel")
    c.side(7, 11, 3, 8, 16, 8, "e", "kernel_books")
    c.add("glow 7.17 13.44 5.89 .31 .68 1.28")
    c.side(6, 10, 2, 7, 12, 4, "e", "kernel_rack")
    c.side(6, 11, 3, 7, 12, 4, "e", "kernel_monitor")
    c.prop("tidy_cart", 6.52, 11.98, 2, 174)
    c.prop("broom_bucket", 6.62, 13.13, 2, 182)
    c.add("glow 5.68 11.6 3.4 .24 .94 .51")
    c.add("glow 3.89 12.49 3.48 .17 .48 .73")
    c.add("glow 4.56 12.21 6.46 .34 .55 1.13")
    # The west wall stays plain at eye level. From below, two-storey
    # windows cast bars of blue across both bodies on the way over.
    workshop.window(c, "e", 7, 16, 3, 6, 5)
    for y in (18, 21):
        c.side(6, y, 3, 7, y+1, 8, "e", "kernel_wood")
        c.add(f"glow 5.88 {y-.71} 4.67 .41 .87 1.81")
    c.side(3, 15, 6, 4, 21, 8, "w", "kernel_rack")
    for y in (15, 19):
        c.side(3, y, 2, 4, y+1, 8, "w", "kernel_cables")
    c.add("glow 3.85 16.74 3.88 .27 .77 .93")
    c.paint(3, 22, 2, 7, 24, 3, "-y", "kernel_wood")
    c.paint(4, 22, 3, 7, 24, 4, "-y", "kernel_monitor")
    c.add("glow 5.01 21.25 3.41 .29 1.07 .46")
    c.side(3, 21, 2, 4, 24, 6, "w", "kernel_wood")
    c.add("glow 3.6 21.5 3.4 .35 .12 .12")
    # The same word as at the deck, twice, one above the other: where the one
    # who carries ends, and where the one who was carried does.
    c.write("-x", 3, 20.05, 2.34, "here", .5, "cee", face="kernel")
    c.write("-x", 3, 22.95, 4.34, "here", .5, "cee", face="kernel")
    c.add("glow 3.7 20.6 2.9 .5 .4 .25")
    c.add("glow 3.7 23.4 4.9 .5 .4 .25")
    c.add("glow 4.29 22.35 5.88 2.25 1.44 .59")
    c.side(6, 22, 4, 7, 24, 8, "e", "kernel_books")
    c.side(6, 23, 4, 7, 24, 8, "n", "kernel_cables")
    c.prop("binders", 6.98, 23.02, 5.18, 180)
    c.prop("cable_drum", 6.44, 23.49, 4, 213)
    c.side(4, 7, 5, 5, 9, 8, "w", "kernel_listing")
    c.side(6, 7, 5, 7, 9, 8, "e", "kernel_cables")
    c.add("""
fork at=5.5,9,6 dir=+y p0=1 p1=0
fork at=5.5,10,6 dir=-y p0=1 p1=1
fork at=3.5,10,3 dir=-y p0=1 p1=2
""")
    wait_plate(c, 3.5, 23.5, 4, look="+y")
    arch(c, 3.3, 21.5, 2, along="y", more="ev=11")
    way_in(c, 5.5, 7, 5, "s")
    way_out(c, 4.5, 24, 4, "n")
    # Under the deck, facing the back of the one who carries.
    c.log("-y", 7, 10, 3)
    return c, """
wait 20
go 5.5 7.6
wait 30
shot door
go 5.5 9.6
wait 5
expect two
wait 40
shot deck
swap
wait 30
shot under
swap
# west until nothing moves: now the other is exactly underneath
turn 90 0
push l 70
expect near 3.3 10.6 5 0.2
expect other 3.3 10.6 2 0.2
# to the edge
slide 3.3 13.5
turn 90 -40
wait 30
shot edge
# and over it: no fall, only a step down, on to the other's head
turn 90 0
push f 40
wait 20
expect near 3.3 16.5 3.75 0.6
turn 90 -75
wait 30
shot head
cam steps 4.82 17.86 4.26 295 0
cam slate 5.34 12.67 3.37 269 2
cam height 6.46 17.3 4.65 214 -6
swap
turn 90 70
wait 30
shot soles
turn 90 0
swap
turn 90 0
# across the hall on its shoulders, to the ledge
push f 78
expect two
expect other 3.3 21.7 2 0.2
turn 90 -30
wait 20
shot ledge
turn 90 0
# a step up from the head on to the ledge, and on to the plate. The other is at
# the arch already
push f 40
expect one
expect event 11
turn 270 -25
wait 40
shot alone
go 4.5 23.4
go 4.5 27.4
expect done
"""


@region("k9_half_scale", "HALF SCALE")
def half_scale():
    """A hall without a floor but a catwalk two metres wide, and behind glass the
    same hall at half size, with the other in it, too big for it. In the small
    hall are a coarse white wall and a plain white tile. The other has to
    become half as large, so that its steps are half as long; and the two have
    to set out from the same corner, each of its own hall: then the small one
    does in the small hall what the large one does in the large one.

    Everything in the small hall is the large hall scaled by one half about the
    point (21, 10): whoever is in step is half way between that point and the
    other.

    Enemy's thoughts: at full size the other is over the edge when the first
    has gone half way. Shrunk but not lined up it is in the pit at the second
    bend. Shrunk twice it takes quarter steps; grown, double ones. The first
    cannot shrink: no white stone on its side. A fall puts both back where
    they last stood, at the sizes they had.
    The arch stands at the end of the small catwalk with nothing behind it, and
    the plate lies on the large one a little before the door: no wall holds
    either of them there. (With the arch against the far wall, the other could
    be walked to it at full size and left leaning in that corner while the first
    walks its catwalk north and east: found when the simulation was asked.)
    The only walls that set how far north one is of the other are the two
    south walls, so at full size the two are always level, and the arch is six
    metres short of the plate. But the north wall of the small hall holds up
    somebody who jumps against it, over the pit, while the first jumps on: two
    jumps, and nobody had shrunk (found the same way). So the arch, which is
    half as high as others, takes only people who are half as large."""
    c = Place("HALF SCALE", 19, 33, 12, rock=CONCRETE, exposure=1.58, ambient=(.071, .103, .163))
    c.room(4, 7, 2, 7, 9, 5, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    c.side(5, 7, 2, 6, 9, 5, "down", "kernel_channel")
    # the large hall and the small one, glass between them
    c.room(3, 10, 2, 11, 22, 10, floor=CONCRETE, ceil=CONCRETE, walls=CONCRETE)
    c.room(12, 10, 2, 16, 16, 6, floor=CONCRETE, ceil=CONCRETE, walls=CONCRETE)
    c.pane(11, 10, 2, 12, 16, 6, frame=CONCRETE)
    hollow(c, 3, 10, 11, 22, 2, keep=[(3, 10, 11, 14), (5, 14, 7, 16), (5, 16, 11, 18), (9, 18, 11, 22)])
    hollow(c, 12, 10, 16, 16, 2, keep=[(12, 10, 16, 12), (13, 12, 14, 13), (13, 13, 16, 14), (15, 14, 16, 15)])
    for box in ((5, 14, 2, 7, 16, 10), (5, 16, 2, 11, 18, 10), (9, 18, 2, 11, 22, 10)):
        c.side(*box, "down", "kernel_raised")
    for box in ((13, 12, 2, 14, 13, 6), (13, 13, 2, 16, 14, 6), (15, 14, 2, 16, 15, 6)):
        c.side(*box, "down", "kernel_raised")
    # one plain tile in the wall between them, towards the small hall; a coarse wall at its far side
    c.fill(11, 11, 2, 12, 12, 6, CONCRETE)
    c.paint(11, 11, 2, 12, 12, 6, "-x", CONCRETE)
    c.paint(11, 11, 2, 12, 12, 6, "+x", CONCRETE)
    c.paint(11, 11, 2, 12, 12, 4, "+x", "kernel_plain")
    c.side(12, 10, 2, 16, 12, 6, "e", "kernel_coarse")
    c.lamps(10, 12, 11, 13, 10, "kernel_lamp")
    # Even the untidy desk has been made twice. Keep the little one
    # against the south wall, clear of the line between the two white tiles.
    for name, x, y, z, yaw in (
            ("desk", 8.32, 10.48, 2, 90), ("monitor", 8.35, 10.43, 2.77, 96),
            ("papers", 7.68, 10.46, 2.77, 87), ("mug", 8.92, 10.7, 2.77, 101),
            ("desk_fan", 8.98, 10.27, 2.77, 126),
            ("wastebasket", 9.57, 10.38, 2, 64),
            ("calendar", 7.77, 10.02, 3.57, 90)):
        c.prop(name, x, y, z, yaw)
        c.prop(name, (21+x)/2, (10+y)/2, (2+z)/2, yaw, "scale=-1")
    for x, z, h in ((3, 4, 4), (12, 3, 2)):
        # The same number of panes in each back wall.
        size = h//2
        y = 10+6*size
        workshop.window(c, "n", x, y, z, 2*size, h)
        c.side(x, 10, 2, x+4*size, 10+2*size, z+h, "down", "kernel_lino")
        c.side(x+2*size, 10, 2, x+4*size, 11, z, "s", "kernel_wood")
        c.side(x+2*size, 10, z, x+3*size, 11, z+h, "s", "kernel_listing")
        c.side(x+3*size, 10, z, x+4*size, 11, z+h, "s", "kernel_cables")
        c.side(x+2*size, y-1, 2, x+3*size, y, z+h, "n", "kernel_rack")
    c.write("-y", 10.76, 10, 3.2, "1:1", 1, "cee", face="kernel")
    c.write("-y", 15.88, 10, 2.6, "1:2", .5, "cee", face="kernel")
    c.add("glow 8.36 11.17 3.54 .26 1.02 .57")
    c.add("glow 14.68 10.59 2.77 .097 .32 .16")
    c.side(3, 10, 2, 4, 14, 8, "w", "kernel_books")
    c.side(3, 14, 2, 4, 20, 8, "w", "kernel_rack")
    for y in (14, 17, 20):
        c.side(3, y, 2, 4, y+1, 10, "w", "kernel_cables")
    c.side(3, 10, 3, 5, 11, 5, "s", "kernel_cork")
    c.side(10, 16, 2, 11, 22, 3, "e", "kernel_wood")
    c.side(10, 16, 5, 11, 22, 9, "e", "kernel_rack")
    c.paint(11, 11, 2, 12, 12, 6, "-x", "kernel_cables")
    c.write("+x", 11, 20.53, 3.9, "2+2=4", 1, "cee", face="kernel")
    c.write("+x", 11, 20.44, 3.03, "4+4=8", 1, "cee", face="kernel")
    c.write("+x", 16, 15.26, 2.95, "2+2=4", .5, "cee", face="kernel")
    c.write("+x", 16, 15.22, 2.52, "4+4=8", .5, "cee", face="kernel")
    c.side(4, 7, 2, 5, 9, 5, "w", "kernel_cables")
    c.side(6, 7, 2, 7, 9, 5, "e", "kernel_listing")
    c.add("glow 10.14 12.5 5.19 2.94 1.88 .79")
    c.add("glow 5.61 13.51 4.15 .37 .88 1.79")
    c.add("glow 6.02 18.17 5.43 .72 1.42 3.23")
    c.add("glow 9.68 19.42 3.98 .24 .63 1.17")
    c.add("glow 14 11 4.08 .36 .51 .89")
    c.add("glow 13.88 14.64 3.61 .32 .65 1.27")
    c.add("glow 15.5 14.6 3.4 .41 .16 .14")
    c.add("""
fork at=5.5,9,3 dir=+y p0=1 p1=0
fork at=5.5,10,3 dir=-y p0=1 p1=1
fork at=13.5,10,3 dir=-y p0=1 p1=2
join at=15.5,14.75,2 size=1,0.5,1.2 p0=1 scale=-1 in=waits ev=11
""")
    wait_plate(c, 10, 19.5, 2, wide=2, look="+y")
    way_in(c, 5.5, 7, 2, "s")
    way_out(c, 9.5, 22, 2, "n")
    return c, """
wait 20
go 5.5 7.6
wait 30
shot door
go 5.5 9.6
wait 5
expect two
wait 40
shot large
turn 20 -5
wait 40
shot model
cam desk 8.13 13.84 3.69 273 -6
cam copy 14.565 11.92 2.845 273 -6
cam corner 3.61 11.31 4.78 53 -12
swap
wait 30
shot small
# as the small hall's one: the coarse wall to the east, the plain tile to the west
aim 16 11 4
wait 20
fire 0
turn 180 0
aim 12 11.5 3
wait 20
fire 1
wait 20
expect linked
# into the coarse end, out of the tile: half as large
go 15.2 11
go 16.6 11
wait 20
expect size -1
swap
turn 20 -8
wait 30
shot halved
# into the same corner, each of its own hall: south and west until nothing moves
turn 90 0
push b 60
push l 120
expect near 3.3 10.3 2 0.05
expect other 12.15 10.15 2 0.05
# and now the catwalk, in step
slide 6 10.3
slide 6 15
turn 0 -10
wait 30
shot step
turn 90 0
slide 6 17
slide 10 17
turn 300 -10
wait 30
shot bend
turn 90 0
slide 10 18.2
expect two
expect other 15.5 14.1 2 0.1
wait 10
shot plate
push f 20
expect one
expect event 11
turn 270 -15
wait 40
shot alone
go 9.5 21.4
go 9.5 25.4
expect done
"""


@region("k11_hold_still", "HOLD STILL")
def hold_still():
    """Two lanes behind glass. At the end of one, the plate, and a pale light
    along the floor across it. At the end of the other, a pit, and over the pit
    the arch, hung from the ceiling: the other has to jump into it. But when it
    jumps, the first jumps, and has left its plate; the arch is dark, and the
    other falls. Whoever walks into the light is held on the ground, and the
    jump key that lets it loose is a jump as well. Whoever is caught by the
    light in the air, a hand above the floor, hangs there on its plate, and for
    it the jump key adds nothing: it only falls the rest of the way while the
    other one jumps. And one gets to hang like that by jumping once where it
    does no harm: the light catches one again on the way down.

    The plate counts up to half a metre above the floor, the arch from 0.6 m of
    jump on: two who jump together from the ground are never both where they
    have to be, whenever they jump. The one in the light hangs at 0.34 m.

    Enemy's thoughts: the arch cannot be touched from the floor (2.35 m), and
    there is nothing to stand on. The pit is the whole width of the lane. The
    light ends at the wall between the lanes, concrete in its row. The other
    comes out four metres behind the first, so that it is three metres from its
    pit when the light catches the first. A fall puts
    both back to before the first walked into the light, since nobody who is
    held counts as standing safely: so a failed jump leaves nothing behind
    that would make the next one work."""
    c = Place("HOLD STILL", 13, 27, 10, rock=CONCRETE, exposure=1.47, ambient=(.077, .096, .156))
    c.room(3, 7, 2, 6, 9, 5, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    c.side(4, 7, 2, 5, 9, 5, "down", "kernel_channel")
    c.room(3, 10, 2, 6, 16, 6, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    c.room(7, 6, 2, 10, 16, 6, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    c.pane(6, 10, 2, 7, 15, 6, frame=CONCRETE)
    hollow(c, 7, 14, 10, 16, 2)
    c.side(3, 15, 2, 6, 16, 6, "down", "kernel_raised")
    # Two clocks hung the same distance from the forks. Only one ticks.
    c.prop("station_clock", 4.5, 11.08, 6, 90)
    c.prop("ticking_clock", 8.5, 7.08, 6, 90)
    c.side(3, 10, 2, 4, 15, 3, "w", "kernel_wood")
    c.side(3, 10, 3, 4, 11, 6, "w", "kernel_cables")
    c.side(3, 11, 3, 4, 13, 5, "w", "kernel_listing")
    c.side(3, 13, 3, 4, 14, 4, "w", "kernel_monitor")
    c.prop("long_shelf", 3.01, 12.59, 2.5)
    c.prop("papers", 3.29, 11.51, 3, -6)
    c.prop("papers", 3.28, 12.21, 3, 4)
    c.prop("spilled_tea", 3.46, 13.66, 3, 6)
    c.add("glow 3.82 13.51 3.57 .27 1.02 .55")
    c.side(3, 15, 2, 4, 16, 6, "w", "kernel_cables")
    c.side(5, 15, 2, 6, 16, 6, "e", "kernel_wood")
    c.write("+x", 6, 15.86, 3.01, "why", .5, "cee", face="kernel")
    c.side(3, 10, 5, 6, 16, 6, "up", "kernel_raised")
    c.add("glow 4.41 14.91 2.81 .24 .56 1.35")
    c.side(3, 7, 2, 4, 9, 5, "w", "kernel_books")
    c.side(5, 7, 2, 6, 9, 5, "e", "kernel_cables")
    c.side(7, 6, 2, 8, 10, 6, "w", "kernel_rack")
    c.side(7, 9, 2, 8, 10, 6, "w", "kernel_cables")
    c.side(9, 6, 2, 10, 8, 6, "e", "kernel_books")
    workshop.window(c, "e", 10, 8, 3, 5, 3)
    c.side(9, 11, 3, 10, 12, 6, "e", "kernel_wood")
    c.add("glow 9.17 9.94 3.83 .45 .97 1.95")
    c.add("glow 5.05 11.52 4.4 .21 .47 .92")
    c.side(7, 13, 2, 10, 14, 6, "down", "kernel_raised")
    c.side(7, 15, 2, 10, 16, 6, "n", "kernel_wood")
    c.side(9, 14, 2, 10, 16, 6, "e", "kernel_cables")
    c.lamps(8, 13, 9, 14, 6, "kernel_lamp")
    c.add("glow 8.51 13.56 4.82 1.09 .61 .22")
    c.add("glow 8.5 15 5.4 .37 .12 .15")
    c.add("""
fork at=4.5,9,3 dir=+y p0=1 p1=0
fork at=4.5,10,3 dir=-y p0=1 p1=1
fork at=8.5,6,3 dir=-y p0=1 p1=2
still at=3,15.5,2.2 dir=+x
join at=8.5,15,4.35 size=2.6,0.5,1.4 p0=1 in=waits ev=11
""")
    # Behind the arch, where only the one who jumps comes near it.
    c.log("+y", 7, 16, 3)
    wait_plate(c, 4.5, 15.5, 2, wide=3, look="+y", high=0.5)
    way_in(c, 4.5, 7, 2, "s")
    # Nobody has to see this room: it hangs on a side way and ends in a wall.
    # Whoever has got out finds a door beside the gate, back to where they came in
    way_end(c, 4.5, 16, 2, "n")
    c.fill(3, 9, 2, 4, 10, 4, ".")
    c.add("door at=3.5,9.5,2 size=1,.3,2 in=solved p0=4")
    return c, """
wait 20
go 4.5 7.6
wait 30
shot door
go 4.5 9.6
wait 5
expect two
wait 40
shot lane
turn 40 15
wait 40
shot arch
cam dials 4.76 14.96 4.31 295 6
cam spill 4.31 14.43 3.46 216 -17
turn 90 -10
# walk into the light: held, on the plate; the arch lights
slide 4.5 14.2
push f 30
expect held
expect ground
expect sig waits
turn 325 -5
wait 30
shot held
turn 90 -10
# jump once, here, where it does no harm: the light catches me again on the way
# down, and now I hang in the air
jump
wait 70
expect held
expect sig waits
expect two
turn 90 -40
wait 20
shot hang
turn 90 0
# the other walks alone, to the edge of its pit
swap
slide 8.5 13.5
turn 90 18
wait 30
shot edge
turn 90 0
# and jumps. I only fall the rest of the way
push fj 2
push f 40
expect one
expect event 11
wait 30
shot alone
go 4.5 19.4
expect done
"""


@region("k12_reflection", "REFLECTION")
def reflection():
    """A floor of glass, high in a shaft that has neither bottom nor top. One
    white tile in the glass with a hole in it that is always open, and whoever
    drops into it comes out of a ledge far below, head first, and keeps falling
    that way: up, to the underside of the glass. Beyond the glass a wall with
    a slit in it, one metre wide, open upward and downward without end, and
    beyond that the floor with the plate. One of the two falls up and one
    falls down: sole to sole each is the other's floor, and they walk out over
    nothing.

    Both ends of the hole have their tops to the north: the one who went
    through is turned about the north-south line. Forward and back are the
    same for both, left and right opposite. They are mirror images about the
    middle line of the shaft, where the slit is.

    Enemy's thoughts: nothing can be cut. In the slit its walls keep the two
    within 0.2 m of each other, so a step sideways cannot part them. The far
    floor is half a metre in the way of each; a jump parts them, and each lands
    on its own side. If the wrong one goes through the hole, the crossing
    works as well, and the plate is on the other side of the floor from it.
    Either nothing puts both back where they last stood on stone or glass.
    Whoever is under the glass can come up again: a second tile, whose hole
    comes out of a block hung over the glass, three metres above anybody
    standing on it. So the wrong one going down, or both, can be undone.
    The arch under the far floor is written as a space that reaches down from
    it (the engine gives every thing its room above its place, whatever its
    `up`), so it is drawn upright there, lintel against the floor; with
    extents that follow `up` it should stand on the underside (up=-z, at z 9)."""
    c = Place("REFLECTION", 11, 38, 19, rock=CONCRETE, exposure=1.54, ambient=(.079, .108, .167), plumb="own")
    # the room before the gate, at the height of the glass
    c.room(4, 7, 10, 7, 9, 13, floor="kernel_lino", ceil=CONCRETE, walls=CONCRETE)
    c.side(5, 7, 10, 6, 9, 13, "down", "kernel_channel")
    # the shaft: nothing below, nothing above
    c.fill(3, 10, 1, 8, 14, 18, ".")
    c.fill(5, 14, 1, 6, 22, 18, ".")
    c.fill(3, 22, 1, 8, 26, 18, ".")
    for x0, y0, x1, y1 in ((3, 10, 8, 14), (5, 14, 6, 22), (3, 22, 8, 26)):
        c.fill(x0, y0, 0, x1, y1, 1, "_")
        c.fill(x0, y0, 18, x1, y1, 19, "_")
        for side in "nesw":
            c.side(x0, y0, 1, x1, y1, 18, side, CONCRETE)
    # the glass floor with its white tile, the ledge under the tile, the far floor
    c.fill(3, 10, 9, 8, 14, 10, "*")
    c.fill(4, 11, 9, 5, 13, 10, "kernel_plain")
    c.paint(4, 11, 9, 5, 13, 10, "+z", "kernel_plain")
    c.paint(4, 11, 9, 5, 13, 10, "-z", CONCRETE)
    c.fill(4, 11, 1, 5, 13, 5, CONCRETE)
    c.paint(4, 11, 1, 5, 13, 5, "+z", "kernel_plain")
    for face in ("+x", "-x", "+y", "-y"):
        c.paint(4, 11, 1, 5, 13, 5, face, CONCRETE)
    # the way back up for whoever is under the glass: a second tile, with a hole
    # in its underside that comes out of a block hung over the glass
    c.fill(6, 11, 9, 7, 13, 10, "kernel_plain")
    c.paint(6, 11, 9, 7, 13, 10, "-z", "kernel_plain")
    c.paint(6, 11, 9, 7, 13, 10, "+z", CONCRETE)
    c.fill(6, 11, 13, 7, 13, 18, CONCRETE)
    c.paint(6, 11, 13, 7, 13, 18, "-z", "kernel_plain")
    for face in ("+x", "-x", "+y", "-y"):
        c.paint(6, 11, 13, 7, 13, 18, face, CONCRETE)
    c.fill(3, 22, 9, 8, 26, 10, CONCRETE)
    c.paint(3, 22, 9, 8, 26, 10, "+z", "kernel_lino")
    c.paint(3, 22, 9, 8, 26, 10, "-z", "kernel_raised")
    c.paint(3, 22, 9, 8, 26, 10, "-y", CONCRETE)
    # the lamp, in the wall of the slit
    c.paint(4, 18, 10, 5, 19, 11, "+x", "kernel_lamp")
    # Night on both sides of the glass. The two arrows lead into opposite
    # ends of the crossing, with a bright horizon level with the soles.
    c.sky(*workshop.SKY)
    for x, side, z, light in ((7, "e", 10, 11.66), (3, "w", 3, 7.34)):
        c.side(x, 10, z, x+1, 14, z+6, side, "sky")
        c.side(x, 22, z, x+1, 26, z+6, side, "sky")
        c.add(f"glow {x+.5} 12 {light} .39 .93 1.96")
        c.add(f"glow {x+.5} 24 {light} .33 .87 1.67")
    c.side(3, 13, 10, 5, 14, 13, "n", "kernel_wood")
    c.side(6, 13, 6, 8, 14, 9, "n", "kernel_wood")
    c.add("decal +y 98 4.5 14 11.18")
    c.add("decal +y 102 6.5 14 7.82")
    c.write("+y", 3.94, 14, 11.95, "here", .5, "cee", face="kernel")
    # On the underside, reading order and each letter turn together.
    start = len(c.lines)
    c.write("+y", 6.06, 14, 6.74, "here"[::-1], .5, "cee", face="kernel")
    for i in range(start, len(c.lines)):
        c.lines[i] += " rot=2"
    c.add("glow 4.35 12.85 11.53 .38 .81 1.04")
    c.add("glow 6.65 12.85 7.47 .38 .81 1.04")
    for side in ("w", "e"):
        c.side(5, 14, 9, 6, 22, 10, side, "kernel_lino")
        for y in (15, 20):
            c.side(5, y, 4, 6, y+1, 9, side, "sky")
            c.side(5, y, 10, 6, y+1, 15, side, "sky")
    c.add("glow 5.5 18.5 9.51 .64 .41 .17")
    c.add("glow 5.5 15.47 9.04 .15 .41 .72")
    c.add("glow 5.5 20.51 9.96 .15 .41 .72")
    # Even the cleaner has a reflection. Looking north with up=-z, +x
    # in a prop's frame points north, so each yaw loses a quarter turn.
    for name, x, y, z, yaw in (
            ("tidy_cart", 7.58, 23.37, 10, 180),
            ("broom_bucket", 7.54, 24.56, 10, 186),
            ("coat_hook", 3.03, 24.07, 10.71, 0),
            ("cable_drum", 3.48, 23.13, 10, 13)):
        c.prop(name, x, y, z, yaw)
        c.prop(name, 11-x, y, 19-z, yaw-90, "up=-z")
    c.add("glow 5.5 24 11.57 .37 .94 .57")
    c.add("glow 5.5 24 7.43 .37 .94 .57")
    c.side(4, 7, 10, 5, 9, 13, "w", "kernel_books")
    c.side(6, 7, 10, 7, 9, 13, "e", "kernel_cables")
    c.prop("list_board", 6.97, 7.94, 10.96, 180)

    c.add("""
fork at=5.5,9,11 dir=+y p0=1 p1=0
fork at=6.5,10,11 dir=-y p0=1 p1=1
fork at=4.5,10,11 dir=-y p0=1 p1=2
pair at=4.5,12,10 dir=-z up=+y p0=1 size=1,2,0
pair at=4.5,12,5 dir=-z up=+y p0=1 size=1,2,0
pair at=6.5,12,9 dir=+z up=+y p0=2 size=1,2,0
pair at=6.5,12,13 dir=+z up=+y p0=2 size=1,2,0
join at=5.5,25.7,6.8 size=0.9,0.5,2.2 p0=1 in=waits ev=11
""")
    c.log("-x", 3, 23, 12)
    wait_plate(c, 5.5, 25.5, 10, look="+y")
    way_in(c, 5.5, 7, 10, "s")
    # Nobody has to see this room: it hangs on a side way and ends in a wall,
    # and nobody crosses the slit alone. A passage of the building leads from
    # that wall back to the room one came in by, open once it has been reached
    way_end(c, 5.5, 26, 10, "n")
    c.add("pair at=5.5,30,11 dir=+y size=1,2,0 p0=3 in=solved")
    c.add("pair at=6.5,9,11 dir=+y size=1,2,0 p0=3 in=solved")
    return c, """
wait 20
go 5.5 7.6
wait 30
shot door
go 5.5 9.6
wait 5
expect two
wait 40
shot glass
turn 180 -35
wait 30
shot tile
turn 90 0
swap
wait 20
# the other walks on to the white tile, and drops; and comes up under the glass
slide 4.5 11.6
wait 90
expect up 5
expect near 4.5 12.2 9 0.5
swap
turn 150 -60
wait 30
shot under
turn 90 0
# back until nothing moves; then a step to the left, and the other steps to its
# left, which is the other way: sole under sole, with the glass between
push b 40
expect near 6.5 10.3 10 0.1
expect other 4.5 10.3 9 0.1
slide 5.5 10.3
expect other 5.5 10.3 9 0.15
turn 90 -80
wait 30
shot soles
turn 90 -10
slide 5.5 13.4
wait 20
shot slit
cam below 5.24 10.38 7.34 71 3
cam shaft 3.44 10.54 11.74 47 -19
# and on, off the glass: each is the other's floor
turn 90 0
push f 50
expect ground
expect near 5.5 17 9.5 1.5
expect other 5.5 17 9.5 1.5
turn 90 -70
wait 5
shot nothing
turn 90 0
push f 70
expect near 5.5 21.7 9.5 0.1
expect other 5.5 21.7 9.5 0.1
# the far floor is half a metre in the way of each. A jump: one up, one down
push fj 2
push f 40
expect two
expect near 5.5 23.5 10 1
expect other 5.5 23.5 9 1
push f 50
expect one
expect event 11
wait 40
shot alone
cam cart 4.12 22.26 11.53 24 -10
cam reflection 6.88 22.26 7.47 156 10
go 5.5 29.4
expect done
"""


# ---- RELAY: one hall, four bays, a walkway behind a grating above them

# The hall is too large for the kernel's own concrete and lino at 32 texels to
# the metre: its walls, ceiling and the floors of its bays have the same
# pictures at half that (materials.py: dens). A wall takes the density of its
# finest tile, so whoever dresses a large wall of this hall with anything else
# pays for all of it: mklevel says how many rows of the atlas are left.
material("kernel_far", tex="kernel_concrete", dens=-1)
material("kernel_far_floor", tex="kernel_lino", dens=-1)
for _face in ("listing", "cork", "wood", "raised", "cables", "books", "channel"):
    material("relay_" + _face, tex="kernel_" + _face, dens=-1)
material("relay_rack", tex="kernel_rack", dens=-1, self=145)
material("relay_lamp", tex="kernel_lamp", dens=-1, self=247, emit=(.74, .51, .27))

GALLERY = 7                          # x of the walkway; the bays lie east of its grating
EAST = 18                            # x of the hall's east wall
LOW, HIGH, ROOF = 2, 5, 8            # floor of the bays, of the walkway, the ceiling
BAYS = ((10, 18), (19, 29), (30, 40), (41, 48))   # first row of each, and the row of the wall behind it
HATCH = (9, 11, 13)                  # x of the hatch in each of the three walls between them, 2 m wide
AXIS = 13.5                          # x of both doors, of the box and of its chute
FAR, FAR_FLOOR = "kernel_far", "kernel_far_floor"


def wall_lamp(c, x, y, z, face):
    """A lamp set a metre into a wall, so that only its niche is drawn finely:
    x, y, z is the cell of the niche, `face` the side of the wall it is in."""
    dx, dy = {"-x": (1, 0), "+x": (-1, 0), "-y": (0, 1), "+y": (0, -1)}[face]
    c.fill(x, y, z, x + 1, y + 1, z + 1, ".")
    c.paint(x + dx, y + dy, z, x + dx + 1, y + dy + 1, z + 1, face, "kernel_lamp")


def side_way(c, x, y, z, side, number):
    """A way to a room that nobody has to see: twice as long as the others (which
    also makes its walls cheap to draw), and shut to two by a curtain in the
    plane of the wall."""
    w = Way(c, x, y, z, side)
    on = "on%d" % number
    rib(w, 0, 1)
    shell(w, 1, 1 + PASSAGE)
    shell(w, 1 + PASSAGE, 1 + 2 * PASSAGE)
    gate(w, 1 + 2 * PASSAGE, number, on)
    c.add("door at=%s size=%s in=%s p0=4" % (w.point(.5), w.size(.3, 3, 3), on))
    c.add("flush at=%s size=%s p0=1" % (w.point(.1), w.size(.2, 3, 3)))
    return w


def relay_hall(c):
    """The stone of RELAY: two balconies, the hall between them cut into four bays
    by walls that are concrete up to 2 m and a grating above, the walkway along
    its west side behind a grating of its own. One grating to each wall: the eye
    finds one way through the hall, and so does the machine that draws it.
    Nothing that a box could be put on is lower than the ceiling, but the sills
    of the hatches."""
    c.room(GALLERY, 7, HIGH, EAST, 10, ROOF, floor="kernel_lino", ceil=FAR, walls=FAR)
    c.room(GALLERY, 10, LOW, EAST, 48, ROOF, floor=FAR_FLOOR, ceil=FAR, walls=FAR)
    c.room(GALLERY, 48, HIGH, EAST, 51, ROOF, floor="kernel_lino", ceil=FAR, walls=FAR)
    c.fill(GALLERY, 10, HIGH - 1, GALLERY + 1, 48, HIGH, FAR)
    c.paint(GALLERY, 10, HIGH - 1, GALLERY + 1, 48, HIGH, "+z", "kernel_lino")
    c.fill(GALLERY + 1, 10, HIGH, GALLERY + 2, 48, ROOF, "|")
    for y in (10, 47):
        c.fill(GALLERY + 1, y, HIGH, EAST, y + 1, ROOF, "|")
    for (first, wall), hatch in zip(BAYS, HATCH):
        c.fill(GALLERY, wall, LOW, EAST, wall + 1, ROOF, FAR)
        c.fill(GALLERY + 2, wall, LOW + 2, EAST, wall + 1, ROOF, "|")
        c.fill(GALLERY, wall, HIGH, GALLERY + 1, wall + 1, ROOF, ".")
        c.fill(hatch, wall, LOW + 1, hatch + 2, wall + 1, LOW + 2, ".")


def relay_bay(c, k, way, out):
    """The gate of bay k (1..4) in the wall of the walkway: the way in at row
    `way`; the first one comes out at row `out`, the other below it. Where the
    one above waits, at the end of its stretch, before a curtain that is a wall
    for two; where the other leaves, in the far corner, under a lamp."""
    first, wall = BAYS[k - 1]
    c.add("fork at=%d,%g,%d dir=-x p0=%d p1=0" % (GALLERY, way + .5, HIGH + 1, k))
    c.add("fork at=%d,%g,%d dir=-x p0=%d p1=1" % (GALLERY, out + .5, HIGH + 1, k))
    c.add("fork at=%d,%g,%d dir=-x p0=%d p1=2" % (GALLERY, out + .5, LOW + 1, k))
    c.add("join at=%g,%d,%d size=1,2,0.3 dir=+y p0=0 id=waits%d" % (GALLERY + .5, wall - 1, HIGH, k))
    c.add("join at=%g,%g,%d size=0.5,0.9,2.2 p0=1 in=waits%d ev=%d" % (EAST - .3, wall - .5, LOW, k, 10 + k))
    # Its number on the wall behind it, to be found also while it is dark.
    c.write("+x", EAST, wall, LOW + .55, "0", 2, "b6f", face="kernel")
    c.add("flush at=%g,%g,%d size=1,.2,3 p0=1" % (GALLERY + .5, wall + .1, HIGH))
    wall_lamp(c, EAST, wall - 1, HIGH, "-x")
    c.add("glow %g %g %g 1.2 .92 .5" % (EAST - 1.4, wall - 1.3, LOW + 2.5))
    c.add("glow %g %g %g .2 .26 .4" % (AXIS, (first + wall) / 2, ROOF - 1.2))


def relay_hatch(c, k, throw, rest):
    """The hatch in the wall behind bay k: what is put into it is thrown `throw`
    metres on and comes to rest `rest` metres behind the wall, on a plate. From
    then on the way on above is open, and also once somebody has stood behind
    that door, from whichever side they came."""
    first, wall = BAYS[k - 1]
    x = HATCH[k - 1] + 1
    # event 20 + k: the box has been handed on from bay k; the hints go by it
    c.add("pad at=%g,%g,%d to=%g,%g,%d p3=30 size=2,0.8,0.2 ev=%d" % (x, wall + .55, LOW + 1, x, wall + .5 + throw, LOW, 20 + k))
    c.add("plate at=%g,%g,%d id=got%d" % (x, wall + 1 + rest, LOW, k))
    c.add("trigger at=%g,%g,%d size=1,1,2 id=beyond%d" % (GALLERY + .5, wall + 1.5, HIGH, k))
    c.add("logic at=1,1,1 p0=2 in=got%d,beyond%d,solved id=any%d" % (k, k, k))
    c.add("logic at=1,1,1 p0=1 in=any%d id=open%d" % (k, k))
    c.add("door at=%g,%g,%d size=1,.3,3 in=open%d p0=4" % (GALLERY + .5, wall + .5, HIGH, k))
    # From the hatch down, along the foot of the wall and up the edge
    # of the pier next to the door, clear of the first painted hand.
    pier = GALLERY + 1.125
    c.add("trace open%d +y %g,%d,3.5 %g,%d,2.5 %g,%d,2.5 %g,%d,6.5" % (
        k, x - 1.1, wall, x - 1.1, wall, pier, wall, pier, wall))
    # light in the hatch, so that it is an opening and not a picture of one; and
    # at the end of the dotted line, beside the door, what the door waits for
    c.add("glow %g %g %g 1.5 1.2 .7" % (x, wall + .5, LOW + 1.6))
    c.add("decal +y 2 %g %d 6.55 scale=.75 ink=dde" % (GALLERY + 1.56, wall))
    c.add("decal +y 2 %g %d 6.55 scale=.75 ink=8fd8 when=open%d" % (GALLERY + 1.56, wall, k))


# At the far wall two hands pass the number between them. The colours
# follow the work down the hall, from paper to iron to books to night.
RELAY_INKS = ("86cf", "8fc7", "898f", "8af8")
RELAY_LIGHT = ((7.4, 3.6, .92), (1.1, 3.9, 8.5), (7.5, 1.5, 2), (1.35, 6.7, 3.6))


def relay_mural(c, k, y):
    """Two hands pass the same square from one bay to the next.
    The outgoing arm wears the colour the incoming one will have next bay."""
    ink = RELAY_INKS[k - 1]
    for sign, rot, sleeve in ((-1, 1, ink), (1, 3, RELAY_INKS[k % 4])):
        for step in (2.75, 3):
            c.add(f"decal +x 0 18 {y+sign*step} 5.75 scale=6 ink={sleeve}")
        c.add(f"decal +x 0 18 {y+sign*2.55} 5.75 scale=5 ink=8322")
        c.add(f"decal +x 22 18 {y+sign*1.98} 5.75 scale=2 rot={rot} ink=8cef")
    c.add(f"decal +x 2 18 {y} 5.75 scale=4 ink={ink}")
    c.add(f"decal +x 0 18 {y} 5.75 scale=12 ink=8322")
    c.write("+x", 18, y+.5, 5.125, str(k), 2, ink, face="kernel")


def relay_signs(c, k, first, end):
    """At a split, the number is visible from either height. At the other end
    the two palms above the arch and the waiting place light up together."""
    ink = RELAY_INKS[k - 1]
    y = (first+end)/2
    relay_mural(c, k, y)
    # In the first bay the gate opens where a centred numeral would go.
    c.write("-x", 7, 14.75 if k == 1 else y-.25, 5.63, str(k), 3, ink, face="kernel")
    c.write_floor("+y", 7.25, first+.24, HIGH, str(k), 1, ink, face="kernel")
    for row in range(first+2, end-2):
        c.add(f"decal -z 0 7.86 {row+.5} 5 scale=2 ink={ink}")
    c.write_floor("+y", 11, first+.5, LOW, str(k), 2, ink, face="kernel")
    for wall, x, z, row in (("-x", 7, 6.35, end-1), ("+x", 18, 4.48, end-.5)):
        c.add(f"decal {wall} 22 {x} {row} {z} ink=abc")
        c.add(f"decal {wall} 22 {x} {row} {z} ink=8aff when=waits{k}")
    if k <= len(HATCH):
        x = HATCH[k-1]+1
        # Each receiving hand is the colour of the bay the box is going to.
        c.add(f"decal +y 22 {x-1.55} {end} 3.45 rot=3 ink={ink}")
        c.add(f"decal +y 22 {x+1.55} {end} 3.45 rot=1 ink={RELAY_INKS[k]}")
        c.add(f"decal +y 2 {x} {end} 2.5 ink=add")
        c.add(f"decal +y 2 {x} {end} 2.5 ink=8fd8 when=open{k}")
        c.add(f"decal -y 3 {x} {end+1} 2.5 ink={RELAY_INKS[k]}")


def relay_lights(c, k, first, end):
    """Two short banks of light pick out a cross section of the hall. Keep the
    middle dark so the line back to the chute can be followed the whole way."""
    y = (first+end)/2
    r, g, b = RELAY_LIGHT[k-1]
    for x, row, z, power in ((16, y, 6.2, 1.4), (11, y, 6.7, 1.1),
                             (9.1, y, 4.4, .94), (16, end-1.4, 3.65, .54),
                             (7.83, y+.6, 6.54, .4), (12, end-1.9, 4.3, .8),
                             (9.5, first+1.6, 3.42, .6)):
        c.add(f"glow {x} {row} {z} {r*power:g} {g*power:g} {b*power:g}")
    # Enamel on the underside of each crossbeam, broken for the home line.
    for i in range(7):
        for x in (9.5+i/2, 14.5+i/2):
            c.add(f"decal +z 0 {x} {y} 8 scale=4 ink={RELAY_INKS[k-1]}")
    for x in (10, 16):
        c.paint(x, first, ROOF, x+1, end, ROOF+1, "-z", "relay_channel")
        c.lamps(x, int(y)-1, x+1, int(y)+1, ROOF, "relay_lamp")
    for x in (9, 14):
        c.paint(x, first, ROOF, x+4, first+1, ROOF+1, "-z", "relay_raised")
    c.paint(7, first, ROOF, 8, end, ROOF+1, "-z", "relay_wood")
    c.lamps(7, end-2, 8, end-1, ROOF, "relay_lamp")


def relay_belt(c):
    """Follow the wire from the gallery tread down the face of the wall to
    the belt's source. Both ends show the same running figure when it moves."""
    c.add("trace runs -z 7.5,19.97,5 7.5,18.75,5 8,18.75,5")
    c.add("trace runs +x 8,18.75,5 8,18.75,5.36 8,19,5.36")
    c.add("trace runs -y 8,19,5.36 8.5,19,5.36 8.5,19,2.3 12,19,2.3")
    for face, pos in (("-x", "7 20.5 6.42"), ("-y", "12 19 3.18")):
        c.add(f"decal {face} 8 {pos} ink=bbb")
        c.add(f"decal {face} 8 {pos} ink=8fd8 when=runs")
    # Keep both ends of the moving strip clear of the danger paint.
    for y in (21.64, 27.36):
        for x in (8, 10, 14, 16, 17):
            c.add(f"decal -z 23 {x} {y} 2 ink=4bf scale=2")
    for y in (20.3, 21.5, 27.6):
        c.add(f"decal -z 21 12 {y} 2 ink=8fd8 when=runs")
    c.add("decal -x 114 7 33.66 6.46")


def relay_rest(c):
    """Somebody has left one coat and two cups. The low table is out of
    sight behind the cross walls from the first balcony. Spare the long
    views through the bars its little pieces of crockery and brass."""
    c.paint(18, 33, 2, 19, 38, 5, "-x", "relay_wood")
    c.paint(18, 37, 2, 19, 38, 5, "-x", "kernel_books")
    c.paint(18, 33, 3, 19, 34, 5, "-x", "kernel_cork")
    c.log("+x", EAST, 37, 3)
    c.add("trigger at=12.5,33.25,2 size=11,28.5,6 id=by_desk")
    near = "while=by_desk"
    c.prop("desk", 17.52, 35.94, LOW, 180, "size=.89,1.85,.77 p7=1 " + near)
    c.prop("desk_lamp", 17.56, 35.26, 2.77, 161, near)
    c.prop("mug", 17.29, 35.83, 2.77, 171, near)
    c.prop("mug", 17.35, 36.42, 2.77, -11, near)
    c.prop("coat_hook", 17.98, 33.57, 2.61, 180, near)
    c.add("glow 16.9 34 3.24 .82 .64 .44")
    c.add("glow 17.32 35.3 3.12 1.82 1.21 .53")
    c.add("glow 16.8 36.63 3.54 .63 .98 1.4")
    for i, n in enumerate((5, 4)):
        for j in range(n):
            c.add(f"decal +x 18 18 {36.68-.55*j:g} {4.45-.28*i+.01*j:g} scale=.5 ink=cdd")
    c.add("decal +x 20 18 34.31 4.18 scale=.5 ink=cef")


def dress_relay(c):
    """A workshop forty metres long. The bays share a rhythm at roof height,
    but at floor level each has kept something different of the place."""
    # Keep the walkway separate where it joins the balcony, and start a new
    # span at bay three. Less of the long grating is seen in each view.
    c.add("split x 8")
    c.add("split y 30")
    for k, (first, end) in enumerate(BAYS, 1):
        relay_lights(c, k, first, end)
        c.paint(18, first, 2, 19, end, 3, "-x", "relay_wood")
        c.paint(18, first, 7, 19, end, 8, "-x", "relay_wood")
        c.paint(18, first, 2, 19, first+1, 8, "-x", "relay_cables")
        c.paint(6, first, 5, 7, first+1, 8, "+x", "relay_cables")
        c.paint(6, first+1, 5, 7, end, 6, "+x", "relay_wood")
        c.paint(7, first, 4, 8, end, 5, "+x", "relay_wood")
        c.paint(18, first+1, 5, 19, end-1, 7, "-x", "hub_stone")
        c.paint(9, first, 1, 10, end, 2, "+z", "relay_channel")
        if k <= len(HATCH):
            c.paint(9, end, 2, 18, end+1, 3, "-y", "relay_wood")
            c.paint(9, end, 2, 18, end+1, 3, "+y", "relay_raised")
            c.paint(8, end, 4, 9, end+1, 8, "-y", "relay_cables")
        relay_signs(c, k, first, end)

    # The first machine is all paper. The last looks out over the roofs.
    c.paint(18, 12, 2, 19, 16, 4, "-x", "relay_listing")
    c.paint(6, 14, 2, 7, 18, 4, "+x", "relay_cork")
    c.paint(18, 20, 2, 19, 28, 4, "-x", "relay_rack")
    c.paint(6, 22, 2, 7, 26, 4, "+x", "relay_rack")
    c.paint(6, 23, 5, 7, 24, 8, "+x", "relay_cables")
    c.paint(18, 30, 2, 19, 32, 5, "-x", "relay_books")
    c.paint(6, 34, 5, 7, 35, 8, "+x", "relay_books")
    c.paint(18, 42, 2, 19, 46, 4, "-x", "kernel_window")
    c.paint(6, 44, 2, 7, 48, 4, "+x", "kernel_window")
    c.paint(9, 48, 2, 18, 49, 5, "-y", "relay_wood")
    c.paint(12, 48, 2, 16, 49, 4, "-y", "kernel_window")
    c.add("glow 13.5 46.6 3.39 1.2 2.4 6.3")
    c.add("glow 13.5 13.3 4.8 8.5 5.4 2.4")
    c.paint(10, 9, 2, 18, 10, 5, "+y", "relay_wood")
    c.paint(12, 9, 2, 16, 10, 4, "+y", "relay_cork")
    for y in (8.5, 49.5):
        c.add(f"glow 16.2 {y} 6.62 1.65 1.13 .68")
        c.add(f"glow 9.5 {y} 6.62 1.1 1.73 2")
        c.paint(7, int(y)-1, 8, 18, int(y)+2, 9, "-z", "relay_wood")
        c.side(7, int(y)-1, 5, 8, int(y)+2, 8, "w", "relay_books")


@region("k_relay", "RELAY")
def relay():
    """One hall, seen from its first door to its last. Four bays in a row below,
    a walkway behind a grating above. A box drops out of a chute in the first
    bay as one comes in, on to the plate that holds the last door open, forty
    metres on: a line of lights runs over the ceiling from the chute to that
    door. Each bay's way on, above, opens when the box has gone through that
    bay's hatch, which throws it into the next bay; so the box has to travel
    the whole hall, and the last door shuts the moment it is lifted. Whoever
    is above only walks and waits. The other one, below, carries.

    Bay 1 has nothing in the way. In bay 2 a belt of light crosses a pit
    while somebody stands on the plate above: stands, and does not walk. In
    bay 3 the way to the hatch is a lane with red light in it, walked behind
    the box. Bay 4 has no hatch, only the arch. What the other one carries
    out through an arch is lost, and what is lost drops out of its chute: at
    the far end of the hall, on to its plate, and the door beside the one who
    waited opens.

    A mistake costs a walk and no more. A box taken out too early lies at
    home again, the ways already gone through stay open, and what a bay has
    once handed on stays done for good (the belt runs, the red light is out:
    p4=4,5 in the region's memory, clear of the log and keepsake).

    Enemy's thoughts: no body gets through a hatch (1 m high) and no box
    through anything else: the gratings reach the ceiling, and a box held
    overhead in a jump comes to 4 m. From the far side of a hatch the box is
    3 m off, out of reach, and whatever is put back into a hatch is thrown on
    again. A box in the pit comes home. The pit is 5 m, the belt runs only
    while the one above stands on its plate, and whoever walks on the belt
    walks the one above off the plate. The lane is 3 m of light between its
    walls after 3 m of open side, twice what anybody stands; its light goes
    out for good when somebody has come through it, or a box put down beyond
    it could never be fetched. Doors open to whoever stands behind them, so
    nobody who comes back into the hall from its far end is shut in there.
    Going back a bay to fetch the box out of the far side of its hatch does
    not work: see above. Nothing here can be cut.

    Secret: the room behind the grating in bay 3 (x 13..17, y 33..37), which
    nobody has to enter. Its line of the log is above the two cups."""
    c = Place("RELAY", 29, 62, 13, rock=FAR, exposure=1.3, ambient=(.06, .07, .10), detail=-1)
    relay_hall(c)
    # the chute over the plate of the last door. The box drops out of it when
    # somebody first stands on the south balcony, before their eyes
    c.fill(13, 13, ROOF, 14, 14, ROOF + 3, ".")
    c.lamps(13, 13, 14, 14, ROOF + 3, "kernel_lamp")
    c.add("glow 13.5 13.5 7.4 2.2 1.8 1.1")
    c.add("trigger at=12.5,8.5,5 size=11,3,3 p0=1 id=arrived")
    c.add("box at=13.5,13.5,8.6 p2=1 in=arrived")
    c.add("plate at=13.5,13.5,2 id=home")
    # the line from the plate: over the floor, up the wall, across the ceiling
    # to the chute, and from the chute down the middle of the hall to the door
    c.add("trace home -z 14.1,13.5,2 16.5,13.5,2 16.5,11.4,2 18,11.4,2")
    c.add("trace home +x 18,11.4,2 18,11.4,8")
    c.add("trace home +z 18,11.4,8 13.5,11.4,8 13.5,12.9,8")
    c.add("trace home +z 13.5,14.1,8 13.5,51,8")
    # bay 1: nothing but the box, the hatch and the arch
    relay_bay(c, 1, 11, 13)
    relay_hatch(c, 1, 1.7, 1.6)
    # bay 2: a pit, and a belt of light over it that runs while somebody stands
    # on the plate above. The first one comes out standing on it: the belt is
    # seen at work from the first moment, and seen to stop when one walks on
    relay_bay(c, 2, 21, 20)
    relay_hatch(c, 2, 1.2, 1.0)
    hollow(c, GALLERY, 22, EAST, 27, LOW)
    c.add("plate at=7.5,20.5,5 id=belt")
    c.add("logic at=1,1,1 p0=1 in=got2 p4=4 id=done2")
    c.add("logic at=1,1,1 p0=2 in=belt,done2 id=runs")
    c.add("bus at=12,19,2.1 dir=+y in=runs")
    # bay 3: a lane with red light in it, the only way to the hatch. One steps
    # into its south end from the side, out of a bay 2 m wide and 3 m deep, in
    # which somebody who carries a box can turn; a block stops the light there
    relay_bay(c, 3, 32, 30)
    relay_hatch(c, 3, 1.7, 1.6)
    c.fill(GALLERY, 31, LOW, GALLERY + 1, 32, HIGH - 1, FAR)
    c.fill(GALLERY + 1, 31, LOW, GALLERY + 2, 32, HIGH, FAR)
    c.fill(9, 31, LOW, 10, 32, ROOF, FAR)
    c.fill(GALLERY, 32, LOW, GALLERY + 1, 40, HIGH - 1, FAR)
    c.fill(GALLERY + 1, 32, LOW, GALLERY + 2, 40, HIGH, "|")
    c.fill(10, 35, LOW, 12, 36, ROOF, "|")
    c.fill(10, 36, LOW, 11, 38, ROOF, "|")
    c.fill(12, 32, LOW, EAST, 33, ROOF, "|")
    c.fill(12, 33, LOW, 13, 35, ROOF, "|")
    c.add("trigger at=14.3,39,2 size=7.4,2,2 p0=1 id=through")
    c.add("logic at=1,1,1 p0=1 in=through p4=5 id=done3")
    c.add("emitter at=9.5,40,3.5 dir=-y in=!done3")
    c.add("decal -x 114 10 31.5 3.6")
    # bay 4: only the arch
    relay_bay(c, 4, 41, 43)
    # the two doors, and two ways to rooms that nobody has to see
    way_in(c, AXIS, 7, HIGH, "s")
    # no curtain in the plane of the last door: two never get as far as this,
    # and from the first door one should see whether it is open
    way_out(c, AXIS, 51, HIGH, "n", puzzle="home", alone=False)
    c.lamps(13, 53, 14, 54, ROOF, "kernel_lamp")
    c.add("glow 13.5 52.6 7 3.6 3 1.9")
    c.add("glow 13.5 49.5 7.2 .5 .42 .3")
    side_way(c, EAST, 8.5, HIGH, "e", 3)
    side_way(c, EAST, 49.5, HIGH, "e", 4)
    dress_relay(c)
    relay_belt(c)
    relay_rest(c)
    # The small chalk letters need the grain of a little real timber.
    c.paint(15, 6, 5, 18, 7, 8, "+y", "kernel_wood")
    c.paint(15, 51, 5, 18, 52, 8, "-y", "kernel_wood")
    c.write("-y", 17.7, 7, 6.52, "later", .75, "cee", face="kernel")
    c.write("+y", 15.25, 51, 6.52, "not now", .75, "cee", face="kernel")
    return c, """
wait 20
go 13.5 7.4
wait 70
shot door
cam far 13.5 30.5 6.6 90 0
cam hall 16.5 9.3 6.9 96 -14
cam hands 10.5 14.8 3.57 15 12
go 13.5 9.6
turn 90 -50
wait 30
shot box
turn 90 0
# on to the walkway, and into the gate in its wall
go 7.5 9.5
go 7.5 11.5
turn 180 0
wait 10
push f 30
expect two
turn 0 -45
wait 30
shot two
# the other one walks to the box, and lifts it: the line goes dark
swap
go 12.2 13.5
aim 13.5 13.5 2.4
wait 5
use
expect holding
expect !sig home
wait 20
cam dark 13.5 30.5 6.6 90 0
# to the hatch
go 10 15.5
go 10 17.6
turn 90 0
wait 20
shot hatch
use
wait 60
expect sig got1
expect sig open1
# and along the wall into the arch, while I stand where I stand
push r 110
expect one
expect event 11
go 7.5 19.6
# bay 2: I come out on a plate, and down there a belt of light runs over the pit
go 7.5 21.5
turn 180 0
push f 30
expect two
expect sig belt
turn 20 -40
wait 40
shot pit
swap
go 8.8 20.5
aim 10 20.55 2.4
wait 5
use
expect holding
# on to the belt, and stand: it carries the other one, while I do not walk
go 11.9 20.5
turn 90 0
cam belt 7.7 21.5 6.6 30 -35
swap
expect sig belt
until other 12 28.6 2 0.6 600
use
wait 60
expect sig got2
expect sig open2
expect sig done2
push r 90
go 7.5 28.6
expect one
expect event 12
go 7.5 30.6
# bay 3
go 7.5 32.5
turn 180 0
push f 30
expect two
swap
go 10.7 30.5
aim 12 30.85 2.4
wait 5
use
expect holding
turn 90 0
wait 10
swap
turn 30 -45
wait 20
shot red
turn 90 0
swap
# into the bay beside the lane; sideways into the red light, the box before
# the chest; and on behind it, looking nowhere else
slide 10.6 30.6
slide 10.6 33.3
slide 9.5 33.3
wait 10
expect alive
shot light
cam lane 7.7 34.6 6.6 300 -62
slide 9.5 38.3
expect alive
expect two
# out of it sideways, the box still in front; to the hatch
slide 14 38.3
expect sig through
expect sig done3
slide 14 39.6
wait 10
use
wait 60
expect sig got3
expect sig open3
cam coat 14 35.35 3.65 1 1
cam cups 16.34 36.08 3.36 350 -11
push r 60
expect one
expect event 13
go 7.5 41.6
# bay 4: the box, and nowhere to put it
go 7.5 41.5
turn 180 0
push f 30
expect two
turn 0 -40
wait 40
shot bare
swap
go 12.7 43.4
aim 14 42.6 2.4
wait 5
use
expect holding
go 12.7 47.6
swap
# and let the other one take it along
turn 0 -38
wait 40
shot last
push f 80
expect one
expect event 14
cam windows 12 43 3.6 18 11
until box 0 13.5 13.5 2.38 0.5 400
wait 40
expect sig home
expect sig open
go 7.5 49.5
go 13.5 49.5
turn 270 -8
wait 40
shot back
turn 90 0
wait 20
shot out
go 13.5 55.4
expect done
"""
