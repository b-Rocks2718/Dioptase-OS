"""ONE MOMENT: the chambers of the station that is held still at a single instant,
and the hall at its end where a call waits to be delivered.

White glaze takes cuts, everything else is brick, iron, wood and snow. Every
chamber hangs between two passages that look the same (way_in, way_out), so that
nobody sees where one region ends and the next one begins. In which order they
come is in links.py.
"""
import kits
from carve import Place
from kits import hub, station
from regions import region

PASSAGE = 4                          # metres from the door of a passage to its gate
DUSK = (.030, .036, .050)            # what light there is without any lamp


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
        """Its sides as seen when leaving: left, right, end, and where it begins."""
        return {"n": "wens", "s": "ewsn", "e": "nsew", "w": "snwe"}[self.side]


def shell(w, a0, a1, wall="station_brick", floor="station_planks"):
    """A stretch of passage, 3 m wide and high: iron up to the knee, a wooden floor,
    and a lamp in the middle of its ceiling."""
    c = w.c
    box = w.cells(a0, a1, -1.5, 1.5, 0, 3)
    c.room(*box, floor=floor, walls=wall, ceil="station_iron")
    left, right, _, _ = w.walls()
    for side in (left, right):
        c.side(*box[:5], box[2] + 1, side, "station_iron")
    middle = (a0 + a1) // 2
    c.lamps(*w.cells(middle, middle + 1, -.5, .5, 0, 3)[:2], *w.cells(middle, middle + 1, -.5, .5, 0, 3)[3:5], w.z + 3, "station_lamp")
    return box


def rib(w, a0, a1, wide=3, high=3):
    """The iron frame of an opening through a wall."""
    c = w.c
    box = w.cells(a0, a1, -wide / 2, wide / 2, 0, high)
    c.room(*box, floor="station_iron", walls="station_iron", ceil="station_iron")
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
    if start:
        back = {"n": "s", "s": "n", "e": "w", "w": "e"}[side]
        c.add("start at=%s p0=%d p1=4" % (w.point(PASSAGE - .25), w.YAW[back]))
    return w


def side_way(c, x, y, z, side, number=3):
    """A way to a room that nobody has to see. It looks like any other, but for what
    is written over it, and has a curtain, as a way out has."""
    w = way_in(c, x, y, z, side, number, start=False)
    c.add("flush at=%s size=%s" % (w.point(1.3), w.size(.2, 3, 3)))
    px, py, pz = w.at(0, -1.25, 3.35)
    c.write(w.LOOK[side], px, py, pz, "NOT URGENT", .5, face="station")


def way_out(c, x, y, z, side, number=2, puzzle="", lock=3, curtain=True):
    """Where one goes on. The door listens to the signal `puzzle`; without one the
    way is open. Behind it are a curtain that keeps boxes and open ends inside,
    the place where the chamber counts as solved, and after `lock` metres a second
    door that is open while the next region is there. Once solved, always open."""
    w = Way(c, x, y, z, side)
    on = "on%d" % number
    rib(w, 0, 1)
    shell(w, 1, 1 + lock)
    rib(w, 1 + lock, 2 + lock)
    shell(w, 2 + lock, 2 + lock + PASSAGE)
    gate(w, 2 + lock + PASSAGE, number, on)
    if puzzle:
        c.add("logic at=1,1,1 p0=2 in=%s,solved id=open" % puzzle)
        c.add("door at=%s size=%s in=open" % (w.point(.5), w.size(.3, 3, 3)))
    if curtain:
        c.add("flush at=%s size=%s" % (w.point(1.3), w.size(.2, 3, 3)))
    c.add("done at=%s size=%s p1=1 id=over" % (w.point(lock - .1), w.size(1.2, 3, 3)))
    c.add("logic at=1,1,1 in=over p0=1 p4=1 id=solved")
    c.add("door at=%s size=%s in=%s" % (w.point(1.5 + lock), w.size(.3, 3, 3), on))
    return w


def nook(c, x0, y0, z0, x1, y1, z1):
    """A place that nobody has to find: planks, a small lamp, and a wall opposite its
    open side that is left free for whatever shall be read there."""
    c.room(x0, y0, z0, x1, y1, z1, floor="station_planks", walls="station_brick", ceil="station_iron")
    x, y = (x0 + x1) / 2, (y0 + y1) / 2
    c.add("glow %g %g %g 2.6 1.6 .7" % (x, y, z1 - .5))


def still_snow(c, x, y, z, w, d, h, n):
    """Snow that hangs in the air of a space with this middle, as in the kit."""
    station.snow(c, x, y, z, w, d, h, n)


@region("s1_one_moment", "ONE MOMENT")
def one_moment():
    """The left luggage office. A crate hangs in the air behind its bars, where the
    light ends that comes in over one's shoulder."""
    c = Place("ONE MOMENT", 24, 38, 12, exposure=1.2, ambient=DUSK)
    c.sky(*station.SKY)
    box = 6, 9, 2, 18, 21, 8
    # A cold shaft through the roof divides the lockers from the barred office.
    c.room(*box, floor="station_cobbles", walls="station_brick", ceil="station_iron")
    for side in "nesw":
        a, _, end, _ = kits.bounds(box, side)
        kits.patch(c, box, side, a, 2, end, 3, "station_iron")
    kits.patch(c, box, "n", 12, 3, 18, 6, "hub_stone")
    kits.patch(c, box, "n", 12, 6, 18, 7, "station_iron")
    kits.patch(c, box, "e", 9, 3, 21, 6, "hub_stone")
    for y in (10, 15, 20):
        kits.patch(c, box, "e", y, 2, y+1, 8, "station_iron")
    station.window(c, "w", 6, 12, 5, 4, 2)
    c.lamps(16, 18, 17, 19, 8, "station_lamp")
    # Bars around the luggage, and what the crate is for.
    c.side(12, 17, 2, 18, 21, 8, "down", "station_planks")
    c.fill(12, 16, 2, 18, 17, 8, "|")
    c.fill(12, 17, 2, 13, 21, 8, "|")
    # Something to stand on, just under the light.
    c.fill(13, 12, 2, 15, 14, 3, "station_planks")
    c.add("""
still at=14,9,4.5 dir=+y
box at=14,19,4.7
plate at=14,19,2 id=weight ev=10
trace weight -z 13.4,19,2 9.5,19,2 9.5,21,2
""")
    # A hole in the roof, and what has come in through it so far.
    c.fill(8, 13, 8, 11, 16, 9, ".")
    c.side(8, 13, 8, 11, 16, 9, "up", "sky")
    for side in "nesw":
        c.side(8, 13, 8, 11, 16, 9, side, "station_iron")
    kits.patch(c, box, "down", 8, 13, 11, 16, "station_snow")
    still_snow(c, 9.5, 14.5, 2, 3, 3, 7, 90)
    # The wind has caught one red umbrella by the handle.
    c.prop("blown_umbrella", 8.29, 13.62, 3.77, 64)
    c.add("glow 8.42 12.59 5.46 3.42 2.25 1.88")
    c.prop("luggage_rack", 6, 11.36, 3.06)
    c.prop("station_lockers", 6, 13.17, 2)
    hub.bench(c, 6.4, 15.6, 2, 0, style=3, width=2.8)
    c.prop("open_case", 6.7, 15.73, 2.45, 4)
    c.prop("suitcase", 7.1, 17.35, 2, -8)
    station.bracket(c, 6, 15, 4.17, 0)
    c.write("+y", 12.76, 21, 6.23, "LEFT LUGGAGE", .75, face="station")
    c.prop("steamer_trunk", 17.18, 20.16, 2, 210)
    c.prop("hatbox", 17.18, 20.16, 2.57, 170)
    c.prop("suitcase", 16.1, 20.5, 2, 95)
    c.prop("sledge", 17.3, 17.7, 2, 160)
    c.add("glow 14.2 15.3 6.38 2.78 3.86 6.95")
    # A warm threshold is visible beyond the snowfall even with the gate shut.
    kits.patch(c, box, "n", 7, 2, 12, 6, "station_iron")
    kits.patch(c, box, "n", 8, 5, 11, 6, "hub_stone")
    c.write("+y", 8.11, 21, 5.24, "WAY OUT", .8, face="station")
    for x in (7.47, 11.53):
        station.bracket(c, x, 21, 4.01, 270)
    way_in(c, 9.5, 9, 2, "s")
    way_out(c, 9.5, 21, 2, "n", puzzle="weight")
    return c, """
wait 40
go 9.5 9.6
shot door
turn 60 6
wait 40
shot hangs
expect !sig weight
go 11.9 13
turn 0 12
wait 30
hop 6 14 13
until held
wait 30
turn 90 -8
wait 60
shot held
expect sig weight
jump
wait 20
go 9.5 19
shot open
go 9.5 24.2
shot lock
expect done
cam back 16.5 11 3.6 135 5
cam passage 9.5 5.4 3.6 270 0
cam luggage 15 12 3.6 80 -5
cam lockers 10.25 12.1 3.6 138 6
cam reverse 9.5 20.3 3.6 292 5
"""


