"""ANY MOMENT NOW: the chambers of the wheel, where everybody carries their own
down along, and the axle at its end.

White shell takes cuts, everything else is hull, planks, earth and tiles. What a
side of a room is made of tells which way it lies, in every chamber: a lawn below,
vegetable beds in the west, turquoise kitchen tiles in the east, a wooden deck
overhead, bulkheads and stars in the north and south, where the axle points. The black
bottoms are pits for whoever falls that way, and walls to everybody else.

Every chamber hangs between two passages that look the same (way_in, way_out). A
plumb nobody sees rules in them, so one comes and goes upright; whoever has lost
their way in a room and gets as far as the passage they came by is at home again.
In which order the chambers come is in links.py.
"""
import kits
from carve import Place
from kits import wheel
from regions import region

PASSAGE = 4                          # metres from the door of a passage to its gate
STARLIGHT = (.022, .025, .034)       # what light there is without any lamp


class Way:
    """A passage that leads out of a room: a runs along it from the inner side of
    the wall, b across it to the right of whoever leaves, h up from its floor."""

    TURN = {"n": (0, 1), "s": (0, -1), "e": (1, 0), "w": (-1, 0)}
    LOOK = {"n": "+y", "s": "-y", "e": "+x", "w": "-x"}
    YAW = {"n": 90, "s": 270, "e": 0, "w": 180}
    BACK = {"n": "s", "s": "n", "e": "w", "w": "e"}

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
        """Its sides as seen when leaving: left, right, end, and where it begins."""
        return {"n": "wens", "s": "ewsn", "e": "nsew", "w": "snwe"}[self.side]

    def upright(self, a0, a1):
        """The plumb nobody sees, from a0 to a1."""
        self.c.add("plumb_bob at=%s size=%s p0=0" % (self.point((a0 + a1) / 2, 0, -.5), self.size(a1 - a0, 4, 4.5)))


def shell(w, a0, a1):
    """A stretch of passage, 3 m wide and high: hull with a board at knee height, a
    wooden floor, and a lamp in the middle of its ceiling."""
    c = w.c
    box = w.cells(a0, a1, -1.5, 1.5, 0, 3)
    c.room(*box, floor="wheel_planks", walls="wheel_hull", ceil="wheel_hull")
    left, right, _, _ = w.walls()
    for side in (left, right):
        c.side(*box[:5], box[2] + 1, side, "wheel_padding")
    middle = (a0 + a1) // 2
    lamp = w.cells(middle, middle + 1, -.5, .5, 0, 3)
    c.lamps(*lamp[:2], *lamp[3:5], w.z + 3, "wheel_lamp")
    return box


def rib(w, a0, a1, wide=3, high=3):
    """The orange frame of an opening through a wall."""
    box = w.cells(a0, a1, -wide / 2, wide / 2, 0, high)
    w.c.room(*box, floor="wheel_grate", walls="wheel_padding", ceil="wheel_padding")
    return box


def gate(w, a, number, on):
    """The end of a passage: an opening as large as itself; links.py says where to."""
    w.c.add("gate at=%s dir=%s p0=%d p1=@nowhere p2=0 p3=1 size=3,3,0 id=%s" % (w.point(a, 0, 1.5), w.LOOK[w.side], number, on))


def way_in(c, x, y, z, side, number=1, start=True):
    """Where one comes in: x, y is the middle of the threshold, in a wall on that
    side of the room. Its door is open while there is something behind the gate."""
    w = Way(c, x, y, z, side)
    on = "on%d" % number
    rib(w, 0, 1)
    shell(w, 1, 1 + PASSAGE)
    gate(w, 1 + PASSAGE, number, on)
    c.add("door at=%s size=%s in=%s" % (w.point(.5), w.size(.3, 3, 3), on))
    w.upright(0, 2 + PASSAGE)
    if start:
        c.add("start at=%s p0=%d p1=4" % (w.point(PASSAGE - .25), w.YAW[w.BACK[side]]))
    return w


def rib_or_slot(c, w, slot):
    """The opening of a way out: a frame, or a hole from b0 to b1 and h0 to h1."""
    if slot:
        c.room(*w.cells(0, 1, *slot), floor="wheel_grate", walls="wheel_padding", ceil="wheel_padding")
    else:
        rib(w, 0, 1)


def way_out(c, x, y, z, side, number=2, puzzle="", lock=3, curtain=True, slot=None, up="+z"):
    """Where one goes on. The door listens to the signal `puzzle`; without one the
    way is open. Behind it are a curtain that keeps boxes and open ends inside,
    the place where the chamber counts as solved, and after `lock` metres a second
    door that is open while the next region is there. Once solved, always open.
    It takes them in whichever way they fall, and sets them on their feet, but not
    before they are well inside: whoever drops in walking sideways would stand next
    to the rim with their nose to a wall, and not know that they are through. slot
    makes the opening smaller, for people of another down only: from b0 to b1 and
    from h0 to h1, with a door that stands as they do, `up`."""
    w = Way(c, x, y, z, side)
    on = "on%d" % number
    rib_or_slot(c, w, slot)
    shell(w, 1, 1 + lock)
    rib(w, 1 + lock, 2 + lock)
    shell(w, 2 + lock, 2 + lock + PASSAGE)
    gate(w, 2 + lock + PASSAGE, number, on)
    if puzzle:
        c.add("logic at=1,1,1 p0=2 in=%s,solved id=open" % puzzle)
        b0, b1, h0, h1 = slot or (-1.5, 1.5, 0, 3)
        # A small door is level with the wall: one could get stuck in a recess.
        c.add("door at=%s size=%s in=open up=%s" % (w.point(.17 if slot else .5, (b0 + b1) / 2, h0), w.size(.3, b1 - b0, h1 - h0), up))
    if curtain:
        c.add("flush at=%s size=%s" % (w.point(1.3), w.size(.2, 3, 3)))
    c.add("done at=%s size=%s p1=1 id=over" % (w.point(lock - .1), w.size(1.2, 3, 3)))
    c.add("logic at=1,1,1 in=over p0=1 p4=1 id=solved")
    c.add("door at=%s size=%s in=%s" % (w.point(1.5 + lock), w.size(.3, 3, 3), on))
    w.upright(1.4 if slot else 2.2, 3 + lock + PASSAGE)
    return w


def side_way(c, out, left=True, number=3):
    """A way to a room that nobody has to see, off the passage of the way out `out`,
    whose lock has to be 6 m long. It has a curtain, and a word beside it."""
    turn = {"n": "w", "w": "s", "s": "e", "e": "n"}
    side = turn[out.side] if left else turn[turn[turn[out.side]]]
    x, y, _ = out.at(5.5, -1.5 if left else 1.5)
    w = way_in(c, x, y, out.z, side, number, start=False)
    c.add("flush at=%s size=%s" % (w.point(1.3), w.size(.2, 3, 3)))
    # Chalk on a board.
    x0, y0, z0, x1, y1, z1 = w.cells(0, 1, -4.5 if left else 1.5, -1.5 if left else 4.5, 1, 2)
    c.paint(x0, y0, z0, x1, y1, z1, kits.SIDES[out.walls()[0 if left else 1]][0], "wheel_planks")
    for h, words in ((1.58, "got a"), (1.16, "moment?")):
        px, py, pz = w.at(0, -3.9 if left else 2.1, h)
        c.write(w.LOOK[side], px, py, pz, words, .5, ink="EEC", face="kernel")


def last_room(c, x, y, z, side, puzzle, back, slot=None, up="+z"):
    """The end of a side way: behind a door in a wall of the chamber, as in way_out, a
    small room where everybody stands upright, with a bench and something to read on
    the northern wall. An end of the building leads from
    there to `back`, (x, y, z, side) of the middle of its foot, near where one came
    in, and is open from then on."""
    w = Way(c, x, y, z, side)
    rib_or_slot(c, w, slot)
    b0, b1, h0, h1 = slot or (-1.5, 1.5, 0, 3)
    if puzzle:
        c.add("logic at=1,1,1 p0=2 in=%s,solved id=open" % puzzle)
        c.add("door at=%s size=%s in=open up=%s" % (w.point(.17 if slot else .5, (b0 + b1) / 2, h0), w.size(.3, b1 - b0, h1 - h0), up))
    c.add("flush at=%s size=%s" % (w.point(1.3), w.size(.2, 3, 3)))
    box = w.cells(1, 7, -1.5, 3.5, 0, 4) if side in "ne" else w.cells(1, 7, -3.5, 1.5, 0, 4)
    c.room(*box, floor="wheel_planks", walls="wheel_hull", ceil="wheel_beans", n="wheel_planks")
    mid = (box[0] + box[3]) / 2, (box[1] + box[4]) / 2
    c.lamps(int(mid[0]) - 1, int(mid[1]), int(mid[0]) + 1, int(mid[1]) + 1, box[5], "wheel_lamp")
    c.add("plumb_bob at=%g,%g,%g size=%g,%g,5 p0=0" % (*w.at(4.2 if slot else 3.5, 1 if side in "ne" else -1)[:2], z - .5, *map(float, w.size(5.7 if slot else 7, 6, 0).split(",")[:2])))
    c.log("+y", int(mid[0] - 1), box[4], z + 1)
    c.add("trigger at=%g,%g,%g size=%g,%g,3 id=over" % (*mid, z, box[3] - box[0] - 2, box[4] - box[1] - 1))
    c.add("done at=%g,%g,%g size=%g,%g,3 p1=1" % (*mid, z, box[3] - box[0] - 2, box[4] - box[1] - 1))
    c.add("logic at=1,1,1 in=over p0=1 p4=1 id=solved")
    c.add("logic at=1,1,1 in=over,solved p0=2 id=back")
    c.add("bench at=%g,%g,%g dir=+y size=1.8,.6,.9 p7=2" % (box[3] - 1.1 if side in "ns" else mid[0], box[1] + .5, z))
    far = {"n": ("e", box[3], mid[1] + 1), "s": ("e", box[3], mid[1]), "e": ("e", box[3], mid[1]), "w": ("w", box[0], mid[1])}[side]
    for px, py, pz, s in ((far[1], far[2], z, far[0]), back):
        c.add("pair at=%g,%g,%g dir=%s p0=7 in=back" % (px, py, pz + 1, Way.LOOK[s]))
    return box


def sides(c, box, **other):
    """Hollow out a room whose sides are those of the wheel: lawn, vegetable beds in
    the west, the kitchen in the east, the deck above, and two bulkheads."""
    known = dict(down="wheel_grass", w="wheel_vegetables", e="wheel_kitchen", up="wheel_planks", n="wheel_hull", s="wheel_hull")
    known.update(other)
    c.room(*box, **known)


def patch(c, box, side, a, b, end, top, material):
    """Cover part of a side of a room: metres of the region along its two axes."""
    kits.patch(c, box, side, a, b, end, top, material)


def plumbed(c, box, x0, y0, x1, y1, wire=0, on="", mark=True):
    """The space of a plumb that hangs from the ceiling of a room: whoever walks into
    it falls down like everybody there. Hazard stripes on the floor and on the
    ceiling show how far it reaches."""
    z0, z1 = box[2], box[5]
    if mark:
        for side in ("down", "up"):
            patch(c, box, side, x0, y0, x1, y1, "wheel_hazard")
    c.add("plumb_bob at=%g,%g,%g size=%g,%g,%g p0=%g%s" % ((x0 + x1) / 2, (y0 + y1) / 2, z0 - .5, x1 - x0, y1 - y0, z1 - z0 + 1,
                                                         wire or (z1 - z0) - 2.6, " in=" + on if on else ""))


def garden_gate(c, x, y, z, up):
    """Mark a three-metre door on a side floor. The two jambs flank
    the walk to the lip and leave the whole opening clear below.
    """
    yaw = 0 if up == "+x" else 90
    towards = 1 if up == "+x" else -1
    c.prop("porch", x, y, z, yaw, "up=" + up)
    c.prop("porch_light", x + 2.56*towards, y-.15, z, 270*towards, "up=-y")
    c.add(f"glow {x + 1.87*towards:g} {y-.63:g} {z:g} 3.88 2.44 .94")


