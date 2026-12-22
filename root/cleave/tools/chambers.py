"""The chambers of the game: their stone, their machines, and how to solve them.

    python3 tools/chambers.py [-fast] [-look DIR] [number ...]

builds data/cNN.lvl with mklevel, plays the solution with the host build of the
simulation, and stores what the player did as data/cNN.dem: IDLE shows it to
players who ask, `cleave all` and the title play it, and the guest test replays
it. -look draws the pictures that the scripts ask for, into DIR; -fast bakes
rough light. Number 99 is the corridor of the title.

Needs mklevel and play in $CLEAVE_BIN, by default build/host: `make host`.
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from carve import Chamber

CHAMBERS = {}


def chamber(number):
    """Register a function that returns (Chamber, solution script)."""
    def note(make):
        CHAMBERS[number] = make
        return make
    return note


def way_out(c, x, y, z, side, inputs="", lock=True):
    """A door 2 m wide and the room behind it where the chamber ends. x, y, z
    is the middle of the threshold on the inner side of the wall; side is the
    way one walks through it: n, s, e or w. The wall is one cell thick."""
    if side in "ns":
        s = 1 if side == "n" else -1
        near, far = (y, y + 1) if s > 0 else (y - 1, y)
        c.fill(x - 1, near, z, x + 1, far, z + 3, ".")
        y0, y1 = (y + 1, y + 5) if s > 0 else (y - 5, y - 1)
        c.room(x - 2, y0, z, x + 2, y1, z + 4, floor="+", ceil="=", walls="=")
        c.lamps(x - 1, y0 + 1, x + 1, y1 - 1, z + 4)
        c.add("exit at=%g,%g,%g size=2,2,3" % (x, y + 3.2 * s, z))
        if inputs:
            c.add("door at=%g,%g,%g size=2,0.3,3 in=%s" % (x, y + 0.5 * s, z, inputs))
    else:
        s = 1 if side == "e" else -1
        near, far = (x, x + 1) if s > 0 else (x - 1, x)
        c.fill(near, y - 1, z, far, y + 1, z + 3, ".")
        x0, x1 = (x + 1, x + 5) if s > 0 else (x - 5, x - 1)
        c.room(x0, y - 2, z, x1, y + 2, z + 4, floor="+", ceil="=", walls="=")
        c.lamps(x0 + 1, y - 1, x1 - 1, y + 1, z + 4)
        c.add("exit at=%g,%g,%g size=2,2,3" % (x + 3.2 * s, y, z))
        if inputs:
            c.add("door at=%g,%g,%g size=0.3,2,3 in=%s" % (x + 0.5 * s, y, z, inputs))
    if inputs and lock and "," not in inputs:
        look = {"n": "+y", "s": "-y", "e": "+x", "w": "-x"}[side]
        dx, dy = {"n": (1.55, 0), "s": (-1.55, 0), "e": (0, -1.55), "w": (0, 1.55)}[side]
        c.add("decal %s 14 %g %g %g sig=%s" % (look, x + dx, y + dy, z + 1.5, inputs))


@chamber(0)
def hello():
    c = Chamber("HELLO, WORLD", 19, 26, 9, ambient=(0.012, 0.014, 0.016))
    # the cell, with a pane towards the hall
    c.room(2, 2, 2, 6, 7, 5, floor="+", ceil="=", walls="#")
    c.pane(6, 3, 2, 7, 6, 5)
    c.lamps(3, 4, 5, 5, 5)
    # the hall
    c.room(7, 2, 2, 11, 9, 6, floor="+", ceil="%", walls="#", s="%")
    c.lamps(8, 3, 10, 4, 6)
    c.lamps(8, 6, 10, 7, 6)
    # the gap
    c.fill(8, 9, 2, 10, 10, 5, ".")
    c.room(5, 10, 2, 13, 25, 8, floor="+", ceil="%", walls="%", w="#")
    c.fill(5, 13, 1, 13, 20, 2, ".")
    c.fill(5, 13, 0, 13, 20, 1, "_")
    c.side(5, 13, 1, 13, 20, 2, "w", "C")
    c.side(5, 13, 1, 13, 20, 2, "e", "C")
    c.lamps(8, 11, 10, 12, 8)
    c.lamps(8, 16, 10, 18, 8)
    c.lamps(8, 22, 10, 23, 8)
    # the balcony, three metres up
    c.room(13, 20, 5, 18, 25, 8, floor="+", ceil="=", walls="=", e="#")
    c.lamps(15, 21, 17, 23, 8, "A")
    c.sign("-x", 7, 6, 3, 0, "HELLO, WORLD", ink="222")
    c.add("""
