#!/usr/bin/env python3
"""The Cinder Galleries: python3 tools/map1.py writes data/1.map.

The way: down the first shaft, along the first gallery and through the tally hut
(lamp 0) into the great shaft, which everything else is hung around. East of it
the pumps, where copper is, and through them the engine house (lamp 1). West of
it the gas galleries, where the dash is, and below them the sump (lamp 2). At its
foot the gate, behind that the railway, and at the end the hearth."""
from mapkit import Map

# Things "hint" with a number below 20 are keys (KEYS_ of teach.h): they hang over Wick where he can use them for the first
# time, until he has.
RUN, LEAP, SPIT, UP, SALT, SPECIAL, DASH, MAP = 0, 1, 2, 3, 5, 6, 8, 13

m = Map('The Cinder Galleries', 128, 96, seed=1)

# ---- Ground: seams of coal, beds of earth, and hard faults between them ----
m.seam([(0, 27), (22, 25), (44, 25), (62, 27)], 1.5, 'c')
m.seam([(18, 44), (30, 45), (44, 43), (62, 47)], 1.5, 'c')
m.seam([(84, 50), (104, 50), (127, 47)], 1.4, 'c')
m.seam([(84, 60), (104, 62), (127, 59)], 1.6, 'c')
m.seam([(0, 45), (10, 44)], 1.4, 'd')
m.seam([(88, 16), (100, 15), (127, 16)], 1.2, 'd')
m.seam([(6, 68), (30, 69), (58, 67)], 1.8, 'd')
m.seam([(0, 90), (127, 93)], 2.2, 'H')
m.seam([(2, 74), (30, 82), (44, 92)], 3, 'H')

# ---- The first shaft: open to the depth behind it ----
m.cave(11, 20, 7.5, 3.6, '.')
m.tunnel([(10, 0), (10, 8), (11, 17)], 4.8, ' ')
m.draw(4, 20, """
................
................
.....S......U...
################
""", S=('hint', RUN), U=('tube', 'cinder-wake'))
m.thing('start', 10, 3)

# ---- The first gallery: a gap to leap over, boards to burn, oil in a barrel ----
m.draw(19, 15, """
#######################
#########......########
######...........######
....................W..
....................W..
.................O..W..
................===.W..
......J....NS...|.|.W..
######....#############
######....#############
#######~~##############
#######################
""", J=('hint', LEAP), N=('tube', 'cinder-name'), S=('hint', SPIT), O=('barrel',))
m.thing('lantern', 31.5, 18, 3)
m.thing('foe', 36.8, 22, 'drip')
m.free(38, 22)

# ---- The tally hut ----
m.draw(41, 8, """
####################
###,,,,,,,,,,,,,,###
###,,K,,,Y,,,,C,,###
###,,,,,,,,,,,,,,###
BBBBBBBB====BBBBBBBB
B,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,B
,,,,,,,,,,,,,,,,,,,,
,,,,,,,,,,,,,,,,,,,,
,,,,,,,,,,,,,,,,,,,,
,,,,,,,,,,,,,,,,,,,,
,,,T,F,,,,A,,E,,P,,,
BBBBBBBBBBBBBBBBBBBB
""", K=('foe', 'sootbat'), Y=('tablet', 2), C=('cache', 30), T=('tablet', 0), F=('tube', 'cinder-fire'),
       A=('lamp', 0), E=('free',), P=('tube', 'cinder-lamps'))
m.thing('wall', 45, 17, 'window')
m.thing('wall', 57, 17, 'window')
m.thing('wall', 51.3, 15, 'decor-b')