@region("w1_watch_your_step", "WATCH YOUR STEP")
def watch_your_step():
    """A hall with a garden on its western wall, trees and all, and the way out in
    the middle of the lawn. There are two white places: a wall to walk into, and
    the bottom of a niche that can only be looked at from the west. Nobody has met
    anything like it before; so there is a porch, where two ends of the building's own
    do the same to whoever walks in: one stands in the wall, one lies in the floor
    like a door that fell over, and the way on is a hatch in the kitchen wall, too
    high for anybody on the lawn."""
    c = Place("WATCH YOUR STEP", 27, 16, 12, exposure=1.15, ambient=STARLIGHT, plumb="own")
    box = 11, 7, 2, 23, 13, 10
    wheel.neighbours(c, box)
    # Leave the walk from the hatch to the white wall open between two drains.
    for x in (15, 21):
        patch(c, box, "down", x, 7, x+1, 13, "wheel_grate")
    patch(c, box, "n", 14, 5, 22, 9, "sky")
    patch(c, box, "n", 11, 3, 13, 10, "wheel_beans")
    patch(c, box, "w", 10, 2, 13, 6, "wheel_vegetables")
    patch(c, box, "up", 11, 7, 13, 10, "sky")
    patch(c, box, "up", 16, 10, 19, 12, "sky")
    patch(c, box, "e", 10, 6, 13, 8, "wheel_kitchen")
    patch(c, box, "e", 10, 8, 13, 9, "wheel_lamp")
    # The niche: as wide as a cut, so what is cut there has its top in the east.
    c.room(23, 8, 2, 25, 9, 6, floor="wheel_plain", walls="wheel_padding", ceil="wheel_lamp")
    patch(c, box, "e", 7, 2, 10, 7, "wheel_padding")
    patch(c, box, "n", 16, 2, 21, 5, "wheel_plain")
    for x in (13, 19):
        c.lamps(x, 9, x + 2, 11, 10, "wheel_lamp")
    # Two cups from one set. Somebody has taken theirs all the way to the hive.
    # The landing across the grass at y = 8.5 stays clear at every height.
    c.prop("apple_tree", 11, 11.93, 3.21, 19, "up=+x")
    c.prop("beehive", 11, 11.39, 4.54, 269, "up=+x")
    c.prop("cup", 12.06, 11.39, 4.54, 242, "up=+x")
    c.prop("kitchen_counter", 23, 11.62, 7.27, 180, "up=-x")
    c.prop("stove", 23, 10.28, 7.27, 180, "up=-x")
    c.prop("kettle", 22.08, 12.13, 7.27, 189, "up=-x")
    c.prop("cup", 22.08, 11.68, 7.08, 201, "up=-x")
    c.prop("wall_fan", 14.96, 7, 2.92, 90)
    c.prop("clothes_line", 14.08, 12.14, 2, 270)
    c.prop("broom_bucket", 13.5, 11.41, 2, 316)
    c.prop("hammock", 17.14, 8.28, 10, 0, "up=-z")
    c.prop("radio", 19.15, 8.21, 10, 19, "up=-z")
    c.add("""
glow 13.38 10.43 4.19 4.1 5.12 3.5
glow 12.3 11.53 7.39 6.3 3.01 .83
glow 17.52 10.3 4.39 2.46 4.76 7.72
""")
    porch = 7, 2, 2, 14, 6, 7
    wheel.neighbours(c, porch)
    patch(c, porch, "e", 2, 2, 4, 7, "wheel_kitchen")
    patch(c, porch, "up", 8, 2, 12, 4, "sky")
    c.lamps(10, 4, 12, 5, 7, "wheel_lamp")
    # Beside the hatch a mat and a lamp, as at the door in the garden: one
    # lands next to them and has to stand and walk there.
    c.prop("door_mat", 14, 3.55, 5.5, 0, "up=-x")
    c.prop("porch_light", 14, 3.5, 3.55, 180, "up=-x")
    c.prop("stool", 14, 5.4, 2.6, 30, "up=-x")
    c.prop("cup", 13.51, 5.4, 2.6, 30, "up=-x")
    c.room(15, 2, 2, 20, 6, 7, floor="wheel_hull", walls="wheel_hull", ceil="wheel_grate")
    c.room(14, 4, 4, 15, 6, 7, floor="wheel_grate", walls="wheel_padding", ceil="wheel_padding")
    c.lamps(17, 3, 19, 4, 7, "wheel_lamp")
    rib(Way(c, 18.5, 7, 2, "s"), 0, 1)
    way_in(c, 7, 3.5, 2, "w")
    c.add("""
pair at=9.5,6,3 dir=+y p0=5
pair at=10.5,2.5,2 dir=-z up=-x p0=5
plumb_bob at=17.6,4,1.5 size=4.8,6,6 p0=0
trigger at=17.6,4,2 size=4,3.6,4 ev=9
glow 13 3.6 4.6 3.6 2.3 1.0
glow 10 3.6 4 2.2 2.4 2.0
""")
    way_out(c, 11, 11.5, 6, "w")
    # A porch in both directions. From the washhouse it is a lit door
    # in the wall. Land on the garden and walk across the three flags.
    garden_gate(c, 11, 9.94, 7.5, "+x")
    c.prop("garden_path", 11, 7.45, 7.53, 0, "up=+x")
    c.prop("door_mat", 11, 9.53, 7.5, 0, "up=+x")
    c.prop("porch_light", 11, 11.51, 9.48, 0, "up=+x")
    # Whoever drops onto the flags is still looking at the stars.
    # Put the porch light and the turn on the mullion beside them.
    patch(c, box, "up", 11, 9, 14, 10, "wheel_planks")
    c.prop("porch_light", 12.98, 9.46, 10, 0, "up=-z")
    c.add("decal +z 102 12.12 9.48 10 scale=.86")
    # The mint of the next kitchen and its bean window through the screen.
    c.side(7, 10, 7, 10, 13, 9, "n", "wheel_kitchen")
    c.side(7, 10, 7, 10, 13, 9, "s", "wheel_beans")
    c.add("glow 10.37 11.4 7.61 3.82 2.53 1.12")
    return c, """
wait 40
go 7.6 4.4
wait 20
shot entry
go 9.5 4.6
turn 90 -8
wait 30
shot building
go 9.5 6.4
push f 10
wait 20
until ground
expect up 1
expect near 14 2.6 4 2
wait 20
shot stands
go 14 5 5.5
until up 4
until ground
go 18.5 4.6
go 18.5 6.4
wait 20
shot door
cam room 18.51 7.62 3.6 119 16
go 18.5 7.8
turn 180 5
wait 40
shot garden
cam porch 16.2 8.17 4.14 149 25
cam wash 17.8 8.4 3.6 136 10
turn 340 -6
wait 20
shot niche
aim 24 8.5 2
wait 20
fire 1
aim 18.5 13 3
wait 10
fire 0
expect linked
go 18.5 12
wait 40
shot look
go 18.5 13.4
push f 24
until ground
expect up 0
expect near 11 8.5 8 1.4
shot landing
wait 20
turn 90 -20
wait 20
shot there
cam sill 13.29 11.2 7.63 180 0
turn 0 0
aim 23 8.5 3
shot back
cam hive 13.61 12.31 4.95 211 -11
cam reverse 12.62 11.55 7.27 344 -8
go 11 11.5 7.4
until up 4
go 7.4 11.5
expect done
"""


@region("w2_other_peoples_doors", "OTHER PEOPLE'S DOORS")
def other_peoples_doors():
    """A landing before a gallery whose floor and far end are pits, and a door in the
    corner that lies on its side, as does the mat before it: they are proper ones for
    the people in the kitchen on the eastern wall. One is thrown back to where one
    stood when one cut the floor, so that has to be done from the east. The mat is
    there because whoever falls north could steer through an open door."""
    c = Place("OTHER PEOPLE'S DOORS", 10, 30, 13, exposure=1.15, ambient=STARLIGHT, plumb="own")
    box = 2, 7, 4, 8, 19, 10
    wheel.neighbours(c, box, n="void")
    c.room(2, 11, 2, 8, 19, 4, floor="void", walls="wheel_hull", n="void",
           e="wheel_padding", w="wheel_grass")
    # From the kitchen this narrow strip of ash is a level walk to the mat.
    patch(c, box, "e", 11, 4, 19, 5, "wheel_planks")
    patch(c, box, "e", 12, 7, 16, 8, "wheel_kitchen")
    patch(c, box, "e", 11, 8, 17, 9, "wheel_lamp")
    patch(c, box, "w", 12, 6, 17, 8, "wheel_vegetables")
    patch(c, box, "w", 16, 4, 18, 6, "wheel_beans")
    for y in (10, 16):
        patch(c, box, "up", 3, y, 7, y+2, "sky")
    # Each household has set out its share of the harvest on its own side.
    c.prop("kitchen_counter", 8, 14.54, 7.37, 180, "up=-x")
    c.prop("tomato_crate", 7.08, 14.97, 7.37, 178, "up=-x")
    c.prop("stool", 8, 14.91, 6.49, 190, "up=-x")
    c.prop("tomato_plant", 2, 13.19, 7.09, 6, "up=+x")
    c.prop("tomato_plant", 2, 15.76, 6.81, 56, "up=+x")
    c.prop("stool", 2, 15.1, 7.45, 207, "up=+x")
    c.keep("keep_seed", 2.49, 15.1, 7.45, 234, "up=+x")
    c.prop("watering_can", 2, 16.74, 6.91, 223, "up=+x")
    c.prop("clothes_line", 3.11, 10.94, 4, 90, "scale=-1")
    c.prop("wall_fan", 3.49, 7, 7.19, 90, "scale=1")
    c.prop("hammock", 5.32, 13.06, 10, 0, "up=-z")
    c.add("""
glow 6.3 17.68 4.12 3.92 1.92 .74
glow 3.33 14.65 7 3.16 3.97 1.73
glow 4.44 9.87 6.67 1.6 3.1 5.72
""")
    c.side(2, 7, 4, 8, 11, 10, "down", "wheel_plain")
    c.paint(2, 10, 2, 8, 11, 4, "+y", "wheel_padding")
    # Up to the deck, for whoever has fallen up there.
    patch(c, box, "s", 5, 4, 8, 10, "wheel_plain")
    # No frame around the door: somebody could land on it, and never get away.
    c.lamps(4, 8, 6, 10, 10, "wheel_lamp")
    c.lamps(4, 14, 6, 16, 10, "wheel_lamp")
    way_in(c, 3.5, 7, 4, "s")
    way_out(c, 6.5, 19, 4, "n", slot=(-.5, 1.5, 0, 1), up="-x", puzzle="mat")
    # This lamp belongs to the kitchen floor. Keep the whole pit
    # around the door, including the spot underneath the lamp.
    c.prop("porch_light", 5.46, 19, 4.5, 90, "up=-y")
    c.add("""
plate at=8,18.3,4.5 up=-x id=mat ev=10
glow 6.6 18 5.2 2.0 1.3 .6
""")
    return c, """
wait 40
go 3.5 6
wait 30
shot door
cam landing 4.64 8.32 5.6 80 2
go 4 9
aim 7 19 4.6
wait 30
turn 215 -5
wait 20
shot white
# one is thrown back to where one stood: so stand in the east
go 7.4 9.6
aim 4 9.7 4
wait 20
fire 1
go 5.8 8.2
aim 6.5 7 5
wait 10
fire 0
expect linked
wait 20
shot look
go 6.5 6.4
push f 16
until ground
expect up 1
wait 10
turn 90 0
wait 40
shot proper
go 8 15.5 4.5
wait 10
shot mat
cam seed 3.61 14.32 6.5 143 32
cam reverse 6.35 18.62 4.54 258 11
go 8 18.2 4.5
wait 20
expect sig mat
go 8 20 4.5
go 8 21 4.5
until up 4
go 6.5 22.8
expect done
"""