start at=3.4,4.5,2 p0=0 p1=1
gate id=one p0=3 p1=300 ev=1
trigger at=9,11.5,2 size=8,3,4 id=two p0=1 ev=2
trigger at=10,22.5,2 size=6,5,3 id=three p0=1 ev=3
cleft at=2,4.5,3 dir=-x p0=0 in=one,!two
cleft at=11,4.5,3 dir=+x p0=1 in=one,!two
cleft at=5,11.5,3 dir=-x p0=0 in=two,!three
cleft at=5,22.5,3 dir=-x p0=1 in=two,!three
cleft at=9,22.5,2 dir=-z p0=0 p1=2 in=three
cleft at=18,23.5,6 dir=+x p0=1 in=three
exit at=15.5,21.5,5 size=2,2,3
""")
    return c, """
cam a 4.8 4.5 3.6 180 0
cam b 10 2.6 4 100 0
cam c 9 10.5 3.6 90 -5
cam d 6 14 6 50 -20
until linked
shot e
slide 1.5 4.5
go 9 8
go 9 11.5
wait 10
shot f
go 5.8 11.5
slide 4 11.5
shot g
wait 5
go 7.5 22.5
shot h
go 9.2 22.5
until ground
shot i
go 15.5 22
expect done
"""


@chamber(1)
def words():
    c = Chamber("WORDS", 20, 21, 9)
    c.room(1, 3, 2, 5, 7, 5, floor="+", ceil="=", walls="#")
    c.lamps(2, 4, 4, 6, 5)
    c.room(5, 2, 2, 15, 14, 8, floor="+", ceil="%", walls="#", n="%", w="%")
    c.lamps(7, 4, 9, 6, 8)
    c.lamps(11, 4, 13, 6, 8)
    c.lamps(7, 9, 9, 11, 8)
    c.lamps(11, 9, 13, 11, 8)
    # the shelf
    c.room(15, 3, 5, 18, 8, 8, floor="=", ceil="=", walls="#")
    c.lamps(16, 4, 17, 7, 8, "A")
    way_out(c, 10, 14, 2, "n", "a")
    c.sign("+y", 2, 7, 3, 1, "WORDS", ink="222")
    c.add("""
start at=2.5,5,2 p0=0 p1=1
cleft at=10,2,3 dir=-y p0=0
cleft at=18,6.5,6 dir=+x p0=1
box at=16.5,4.3,5
button at=10,10,2 id=a ev=2
trace a -z 10,10.6,2 10,14,2
decal -y 4 8.4 2 3.5
decal +y 3 7.5 14 3.5
""")
    return c, """
cam a 6 3 6 40 -20
cam b 13 12 4 230 -5
go 5 5
shot c
go 10 5
aim 10 2 3
shot d
slide 10 1.5
go 16.2 5.6
aim 16.5 4.3 5.4
use
expect holding
shot e
go 14 5
until ground
go 10 8.8
aim 10 10 2.2
wait 20
use
wait 40
expect sig a
shot f
go 8.6 10
go 8.9 13
go 10 13.4
go 10 17
expect done
"""


@chamber(2)
def first_cut():
    c = Chamber("FIRST CUT", 29, 17, 8)
    c.room(2, 2, 2, 27, 11, 7, floor="+", ceil="%", walls="%", w="#", e="#")
    c.fill(6, 2, 1, 22, 11, 2, ".")
    c.fill(6, 2, 0, 22, 11, 1, "_")
    c.side(6, 2, 1, 22, 11, 2, "n", "C")
    c.side(6, 2, 1, 22, 11, 2, "s", "C")
    # the island and its slab
    c.fill(11, 4, 1, 16, 10, 2, "C")
    c.side(11, 4, 2, 16, 10, 7, "down", "+")
    c.fill(14, 5, 2, 15, 9, 5, "#")
    c.lamps(3, 5, 5, 9, 7)
    c.lamps(11, 6, 13, 8, 7, "A")
    c.lamps(23, 5, 25, 9, 7)
    way_out(c, 24, 11, 2, "n", "a")
    c.sign("-y", 5, 2, 4, 2, "FIRST CUT")
    c.add("""
start at=3.5,3.5,2 p0=45 p1=1
bus at=6,7,1.9 dir=+x in=!got
trigger at=12.5,7,2 size=1.2,1.2,2 id=got p0=1
tool at=12.5,7,2 p0=1 ev=2
cleft at=27,7,3 dir=+x p0=1
box at=3.6,9.8,2
button at=24.5,4,2 id=a
trigger at=24.5,6.5,2 size=4,9,3 id=far p0=1 ev=3
trace a -z 24.5,4.6,2 24.5,8,2 24,8,2 24,11,2
decal +x 4 27 8.4 3.5
""")
    return c, """