# ---- The great shaft: all the galleries open into it ----
# Between a landing and the wall it is before there is always room to climb through, so that the walls of the shaft
# are ways from its foot to every gallery.
m.box(63, 2, 22, 64, ' ')
m.cave(74, 62, 12.5, 6, '.')
m.draw(61, 16, """
B,,??????????
B,,??????????
,,,??????????
,,,??????????
,,,??????????
,,,??????????
,,,??????????
BB?==========
BB???|????|??
BB???|????|??
B????|????|??
""")
m.draw(74, 29, """
==========?#
???|???|???#
???|???|???#
???|???|????
""")
m.draw(62, 37, """
#?=========
#???|???|??
#???|???|??
#???|???|??
""")
m.draw(75, 47, """
========?BBB
??|???|??###
??|???|??###
??|???|?????
""")
m.draw(62, 54, """
#?=========
#???|???|??
#???|???|??
#???|???|??
""")
m.draw(61, 67, """
BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB
################################
################################
""")
# Two stages on chains are the stairs from the engine house's landing to the gas galleries' on the other side.
def stage(x, y, under):
    """Four characters of it from (x, y), hanging from the planks in row `under`."""
    m.box(x, y, 4, 1, '-')
    top = y - 44 / 16
    m.thing('wall', x + 2, top + 22 / 16, 'tackle')
    while top > under + 7 / 16:
        top -= 1
        m.thing('wall', x + 2, top + .5, 'links')
stage(70, 44, 37)
stage(74, 41, 29)
m.thing('stamp', 67.6, 22, 'feature-a')
m.thing('hum', 67, 18, 5, 14)
m.thing('hint', 65.5, 22, MAP)
for x, y, what in ((66, 7, 'sootbat'), (81, 6, 'sootbat'), (82.8, 32, 'sootbat'), (65, 40, 'sootbat'), (79, 50, 'sootbat'),
                   (84.5, 22, 'drip'), (63.5, 31, 'drip'), (84.5, 39, 'drip'), (63.5, 48, 'drip'), (78, 28, 'drip')):
    m.thing('foe', x, y, what)
m.thing('lantern', 79.5, 33, 5)
m.thing('lantern', 68.5, 40, 4)
m.thing('lantern', 79.5, 51, 5)
m.thing('cache', 76, 40, 20)
m.thing('light', 74, 12, 0, 26)
# A niche high up on the left, above the roof of the hut and out of sight.
m.tunnel([(64, 5), (59, 4.5)], 1.7, '.')
m.cave(57, 5, 3.2, 2.2, '.')
m.thing('tally', 56.5, 5.5, 1)
m.thing('foe', 60.5, 4, 'drip')
# Its foot: the shrine of the jet, and the gate.
m.draw(62, 60, """
????????????????????????????????
????????????????????????????####
??????????????????????,,,,,,,,,B
??????????????????????,,,,,,,,,B
??????????????????????,,,,,,,,,B
??????????????????????,,,,,,,,,B
?....H..I.............,,,,G,,,,B
""", H=('shrine', 0), I=('hint', SPECIAL), G=('gate',))
m.thing('foe', 80, 66, 'husk')

# ---- East, above: the sorting loft, all of it wood ----
m.tunnel([(84, 11), (90, 11)], 2.2, '.')
m.draw(90, 3, """
####################################
####################################
WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW
W;;;;;;;;;;;;;;;;;;;;|;;;;;;;;;;;;;W
W;;;;;;;;;;;;;;;;;;;;|;;;;;;;;;;;;;W
W;;;;;;;;;;;;;;;;;;;;|;;;;;;;;;;;;;W
;;;;;;;;====;;;;;;;;;|;;;;====;;;;;W
;;;;;;;;|;;|;;;;K;;;;|;;;;|;;|;;;Q;W
;;;;;;;;|;;|;;======;W;;;;|;;|;====W
;;;R;;;;|OO|;H;|;;|;;W;;R;|;;|O|;;|W
WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW
####################################
""", K=('foe', 'sootbat'), Q=('tally', 3), R=('foe', 'husk'), O=('barrel',), H=('foe', 'fuseworm'))
m.row(6, (94, 106, 118), 'x', 'lantern')
m.things = [t if t[0] != 'lantern' or t[3] != ('x',) else ('lantern', t[1], t[2], (3,)) for t in m.things]
m.thing('cache', 120.5, 12, 25)