@region("s2_snowdrift", "SNOWDRIFT STEPS")
def snowdrift():
    """The luggage shaft: a crate falls through it again and again. Whoever leads the
    light across its way makes a step of it, at the height they like."""
    c = Place("SNOWDRIFT STEPS", 23, 38, 18, exposure=1.2, ambient=DUSK)
    c.sky(*station.SKY)
    south, east, north, roof = 5, 7, 9, 14
    box = 7, 8, south, 16, 20, roof
    c.room(*box, floor="station_cobbles", walls="station_brick", ceil="station_iron")
    for side in "we":
        kits.patch(c, box, side, 8, 5, 20, 6, "station_iron")
        for y in (8, 13, 19):
            kits.patch(c, box, side, y, south, y+1, roof, "station_iron")
    # The high platform and the roof are edged in green iron.
    kits.patch(c, box, "n", 7, 9, 16, 13, "station_iron")
    station.window(c, "s", 12, 8, 9, 3, 3)
    # Two landings, each two metres above the one before.
    # The shaft is only a metre deep: whoever falls into it climbs out again.
    c.fill(9, 14, south - 1, 12, 17, south, ".")
    c.fill(7, 14, 2, 8, 17, south, ".")
    c.fill(12, 14, 2, 16, 17, east, "station_brick")
    c.fill(7, 17, 2, 16, 20, north, "station_brick")
    for box, ground in (((9, 14, south - 1, 12, 17, south), "station_iron"), ((7, 14, 2, 8, 17, south), "void")):
        c.side(*box, "down", ground)
        for side in "nesw":
            c.side(*box, side, "station_brick")
    c.side(12, 14, east, 16, 17, roof, "down", "station_planks")
    c.side(7, 17, north, 16, 20, roof, "down", "station_snow")
    c.paint(12, 14, east - 1, 13, 17, east, "-x", "station_iron")
    c.paint(7, 17, 3, 16, 18, north-1, "-y", "hub_stone")
    c.paint(7, 17, north-1, 16, 18, north, "-y", "station_ice_wall")
    for x in (9, 11):
        c.paint(x, 17, 2, x+1, 18, north-1, "-y", "station_iron")
    c.paint(12, 14, east-1, 16, 15, east, "-y", "station_iron")
    c.add("glow 10.5 13.6 11.1 2.9 5.5 10.4")
    # A metre of black and ochre at every lip that drops into the shaft.
    c.paint(9, 13, south-1, 12, 14, south, "+z", "hazard")
    c.paint(12, 14, east-1, 13, 17, east, "+z", "hazard")
    c.paint(9, 17, north-1, 12, 18, north, "+z", "hazard")
    c.add("glow 10.57 13.15 5.85 2.56 1.57 .45")
    # The bars, and behind them the one white strip.
    c.fill(8, 14, 2, 9, 17, roof, "|")
    c.fill(7, 14, 2, 8, 15, roof, "|")
    c.side(7, 14, 2, 8, 17, roof, "w", "station_brick")
    c.side(7, 15, 4, 8, 16, 8, "w", "station_plain")
    # The light, and the tile it falls on: above the head of whoever jumps for the crate,
    # which gets as high as 8 m, or it would catch them on the way.
    c.side(7, 12, 8, 16, 13, 10, "e", "station_plain")
    # Iron sills that reach into the shaft, to a hand's breadth from the crate. It falls
    # so near to the bars that nobody gets between them, into the light that holds it. The
    # lowest is a step as well: from there one can still jump on to a crate that hangs half a
    # metre higher than it might.
    for at, size in (("10.5,14.3,5.3", "3,.6,.3"), ("11.5,15.95,7", "1,2.1,.2"), ("10.5,16.7,9", "3,.6,.2")):
        c.add("lift at=%s size=%s to=%s in=never" % (at, size, at))
    # The two storeys, on the back wall: there it can hang. And beside the strip, where
    # whoever aims at a number makes a crate hang that one can jump on to.
    for z, end, number in ((4.95, 4.7, "1"), (6.95, 7.2, "2")):
        c.write("+y", 10, 17, z, number, 1, face="station")
        c.write("-x", 7, 16.2, end, number, .73, face="station")
    # Where the crate comes from. It is one of the large ones: a step as wide as a
    # table.
    c.fill(9, 14, roof, 12, 17, roof + 2, ".")
    for side in ("n", "e", "s", "w", "up"):
        c.side(9, 14, roof, 12, 17, roof + 2, side, "station_iron")
    # The light is a little below the middle of its tile: led to the lowest and to the
    # highest place of the strip it holds the crate one metre above a landing and one
    # below the next. It catches what comes within 0.2 m, and the crate falls 0.25 m in a
    # tick, so the height it starts from counts as well.
    c.add("""
still at=7,12.5,8.55 dir=+x
box at=10.1,15.5,14.02 scale=1
flush at=10.5,15.5,4.02 size=2.9,2.9,.12 p1=1
trigger at=13.5,15.5,7 size=5,3,2 ev=10
trigger at=11.5,18.5,9 size=9,3,2 ev=11
glow 10.5 14.4 6.4 1.6 1.0 .45
glow 11.6 15.5 3.6 1.5 .8 .3
""")
    # The snow has come in at the top.
    station.window(c, "n", 13, 20, 10, 2, 3)
    kits.patch(c, (7, 17, north, 16, 20, roof), "w", 17, 9, 20, 14, "station_brick")
    still_snow(c, 13.6, 17.65, east, 4.6, 4.4, 6.9, 147)
    kits.patch(c, box, "n", 8, 12, 13, 13, "hub_stone")
    c.write("+y", 8.14, 20, 12.27, "TO ALL TRAINS", .73, face="station")
    # The runners have just passed the edge. The ribboned box has tumbled off.
    c.prop("sledge", 14.66, 16.66, 9.04, 186)
    c.prop("hatbox", 14.29, 14.96, 8.36, -38, "up=-x")
    c.prop("snow_shovel", 15.64, 18.9, north, 196)
    c.prop("platform_sign", 14.52, 17, roof, 251, "scale=1")
    c.add("glow 14.25 15.47 12.62 3.8 3.45 2.32")
    station.bracket(c, 16, 15.19, 9.54, 180)
    c.add("glow 14.6 14.6 9.6 1.75 2.44 4.65")
    c.add("glow 8.55 13.4 6.08 1.22 1.67 2.09")
    c.prop("steamer_trunk", 7.78, 8.54, south, 77)
    c.prop("suitcase", 7.78, 8.54, south+.59, 103)
    station.bracket(c, 7, 10.67, 7.55, 0)
    station.lamp(c, 8.28, 18.14, north)
    station.bracket(c, 12.54, 20, 11.1, 270)
    way_in(c, 10.5, 8, south, "s")
    way_out(c, 10.5, 20, north, "n")
    return c, """
wait 60
go 10.5 8.8
turn 90 12
wait 20
shot door
turn 90 -10
wait 50
shot falls
cam lip 10.5 11.39 6.6 90 -21
# the light goes in there, and comes out here
go 11 11
aim 16 12.5 9
wait 10
fire 0
aim 7 15.5 4.5
fire 1
expect linked
until box 0 10.1 15.5 5.3 0.15
wait 40
expect box 0 10.1 15.5 5.3 0.15
shot first
go 10.5 14.2
hop 2 10.2 15.5
until ground
expect near 10.5 15.5 6 0.8
go 10.2 15.5
turn 60 0
wait 20
shot stand
turn 0 0
hop 2 13 15.5
until ground
expect near 12.5 15.5 7 1.2
shot east
go 14.5 16.4
aim 7 15.5 7.6
shot again
fire 1
until box 0 10.1 15.5 7.3 0.15
wait 40
expect box 0 10.1 15.5 7.3 0.15
shot second
go 12.6 15.5
turn 180 0
hop 2 10.2 15.5
until ground
turn 90 5
wait 20
shot up
hop 2 10.2 18
until ground
expect near 10.5 17.5 9 1
go 10.5 23.3
expect done
cam all 14.6 8.6 7 122 5
cam runners 12.14 14.31 8.6 35 11
cam reverse 10.5 19.41 10.6 288 -25
"""


@region("s3_leisure", "LEISURE")
def leisure():
    """A footbridge round three sides of a cutting. The door on the far bank is open
    for three seconds, and the way there takes six."""
    c = Place("LEISURE", 34, 28, 16, exposure=1.2, ambient=DUSK)
    c.sky(*station.SKY)
    floor, roof = 6, 12
    box = 4, 9, floor, 18, 22, roof
    c.room(*box, floor="station_planks", walls="station_iron", ceil="station_planks")
    # The trusses run out from the central window pier, high over the tracks.
    for y in (9, 14, 18, 21):
        kits.patch(c, box, "up", 4, y, 18, y+1, "station_iron")
    for x in (6, 10, 14):
        kits.patch(c, box, "up", x, 9, x+1, 22, "station_iron")
    for side in "we":
        kits.patch(c, box, side, 9, 10, 22, 11, "station_brick")
    kits.patch(c, box, "s", 7, 6, 14, 11, "station_brick")
    kits.patch(c, box, "e", 9, 6, 14, 12, "station_brick")
    kits.patch(c, box, "e", 10, 9, 13, 10, "hub_stone")
    # The cutting.
    c.room(7, 9, 2, 14, 19, floor, floor="void", walls="station_brick")
    kits.patch(c, (7, 9, 2, 14, 19, floor), "n", 7, 5, 14, 6, "station_iron")
    for side in "we":
        kits.patch(c, (7, 9, 2, 14, 19, floor), side, 9, 5, 19, 6, "station_iron")
    # Glass on two sides, and the town behind it.
    for side, u in (("n", 5), ("n", 11), ("e", 16)):
        station.window(c, side, *((u, 22) if side == "n" else (18, u)), floor + 1, 4 if side == "e" else 5, 3)
    # The light crosses it to a white tile below the bridge; the clock stands
    # before another one.
    for side in "nesw":
        c.side(7, 9, 2, 14, 19, 5, side, "hub_stone")
    c.add("glow 10.5 17.44 4.46 .46 1.21 2.16")
    c.side(10, 9, 3, 11, 19, 5, "n", "station_plain")
    c.side(4, 9, 6, 7, 22, 10, "w", "station_iron")
    c.side(4, 12, 6, 7, 13, 8, "w", "station_plain")
    # Before the door the bank is fenced in.
    c.fill(13, 9, floor, 14, 15, roof, "|")
    c.add("""
still at=10.5,9,3.75 dir=+y
pedestal at=5.2,12.5,6 p0=180 id=run
flush at=16,14.8,6 size=4,0.2,6 ev=11
logic at=4.5,12.5,7 p0=0 in=run id=ran ev=10
trace run -z 5.2,12.8,6 5.2,20.5,6 15.5,20.5,6 15.5,11.5,6 18,11.5,6
""")
    c.prop("signal_mast", 17.2, 21.2, floor, 225, "in=run")
    # Three pigeons have left the rail since the second hand last moved.
    c.prop("station_clock", 10.5, 18.56, roof, 254, "scale=1")
    c.add("glow 10.04 16.75 10.41 11.9 8.34 4.3")
    for x in (8.5, 10.5, 12.5):
        c.prop("bridge_rail", x, 19.1, floor, 270)
    for x, y, z, yaw in ((7.51, 11.08, 7.87, 267), (8.07, 12.89, 7.38, 213),
                         (8.88, 14.77, 6.83, 238)):
        c.prop("pigeon", x, y, z, yaw)
    c.add("glow 7.28 11.27 8.94 3.12 3.29 4.2")
    c.add("glow 8.1 14.53 8.08 3.1 3.91 5.8")
    station.bracket(c, 4, 10.19, 8.45, 0)
    station.bracket(c, 4, 19.58, 8.19, 0)
    for y in (9.52, 13.48):
        station.bracket(c, 18, y, 8.12, 180)
    c.write("+x", 18, 12.88, 9.25, "WAY OUT", .8, face="station")
    hub.bench(c, 5.3, 21.4, floor, 270, style=3, width=2)
    c.prop("suitcase", 6.75, 21.4, floor, 250)
    # Past the curtain, turn away from the open door to read the end wall.
    c.log("-y", 18, 9, 7)
    way_in(c, 5.5, 9, floor, "s")
    way_out(c, 18, 11.5, floor, "e", puzzle="run")
    return c, """
wait 40
go 5.5 9.6
turn 60 -8
shot door
turn 10 -10
shot across
cam flight 5.94 11.55 7.6 9 5
# take the light
go 6.3 12
aim 10.5 19 4
shot tile
fire 0
wait 10
# start the clock, and stop it
go 6.4 12.7
aim 4 12.5 7.4
wait 20
shot clock
use
expect sig run
fire 1
expect linked
wait 90
expect sig run
shot stopped
go 5.6 20
turn 0 -12
shot bridge
go 15.4 20.4
go 15.6 16
wait 100
expect sig run
shot gate
go 15.6 11.8
expect sig run
go 21.4 11.5
expect done
cam slate 16.46 10.92 7.6 270 -3
cam reverse 17.57 11.63 7.6 140 4
"""