cam a 3 3 3.6 30 -5
cam b 26 10 5 215 -15
go 5 7
go 8 7
shot c
go 12.5 7
expect event 2
wait 60
shot d
aim 14 7 3
fire 0
wait 30
shot e
slide 14.5 7
expect near 26 7 2 2
shot f
go 25.6 9.8
aim 2 8.6 3.4
fire 0
wait 20
expect linked
go 25.8 7
aim 27 7 3.4
slide 27.5 7
wait 5
shot g
go 4.4 8.8
aim 3.6 9.8 2.4
use
expect holding
go 3.4 8.8
slide 1.5 8.8
go 25 5.6
aim 24.5 4 2.2
wait 20
use
wait 30
expect sig a
shot h
go 22.8 5
go 22.8 9
go 24 10
go 24 14
expect done
"""


@chamber(3)
def second_cut():
    c = Chamber("SECOND CUT", 22, 19, 11)
    c.room(2, 2, 2, 20, 13, 10, floor="+", ceil="%", walls="%", w="#", e="#")
    c.fill(7, 2, 1, 20, 13, 2, ".")
    c.fill(7, 2, 0, 20, 13, 1, "_")
    c.side(7, 2, 1, 16, 13, 2, "n", "C")
    c.side(7, 2, 1, 16, 13, 2, "s", "C")
    # the pillar with a slab on it, the ledge
    c.fill(10, 5, 1, 13, 9, 4, "=")
    c.fill(10, 5, 4, 13, 6, 7, "#")
    c.fill(16, 2, 1, 20, 13, 5, "=")
    c.side(16, 2, 5, 20, 13, 10, "down", "+")
    c.lamps(3, 5, 5, 9, 10)
    c.lamps(11, 6, 12, 8, 10, "A")
    c.lamps(17, 5, 19, 9, 10)
    way_out(c, 18, 13, 5, "n", "a")
    c.sign("-y", 5, 2, 4, 3, "SECOND CUT")
    c.add("""
start at=4,4,2 p0=45 p1=2
trigger at=11.5,7.4,4 size=1.4,1.4,2 id=got p0=1
tool at=11.5,7.4,4 p0=2 ev=2
cleft at=11.5,6,5 dir=-y p0=1 in=!got
box at=3.4,11,2
button at=18.5,4,5 id=a
trace a -z 18.5,4.6,5 18.5,8,5 18,8,5 18,13,5
""")
    return c, """
cam a 3 3 3.6 40 5
cam b 19 12 7.5 215 -15
aim 2 6 3.2
fire 0
wait 20
shot c
go 3 6
slide 1.5 6
go 11.5 7.4
expect event 2
shot d
aim 2 10 3.2
fire 0
wait 10
shot e
aim 11.5 6 5
fire 1
wait 20
expect linked
slide 11.5 5.5
go 4 9.8
aim 3.4 11 2.4
use
expect holding
aim 20 8 6.2
fire 1
wait 20
shot f
expect linked
go 3 10
slide 1.5 10
expect holding
go 18.4 5.5
aim 18.5 4 5.2
wait 20
use
wait 30
expect sig a
shot g
print
go 17 5
print
expect sig a
go 17 11
go 18 12
go 18 16
expect done
"""


@chamber(4)
def terminal_velocity():
    c = Chamber("TERMINAL VELOCITY", 28, 11, 15)
    c.room(2, 2, 2, 21, 9, 14, floor="+", ceil="%", walls="%")
    c.side(2, 2, 11, 3, 9, 14, "w", "#")
    # seen from below, for those who step off before they have opened anything
    c.side(2, 2, 10, 6, 9, 14, "s", "#")
    c.fill(2, 2, 1, 6, 9, 10, "%")
    c.side(2, 2, 10, 6, 9, 14, "down", "=")
    c.fill(11, 2, 1, 14, 9, 2, ".")
    c.fill(11, 2, 0, 14, 9, 1, "_")
    c.side(11, 2, 1, 14, 9, 2, "n", "C")
    c.side(11, 2, 1, 14, 9, 2, "s", "C")
    c.fill(14, 2, 1, 21, 9, 5, "=")
    c.side(14, 2, 5, 21, 9, 14, "down", "=")
    c.side(6, 2, 2, 11, 9, 5, "s", "#")
    c.side(6, 2, 2, 11, 9, 5, "n", "#")
    c.lamps(3, 4, 5, 7, 14)
    c.lamps(7, 4, 9, 7, 14)
    c.lamps(16, 4, 18, 7, 14)
    way_out(c, 21, 5, 5, "e")
    c.side(22, 3, 5, 26, 7, 9, "down", "=")
    c.add("decal +x 9 21 7.2 7")
    c.sign("+y", 3, 9, 11, 4, "TERMINAL")
    c.write("+y", 3.0625, 9, 10.2, "VELOCITY", 1, "CCC")
    c.add("""
start at=3,3.4,10 p0=0
trigger at=17.5,5.5,5 size=7,7,3 id=over p0=1 ev=2
decal -y 5 9 2 3.5
""")
    return c, """