# ---- East: the pumps. A lever drains the pool, and copper is behind it ----
m.tunnel([(84, 26.5), (97, 26.5)], 2.4, '.')
m.cave(104, 24, 9, 7, '.')
m.draw(95, 19, """
#?????????????????????
??????????????????????
??????????????????????
????????????????......
????????????????......
????????????????...V..
????????????????.BBBBB
????????????????.#####
????????????????.#####
????????????????######
##~~~~~~~~~~~~~~######
##~~~~~~~~~~~~~~######
##~~~~~~~~~~~~~~~~....
###~~~~~~~~~~~~~~~....
####~~~~~~~~~~~~~~....
#######################
""", V=('lever', 1))
m.box(98, 28, 3, 1, '-')
m.box(105, 28, 4, 1, '-')
m.box(106, 29, 1, 1, 'M')
m.thing('door', 113.5, 33.5, 1, 1)
m.thing('heart', 106.5, 33)
m.thing('cache', 100.5, 33, 25)
m.free(94, 27)
m.thing('foe', 91, 28, 'husk')
m.thing('foe', 103, 18.5, 'drip')
m.thing('foe', 108, 19, 'drip')
m.thing('foe', 99, 19, 'sootbat')
m.thing('tablet', 111.6, 24.2, 1)
# The thin wall behind the pumps, and the powder somebody stored beside it.
m.box(104, 14, 4, 4, '%')
# Where the water goes: straight down, to the old drift.
m.box(114, 31, 3, 22, '.')
# The altar of copper. A wall of metal leads down from it to the coil.
m.draw(114, 18, """
#BBBBBBBBBBBB
#B,,,,,,,,,MB
#B,,,,,,,,,MB
#B,,,,,,,,,MB
.,,,,,,,,,,MB
.,,,,,,,,,,MB
.,,C,,A,,,,MB
BBBBBBBBB,,MB
########B,,MB
########B,,MB
########B,,MB
########B,,MB
########B,,MB
???#####B,,MB
???#####B,,MB
???#####B,,MB
???BBBBBB,,MB
???,,,,,,,,MB
???,,,,,,,,MB
???,,,Z,,,,MB
BBBMMMMMMMMMB
""", C=('tube', 'cinder-copper'), A=('altar', 1), Z=('coil', 2))
m.thing('hint', 122, 23.5, SALT)
# Behind the crystal the floor ends, and in the dark that slit looks like the wall: a lantern hangs down into it.
m.thing('lantern', 124, 19, 27)
m.thing('door', 117.6, 37.5, 2, 1)
m.thing('wall', 119, 20.6, 'decor-c')

# ---- East, below: the engine house. Husks stand on a walk of metal ----
m.draw(86, 34, """
BBBBBBBBBBBBBBBBBBBBBBBBBB####
B,,,,,,,,,,,,,,,,,,,,,,,,,,,,.
B,,,,,,,,,,,,,,,,,,,,,,,,,,,,.
B,,,,,,,,,,,,,,,,,,,,,,,,,,,,.
B,,,,,,,,,,,,,,,,,,BBBBBBBBB?.
B,,,,,,,,,,,,,,,,,,,,,,,,B##?.
B,,,,,,,R,,,,,,R,,,,,,,,,B##?.
B,,,,,-----------------,,B##?.
,,,,,,|,,,,,,,,,,,,,,|M,,B##?.
,,,,,,|,,,,,,,,,,,,,,|M,,B##?.
,,,,,,,,,,,,,,,,,,,,,,M,,B##?.
,,,,,,,,,,,,,,,,,,,,,,M,,B##?.
,,,C,,,,L,,,,,,,,,,,,,M,,B##?.
BBBMMMMMMMMMMMMMMMMMMMMBBB##?.
""", R=('wave', 'husk', 1), L=('lamp', 1), C=('coil', 3))
# It is locked until its people have had their say.
m.thing('brawl', 87, 35, 24, 12)
m.thing('bars', 111.5, 37)
m.thing('bars', 87.5, 46)
for x, y, what, n in ((104, 38, 'sootbat', 2), (94, 38, 'sootbat', 2), (99, 38, 'sootbat', 2), (92, 46, 'husk', 3), (105, 46, 'husk', 3), (99, 46, 'toad', 3)):
    m.thing('wave', x, y, what, n)