@region("w3_upstairs_neighbours", "UPSTAIRS NEIGHBOURS")
def upstairs_neighbours():
    """The people above have a plate and a trapdoor in their floor, nine metres over
    a floor of white stone. What falls into one end there falls out of the other,
    and goes on falling: up. Their plate is as large as four, for what falls nine
    metres does not fall on a sixpence."""
    c = Place("UPSTAIRS NEIGHBOURS", 12, 27, 17, exposure=1.15, ambient=STARLIGHT, plumb="own")
    box = 2, 7, 2, 10, 15, 11
    wheel.neighbours(c, box)
    patch(c, box, "w", 7, 8, 15, 10, "wheel_beans")
    patch(c, box, "w", 10, 2, 14, 5, "wheel_vegetables")
    patch(c, box, "e", 10, 5, 14, 7, "wheel_kitchen")
    patch(c, box, "e", 11, 7, 13, 8, "wheel_lamp")
    patch(c, box, "up", 4, 7, 7, 9, "sky")
    patch(c, box, "s", 5, 7, 7, 9, "wheel_drawing")
    c.log("-y", 8, 7, 3)
    patch(c, box, "down", 3, 9, 9, 14, "wheel_plain")
    wheel.window(c, "n", 4, 15, 4, 4, 3)
    # The trapdoor, and behind it a room for people who stand on its ceiling.
    c.room(6, 13, 11, 8, 15, 12, floor="wheel_padding", walls="wheel_padding", ceil="wheel_padding")
    c.room(5, 13, 12, 8, 16, 15, floor="wheel_padding", walls="wheel_hull", ceil="wheel_planks")
    patch(c, box, "up", 5, 12, 9, 15, "wheel_padding")
    c.lamps(5, 9, 7, 11, 11, "wheel_lamp")
    # The upstairs radio is still playing to an empty chair. The slippers
    # have not moved an inch from the edge of the rug.
    patch(c, box, "up", 8, 10, 10, 13, "wheel_planks")
    c.prop("armchair", 9.16, 11.74, 11, 270, "up=-z")
    c.prop("slippers", 8.21, 11.74, 11, 273, "up=-z")
    c.prop("stool", 9.16, 10.57, 11, 245, "up=-z")
    c.prop("radio", 9.16, 10.57, 10.51, 237, "up=-z")
    c.prop("wall_fan", 8.5, 15, 9.07, 270)
    c.prop("apple_tree", 2, 13.64, 4.46, 79, "up=+x")
    c.prop("beehive", 2, 11.27, 3.98, 23, "up=+x")
    c.prop("kitchen_counter", 10, 12.68, 5.45, 180, "up=-x")
    c.prop("stove", 10, 11.34, 5.45, 180, "up=-x")
    c.prop("clothes_line", 9.52, 12.37, 2)
    c.add("""
glow 6.67 8.55 3.95 1.89 3.13 4.25
glow 8.2 10.47 9.6 3.28 2.32 1.21
glow 6.34 14.49 13.35 3.5 1.85 .54
""")
    plumbed(c, box, 8, 7, 10, 9)
    way_in(c, 3.5, 7, 2, "s")
    way_out(c, 6.5, 16, 12, "n", curtain=False)
    c.prop("porch_light", 5.48, 13.96, 11, 270, "up=-z")
    # Looking past the chair from upstairs, the opening is underfoot.
    c.prop("porch_light", 10, 13.47, 9.64, 90, "up=-x")
    c.add("decal +x 100 10 14.49 9.64 scale=.83")
    c.add("""
box at=4.5,12.5,2
flush at=7,14,12.1 size=2,2,.2
plate at=3,9.5,11 up=-z id=pa
plate at=4,9.5,11 up=-z id=pb
plate at=3,10.5,11 up=-z id=pc
plate at=4,10.5,11 up=-z id=pd
logic at=1,1,1 p0=2 in=pa,pb,pc,pd id=weight ev=10
logic at=1,1,1 p0=2 in=weight,solved id=open
door at=7,14,11.35 size=2,2,.3 in=open
trace weight +z 3.5,11.2,11 3.5,13.5,11 5,13.5,11
glow 7 14 10 1.6 1.0 .45
""")
    return c, """
wait 40
go 3.5 8
turn 70 30
wait 40
shot door
cam slate 6.48 8.87 3.6 270 -3
cam music 6.08 9.43 9.4 34 12
aim 3.5 10.5 11
wait 20
# an end under the plate, another one beside the box, and in with it
go 4.6 10.6
aim 3.5 10.5 2
wait 10
fire 1
go 5.4 11.4
aim 7 12.6 2
wait 10
fire 0
expect linked
aim 4.5 12.5 2.4
use
expect holding
go 6 11.6
aim 7 12.6 2.6
wait 20
shot drop
use
wait 20
turn 150 40
until sig weight
wait 20
shot pressed
expect box 0 3.6 10.4 10.6 .9
# and now oneself
aim 7 12.6 2
go 7 12.6
until ground
expect up 5
wait 30
turn 70 -20
wait 30
shot upstairs
turn 270 -5
shot weight
go 7 14
wait 40
turn 90 0
wait 10
go 6.5 17.9
push f 14
until up 4
go 6.5 19.8
expect done
cam reverse 6.81 14.67 10.11 261 -32
cam below 9 8 3.6 120 40
"""


@region("w4_mind_your_head", "MIND YOUR HEAD")
def mind_your_head():
    """A niche with a low white ceiling in the side of a black hall. Everything over
    there is a pit but for one wall, and that is somebody's kitchen. Whoever jumps
    into an end over their head stands on whatever the other one is in."""
    c = Place("MIND YOUR HEAD", 33, 14, 14, exposure=1.15, ambient=STARLIGHT, plumb="own")
    box = 10, 2, 2, 21, 12, 12
    wheel.sky(c)
    c.room(*box, floor="void", walls="void", ceil="void", e="wheel_padding")
    niche = 7, 5, 5, 10, 8, 7
    c.room(*niche, floor="wheel_hull", walls="wheel_hull", ceil="wheel_plain", e="void")
    patch(c, niche, "n", 7, 5, 10, 7, "wheel_beans")
    c.prop("tomato_plant", 7.49, 8, 6.44, 120, "up=-y")
    c.prop("broom_bucket", 7.46, 5.45, 5, 9)
    c.prop("wall_fan", 9.24, 5, 5.55, 90)
    patch(c, box, "e", 7, 3, 11, 5, "wheel_kitchen")
    patch(c, box, "e", 4, 5, 7, 9, "wheel_plain")
    patch(c, box, "e", 7, 6, 11, 11, "wheel_planks")
    # Only the kitchen reaches across this pit. One guest has brought a
    # chair and set it on the underside of the ledge over the tea table.
    patch(c, box, "e", 6, 11, 12, 12, "wheel_grate")
    patch(c, box, "e", 8, 10, 11, 12, "sky")
    c.prop("long_shelf", 21, 7.5, 12, 270, "up=-z")
    c.prop("wooden_chair", 20.67, 7.54, 11.5, 93, "up=-z")
    c.prop("tea_table", 21, 7.54, 10.48, 90, "up=-x")
    c.prop("wooden_chair", 21, 7.54, 9.68, 356, "up=-x")
    c.prop("stove", 21, 8.47, 4.34, 0, "up=-x")
    c.prop("kitchen_counter", 21, 9.82, 4.34, 0, "up=-x")
    c.prop("tomato_crate", 21, 11.27, 4.34, 6, "up=-x")
    for z in (3, 10):
        patch(c, box, "e", 3, z, 5, z + 1, "wheel_lamp")
    way_in(c, 7, 6.5, 5, "w")
    way_out(c, 21, 9.5, 7, "e")
    garden_gate(c, 21, 7.98, 8.5, "-x")
    c.prop("door_mat", 21, 7.5, 8.52, 270, "up=-x")
    c.prop("porch_light", 21, 9.52, 6.46, 270, "up=-x")
    # From the tile one faces straight out over the pit. Stand the
    # pointer on the edge of the kitchen, leaving the pit untouched.
    c.prop("porch_post", 21, 6.57, 2.4, 0, "up=-x")
    c.prop("porch_light", 19.04, 6.57, 2.48, 90)
    c.add("""
trigger at=19.5,7,2 size=3,10,10 ev=10
glow 19.65 7.39 10.51 2.8 1.9 .67
glow 19.21 9.36 4.63 2.6 2.53 1.79
glow 17.5 5.5 7 5 5.2 4.6
glow 18.5 9.5 8.5 2.6 1.7 .8
glow 8.5 6.5 6.2 1.2 1.2 1.1
""")
    return c, """
wait 40
go 7.8 6.5
wait 20
shot door
go 9.4 6.5
shot edge
turn 0 50
wait 20
shot low
aim 8.6 6.5 7
fire 0
aim 21 5.5 7
wait 10
fire 1
expect linked
go 7.4 6.5
turn 0 40
wait 30
shot look
turn 0 0
push f 7
push fj 14
push f 2
wait 4
until ground
expect up 1
wait 30
shot there
aim 10 6.5 6
wait 20
shot back
go 21 9.4 8.6
steer 24.8 9.5 7
go 24.8 9.5
expect done
cam hall 11 3 4 40 10
cam table 19.51 5.7 10.37 56 11
cam kitchen 13.4 7 7 0 0
"""


@region("w5_climbing_bean", "CLIMBING BEAN")
def climbing_bean():
    """What the room is about stands side by side in the wall across from the door:
    behind bars the foot of a shaft, with a white tile in its floor and an opening
    far above it; and next to that another tile, which a band of light runs into.
    Turned, the band goes up there like a wall nobody can climb: except those who
    walk through on it and are turned as well. The southern side of the shaft is a
    pit above the bars, or they could walk on that; who drops from the band onto the
    bars can jump back up. The band lies at the side, for it carries off whoever
    stops on it to look around."""
    c = Place("CLIMBING BEAN", 20, 23, 22, exposure=1.15, ambient=STARLIGHT, plumb="own")
    hall = 3, 7, 4, 9, 13, 10
    wheel.neighbours(c, hall)
    patch(c, hall, "w", 7, 4, 11, 10, "wheel_beans")
    patch(c, hall, "e", 10, 5, 12, 10, "wheel_kitchen")
    patch(c, hall, "down", 7, 7, 8, 13, "wheel_grate")
    c.prop("kitchen_counter", 9, 10.79, 6.72, 0, "up=-x")
    c.prop("tomato_crate", 8.08, 11.16, 6.72, 3, "up=-x")
    c.prop("tomato_plant", 3, 9.6, 8.6, 19, "up=+x")
    c.prop("hose_reel", 8.5, 7.5, 4, 90)
    c.prop("watering_can", 3.6, 11.9, 4, 330)
    patch(c, hall, "n", 6, 4, 9, 7, "wheel_padding")
    patch(c, hall, "n", 7, 4, 8, 6, "wheel_plain")
    c.lamps(7, 9, 8, 11, 10, "wheel_lamp")
    # The shaft. South is the floor of whoever comes out of the tile.
    shaft = 3, 14, 4, 6, 19, 16
    wheel.neighbours(c, shaft, n="sky", s="void", w="wheel_beans")
    # A succession of stakes in the window goes all the way up to the
    # hatch. The last plant lives one floor further round the wheel.
    for z in (5.28, 9.45, 13.62):
        c.prop("tomato_plant", 3, 18.39, z, 34, "up=+x")
        patch(c, shaft, "e", 17, int(z), 19, int(z) + 2, "wheel_kitchen")
    c.prop("tomato_plant", 4.46, 18.39, 16, 7, "up=-z")
    patch(c, shaft, "up", 3, 17, 6, 18, "wheel_lamp")
    patch(c, shaft, "down", 4, 15, 5, 17, "wheel_plain")
    for z in (8, 12):
        patch(c, shaft, "w", 16, z, 17, z + 2, "wheel_lamp")
        patch(c, shaft, "e", 16, z, 17, z + 2, "wheel_lamp")
    c.pane(3, 13, 4, 6, 14, 10, frame="wheel_padding", what="|")
    # The opening above, and a room whose southern wall is level with its edge.
    c.room(4, 15, 16, 5, 17, 17, floor="wheel_padding", walls="wheel_padding", ceil="wheel_padding")
    c.room(3, 15, 17, 6, 18, 20, floor="wheel_hull", walls="wheel_hull", ceil="wheel_hull", s="wheel_planks")
    c.prop("hose_reel", 3.39, 15, 18.44, 90, "up=+y")
    c.prop("last_can", 3.66, 15, 17.26, 273, "up=+y")
    c.prop("porch_light", 5.49, 15.52, 16, 270, "up=-z")
    way_in(c, 4.5, 7, 4, "s")
    side_way(c, way_out(c, 6, 16.5, 17, "e", lock=6), left=False)
    # Behind the curtain both ends are gone, and from the foot of the shaft one tile
    # is all one sees: the opening shuts behind whoever has got so far.
    c.add("""
bus at=7.5,7,4.1 dir=+y
trigger at=4.5,16,11 size=3,3,2 ev=10
trigger at=7.9,16.5,17 size=1.2,3,3 p0=1 id=through
door at=4.5,16,16.35 size=1,2,.3 in=!through
glow 4.5 16.5 18.5 3.61 2.19 .78
glow 4.41 17.5 14.8 2.67 1.83 .71
glow 4.5 15.8 5.6 5.2 5.4 5.0
glow 7.5 11.6 5.6 1.2 1.6 1.6
""")
    return c, """
wait 40
go 4.5 7.6
turn 78 0
wait 30
shot door
go 5.6 11.2
aim 4.5 16 16
wait 30
shot opening
aim 4.5 16 4
wait 20
shot tile
fire 1
go 6.4 10.6
aim 7.5 13 5
wait 10
fire 0
expect linked
go 5.4 11.6
aim 4.5 15.5 8
wait 30
shot ribbon
go 6 9.6
go 7.5 10.2
turn 90 0
shot look
go 7.5 13.4
expect up 2
wait 20
shot road
turn 90 30
wait 20
shot stars
turn 90 0
until near 4.5 15 18 .7
wait 10
go 7.8 15 18.5
push f 14
until up 4
go 12.3 16.5
expect done
"""