cam a 3 5.5 11.6 0 -25
cam b 18 3 6.6 160 5
cam c 7 8 3.6 230 10
go 4.4 5.5
aim 2 5.5 12
fire 1
go 5.4 5.5
aim 9 5.5 2
fire 0
wait 20
expect linked
shot d
slide 8 5.5
until near 16 5.5 5 2
wait 60
print
expect event 2
shot e
go 20 5
go 24 5
expect done
"""


@chamber(5)
def flush():
    c = Chamber("FLUSH", 24, 15, 10)
    c.room(2, 2, 2, 9, 13, 8, floor="+", ceil="%", walls="#", e="=")
    c.room(10, 2, 2, 18, 13, 9, floor="+", ceil="%", walls="%", e="#", w="=")
    c.fill(9, 3, 2, 10, 5, 5, ".")
    c.fill(9, 6, 4, 10, 12, 6, ".")
    c.lamps(4, 4, 6, 6, 8)
    c.lamps(4, 9, 6, 11, 8)
    c.lamps(13, 4, 15, 6, 9, "A")
    c.lamps(13, 9, 15, 11, 9, "A")
    way_out(c, 18, 4, 2, "e", "a")
    c.sign("+y", 3, 13, 4, 5, "FLUSH", ink="222")
    c.add("""
start at=3,3.5,2 p0=30
flush at=9.5,4,2 size=0.2,2,3 ev=2
box at=4.5,10,2
button at=14,8.5,2 id=a
trace a -z 14,7.9,2 14,4,2 18,4,2
""")
    return c, """
cam a 3 3 3.6 40 5
cam b 17 12 5 220 -10
go 3 9
aim 18 9 6.6
fire 1
wait 5
shot c
aim 2 11 3.2
fire 0
wait 20
expect linked
go 3.6 9.2
aim 4.5 10 2.4
use
expect holding
go 3.4 11
slide 1.5 11
steer 15 9
print
go 14.4 9.6
aim 14 8.5 2.2
wait 20
print
shot d
use
wait 30
expect sig a
go 12.4 8
go 12.4 5
go 16 4
go 21 4
expect done
"""


@chamber(6)
def interrupt():
    c = Chamber("INTERRUPT", 19, 20, 12)
    c.room(2, 2, 2, 15, 13, 9, floor="+", ceil="%", walls="%", s="#")
    c.side(2, 2, 2, 15, 13, 5, "e", "#")
    c.lamps(4, 5, 6, 7, 9)
    c.lamps(10, 5, 12, 7, 9)
    c.lamps(4, 10, 6, 12, 9)
    way_out(c, 13, 13, 6, "n")
    c.sign("-x", 2, 7, 4, 6, "INTERRUPT", (6,))
    c.add("""
start at=4,11,2 p0=300
emitter at=2,4,3.4 dir=+x
receiver at=8,13,3.4 dir=-y id=r ev=2
lift at=13,12,2.06 size=2,2,0 to=13,12,6 in=r p4=150
trace r +y 8,13,2.9 8,13,2.1
trace r -z 8,12.9,2 8,12,2 12,12,2
""")
    return c, """
cam a 3 12 5 -40 -10
cam b 14 3 5 140 -10
go 9 8
aim 15 4 3.2
fire 0
aim 8 2 3.2
fire 1
wait 20
expect linked
expect sig r
cam c 12 4 4.5 140 -5
go 12.6 9.6
aim 13 12 2.4
until lift 0 13 12 2 0.2
go 13 12
until lift 0 13 12 6 0.1
shot d
go 13 16
expect done
"""


@chamber(7)
def refraction():
    c = Chamber("REFRACTION", 23, 18, 11)
    c.room(2, 2, 2, 16, 15, 10, floor="+", ceil="%", walls="%")
    c.side(2, 2, 6, 16, 3, 10, "s", "#")
    c.side(4, 14, 2, 9, 15, 5, "n", "#")
    c.lamps(4, 4, 6, 6, 10)
    c.lamps(11, 4, 13, 6, 10)
    c.lamps(4, 10, 6, 12, 10)
    c.lamps(11, 10, 13, 12, 10)
    way_out(c, 16, 10, 2, "e", "r")
    c.sign("-x", 2, 9, 4, 7, "REFRACTION", (6,))
    c.add("""
start at=3.5,13,2 p0=300
emitter at=2,5,2.4 dir=+x
box at=10,12,2 p0=1 p1=90
receiver at=13,15,7.4 dir=-y id=r ev=2
trace r +y 13,15,6.8 13,15,2.1
trace r -z 13,14.9,2 13,10,2 16,10,2
""")
    return c, """
