"""AFTER YOU: the rooms of a hotel in which nobody has the size they are used to.

Marble takes cuts, and an end in it is as large as its tiles; whoever goes through
is afterwards as much larger or smaller as the two ends differ. Everybody comes and
goes at their own size. The brass frame is too low for giants. At the top of the
three steps beyond it, a smaller guest is too light for the mats (way_out). In
which order the rooms come is in links.py.
"""
import kits
from carve import Place
from kits import hotel
from kits.ways import Way
from regions import region

PASSAGE = 4                          # metres from the door of a passage to its gate
MORNING = (.026, .023, .021)         # what light there is without any lamp


def shell(w, a0, a1, h=1):
    """A stretch of passage, 3 m wide and high, h above the floor of the room."""
    c = w.c
    box = w.cells(a0, a1, -1.5, 1.5, h, h + 3)
    c.room(*box, floor="hotel_parquet", walls="hotel_sage", ceil="hotel_ceiling")
    left, right, _, _ = w.walls()
    for side in (left, right):
        c.side(*box[:5], box[2] + 1, side, "hotel_walnut")
    middle = (a0 + a1) // 2
    lamp = w.cells(middle, middle + 1, -.5, .5, h, h + 3)
    c.lamps(lamp[0], lamp[1], lamp[3], lamp[4], w.z + h + 3, "hotel_lamp")
    return box


def rib(w, a0, a1, b0=-1.5, b1=1.5, h0=1, h1=4):
    """The brass frame of an opening through a wall."""
    box = w.cells(a0, a1, b0, b1, h0, h1)
    w.c.room(*box, floor="hotel_green", walls="hotel_brass", ceil="hotel_brass")
    return box


def gate(w, a, number, on):
    """The end of a passage: an opening as large as itself; links.py says where to."""
    w.c.add("gate at=%s dir=%s p0=%d p1=@nowhere p2=0 p3=1 size=3,3,0 id=%s" % (w.point(a, 0, 2.5), w.LOOK[w.side], number, on))


def way_in(c, x, y, z, side, number=1, start=True, curtain=False):
    """Where one comes in: x, y is the middle of the opening, z the floor of the room,
    which lies one step below that of the passage. A curtain keeps what a giant could
    throw in there, out of everybody's reach, from staying there."""
    w = Way(c, x, y, z, side)
    on = "on%d" % number
    rib(w, 0, 1)
    shell(w, 1, 1 + PASSAGE)
    gate(w, 1 + PASSAGE, number, on)
    c.add("door at=%s size=%s in=%s" % (w.point(.5, 0, 1), w.size(.3, 3, 3), on))
    if curtain:
        c.add("flush at=%s size=%s" % (w.point(1.3, 0, 1), w.size(.2, 3, 3)))
    if start:
        c.add("start at=%s p0=%d p1=4" % (w.point(PASSAGE - .25, 0, 1), w.YAW[w.BACK[side]]))
    return w


def this_tall(w, both=True):
    """What the mats ask for, written over the door behind them, where one looks as one
    comes up the steps. A line at the height of a guest runs along the walls to it (the
    right one alone if the left one has its own sign), and lights up while there is one
    on the mats; the slippers say whose feet are meant."""
    c = w.c
    turn = {"n": "w", "w": "s", "s": "e", "e": "n"}
    left, right = turn[w.side], turn[turn[turn[w.side]]]
    c.fill(*w.cells(5, 6, -1.5, 1.5, 3, 4), "hotel_sage")
    look = w.LOOK[w.side]
    for h, words in ((3.6, "YOU MUST BE"), (3.24, "THIS TALL")):
        hotel.lettering(c, look, *w.at(5, 0, h), words, .375)
    c.add("trace guest %s %s %s" % (look, w.point(5, -1.4, 3.1), w.point(5, 1.4, 3.1)))
    for side, b in ((right, 1.5), (left, -1.5))[:2 if both else 1]:
        c.add("trace guest %s %s %s %s" % (w.LOOK[side], w.point(3.1, b, 2.78), w.point(4.85, b, 2.78), w.point(4.85, b, 3.1)))
    c.prop("slippers", *w.at(4.4, 0, 1.1), w.YAW[w.side])


def way_out(c, x, y, z, side, number=2, puzzle="", lock=3):
    """Where one goes on. A frame 1 m wide and 2 m high, too low for giants, with a
    curtain and, if there is a signal `puzzle`, a door that listens to it; then three
    steps and a landing, `lock` metres to the next rib, with door mats. The door
    behind these opens to whoever is at least as large as a guest, and to everybody
    who comes from the other side; there the room counts as solved. Through a longer
    landing (6) a side way can leave behind that door."""
    w = Way(c, x, y, z, side)
    on = "on%d" % number
    rib(w, 0, 1, -.5, .5, 0, 2)
    box = w.cells(1, 3, -1.5, 1.5, 0, 4)
    c.room(*box, floor="hotel_green", walls="hotel_sage", ceil="hotel_ceiling")
    shell(w, 3, 2 + lock)
    hotel.stair(c, w)
    rib(w, 2 + lock, 3 + lock)
    shell(w, 3 + lock, 3 + lock + PASSAGE)
    gate(w, 3 + lock + PASSAGE, number, on)
    if puzzle:
        c.add("logic at=1,1,1 p0=2 in=%s,solved id=open" % puzzle)
        c.add("door at=%s size=%s in=open" % (w.point(.3), w.size(.2, 1, 2)))
    c.add("flush at=%s size=%s" % (w.point(.75), w.size(.2, 1, 2)))
    # Mats from wall to wall, for those of the right size: whoever walks at an angle
    # slides along a wall. Whoever is smaller hears a dull sound and sees a mat give a
    # little. The door is open by the time one has crossed them.
    for b in (-1, 0, 1):
        c.add("plate at=%s id=guest" % w.point(4.45, b, 1))
    this_tall(w, both=lock == 3)
    c.add("trigger at=%s size=%s id=behind" % (w.point(6.4, 0, 1), w.size(1.4, 3, 3)))
    c.add("logic at=1,1,1 p0=2 in=guest,behind id=pass")
    c.add("done at=%s size=%s p1=1 id=over" % (w.point(6.4, 0, 1), w.size(1, 3, 3)))
    c.add("logic at=1,1,1 in=over p0=1 p4=1 id=solved")
    if lock > 3:
        c.add("door at=%s size=%s in=pass" % (w.point(5.4, 0, 1), w.size(.3, 3, 2)))
        c.add("door at=%s size=%s in=%s" % (w.point(2.5 + lock, 0, 1), w.size(.3, 3, 3), on))
    else:
        c.add("door at=%s size=%s in=%s,pass" % (w.point(2.5 + lock, 0, 1), w.size(.3, 3, 2), on))
    return w


def side_way(c, out, left=True, number=3):
    """A way to a room that nobody has to see, off the passage of the way out `out`,
    whose lock has to be 6 m long. It has a curtain, and a word beside it."""
    turn = {"n": "w", "w": "s", "s": "e", "e": "n"}
    side = turn[out.side] if left else turn[turn[turn[out.side]]]
    x, y, _ = out.at(6.5, -1.5 if left else 1.5)
    w = way_in(c, x, y, out.z, side, number, start=False, curtain=True)
    for h, words in ((2.9, "IF YOU"), (2.3, "LIKE")):
        px, py, pz = w.at(0, -3.9 if left else 2.1, h)
        c.write(w.LOOK[side], px, py, pz, words, .5, face="hotel")


def last_room(c, x0, y0, z0, x1, y1, z1, out, back):
    """The room at the end of a side way, with a door of the house, open from then on,
    from `out` to `back` where one came in: (x, y, z, side), the middle of its foot.
    The guest earns the room at its threshold and the reply by the lamp."""
    box = hotel.room(c, x0, y0, z0, x1, y1, z1, mood="hall", seed=1)
    middle, size = "%g,%g,%d" % ((x0 + x1) / 2, (y0 + y1) / 2, z0), "%g,%g" % (x1 - x0 - .4, y1 - y0 - .4)
    c.add("done at=%s size=%s,3 p1=1 id=over" % (middle, size))
    c.log("+x", x1, y1-1, z0+1)
    hotel.sconce(c, x1-.02, y1-2.5, z0+2.2, 180, .82)
    c.add("logic at=1,1,1 in=over p0=1 p4=1 id=solved")
    c.add("logic at=1,1,1 in=over,solved p0=2 id=back")
    for x, y, z, side in (out, back):
        c.add("pair at=%g,%g,%g dir=%s p0=7 in=back" % (x, y, z + 1, Way.LOOK[side]))
    return box


