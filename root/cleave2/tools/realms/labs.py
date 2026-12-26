"""Rooms that nobody plays: each tries one of the rules of the world, with its
numbers. The host tests and the guest test run through them."""
from carve import Place
from regions import region


@region("lab_size", "SIZE")
def size():
    """Coarse stone in the west, plain in the north, fine in the east; plates of
    three classes, a crawlspace, and a passage of the building that halves."""
    c = Place("SIZE", 30, 24, 14, ambient=(0.03, 0.03, 0.03))
    c.room(2, 2, 2, 22, 20, 12, floor="basalt", ceil="steel", walls="basalt", w="coarse", n="plain", e="fine")
    for x in (5, 11, 17):
        c.lamps(x, 5, x + 2, 7, 12)
        c.lamps(x, 13, x + 2, 15, 12)
    # A crawlspace one cell high, and a room behind it.
    c.fill(22, 4, 2, 24, 5, 3, ".")
    c.room(24, 3, 2, 28, 7, 5, floor="floor", ceil="steel", walls="steel")
    c.lamps(25, 4, 27, 6, 5)
    c.add("""
start at=12,8,2 p0=90 p1=4
plate at=6,4,2 scale=-1 id=small
plate at=9,4,2 scale=0 id=plain
plate at=13,4,2 scale=1 id=large
box at=15,8,2
pair at=12,2,3 dir=-y p0=1 scale=0
pair at=18,2,2.5 dir=-y p0=1 scale=-1
plumb_bob at=12,11,2 size=20,18,10 p0=3.0
prop at=16,12,2 p0=1
""")
    return c, """
wait 5
shot start
# in at the plain one, out of the coarse one: twice as large
aim 2 12 4
fire 0
aim 12 20 3
fire 1
expect linked
aim 12 20 3
shot ends
go 12 20.5
until ground
expect size 1
expect near 3 12 2 2.5
wait 30
shot giant
# a plate of the coarse class takes only giants
go 13 4
wait 5
expect sig large
wait 30
# and back
go 4 12
go 1.5 12
until ground
expect size 0
expect near 12 19 2 2
go 13 4
wait 5
expect !sig large
go 9 4
wait 5
expect sig plain
expect !sig large
# the other way round: half, and half again
go 4 12
go 1.5 12
until ground
expect size -1
wait 30
shot half
go 9 4
wait 10
expect !sig plain
go 6 4
wait 10
expect sig small
go 4 12
go 1.5 12
until ground
expect size -2
wait 30
shot quarter
# now it does not let them through any more
go 3 12
turn 180 0
push f 120
expect size -2
expect near 2.1 12 2 0.8
shot shut
# out through the crawlspace
go 20 4.5
go 25 4.5
expect near 25 4.5 2 0.3
shot crawl
"""


@region("lab_carry", "CARRY")
def carry():
    """Boxes through ends of other sizes, and the building's own passage."""
    c = Place("CARRY", 26, 22, 14, ambient=(0.03, 0.03, 0.03))
    c.room(2, 2, 2, 22, 18, 12, floor="floor", ceil="steel", walls="basalt", w="coarse", n="plain")
    for x in (5, 11, 17):
        c.lamps(x, 5, x + 2, 7, 12)
        c.lamps(x, 12, x + 2, 14, 12)
    c.add("""
start at=12,8,2 p0=90 p1=4
box at=12,12,2
plate at=8,5,2 scale=1 id=large
pair at=22,6,3 dir=+x p0=1 scale=0
pair at=16,2,2.5 dir=-y p0=1 scale=-1
""")
    return c, """
aim 2 10 4
fire 0
aim 12 18 3
fire 1
expect linked
# carried in by hand: it grows with its bearer
go 12 10
aim 12 12 2.4
use
expect holding
aim 12 18 3
go 12 18.5
until ground
expect size 1
expect holding
wait 20
shot big
use
wait 40
expect box 0 5 10 2.75 2
# through the building's passage, which no giant fits into
go 5 6
go 19 6
turn 0 0
push f 120
expect size 1
print
"""