cam a 3 13 5 -40 -10
cam b 14 3 5 130 5
go 9 11.4
aim 10 12 2.4
use
expect holding
go 6.5 6.6
turn 90 -20
wait 10
print
slide 6.5 4
wait 20
use
wait 20
shot c
print
go 9 8
aim 6.5 15 3.2
fire 0
aim 13 2 8
fire 1
wait 20
expect linked
cam d 14 8 4 130 5
expect sig r
go 14 10
go 19 10
expect done
"""


@chamber(8)
def bus():
    c = Chamber("THE BUS", 24, 23, 10)
    c.room(2, 2, 2, 21, 16, 9, floor="=", ceil="%", walls="%", e="#", s="#")
    c.fill(6, 2, 1, 17, 16, 2, ".")
    c.fill(2, 6, 1, 21, 12, 2, ".")
    c.fill(6, 2, 0, 17, 16, 1, "_")
    c.fill(2, 6, 0, 21, 12, 1, "_")
    for side in "nesw":
        for x0, y0, x1, y1 in ((2, 2, 21, 16), (6, 2, 17, 16), (2, 6, 21, 12)):
            c.side(x0, y0, 1, x1, y1, 2, side, "C")
    c.lamps(3, 3, 5, 5, 9)
    c.lamps(18, 3, 20, 5, 9)
    c.lamps(18, 13, 20, 15, 9)
    c.lamps(3, 13, 5, 15, 9)
    way_out(c, 19, 16, 2, "n", "a")
    c.sign("-x", 2, 3, 4, 8, "THE BUS")
    c.add("""
start at=3,5,2 p0=330
bus at=2,4,2.1 dir=+x
trigger at=11.5,4,2 size=3,2,4 id=rode p0=1 ev=2
box at=3.5,14.5,2
button at=20,12.7,2 id=a
trace a -z 19.4,12.7,2 19,12.7,2 19,16,2
decal -x 8 2 13 4
""")
    return c, """
wait 2
cam a 3 5 5 0 -10
cam b 20 15 5 215 -10
go 5.6 4
go 17.8 4
go 17.8 5.3
aim 21 4 2.6
fire 0
aim 18.6 2 2.6
fire 1
wait 20
expect linked
shot c
go 18.6 5.3
go 18.6 12.9
expect alive
go 17.5 12.9
aim 21 14 2.6
fire 1
wait 20
expect linked
shot d
go 17.6 14
go 5 14
go 3.6 12.9
aim 2.4 14.4 2.4
use
expect holding
go 5.6 14
go 17.8 14
go 18.7 12.8
aim 20 12.7 2.2
wait 20
use
wait 30
expect sig a
go 18.4 14.6
go 19 15.4
go 19 19
expect done
"""


@chamber(9)
def jiffies():
    c = Chamber("JIFFIES", 33, 11, 12)
    # the clock room
    c.room(2, 2, 2, 13, 9, 7, floor="+", ceil="%", walls="#", n="%", s="%")
    c.fill(6, 2, 1, 10, 9, 2, ".")
    c.fill(6, 2, 0, 10, 9, 1, "_")
    c.side(6, 2, 1, 10, 9, 2, "n", "C")
    c.side(6, 2, 1, 10, 9, 2, "s", "C")
    c.lamps(3, 4, 5, 6, 7)
    c.lamps(11, 4, 12, 6, 7, "A")
    c.fill(13, 4, 2, 14, 6, 5, ".")
    # the throw
    c.room(14, 2, 2, 27, 9, 11, floor="+", ceil="%", walls="%")
    c.side(14, 2, 8, 15, 9, 11, "w", "#")
    c.fill(19, 2, 1, 22, 9, 2, ".")
    c.fill(19, 2, 0, 22, 9, 1, "_")
    c.side(19, 2, 1, 22, 9, 2, "n", "C")
    c.side(19, 2, 1, 22, 9, 2, "s", "C")
    c.fill(22, 2, 1, 27, 9, 5, "=")
    c.side(22, 2, 5, 27, 9, 11, "down", "+")
    c.lamps(16, 4, 18, 6, 11)
    c.lamps(23, 4, 25, 6, 11)
    way_out(c, 27, 5, 5, "e")
    c.sign("+y", 2, 9, 4, 9, "JIFFIES", (12,))
    c.add("""
start at=3.2,3.2,2 p0=60
pedestal at=4.2,7.6,2 id=t p0=270
door at=13.5,5,2 size=0.3,2,3 in=t ev=2
decal +x 14 13 3.4 3.5 sig=t
trigger at=16.5,5.5,2 size=5,7,3 id=in p0=1 ev=3
pad at=15.2,3.2,2 to=17.6,6,2 p3=110 ev=4
trigger at=24.5,5.5,5 size=5,7,3 id=over p0=1 ev=5
decal +y 11 15.2 9 3.5
decal -z 9 16.4 4.6 2 rot=1
""")
    return c, """