@region("s4_between_floors", "BETWEEN FLOORS")
def between_floors():
    """A goods lift that is in the way at both of its stops. The red light passes
    below and above it only while it is somewhere in the middle."""
    c = Place("BETWEEN FLOORS", 33, 24, 17, exposure=1.2, ambient=DUSK)
    c.sky(*station.SKY)
    low, high, roof = 5, 7, 13
    box = 7, 9, low, 19, 15, roof
    c.room(*box, floor="station_planks", walls="station_brick", ceil="station_iron")
    for side in "ns":
        kits.patch(c, box, side, 7, low, 12, low+1, "station_iron")
        kits.patch(c, box, side, 15, high, 19, high+1, "station_iron")
    station.window(c, "w", 7, 10, 9, 4, 3)
    kits.patch(c, box, "e", 10, high, 15, 11, "station_iron")
    kits.patch(c, box, "e", 10, 10, 15, 11, "hub_stone")
    c.room(12, 9, 2, 15, 15, roof, floor="void", walls="station_brick", ceil="station_iron")
    c.fill(15, 9, low, 19, 15, high, "station_brick")
    c.side(15, 9, high, 19, 15, roof, "down", "station_planks")
    for z in (low, high):
        c.paint(11, 9, z - 1, 16, 15, z, "+x" if z == low else "-x", "station_iron")
    # Continuous guide rails either side of the red light in the shaft.
    for side in "ns":
        c.side(12, 9, 2, 15, 15, roof, side, "hub_stone")
        for x in (11, 15):
            c.side(x, 9, low, x+1, 15, roof, side, "station_iron")
    c.paint(15, 9, 2, 16, 15, high-1, "-x", "hub_stone")
    c.add("glow 13.55 12 4 1.16 2.2 4.35")
    # The light for the lift, and the tile between the two red ones.
    c.side(10, 9, 7, 11, 15, 9, "n", "station_plain")
    c.side(14, 9, 5, 15, 15, 7, "s", "station_plain")
    c.add("""
still at=10.5,9,8.2 dir=+y
pedestal at=11.3,13.6,5 p0=20 id=press
logic at=1,1,1 p0=6 in=press id=drive
lift at=13.5,12,5 size=2.8,3,0.2 to=13.5,12,8 p3=4.5 in=drive
emitter at=12.9,9,4.9 dir=+y
pair at=12.9,15,4.9 dir=+y size=0.8,0.8,0 p0=1
pair at=12.9,15,7.9 dir=+y size=0.8,0.8,0 p0=1
receiver at=12.9,9,7.9 dir=+y id=red
logic at=1,1,1 p0=3 p1=90 in=red id=steady ev=10
trace red -y 13.4,9,7.9 14.6,9,7.9 14.6,9,8.5 19,9,8.5
trace red +x 19,9,8.5 19,10.9,8.5
""")
    c.write("+x", 19, 14.5, 10.21, "GOODS ONLY", .8, face="station")
    # The last letter of the collection is halfway through the slot.
    c.prop("post_box", 15.6, 14.33, high, 225)
    c.keep("keep_stamp", 15.68, 14.35, high+1.38, 301)
    c.prop("newspaper", 15.35, 14.08, high+.887, 315, "scale=-1")
    c.prop("station_parcels", 17.84, 9.57, high, 96)
    c.prop("station_cart", 8.62, 9.69, low, 98)
    c.prop("station_parcels", 7.8, 14.46, low, 306)
    c.prop("station_bell", 7, 10.59, low+1.49)
    station.bracket(c, 7, 14.52, 7.29, 0)
    station.bracket(c, 19, 9.6, 9.32, 180)
    station.bracket(c, 19, 14.52, 9.32, 180)
    c.add("glow 16.02 13.42 8.84 4.86 3.79 2.24")
    c.add("glow 14.85 11.3 10.7 2.06 3.9 6.8")
    way_in(c, 7, 12.5, low, "w")
    way_out(c, 19, 12.5, high, "e", puzzle="red")
    side_way(c, 17.5, 15, high, "n")
    return c, """
wait 40
go 7.6 12.5
shot door
go 10.6 13.4
turn 0 0
shot shaft
aim 11.3 13.6 6
use
wait 25
expect sig red
shot flash
wait 60
expect !sig red
shot top
# down again
use
wait 90
# one end takes the light, the other one waits half way up
go 9.4 12
aim 10.5 15 8
fire 0
go 11.2 12.4
aim 14.5 9 6
fire 1
expect linked
wait 10
shot line
aim 11.3 13.6 6
use
wait 60
expect sig red
expect lift 0 13.5 12 6 0.2
go 9.8 13.6
turn 340 -2
shot stopped
go 11.6 11
hop 2 13.6 11
until ground
hop 2 16 11
until ground
expect near 15.2 11 7 1.3
go 17 12.4
shot out
cam post 16.04 12.05 8.6 100 -9
cam stamp 16.24 13.54 8.6 125 -6
cam side 17.36 11.62 8.6 98 6
cam reverse 18.56 12.26 8.6 183 -14
go 22.4 12.5
expect done
"""


@region("s5_ticket_gate", "TICKET GATE")
def ticket_gate():
    """Two doors, one behind the other, and one scale for both: it shuts the first
    as it opens the second. The curtain between them is what lets go."""
    c = Place("TICKET GATE", 33, 25, 12, exposure=1.2, ambient=DUSK)
    c.sky(*station.SKY)
    box = 6, 10, 2, 20, 20, 8
    c.room(*box, floor="station_planks", walls="station_brick", ceil="station_iron")
    # Cobblestones continue into the ticket queue. Leave the scale and its
    # two moving lines on an unbroken stretch of timber.
    kits.patch(c, box, "down", 6, 10, 14, 14, "station_cobbles")
    kits.patch(c, box, "n", 6, 4, 20, 6, "hub_stone")
    for x in (6, 11, 16, 19):
        kits.patch(c, box, "n", x, 2, x+1, 8, "station_iron")
    kits.patch(c, box, "w", 14, 4, 18, 6, "station_board")
    kits.patch(c, box, "s", 6, 2, 14, 3, "station_iron")
    station.window(c, "s", 7, 10, 4, 4, 3)
    c.lamps(8, 16, 9, 17, 8, "station_lamp")
    c.add("glow 8.41 15.8 4.23 2.5 3.85 6.24")
    # The way between the doors, with a window to the scale.
    c.fill(14, 10, 2, 20, 14, 8, "station_brick")
    c.room(15, 10, 2, 20, 13, 5, floor="station_planks", ceil="station_iron", walls="station_brick")
    c.fill(14, 10, 2, 15, 13, 5, ".")
    for side in ("down", "up", "n", "s"):
        c.side(14, 10, 2, 15, 13, 5, side, "station_iron")
    kits.patch(c, (6, 10, 2, 14, 20, 8), "e", 10, 5, 14, 6, "station_iron")
    kits.patch(c, (6, 10, 2, 14, 20, 8), "e", 13, 2, 14, 6, "station_iron")
    c.pane(16, 13, 3, 19, 14, 5, frame="station_iron")
    c.paint(14, 13, 2, 20, 14, 6, "+y", "station_iron")
    # From beyond the scale the empty coat looks like a clerk at the window.
    c.side(16, 10, 2, 18, 13, 5, "s", "station_window")
    c.prop("coat_hook", 17.47, 10, 3.04, 90)
    station.bracket(c, 19.27, 10, 3.92, 90)
    c.add("glow 19.26 11.75 4.53 2.49 1.48 .65")
    # The light along the north side, and the tile over the scale.
    c.side(6, 14, 2, 20, 20, 8, "e", "station_brick")
    c.side(6, 18, 4, 20, 19, 6, "e", "station_plain")
    c.side(6, 16, 3, 20, 17, 5, "e", "station_plain")
    # A scale for whole barrows, six plates long and up to the wall, so that a parcel
    # may hang anywhere along the last six metres of the light.
    for x in range(14, 20):
        c.add("plate at=%g,16.5,2 id=on%d ev=11" % (x + .5, x))
    c.add("""
still at=6,18.5,5 dir=+x
box at=8.5,16.5,2.1
logic at=1,1,1 p0=2 in=on14,on15,on16,on17 id=west
logic at=1,1,1 p0=2 in=west,on18,on19 id=weight
logic at=1,1,1 in=!weight id=free
door at=14.5,11.5,2 size=0.3,3,3 in=free
flush at=15.3,11.5,2 size=0.2,3,3 ev=10
trace free -z 13.9,16.2,2 13,16.2,2 13,12.4,2 14,12.4,2
trace weight -z 13.9,16.8,2 12.4,16.8,2 12.4,10.6,2 20,10.6,2
""")
    c.paint(14, 10, 6, 15, 14, 8, "-x", "hub_stone")
    c.write("+x", 14, 13.8, 6.8, "KINDLY SHUT THE", .5, face="station")
    c.write("+x", 14, 13.8, 6.2, "DOOR BEHIND YOU", .5, face="station")
    station.tickets(c, 6, 15.5, 2, 0)
    station.bracket(c, 6, 13.57, 4.08, 0)
    station.bracket(c, 14, 13.51, 4.03, 180)
    c.add("glow 12.42 11.67 6.33 3.56 2.26 1.2")
    c.add("glow 17.54 16.38 5.57 3.2 3.89 5.69")
    hub.bench(c, 11, 19.6, 2, 270, style=3, width=2.8)
    c.prop("suitcase", 9.1, 19.6, 2, 260)
    c.prop("umbrella_stand", 6.6, 14.35, 2, 28)
    c.prop("station_bell", 19.46, 14, 3.44, 90)
    way_in(c, 6, 11.5, 2, "w")
    way_out(c, 20, 11.5, 2, "e", puzzle="weight")
    return c, """
wait 40
go 6.6 11.5
shot door
cam queue 7.19 11.73 3.6 42 -2
cam clerk 16.37 18.59 3.6 277 -2
# with the crate on the scale the first door shuts and the second one opens
go 8.5 15
aim 8.5 16.5 2.4
use
expect holding
go 16.3 16.4
aim 17.5 16.5 2.4
wait 10
use
wait 40
expect sig weight
turn 220 0
shot shut
aim 17.5 16.5 2.4
use
expect holding
# so hang it over the scale
go 15.5 15.4
aim 20 18.5 5
fire 0
aim 20 16.5 4
fire 1
expect linked
go 17.5 14.4
turn 90 4
wait 20
slide 17.5 15.15
wait 20
expect empty
expect box 0 17.5 16.2 3.6 0.4
expect !sig weight
go 15.4 14.8
turn 40 0
wait 20
shot hangs
go 12.8 14.6
go 12.8 11.5
expect sig free
turn 10 5
shot through
go 16.4 11.5
turn 70 0
wait 60
shot behind
cam exit 19.47 11.66 3.6 199 0
expect sig weight
go 23.4 11.5
expect done
"""