def after_you(c, w, came, z=1.1, frm=None, ev=0):
    """The small light that lives here is just leaving by the way out w when somebody
    comes into the space `came` (middle, size)."""
    at = "%g,%g,%g" % frm if frm else w.point(-1.2, 0, z)
    c.add("trigger at=%s size=%s p0=1 id=came%s" % (*came, " ev=%d" % ev if ev else ""))
    c.add("logic at=1,1,1 in=!solved id=shy")
    c.add("soul at=%s to=%s p3=2.6 p5=1 in=came while=shy" % (at, w.point(7.5, 0, 2.2)))


@region("h1_do_drop_in", "DO DROP IN")
def do_drop_in():
    """A hole as wide as the passage, and its other end above it, half as large. There
    is nothing to do but to fall, until one is too small for it."""
    c = Place("DO DROP IN", 39, 12, 12, exposure=1.35, ambient=MORNING)
    floor = 3
    box = hotel.room(c, 7, 4, floor, 22, 8, floor + 6, mood="hall", seed=2)
    beyond = hotel.room(c, 23, 4, floor, 27, 8, floor + 5, mood="hall", seed=3)
    c.pane(22, 6, floor + 1, 23, 8, floor + 3, frame="hotel_brass")
    c.add("""
pair at=15,6,3 dir=-z up=+x scale=2 p0=1
pair at=15,6,9 dir=+z up=+x scale=1 p0=1
pair at=22,5,3.5 dir=+x scale=-1 p0=2
pair at=25,4,5 dir=-y scale=1 p0=2
""")
    way_in(c, 7, 6.5, floor, "w")
    w = way_out(c, 27, 6.5, floor, "e")
    after_you(c, w, ("8,6,3", "2,4,3"))
    # The hotel has anticipated all four fittings. A pair is waiting at
    # the edge of each drop, including the step down to the mouse door.
    hotel.afternoon(c)
    hotel.window(c, "n", 11, 8, 5, 8, 3)
    for x in (11, 18):
        kits.patch(c, box, "n", x, 4, x+1, 9, "hotel_curtain")
    for x in (9, 19):
        kits.patch(c, box, "s", x, 3, x+2, 9, "hotel_curtain")
        hotel.sconce(c, x+1, 4.02, 5.62, 90)
    kits.patch(c, box, "down", 7, 4, 11, 8, "hotel_carpet")
    kits.patch(c, box, "down", 19, 4, 22, 8, "hotel_carpet")
    kits.patch(c, box, "down", 19, 4, 22, 5, "hotel_green")
    kits.patch(c, box, "s", 12, 4, 18, 7, "hotel_walnut")
    hotel.lettering(c, "-y", 15, 4, 5.32, "MIND THE STEP", .5)
    # The room number can be read across the drop. The smallest guest
    # can read it again beside the mouse door without looking up.
    kits.patch(c, box, "e", 4, floor, 8, 8, "hotel_walnut")
    kits.patch(c, box, "e", 4, floor, 6, 6, "hotel_curtain")
    hotel.lettering(c, "+x", 22, 6, 6.33, "ROOM 1/4")
    c.write("+x", 22, 5.27, 4.13, "1/4", .5, "6CF")
    for y in (4.43, 7.57):
        hotel.sconce(c, 21.98, y, 6.15, 180, .72)
    for x, size in ((19.55, 1), (20.52, 0), (21.25, -1), (21.75, -2)):
        c.prop("slippers", x, 4.52, floor, 90, f"scale={size}")
    c.prop("shoe_shine", 20.12, 7.43, floor, 245)
    c.prop("armchair", 21.22, 7.34, floor, 200)
    # The shining door is the only one here: nothing else beside it that looks like one.
    hotel.sconce(c, 21.98, 5.01, 4.62, 180, .65)
    kits.patch(c, beyond, "n", 24, 4, 26, 6, "hotel_queue")
    c.prop("slippers", 23.58, 4.48, floor, 90)
    c.prop("shoe_shine", 23.53, 7.48, floor, 315)
    hotel.invitation(c, w)
    return c, """
wait 30
shot corridor
cam fitting 20.5 6.6 4.25 -90 -29
cam warning 15 7.12 5.36 -90 0
cam quarter 10.66 6 4.58 0 4
go 8 6.5
shot door
wait 60
go 10.4 6
turn 0 -50
shot hole
go 13 6
film falls 60 12
until size -2
until ground
wait 20
shot small
turn 0 60
shot above
go 21 5
turn 0 0
shot mouse
go 23 5
until ground
expect size 0
shot back
go 25.6 6.5
cam step 26.71 6.5 4.56 0 -11
go 28.5 6.5
go 30 6.5
go 33.6 6.5
expect done
"""


@region("h2_after_you", "AFTER YOU")
def after_you_room():
    """A room cut in two by a wall with a hatch for the cat. The big door makes one
    small; behind the wall a small door makes one big again."""
    c = Place("AFTER YOU", 33, 20, 10, exposure=1.35, ambient=MORNING)
    floor = 2
    west = hotel.room(c, 7, 8, floor, 13, 16, floor + 4, mood="lounge", seed=1)
    east = hotel.room(c, 14, 8, floor, 19, 16, floor + 4, mood="lounge", seed=4)
    # The hatch, with a window over it.
    c.pane(13, 9, floor + 1, 14, 12, floor + 3, frame="hotel_brass")
    c.room(13, 10, floor, 14, 11, floor + 1, floor="hotel_green", walls="hotel_brass", ceil="hotel_brass")
    # For somebody who stays small a little longer: a hole in the skirting, and a room
    # behind it. Free: its south wall, x 15..18, y 3, z 3..4, and the floor before it.
    c.room(17, 7, floor, 18, 8, floor + 1, floor="hotel_green", walls="hotel_brass", ceil="hotel_brass")
    c.room(15, 3, floor, 18, 7, floor + 3, floor="hotel_carpet", walls="hotel_sage", ceil="hotel_ceiling")
    c.lamps(16, 5, 17, 6, floor + 3, "hotel_lamp")
    c.log("-y", 18, 3, 3)
    c.prop("stool", 15.52, 3.54, floor, 0, "scale=-1")
    c.prop("cup", 15.52, 3.54, 2.245, 45, "scale=-1")
    c.prop("tiny_door", 15.02, 4.52, floor, 0, "scale=-1")
    kits.patch(c, west, "n", 7, floor, 13, floor + 4, "hotel_walnut")
    kits.patch(c, west, "n", 8, floor, 10, floor + 4, "hotel_coarse")
    kits.patch(c, west, "n", 11, floor, 12, floor + 2, "hotel_plain")
    kits.patch(c, east, "w", 12, floor, 16, floor + 4, "hotel_walnut")
    kits.patch(c, east, "w", 12, floor, 14, floor + 4, "hotel_coarse")
    kits.patch(c, east, "w", 15, floor, 16, floor + 2, "hotel_plain")
    way_in(c, 7, 10.5, floor, "w")
    w = way_out(c, 19, 10.5, floor, "e")
    after_you(c, w, ("8,10.5,2", "2,3,4"))
    # Two trays, neither of which would dream of being served first.
    # Leave the runner and the view beneath the upper sash clear.
    for room, side, x, sign, text in ((west, "e", 13, -1, "AFTER YOU"),
                                       (east, "w", 14, 1, "NO, AFTER YOU")):
        kits.patch(c, room, side, 8, 5, 12, 6, "hotel_walnut")
        kits.patch(c, room, "down", room[0], 10, room[3], 11, "hotel_carpet")
        hotel.lettering(c, "+x" if sign < 0 else "-x", x, 10, 5.34, text, .375)
        c.prop("tea_table", x+.59*sign, 9.27, floor)
        c.prop("armchair", x+1.78*sign, 9.19, floor, 0 if sign < 0 else 180)
        c.prop("slippers", x+.36*sign, 11.44, floor, 90)
        hotel.sconce(c, x+.02*sign, 8.52, 3.61, 0 if sign > 0 else 180, .6)
    hotel.afternoon(c)
    hotel.window(c, "s", 8, 8, 3, 4, 2)
    kits.patch(c, east, "n", 16, 2, 18, 6, "hotel_curtain")
    c.prop("wooden_chair", 7.46, 15.44, floor, 308)
    c.prop("slippers", 10.51, 15.54, floor, 270)
    # Out of the way: a small guest looks along the wall for the small panel.
    c.prop("wooden_chair", 18.44, 15.34, floor, 218)
    c.prop("cup", 18.44, 15.34, 2.47, 0)
    c.prop("tiny_door", 16.65, 6.98, floor, 270, "scale=-2")
    hotel.invitation(c, w)
    return c, """
wait 30
cam tea 9.1 10.5 3.52 0 0
cam reply 17.7 10.6 3.5 180 4
cam aside 16.5 5.75 2.97 -90 2
go 7.7 10.5
turn 25 0
shot door
go 10 11.6
aim 9 16 4
fire 0
aim 11.5 16 3
fire 1
expect linked
turn 90 0
wait 20
shot gate
go 9 15
slide 9 16.6
until ground
expect size -1
wait 20
shot small
go 11.4 12
go 12.4 10.5
turn 0 0
shot under
go 16 10.5
go 17 12.4
turn 150 8
shot behind
aim 14 13 4
fire 0
aim 14 15.5 3
fire 1
expect linked
go 15 15.5
slide 13.6 15.5
until ground
expect size 0
shot back
go 17.6 10.5
go 20.5 10.5
go 22 10.5
go 25.6 10.5
expect done
"""