cam a 3 3 5 40 -10
cam b 12 8 5 200 -10
go 4 5.6
aim 2 6.4 3
fire 0
aim 13 7.4 3
fire 1
wait 20
expect linked
go 4 6.4
aim 4.2 7.6 3
use
shot c
slide 1 6.4
go 12.2 5.4
go 16 5
expect event 3
aim 17.6 6 2
fire 0
aim 14 6 9.6
fire 1
wait 20
expect linked
cam d 26 3 8 170 -5
shot e
go 15.2 5
slide 15.2 3.2
wait 40
shot f
until near 24 6 5 3
until ground
print
expect event 5
go 26 5
go 30 5
expect done
"""


@chamber(10)
def deadlock():
    c = Chamber("DEADLOCK", 25, 18, 10)
    c.room(8, 2, 2, 18, 11, 9, floor="+", ceil="%", walls="%", s="#")
    c.lamps(10, 4, 12, 6, 9)
    c.lamps(14, 4, 16, 6, 9)
    c.lamps(12, 8, 14, 9, 9)
    # one side holds a switch, the other the box and a switch
    c.room(2, 3, 2, 7, 10, 6, floor="+", ceil="=", walls="=", w="#")
    c.room(19, 3, 2, 23, 10, 6, floor="+", ceil="=", walls="=", e="#")
    c.fill(7, 4, 3, 8, 6, 4, ".")
    c.fill(7, 7, 2, 8, 9, 5, ".")
    c.fill(18, 4, 2, 19, 6, 5, ".")
    c.lamps(4, 5, 5, 7, 6, "A")
    c.lamps(20, 5, 21, 7, 6, "A")
    way_out(c, 13, 11, 2, "n", "both")
    c.sign("+y", 9, 11, 5, 10, "DEADLOCK", ())
    c.add("""
start at=13,3.5,2 p0=90
button at=4,5,2 id=a ev=2
button at=21,8.6,2 id=b ev=3
door at=7.5,8,2 size=0.3,2,3 in=b
gate id=open in=a
trigger at=20,5,2 size=2,2,3 id=open
door at=18.5,5,2 size=0.3,2,3 in=open
gate id=both in=a,b p0=1 ev=4
box at=21.6,4,2
decal -x 14 8 9.6 3.5 sig=b
decal +x 14 18 6.6 3.5 sig=a
trace a -z 12.6,10.9,2 12.6,5,2 8,5,2
trace b -z 13.4,10.9,2 13.4,8.6,2 18,8.6,2
""")
    return c, """
cam a 13 3 5 90 -10
cam b 9 10 6 -20 -15
go 12 5
aim 2 5.4 3.6
fire 0
aim 10 2 3
fire 1
wait 20
expect linked
shot c
go 10 3.4
go 10 1
go 4 5
wait 30
expect sig a
aim 23 5 3.6
shot d
fire 1
wait 20
expect linked
go 1 5.2
expect near 22 5 2 1.5
go 21.4 5.4
aim 21.6 4 2.4
use
expect holding
go 24 5.2
expect holding
go 3.4 6.3
aim 4 5 2.2
wait 20
use
wait 30
expect sig a
shot e
go 1 5.4
go 21 8.2
wait 20
expect event 4
shot f
go 21 5.4
go 16 5
go 13 9
go 13 15
expect done
"""


@chamber(11)
def halting():
    c = Chamber("HALTING PROBLEM", 27, 16, 14)
    c.room(2, 2, 2, 20, 14, 13, floor="+", ceil="%", walls="%")
    # where one starts, high over a pit
    c.fill(2, 2, 1, 6, 14, 9, "%")
    c.side(2, 2, 9, 6, 14, 13, "down", "=")
    c.side(2, 2, 10, 6, 14, 13, "w", "#")
    c.side(6, 2, 2, 10, 14, 5, "s", "#")
    # unmapped, but for an island, a landing and a shelf
    c.fill(10, 2, 1, 20, 14, 2, ".")
    c.fill(10, 2, 0, 20, 14, 1, "_")
    c.side(10, 2, 1, 20, 14, 2, "n", "C")
    c.side(10, 2, 1, 20, 14, 2, "s", "C")
    c.side(10, 2, 1, 20, 14, 2, "e", "C")
    c.fill(11, 5, 1, 14, 8, 2, "C")
    c.side(11, 5, 2, 14, 8, 13, "down", "+")
    c.fill(11, 5, 2, 12, 8, 5, "#")
    c.side(10, 5, 2, 11, 8, 5, "e", "=")
    c.fill(17, 2, 1, 20, 8, 2, "C")
    c.side(17, 2, 2, 20, 8, 13, "down", "+")
    c.side(17, 2, 2, 20, 8, 6, "e", "#")
    c.fill(15, 10, 1, 20, 14, 4, "=")
    c.lamps(3, 6, 5, 10, 13)
    c.lamps(12, 5, 14, 7, 13)
    c.lamps(16, 11, 18, 13, 13, "A")
    way_out(c, 20, 4, 2, "e", "r")
    c.sign("+y", 2, 14, 11, 11, "HALTING PROBLEM")
    c.add("""