m.tunnel([(84, 44), (87, 44)], 2.6, '.')
m.box(86, 42, 1, 5, ',')
m.box(84, 47, 4, 1, 'B')
m.thing('door', 86.5, 46, 3, 1)
m.free(88, 46)
# Seen from the shaft, bricks in the dark are a wall: a light says that there is a room.
m.thing('lantern', 113.2, 36, 1)
m.thing('stamp', 100, 46, 'feature-b')
m.thing('hum', 100, 44, 6, 15)
m.thing('cache', 109, 46, 20)
# Fire to be had for whoever runs low in that fight, up where the bats are.
m.thing('wall', 93.5, 38.2, 'decor-e')
m.thing('wall', 101.5, 38.2, 'decor-e')

# ---- East, at the bottom: the old drift. What is in its way comes at the end of this file: the dressing depends on
# what is here. ----
m.tunnel([(84, 57), (92, 57)], 2.4, '.')
m.cave(98, 56, 7, 4, '.')
m.tunnel([(98, 57), (110, 57)], 2.4, '.')
m.cave(117, 55.5, 9, 4.6, '.')
m.box(100, 59, 6, 1, '.')
m.box(104, 53, 1, 7, 'W')
m.draw(84, 60, """
rrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrr
""")
m.box(112, 60, 5, 1, '#')
m.box(112, 60, 4, 1, '~')
m.thing('foe', 97, 58, 'husk')
m.thing('foe', 119, 53, 'toad')
m.thing('foe', 101, 53, 'fuseworm')
m.thing('tally', 124, 54, 2)
m.thing('cache', 121.5, 59, 40)
m.thing('stamp', 92.5, 59, 'clutter-e')

# ---- West, above: the gas galleries ----
m.tunnel([(63, 34), (58, 34)], 2.6, '.')
m.draw(38, 27, """
#########################
####fff######fff#########
###fffff####fffff########
##fffffff##fffffff#######
.........................
.........................
.........................
.........................
.........................
....R........R...T..S....
#########################
""", R=('foe', 'husk'), T=('tablet', 3), S=('free',))
m.box(58, 32, 6, 5, '.')
m.box(56, 37, 7, 1, '#')
# The coal cave.
m.cave(28, 34, 11, 7.5, '.')
m.cave(29, 40, 7, 4, '.')
m.tunnel([(17, 33), (24, 33), (31, 30), (39, 31)], 2.0, 'c', '#d')
m.box(24, 33, 5, 1, '=')
m.box(33, 37, 4, 1, '=')
m.thing('foe', 24, 27.5, 'sootbat')
m.thing('foe', 33, 28, 'sootbat')
m.thing('foe', 20, 36, 'fuseworm')
m.thing('foe', 31, 42, 'toad')
m.thing('lantern', 28, 29, 4)
m.thing('cache', 26, 32, 20)
# A keg against a wall of rubble, and Tam's tag behind it.
m.box(35, 41, 3, 3, '%')
m.cave(41.5, 41.5, 4, 2.2, '.')
m.thing('keg', 34, 43)
m.free(31, 42)
m.thing('tally', 42.5, 41, 0)
# The shrine of the dash.
m.draw(2, 28, """
BBBBBBBBBBBBBBBB#
B,,,,,,,,,,,,,,B#
B,,,,,,,,,,,,,,B#
B,,,,,,,,,,,,,,B#
B,,,,,,,,,,,,,,..
B,,,,,,,,,,,,,,..
B,,,,,,,,,,,,,,..
B,,,,,,G,H,,,,,..
B,,,BBBBBBBBBBBBB
B,,,B############
B,,,B############
""", G=('gift', 0), H=('hint', DASH))
m.thing('wall', 6, 32, 'window')
m.thing('wall', 14, 32, 'window')
m.thing('foe', 13, 35, 'husk')

# ---- West, below: the sump. Bad air lies in it, and firedamp hangs above ----
m.box(3, 36, 3, 14, '.')
m.cave(9, 50, 7, 4, '.')
m.cave(20, 54, 13, 8, '.')
m.cave(38, 54, 13, 8.5, '.')
m.cave(51, 55, 9, 6.5, '.')
m.box(4, 54, 6, 1, '#')
m.box(9, 55, 50, 9, 'k')
m.box(3, 55, 7, 9, '#')
for x, y, w in ((14, 56, 4), (24, 54, 4), (35, 56, 5)):
    m.box(x, y, w, 1, 'B')
    m.box(x + 1, y + 1, w - 2, 9, 'B')