@region("s6_ghost_weight", "GHOST WEIGHT")
def ghost_weight():
    """Two scales, one visitor, and a lamp that burns only while somebody stands on
    the first one: so let it shine on that, and it keeps itself alight."""
    c = Place("GHOST WEIGHT", 25, 36, 12, exposure=1.2, ambient=DUSK)
    box = 6, 9, 2, 17, 19, 8
    c.room(*box, floor="station_planks", walls="station_brick", ceil="station_planks")
    c.sky(*station.SKY)
    # A dark band behind the high beam and a darker panel behind the paper.
    for side in "ns":
        kits.patch(c, box, side, 6, 2, 17, 4, "station_iron")
        kits.patch(c, box, side, 6, 4, 17, 6, "hub_stone")
    kits.patch(c, box, "n", 7, 2, 11, 4, "hub_stone")
    kits.patch(c, box, "w", 9, 5, 14, 6, "hub_stone")
    for y in (9, 14, 18):
        kits.patch(c, box, "up", 6, y, 17, y+1, "station_iron")
        kits.patch(c, box, "e", y, 2, y+1, 8, "station_iron")
    kits.patch(c, box, "e", 9, 2, 19, 3, "station_planks")
    station.window(c, "n", 7, 19, 4, 4, 2)
    c.side(6, 9, 2, 17, 19, 4, "w", "station_plain")
    c.side(6, 15, 5, 17, 16, 7, "e", "station_plain")
    c.add("""
plate at=10,12.5,2 id=here ev=10
plate at=13.5,18.45,2 id=there
still at=6,15.5,5.2 dir=+x in=here
logic at=1,1,1 in=here,there id=both ev=11
trace here -z 9.4,13.4,2 6,13.4,2
trace here -x 6,13.4,2 6,13.4,5.2 6,15.1,5.2
trace here -z 10.6,12.5,2 11.6,12.5,2 11.6,19,2
trace there -z 14.1,18.45,2 15.3,18.45,2 15.3,19,2
""")
    c.write("-x", 6, 9.6, 5.1, "TRY YOUR WEIGHT", .5, face="station")
    # The paper is still open at reading height. There is no weight on the chair.
    c.prop("wooden_chair", 9.39, 18.34, 2, 270)
    c.prop("newspaper", 9.39, 17.78, 3.14, 3, "up=+y")
    c.prop("waiting_table", 8.3, 17.98, 2, 217)
    c.prop("suitcase", 10.37, 18.44, 2, 243)
    station.bracket(c, 6.53, 19, 4.27, 270)
    c.add("glow 9.77 16.57 3.89 1.17 1.56 2.25")
    c.add("glow 10.14 12.14 4.88 2.1 3.39 5.2")
    c.add("glow 8.93 10.48 4.2 2.62 1.87 .87")
    hub.bench(c, 9.2, 9.4, 2, 90, style=3, width=2.8)
    c.prop("luggage_rack", 9.2, 9, 3.36, 90)
    c.prop("steamer_trunk", 16.47, 9.92, 2, 176)
    station.bracket(c, 17, 10.4, 4.07, 180)
    c.log("+x", 17, 13, 3)
    c.add("glow 15.91 11.81 3.84 1.35 1.54 1.62")
    for x in (11.54, 15.46):
        station.bracket(c, x, 19, 4.06, 270)
    c.write("+y", 12.11, 19, 5.24, "WAY OUT", .8, face="station")
    way_in(c, 13.5, 9, 2, "s")
    way_out(c, 13.5, 19, 2, "n", puzzle="both")
    return c, """
wait 40
go 13.5 9.6
turn 100 4
shot door
go 10.6 12.5
wait 20
shot lit
expect sig here
go 12.4 12.5
wait 10
expect !sig here
aim 17 15.5 6
fire 0
aim 6 12.5 3
fire 1
expect linked
shot ready
go 10.5 12.5
wait 20
expect sig here
shot kept
go 12.6 12.6
wait 60
expect sig here
turn 180 -20
shot ghost
go 13.5 18.2
expect sig both
wait 20
go 13.5 22.4
expect done
cam back 15.5 18 3.6 230 -8
cam slate 15.14 11.5 3.6 0 -3
cam reader 10.56 15.52 3.6 121 -11
cam reverse 13.5 18.69 3.6 244 -8
"""


@region("s7_dead_reckoning", "DEAD RECKONING")
def dead_reckoning():
    """One crate, and two things to do with it: it has to lie on the scale at the
    far end of the cutting, and it is the only step up to the signal box. It can be
    both if it is stopped in full flight, stood on, and then let go. The lever puts
    out the lamp and opens the curtain before the scale: a crate that gets there
    before somebody is up at the lever comes back."""
    c = Place("DEAD RECKONING", 26, 31, 21, exposure=1.2, ambient=DUSK)
    c.sky(*station.SKY)
    dock, cabin, roof = 9, 11, 15
    hall = 6, 7, dock, 19, 15, roof
    # The cutting under the evening sky, with the dock in it.
    c.room(*hall, floor="void", walls="station_brick", ceil="sky")
    c.room(6, 7, 2, 19, 15, dock, floor="void", walls="station_brick")
    c.fill(6, 7, 2, 9, 12, dock, "station_brick")
    c.side(6, 7, dock, 9, 12, roof, "down", "station_snow")
    kits.patch(c, hall, "e", 7, dock, 15, roof, "sky")
    kits.patch(c, hall, "s", 10, dock, 19, roof, "sky")
    kits.patch(c, hall, "s", 9, dock, 10, roof, "station_iron")
    kits.patch(c, hall, "n", 7, cabin - 1, 19, cabin, "station_iron")
    for u in (7, 11, 15, 18):
        kits.patch(c, hall, "n", u, cabin, u + 1, roof, "station_iron")
    # A dark course under the beam makes its height over the cutting readable.
    for side in "ne":
        c.side(6, 7, 3, 19, 15, dock, side, "hub_stone")
    for x in (7, 11, 15, 18):
        c.side(x, 7, 2, x+1, 15, dock, "n", "station_iron")
    kits.patch(c, hall, "n", 6, 9, 19, 10, "hub_stone")
    c.paint(6, 11, dock - 1, 9, 12, dock, "+y", "station_iron")
    c.paint(8, 7, dock - 1, 9, 12, dock, "+x", "station_iron")
    c.side(6, 13, dock, 19, 14, dock + 2, "w", "station_plain")
    # The pocket at its far end.
    c.room(19, 12, 3, 22, 15, 7, floor="station_planks", walls="station_brick", ceil="station_iron")
    c.lamps(20, 13, 21, 14, 7, "station_lamp")
    station.bracket(c, 19, 11.5, 6.16, 180)
    station.bracket(c, 11.5, 15, 12.94, 270)
    # The chimney with its hatch: a hand gets in, and a crate out.
    c.room(3, 9, dock, 5, 10, 18, floor="station_plain", walls="station_iron", ceil="station_iron")
    c.fill(5, 9, dock, 6, 10, roof, "|")
    c.fill(5, 9, dock, 6, 10, dock + 2, ".")
    for side in ("n", "s"):
        c.side(5, 9, dock, 6, 10, roof, side, "station_iron")
        c.side(5, 9, dock, 6, 10, dock+2, side, "station_planks")
    c.side(5, 9, dock, 6, 10, dock+2, "down", "station_planks")
    c.prop("parcel_hatch", 6.01, 9.5, dock)
    c.add("glow 6.93 9.86 11.48 3.78 2.44 1.12")
    c.add("glow 5.48 9.5 10.5 4.65 2.91 1.07")
    # A pair of boot tracks turns into the opening. The return comes back
    # towards the edge with a much longer stride.
    for x, y, rot in ((7.39, 7.31, 0), (7.33, 7.86, 0), (7.22, 8.42, 0),
                      (7.06, 8.91, 1), (6.58, 9.19, 1), (6.09, 9.34, 1),
                      (5.61, 9.49, 1), (6.18, 9.73, 3), (6.69, 9.81, 3),
                      (7.27, 9.9, 3), (7.81, 10.25, 0), (7.97, 10.9, 0), (8.01, 11.51, 0)):
        c.add(f"decal -z 306 {x} {y} {dock} rot={rot} scale=.5 ink=854")
    # The signal box.
    booth = 7, 16, cabin, 15, 20, roof
    c.room(*booth, floor="station_planks", walls="station_brick", ceil="station_planks")
    for side in "ns":
        kits.patch(c, booth, side, 7, cabin, 15, cabin+1, "station_iron")
    kits.patch(c, booth, "n", 12, 12, 14, 14, "station_window")
    kits.patch(c, booth, "n", 8, 14, 11, 15, "hub_stone")
    c.write("+y", 8.11, 20, 14.24, "WAY OUT", .8, face="station")
    c.lamps(9, 18, 10, 19, roof, "station_lamp")
    c.fill(8, 15, cabin, 11, 16, cabin + 3, ".")
    for side in ("down", "up", "e", "w"):
        c.side(8, 15, cabin, 11, 16, cabin + 3, side, "station_iron")
    c.pane(12, 15, cabin, 15, 16, cabin + 3, frame="station_iron")
    c.add("""
still at=10,15,9.7 dir=-y in=!off
box at=4,9.5,17.2
pedestal at=11.6,16.6,11 p0=90 id=off
flush at=9.5,15.5,11 size=3,0.2,3
flush at=19.2,13.5,3 size=0.2,3,4 in=!off
plate at=21,13.5,3 id=weight ev=11
trace off +y 11.6,15,10.5 10,15,10.5 10,15,10.1
trace off +y 11.6,15,10.5 18.6,15,10.5 18.6,15,6
trace off +x 19,14.6,7.5 19,13.5,7.5 19,13.5,7.1
trace weight -z 14.5,16.5,11 14.5,19.5,11 9.5,19.5,11 9.5,20,11
glow 4 9.5 10.53 3.98 2.65 1.29
glow 4 9.5 14.5 2 1.4 .8
""")
    kits.patch(c, hall, "n", 12, 14, 15, 15, "hub_stone")
    c.write("+y", 12.08, 15, 14.32, "SIGNAL BOX", .57, face="station")
    # The signalman got up so fast the chair is still on its way over.
    c.prop("desk", 12.86, 19.05, cabin, 270)
    c.prop("desk_lamp", 13.47, 19.03, cabin+.77, 229)
    c.prop("papers", 12.58, 19.02, cabin+.77, 278)
    c.prop("wooden_chair", 13.42, 18.11, cabin+.46, 273, "up=-y")
    c.add("glow 13.16 18.73 12.48 1.32 1.42 .66")
    c.prop("signal_mast", 12.53, 16.49, cabin, 270, "in=off")
    station.stove(c, 15, 18.23, cabin, 180)
    station.bracket(c, 6, 11.54, dock+3.22, 0)
    station.bracket(c, 11.58, 20, 13.11, 270)
    still_snow(c, 13, 11, 4, 12, 8, 10, 200)
    way_in(c, 7.5, 7, dock, "s")
    way_out(c, 9.5, 20, cabin, "n", puzzle="weight")
    side_way(c, 7, 18.5, cabin, "w")
    return c, """
wait 60
cam approach 7.5 6.8 10.6 90 -7
go 7.5 7.8
cam steps 7.5 7.8 10.6 90 -13
cam prints 8.47 8.48 10.6 150 -22
turn 70 -4
shot door
turn 28 -18
shot pocket
turn 150 0
shot chimney
# out of the chimney and across: the crate stops in the light at full speed
go 7.4 9.5
aim 4.8 9.5 9
shot hatch
fire 0
go 8.2 10.2
aim 6 13.5 10
fire 1
expect linked
wait 240
print
turn 60 -10
shot flight
go 8.4 11.8
hop 2 9.6 13.4
until ground
print
go 9.6 13.1
turn 90 5
shot stand
hop 6 9.6 15.6
until ground
print
go 12.6 18.6
turn 315 -12
wait 30
shot cabin
go 10.6 16.9
aim 11.6 16.6 12
wait 20
turn 270 -34
shot lever
aim 11.4 16.4 11.6
use
turn 285 -34
wait 80
expect sig weight
go 12 18
go 13.4 16.4
turn 340 -30
shot scale
go 9.5 19
go 9.5 23.4
expect done
cam all 17 8 13.5 150 -12
cam chair 10.81 17.34 12.6 26 -14
cam side 10.66 18.5 12.6 180 6
cam reverse 9.62 19.75 12.6 274 -8
"""