@region("w6_laundry_day", "LAUNDRY DAY")
def laundry_day():
    """A long low passage opens high in the wall of a hall with a great plumb, a pit
    below and a ledge far across; all of that is what one sees from the door. There
    is nothing to fall from for a leap like that: except the passage itself, for
    somebody whose down lies along it. White is only a strip of its floor and a piece
    of the wall across from it. The strip takes ends only lengthwise, so one is
    thrown either towards the hall or back against the wall next to the door one came
    by; and it lies so far back that whoever is thrown the right way always arrives.
    Who drops into it instead lands opposite, from where one walks home."""
    c = Place("LAUNDRY DAY", 49, 16, 17, exposure=1.15, ambient=STARLIGHT, plumb="own")
    way = 7, 6, 9, 21, 11, 12
    wheel.neighbours(c, way, down="wheel_hull")
    # The two extractors at the mouth blow into the drying room. Each
    # family has rigged a line across its own piece of the sky.
    patch(c, way, "up", 18, 7, 20, 10, "sky")
    for side in ("n", "s"):
        patch(c, way, side, 20, 9, 21, 12, "wheel_hazard")
        patch(c, way, side, 15, 10, 19, 12, "sky")
    patch(c, way, "down", 7, 9, 21, 10, "wheel_grate")
    patch(c, way, "down", 11, 10, 15, 11, "wheel_plain")
    patch(c, way, "n", 9, 9, 11, 11, "wheel_plain")
    hall = 21, 4, 3, 38, 13, 15
    wheel.neighbours(c, hall, down="void")
    patch(c, hall, "w", 4, 3, 6, 15, "wheel_beans")
    patch(c, hall, "w", 11, 3, 13, 15, "wheel_beans")
    patch(c, hall, "e", 7, 8, 10, 10, "wheel_lamp")
    patch(c, hall, "e", 4, 5, 6, 15, "wheel_kitchen")
    patch(c, hall, "e", 11, 5, 13, 15, "wheel_kitchen")
    patch(c, hall, "up", 26, 5, 33, 12, "sky")
    for side in ("n", "s"):
        patch(c, hall, side, 23, 5, 32, 13, "sky")
        patch(c, hall, side, 21, 3, 22, 15, "wheel_hazard")
    c.fill(21, 6, 9, 22, 11, 12, ".")
    c.fill(32, 4, 3, 38, 13, 5, "wheel_hull")
    c.side(32, 4, 5, 38, 13, 15, "down", "wheel_hull")
    patch(c, (32, 4, 5, 38, 13, 15), "down", 32, 4, 33, 13, "wheel_hazard")
    c.prop("clothes_line", 25.47, 8.5, 15, 90, "up=-z")
    c.prop("clothes_line", 38, 8.5, 10.64, 0, "up=-x")
    c.prop("clothes_line", 33.91, 5.99, 5, 345)
    c.prop("broom_bucket", 34.71, 5.02, 5, 38)
    c.prop("wall_fan", 21, 7.19, 8)
    c.prop("wall_fan", 21, 9.81, 8)
    c.prop("wall_fan", 21, 7.19, 12.13)
    c.prop("wall_fan", 21, 9.81, 12.13)
    c.prop("coat_hook", 36.91, 13, 5.62, 270)
    c.log("+y", 33, 13, 6)
    c.paint(32, 4, 3, 33, 13, 5, "-x", "wheel_padding")
    for x in (9, 16):
        c.lamps(x, 8, x + 2, 9, 12, "wheel_lamp")
    for y in (6, 10):
        c.lamps(24, y, 26, y + 1, 15, "wheel_lamp")
        c.lamps(33, y, 35, y + 1, 15, "wheel_lamp")
    way_in(c, 7, 7.5, 9, "w")
    way_out(c, 38, 8.5, 5, "e")
    c.add("""
plumb_bob at=29.6,8.5,1 size=17.2,11,16 p0=4.5
trigger at=27,8.5,4 size=2,9,11 ev=10
glow 35 8.5 8 4.03 2.57 .86
glow 35.75 8.56 11.5 2.34 2.12 1.49
glow 35.51 11.9 6.69 1.72 2.27 3.36
glow 22.55 8.51 10.5 2.48 2.64 3.52
glow 18.14 8.55 10.25 1.98 2.25 3.17
glow 11 9.7 10.4 2.6 2.6 2.4
""")
    return c, """
wait 40
go 6.4 7.5
wait 20
shot door
go 13 8
go 19.6 8.5
wait 20
shot hall
# whoever is thrown east falls all the length of it: so cut from the east, looking back
turn 170 -6
wait 30
shot floor
go 17.6 9.5
aim 14 10.5 9
wait 10
fire 1
go 12 8.4
aim 10 11 10
wait 10
fire 0
expect linked
go 10 9.4
turn 90 -40
wait 30
shot look
turn 90 0
go 10 11.4
push f 12
expect up 1
turn 0 -75
film well 60 12
until up 4
turn 0 -10
until ground
expect near 35.5 8.5 5 3
wait 20
turn 180 10
wait 20
shot back
cam wash 25.6 9.52 10.21 350 -7
cam fans 28.45 7.75 10.1 169 5
cam slate 34.67 10.79 6.6 90 -4
cam dry 35.31 9.37 6.5 239 -4
go 41.8 8.5
expect done
"""


@region("w7_stepping_stone", "STEPPING STONE")
def stepping_stone():
    """A tile that floats in a hall of pits, exactly opposite the only piece of wall
    that is none. From the ledge one can only look east at it, and would be thrown
    west; from the ceiling one can stand on its other side. The way out is more than a
    jump below the ceiling. The piece of wall is as large as it can be without being
    in reach of somebody thrown east from the ledge."""
    c = Place("STEPPING STONE", 30, 15, 15, exposure=1.15, ambient=STARLIGHT, plumb="own")
    box = 7, 2, 2, 19, 13, 13
    wheel.sky(c)
    c.room(*box, floor="void", walls="void", ceil="wheel_grate")
    patch(c, box, "up", 8, 7, 13, 10, "sky")
    patch(c, box, "up", 10, 2, 17, 4, "wheel_hull")
    patch(c, box, "up", 10, 4, 17, 5, "wheel_hazard")
    # The night watch has slung a hammock between the winches. Somebody
    # has brought a kettle over from the kitchen for the long shift.
    c.prop("winch", 10.63, 2.85, 13, 74, "up=-z")
    c.prop("winch", 15.41, 2.85, 13, 259, "up=-z")
    c.prop("hammock", 13.01, 2.85, 13, 0, "up=-z")
    c.prop("stool", 16.29, 2.87, 13, 23, "up=-z")
    c.prop("kettle", 16.29, 2.87, 12.51, 7, "up=-z")
    c.prop("cable_drum", 15.41, 3.61, 13, 257, "up=-z")
    c.fill(7, 2, 2, 11, 5, 6, "wheel_padding")
    c.side(7, 2, 6, 11, 5, 13, "down", "wheel_plain")
    c.fill(12, 10, 2, 14, 11, 6, "void")
    c.paint(12, 10, 5, 14, 11, 6, "+z", "wheel_plain")
    # Somebody's kitchen, with the way out in its floor.
    patch(c, box, "e", 8, 4, 13, 13, "wheel_padding")
    patch(c, box, "e", 8, 4, 13, 6, "wheel_kitchen")
    c.prop("kitchen_counter", 19, 10.72, 4.87, 0, "up=-x")
    c.prop("stove", 19, 12.1, 4.87, 0, "up=-x")
    patch(c, box, "e", 8, 6, 13, 11, "wheel_planks")
    patch(c, box, "n", 16, 11, 17, 13, "wheel_plain")
    for x, y in ((9, 6), (15, 6), (10, 11)):
        c.lamps(x, y, x + 2, y + 1, 13, "wheel_lamp")
    way_in(c, 7, 3.5, 6, "w")
    way_out(c, 19, 11.5, 7, "e")
    # The traveller can still be flying when the kitchen comes up
    # underneath them, so leave the entire span above the lip free.
    c.prop("door_mat", 19, 9.5, 8.51, 90, "up=-x")
    c.prop("porch_light", 19, 11.48, 10.5, 270, "up=-x")
    c.add("""
trigger at=17.8,11,4 size=2.2,4,9 ev=11
trigger at=12.5,7.5,11.4 size=11,11,3 ev=10
glow 13 10.5 7.2 1.8 1.9 1.7
glow 17.4 11 7 3.18 2.12 .81
glow 13.2 3.69 11.5 2.1 2 1.68
glow 16.25 10.98 11.24 2.12 2.43 2.91
""")
    return c, """
wait 40
go 7.8 3.5
turn 30 0
wait 30
shot door
go 10 4
aim 13 10.5 6
wait 20
shot tile
# up to the deck first
aim 8 4 6
fire 0
aim 10 3 6
fire 1
expect linked
go 9 3.6
go 8 4
until up 5
until ground
wait 20
go 16 8 13
aim 13 10.5 6
wait 30
shot stone
fire 1
aim 16.5 13 12
wait 10
fire 0
expect linked
go 16.5 11.6 13
wait 20
shot look
go 16.5 13.4 13
expect up 1
push f 16
turn 0 -60
film over 30 10
wait 20
until ground
expect near 19 10.5 9 2.5
wait 20
turn 0 -10
shot kitchen
go 19 11.5 8.6
until up 4
go 22.8 11.5
expect done
cam all 8 12 11 320 -20
cam rest 13 6.78 11.45 270 12
cam edge 17.1 7.3 11.6 108 3
"""