m.box(45, 55, 11, 10, 'B')
m.box(45, 47, 11, 8, '.')
for x in range(12, 56):
    for y in range(44, 50):
        if m.at(x, y) == '.':
            m.put(x, y, 'f' if 27 < x < 44 else '.')
m.free(9, 53)
m.thing('foe', 15.5, 55, 'toad')
m.thing('foe', 37, 55, 'toad')
m.thing('foe', 26, 53, 'drip')
m.thing('foe', 21, 47, 'sootbat')
m.thing('lamp', 49.5, 54, 2)
m.thing('tablet', 47, 54, 4)
m.thing('foe', 53, 49, 'drip')
m.thing('cache', 30, 62, 45)
# From the lamp a way back to the foot of the shaft.
m.draw(55, 50, """
????????
,,,,,,,B
,,,,,,,B
,,,,,,,B
,,V,,,,B
BBBBB,,B
####B,,B
####B,,B
####B,,B
####B,,B
####B,,BB
####B,,,,
####B,,,,
####B,,,,
####B,,,,
####B,,,,
####BBBBB
""", V=('lever', 4))
m.thing('door', 62.5, 65, 4, 1)

# ---- Behind the gate: down to the main line ----
m.draw(88, 60, """
??????????????????
??????????????????
,,,,,,,,,,,,,,,,,B
,,,,,,,,,,,,,,,,,B
,,,,,,,,,,,,,,,,,B
,,,,,,,,,,,,,,,,,B
,,,T,,,,,,,,,,,,,B
BBBBBBBBBBBBB,,,,B
############B,,,,B
############B,,,,B
############B,,,,B
############B,,,,B
############B,,,,B
############B,,,,B
############B,,,,B
###########BB,,,,B
###########,,,,,,B
###########,,,,,,B
###########,,,,,,B
###########,,,,,,B
###########,,,,,,B
########BBBBBBBBBB
""", T=('tablet', 5))
m.box(88, 61, 18, 1, 'B')
m.box(58, 76, 41, 14, ',')
m.box(57, 75, 43, 1, 'B')
m.box(57, 76, 1, 9, 'B')
m.box(99, 82, 1, 3, 'B')
m.box(94, 81, 6, 1, 'B')
m.box(57, 81, 6, 1, 'B')
m.box(45, 85, 13, 5, '.')
m.box(99, 85, 13, 5, '.')
m.box(44, 84, 14, 1, 'B')
m.box(99, 84, 14, 1, 'B')
m.box(44, 90, 69, 1, 'r')
m.box(44, 91, 69, 2, '#')
# Signal bridges, and iron posts to climb up to them (they are made shorter below); the train goes past in front.
m.box(74, 83, 9, 1, '-')
m.box(66, 80, 5, 1, '-')
m.box(86, 80, 5, 1, '-')
m.box(68, 80, 1, 10, 'M')
m.box(78, 83, 1, 7, 'M')
m.box(88, 80, 1, 10, 'M')
for x in (68.5, 78.5, 88.5):
    m.thing('lantern', x, 78, 3)
m.row(82, (65.5, 74.2, 82.8, 91.5), 'arch')
m.row(78, (63, 73.5, 83.5), 'hang-c')
m.thing('gate', 97.5, 80.5, 3)
m.thing('gate', 59.5, 80.5, 1)
m.thing('arena', 58, 76.2, 41, 15)
m.thing('boss', 70, 89, 'hundredweight')
m.thing('cache', 47, 89, 30)
m.thing('cache', 110, 89, 30)