@region("s8_skyhook", "SKYHOOK")
def skyhook():
    """A cavern of ice below the station, two landings and one bridge. The second
    landing is two metres higher than the bridge, and whoever moves the bridge
    while standing on it falls: unless they stand on something else."""
    c = Place("SKYHOOK", 35, 23, 17, exposure=1.3, ambient=(.04, .055, .08))
    near, far, roof = 7, 9, 14
    hall = 4, 7, 2, 24, 20, roof
    c.room(*hall, floor="void", walls="hub_stone", ceil="station_iron")
    # The beams cross below the ice, with nearly black stone behind them.
    for side in "nesw":
        first, _, end, _ = kits.bounds(hall, side)
        kits.patch(c, hall, side, first, 9, end, roof, "station_ice_wall")
        for u in range(first+1, end, 5):
            kits.patch(c, hall, side, u, 2, u+1, roof, "station_iron")
    for x in (6, 11, 16, 21):
        kits.patch(c, hall, "up", x, 7, x+3, 20, "station_ice_wall")
        c.add(f"glow {x+1.5} 18.5 11.38 .89 4.82 10.8")
    c.add("glow 14 8.61 11.8 .86 5.42 11.1")
    # Frost has grown down around the leaks above the work platforms.
    for x, y in ((12.4, 17.36), (18.07, 10.5)):
        c.prop("ice_block", x, y, roof-.02, 134, "scale=1 up=-z in=still_snow")
        still_snow(c, x, y, 4.5, 2.4, 2.37, 8, 44)
    kits.patch(c, hall, "e", 14, 12, 17, 13, "hub_stone")
    c.write("+x", 24, 16.89, 12.24, "WAY OUT", .8, face="station")
    # The landings.
    c.fill(8, 7, near - 1, 12, 11, near, "station_iron")
    c.side(8, 7, near, 12, 11, roof, "down", "station_planks")
    c.fill(21, 14, far - 1, 24, 17, far, "station_iron")
    c.side(21, 14, far, 24, 17, roof, "down", "station_planks")
    # A pier beside the upper way. From the landings one sees past it; whoever comes
    # flying out of the western tile does not see the eastern one behind it, and so
    # cannot lead the bridge back under their own feet.
    c.fill(17, 16, 2, 18, 18, roof, "station_iron")
    # Where the bridge comes from, far below, and where it can come out.
    for side, u, z in (("e", 18, 3), ("s", 12, near - 1), ("w", 15, far - 1)):
        kits.patch(c, hall, side, u - 1, z - 1, u + 2, z + 3, "station_iron")
    c.side(4, 18, 3, 24, 19, 5, "e", "station_plain")
    c.side(12, 7, near - 1, 13, 20, near + 1, "s", "station_plain")
    c.side(4, 15, far - 1, 24, 16, far + 1, "w", "station_plain")
    c.add("""
bus at=4,18.5,4 dir=+x
still at=4,13.5,7.7 dir=+x
box at=9,8.5,7
trigger at=22.5,15.5,9 size=2.6,2.6,2 ev=11
glow 22.5 18.5 5 1.2 1.5 2
glow 6 15.5 9.5 1.2 1.5 2
glow 13.5 9 7.4 1.2 1.5 2
glow 14 13 3 1 1.8 2.6
""")
    # The last shovelful has taken the shovel over the edge with it.
    c.prop("shovelful", 9.64, 10.68, near)
    c.prop("snow_shovel", 9.99, 11.47, 6.62, -48, "up=+x")
    c.add("glow 10.83 11.71 6.96 3.42 2.21 1.56")
    station.bracket(c, 24, 13.58, 11.17, 180)
    station.lamp(c, 8.5, 10.4, near, 0)
    station.lamp(c, 23.4, 16.5, far, 180)
    way_in(c, 10.5, 7, near, "s")
    way_out(c, 24, 15.5, far, "e")
    return c, """
wait 60
go 10.5 7.8
turn 60 -8
shot door
go 11.4 10.4
turn 40 -14
shot edge
aim 24 18.5 4
fire 0
go 10 9
turn 0 -20
aim 12.5 7 7
print
fire 1
expect linked
turn 90 -20
shot bridge
go 9.8 9.4
aim 9 8.5 7.4
use
expect holding
go 11.6 9.4
turn 90 -38
slide 12.5 9.4
slide 12.5 12.2
wait 20
print
shot hung
until ground
turn 90 -10
hop 4 12.5 13.6
until ground
print
aim 4 15.5 9
wait 20
shot stand
fire 1
wait 20
print
shot moved
turn 90 0
hop 6 12.6 15.5
until ground
print
turn 0 -5
shot upper
go 22 15.5
go 27.4 15.5
expect done
cam all 5 8 11.5 40 -20
cam shovel 10.57 10.54 8.6 116 -44
cam bank 10.58 9.52 8.6 129 -39
cam reverse 23.39 15.45 10.6 200 -13
"""


@region("s9_return_ticket", "RETURN TICKET")
def return_ticket():
    """The building throws people across this hall, into a pillar of still light. Who
    hangs there has all their speed and all the time in the world: to cut a way
    in ahead and a way out up there, and only then to go on."""
    c = Place("RETURN TICKET", 27, 27, 25, exposure=1.2, ambient=DUSK)
    c.sky(*station.SKY)
    floor, gallery, roof = 9, 14, 21
    hall = 12, 9, floor, 21, 21, roof
    c.room(*hall, floor="station_cobbles", walls="station_brick", ceil="station_iron")
    for side in "we":
        kits.patch(c, hall, side, 9, floor, 21, floor+1, "station_iron")
        for y in (9, 14, 20):
            kits.patch(c, hall, side, y, floor, y+1, roof, "station_iron")
    kits.patch(c, hall, "s", 12, floor+1, 21, roof, "hub_stone")
    for x in (12, 15, 20):
        kits.patch(c, hall, "s", x, floor, x+1, roof, "station_iron")
    kits.patch(c, hall, "w", 11, 17, 14, 18, "hub_stone")
    c.write("-x", 12, 11.11, 17.24, "WAY OUT", .8, face="station")
    kits.patch(c, hall, "n", 12, 10, 21, 12, "hub_stone")
    kits.patch(c, hall, "n", 12, floor, 21, floor + 1, "station_iron")
    # The shaft, and the wall it throws one out of.
    c.room(16, 12, 2, 17, 14, floor, floor="station_iron", walls="station_iron")
    # The gallery, and the ledge below the first tile, on which one lands and runs in.
    c.fill(12, 9, gallery - 1, 15, 15, gallery, "station_iron")
    c.side(12, 9, gallery, 15, 15, roof, "down", "station_planks")
    c.fill(19, 17, 10, 21, 18, 11, "station_iron")
    for side, u, z in (("e", 17, 11), ("e", 12, 17), ("w", 17, 13)):
        kits.patch(c, hall, side, u - 1, z - 1, u + 2, z + 3, "station_iron")
    c.side(12, 17, 11, 21, 18, 13, "e", "station_plain")
    c.side(12, 12, 17, 21, 13, 19, "e", "station_plain")
    # A third tile, and what it looks at.
    kits.patch(c, hall, "w", 18, 17, 21, 21, "station_iron")
    c.side(12, 19, 18, 21, 20, 20, "w", "station_plain")
    nook(c, 21, 18, 13, 24, 21, 17)
    c.log("+x", 24, 21, 14)
    # The great window behind it all.
    for u in (13, 17):
        station.window(c, "n", u, 21, 12, 3, 7)
    c.add("""
pair at=16.5,13,2 dir=-z up=+y size=1,2,0 p0=1
pair at=12,17.5,14 dir=-x size=1,2,0 p0=1
flush at=12.5,17.5,12.8 size=0.2,1.4,2.4
still at=16,17.5,21 dir=-z
trigger at=13.5,12,14 size=3,6,2 ev=11
""")
    # The barrow stopped. Its load is still rising past the tall sashes.
    c.prop("station_cart", 14.31, 15.96, floor, 287)
    c.prop("open_case", 15.89, 17.39, 10.08, 247)
    c.prop("suitcase", 15.68, 17.47, 11.92, 24, "up=+x")
    c.prop("hatbox", 16.03, 17.73, 16.47, -36, "up=-y")
    c.prop("suitcase", 16.12, 17.36, 18.47, 74, "up=-z")
    still_snow(c, 16, 17.5, floor, 2.4, 2.4, 11.75, 113)
    c.add("glow 16.23 15.39 11.34 3.2 4.51 7.8")
    c.add("glow 16.21 15.88 17.43 2.28 3.36 6.05")
    c.add("glow 16.5 13 6.5 1.21 3.27 6.06")
    station.bracket(c, 12, 10.56, 16.1, 0)
    station.bracket(c, 12, 14.54, 16.1, 0)
    station.lamp(c, 12.6, 20.4, floor)
    station.lamp(c, 20.4, 9.6, floor, 180)
    c.prop("bridge_rail", 14.91, 10.1, gallery, 0)
    way_in(c, 18.5, 9, floor, "s")
    way_out(c, 12, 12.5, gallery, "w")
    side_way(c, 13.5, 9, gallery, "s")
    return c, """
wait 60
go 18.5 9.8
turn 110 14
shot door
turn 60 20
shot east
go 16.5 10.6
turn 90 -50
shot shaft
go 16.5 13
until held 300
wait 30
turn 90 0
shot hang
aim 21 17.5 12
shot ahead
fire 0
aim 21 12.5 18
shot above
fire 1
expect linked
wait 20
jump
until near 14 12.5 14 2.2
until ground
shot arrived
go 13 12.5
go 8.6 12.5
expect done
cam all 19.8 10 16 130 -18
cam slate 22.15 19.5 14.6 0 -3
cam load 17.87 14.8 10.6 128 14
cam reverse 12.48 12.34 15.6 32 -9
cam side 13.59 13.66 15.6 264 6
"""