@region("h3_excess_baggage", "EXCESS BAGGAGE")
def excess_baggage():
    """A door mat for giants, and a door behind it that no giant fits through. But a
    suitcase grows with whoever carries it."""
    c = Place("EXCESS BAGGAGE", 31, 19, 11, exposure=1.19, ambient=MORNING)
    floor = 2
    box = hotel.room(c, 7, 8, floor, 17, 15, floor + 5, mood="lobby", seed=2)
    kits.patch(c, box, "n", 7, floor, 17, floor + 5, "hotel_walnut")
    kits.patch(c, box, "n", 8, floor, 10, floor + 4, "hotel_coarse")
    kits.patch(c, box, "n", 15, floor, 16, floor + 2, "hotel_plain")
    hotel.afternoon(c)
    hotel.window(c, "s", 10, 8, floor + 1, 5, 3)
    c.add("""
box at=8.4,9.1,2.1
plate at=13.2,11.5,2 scale=1 id=mat ev=10
trace mat -z 14.4,11.5,2 17,11.5,2
""")
    way_in(c, 7, 11.5, floor, "w", curtain=True)
    w = way_out(c, 17, 11.5, floor, "e", puzzle="mat")
    after_you(c, w, ("8,11.5,2", "2,3,4"))
    # The porter's luggage is strapped to the cart. Only the guest's
    # trunk stands loose, on the same green marble as the weighing mat.
    kits.patch(c, box, "n", 11, 2, 14, 6, "hotel_curtain")
    kits.patch(c, box, "s", 7, floor, 9, floor+2, "hotel_sage")
    kits.patch(c, box, "w", 8, floor, 10, floor+2, "hotel_sage")
    kits.patch(c, box, "down", 7, 8, 10, 10, "hotel_green")
    kits.patch(c, box, "down", 11, 10, 15, 13, "hotel_green")
    kits.patch(c, box, "e", 10, 2, 13, 7, "hotel_walnut")
    kits.patch(c, box, "e", 12, 4, 14, 6, "hotel_porter")
    hotel.lettering(c, "+y", 12.5, 15, 6.26, "EXCESS BAGGAGE")
    c.prop("luggage_cart", 12.5, 14.18, floor, 270, "scale=1")
    c.prop("slippers", 16.49, 14.43, floor, 292)
    c.prop("wooden_chair", 16.58, 8.55, floor, 134)
    # Only a giant can see the tiny bell tucked beside the hat.
    c.prop("luggage_rack", 16.98, 9.38, 3.62, 180)
    c.prop("service_bell", 16.79, 9.37, 4.4, 180, "scale=-2")
    hotel.sconce(c, 16.98, 14.45, 4.14, 180)
    hotel.sconce(c, 7.02, 9.14, 3.62, 0, 1.2)
    # Catch both brass corners that face the arriving guest.
    c.add("glow 8.98 9.78 3.46 5.7 4.6 2.64")
    hotel.invitation(c, w, -1)
    return c, """
wait 30
cam allowance 12.04 9.12 3.69 86 8
cam baggage 7.18 11.5 4.51 309 -24
cam left 15.81 9.4 5.14 0 -33
go 7.7 11.5
turn 10 0
shot door
# on the mat: nothing
go 13 11.5
wait 20
expect !sig mat
go 10.4 12
aim 9 15 4
fire 0
aim 15.5 15 3
fire 1
expect linked
go 9.4 10
aim 8.4 9.1 2.4
use
expect holding
go 15.4 11.6
turn 90 0
shot carry
go 15.5 14
slide 15.5 16.4
until ground
expect size 1
expect holding
turn 300 -10
wait 20
shot giant
go 9.6 11.5
aim 13.2 11.5 2.6
shot mat
use
wait 60
expect sig mat
turn 0 -5
shot pressed
go 9 13
slide 9 16.5
until ground
expect size 0
go 14 13.2
turn 220 0
shot trunk
go 15.8 12.6
go 16.2 11.5
go 18.5 11.5
go 20 11.5
go 23.6 11.5
expect done
"""


@region("h4_long_hall", "THE LONG HALL")
def long_hall():
    """A bell push, and a door that stays open for as long as it rings, six seconds, at
    the end of a hall for which one needs seven. A giant needs four at his ease, and
    the hotel makes him small again at its end."""
    c = Place("THE LONG HALL", 53, 18, 11, exposure=1.35, ambient=MORNING)
    floor = 2
    bay = hotel.room(c, 7, 8, floor, 12, 14, floor + 5, mood="lobby", seed=2)
    hall = hotel.room(c, 12, 9, floor, 35, 12, floor + 5, mood="corridor", seed=1)
    hotel.room(c, 37, 8, floor, 40, 13, floor + 4, mood="hall", seed=1)
    kits.patch(c, hall, "down", 12, 9, 35, 12, "hotel_carpet")
    kits.patch(c, bay, "n", 7, floor, 12, floor + 5, "hotel_walnut")
    kits.patch(c, bay, "n", 8, floor, 10, floor + 4, "hotel_coarse")
    kits.patch(c, bay, "w", 12, floor, 14, floor + 3, "hotel_walnut")
    kits.patch(c, bay, "w", 13, floor, 14, floor + 2, "hotel_plain")
    c.add("""
pedestal at=7.5,12.35,2 p0=360 id=ring
pair at=35,10.5,4 dir=+x scale=1 p0=1
pair at=37,10.5,3 dir=-x p0=1
trigger at=38,10.5,2 size=1.6,3,3 ev=10
trace ring -z 7.8,12.35,2 11.7,12.35,2 11.7,11.6,2 35,11.6,2
""")
    way_in(c, 7, 10.5, floor, "w")
    w = way_out(c, 40, 10.5, floor, "e", puzzle="ring")
    after_you(c, w, ("8,10.5,2", "2,3,4"), frm=(33, 10.5, 3.6))
    # The pendulums mark the distance. A giant is tall enough to see a
    # much smaller, equally punctual clock on top of the last one.
    kits.patch(c, hall, "s", 12, 2, 35, 7, "hotel_walnut")
    for x in range(14, 35, 5):
        kits.patch(c, hall, "s", x-1, 2, min(x+1, 35), 6, "hotel_curtain")
        kits.patch(c, hall, "n", x-1, 2, min(x+1, 35), 7, "hotel_green")
        c.prop("grandfather_clock", x, 9.48, floor, 122)
        hotel.sconce(c, x, 11.98, 4.74, 270, .7)
    c.prop("grandfather_clock", 34, 9.48, 4.24, 122, "scale=-2")
    # A pool of light on the bell, just clear of the smaller marble panel.
    hotel.sconce(c, 7.02, 12.35, 3.84, 0, .71)
    c.prop("slippers", 7.46, 8.5, floor, 35)
    c.prop("stool", 10.47, 13.59, floor)
    c.prop("cup", 10.47, 13.59, 2.49)
    c.prop("wooden_chair", 38, 8.54, floor, 80)
    hotel.lettering(c, "+y", 9.5, 14, 6.29, "TAKE YOUR TIME", .4375)
    kits.patch(c, bay, "s", 7, 2, 12, 7, "hotel_walnut")
    # The trigger tests the edge of the body. Allow for the giant's .6 m
    # half-width so running down the middle never counts as stopping to read.
    c.log("-y", 11, 8, 3, reach=1.4)
    hotel.invitation(c, w)
    return c, """
wait 30
cam pause 9.5 11 3.5 -90 0
cam bell 10.8 10.51 3.48 145 -7
cam second 33.35 11.3 5.14 -72 -20
go 7.8 10.5
turn 0 0
shot door
# large first
go 9 11.4
aim 9 14 4
fire 0
aim 7 13.5 3
fire 1
expect linked
go 8 13.5
slide 6.5 13.5
until ground
expect size 1
go 9.6 10.6
turn 5 -8
shot giant
aim 7.5 12.35 3
use
expect sig ring
turn 0 0
go 24 10.5
shot run
go 34 10.5
slide 36.5 10.5
until ground
expect size 0
expect sig ring
shot vestibule
slide 41.5 10.5
go 43 10.5
go 46.6 10.5
expect done
"""