@region("w8_picture_hook", "PICTURE HOOK")
def picture_hook():
    """The red light runs along the kitchen wall, twice as high as a hand reaches, and
    its eye is right above it in the deck. A prism sends the light where its bearer
    looked, and nobody on the lawn looks straight up while carrying one: but to the
    people of the kitchen the deck is a wall ahead of them. The white in the west is
    low, or a prism could be thrown across to the light. Whoever has fallen up can
    come down by the plumb. Nobody in the wheel has met a prism before: somebody
    boils a kettle with this one, in a nook where light falls from the ceiling, and
    there one sees what it does, and what it does the other way round."""
    c = Place("PICTURE HOOK", 13, 26, 13, exposure=1.15, ambient=STARLIGHT, plumb="own")
    box = 2, 7, 2, 10, 15, 10
    wheel.neighbours(c, box)
    patch(c, box, "e", 7, 5, 15, 7, "wheel_hull")
    patch(c, box, "e", 7, 7, 10, 9, "wheel_kitchen")
    patch(c, box, "e", 12, 7, 15, 9, "wheel_kitchen")
    patch(c, box, "up", 9, 10, 10, 15, "wheel_hull")
    patch(c, box, "n", 4, 5, 8, 8, "sky")
    patch(c, box, "w", 7, 5, 15, 8, "wheel_beans")
    patch(c, box, "s", 7, 3, 8, 9, "wheel_padding")
    patch(c, box, "s", 5, 3, 7, 5, "wheel_drawing")
    patch(c, box, "s", 5, 7, 7, 9, "wheel_care")
    # The nook: its light ends on its own floor or walls, whichever way the prism
    # is put back, or goes out by the door; no wall of it takes an end.
    c.room(3, 15, 2, 6, 17, 4, floor="wheel_grate", walls="wheel_padding", ceil="wheel_padding")
    c.prop("stool", 5.55, 15.8, 2, 20)
    c.prop("kettle", 5.55, 15.8, 2.49, 200)
    # Two desks, one line. The mouths of the cans are four metres apart
    # so that the two lengths of string just meet overhead.
    c.prop("desk", 6.21, 7.48, 2, 90)
    c.prop("papers", 6.53, 7.43, 2.77, 75)
    c.prop("stool", 6.16, 8.35, 2, 67)
    c.prop("tin_phone", 7.52, 7, 3.52, 90)
    c.prop("desk", 6.21, 7.48, 10, 0, "up=-z")
    c.prop("papers", 5.92, 7.5, 9.23, 4, "up=-z")
    c.prop("stool", 6.22, 8.38, 10, 22, "up=-z")
    c.prop("tin_phone", 7.52, 7, 8.48, 0, "up=-z")
    c.prop("kitchen_counter", 10, 8.42, 8.41, 180, "up=-x")
    c.prop("stove", 10, 13.55, 8.41, 180, "up=-x")
    c.prop("apple_tree", 2, 8.32, 7.15, 13, "up=+x")
    c.prop("wall_fan", 8.64, 7, 2.54, 90)
    patch(c, box, "down", 4, 9, 9, 13, "wheel_plain")
    patch(c, box, "w", 9, 2, 13, 4, "wheel_plain")
    c.lamps(4, 10, 6, 12, 10, "wheel_lamp")
    plumbed(c, box, 2, 13, 4, 15)
    way_in(c, 3.5, 7, 2, "s")
    way_out(c, 8.5, 15, 2, "n", slot=(-.5, 1.5, 0, 1), up="-x", puzzle="lit")
    c.add("""
glow 6.63 8.27 4 2.67 2.26 1.39
glow 6.63 8.27 8 2.39 2.18 1.46
glow 8.54 10.83 8.91 1.63 2.17 3.28
glow 8.48 14.11 3.39 3.26 1.97 .62
box at=4.2,15.8,2 p0=1 p1=0
emitter at=4.2,15.8,4 dir=-z
glow 4.9 15.6 3.4 3.0 1.6 1.0
emitter at=9.5,7,6 dir=+y
receiver at=9.5,11,10 dir=-z id=lit ev=10
trace lit +z 9.5,11.5,10 9.5,15,10
trace lit +y 9.5,15,10 9.5,15,3
""")
    return c, """
wait 40
go 3.5 7.8
turn 50 5
wait 30
shot door
cam line 6.44 14.85 6 272 0
cam desk 6.42 10.34 3.57 275 1
cam plumb 6.8 12.12 5.6 154 -36
cam reverse 9.02 13.38 4.57 216 10
go 5 9.4
aim 9.5 11 10
wait 20
shot eye
# thrown east, with the prism in one's hands
go 8.4 11.6
aim 6 11 2
wait 10
fire 1
go 6.6 12.6
aim 2 11.8 3
wait 10
fire 0
expect linked
go 4.4 13.7
aim 4.2 15.8 2.6
wait 20
shot kettle
use
expect holding
wait 20
shot taken
go 3.2 11.8
turn 180 0
wait 20
shot look
go 1.6 11.8
expect up 1
until ground
expect holding
wait 20
go 10 11 4.4
turn 0 -10
wait 30
shot kitchen
use
wait 30
expect sig lit
shot bent
go 10 13 3.6
go 10 14.4 2.5
turn 90 0
wait 10
shot proper
go 10 16 2.5
go 10 17 2.5
until up 4
go 8.5 18.8
expect done
"""


@region("w9_hold_your_breath", "HOLD YOUR BREATH")
def hold_your_breath():
    """A plumb that a button draws in for eight seconds, and a ledge under a low roof,
    beyond a pit. While the plumb is in one can fall across to the wall above the
    ledge; and then it is the plumb coming back that sets one down there. The deck
    does not help, the roof hangs down before it. The white floor is small and right
    below the white wall, or one could gather speed for an ordinary leap; and it is
    a strip, so that whoever walks across it into the end is not thrown downwards."""
    c = Place("HOLD YOUR BREATH", 21, 27, 18, exposure=1.26, ambient=STARLIGHT, plumb="own")
    west, east = (2, 7, 4, 8, 13, 15), (8, 7, 4, 18, 13, 13)
    wheel.neighbours(c, west)
    wheel.neighbours(c, east)
    c.fill(8, 7, 2, 18, 13, 4, ".")
    c.room(8, 7, 2, 18, 13, 4, floor="void", walls="wheel_hull", e="wheel_kitchen", w="wheel_padding")
    c.paint(8, 7, 13, 9, 13, 15, "-x", "wheel_padding")
    # Eight seconds of silence. The big wheel seen from the button stops with
    # the plumb, and so do the ventilators beside it: what the button does
    # happens overhead, and nobody looks there.
    patch(c, east, "n", 9, 5, 15, 11, "sky")
    patch(c, east, "n", 11, 5, 13, 11, "wheel_grate")
    patch(c, west, "w", 7, 5, 13, 8, "wheel_beans")
    patch(c, west, "w", 7, 12, 13, 15, "wheel_vegetables")
    patch(c, west, "down", 7, 7, 8, 13, "wheel_grate")
    patch(c, east, "up", 16, 7, 18, 13, "wheel_planks")
    patch(c, west, "n", 2, 4, 5, 9, "wheel_grate")
    for x, z, number in ((2.5, 5, "01"), (3.5, 6, "02"), (2.5, 7, "04")):
        c.prop("wall_fan", x, 13, z, 270, "in=!held p6=1")
        c.prop("still_fan", x, 13, z, 270, "in=held p6=1")
        c.write("+y", x+.75, 13, z+.36, number, 1, "CE8")
    kits.yarn(c, "spin", [(2.5, 13, 4.5), (5.5, 13, 4.5), (5.5, 13, 7.5),
                          (4.5, 13, 7.5), (4.5, 13, 8.5), (2.5, 13, 8.5)], look="+y", end=True)
    c.prop("flywheel", 12, 12.58, 5.5, 270, "in=held")
    c.prop("winch", 6.43, 10, 15, 180, "up=-z")
    c.prop("apple_tree", 2, 8.17, 13.61, 276, "up=+x")
    c.prop("broom_bucket", 4.24, 7.56, 4, 47)
    patch(c, west, "down", 3, 8, 4, 12, "wheel_plain")
    patch(c, west, "w", 9, 10, 11, 12, "wheel_plain")
    # The ledge.
    c.fill(16, 7, 8, 18, 13, 9, "wheel_padding")
    c.side(16, 7, 9, 18, 13, 13, "down", "wheel_hull")
    # The far wall becomes the kitchen floor until the weight comes
    # back. Leave the middle of that landing clear.
    c.prop("stove", 18, 7.87, 10.54, 180, "up=-x")
    c.prop("kettle", 17.05, 7.9, 10.54, 187, "up=-x")
    c.prop("cup", 18, 8.91, 10.52, 23, "up=-x")
    c.add("glow 5.29 10 13.46 5.61 6.9 8.82")
    c.lamps(11, 9, 12, 11, 13, "wheel_lamp")
    c.lamps(16, 9, 17, 11, 13, "wheel_lamp")
    way_in(c, 6.5, 7, 4, "s")
    side_way(c, way_out(c, 16.5, 13, 9, "n", slot=(-.5, .5, 0, 2), lock=6))
    c.add("""
pedestal at=6.8,11.6,4 p0=480 id=held
plumb_bob at=5.6,10,1 size=25,6.2,14 in=!held p0=4.5
trace held +y 6.8,13,4.2 6.8,13,15
trace held +z 6.8,13,15 6.8,10,15 6,10,15
trigger at=17,10,9 size=2,6,3 ev=10
glow 15.6 11.8 10.4 3.42 2.01 .81
glow 12 11.45 8 5.7 3.3 1.1
glow 4.08 11.33 6.4 2.66 5.2 7.91
glow 2.78 12.28 6.38 2.43 3.37 4.42
glow 3.54 9.81 10 3.6 5.46 3.78
glow 15.88 8.43 10.17 3.95 2.6 1.16
""")
    return c, """
wait 40
go 6.5 7.8
turn 60 5
wait 30
shot door
turn 20 10
wait 20
shot ledge
cam breath 6.78 8.29 5.56 36 17
cam fans 4.5 9.4 5.56 105 12
go 6.6 9
turn 150 25
wait 20
shot plumb
go 5.4 10
aim 2 10 11
fire 0
aim 3.5 10 4
fire 1
expect linked
go 6.7 10.4
aim 6.8 11.6 5
wait 10
use
expect sig held
wait 50
turn 150 20
shot drawn
cam still 6.78 8.29 5.56 36 17
go 3.6 10
until up 1
turn 0 -30
until ground
expect near 18 10 11.3 1.5
wait 20
shot wall
until up 4
until ground
expect near 17.5 10 9 2
wait 20
turn 100 0
shot down
go 16.5 12
go 16.5 14.6
go 16.5 19.2
expect done
"""


@region("w10_note_to_self", "NOTE TO SELF")
def note_to_self():
    """A herb bed high on the kitchen wall, beyond a pit, with a hatch that only
    those can use who fall through it; and beside it in the northern wall a white
    brick that lies on its side. It takes only an end cut by somebody who stands on
    the kitchen wall. From there they cannot use it, for the strip in the floor is
    too narrow for a door of theirs. But the end stays as it is, and to whoever
    comes back to the lawn by the plumb it is the other side of a plain door."""
    c = Place("NOTE TO SELF", 22, 24, 16, exposure=1.15, ambient=STARLIGHT, plumb="own")
    box = 2, 7, 2, 8, 22, 13
    wheel.neighbours(c, box)
    # Two messages in the same hand. Each is the right way up for
    # the person who wrote it and sideways for the intended reader.
    patch(c, box, "n", 2, 3, 5, 5, "wheel_planks")
    patch(c, box, "n", 5, 5, 8, 8, "wheel_planks")
    wheel.note(c, 3.5, 22, 4, ("dear me,", "back soon!"))
    wheel.note(c, 6.16, 22, 6.5, ("me again.", "missed you"), sideways=True)
    c.prop("desk", 3.51, 21.46, 2, 270)
    c.prop("papers", 3.94, 21.44, 2.77, 264)
    c.prop("desk_lamp", 2.81, 21.73, 2.77, 320)
    c.prop("stool", 3.37, 20.44, 2)
    c.prop("desk", 8, 21.48, 6.54, 270, "up=-x")
    c.prop("papers", 7.23, 21.48, 6.36, 267, "up=-x")
    c.prop("stool", 8, 20.46, 6.48, 0, "up=-x")
    patch(c, box, "w", 16, 3, 21, 6, "wheel_vegetables")
    patch(c, box, "w", 8, 5, 21, 7, "wheel_beans")
    patch(c, box, "n", 2, 7, 5, 12, "sky")
    patch(c, box, "s", 3, 6, 7, 12, "sky")
    patch(c, box, "e", 7, 5, 13, 7, "wheel_kitchen")
    patch(c, box, "down", 3, 15, 6, 20, "wheel_grate")
    c.prop("flywheel", 3.61, 21.61, 8.3, 270, "scale=-1 in=solved")
    for i in range(3):
        c.prop("wall_fan", 5.49, 22, 9.07+i, 270)
    kits.yarn(c, "spin", [(6.5, 22, 10.5), (7.5, 22, 10.5), (7.5, 22, 12.5),
                          (4.5, 22, 12.5), (4.5, 22, 11.5)], look="+y", end=True)
    c.prop("tomato_plant", 8, 18.54, 9.69, 37, "up=-x")
    c.prop("watering_can", 8, 19.92, 10.38, 355, "up=-x")
    c.prop("radio", 4.11, 8.2, 13, 61, "up=-z")
    patch(c, box, "down", 7, 9, 8, 14, "wheel_plain")
    patch(c, box, "w", 9, 2, 13, 4, "wheel_plain")
    patch(c, box, "n", 6, 8, 8, 9, "wheel_plain")
    patch(c, box, "e", 13, 2, 22, 13, "void")
    patch(c, box, "e", 18, 6, 22, 11, "wheel_soil")
    c.lamps(4, 11, 6, 12, 13, "wheel_lamp")
    c.lamps(4, 18, 6, 19, 13, "wheel_lamp")
    plumbed(c, box, 6, 7, 8, 9)
    way_in(c, 3.5, 7, 2, "s")
    side_way(c, way_out(c, 8, 18.5, 8, "e", slot=(-.5, .5, 0, 1), lock=6), left=False)
    c.add("""
trigger at=7,19.5,6 size=2,5,5 ev=11
trigger at=7.4,10,2 size=1.2,6,8 ev=10
glow 6.6 19.6 9.4 3.9 2.24 .86
glow 3.22 20.99 3.61 4.4 3.54 1.32
glow 6.53 20.78 6.62 4.4 3.54 1.32
glow 4.61 20.69 10.37 4.8 5.24 7.62
glow 3.44 13.7 3.13 2.62 4.8 3.55
glow 6.66 10.14 4.16 4.1 2.1 1.13
""")
    return c, """
wait 40
go 3.5 8
turn 70 15
wait 30
shot door
go 4 13
aim 8 19.5 8.5
wait 20
shot bed
# to the kitchen wall
aim 7.5 11.5 2
fire 1
aim 2 11 3
wait 10
fire 0
expect linked
go 6 11.5
go 7.5 11.5
until up 1
until ground
expect near 8 11 3 1.5
# the brick, as one stands
turn 90 0
aim 7 22 8.5
wait 30
shot brick
fire 1
# home by the plumb, and the end is still there
go 8 9.6 3
wait 10
shot home
push f 16
until up 4
until ground
go 4 9.8
aim 2 11 3
wait 10
fire 0
expect linked
go 3.4 11
turn 180 0
wait 30
shot look
go 1.6 11
expect up 1
wait 10
shot herbs
go 8 18.5 8.5
until up 4
go 14.2 18.5
shot side
expect done
cam all 3 8 10 60 -15
cam dear 3.84 18.93 3.56 96 3
cam again 5.35 18.38 5.45 72 12
"""