@region("s_call", "ONE STEP")
def one_step():
    """Three halls in a row under one roof, and a call that hangs in still light. It
    is faster than anybody can walk, so its way has to be laid before it is let
    go: from one light to the next, and at last out of the last one.

    call..at2..at3: whenever it has been held in the next light, that is where it
    comes back to if it gets lost (held2, held3: it hangs there and is not only
    passing, for which 45 ticks are enough: one that flies through is out again
    after 22). heard: it has arrived. Seven seconds later, as long as a chord is held
    in the music, time goes on: freed, and that is remembered."""
    c = Place("ONE STEP", 28, 49, 18, exposure=1.2, detail=-1, ambient=(.05, .06, .085))
    c.sky(*station.SKY)
    floor, high, roof = 4, 9, 15
    whole = 6, 11, floor, 22, 41, roof
    # Three sidings under an open roof. The dark course follows each beam
    # uninterrupted, even where the brick piers and windows above it change.
    c.room(*whole, floor="station_cobbles", walls="station_brick", ceil="sky")
    for side in "we":
        kits.patch(c, whole, side, 11, floor, 41, 7, "hub_stone")
        kits.patch(c, whole, side, 11, 7, 41, 8, "station_iron")
        kits.patch(c, whole, side, 11, 13, 41, roof, "station_iron")
        for y in (11, 18, 20, 28, 30, 35, 40):
            kits.patch(c, whole, side, y, 7, y+1, roof, "station_iron")
        for y in (14, 24, 32):
            kits.patch(c, whole, side, y, 10, y+2, 12, "station_window")
    for side in "ns":
        kits.patch(c, whole, side, 6, floor, 22, high, "hub_stone")
    kits.patch(c, whole, "down", 18, 20, 20, 29, "station_rails")
    kits.patch(c, whole, "down", 8, 12, 11, 19, "station_snow")
    kits.patch(c, whole, "down", 8, 20, 11, 29, "station_snow")
    # The first screen, with the ticket window; the second one of bars.
    c.fill(6, 19, floor, 22, 20, floor + 4, "station_brick")
    c.fill(8, 19, floor + 1, 11, 20, floor + 2, ".")
    c.fill(12, 19, floor, 15, 20, floor + 3, ".")
    c.fill(6, 29, floor, 22, 30, floor + 5, "|")
    c.fill(8, 29, floor, 11, 30, floor + 3, ".")
    # Brick at its western end: from hall 1 one could shoot through the ticket window
    # and the bars at the tile beyond them, and lay a way past hall 2.
    c.fill(6, 29, floor, 8, 30, floor + 5, "station_brick")
    # The tracks that the mail falls on.
    c.room(18, 24, 2, 21, 28, floor, floor="void", walls="station_brick")
    # The gallery, a pier on it, and behind the wall the last waiting room.
    c.fill(6, 36, high - 1, 22, 41, high, "station_iron")
    c.side(6, 36, high, 22, 41, roof, "down", "station_planks")
    c.fill(13, 36, high, 16, 37, high + 3, "station_iron")
    c.room(11, 42, high, 19, 46, high + 4, floor="station_ice", walls="station_ice_wall", ceil="station_ice_wall")
    c.fill(14, 41, high + 1, 15, 42, high + 2, ".")
    c.fill(16, 41, high, 19, 42, high + 3, ".")
    kits.patch(c, whole, "n", 13, high, 16, high + 3, "station_ice_wall")
    # A ticket window in a black wall. Two lanterns mark the door alongside.
    c.paint(6, 19, 4, 22, 20, 7, "-y", "hub_stone")
    c.paint(6, 19, 7, 22, 20, 8, "-y", "station_iron")
    for x in (7, 11, 15, 20):
        c.paint(x, 19, 4, x+1, 20, 8, "-y", "station_iron")
    for x in (11, 15):
        c.paint(x, 19, 6, x+1, 20, 7, "-y", "station_lamp")
    c.write("+y", 8.16, 19, 7.24, "TICKETS", .77, face="station")
    c.add("glow 9.5 18.41 6.22 1.42 .97 .43")
    # Leave both the passing light and its sightline through the bars clear.
    kits.patch(c, whole, "down", 11, 34, 22, 36, "hub_stone")
    for x in range(12, 22, 2):
        kits.patch(c, whole, "down", x, 34, x+1, 36, "station_planks")
    # Nobody walks into them; the smokebox leaves room for a shot at the far wall.
    c.prop("engine_front", 15.3, 34.67, floor, 180, "size=3.8,1.7,2.6 p7=1")
    c.prop("tender", 19.8, 34.67, floor, 180, "size=3,1.7,2.6 p7=1")
    # The first thaw comes as the call reaches the train. The puff disperses.
    c.prop("frozen_steam", 14.29, 34.67, floor+3.74, 180, "in=!at3 p6=1")
    c.add("glow 11.92 34.67 7.04 5.16 3.67 1.86")
    c.add("glow 16.43 32.61 6.43 2.91 3.03 3.47")
    # The minute hand is stopped immediately above the last aperture.
    kits.patch(c, whole, "n", 13, 12, 16, 15, "hub_stone")
    c.prop("great_clock", 14.5, 40.99, 12, 270, "in=freed")
    c.add("glow 14.5 38.83 13.3 6.98 6.07 4.63")
    for x in (11, 18):
        kits.patch(c, whole, "n", x, 12, x+1, 15, "station_iron")
    # Behind the closed door the bed would consume as much of the frame as
    # the clock. Reveal it intact at the first tick, then let it break open.
    c.prop("ice_block", 14.5, 45.04, high, 270, "in=freed p6=1")
    c.prop("tea_drop", 13.15, 44.07, high+.01, 241, "in=freed p6=1")
    # Where it goes in, and where it comes out again.
    c.side(17, 11, floor, 18, 19, floor + 2, "n", "station_plain")
    c.side(9, 11, floor, 10, 19, floor + 2, "s", "station_plain")
    c.side(9, 30, floor, 10, 41, floor + 2, "n", "station_plain")
    c.side(6, 32, floor, 22, 33, floor + 2, "w", "station_plain")
    c.side(6, 32, floor, 22, 33, floor + 2, "e", "station_plain")
    c.side(6, 36, high, 22, 37, high + 2, "w", "station_plain")
    c.side(14, 37, high, 15, 41, high + 2, "s", "station_plain")
    c.add("""
call at=17.5,15.5,5.5 dir=+y p3=5.0 in=!at2
still at=6,15.5,5.5 dir=+x in=!at2
trigger at=9.5,24.3,5 size=1,1.4,1 p1=1 id=come2
logic at=1,1,1 p0=3 p1=45 in=come2 id=held2
logic at=1,1,1 p0=1 in=held2 id=at2 ev=10
door at=13.5,19.5,4 size=3,0.3,3 in=at2
call at=9.5,24.2,5.5 dir=+y p3=5.0 in=at2,!at3
still at=6,24.5,5.5 dir=+x in=!at3
plate at=7.5,24.5,4 id=stand
logic at=1,1,1 p0=2 in=stand,at3 id=gate
door at=9.5,29.5,4 size=3,0.3,3 in=gate
still at=19.5,20,5.5 dir=+y in=!off
box at=19.5,26,5.35 in=never
trigger at=19.2,32.5,5 size=1.4,1,1 p1=1 id=come3
logic at=1,1,1 p0=3 p1=45 in=come3 id=held3
logic at=1,1,1 p0=1 in=held3 id=at3 ev=11
call at=19.2,32.5,5.5 dir=+x p3=5.0 in=at3,!arrived,!freed
pedestal at=18.5,37.6,9 p0=240 id=off
still at=6,39.5,10.5 dir=+x in=!leave
logic at=1,1,1 p0=3 p1=300 in=freed id=leave
trigger at=14.5,44,10 size=2,1.6,1.4 p1=1 id=heard
logic at=1,1,1 p0=1 in=heard id=arrived ev=12
logic at=1,1,1 p0=3 p1=420 in=arrived id=breaks
logic at=1,1,1 p0=1 p4=1 in=breaks id=freed
door at=17.5,41.5,9 size=3,0.3,3 in=freed
soul at=14.5,45.2,10.5 to=14.5,45.2,10.8 p3=0.05 p5=3 size=0.5,0,0
done at=14.5,44,9 size=6,3,3 p1=1 id=over
trace stand -z 7.5,25.1,4 7.5,28.6,4 8,28.6,4
trace off -z 18.5,37.2,9 18.5,36.2,9
glow 14.5 44 11.6 .5 1.1 2
""")
    # Where it will fly from each of its lights: a line on the ground to the wall, lit
    # as long as it is there. The last one climbs the wall above its tile: from the
    # gallery the train hides what is on the ground.
    c.add("""
logic at=1,1,1 in=!at2 id=leg1
logic at=1,1,1 in=at2,!at3 id=leg2
logic at=1,1,1 in=at3,!arrived id=leg3
trace leg1 -z 17.5,16,4 17.5,19,4
trace leg2 -z 9.5,24.8,4 9.5,29,4
trace leg2 -z 9.5,30.2,4 9.5,36,4
trace leg3 -z 19.8,32.5,4 22,32.5,4
trace leg3 +x 22,32.5,6.1 22,32.5,8.9
""")
    # A window from the gallery into the last room, behind a shutter. Whoever hangs in
    # the last light stands before it, and it goes up when the call has arrived.
    c.pane(11, 41, high, 14, 42, high + 3, frame="station_ice_wall")
    c.add("door at=12.5,40.88,9 size=3,.2,3 in=arrived")
    # The fourth beam lets go five seconds after the call. For those five
    # seconds the player can watch snow fall through the light at eye level.
    c.add("""
lit freed
glow 14.5 43.6 10.84 13.6 7.18 1.71 2
glow 17.3 40.16 10.57 10.41 4.68 .94 2
glow 14.5 39.78 13.25 11.6 5.31 1.23 2
glow 10.16 38.24 11.57 9.32 4.33 1.09 2
glow 15.24 32.43 7.24 12.16 5.97 1.54 2
glow 10.2 23.48 7.3 13.1 6.4 1.48 2
glow 15.64 17.54 6.31 12.73 6.15 1.78 2
""")
    # On the jump to the gallery the renderer draws both levels at once.
    # Keep the tightest flurry inside the last few metres of the beam.
    for y, depth, flakes in ((15, 8, 49), (24.5, 9, 17), (33, 6, 15)):
        c.add(f"motes at=14,{y},4 size=15,{depth},10.5 p0={flakes} p1=1 p2=0xfed p3=151 in=freed")
    c.add("""
motes at=14,38.5,9 size=15,4.9,5.8 p0=16 p1=1 p2=0xfed p3=152 in=freed
motes at=14.19,40.06,9.38 size=2.37,1.52,3.58 p0=22 p1=1 p2=0xacf p3=162 in=freed
motes at=14.47,44.77,9 size=4.12,2.28,3.9 p0=15 p1=1 p2=0x8bd p3=98 in=freed
""")
    way_in(c, 13.5, 11, floor, "s")
    w = Way(c, 19, 44.5, high, "e")
    rib(w, 0, 1)
    shell(w, 1, 1 + PASSAGE)
    gate(w, 1 + PASSAGE, 2, "on2")
    c.add("door at=%s size=%s in=on2" % (w.point(.5), w.size(.3, 3, 3)))
    # Only in the waiting room beyond the last beam, where it cannot be
    # mistaken for the wire of a call button.
    kits.yarn(c, "halt", [(16.5, 42.5, high), (16.5, 43.5, high), (14.5, 43.5, high),
                          (14.5, 45.5, high)])
    kits.yarn(c, "halt", [(14.5, 46, 9.5), (14.5, 46, 10.5), (16.5, 46, 10.5)], "+y")
    return c, """
cam frost 16.73 42.86 10.61 128 -10
wait 60
go 13.5 11.8
turn 75 8
shot door
turn 50 0
shot call
# its way through the ticket window, and then my place for its place
go 13.5 12.4
aim 17.5 19 5
fire 0
aim 9.5 11 5
fire 1
expect linked
go 7.6 13.6
turn 90 0
push f 60
expect held
until sig at2 400
shot sent
# the next light but one holds the mail
go 7.6 17.6
go 13.5 17.6
go 13.5 21
turn 60 0
shot second
go 18.7 21.4
turn 0 0
push f 5
until held 60
wait 40
turn 90 0
shot mail
cam steam 18.2 22.55 5.6 112 11
push jl 20
go 17 21.6
# its way through the hall behind the bars; the scale lies in its light
go 16.6 24
go 16 27.6
aim 9.5 41 5
wait 10
shot bars
fire 0
aim 6 32.5 5
fire 1
expect open 1
wait 20
go 13 27.6
go 7.5 27.4
slide 7.5 25
until held 60
expect sig stand
expect held
turn 60 0
until sig at3 600
turn 60 6
shot third
# up to the gallery, by a cut of my own
go 9.5 27
go 9.5 31.5
turn 25 14
shot hall
cam engine 11.31 30.51 5.6 52 11
go 18 30.8
aim 6 36.5 10
fire 1
aim 6 32.5 5
fire 0
expect linked
go 7 32.5
slide 5.5 32.5
wait 10
print
# the way of the call, and the lever
go 17.6 38
aim 14.5 37 10
shot pier
fire 1
go 20.6 36.5
aim 22 32.5 5
shot below
fire 0
expect linked
go 18.6 38.6
aim 18.5 37.6 10
use
turn 200 0
wait 90
shot comes
wait 60
print
# one step
go 17 38
go 12.4 38
turn 40 0
shot last
cam midnight 13.65 37.28 10.6 84 26
cam siding 18.9 36.8 10.6 235 -25
cam quiet 12.4 39.5 10.6 45 0
turn 90 0
push f 18
until held
film goes 60 10
turn 45 0
film wakes 640 80
until sig heard
cam ice 17.6 42.76 10.6 146 -10
cam arrival 13.65 37.28 10.6 84 26
cam flurry 12.4 39.5 10.6 45 0
wait 60
shot heard
until sig freed 500
wait 60
cam stroke 13.65 37.28 10.6 84 26
cam awake 17.6 42.76 10.6 146 -10
until loose
go 17.5 40.2
go 17.5 43.6
turn 150 0
shot room
cam reverse 18.72 44.52 10.6 206 -3
expect done
"""