@region("h5_stairwell", "THE STAIRWELL")
def stairwell():
    """A stair that stops four metres up, and a gallery at six. Whoever falls into a
    small hole and comes out of one twice as large flies twice as high."""
    c = Place("THE STAIRWELL", 23, 35, 17, exposure=1.35, ambient=MORNING)
    floor, board, gallery, roof = 2, 6, 8, 14
    box = hotel.room(c, 7, 8, floor, 19, 16, roof, mood="lobby", seed=2)
    c.fill(16, 8, floor, 19, 16, gallery, "hotel_walnut")
    c.side(16, 8, gallery, 19, 16, roof, "down", "hotel_parquet")
    # The service stair, in the wall, as wide as a guest: west, round a landing with a
    # lamp, and back over one's own head on to the board. Two treads between every two
    # floors make it a stair that is walked; as four blocks to jump on, round corners
    # where all wallpaper is alike, it cost newcomers more than the puzzle.
    steps = ((6, 15, floor), (5, 15, floor), (4, 15, floor + 1), (3, 15, floor + 2), (3, 14, floor + 2), (3, 13, floor + 2),
             (4, 13, floor + 2), (5, 13, floor + 3), (6, 13, board))
    for x, y, z in steps:
        # A guest on the treads of a cell still has their head in the one before.
        high = z + 4 if x in (4, 5) else z + 3
        c.room(x, y, z, x + 1, y + 1, high, floor="hotel_carpet", walls="hotel_wallpaper", ceil="hotel_ceiling")
    for x, y, z, side in ((4, 15, 2, "+x"), (3, 15, 3, "+x"), (5, 13, 4, "-x"), (6, 13, 5, "-x")):
        c.paint(x, y, z, x+1, y+1, z+1, side, "hotel_brass")
        # The riser is at the far side of the cell before it.
        edge, back = (x + 1, 1) if side == "+x" else (x, -1)
        for i in (1, 2):
            deep = 1 - i / 3
            at = "%.5f,%g,%.5f" % (edge + back * deep / 2, y + .5, z + i / 3)
            c.add("lift at=%s size=%.5f,1,0 to=%s in=never" % (at, deep, at))
    c.side(3, 13, floor + 2, 4, 16, floor + 5, "w", "hotel_walnut")
    c.side(3, 13, floor + 4, 4, 16, floor + 5, "w", "hotel_wallpaper")
    hotel.sconce(c, 3.02, 14.5, floor + 3.6, 0)
    for x, y, z in ((5.5, 15.5, 4.4), (3.6, 14.5, 6.2), (5.5, 13.5, 7.6)):
        c.add("glow %g %g %g 1.2 .9 .5" % (x, y, z))
    c.fill(7, 13, board - 1, 11, 14, board, "hotel_walnut")
    c.paint(7, 13, board - 1, 11, 14, board, "+z", "hotel_carpet")
    # A field of small tiles below the board, a large one at the foot of the gallery.
    c.side(8, 10, floor, 11, 13, board, "down", "hotel_plain")
    c.side(12, 10, floor, 16, 14, board, "down", "hotel_coarse")
    # Whoever drifts south in the flight, and not east: a loge in the south wall. Free:
    # its south wall, x 13..16, y 6, z 9..10, and its floor.
    c.room(13, 6, gallery, 16, 8, gallery + 4, floor="hotel_parquet", walls="hotel_sage", ceil="hotel_ceiling")
    c.lamps(14, 6, 15, 7, gallery + 4, "hotel_lamp")
    c.prop("stool", 14.5, 6.48, gallery, 0, "scale=1")
    c.keep("keep_key", 14.5, 6.48, gallery+.98, 90)
    c.prop("slippers", 13.6, 6.52, gallery, 90, "scale=-2")
    hotel.lettering(c, "-y", 14.5, 6, 10.6, "SPARE KEY", .375)
    # The door that makes giants into guests again, and the lobby behind it.
    hotel.room(c, 15, 18, gallery, 20, 22, gallery + 4, mood="hall", seed=1)
    c.add("""
pair at=17.5,16,10 dir=+y scale=1 p0=1
pair at=17.5,18,9 dir=-y p0=1
trigger at=17.5,12,8 size=2.6,7.6,3 ev=11
""")
    way_in(c, 7, 9.5, floor, "w")
    w = way_out(c, 17.5, 22, gallery, "n")
    # A stair of little private doors climbs the face of the sheer gallery.
    # At the top, a pair of giant slippers has arrived before the guest.
    hotel.afternoon(c)
    hotel.window(c, "e", 19, 9, 9, 6, 4)
    for i in range(3):
        y, z = 14-2*i, floor+2*i
        c.paint(16, y-1, z, 17, y+1, z+2, "-x", "hotel_curtain")
        c.prop("tiny_door", 15.98, y, z, 180, "scale=1")
        hotel.lettering(c, "+x", 16, y, z+1.63, str(i+1))
        hotel.sconce(c, 15.98, y+.77, z+1.27, 180, .56)
    kits.patch(c, box, "n", 10, 4, 12, 6, "hotel_umbrella")
    kits.patch(c, box, "down", 7, 15, 11, 16, "hotel_carpet")
    kits.patch(c, box, "w", 14, floor, 15, board, "hotel_curtain")
    kits.patch(c, box, "w", 14, 5, 16, board, "hotel_walnut")
    hotel.lettering(c, "-x", 7, 15, 5.34, "STAIRS")
    c.prop("pointing_hand", 7.02, 14.47, 2.96, 0)
    c.prop("slippers", 9.62, 9.6, floor, 75)
    c.prop("wooden_chair", 15.38, 8.55, floor, 132)
    c.prop("suitcase", 7.54, 14.38, floor, 25)
    c.prop("slippers", 10.59, 13.53, board, 10)
    c.prop("slippers", 16.63, 14.9, gallery, 90, "scale=1")
    c.prop("suitcase", 15.54, 18.55, gallery, 60)
    c.add("glow 9.25 13.35 7.95 2.44 1.76 .91")
    hotel.sconce(c, 7.02, 14.4, 3.62, 0)
    hotel.invitation(c, w)
    return c, """
wait 30
cam steps 10.6 12.77 4.1 0 9
cam service 12 15.4 3.56 180 6
cam treads 6.6 15.5 3.6 180 -8
cam turn 3.4 13.5 5.6 0 -4
cam spare 14.5 8.15 10.46 270 -24
go 7.8 9.5
turn 20 12
shot door
go 11.4 9.4
turn 90 -20
aim 9.5 12 2
fire 0
aim 14 12 2
fire 1
expect linked
turn 160 10
shot board
go 11.4 15.5
go 8 15.5
go 6.4 15.5
shot stair
go 3.5 15.5
go 3.5 13.5
shot landing
go 8.9 13.5
turn 0 -30
shot down
go 9.4 13.4
turn 0 -50
film flies 120 24
push r 14
until size 1
steer 17.4 12
expect near 17 12 8 2
turn 80 0
shot gallery
go 17.5 13.5
slide 17.5 17
until ground
expect size 0
shot lobby
go 17.5 20.6
go 17.5 23.5
go 17.5 25
go 17.5 28.6
expect done
"""