@region("w11_sunny_side_up", "SUNNY SIDE UP")
def sunny_side_up():
    """The red light crosses the middle of the kitchen at the height of one's ankles,
    with its eye above it in the deck; a hood hangs down beside that. A prism has to
    lie on the floor and look at the deck. On a wall it can be made to look there,
    and the plumb that comes back only drops it and does not turn it: so let it rest
    against the hood until then."""
    c = Place("SUNNY SIDE UP", 26, 23, 14, exposure=1.15, ambient=STARLIGHT, plumb="own")
    box = 2, 7, 2, 18, 14, 11
    wheel.neighbours(c, box)
    patch(c, box, "n", 3, 5, 8, 10, "sky")
    patch(c, box, "s", 10, 6, 16, 10, "sky")
    patch(c, box, "w", 7, 3, 14, 5, "wheel_vegetables")
    patch(c, box, "w", 7, 8, 14, 11, "wheel_beans")
    patch(c, box, "down", 11, 7, 14, 14, "wheel_grate")
    patch(c, box, "e", 7, 4, 14, 7, "wheel_kitchen")
    patch(c, box, "e", 7, 7, 14, 8, "wheel_planks")
    c.fill(13, 10, 5, 14, 11, 11, "wheel_padding")
    # The extractor points across the room at the cooker. Keep the
    # west face and the end of its hood free for the moving prism.
    c.prop("wall_fan", 14, 10.5, 5.03)
    c.prop("wall_fan", 13.5, 10, 5.03, 270)
    c.prop("stove", 18, 10.5, 5.42, 180, "up=-x")
    c.prop("kitchen_counter", 18, 9.17, 5.42, 180, "up=-x")
    c.prop("kettle", 17.07, 8.76, 5.43, 164, "up=-x")
    c.prop("stool", 18, 11.66, 6.63, 11, "up=-x")
    c.prop("tomato_plant", 2, 8.07, 4.28, 21, "up=+x")
    c.prop("watering_can", 2, 12.89, 4.24, 150, "up=+x")
    c.prop("radio", 15.7, 8.12, 11, 26, "up=-z")
    patch(c, box, "down", 3, 8, 7, 13, "wheel_plain")
    patch(c, box, "w", 10, 6, 11, 8, "wheel_plain")
    c.lamps(5, 9, 7, 11, 11, "wheel_lamp")
    c.lamps(15, 9, 17, 11, 11, "wheel_lamp")
    way_in(c, 3.5, 7, 2, "s")
    nook = last_room(c, 16.5, 14, 2, "n", "lit", (8, 7, 2, "s"))
    # Breakfast for four paper birds. A cover for each, still waiting
    # for them to finish circling the counter and come down to eat.
    patch(c, nook, "w", 16, 3, 20, 5, "sky")
    patch(c, nook, "down", 15, 16, 16, 21, "wheel_kitchen")
    patch(c, nook, "down", 19, 15, 20, 18, "wheel_grass")
    c.prop("desk", 15.56, 18.55, 2)
    for i in range(4):
        c.prop("cloche", 15.65, 17.88+.45*i, 2.77)
    c.prop("bird_mobile", 16.38, 18.67, 6, 0, "scale=1")
    c.prop("plant", 19.49, 16.37, 2)
    c.add("""
pedestal at=8.4,12.4,2 p0=480 id=held
plumb_bob at=9.5,10.5,1 size=16,7.2,10 in=!held p0=3.5
trace held -z 8.7,12.4,2 9.5,12.4,2 9.5,14,2
trace held +y 9.5,14,2 9.5,14,11
trace held +z 9.5,14,11 9.5,10.5,11
box at=5,13.4,2 p0=1 p1=90
emitter at=12.6,7,2.4 dir=+y
receiver at=12.6,10.5,11 dir=-z id=lit ev=10
trace lit +z 12.6,11.2,11 12.6,14,11
trace lit +y 12.6,14,11 12.6,14,5.5 15,14,5.5
glow 12.4 10.5 4 1.6 1.0 .45
glow 14.57 10.27 5.44 4.18 2.26 .92
glow 16.38 9.72 6.41 3.1 1.72 .67
glow 3.51 10.4 6.62 2.25 4.52 2.17
glow 15.87 18.32 3.72 2.43 1.64 .55
glow 16.51 18.66 5.64 4.08 3.32 2.41
glow 18.36 19.57 4.62 1.19 2.13 3.34
""")
    return c, """
wait 40
go 3.5 8
turn 25 8
wait 30
shot door
go 9 9
aim 12.6 10.5 11
wait 20
shot eye
# the end in the wall in line with the hood, the other on the floor, cut looking north
go 6.4 8.6
aim 2 10.5 7
wait 10
fire 0
go 5.5 9
aim 5.5 10.7 2
wait 10
fire 1
expect linked
shot ends
go 6.9 9.2
go 7.4 12.2
aim 8.4 12.4 3
wait 10
use
expect sig held
# carry the prism north of nothing: it looks where one looks, along the end
go 6.6 12.2
aim 5 13.4 2.4
use
expect holding
go 6.9 9.2
go 5.5 8.8
turn 90 -35
wait 10
shot drop
use
wait 90
shot rests
until !sig held
until sig lit
wait 20
turn 20 0
shot lit
go 11 12.5
aim 12.6 10.5 3
wait 20
shot up
go 14 13
go 16.5 13
go 16.5 17.5
expect done
wait 60
shot room
cam birds 19.33 17.69 3.45 164 9
cam cook 15.75 12.87 5.32 229 0
"""


@region("w12_preserves", "PRESERVES")
def preserves():
    """A cage with a plate on its ceiling, and high under the deck a band of light that
    ends above a white tile. A crate that has fallen up hangs below the band and is
    carried along on its head; through two upright ends it stays on its head, and so
    it falls up inside the cage as well. The deck is four metres above the band, or
    one could walk there and hand the crate in."""
    c = Place("PRESERVES", 21, 25, 17, exposure=1.15, ambient=STARLIGHT, plumb="own")
    box = 2, 7, 2, 16, 15, 14
    wheel.neighbours(c, box)
    patch(c, box, "n", 4, 5, 10, 9, "sky")
    patch(c, box, "s", 3, 6, 9, 13, "sky")
    patch(c, box, "down", 10, 7, 14, 15, "wheel_grate")
    patch(c, box, "w", 7, 3, 15, 6, "wheel_vegetables")
    patch(c, box, "e", 7, 5, 15, 7, "wheel_kitchen")
    patch(c, box, "e", 7, 7, 15, 8, "wheel_planks")
    # The orchard, the preserving pan and the empty stretch between
    # them where the crate travels with its feet in the air.
    for y, angle in ((9.64, 12), (12.13, 45)):
        c.prop("apple_tree", 2, y, 5.88, angle, "up=+x")
    c.prop("tomato_crate", 2, 9.6, 3.5, 16, "up=+x")
    c.prop("stove", 16, 11.89, 5.68, 180, "up=-x")
    c.prop("kitchen_counter", 16, 13.23, 5.68, 180, "up=-x")
    c.prop("kettle", 15.08, 11.89, 5.68, 147, "up=-x")
    for y in (13.41, 13.81):
        c.prop("jam_jar", 15.08, y, 5.68, 170, "up=-x")
    patch(c, box, "down", 5, 11, 11, 12, "wheel_plain")
    patch(c, box, "e", 11, 8, 12, 10, "wheel_plain")
    # The cage: solid towards the west, below and above, bars on the other sides.
    c.fill(10, 7, 2, 14, 9, 4, "wheel_padding")
    c.fill(10, 7, 4, 11, 9, 7, "wheel_padding")
    c.fill(10, 7, 7, 14, 9, 8, "wheel_padding")
    c.fill(11, 8, 4, 13, 9, 7, "|")
    c.fill(13, 7, 4, 14, 9, 7, "|")
    c.paint(10, 7, 4, 11, 8, 6, "+x", "wheel_plain")
    c.lamps(5, 9, 7, 10, 14, "wheel_lamp")
    c.lamps(12, 11, 14, 12, 14, "wheel_lamp")
    plumbed(c, box, 2, 13, 4, 15)
    way_in(c, 3.5, 7, 2, "s")
    nook = last_room(c, 13.5, 15, 2, "n", "sealed", (6.5, 7, 2, "s"))
    # In the larder a little of everything has been put by for winter.
    patch(c, nook, "w", 16, 2, 22, 6, "wheel_planks")
    patch(c, nook, "w", 17, 4, 21, 5, "sky")
    c.prop("long_shelf", 12, 19.1, 2.72)
    for i in (-3, -2, -1, 1, 2, 3):
        c.prop("jam_jar", 12.29, 19.1 + .41*i + (.09 if i>0 else -.09), 3.22, i*4)
    c.prop("bottled_planet", 12.29, 19.1, 3.22)
    c.add("""
bus at=2,11.5,10.03 dir=+x
box at=5.5,13.4,2
plate at=12,7.5,7 up=-z id=sealed ev=11
trigger at=13.5,11.5,8.8 size=5,2,1.2 id=hangs
trace sealed -y 12,7,8 12,7,8.5 15,7,8.5 15,7,2.5
trace sealed -z 15,7.2,2 15,14.6,2
glow 12 7.5 4.6 1.4 .9 .4
glow 15 11.5 8 1.2 1.2 1.1
glow 3.91 9.5 6.4 4.3 5.0 3.2
glow 14.2 12.26 6.5 3.5 1.8 .84
glow 13.26 19.24 3.94 1.7 1.1 .71
""")
    return c, """
wait 40
go 3.5 8
turn 40 8
wait 30
shot door
go 9 12.6
turn 0 25
wait 20
shot band
go 14.8 10.4
aim 11 7.5 5
wait 20
shot cage
# up to the band with the crate, by two ends in the floor
go 9 12.8
aim 9.9 11.5 2
fire 1
aim 6.2 11.5 2
fire 0
expect linked
aim 5.5 13.4 2.4
go 6.4 13.2
aim 5.5 13.4 2.4
use
expect holding
go 6.2 12.8
aim 6.2 11.5 2.4
wait 20
use
wait 60
turn 0 40
wait 30
shot hangs
# it waits at the end of the band; first an end into the cage, then one before it
go 12.4 13
go 14.8 10.4
aim 11 7.5 5
wait 10
fire 1
aim 16 11.5 9
wait 40
shot waits
fire 0
expect linked
aim 12 7.6 6.4
until sig sealed
wait 20
aim 11.5 7.6 6.4
shot sealed
go 13.5 13.6
go 13.5 18.5
expect done
cam pantry 14.42 19.1 3.6 180 0
cam jar 13.16 19.1 3.65 180 -8
cam orchard 8.27 13.21 4.31 209 10
cam note 14.54 18.46 3.59 90 0
"""