# Three rooms for people who want more. Each hangs on gate 3 of the one it grows
# out of, and its end leads back to its beginning.

def way_back(c, x, y, z, side, x2, y2, z2, side2, number=7):
    """A passage of the building from the end of a side room to its first landing,
    open once the end has been reached. x, y: middle of its foot on the wall."""
    for px, py, pz, s in ((x, y, z, side), (x2, y2, z2, side2)):
        c.add("pair at=%g,%g,%g dir=%s size=1.6,2.4,0 p0=%d in=back" % (px, py, pz + 1.2, Way.LOOK[s], number))


@region("s10_skipping_stone", "SKIPPING STONE")
def skipping_stone():
    """Crates cross this gorge faster than one can look, two metres are missing on
    either side of wherever one stops them, and there is never more than one. So
    it has to be a step twice: jump off it, and let it overtake."""
    c = Place("SKIPPING STONE", 22, 20, 26, exposure=1.2, ambient=DUSK)
    c.sky(*station.SKY)
    bank, roof = 8, 17
    gorge = 7, 8, 2, 15, 16, roof
    c.room(4, 8, bank, 7, 12, roof, floor="station_snow", walls="station_brick", ceil="sky")
    c.room(*gorge, floor="void", walls="station_brick", ceil="sky")
    kits.patch(c, gorge, "s", 7, bank, 15, roof, "sky")
    kits.patch(c, gorge, "s", 7, bank - 1, 15, bank, "station_iron")
    kits.patch(c, gorge, "e", 8, bank + 4, 16, roof, "sky")
    c.paint(6, 8, bank - 1, 7, 12, bank, "+x", "station_iron")
    # Looking along the chute, the three patches of glaze stand out on one
    # dark wall. The far abutment carries a single light above the landing.
    kits.patch(c, gorge, "n", 7, 3, 15, 11, "hub_stone")
    for x in (7, 11, 14):
        kits.patch(c, gorge, "n", x, 2, x+1, roof, "station_iron")
    kits.patch(c, gorge, "e", 10, 3, 15, bank, "hub_stone")
    # The far bank.
    c.room(15, 10, bank, 19, 15, bank + 4, floor="station_snow", walls="station_brick", ceil="station_iron")
    c.lamps(16, 12, 18, 13, bank + 4, "station_lamp")
    station.bracket(c, 15, 9.52, bank+2.09, 180)
    c.add("glow 16.77 12.53 10.81 2.85 1.81 .67")
    # A spare reel has slipped off the bank beside the bolted winch.
    c.prop("cable_drum", 8.46, 10.02, bank-.62, 247, "scale=1")
    c.prop("winch", 6.44, 8.49, bank, 118)
    c.add("glow 7.48 10.08 9.38 2.79 2.85 3.43")
    still_snow(c, 10.99, 12, 4, 7.94, 7.98, 12.7, 127)
    # The chimney that throws the crates.
    c.room(5, 12, 2, 6, 13, 23, floor="station_iron", walls="station_iron", ceil="station_iron")
    # The light above, and the two places below where it can come out.
    kits.patch(c, gorge, "n", 8, bank - 2, 15, bank + 2, "station_iron")
    kits.patch(c, gorge, "n", 9, bank + 3, 12, bank + 7, "station_iron")
    c.side(10, 8, bank + 4, 11, 16, bank + 6, "n", "station_plain")
    c.side(9, 8, bank - 1, 10, 16, bank + 1, "n", "station_plain")
    c.side(12, 8, bank - 1, 14, 16, bank + 1, "n", "station_plain")
    c.add("""
box at=5.5,12.5,21.6
pair at=5.5,12.5,2 dir=-z up=+x size=0.8,0.8,0 p0=1
pair at=7,12.5,8.61 dir=-x size=0.8,0.8,0 p0=1
still at=10.5,8,13.13 dir=+y
done at=17,12.5,8 size=3.6,4.6,3 p1=1 id=over
logic at=1,1,1 in=over p0=1 p4=1 id=solved
logic at=1,1,1 in=over,solved p0=2 id=back
trigger at=9.2,12.5,8.85 size=1.2,1.2,0.4 ev=10
trigger at=13,12.5,8.4 size=2.4,1.2,0.4 ev=11
""")
    # All three clocks have rung. Catch the visitor on the bank, even at
    # the end by the bed, before they can turn straight back through the pair.
    c.log("+y", 15, 15, 9, reach=4.8)
    c.prop("bed", 16.84, 10.66, bank)
    for x, z, angle in ((16.11, 8.7, 64), (16.83, 9.39, 97), (17.58, 8.9, 116)):
        c.prop("jumping_alarm", x, 10.67, z, angle)
    c.add("glow 16.63 11.29 10.11 3.58 1.75 .69")
    c.add("glow 16.57 14.2 10.41 2.68 2.48 1.9")
    way_back(c, 19, 12.5, bank, "e", 4, 10.4, bank, "w")
    way_in(c, 5.5, 8, bank, "s")
    return c, """
wait 60
go 5.5 9
turn 45 0
shot door
cam loose 5.4 9.2 9.6 17 -16
wait 100
shot flies
turn 60 20
shot wall
aim 10.5 16 13
fire 0
go 6.6 9.5
aim 9.5 16 8
wait 60
fire 1
expect linked
wait 240
print
shot stopped
cam crossing 5.86 10.15 9.6 24 4
go 4.7 10.8
turn 18 -10
hop 33 9.2 12.3
until ground
print
go 8.8 12.4
aim 12.3 16 7.3
wait 20
shot aimed
push fr 9
push frj 1
push fr 8
fire 1
push fr 10
shot air
steer 13 12.5
expect alive
shot landed
wait 20
go 12.6 12.5
turn 0 -10
hop 8 16 12.5
until ground
expect near 16 12.5 8 1.5
turn 0 0
go 17 12.5
expect done
shot over
expect event 40
cam nobody 16.97 12.67 9.39 265 -7
cam slate 16.46 12.88 9.6 90 -2
cam reverse 17.68 12.45 9.6 184 1
"""