@region("lab_down", "DOWN")
def down():
    """White on all six sides, and everybody has their own down."""
    c = Place("DOWN", 16, 16, 16, plumb="own", ambient=(0.03, 0.03, 0.03))
    c.room(2, 2, 2, 14, 14, 14, floor="floor", ceil="plain", walls="plain")
    for x, y in ((4, 4), (11, 4), (4, 11), (11, 11)):
        c.lamps(x, y, x + 1, y + 1, 14)
        c.lamps(x, y, x + 1, y + 1, 2, face="up")
    c.add("""
start at=8,4,2 p0=90 p1=4
box at=5,5,2
pedestal at=11,6,2 p0=600 id=hang
plumb_bob at=8,8,2 size=12,12,12 in=hang p0=4.0
prop at=11,11,2 p0=1
prop at=2,8,8 p0=2 up=+x
prop at=8,8,14 p0=1 up=-z
""")
    return c, """
wait 5
shot start
# a wall end upright, a ceiling end whose top points east
aim 8 14 3
fire 0
go 4 9
aim 9 9 14
fire 1
expect linked
go 8 13
go 8 14.5
wait 10
until ground
print
expect up 0
expect near 2 9 11 3.5
wait 40
shot west
# walk down the west wall to the floor, and up to the ceiling
go 2 9 4
expect near 2 9 4 0.4
shot low
go 2 5 5
aim 5 5 2.4
shot box
# take the box: it falls west from now on
go 2 5 4.2
aim 5 5 2.4
print
"""


@region("lab_hush", "HUSH")
def hush():
    """A button takes everybody's weight away: the way out is in the middle of the
    ceiling, over a pit."""
    c = Place("HUSH", 18, 14, 16, plumb="own", ambient=(0.03, 0.03, 0.03))
    c.room(2, 2, 2, 7, 12, 14, floor="floor", ceil="steel", walls="basalt")
    c.room(7, 2, 1, 16, 12, 14, floor="void", ceil="steel", walls="basalt")
    c.side(2, 2, 2, 7, 12, 14, "n", "plain")
    c.side(7, 2, 1, 16, 12, 14, "s", "plain")
    c.fill(10, 6, 14, 12, 8, 15, ".")
    for x, y in ((4, 4), (4, 9), (13, 4), (13, 9)):
        c.lamps(x, y, x + 1, y + 1, 14)
    c.add("""
start at=4,4,2 p0=90 p1=4
box at=3,8,2
pedestal at=5.5,6,2 p0=20 id=push
logic at=1,1,1 p0=6 in=push id=still
hush at=9,7,8 size=1,1,1 in=still ev=1
prop at=3,3,2 p0=1
plumb_bob at=14,10,8 size=2,2,6 in=!still p0=4.0
done at=11,7,14.2 size=2,2,1 p1=1
""")
    return c, """
wait 5
go 4.6 6
aim 5.5 6 3
use
until event 1
wait 40
shot begins
expect box 0 3 8 3 0.7
# off the floor along the line of sight, over the pit to the far wall
go 4.6 9.5
aim 16 7 9
jump
wait 40
shot afloat
until ground
expect up 1
shot landed
# along that wall at half speed, off it to the ceiling, and there one stands on one's head
go 16 4 9
expect near 16 4 9 0.6
aim 8 7 14
jump
until ground
expect up 5
shot ceiling
# back to a wall, paddling against the flight, and from it up through the hole
go 5 9 14
aim 16 9 7
jump
push b 30
until ground 1500
expect up 1
aim 11 7 14.9
jump
until done 600
"""


@region("lab_still", "STILL")
def still():
    """A lamp of still light across a room; a box that drops through it."""
    c = Place("STILL", 26, 16, 14, ambient=(0.03, 0.03, 0.035))
    c.room(2, 2, 2, 24, 14, 12, floor="floor", ceil="steel", walls="basalt", n="plain", e="plain")
    c.fill(2, 9, 2, 6, 14, 8, "basalt")
    for x in (5, 11, 17):
        c.lamps(x, 5, x + 2, 7, 12)
    c.add("""
start at=4,7.5,2 p0=0 p1=4
still at=2,5,3.5 dir=+x
still at=12,2,5.5 dir=+y in=lit
box at=12,5,9
box at=16,8,2
pedestal at=6,3,2 p0=4000 id=lit
door at=20,5,2 size=0.3,3,4 in=!lit
lift at=17,11,2 size=2,2,0.2 to=17,11,7 p3=2.0 p4=60
still at=2,11,9 dir=+x in=lit
""")
    return c, """
wait 90
print
shot caught
expect box 0 12 5 3.5 0.7
# the box hangs in the light; its bearer can take it out
go 12 7.2
aim 12 5 4
use
expect holding
wait 10
turn 60 -30
use
wait 60
expect box 0 12.6 8.3 2.4 1.5
# walk into the light: held, and torn loose by a jump
go 8 7
turn 270 0
push f 60
expect held
shot held
wait 60
expect held
jump
wait 2
expect loose
print
"""