start at=3.5,4,9 p0=30
emitter at=13,2,2.4 dir=+y
receiver at=20,6.5,2.4 dir=-x id=r ev=4
box at=17.5,12,4 p0=1 p1=0
trigger at=17.5,12,4 size=5,4,3 id=up p0=1 ev=2
trigger at=18.5,5,2 size=3,6,3 id=e p0=1 ev=3
""")
    return c, """
wait 2
cam a 3 3 11 25 -15
cam b 19 3 6 150 -10
cam c 19 13 7 200 -15
go 4.6 12
aim 2 12 11.6
fire 1
go 5.4 12
aim 8.6 12 2
fire 0
wait 20
expect linked
shot d
slide 7 12
until near 16 12 4 2.5
until ground
wait 30
expect event 2
aim 17.5 12 4.4
go 16.4 11.8
aim 17.5 12 4.4
use
expect holding
shot e
go 18.4 11
turn 270 -10
hop 18.4 6 6
until ground
expect alive
expect holding
print
aim 12 6.5 3.4
fire 0
aim 20 5.6 3.4
fire 1
wait 20
expect linked
shot f
go 21 5.6
expect near 12.4 6.5 2 1.5
until ground
go 12.4 6.5
turn 0 -48
wait 20
use
wait 20
expect sig r
shot g
print
go 13 7.6
slide 12.3 7.5
turn 180 0
slide 11 6.5
expect near 19.5 5.6 2 1.5
go 18.6 5
go 19 4
go 23 4
expect done
"""


@chamber(12)
def loop():
    c = Chamber("WHILE (1)", 18, 21, 13, ambient=(0.006, 0.010, 0.010))
    # a corridor that ends where it begins, with a slot in its side
    c.room(3, 2, 2, 13, 4, 5, floor="+", ceil="%", walls="=", e="#", w="#")
    c.lamps(4, 2, 5, 4, 5)
    c.lamps(11, 2, 12, 4, 5)
    c.fill(6, 4, 3, 10, 5, 4, ".")
    # where the machine idles
    c.room(2, 5, 2, 16, 19, 11, floor="_", ceil="%", walls="%")
    c.side(5, 5, 3, 13, 19, 8, "n", "#")
    c.fill(2, 16, 2, 16, 19, 3, "=")
    c.side(5, 16, 3, 13, 19, 4, "down", "+")
    c.fill(7, 10, 2, 11, 14, 3, "=")
    c.side(7, 10, 3, 11, 14, 4, "down", "+")
    c.side(2, 5, 2, 16, 16, 3, "w", "C")
    c.side(2, 5, 2, 16, 16, 3, "e", "C")
    c.side(2, 5, 2, 16, 16, 3, "s", "C")
    c.lamps(8, 17, 10, 18, 11, "A")
    c.sign("-y", 9, 2, 3, 12, "WHILE (1)", count="loops")
    c.write_floor("-y", 9.86, 12.2, 3, "EXIT(0)", 1, "BE2")
    c.add("""
start at=4.5,3,2 p0=0
trigger at=8,3,2 size=1,2,3 id=a1 p0=1 ev=2
trigger at=11.5,3,2 size=1,2,3 id=b1 in=a1 p0=1
trigger at=8,3,2 size=1,2,3 id=a2 in=b1 p0=1 ev=3
trigger at=11.5,3,2 size=1,2,3 id=b2 in=a2 p0=1
trigger at=8,3,2 size=1,2,3 id=a3 in=b2 p0=1 ev=4
trigger at=11.5,3,2 size=1,2,3 id=b3 in=a3 p0=1
trigger at=8,3,2 size=1,2,3 id=a4 in=b3 p0=1 ev=5
gate id=loops in=b1,b2,b3 p0=5
cleft at=3,3,3 dir=-x p0=0 p2=1
cleft at=13,3,3 dir=+x p0=1 p2=1
trigger at=9,17.5,3 size=14,3,3 id=in p0=1 ev=6
trigger at=9,16,3 size=6,2,3 id=near in=in p0=1
bus at=9,19,3.06 dir=-y in=near
trigger at=9,12,3 size=4,4,3 id=there p0=1 ev=7
pedestal at=9,10.6,3 id=quit p0=2000000 ev=8
gate id=q1 in=quit p0=3 p1=420 ev=11
gate id=q2 in=quit p0=3 p1=540 ev=12
gate id=q3 in=quit p0=3 p1=660 ev=13
gate id=q4 in=quit p0=3 p1=900 ev=14
gate id=q5 in=quit p0=3 p1=1080
prop at=4.7,8.3,3.4 size=1.7,1.7,5.6 p1=70 p2=1 in=q1
prop at=13.3,8.3,3.4 size=1.7,1.7,5.6 p1=-85 p2=2 in=q2
prop at=13.4,14,3.6 size=1.5,1.5,5.2 p1=95 p2=3 in=q3
prop at=9,7.2,3.2 size=2,2,6.4 p1=60 p2=0 in=q4
exit at=9,12,3 size=1,1,1 p0=1 in=q5
glow 4.7 8.3 6 0.3 3.4 2.4
glow 13.3 8.3 6 0.3 3.4 2.4
glow 13.4 14 6 0.3 3.0 2.1
glow 9 7.2 6.4 0.4 5.0 3.6
""")
    return c, """