@region("w13_head_over_heels", "HEAD OVER HEELS")
def head_over_heels():
    """A tile under a shelf against the kitchen wall, beyond a pit, so that it can only
    be cut from the west: whoever walks out of it is thrown west. All one ever does
    is walk in upright. But a door in the northern skirting that was cut from the
    deck stands on its head for those who come back down by the plumb; they go in
    the wrong way up, and are thrown the other way. The strip in the lawn is there
    to fall up from, and too narrow to be thrown east by; so is the white of the
    skirting, for an end that lies on its side."""
    c = Place("HEAD OVER HEELS", 26, 14, 16, exposure=1.15, ambient=STARLIGHT, plumb="own")
    box = 7, 2, 4, 17, 12, 13
    wheel.neighbours(c, box, w="void", s="void")
    patch(c, box, "down", 7, 2, 10, 12, "wheel_grass")
    patch(c, box, "n", 10, 7, 16, 12, "sky")
    patch(c, box, "e", 2, 4, 12, 7, "wheel_kitchen")
    patch(c, box, "e", 2, 8, 6, 12, "wheel_kitchen")
    patch(c, box, "up", 10, 9, 15, 12, "wheel_planks")
    c.room(10, 2, 2, 17, 12, 4, floor="void", walls="void", n="wheel_hull", e="wheel_kitchen", w="wheel_padding")
    c.fill(15, 6, 2, 17, 7, 4, "void")
    c.paint(15, 6, 3, 17, 7, 4, "+z", "wheel_plain")
    c.fill(15, 5, 6, 17, 8, 7, "wheel_planks")
    c.prop("hammock", 12.83, 10.86, 13, 90, "up=-z")
    c.prop("slippers", 12.98, 10.13, 13, 25, "up=-z")
    c.prop("kitchen_counter", 17, 4.59, 9.34, 180, "up=-x")
    c.prop("stove", 17, 3.24, 9.34, 180, "up=-x")
    c.prop("kettle", 16.08, 3.28, 9.34, 204, "up=-x")
    c.prop("stool", 17, 4.68, 10.58, 11, "up=-x")
    c.prop("cup", 16.08, 5.21, 9.31, 171, "up=-x")
    c.prop("plant", 17, 11.47, 5.54, 11, "up=-x")
    patch(c, box, "down", 9, 4, 10, 9, "wheel_plain")
    patch(c, box, "n", 8, 4, 9, 6, "wheel_plain")
    for x in (9, 13):
        c.lamps(x, 7, x + 2, 8, 13, "wheel_lamp")
    plumbed(c, box, 7, 2, 9, 4)
    way_in(c, 7, 8.5, 4, "w")
    nook = last_room(c, 17, 8.5, 9, "e", "", (16, 12, 4, "n"), slot=(-.5, .5, 0, 1))
    # Two people counting the same three sheep. The little black
    # one in the middle insists on going round the other way.
    patch(c, nook, "w", 5, 10, 8, 12, "sky")
    patch(c, nook, "up", 18, 5, 20, 8, "wheel_planks")
    c.prop("bed", 18.73, 6.51, 9, 90)
    c.prop("bed", 18.73, 6.51, 13, 180, "up=-z")
    for z, up in ((9, "+z"), (13, "-z")):
        c.prop("slippers", 19.57, 6.51, z, 348, "up=" + up)
    for i, name in enumerate(("first_sheep", "black_sheep", "last_sheep")):
        c.prop(name, 18.73, 5.68+i*.82, 10.27+i*.73, 90)
    c.add("""
trigger at=15.4,7,7 size=3,10,6 ev=11
trigger at=12,7,11.4 size=10,10,1.6 ev=10
glow 15.6 8.5 10.2 2.0 1.3 .6
glow 15.4 6.5 5.2 1.3 1.4 1.3
glow 14.91 4.33 10.6 3.5 2.1 .88
glow 12.54 10.74 11.18 1.51 1.73 2.46
glow 19.89 6.64 11.2 2.4 1.89 1.14
""")
    return c, """
wait 40
go 7.8 8.5
wait 30
shot door
turn 0 25
wait 20
shot hatch
go 9 9.4
aim 16 6.5 4
wait 20
shot tile
# up to the deck: into the strip, out of the tile
fire 1
go 8 9.4
aim 9.5 7 4
wait 10
fire 0
expect linked
go 9.5 9.5
go 9.5 7.4
until up 5
wait 20
go 13 6.5
until ground
expect up 5
# from there, a door in the skirting: it stands on its head for everybody below
go 10 7 13
aim 8.5 12 5
wait 30
shot skirting
fire 0
# down by the plumb
go 8.4 4.7 13
push f 24
until up 4
until ground
go 8.4 9.6
go 8.5 10.4
turn 90 0
wait 30
shot look
go 8.5 12.4
expect up 1
wait 20
shot kitchen
go 17 9.4 4
go 17 9.4 7.6
go 17 8.5 9.5
until up 4
until done
cam flock 21.77 6.54 10.75 180 3
cam sheep 20.29 6.52 10.85 180 5
cam note 21.01 6.74 10.6 90 0
cam deck 8.74 4.02 10.53 53 17
"""


def four_floors(c, box):
    """Keep the boardwalk open all the way round. The loose things move
    normal to their own floors, with room above for the wash to spread.
    """
    # The orchard and the very last drop.
    patch(c, box, "down", 3, 14, 9, 19, "wheel_soil")
    patch(c, box, "down", 6, 14, 9, 19, "wheel_vegetables")
    patch(c, box, "down", 3, 7, 10, 9, "wheel_planks")
    c.prop("last_crop", 4.89, 16.46, 2, 22, "scale=1")
    c.prop("last_can", 8.26, 15.46, 2, 112, "scale=1")
    c.prop("spill", 8.26, 15.46, 2, 112, "scale=1 while=still")
    c.prop("windfalls", 6.81, 16.75, 2, 18, "while=still")
    # Kitchen. The green wire at z=12 and the door under it stay bare.
    patch(c, box, "e", 14, 5, 19, 9, "wheel_kitchen")
    patch(c, box, "e", 7, 13, 12, 16, "wheel_kitchen")
    patch(c, box, "e", 8, 16, 12, 18, "wheel_beans")
    c.prop("kitchen_island", 21, 16.3, 6.81, 180, "up=-x")
    c.prop("second_helping", 19.98, 16.3, 6.81, 180, "up=-x in=still")
    # Washing, pinned out along the wall opposite the kitchen.
    patch(c, box, "w", 14, 7, 18, 14, "wheel_grate")
    patch(c, box, "w", 8, 9, 12, 12, "wheel_planks")
    c.prop("spin_cycle", 2, 16.08, 10.5, 0, "up=+x in=still")
    # The deck. The barrel points north and a little away from home.
    patch(c, box, "up", 5, 14, 10, 18, "wheel_planks")
    patch(c, box, "up", 5, 8, 18, 9, "wheel_hull")
    c.prop("lookout", 7.46, 15.88, 21, 0, "up=-z")
    c.prop("off_duty", 8.56, 14.85, 21, 37, "up=-z in=still")
    c.add("""
glow 7.47 18.59 6.46 1.48 .86 .69
glow 16.49 18.56 7.57 .26 .68 2.22
glow 6.64 18.54 14.54 .18 .89 2.7
glow 7.62 7.46 16.4 .26 .72 2.45
motes at=6.3,16,2.24 size=4,3,3.8 p0=32 p2=0x6ca p3=130
""")


def running_gear(c):
    """Swap the moving groups on the signal itself. P6 of one follows
    !still directly, so no extra tick of logic separates the two halves.
    """
    for loose, signal in ((False, "p6=1 in=!still"), (True, "while=still")):
        for x, up in ((10, "-x"), (13, "+x")):
            c.prop("paid_out" if loose else "winding_on", x, 12.5, 12, 0, f"up={up} {signal}")
        for x in (4.5, 18.5):
            c.prop("fan_off" if loose else "fan_on", x, 19, 11.5, 0, f"up=-y {signal}")
        # The four ends miss the white underside of the axle, and
        # the plumb lines hang a metre further north than the yarn.
        for name, x, z, yaw, up in (("lawn", 9.5, 2, 0, "+z"), ("deck", 13.5, 21, 90, "-z"),
                                    ("wall", 2, 12, 90, "+x"), ("wall", 21, 12, 0, "-x")):
            c.prop(name + ("_slack" if loose else "_line"), x, 12.5, z, yaw, f"up={up} {signal}")
    # An entire turn, wound once round the mouth of the recess. All
    # four loose ends have caught on somebody's floor.
    kits.yarn(c, "spin", [(10.5, 11, 10.5), (10.5, 11, 13.5), (12.5, 11, 13.5),
                          (12.5, 11, 10.5), (10.5, 11, 10.5)], "+y")
    kits.yarn(c, "spin", [(9.5, 12.5, 2), (9.5, 16.5, 2), (5.5, 16.5, 2),
                          (5.5, 15.5, 2), (6.5, 15.5, 2), (6.5, 17.5, 2)], end=True)
    kits.yarn(c, "spin", [(13.5, 12.5, 21), (13.5, 9.5, 21), (7.5, 9.5, 21),
                          (7.5, 14.5, 21), (9.5, 14.5, 21), (9.5, 11.5, 21)], "+z", end=True)
    kits.yarn(c, "spin", [(2, 12.5, 12), (2, 10.5, 12), (2, 10.5, 9),
                          (2, 15.5, 9), (2, 15.5, 12)], "-x", end=True)
    kits.yarn(c, "spin", [(21, 12.5, 11.5), (21, 12.5, 8.5), (21, 17.5, 8.5),
                          (21, 17.5, 10.5), (21, 15.5, 10.5)], "+x", end=True)
    c.add("""
glow 9 11.38 12.72 .12 .32 .16
glow 14.23 12.24 11.77 .11 .3 .17
glow 11.5 10.44 12 .04 .18 .12
""")


def sleep_tight(c, box):
    """The cot is on the bulkhead. The line of tiny lights can be followed
    from the lawn, right up to the do-not-disturb sign under the glass.
    """
    patch(c, box, "s", 10, 9, 13, 10, "wheel_planks")
    patch(c, box, "s", 10, 14, 13, 15, "wheel_planks")
    patch(c, box, "s", 10, 5, 13, 8, "wheel_grate")
    for z in (4.5, 5.5, 8.5):
        c.add(f"decal -y 20 11.5 7 {z} scale=.78 ink=8DF")
    for x, z, words in ((14.6, 7.3, "low priority"), (14.3, 6.3, "do not wake")):
        c.write("-y", x, 7, z, words, 1, ink="EEC", face="kernel")
    c.prop("hush_sign", 11.5, 7.04, 9.93, 90)
    c.prop("cradle", 11.5, 4, 12, 90, "up=+y")
    c.prop("small_hours", 10.73, 4, 11.3, 0, "up=+y")
    c.prop("sleeper_key", 11.5, 4.5, 12, 90, "up=+y p6=1 in=!wakes")
    c.prop("sleeper_awake", 11.5, 4.5, 12, 90, "up=+y while=wakes")
    c.add("""
glow 10.73 4.69 11.29 1.81 .88 .28
glow 11.44 7.82 9.23 .23 .41 .28
glow 11.5 7.76 4.53 .12 .33 .46
glow 11.5 8.27 12 .23 8.1 2.65 2
glow 11.5 5.71 12 .07 1.67 .51 2
""")


def left_behind(c):
    """Somebody has put breakfast down beside the glass, for later. When the door
    opens it goes ahead of whoever is carried there, and lands in the passage.
    """
    for name, x, z, yaw, far, slow, high in (("cup", 14.1, 11.9, 40, 13.6, 8, .75), ("slippers", 15.3, 12.4, 200, 13.9, 10, 1.4),
                                             ("jam_jar", 13.7, 13.2, 0, 14.2, 9, 2.1), ("papers", 14.8, 13.4, 65, 13.2, 11, 2.35),
                                             ("stool", 15.2, 11.6, 15, 14.4, 12, .55)):
        c.prop(name, x, 7, z, yaw, f"up=+y dir=+y p2={far:.1f} p3={slow} p4={high:.2f} in=open")
    # Their yarn goes the same way, along the kitchen and in at the door, and
    # it is warm in there once the rest is dark.
    kits.yarn(c, "spin", [(21, 13.5, 13.5), (21, 18.5, 13.5)], "+x")
    kits.yarn(c, "spin", [(20.5, 19, 13.5), (16.5, 19, 13.5)], "+y")
    kits.yarn(c, "spin", [(16, 19.5, 13.5), (16, 21.5, 13.5)], "+x")
    c.add("glow 14.5 21 13 5.2 3 1.2 2")