@region("lab_fork", "FORK")
def fork():
    """One way in, two ways out into two rooms that see one another."""
    c = Place("FORK", 30, 20, 9, ambient=(0.03, 0.03, 0.03))
    c.room(2, 7, 2, 8, 13, 6, floor="floor", ceil="steel", walls="basalt")
    c.room(10, 2, 2, 28, 9, 7, floor="floor", ceil="steel", walls="basalt", s="plain")
    c.room(10, 11, 2, 28, 18, 7, floor="floor", ceil="steel", walls="basalt", n="plain")
    c.pane(14, 9, 3, 24, 11, 5)
    for x in (13, 19, 25):
        c.lamps(x, 5, x + 1, 6, 7)
        c.lamps(x, 14, x + 1, 15, 7)
    c.lamps(4, 9, 6, 11, 6, "amber")
    c.add("""
start at=4,10,2 p0=0 p1=4
fork at=8,10,3 dir=+x p0=1 p1=0
fork at=10,5,3 dir=-x p0=1 p1=1
fork at=10,14,3 dir=-x p0=1 p1=2
box at=16,5,2
box at=16,14,2
plate at=22,5,2 id=a
plate at=22,14,2 id=b
logic at=1,1,1 in=a,b id=both ev=5
join at=26,7,2 size=1.6,1.6,2 p0=0 id=waits
join at=26,16.5,2 size=1.6,0.6,2.2 p0=1 in=waits ev=6
flush at=20,3,2 size=0.2,1.6,3 p0=1
""")
    return c, """
wait 5
shot start
go 8.6 10
wait 5
expect two
print
wait 30
shot one
swap
shot other
swap
go 14.6 5
until ground
aim 16 5 2.4
use
expect holding
expect other 14.6 14 2 0.5
go 20.6 5
use
wait 40
go 19 5
wait 10
expect sig both
expect event 5
go 25.9 7
wait 5
expect one
expect event 6
print
"""


@region("lab_sight", "SIGHT")
def sight():
    """Mirrors, a glossy floor, windows to the sky, glass and bars."""
    c = Place("SIGHT", 20, 20, 10, ambient=(0.02, 0.02, 0.03))
    c.room(2, 2, 2, 18, 18, 8, floor="mirror", ceil="steel", walls="basalt", n="plain", e="coarse")
    c.paint(6, 1, 3, 10, 2, 7, "+y", "mirror")
    c.paint(1, 8, 3, 2, 14, 7, "+x", "sky")
    c.pane(12, 12, 2, 13, 18, 5)
    c.pane(15, 12, 2, 16, 18, 5, what="|")
    c.fill(9, 9, 2, 11, 11, 5, "plain")
    c.lamps(5, 5, 7, 7, 8)
    c.lamps(13, 13, 15, 15, 8, "amber")
    c.sky(0, (1.2, 1.5, 2.0), (1.6, 1.3, 1.0), ((-1, 0.4, 0.5), (6, 5, 3.5), 2))
    c.add("""
start at=11,5,2 p0=90 p1=4
box at=12,6,2
prop at=8,7,2 p0=1
prop at=14,8,2 p0=2
""")
    return c, """
wait 5
shot start
aim 18 7 4
fire 0
aim 6 18 3
fire 1
wait 20
turn 200 -5
shot mirrors
turn 90 -10
shot ends
turn 45 -5
shot glass
turn 160 5
shot sky
cam above 11 3 7 90 -45
"""


@region("lab_call", "CALL")
def call():
    """A call that is held, let go, sent through an end, and held again."""
    c = Place("CALL", 24, 18, 9, ambient=(0.03, 0.03, 0.03))
    c.room(2, 2, 2, 22, 16, 7, floor="floor", ceil="steel", walls="basalt", e="plain", n="plain", w="plain")
    c.lamps(6, 8, 8, 10, 7)
    c.lamps(15, 8, 17, 10, 7)
    c.add("""
start at=4,4,2 p0=0 p1=4
call at=6,9,3.5 dir=+x
still at=6,2,3.5 dir=+y in=!go
pedestal at=4,3,2 p0=120 id=go
still at=12,2,3.5 dir=+y in=!go2
pedestal at=4,6,2 p0=400 id=go2
trigger at=16,13,2 size=3,3,3 p1=1 id=home p0=1 ev=7
""")
    return c, """
wait 60
shot held
aim 22 9 3.5
fire 0
aim 16 16 3.5
fire 1
go 4 4
aim 4 3 3
use
wait 200
shot second
go 4 5
aim 4 6 3
use
until sig home
expect event 7
wait 120
"""