# ---- The hearth, and the way down ----
m.draw(26, 69, """
??????BBBBBBBBBBBBBBBBBBBBBBBBBB
??????B,,,,,,,,,,,,,,,,,,,,,,,,B
??????B,,,,,,,,,,,,,,,,,,,,,,,,B
??????B,,,,,,,,,,,,,,,,,,,,,,,,B
??????B,,,,,,,,,,,,,,,,,,,,,,,,B
??????B,,,,,,,,,,,,,,,,,,,,,,,,B
BBBBBBB,,,,,,,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,
B,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,
B,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,
B,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,
B,,,,,g,,,,,,,,,,,H,,,,,,,,,,,,,
B,,,,BBBBBBBBBBBBBBBBBBBBBBBBBBB
B,,,,B??????????????????????????
B,,,,B??????????????????????????
B,,,,B??????????????????????????
B,,,,B??????????????????????????
B,,,,B??????????????????????????
B,,,,B??????????????????????????
B,,,,B??????????????????????????
B,,,,B??????????????????????????
B,,W,B??????????????????????????
BBBBBB??????????????????????????
""", H=('hearth',), g=('gate', 2), W=('way', 2))
for x in (37, 41, 47, 51):
    m.pillar(x, 70, 81)
m.thing('wall', 54, 73.5, 'window')

# ---- The sealed level: crusts of the Damp that yield to later fires ----
m.tunnel([(119, 60), (119, 66)], 1.6, '.')
m.box(117, 62, 4, 2, '6')
m.draw(108, 66, """
BBBBBBBBB,,,,,,BBB
B,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,B
B,,,C,,,,,,,,,,,,B
BBBBBBBBBBBB333BBB
B,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,B
B,,,H,,,,,,,,,,,,B
BBBBBBBBBBBBBBBBBB
""", C=('cache', 80), H=('heart', 0, 1))                      # the second number: not to be had yet
m.row(68.5, (112, 122), 'decor-f')
m.row(75, (113, 121), 'slit')
m.free(119, 60.5)

# ---- Props ----
m.pillar(43, 13, 23)
m.pillar(60, 13, 23)
m.pillar(88, 35, 47)
m.pillar(110, 35, 38)
m.dress(3, 'clutter-b clutter-d clutter-g clutter-f clutter-h', 'hang-a hang-b hang-d', 'decor-a*1 decor-d*1 decor-e*5 decor-f*2 decor-g*2 decor-h decor-i decor-j*3 decor-k decor-l*1 decor-m*3 decor-n decor-o*2', .5, even=True)

# What the dressing has put into the train's hall and looks as if it were of use there goes away again, and its
# lanterns come to hang between the posts, right over the rails: they fall on the train. Not earlier, or else the
# dressing would fall out differently everywhere.
def in_hall(t): return 57 < t[1] < 100 and 75 < t[2] < 91
m.things = [t for t in m.things if not (in_hall(t) and t[0] in ('wall', 'lantern') and t[3][0] in (3, 'hang-c', 'decor-n'))]
for x in (64.5, 72.5, 84.5, 92.5):
    m.thing('lantern', x, 78, 7)
# The painted sun looks like one more creature beside a train that breathes fire: it changes places with two caps.
swapped = {(59.5, 88.5): ('decor-k',), (52.5, 32.5): ('decor-o',)}
m.things = [(*t[:3], swapped[t[1:3]]) if t[0] == 'wall' and t[1:3] in swapped else t for t in m.things]
# Painted ladders look as if they led somewhere, and Wick needs none.
m.things = [t for t in m.things if t[3] != ('decor-j',)]

# The great shaft is open to the depth behind it down to its very floor, also not earlier. The rock that the wall behind
# its foot was of ended in a rounded edge half way up, which looked like a hill to land on: whoever leapt for it fell
# through. Of what the dressing had hung there the name of the level went behind the gate, beside the hooks. And the mouth
# of the gallery over the gate is bricked, so that the wall behind it ends in a straight edge as well.
def at_foot(t): return 63 < t[1] < 85 and 55 < t[2] < 67
for y in range(54, 67):
    for x in range(63, 88):
        if m.at(x, y) == '.':
            m.put(x, y, ' ' if x < 85 or y > 61 else ',')