@region("h6_winter_garden", "THE WINTER GARDEN")
def winter_garden():
    """The way out stands in a glass house, with an ordinary panel beside it. Above a
    giant's eyes the glass is a trellis. One need not get over it, one only has to see
    over it: the door that makes one small again can let one out inside."""
    c = Place("THE WINTER GARDEN", 34, 20, 12, exposure=1.16, ambient=MORNING)
    floor, glass, roof = 2, 5, 8
    box = hotel.room(c, 7, 8, floor, 17, 15, roof, mood="lounge", seed=3)
    kits.patch(c, box, "n", 7, floor, 12, roof, "hotel_walnut")
    kits.patch(c, box, "n", 8, floor, 10, floor + 4, "hotel_coarse")
    kits.patch(c, box, "n", 11, floor, 12, floor + 2, "hotel_plain")
    kits.patch(c, box, "e", 9, floor, 14, roof, "hotel_walnut")
    kits.patch(c, box, "e", 12, floor, 13, floor + 2, "hotel_plain")
    hotel.afternoon(c)
    hotel.window(c, "s", 8, 8, floor + 1, 8, 4)
    # The glass house, and a tub for a palm before it.
    for x0, y0, x1, y1 in ((12, 9, 13, 14), (13, 9, 17, 10), (13, 13, 17, 14)):
        c.pane(x0, y0, floor, x1, y1, glass, frame="hotel_brass")
        c.fill(x0, y0, glass, x1, y1, roof, "|")
    kits.patch(c, box, "down", 13, 10, 17, 13, "hotel_green")
    c.fill(9, 11, floor, 11, 13, floor + 2, "hotel_green")
    # Its cover makes it 2.35 m high: a giant jumps 2.46, and a guest who leaps from the
    # step of the door only gets to 2.23.
    c.add("lift at=10,12,4.35 size=2,2,.35 to=10,12,4.36 in=never")
    c.add("trigger at=15,11.5,2 size=3.6,2.8,3 ev=10")
    way_in(c, 7, 9.5, floor, "w")
    w = way_out(c, 17, 11.5, floor, "e", lock=6)
    side_way(c, w)
    after_you(c, w, ("8,9.5,2", "2,3,4"))
    # Inside the glass the guest of honour has its own chair and tea.
    # Leave the centre of the planter free for two very large feet.
    c.prop("armchair", 14.1, 10.58, floor, 104)
    c.prop("plant", 14.06, 10.67, floor+.49, 30)
    c.prop("tea_table", 14.03, 11.77, floor)
    c.prop("chandelier", 14.5, 11.44, roof)
    c.add("glow 14.5 11.47 6.86 4.8 3.4 1.77")
    c.prop("plant", 9.36, 12.64, floor+2.35)
    c.prop("watering_can", 10.58, 12.73, floor+2.35, 158, "scale=-1")
    c.prop("plant", 7.57, 14.51, floor, 30)
    c.prop("slippers", 10.47, 14.6, floor, 270)
    c.prop("wooden_chair", 7.59, 12.61, floor, 342)
    c.prop("slippers", 16.57, 12.72, floor, 180)
    kits.patch(c, box, "n", 12, 2, 17, 7, "hotel_curtain")
    kits.patch(c, box, "n", 8, 6, 12, 7, "hotel_walnut")
    hotel.lettering(c, "+y", 10, 15, 6.3, "RESERVED")
    hotel.invitation(c, w)
    return c, """
wait 30
cam guest 15.64 12.56 3.21 225 -13
cam gardener 10.1 11.47 6.33 95 -58
go 7.8 9.5
turn 14 0
shot door
go 10.6 9.2
turn 40 -4
shot glass
go 8 11
aim 9 15 4
fire 1
go 8.4 13.6
aim 11.5 15 3
fire 0
expect linked
go 11.5 13.6
slide 11.5 16
until ground
expect size 1
go 8.2 13.8
go 8.2 10
turn 45 -10
shot giant
hop 0 10 12
until ground
go 10 12
expect near 10 12 4.35 .5
turn 0 -30
wait 20
shot tub
aim 17 12.5 3
fire 0
expect linked
wait 20
turn 120 -20
shot gate
go 8 11
go 8 13.6
turn 65 -5
shot model
go 9 14.2
slide 9 16.5
until ground
expect size 0
expect near 16 12.5 2 1
turn 180 5
shot inside
go 15 11.5
go 18.5 11.5
go 20 11.5
go 23.6 11.5
expect done
"""


@region("h7_under_glass", "UNDER GLASS")
def under_glass():
    """A mirror eight metres high leads into the glass case in the middle of the room,
    where a trunk stands that would fit into a waistcoat pocket. The mirror makes an
    eighth of everybody, and there are no eighths: one has to be larger first."""
    c = Place("UNDER GLASS", 35, 25, 13, exposure=1.16, ambient=MORNING)
    floor, roof = 2, 10
    box = hotel.room(c, 7, 8, floor, 19, 18, roof, mood="lobby", seed=4)
    kits.patch(c, box, "s", 7, floor, 19, roof, "hotel_walnut")
    kits.patch(c, box, "s", 8, floor, 10, floor + 4, "hotel_coarse")
    kits.patch(c, box, "s", 12, floor, 13, floor + 2, "hotel_plain")
    kits.patch(c, box, "e", 9, floor, 15, roof, "hotel_walnut")
    hotel.afternoon(c)
    hotel.window(c, "n", 9, 18, floor + 1, 8, 6)
    # The case: a plinth, a space of 2 x 1 x 1 m behind glass, and at its back the
    # mirror's other end.
    c.fill(10, 10, floor, 14, 13, floor + 1, "hotel_walnut")
    c.pane(10, 10, floor + 1, 14, 13, floor + 3, frame="hotel_walnut")
    c.fill(11, 11, floor + 1, 13, 12, floor + 2, ".")
    c.side(11, 11, floor + 1, 13, 12, floor + 2, "down", "hotel_green")
    c.fill(13, 11, floor + 1, 14, 12, floor + 2, "hotel_green")
    c.add("""
pair at=19,12,6 dir=+x scale=2 p0=1
pair at=13,11.5,3.5 dir=+x scale=-1 p0=1
box at=11.5,11.6,3 scale=-2 p1=20
trigger at=12,11.5,3 size=2,1,1 ev=10
plate at=15.5,16.5,2 scale=1 id=scale ev=11
trace scale -z 16.6,16.5,2 19,16.5,2
""")
    way_in(c, 7, 11.5, floor, "w", curtain=True)
    w = way_out(c, 19, 16.5, floor, "e", puzzle="scale", lock=6)
    side_way(c, w)
    after_you(c, w, ("8,11.5,2", "2,3,4"))
    # The lost-property museum is a better fit on the inside. Its attendant
    # has gone for a moment, leaving a cup in the chair and a rope to mind it.
    for y in (9, 14):
        kits.patch(c, box, "e", y, floor, y+1, roof, "hotel_curtain")
    kits.patch(c, box, "down", 14, 10, 19, 14, "hotel_carpet")
    kits.patch(c, box, "s", 10, 4, 12, 6, "hotel_queue")
    c.prop("rope_barrier", 9.72, 11.5, floor)
    for x in (11, 13):
        c.prop("rope_barrier", x, 13.31, floor, 90)
    hotel.lettering(c, "+x", 10, 11.5, 2.17, "LOST")
    c.prop("rope_barrier", 11.57, 11.22, 3, 90, "scale=-2")
    c.prop("wooden_chair", 11.15, 11.76, 3, 345, "scale=-2")
    c.prop("cup", 11.15, 11.76, 3.1175, 15, "scale=-2")
    c.write_floor("-x", 11.86, 11.25, 3, "FOUND", .1875, face="hotel")
    c.prop("chandelier", 12, 11.5, roof, 0, "scale=1")
    c.add("glow 12 11.5 7.9 9.7 6.54 3.38")
    c.prop("slippers", 10.46, 8.47, floor, 90)
    c.prop("wooden_chair", 13.59, 8.51, floor, 105)
    c.prop("armchair", 18.45, 14.67, floor, 193)
    c.prop("suitcase", 18.48, 9.52, floor, 163)
    hotel.invitation(c, w)
    return c, """
wait 30
cam plinth 7.71 11.5 3.51 0 -6
cam archivist 11.93 11.46 3.38 184 -18
go 7.8 11.5
turn 10 5
shot door
go 9.4 11.5
turn 0 -5
shot case
# the great mirror does not take a guest
go 9 9
go 16 9
go 17.5 12
turn 0 0
push f 60
expect near 18.6 12 2 .6
expect size 0
wait 20
# so: large first
go 16 9.2
go 14.2 9.3
aim 12.5 8 3
fire 0
go 11 9.4
aim 9 8 4
fire 1
expect linked
go 12.5 9.3
slide 12.5 6.6
until ground
expect size 1
turn 45 -15
wait 20
shot giant
go 15.6 9.4
go 16 12
turn 0 0
shot mirror
slide 20 12
until ground
expect size -2
turn 200 20
wait 30
shot case
turn 200 60
shot sky
go 11.95 11.6
aim 11.5 11.6 3.09
use
expect holding
go 12.1 11.5
turn 0 0
shot back
slide 14 11.5
until ground
expect size 1
expect holding
go 16.4 12.6
turn 110 -10
shot trunk
go 15.8 14
aim 15.5 16.5 3
use
wait 60
expect sig scale
shot scale
go 16 9.4
go 9.3 9.4
turn 270 0
slide 9 6.5
until ground
expect size 0
go 15 9.3
go 17.5 14
go 17.8 16.5
go 20.5 16.5
go 22 16.5
go 25.6 16.5
expect done
"""