wait 2
cam a 4 3 3.5 0 0
cam b 9 18 5 270 5
go 12.6 3
slide 14 3
go 12.6 3
slide 14 3
turn 330 0
shot c
go 12.6 3
slide 14 3
turn 330 0
shot cc
go 8 3.4
expect event 5
aim 8 19 4.7
fire 1
wait 10
shot d
go 3.8 3
slide 2 3
until ground
expect event 6
shot e
go 9 16.6
wait 20
shot f
go 9 11.8
expect event 7
aim 9 10.6 4
shot g
use
expect event 8
turn 270 10
wait 300
shot h
wait 300
shot i
until done 1500
"""


@chamber(99)
def title():
    c = Chamber("CLEAVE", 17, 11, 9, ambient=(0.006, 0.010, 0.010))
    c.room(2, 2, 2, 15, 9, 7, floor="%", ceil="%", walls="%", e="#", w="#")
    c.fill(2, 2, 1, 15, 4, 2, ".")
    c.fill(2, 7, 1, 15, 9, 2, ".")
    c.fill(2, 2, 0, 15, 4, 1, "_")
    c.fill(2, 7, 0, 15, 9, 1, "_")
    c.side(2, 2, 1, 15, 9, 2, "s", "C")
    c.side(2, 2, 1, 15, 9, 2, "n", "C")
    c.side(2, 4, 2, 15, 7, 3, "down", "+")
    c.lamps(3, 5, 4, 6, 7)
    c.lamps(8, 5, 9, 6, 7, "A")
    c.lamps(13, 5, 14, 6, 7)
    c.add("""
start at=3,5.5,2 p0=0
cleft at=2,5.5,3 dir=-x p0=0
cleft at=15,5.5,3 dir=+x p0=1
prop at=5.2,3,2 size=1.1,1.1,3.6 p1=80 p2=1
prop at=5.2,8,2 size=1.1,1.1,3.6 p1=-100 p2=2
prop at=11.8,3,2 size=1.1,1.1,3.6 p1=110 p2=3
prop at=11.8,8,2 size=1.1,1.1,3.6 p1=-90 p2=4
glow 5.2 3 3.8 0.2 1.6 1.2
glow 5.2 8 3.8 0.2 1.6 1.2
glow 11.8 3 3.8 0.2 1.6 1.2
glow 11.8 8 3.8 0.2 1.6 1.2
""")
    return c, """
wait 40
cam a 2.5 5.5 3.2 0 0
cam b 6 5.5 3.2 0 0
cam c 9 5.5 3.2 0 0
cam d 13 5.5 3.2 0 0
"""


def build(number, fast, look):
    c, script = CHAMBERS[number]()
    root = os.path.dirname(HERE)
    tools = os.environ.get("CLEAVE_BIN", os.path.join(root, "build", "host"))
    work = os.path.join(root, "build", "levels")
    os.makedirs(work, exist_ok=True)
    name = "title" if number == 99 else "c%02d" % number
    base = os.path.join(work, name)
    with open(base + ".txt", "w") as f:
        f.write(c.text())
    out = os.path.join("data", name)
    cmd = [os.path.join(tools, "mklevel"), base + ".txt", os.path.join(root, out + ".lvl")] + (["-fast"] if fast else [])
    made = subprocess.run(cmd, stdout=subprocess.PIPE, text=True, check=True, env=dict(os.environ, OMP_NUM_THREADS="4")).stdout
    print(made.split("\n")[0].split("/")[-1], flush=True)
    # Scripts name signals the way the chamber does; the game numbers them.
    for no, name in re.findall(r"signal (\d+) = (\w+)", made):
        script = re.sub(r"(?m)^((?:until|expect) !?sig) %s\b" % name, r"\1 " + no, script)
    with open(base + ".play", "w") as f:
        f.write(script)
    cmd = [os.path.join(tools, "play"), out + ".lvl", base + ".play"]
    if number != 99:
        cmd += ["-r", out + ".dem"]
    if look:
        cmd += ["-o", look]
    return subprocess.run(cmd, cwd=root).returncode


def main():
    args = sys.argv[1:]
    look = None
    if "-look" in args:
        i = args.index("-look")
        look = os.path.abspath(args[i + 1])
        os.makedirs(look, exist_ok=True)
        del args[i:i + 2]
    fast = "-fast" in args
    numbers = [int(a) for a in args if a != "-fast"] or sorted(CHAMBERS)
    failed = [n for n in numbers if build(n, fast, look)]
    if failed:
        print("FAILED:", *failed)
        sys.exit(1)


if __name__ == "__main__":
    main()