m.things = [t for t in m.things if not (t[0] == 'wall' and at_foot(t))]
m.things = [('wall', 101.6, 65.5, t[3]) if t[:3] == ('wall', 96.5, 65.5) else t for t in m.things]
m.thing('wall', 95.6, 63.2, 'decor-a')

# Ways up that stay whatever blasts and trains have done, also not earlier. Over the old drift a nose of the rock hangs so low
# that a leap from the rails gets hold of it: from there the wall leads back up into the shaft. In the train's hall the
# ledges before the gates rest on brackets that end in a stone within reach of a leap.
m.box(85, 55, 3, 2, '#')
m.things = [('wall', 95.5, 57, t[3]) if t[:3] == ('wall', 87.5, 56.5) else t for t in m.things]
for x, w, end in ((58, 5, 62), (94, 5, 94)):
    m.box(x, 82, w, 3, 'B')
    m.box(end, 85, 1, 2, 'X')

# The posts end two rows above the rails, so that he can run below them where the train goes past in front.
for x in (68, 78, 88):
    m.box(x, 88, 1, 2, ',')

# In the niches a fire burns that can be taken.
m.thing('wall', 91, 25.5, 'decor-e')
for x, y in [(t[1], t[2]) for t in m.things if t[3] == ('decor-e',)]:
    m.thing('niche', x, y)

# Where the air is bad, cages hang for the birds that noticed it first.
m.thing('hang', 56.2, 31.5, 'hang-c')
m.thing('hang', 21.5, 46.5, 'hang-c')

# The great shaft has a bell at each of its landings: at the head, at the big cave half way down, and at its foot, each
# with a lower note. The board that says what their strokes mean hangs by the first, where the window was, next to the
# wheel of the pit. (Nobody has to know it to get on. The bells are the last of the things, at the end of this file, so
# that the others keep their numbers.)
at = {(t[0], t[3]): i for i, t in enumerate(m.things)}
board = at['wall', ('decor-l',)]
window = next(i for i, t in enumerate(m.things) if t[:3] == ('wall', 57, 17))
m.things[board] = ('wall', 57, 16.6, ('decor-l',))
del m.things[window]

# The old drift is a back door into the engine house. Whoever came through it never saw the altar of copper and left
# without the green salt, so what stood in its way first, a wall of boards, is a crust now that asks for it.
m.box(104, 53, 1, 7, '2')

# Behind the gate that leads from the train's hall to the hearth a lantern hangs far down: whoever stands on the rails and
# does not know where to go sees light on the ledge up there.
m.thing('lantern', 55.8, 78, 29)

# Fire goes up as well: a lantern hangs over the place where he has just learnt to spit, and it falls and burns.
m.thing('hint', 32.5, 22, UP)

# ---- Where the draught leads, one after the other (draught.h); the east and the west can be done in any order ----
for x, y in ((51.5, 22.5), (67.5, 66.5)):
    m.thing('goal', x, y)
for x, y in ((114.5, 24.5), (120.5, 24.5), (120.5, 37.5), (94.5, 46.5), (89.5, 46.5)):
    m.thing('goal', x, y, 'east')
for x, y in ((9.5, 35.5), (49.5, 54), (57.5, 54.5)):
    m.thing('goal', x, y, 'west')
for x, y in ((88.5, 66.5), (59.5, 80.5), (44.5, 80.5), (29.5, 90.5)):        # the gate; the one behind the train; the hearth; on
    m.thing('goal', x, y)
m.advice(
    'The first lamp hangs in the tally hut, to the right of you. Wood bars the way. Set it alight, then push through.',
    'At the bottom of the shaft, left of the great gate, lies the Jet: a fire that reaches far. Take it with you.',
    'Climb to the tally hut and cross the shaft. Past the flooded pumps is a lever. It opens a door, far below.',
    'At the end of that same gallery grows a green crystal. Touch it. Copper: fire that runs along metal.',
    'Go down behind the crystal. There is a coil of wire, and only green fire wakes it.',
    'The engine house shuts behind you. Clear it, and the bars go up again. One of the lamps is in there.',
    'A last coil hangs at the west wall of the engine house. Green fire again: it opens the way back to the shaft.',
    'Far in the west, where the gas galleries end, lies the Dash. Do not spit where the air glitters: it goes off.',
    'One lamp is down in the sump. The air on its floor is bad, and no fire burns in it. Leap, and dash across.',
    'Beside that lamp stands a lever. It opens the way to the foot of the shaft, so you need not climb back.',
    'The great gate at the foot of the shaft has seen all three. It sinks for whoever stands before it.',
    'Mind the train. It knows nothing but its rails, and now and then it has to stop and catch its breath.',
    'The hearth is left of the hall, and it is cold. Stand in its mouth until it has taken your fire.',
    'The way down is left of the hearth. I have gone ahead. Mind the roots.')