@region("h8_high_gallery", "THE HIGH GALLERY")
def high_gallery():
    """Three metres of stair, and a gallery at five. There is nothing one could come
    out of larger than one is; but one can fall as a half and come out as oneself. The
    only door up there that makes a half of anybody is a mouse's, on the landing."""
    c = Place("THE HIGH GALLERY", 23, 31, 14, exposure=1.35, ambient=MORNING)
    floor, landing, gallery, roof = 2, 5, 7, 11
    box = hotel.room(c, 7, 8, floor, 20, 16, roof, mood="lobby", seed=5)
    for y, high in ((8, 1), (9, 2), (10, 3)):
        end = y + 1 if high < 3 else 16
        c.fill(7, y, floor, 9, end, floor + high, "hotel_walnut")
        c.paint(7, y, floor, 9, end, floor + high, "+z", "hotel_parquet")
    c.fill(17, 8, floor, 20, 16, gallery, "hotel_walnut")
    c.paint(17, 8, floor, 20, 16, gallery, "+z", "hotel_carpet")
    # The mouse door and the tiles under the edge, with a block beside them that stops
    # whoever steps off too fast; the ordinary panel and the field
    # at the foot of the gallery.
    kits.patch(c, box, "w", 11, landing, 15, landing + 2, "hotel_walnut")
    kits.patch(c, box, "w", 13, landing, 14, landing + 1, "hotel_fine")
    kits.patch(c, box, "down", 9, 12, 10, 14, "hotel_fine")
    c.fill(10, 12, floor, 11, 14, floor + 2, "hotel_walnut")
    kits.patch(c, box, "n", 11, floor, 15, floor + 3, "hotel_walnut")
    kits.patch(c, box, "n", 12, floor, 13, floor + 2, "hotel_plain")
    kits.patch(c, box, "down", 14, 11, 17, 14, "hotel_plain")
    hotel.afternoon(c)
    hotel.window(c, "e", 20, 9, gallery + 1, 5, 2)
    c.add("trigger at=18.5,12,7 size=2.6,7.6,3 ev=11")
    way_in(c, 12.5, 8, floor, "s")
    w = way_out(c, 18.5, 16, gallery, "n", lock=6)
    side_way(c, w)
    after_you(c, w, ("12.5,9,2", "3,2,4"))
    # The same exhibition in two sizes. Only the small visitor can see
    # the little original hanging askew in the slot they drop through.
    for i in range(4):
        y, z = 13 - 2*(i % 2), 4 + 2*(i // 2)
        c.add(f"decal +x {312+i} 17 {y} {z} scale=2")
    c.add("decal +x 317 10 13 3.07 scale=1")
    c.add("glow 9.43 13 3.56 .93 .66 .32")
    for y in (9, 14):
        c.paint(17, y, floor, 18, y+1, gallery, "-x", "hotel_curtain")
        hotel.sconce(c, 16.98, y+.5, 4.78, 180)
    for x in (10, 14):
        kits.patch(c, box, "n", x, 4, x+2, 6, "hotel_porter" if x == 10 else "hotel_umbrella")
        hotel.sconce(c, x+1, 15.98, 6.21, 270, .65)
    kits.patch(c, box, "down", 11, 11, 14, 14, "hotel_carpet")
    c.prop("slippers", 13.51, 15.53, floor, 280)
    c.prop("wooden_chair", 16.44, 14.59, floor, 221)
    c.prop("stool", 9.47, 14.51, floor)
    c.prop("slippers", 7.38, 12.54, landing, 23)
    c.prop("rope_barrier", 7.94, 15.62, landing, 90)
    c.prop("armchair", 19.32, 8.76, gallery, 134)
    c.prop("tea_table", 19.41, 10, gallery, 20)
    hotel.invitation(c, w)
    return c, """
wait 30
cam patrons 9.42 12.54 5.84 0 -8
cam original 9.02 13 3.07 0 0
go 12.5 8.6
turn 122 12
shot door
turn 48 25
shot high
go 10.6 9
go 9.6 8.5
leap 8.2 8.5
until ground
leap 8.2 9.5
until ground
leap 8.2 10.6
until ground
expect near 8 11 5 1.2
go 8.2 12.6
aim 7 13.5 5.5
fire 0
aim 12.5 16 3
fire 1
expect linked
turn 330 -25
shot landing
go 8.4 11.6
push f 30
go 12.5 14.6
slide 12.5 17.4
until ground
expect size -1
turn 0 0
shot small
go 8.88 13
aim 9.4 13 2
fire 0
aim 15.5 12.5 2
fire 1
expect linked
turn 0 -60
shot tower
film flies 120 24
push f 20
until size 0
steer 18.4 12.5
expect near 18.4 12.5 7 1.4
expect size 0
turn 80 0
shot gallery
go 18.5 14
go 18.5 17.5
go 18.5 19
go 18.5 22.6
expect done
"""


@region("h9_long_way_round", "THE LONG WAY ROUND")
def long_way_round():
    """The second room once more, with one thing taken away. Through the wall one can
    only arrive as a half; but the hatch, which looks like the way in, is the way back,
    and whoever comes home as a half fits through the mouse door, which doubles."""
    c = Place("THE LONG WAY ROUND", 34, 20, 11, exposure=1.35, ambient=MORNING)
    floor, roof = 2, 8
    front = hotel.room(c, 7, 8, floor, 15, 16, roof, mood="hall", seed=1)
    back = hotel.room(c, 16, 8, floor, 20, 16, floor + 4, mood="lobby", seed=2)
    kits.patch(c, front, "n", 7, floor, 15, roof - 1, "hotel_walnut")
    kits.patch(c, front, "n", 8, floor, 10, floor + 4, "hotel_coarse")
    kits.patch(c, front, "n", 12, floor, 13, floor + 1, "hotel_fine")
    kits.patch(c, back, "e", 12, floor, 15, floor + 3, "hotel_walnut")
    kits.patch(c, back, "e", 13, floor, 14, floor + 2, "hotel_plain")
    # The hatch, and a trellis for the eyes.
    c.room(15, 9, floor, 16, 10, floor + 1, floor="hotel_green", walls="hotel_brass", ceil="hotel_brass")
    c.room(15, 12, floor + 1, 16, 15, floor + 3, floor="hotel_brass", walls="hotel_brass", ceil="hotel_brass")
    c.fill(15, 12, floor + 1, 16, 15, floor + 3, "|")
    # For whoever makes a giant of themselves here, which nobody has to,
    # a private request for quiet and a queue of bells waiting to make it.
    c.room(9, 5, floor + 2, 12, 8, roof, floor="hotel_carpet", walls="hotel_sage", ceil="hotel_ceiling")
    c.lamps(10, 6, 11, 7, roof, "hotel_lamp")
    c.paint(9, 4, 4, 12, 5, 7, "+y", "hotel_walnut")
    hotel.lettering(c, "-y", 10.5, 5, 6.37, "PLEASE RING", .375)
    hotel.lettering(c, "-y", 10.5, 5, 5.95, "FOR SILENCE", .375)
    c.prop("stool", 10.5, 5.76, 4, 0, "scale=1")
    c.prop("service_bell", 10.5, 5.76, 4.98, 90, "scale=1")
    for i in range(3):
        c.prop("service_bell", 9.55, 6.1+.55*i, 4, 270, f"scale={-i}")
    c.prop("rope_barrier", 9.95, 6.77, 4, 0, "scale=-1")
    c.add("trigger at=18,12,2 size=3.8,7.6,3 ev=10")
    way_in(c, 7, 9.5, floor, "w")
    w = way_out(c, 20, 9.5, floor, "e")
    after_you(c, w, ("8,9.5,2", "2,3,4"))
    # Echo the service hatch in AFTER YOU. This time the red runner
    # continues right through the hatch from the other side.
    hotel.afternoon(c)
    hotel.window(c, "w", 7, 11, 4, 4, 3)
    for room in (front, back):
        kits.patch(c, room, "down", room[0], 9, room[3], 10, "hotel_carpet")
    c.paint(15, 9, 1, 16, 10, 2, "+z", "hotel_carpet")
    kits.patch(c, front, "e", 8, 3, 12, 6, "hotel_walnut")
    hotel.lettering(c, "+x", 15, 10, 4.28, "PLEASE EXCUSE", .375)
    hotel.lettering(c, "+x", 15, 10, 3.77, "THIS NOTICE", .375)
    hotel.sconce(c, 14.98, 11.43, 3.15, 180)
    hotel.sconce(c, 16.02, 8.55, 3.23, 0)
    c.prop("breakfast_trolley", 7.62, 13.1, floor, 0)
    c.prop("slippers", 14.67, 8.58, floor, 90, "scale=-1")
    c.prop("armchair", 7.55, 15.25, floor, 321)
    c.prop("slippers", 11.61, 15.59, floor, 237)
    c.prop("cup", 13.34, 15.57, floor)
    c.prop("wooden_chair", 19.56, 14.64, floor, 211)
    c.prop("shoe_shine", 16.5, 15.5, floor, 300)
    kits.patch(c, back, "s", 16, 2, 20, 5, "hotel_curtain")
    hotel.invitation(c, w)
    return c, """
wait 30
cam quiet 10.5 8.26 6.73 270 -21
cam notice 11 10 3.55 0 5
go 7.8 9.5
turn 25 0
shot door
go 12.4 13.6
turn 0 0
shot trellis
aim 20 13.5 3
fire 0
aim 9 16 4
fire 1
expect linked
turn 125 5
wait 20
shot gates
go 9 14.4
slide 9 17.4
until ground
expect size -1
go 18.4 11
turn 270 5
cam step 19.05 9.5 2.8 0 5
cam mats 22.82 8.54 3.76 19 -12
# a half is too light for the mats beyond the steps. Back through the hatch.
go 17.4 9.5
turn 180 0
shot hatch
go 13 9.5
go 12.5 13.4
aim 12.5 16 2.5
wait 20
fire 1
expect linked
turn 100 0
wait 20
shot mouse
go 12.5 15
slide 12.5 17
until ground
expect size 0
expect near 19 13.5 2 1
go 18 11
go 18.6 9.5
turn 0 0
shot after
go 21.5 9.5
go 23 9.5
go 26.6 9.5
expect done
"""


@region("h10_i_insist", "I INSIST")
def i_insist():
    """The door opens for a giant, who does not fit through it. But his hand does, with
    the suitcase in it: he holds the door for the suitcase, then it for him."""
    c = Place("I INSIST", 28, 26, 11, exposure=1.35, ambient=MORNING)
    floor = 2
    box = hotel.room(c, 7, 8, floor, 19, 16, floor + 6, mood="lobby", seed=3)
    # Where one grows. The curtain takes away every suitcase that wants to come along.
    alcove = hotel.room(c, 7, 17, floor, 12, 22, floor + 5, mood="hall", seed=1)
    kits.patch(c, alcove, "n", 7, floor, 12, floor + 5, "hotel_walnut")
    kits.patch(c, alcove, "n", 8, floor, 10, floor + 4, "hotel_coarse")
    kits.patch(c, alcove, "e", 17, floor, 20, floor + 3, "hotel_walnut")
    kits.patch(c, alcove, "e", 18, floor, 19, floor + 2, "hotel_plain")
    rib(Way(c, 9.5, 16, floor, "n"), 0, 1, -1.5, 1.5, 0, 5)
    # The door, half a metre too low for a giant, a window beside it, and the small mat
    # behind it, as far in as his hand gets.
    rib(Way(c, 19, 12, floor, "e"), 0, 1, -1, 1, 0, 3)
    c.pane(19, 14, floor + 1, 20, 15, floor + 3, frame="hotel_brass")
    last_room(c, 20, 10, floor, 26, 15, floor + 4, (24.5, 15, floor, "n"), (15.5, 8, floor, "s"))
    c.add("""
flush at=9.5,16.5,2 size=3,.2,5
box at=9.3,14.2,2.1
plate at=17.9,12,2 scale=1 id=large ev=10
plate at=20.5,12.4,2 id=small ev=11
logic at=1,1,1 in=large,small,solved p0=2 id=open
door at=19.2,12,2 size=.2,2,3 in=open
trace small -z 20.5,11.7,2 20.5,11.2,2 19,11.2,2 18.8,11.2,2
""")
    way_in(c, 7, 10.5, floor, "w")
    # Two pieces of luggage have already checked into the twin room.
    # The giant holding the door can see their beds through the side-light.
    for y, guest in ((10.71, "suitcase"), (13.83, "hatbox")):
        c.prop("bed", 24.8, y, floor, 180)
        c.prop(guest, 25.16, y, floor+.5, 180)
        c.prop("slippers", 23.48, y, floor, 0, "scale=-1")
    # Velvet headboards frame the reply without covering any of its letters.
    for y in (10, 14):
        c.paint(26, y, floor, 27, y+1, floor+3, "-x", "hotel_curtain")
    c.paint(22, 11, 1, 26, 14, floor, "+z", "hotel_carpet")
    hotel.sconce(c, 24.5, 10.02, 4.13, 90, .7)
    c.prop("stool", 25.35, 12.5, floor)
    c.prop("cup", 25.35, 12.5, floor+.49)
    hotel.sconce(c, 24.5, 14.98, 4.13, 270)
    c.prop("slippers", 23.59, 14.56, floor, 270)
    kits.patch(c, box, "e", 9, floor, 14, 7, "hotel_walnut")
    for y in (10, 13):
        kits.patch(c, box, "e", y, floor, y+1, 7, "hotel_curtain")
    hotel.lettering(c, "+x", 19, 12, 6.09, "LUGGAGE FIRST")
    hotel.sconce(c, 18.98, 12, 5.22, 180, 1.24)
    kits.patch(c, box, "down", 16, 10, 19, 14, "hotel_green")
    kits.patch(c, box, "down", 11, 10, 16, 14, "hotel_carpet")
    c.prop("slippers", 17.87, 9.14, floor, 180, "scale=1")
    c.prop("luggage_rack", 18.98, 9.16, 3.51, 180)
    c.prop("slippers", 14.54, 8.54, floor, 90)
    c.prop("wooden_chair", 11.51, 21.31, floor, 223)
    c.prop("hatbox", 10.54, 21.62, floor, 245)
    c.prop("slippers", 11.66, 19.54, floor, 180)
    hotel.afternoon(c)
    hotel.window(c, "n", 13, 16, 3, 5, 4)
    return c, """
wait 30
cam twins 21.56 12.46 3.35 0 -9
cam reply 24 12.5 3.56 0 -2
cam first 12.53 12.15 3.57 0 6
go 7.8 10.5
turn 15 0
shot door
go 17 13.8
turn 330 -10
shot window
# large, without the suitcase
go 9.5 15.4
go 9.5 18.6
aim 12 18.5 3
fire 0
aim 9 22 4
fire 1
expect linked
turn 60 0
shot alcove
go 11 18.5
slide 13 18.5
until ground
expect size 1
go 9.5 18.6
go 9.5 14.2
go 9.5 12.6
aim 9.3 14.2 2.4
use
expect holding
go 14 12.5
turn 0 -10
shot carry
go 17.6 12.4
wait 40
expect sig open
turn 0 -45
shot too_large
push f 20
aim 20.4 12.4 2.6
wait 30
shot hand
use
wait 40
expect sig small
shot insist
go 14 12.5
expect sig open
shot holds
# and small again
go 9.5 14.4
go 9.5 18
go 10.6 18.6
aim 12 18.5 3
fire 0
go 9 19.4
aim 9 22 4
fire 1
expect linked
slide 9 23.5
until ground
expect size 0
go 9.5 18
go 9.5 14.4
go 17 11.4
go 21 11.4
expect done
"""


@region("h11_without_a_stair", "WITHOUT A STAIR")
def without_a_stair():
    """A gallery twelve metres up, and nothing in the hall to stand on. But whoever steps
    into the floor under the soffit falls out of the soffit: a half, seven metres up,
    with nothing under them but their own hole, and time for one shot."""
    c = Place("WITHOUT A STAIR", 28, 16, 21, exposure=1.35, ambient=MORNING)
    floor, soffit, gallery, roof = 2, 9, 14, 18
    low = hotel.room(c, 7, 3, floor, 15, 8, soffit, mood="hall", seed=2)
    high = hotel.room(c, 15, 3, floor, 25, 8, roof, mood="hall", seed=3)
    c.side(7, 3, floor, 15, 8, soffit, "up", "hotel_plain")
    kits.patch(c, low, "down", 7, 3, 15, 8, "hotel_parquet")
    kits.patch(c, high, "down", 15, 3, 25, 8, "hotel_parquet")
    kits.patch(c, low, "down", 10, 4, 14, 8, "hotel_coarse")
    kits.patch(c, high, "down", 16, 4, 24, 8, "hotel_great")
    hotel.afternoon(c)
    hotel.window(c, "e", 25, 4, 5, 3, 9)
    c.add("trigger at=11,5.5,6 size=7.8,4.8,2.5 ev=10")
    # The gallery is the room at the end, open to the hall.
    last_room(c, 16, 8, gallery, 24, 13, roof, (18, 13, gallery, "n"), (9, 3, floor, "s"))
    way_in(c, 7, 5.5, floor, "w")
    # The hotel has provided the floor indicator. The guest must provide
    # the lift. The open gallery above the fourth lamp is the fifth floor.
    kits.patch(c, high, "n", 18, floor, 22, gallery, "hotel_walnut")
    for x in (17, 22):
        kits.patch(c, high, "n", x, floor, x+1, gallery, "hotel_curtain")
    for i in range(4):
        z = 3 + 3*i
        hotel.sconce(c, 19.14, 7.98, z, 270, .77)
        hotel.lettering(c, "+y", 20.52, 8, z, f"0{i+1}", 1.25)
    for y in (3, 7):
        kits.patch(c, high, "e", y, 4, y+1, gallery+1, "hotel_curtain")
    kits.patch(c, high, "e", 3, 2, 8, 5, "hotel_walnut")
    hotel.lettering(c, "+x", 25, 5.5, 3.52, "GOING UP?", .625)
    c.add("glow 24.16 5.5 4.43 2.72 1.8 .96")
    c.prop("suitcase", 24.51, 5.57, floor, 200)
    c.prop("slippers", 9.56, 7.52, floor, 266)
    c.prop("wooden_chair", 14.54, 7.53, floor, 260)
    c.prop("slippers", 9.86, 3.42, floor, 60)
    # A very small tea room passes the window of the lift for an instant.
    c.prop("long_shelf", 12, 3.02, 6.56, 90)
    c.prop("tea_table", 12, 3.34, 7.06, 90, "scale=-1")
    for x, yaw in ((11.33, 0), (12.67, 180)):
        c.prop("armchair", x, 3.34, 7.06, yaw, "scale=-1")
    c.add("decal -y 316 12 3 7.96 scale=1")
    c.add("glow 12 3.77 8.23 1.65 1.12 .61")
    hotel.sconce(c, 18, 12.98, 16.28, 270, 1.35)
    hotel.lettering(c, "+y", 20.52, 13, 15.28, "05", 1.25)
    # Whoever takes tea on the shelf has a room above, at their own scale.
    # Leave a lane between the beds from the landing to the answer.
    for y in (8.59, 12.41):
        c.prop("bed", 23.37, y, gallery, 180, "scale=-1")
        c.prop("slippers", 22.56, y, gallery, 0, "scale=-1")
    c.prop("breakfast_trolley", 21.4, 12.37, gallery, 270)
    c.prop("slippers", 18.91, 12.45, gallery, 270)
    return c, """
wait 30
cam lift 19.6 3.52 8.6 86 4
cam teatime 12 5.38 7.71 270 -3
cam fifth 20 8.55 15.56 96 0
cam twins 20 10.25 15.56 3 -11
cam reply 21.93 10.5 15.56 0 -2
go 7.7 5.6
turn 0 10
shot door
turn 0 60
shot soffit
go 14.6 4
turn 35 38
shot gallery
go 8.6 4.4
go 8.4 6
aim 12 6 2
fire 0
aim 12 6 9
fire 1
expect linked
turn 0 -15
wait 20
film falls 100 10
push f 40
until size -1
aim 20 6 2
fire 1
until size 0
film flies 120 12
steer 20 10
expect near 20 10 14 2
expect size 0
shot top
"""


@region("h12_luggage_first", "LUGGAGE FIRST")
def luggage_first():
    """The lift goes up while somebody is on the mat, at the other end of the room. The
    only door beside the lift is a mouse's: too small for a suitcase, but it makes a
    small one large. So one goes through first, with it, and sends it back alone, out
    of the ceiling above the mat."""
    c = Place("LUGGAGE FIRST", 27, 18, 15, exposure=1.35, ambient=MORNING)
    floor, ceiling, upstairs, roof = 2, 6, 8, 12
    box = hotel.room(c, 7, 8, floor, 17, 13, ceiling, mood="hall", seed=2)
    shaft = hotel.room(c, 15, 9, ceiling, 17, 12, roof, mood="hall", seed=1)
    kits.patch(c, box, "w", 9, floor, 12, ceiling - 1, "hotel_walnut")
    c.side(7, 12, floor, 9, 13, ceiling, "up", "hotel_plain")
    # The ordinary panel is at the end of a niche, from which one does not see the
    # mouse door: else one could drop the suitcase, cut, and step through while it falls.
    c.room(13, 13, floor, 14, 16, floor + 2, floor="hotel_green", walls="hotel_walnut", ceil="hotel_brass")
    c.side(13, 13, floor, 14, 16, floor + 2, "n", "hotel_plain")
    kits.patch(c, box, "e", 10, floor, 13, ceiling - 1, "hotel_walnut")
    kits.patch(c, box, "e", 11, floor, 12, floor + 1, "hotel_fine")
    # Upstairs the lift stands behind glass, and its only door is a mouse's as well.
    # Beside it the shaft is open, for those who came up too large.
    last_room(c, 18, 8, upstairs, 24, 13, roof, (22, 13, upstairs, "n"), (9, 8, floor, "s"))
    c.pane(17, 11, upstairs + 1, 18, 12, upstairs + 3, frame="hotel_brass")
    c.add("""
box at=12.5,11.6,2.1
plate at=8,12.45,2 id=mat ev=10
lift at=16,11,2.03 size=2,2,.2 to=16,11,8.03 p3=2.0 in=mat
trace mat -z 8.6,12.45,2 14.7,12.45,2 14.7,11.5,2
pair at=17,10.5,8.5 dir=+x scale=-1 p0=1
pair at=18,9.5,9 dir=-x p0=1
trigger at=16,11,7.6 size=1.8,1.8,1 ev=11
""")
    way_in(c, 11.5, 8, floor, "s")
    # A small passenger reads the apology a word at a time on the way up.
    # The first metre of this wall belongs to the little marble panel.
    c.paint(17, 9, 3, 18, 10, upstairs, "-x", "hotel_wallpaper")
    c.paint(17, 10, 3, 18, 12, upstairs, "-x", "hotel_walnut")
    for i, word in enumerate(("SORRY", "FOR", "THE", "SHORT", "WAIT")):
        # The small face fits within the passenger's field of view even
        # when they are standing only half a metre from the wall.
        c.write("+x", 17, 11.24+len(word)/16, 3.39+i, word, .5, "6CF")
    c.prop("pointing_hand", 16.98, 11.29, 8.69, 180, "scale=-1")
    c.add("glow 16.27 11.12 6.26 2.8 1.53 .7")
    c.add("glow 16.24 10.84 8.94 2.4 1.37 .69")
    kits.patch(c, box, "down", 9, 9, 15, 12, "hotel_carpet")
    kits.patch(c, box, "n", 10, 2, 14, 6, "hotel_curtain")
    kits.patch(c, box, "n", 12, 4, 14, 6, "hotel_porter")
    hotel.sconce(c, 7.02, 10.5, 4.31, 0)
    c.prop("wooden_chair", 7.54, 10.5, floor, 346)
    c.prop("open_case", 7.53, 9.24, floor, 20)
    c.prop("slippers", 15.64, 12.52, floor, 233)
    c.prop("slippers", 8.06, 8.44, floor, 84)
    # Two places laid for tea and two beds made up toe to toe. Each
    # guest has left a pair of slippers at the other end of the room.
    for x, yaw in ((18.69, 302), (21, 238)):
        c.prop("armchair", x, 12.33, upstairs, yaw)
    c.prop("tea_table", 19.85, 12.35, upstairs)
    for x, yaw in ((20.19, 0), (22.81, 180)):
        c.prop("bed", x, 8.64, upstairs, yaw)
        c.prop("slippers", x, 11.7, upstairs, 270)
    c.prop("stool", 21.5, 8.6, upstairs)
    c.prop("service_bell", 21.5, 8.6, upstairs+.49)
    hotel.sconce(c, 22, 12.98, 10.22, 270)
    hotel.afternoon(c)
    hotel.window(c, "s", 20, 8, 9, 3, 2)
    for x in (19, 23):
        c.paint(x, 7, 8, x+1, 8, 12, "+y", "hotel_curtain")
    c.paint(19, 8, 7, 24, 10, 8, "+z", "hotel_carpet")
    return c, """
wait 30
cam apology 15.42 11.03 6.12 2 0
cam passing 16.46 11.24 6.5 0 0
cam upstairs 22.04 9.54 9.57 100 0
cam twins 21.5 12.28 9.56 270 -10
cam reply 21.93 10.5 9.56 0 -2
go 11.5 8.7
turn 140 0
shot mat
turn 30 5
shot lift
# somebody on the mat, nobody on the lift
go 8 12.4
turn 350 5
wait 150
shot leaves
turn 180 60
shot tile
go 12.8 10
aim 17 11.25 2.5
fire 1
go 13.4 11
aim 13.5 16 3
fire 0
expect linked
go 11.8 10.6
aim 12.5 11.6 2.4
use
expect holding
go 13.5 12
wait 60
turn 90 0
slide 13.5 17
until ground
expect size -1
expect holding
slide 16.2 11.3
turn 175 20
wait 20
shot small
aim 8 12.5 6
fire 0
expect linked
turn 0 0
slide 16.4 11.25
turn 0 0
wait 20
shot post
push f 6
wait 10
use
wait 30
shot posted
until sig mat
wait 60
shot up
wait 200
shot bay
go 16 10.6
aim 17 10.5 8.5
slide 17.3 10.5
until ground
expect size 0
expect done
"""