def once_more(c, box):
    """A brass dial to the right of the plate. Its open leaf lies along
    the west jamb. Leave the white stone and the approach to it bare.
    """
    patch(c, box, "n", 13, 9, 16, 11, "wheel_planks")
    patch(c, box, "n", 13, 14, 16, 15, "wheel_planks")
    patch(c, box, "n", 12, 9, 13, 15, "wheel_grate")
    # A little lane in the paint alongside the lock. Each run falls
    # short of the last one; the white place must stay unmarked.
    for i in range(6):
        x = 12.24 + i*.125
        for j in range(1 + i%3):
            c.add(f"decal +y 47 {x:g} 19 {12.04+i*.05+j*.13:g} scale=.79 ink=7AA")
    for row in range(4):
        for i in range(6 if row != 3 else 5):
            c.add(f"decal +y 18 {13.26+i*.49:g} 19 {10.71-row*.36:g} scale=.5 ink=124")
    c.write("+y", 13.26, 19, 14.23, "4294967295", 1.1, "134")
    c.add("logic at=1,1,1 in=!open id=latched")
    # A little east of centre. Even the open leaf's bounding box must
    # clear an end on the plate or a copy of the lock appears in the axle.
    c.prop("hub_lock", 14.7, 19, 11.3, 270, "in=still while=latched")
    c.prop("hub_lock_open", 13.5, 17.66, 11.3, 270, "p6=1 in=!latched")
    # Keep the lock on the passage supply. Its amber pool is the one
    # warm landmark ahead of us once we're adrift above the lawn.
    c.add("glow 14.48 17.69 12.83 3.38 2.22 .74")


@region("w_lock", "ANY MOMENT NOW")
def any_moment_now():
    """The hub. Four floors look at one another across it, each with its own plumb, and
    where two of them meet the next one's plumb rules: so one can run round and
    round, but only one way. In the middle, where none hangs, somebody darts at a
    lock again and again and never takes its eyes off it. Right under its feet, in
    the southern bulkhead, lies what it is waiting for.

    The gaze can be led there by an end in the bottom of a recess in the axle, which
    opens south; only somebody who stands on the southern bulkhead looks up into it.
    One gets there from the lawn, thrown south by an end under the axle.

    Afterwards nobody has to know how to fly: two draughts (ENT_HUSH) carry whoever
    does nothing, one to where the bed is in sight, the other out of the open door,
    first past the axle if they are behind it.

    seen: the gaze has fallen there. The music of story_parts.py runs faster from
    then on for 480 ticks and stops; still: in the same tick everything loses its
    weight, until one has left (gone), and again for whoever comes back for a last look. freed is that, remembered; the lock opens 17
    seconds later, when all has been said (open, remembered as well)."""
    c = Place("ANY MOMENT NOW", 25, 26, 25, exposure=1.2, ambient=(.003, .006, .017), plumb="own", detail=-1)
    # Plenty of sky on both sides of the hub. Let in a little blue,
    # with the colour of the planet on the window over the orchard.
    c.sky(2, (.03, .12, .46), (.018, .069, .27))
    c.sky_turns("+y", 1.5)
    c.lit_by("dark")
    box = 2, 7, 2, 21, 19, 21
    sides(c, box, w="wheel_hull", e="wheel_padding", up="wheel_grate")
    for side in ("n", "s"):
        for u in (6, 14):
            for v in (6, 14):
                if side == "n" or v == 14:
                    patch(c, box, side, u - 1, v - 1, u + 4, v + 4, "wheel_padding")
                    sill = v + 1 if (side, u, v) == ("n", 14, 14) else v
                    patch(c, box, side, u, sill, u + 3, v + 3, "sky")
    # A path round all four floors.
    patch(c, box, "down", 2, 12, 21, 14, "wheel_planks")
    for side in ("e", "w"):
        patch(c, box, side, 12, 2, 14, 21, "wheel_planks")
    four_floors(c, box)
    for y in (9, 16):
        for u in (6, 11, 16):
            for side in ("down", "up"):
                patch(c, box, side, u, y, u + 1, y + 1, "wheel_dynamo")
            for side in ("e", "w"):
                patch(c, box, side, y, u, y + 1, u + 1, "wheel_dynamo")
    # The axle, white below, with its recess.
    c.fill(10, 11, 10, 13, 14, 14, "wheel_padding")
    c.fill(11, 11, 11, 12, 13, 13, ".")
    # Its walls shine: from the way in one sees that there is a hole.
    for side in ("e", "w", "up", "down"):
        c.side(11, 11, 11, 12, 13, 13, side, "wheel_lamp")
    c.side(11, 11, 11, 12, 13, 13, "n", "wheel_plain")
    c.paint(10, 11, 10, 13, 14, 11, "-z", "wheel_plain")
    # The door in the wall down here, and the plate of the lock.
    patch(c, box, "n", 10, 2, 13, 4, "wheel_plain")
    patch(c, box, "n", 11, 11, 12, 13, "wheel_plain")
    # Under glass, somebody asleep.
    patch(c, box, "s", 9, 9, 14, 15, "wheel_padding")
    c.room(10, 4, 10, 13, 6, 14, floor="wheel_planks", walls="wheel_padding", ceil="wheel_padding", s="wheel_hull")
    c.paint(10, 3, 11, 13, 4, 13, "+y", "wheel_planks")
    c.fill(10, 6, 10, 13, 7, 14, "*")
    for side in ("e", "w", "up", "down"):
        c.side(10, 6, 10, 13, 7, 14, side, "wheel_padding")
    sleep_tight(c, box)
    # Four floors, four downs; the later one of two that meet in a corner goes on.
    for x0, z0, x1, z1, up in ((1, 1, 18, 5, "+z"), (18, 1, 22, 18, "-x"), (5, 18, 22, 22, "-z"), (1, 5, 5, 22, "+x")):
        c.add("plumb_bob at=%g,13,%g size=%g,12.1,%g up=%s p0=0" % ((x0 + x1) / 2, z0, x1 - x0, z1 - z0, up))
    for x, z, sx, sz, up in ((12.7, 7.2, .3, 2.8, "+z"), (14.4, 11.85, 2.8, .3, "-x"), (10.3, 14, .3, 2.8, "-z"), (8.6, 11.85, 2.8, .3, "+x")):
        c.add("plumb_bob at=%g,13.7,%g size=%g,.3,%g up=%s p0=1.9 in=!still" % (x, z, sx, sz, up))
    way_in(c, 5.5, 7, 2, "s")
    # The lock.
    w = Way(c, 14.5, 19, 11, "n")
    rib(w, 0, 1)
    shell(w, 1, 1 + PASSAGE)
    c.add("gate at=%s dir=+y p0=2 p3=1 size=2,3,0 id=on2" % w.point(1 + PASSAGE, 0, 1.5))
    w.upright(0, 2 + PASSAGE)
    once_more(c, box)
    running_gear(c)
    left_behind(c)
    c.add("""
emitter at=11.5,14,12 dir=+y p1=1
receiver at=11.5,4,12 dir=+y p1=1 id=gazed
logic at=1,1,1 p0=1 in=gazed id=seen ev=10
logic at=1,1,1 p0=3 p1=480 in=seen id=still
logic at=1,1,1 p0=1 p4=1 in=still id=freed
logic at=1,1,1 p0=3 p1=330 in=freed id=wakes
logic at=1,1,1 p0=3 p1=1020 in=still id=later
logic at=1,1,1 p0=1 p4=4 in=later id=open
door at=14.5,19.5,11 size=3,.3,3 in=open,on2
hush at=11.5,5,12 size=1,1,1 to=13.1,10.1,12.9 p3=.9 in=still,!away
hush at=14.5,23,12.9 size=1,1,1 to=14.5,22.4,12.6 p3=1.1 in=open,still,!away
trigger at=8.6,9,2 size=13.2,4,19 id=behind
trigger at=11.5,12,11 size=1,2,2 id=behind
hush at=14.5,23,12.9 size=1,1,1 to=17,10.3,13 p3=1.1 in=open,behind,still,!away
motes at=14.5,14,12.5 size=4,14,4 dir=+y p0=70 p1=2 p2=0xffc p3=120 in=dark,open
trigger at=14.5,21.4,11 size=3,1.6,3 p0=1 id=gone
trigger at=11.5,13,2 size=19,12,19 id=inside
logic at=1,1,1 in=gone,!inside id=away
logic at=1,1,1 in=still,!away id=dark
done at=14.5,22.6,11 size=3,1.4,3 p1=1 id=over
soul at=11.5,14.7,12 to=13.4,18.7,12.4 p3=16 p4=9 p5=2 size=.7,0,0 in=!seen,!freed
soul at=11.5,14.7,12 to=13.4,18.7,12.4 p3=34 p4=2 p5=2 size=.8,0,0 in=seen,!still
soul at=11.5,14.7,12 to=11.5,8.2,12 p3=.6 p5=2 size=.7,0,0 in=freed
trigger at=11.5,7.8,9.5 size=16,1.6,9 ev=11
trace open -y 14.2,7,12 21,7,12
trace open +x 21,7,12 21,19,12
trace open +y 21,19,12 16.2,19,12
glow 11.5 5.4 12.6 .53 .39 .19
glow 11.5 16.5 12 .12 .26 .19
""")
    return c, """
wait 40
go 5.5 8
turn 60 20
wait 40
shot door
cam moving 5.5 7.28 3.51 57 33
cam grass 10.1 10 4 128 1
cam counter 15.4 13 6.62 33 1
cam lines 7.21 12.8 10.55 148 0
cam stars 10 11.2 18.61 116 10
cam along 4 9 12 30 1
cam against 12 7.54 12 90 0
cam approach 14.5 7.67 9.8 90 12
cam before 8.1 10.45 10.75 314 16
go 11.5 9
turn 270 40
wait 20
shot asleep
turn 90 40
wait 20
shot axle
# thrown south by an end under the axle, cut looking north
aim 11.5 12.5 10
fire 1
aim 11.5 19 3
wait 10
fire 0
expect linked
go 11.5 17.6
wait 20
shot look
go 11.5 19.4
expect up 2
until ground
wait 10
shot bulkhead
# above the glass: up into the axle
go 11.5 7 11
aim 11.5 13 12
wait 30
shot recess
fire 1
go 15.4 7 9
aim 11.5 19 12
wait 20
shot lock
cam vault 14.5 15.48 12.5 90 0
cam room 11.5 10 12 270 0
cam cot 11.5 7.25 12 270 0
fire 0
expect linked
wait 10
expect sig seen
go 14 7 9
aim 11.5 4.6 12
wait 30
shot seen
wait 200
aim 11.5 15 12
wait 120
expect !sig still
until sig still
wait 2
expect sig freed
expect sig dark
wait 60
shot still
cam stopped 5.5 7.28 3.51 57 33
cam drops 10.1 10 4 128 1
cam lunch 15.4 13 6.62 33 1
cam linen 7.21 12.8 10.55 148 0
cam shoes 10 11.2 18.61 116 10
cam across 4 9 12 30 1
cam clew 12 7.54 12 90 0
cam beacon 14.5 7.67 9.8 90 12
# Nothing falls any more, and whoever does nothing is carried: first to where one
# sees the bed, and when the lock is open out of the door, breakfast ahead.
wait 240
shot wakes
cam awake 11.5 7.25 12 270 0
cam after 8.1 10.45 10.75 314 16
cam bedside 12.71 7.23 11.14 242 14
cam canopy 2.58 7.73 9.35 41 17
until sig open 1200
shot open
wait 180
shot afloat
wait 240
shot breakfast
cam past 14.5 15.48 12.5 90 0
until near 14.5 21 11.3 1.3 900
until ground
wait 60
shot landed
expect up 4
push f 40
until done 300
expect done
expect !sig dark
cam all 5 9 4 40 30
cam north 11.5 18 6 -90 30
cam round 19.5 9 11 160 0
"""