# ---- The bells of the great shaft ----
for x, y, note in ((62.4, 17, 4), (62.4, 32, 2), (85.4, 62, 0)):
    m.thing('callbell', x, y, note)

# ---- What Wick is told when he looks at what hangs and stands about ----
m.say('decor-a', 'The first level. Six more below it, if you believe the people who came up.')
m.say('decor-b', 'The needle stands a hair below the red. It has stood there for years.')
m.say('decor-c', 'A good pick, hung up by somebody who meant to come back for it.')
m.say('decor-d', 'The night shift, a tag for each. One hook is empty: that one never took theirs off.')
m.say('decor-e', 'A niche for a small fire. Whoever passed put something on it, as a matter of course.',
      'Candle ends, a button, half a biscuit. Small things, for a small fire.')
m.say('decor-f', 'A survey of the seam. The circle says: warm here. Somebody has written beside it: too warm.',
      'The same survey, a year later. The circle is larger.')
m.say('decor-g', 'It has stopped. The shift that it was counting never came to an end.',
      'This one stopped, too, four hours after the other. Four hours are a long time down here.')
m.say('decor-h', 'Steam, water, air. The wheel has rusted fast and will not turn again, for anybody.',
      'Somebody has tied a rag round the wheel. That means: not this one.',
      'If you lay your ear on the pipe, you can hear the next pipe.')
m.say('decor-i', 'Hooks for the lamps of a whole shift. Two of them came back.',
      'Lamp room, rule one: who has no lamp stays up. Rule two: who has one goes down.',
      'The glass is black on the inside. That one went out slowly.')
m.say('decor-k', 'Two caps, and a lamp on each. The oil in them has dried up.',
      'Under the brim somebody has scratched a line for every shift. There is no room left.',
      'They have been put down with care, side by side, facing the way out.')
m.say('decor-l', 'One ring: stop. Two: up. Three: down. For what happened there was no ring.')
m.say('decor-m', 'Two coats and a shovel. In one of the pockets is a crust of bread, wrapped in paper.',
      'A name is sewn into the collar, and below it, smaller, the name of whoever wore it before.')
m.say('decor-n', 'Drills, and forty yards of rope. A note says: not long enough.',
      'The drills are sharp. Somebody did that on the last day, although it was the last day.')
m.say('decor-o', 'The day shift painted it for the night shift. It winks at everybody who goes down.',
      'Another sun. This one was painted from memory.')
m.say('callbell', 'One rope for all the landings. At the top of it somebody sat in the winding house, and listened.',
      'The rope is still taut.',
      'The last bell. Whoever rang down here wanted to go home.')
m.say('hang-a', 'It used to lift things. Now it only points down.')
m.say('hang-c', 'A cage for one small bird, its door open. Where one of these hangs, look at the air before you spit.',
      'Another cage. It knew before anybody else.')
m.say('feature-a', 'The wheel of pit seven. It let down more people than it brought up. It stands still: whoever goes down has to climb.')
m.say('feature-b', 'She pulled eleven tons up the shaft in a minute. Then somebody asked her to wait.')
# What the train leaves behind where it ends (sight.h).
m.thing('spot', 83.5, 87.5, 'after', 150, 60)
m.say('after', 'Chalk on the cab: forty down, forty up, line after line. The last line says: thirty-nine up.')
# Two doors that somebody going down the shaft takes for ways in.
m.say('door-3', 'It does not open from this side.')
m.say('door-4', 'It does not open from this side.')

m.save(1)