@region("s11_bootstrap", "BOOTSTRAP")
def bootstrap():
    """Two tiles in the floor, a crate that hangs in the light, a gallery four metres
    up and a scale on it. Only somebody who jumps off the crate falls far enough to
    get up there, and then the crate is not up there. But whoever rises through the
    light in front of it takes its place: it falls at their feet."""
    c = Place("BOOTSTRAP", 25, 30, 14, exposure=1.2, ambient=DUSK)
    c.sky(*station.SKY)
    floor, step, gallery, roof = 2, 4, 6, 11
    hall = 7, 8, floor, 15, 19, roof
    station.room(c, *hall, mood="waiting", seed=5)
    c.fill(7, 8, floor, 14, 10, step, "station_planks")
    c.fill(7, 10, floor, 9, 12, floor + 1, "station_planks")
    c.fill(7, 15, gallery - 1, 15, 19, gallery, "station_iron")
    c.side(7, 15, gallery, 15, 19, roof, "down", "station_planks")
    # A dark runner from the steps to the lip picks out both white insets.
    kits.patch(c, hall, "down", 9, 10, 12, 15, "hub_stone")
    kits.patch(c, hall, "s", 9, step, 12, 6, "hub_stone")
    kits.patch(c, hall, "n", 9, floor, 12, 5, "hub_stone")
    kits.patch(c, hall, "w", 8, 4, 19, 5, "station_iron")
    kits.patch(c, hall, "n", 7, gallery, 12, roof, "station_brick")
    kits.patch(c, hall, "n", 8, 8, 10, 10, "station_window")
    c.add("glow 10.61 11.21 7.06 2.52 3.42 5.66")
    c.add("glow 8.32 16.87 7.8 3.21 2.71 1.69")
    c.side(10, 10, floor, 11, 12, step, "down", "station_plain")
    c.side(10, 13, floor, 11, 15, step, "down", "station_plain")
    # Whatever is thrown in here comes back at the top.
    c.room(13, 12, floor - 1, 15, 14, floor, floor="void", walls="station_iron")
    # Someone emptied the pail into the pit.
    c.prop("broom_bucket", 14.34, 14.18, floor, 257)
    c.add("glow 13.9 13.4 3.4 1.48 2.29 3.91")
    station.bracket(c, 11.53, 19, 8.21, 270)
    still_snow(c, 8.64, 14.71, floor, 2.8, 5, 8.6, 53)
    # The room at the end.
    rib(Way(c, 13.5, 19, gallery, "n"), 0, 1)
    c.room(11, 20, gallery, 15, 24, gallery + 3, floor="station_planks", walls="station_brick", ceil="station_iron")
    c.lamps(12, 21, 14, 22, gallery + 3, "station_lamp")
    c.add("""
still at=10.5,19,4.2 dir=-y
box at=10.5,12.4,9
plate at=8.6,17,6 id=weight ev=11
logic at=1,1,1 in=weight,solved p0=2 id=open
door at=13.5,19.5,6 size=3,0.3,3 in=open
trace weight -z 9.2,17,6 13.5,17,6 13.5,19,6
done at=13,22,6 size=3.6,3.6,3 p1=1 id=over
logic at=1,1,1 in=over p0=1 p4=1 id=solved
logic at=1,1,1 in=over,solved p0=2 id=back
""")
    # All ready for the night, even the receiver.
    c.log("+y", 12, 24, 7, reach=3.8)
    c.prop("desk", 14.49, 22.28, gallery, 180)
    c.prop("night_call", 14.49, 22.28, gallery+.77, 180)
    c.add("glow 13.83 22.09 7.71 3.42 1.97 .71")
    way_back(c, 11, 22, gallery, "w", 7, 13.5, floor, "w")
    way_in(c, 15, 10.5, floor, "e")
    return c, """
wait 90
go 14.2 10.6
turn 150 10
shot door
cam pail 12.7 11.67 3.6 53 -22
go 10 12.6
go 9.4 11.4
turn 180 0
leap 7.8 11
go 8 10.8
leap 8 9
go 10.5 9.7
aim 10.5 11.3 2
fire 0
aim 10.5 14.2 2
shot plan
cam ledge 10.55 8.74 5.6 83 3
fire 1
expect linked
go 10.5 8.6
turn 90 0
hop 18 10.5 12.4
until ground
wait 20
shot stand
go 10.5 12.4
turn 270 -30
wait 20
hop 1 10.5 11.2
until held
expect near 10.5 14 2.4 0.5
aim 10.5 12.4 2.4
wait 40
shot hang
use
expect holding
turn 180 -10
wait 10
jump
push r 60
until ground
expect holding
shot up
go 10 17
aim 8.6 17 6.2
wait 20
use
wait 40
expect sig weight
go 13.5 17.6
shot open
cam reverse 13.5 18.51 7.6 235 -13
go 13.5 21
expect event 40
cam asleep 13.19 21.98 7.72 13 -28
cam slate 13.29 21.91 7.6 85 -2
cam return 13.62 22.39 7.6 198 -4
expect done
"""


@region("s12_floorless", "FLOORLESS")
def floorless():
    """The door up there opens two seconds after the scale down here goes down, and
    then the lift is gone from before it. There is no ledge. So one jumps before
    the door is open, and finishes the jump when it is."""
    c = Place("FLOORLESS", 21, 23, 15, exposure=1.2, ambient=DUSK)
    c.sky(*station.SKY)
    floor, top, roof = 2, 7, 12
    hall = 7, 8, floor, 14, 15, roof
    station.room(c, *hall, mood="hall", seed=4)
    kits.patch(c, hall, "n", 7, floor, 14, roof, "station_brick")
    kits.patch(c, hall, "n", 8, top - 1, 13, top, "station_iron")
    # Dark iron and a pair of guides carry the eye from lift to door.
    kits.patch(c, hall, "n", 9, floor, 12, top, "hub_stone")
    for x in (8, 12):
        kits.patch(c, hall, "n", x, floor, x+1, 10, "station_iron")
    kits.patch(c, hall, "n", 7, top+2, 14, top+3, "hub_stone")
    kits.patch(c, hall, "down", 9, 12, 12, 15, "station_iron")
    kits.patch(c, hall, "n", 9, 10, 12, 11, "station_iron")
    kits.patch(c, hall, "up", 7, 12, 9, 15, "sky")
    c.write("+y", 9.66, 15, 10.23, "LIFT", .85, face="station")
    # Two floors, two bells. Snow comes through the gap in the roof.
    c.prop("station_bell", 8.12, 15, 6.96, 270, "scale=1")
    c.prop("station_bell", 8.12, 15, 3.24, 270)
    c.add("glow 8.89 13.42 8.37 6.03 4.21 1.93")
    c.add("glow 11.42 12.47 4.32 1.77 2.45 3.51")
    station.bracket(c, 12.55, 15, 9.89, 270)
    still_snow(c, 8.27, 13.13, floor, 2.44, 3.65, 9.97, 48)
    # The room behind the door.
    rib(Way(c, 10.5, 15, top, "n"), 0, 1)
    c.room(8, 16, top, 13, 20, top + 3, floor="station_planks", walls="station_brick", ceil="station_iron")
    c.lamps(10, 17, 11, 18, top + 3, "station_lamp")
    c.add("""
box at=8.6,10.4,2.1
plate at=11.75,13.85,2 id=weight ev=10
lift at=10.5,13.7,2.06 size=1.6,2.4,0.2 to=10.5,13.7,7 p3=4.0 in=!weight
logic at=1,1,1 in=weight p0=3 p1=120 id=late
logic at=1,1,1 in=late,solved p0=2 id=open
door at=10.5,15.5,7 size=3,0.3,3 in=open
still at=7,14.3,9.25 dir=+x
trace weight -z 12.4,13.85,2 13.4,13.85,2 13.4,15,2
trace weight +y 13.4,15,2 13.4,15,7.5
trace late +y 13.4,15,7.5 13.4,15,8.6 12.2,15,8.6
done at=10.5,18,7 size=4.6,3.6,3 p1=1 id=over
logic at=1,1,1 in=over p0=1 p4=1 id=solved
logic at=1,1,1 in=over,solved p0=2 id=back
""")
    # A second that will never get as far as the minute hand.
    c.log("+y", 9, 20, 8, reach=3.8)
    c.prop("unfinished_second", 12.99, 17.84, 8.58, 180)
    c.add("glow 12.1 17.31 9.39 3.69 2.38 1.41")
    c.add("glow 10.27 19.23 8.53 1.37 1.92 2.81")
    way_back(c, 8, 18, top, "w", 7, 12, floor, "w")
    way_in(c, 10.5, 8, floor, "s")
    return c, """
wait 60
go 10.5 8.8
turn 80 24
shot door
cam shaft 12.57 9.51 3.6 114 12
# the crate calls the lift
go 9 9.4
aim 8.6 10.4 2.4
use
expect holding
go 11.7 12.4
aim 11.75 13.85 2.2
wait 20
use
wait 60
expect sig weight
turn 100 30
shot lift
go 10.5 12
go 10.4 13.4
aim 11.75 13.85 2.4
use
expect holding
turn 0 4
wait 120
expect lift 0 10.5 13.7 7 0.2
slide 10.5 13
turn 70 6
shot top
cam bell 10.51 13.14 8.6 157 -6
turn 0 0
# jump at the shut door, and let the crate go from there
push l 6
push lj 10
until held
wait 30
shot hang
expect holding
use
turn 30 -60
shot falls
until sig weight
wait 40
shot gone
cam wait 10.42 13.51 9.31 282 -63
turn 80 0
until sig open
wait 40
shot opens
jump
push f 30
until ground
expect near 10.5 16 7 1.5
go 10.5 17.6
expect event 40
cam moment 11.15 16.22 8.65 57 -3
cam slate 10.53 17.84 8.6 90 -2
cam reverse 10.52 16.19 8.6 262 -29
expect done
"""
