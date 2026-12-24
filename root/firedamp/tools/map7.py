#!/usr/bin/env python3
"""The Damp: python3 tools/map7.py writes data/7.map.

The way: down the first shaft and past the black sun; the watch room, where orange
is; over the black lake into the great hall, with the rose above and the face at
its foot. The gloom in the hall sinks with every colour that comes back, and lets
him to the next doors. West: the railway without a train (green), below it the
garden without colour (red) and lamp 0. East: the shaft where water burns
(yellow), the lake where ice is warm (pale blue) and lamp 1. Then, further down,
the foundry of shadows (white), those who watch (deep blue) and lamp 2. The last
colour, violet, is won in the hall itself. The gate stands at its foot; behind it
the long walk leads round and down to the last hall, which lies right below. The
deepest place of all is no part of the way: it lies under the mouth."""
from mapkit import Map

m = Map('The Damp', 128, 96, seed=7)

# Signals. 1..8: the colour of hue n - 1 is back (stratum7.h).
ORANGE, GREEN, RED, YELLOW, VIOLET, WHITE, PALE, BLUE = range(1, 9)
FIVE, ALL = 10, 12                                         # the colours that the two upper branches have; and all
FLOWERS = 24
BACK_0, BACK_1, BACK_2, INTO_EAST, INTO_WEST = 30, 31, 32, 33, 34
KEPT, FED, FOUND, WARM, FIRE = 40, 41, 42, 43, 44          # the round's lights all burn; the mouth is done with; he has been before the last hall;
                                                           # the little ones sit by the fire; and there is one
THROUGH = 45                                               # the gate has let him through
# Hues, for things that want one.
CARBON, COPPER, STRONTIUM, SODIUM, POTASSIUM, MAGNESIUM, CRYOLITE, SULPHUR = range(8)

# ---- Ground: bones of older ground in the rock, and hard faults ----
m.seam([(0, 40), (30, 41), (52, 40)], 1.0, 'b')
m.seam([(76, 37.5), (100, 38), (127, 37)], 1.0, 'b')
m.seam([(0, 58), (40, 58.5)], 1.2, 'H')
m.seam([(76, 65), (127, 67)], 2.0, 'H')
m.seam([(90, 72), (127, 84)], 1.6, 'b')
m.seam([(2, 82), (38, 86)], 1.6, 'b')

# ---- The first shaft, and the black sun over black water ----
m.draw(0, 0, """
HHHHHHHHHHHHHHHHHHHHHHHHHHHHHHHH
H##..###########################
H##..###########################
H##..#####'''''''###############
H##..###''''''''''''############
H###..#''''''''''''''###########
H###..''''''''''''''''##########
H###..''''''''''''''''.#########
H##...''''''''''''''''..########
H##..'''''''''''''''''..........
H##..'''''''''''''''''..........
H##..'''''''''''''''''T.........
H#####'=====''====''==###.....##
H#####~~~~~~~~~~~~~~~~###.....##
H#####~~~~~~~~~~~~~~~~###.....##
HHHHHHHHHHHHHHHHHHHHHHHHHHHHHHHH
""", T=('tube', 'damp-arrive'))
m.thing('watch', 24.4, 11.5, 0)
m.thing('start', 3.9, 2)
m.thing('pool', 25, 13, 'calm', 5, 2)
m.thing('hint', 4.4, 10.6, 21)
m.thing('cache', 27.5, 14.5, 20)
m.thing('cache', 12.6, 14.5, 30)

# ---- The watch room ----
m.draw(12, 16, """
BBBBBBBBBBBBBBBBBBBBB
B,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,====B
B====,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,,
B,,,,,,,,,,,,,,,,,,,
B,,,,,,,,,,,,,,,,,,,
BBBBBBBBBBBBBBBBBBBBBBB
""")
m.thing('watch', 14.5, 20.5, 20)
m.thing('watch', 18.5, 25.5, 21)
m.thing('watch', 29, 19.5, 22)
m.thing('vigil', 13, 17, 18, 9)
m.thing('dial', 22, 18.6)
m.thing('wall', 22, 18.6, 'decor-b')
# A cupboard behind boards.
m.box(6, 21, 6, 5, 'B')
m.box(7, 22, 5, 3, ';')
m.box(12, 22, 1, 3, 'W')
m.thing('cache', 8.6, 24.5, 30)
m.thing('tear', 24, 22.2, CARBON)
m.thing('tablet', 28.5, 25.5, 0)
m.thing('hint', 29, 24.5, 22)
m.thing('frame', 11.5, 15, 21, 14.3)                       # the hollow with the first cache lies above it
m.thing('frame', 0, 0, 22, 16)                             # after that one, which would show itself to whoever dives above it

# ---- The black lake ----
m.draw(31, 1, """
######################
#############.....####
#############.....####
############.......###
####OOOOOOOOOOO..OOO##
#......'''''''''''''##
#...''''''''''''''''.#
#...''''''''''''''''.#
....''''''''''''''''.#
....''''''''''''''''.B
....''''''''''''''''.B
#...''''''''''''''''..
#...''''''''''''''''..
#...''''''''''''''''..
#...#''''''''''''''.BB
#...#~~~~~~~~~~~~~~~B#
#...#~~~~~~~~~~~~~~~##
#...#~~~~~~~~~~~~~~~##
#...#~~~~~~~~~~~~~~~##
#...#~~~~~~~~~~~~~~~##
#...#~~~~~~~~~~~~~~~##
....#~~~~~~~~~~~~~~###
....##~~~~~~~~~~~#####
....##################
BBBBB#################
""")
m.box(31, 9, 1, 3, '.')
m.thing('wall', 43.4, 12.1, 'feature-a')
m.thing('memory', 36, 15, 15)
m.thing('memory', 38, 11.4, 2)
m.thing('memory', 42, 8.4, 2)
m.thing('door', 51.6, 14.5, ORANGE, 1)
m.thing('chord', 50.4, 10.6, 'h0', 0)
m.thing('hint', 34.5, 12, 23)
m.thing('frame', 31, 2, 22, 19)
m.thing('tally', 45.4, 3.4, 21)

# ---- The great hall ----
m.box(53, 2, 23, 56, 'B')
m.box(54, 6, 21, 51, ',')
m.box(55, 5, 19, 1, ',')
m.box(57, 4, 15, 1, ',')
m.box(60, 3, 9, 1, ',')
# So short that whoever climbs a wall gets round them by himself.
for y in (15, 23, 31, 36, 42, 47):
    m.box(54, y, 2, 1, 'B')
    m.box(73, y, 2, 1, 'B')
m.box(61, 57, 7, 1, 'G')
for x, y, h in ((53, 12, 3), (53, 28, 3), (53, 39, 3), (53, 52, 5), (75, 20, 3), (75, 33, 3), (75, 44, 3), (75, 53, 4)):
    m.box(x, y, 1, h, ',')
m.thing('rose', 64.5, 10)
m.thing('mirror', 54, 3, 21, 54)
m.thing('watch', 4.5, 11.5, 0)                                 # at the foot of the first shaft: the first thing that he comes to
m.thing('wall', 64.5, 50.8, 'landmark-a')
m.thing('pool', 54, 17, 'calm', 21, 40)
for n, y in ((1, 33), (2, 36), (3, 43.5), (4, 44), (5, 51.5), (6, 53.5), (7, 56.4), (8, 56.9)):
    m.thing('level', 64.5, y, n)
m.thing('tube', 55, 14.5, 'damp-tube-1')
m.thing('frame', 52, 2, 26, 57)
# Windows, one above the other, so that from each of its floors one looks out.
for x, y, name in ((64.5, 20.5, 'arch'), (59.6, 27.4, 'window'), (69.4, 27.4, 'window'), (64.5, 34, 'arch'),
                   (59.6, 40, 'slit'), (69.4, 40, 'slit'), (64.5, 40.4, 'window')):
    m.thing('wall', x, y, name)
for x in (57.4, 71.6):
    m.pillar(x, 6, 57)

# ---- West: the railway ----
m.draw(0, 26, """
########################################OOOO##########
#########''''''''''OOOOOOOOOOOOOOOOOO''''''''BBBBBBBBB
BBBBBB''''''''''''''''''''''''''''''''''''''',,,,,,,,,
BBBBB'''''''''''''''''''''''''''''''''''''''',,,,,,,,,
BB,,,,,''''''''''''''''''''''''''''''''''''',,,,,,,,,,
BB,,,,,'''''''''''''''''''''''''''''''''''''=========B
BB,,,,,'''''''''''''''''''''''''''''''''''''',,,,,,,,B
BB,,,,,'''''''''''''''''''''''''''''''''''''',,,,,,,,B
BB..rrr''''''''''''''''''''''''''''''''''''''rrrrrrrrB
BB..###''''''''HH''''''''HH''''''''''HH''''''#########
##..###''''''''HH''''''''HH''''''''''HH''''''#########
##..###''''''''HH''''''''HH''''''''''HH''''''#BBBBBBBB
##..####'''''''HH''''''''HH''''''''''HH'''''##B,,,,,,,
##..##########################################B,,,,,,,
##..##########################################B,,,,,,,
##..############################################,,,,,,
""")
m.thing('train', 6, 34, 46)
m.thing('memory', 7, 34, 'rail', 13)                          # with gaps: nobody remembers all of it
m.thing('memory', 23, 34, 'rail', 9)
m.thing('memory', 34.5, 34, 'rail', 10)
m.thing('foe', 35.5, 36.5, 'reacher')                         # he can see it from the platform, and it does not reach that far
m.thing('pool', 7, 36, 'wild', 38, 3)
m.thing('foe', 26, 31.6, 'semaphore')
m.thing('foe', 16, 31.6, 'semaphore')
m.thing('tear', 6, 31.2, COPPER)
m.thing('door', 4.4, 33.5, GREEN, 1)
m.thing('chord', 4.4, 28.9, 'h1', 0)
m.thing('hint', 49, 30.5, 25)
m.thing('zone', 52.5, 29.5, INTO_WEST, 5)
m.thing('door', 52.6, 30.5, INTO_WEST, 1)
m.thing('watch', 47, 30.5, 0)                                 # to warm at, before and after

# ---- West, below: the garden without colour, and lamp 0 ----
m.draw(0, 40, """
##..######################################?????
##..####..........######..........#########..??
##..###............................#######...??
##..##..............................#####...###
##...................................###...####
##.........................................####
##........................................#####
##........................................#####
###......................................######
####.....................................######
######.................................########
########..............................#########
############.......WW..............############
#############......WW..........################
#####3.............WW..........################
##...3............HHHH.........################
##...3....#.....HHHHHHHH......#################
##############################################?
""")
m.box(19, 47, 2, 6, 'W')
m.box(16, 46, 8, 1, '=')
m.box(45, 38, 8, 4, ',')
m.box(44, 42, 10, 1, 'B')
m.thing('pool', 11, 53, 'wild', 20, 4)
m.thing('watch', 6.8, 50.4, 0)                                 # to warm at, and he sees at once what the first flower wants
m.thing('flower', 8.5, 49.5, FLOWERS)
m.thing('flower', 20, 43, 'hang', FLOWERS + 1)
m.thing('flower', 36, 51, FLOWERS + 2)
m.thing('meadow', 1, 49, 7)
m.thing('meadow', 4, 49, 6)
m.thing('meadow', 32, 50, 8)
m.thing('wall', 28.4, 49.2, 'feature-b')
for x, y, name in ((6.5, 45.5, 'decor-d'), (14.2, 44.4, 'decor-e'), (35.6, 46.2, 'decor-d'), (24.6, 43.2, 'decor-c'), (12.6, 49.6, 'decor-e')):
    m.thing('wall', x, y, name)
m.thing('brood', 14, 53, 3)
m.thing('brood', 28, 53, 3)
m.thing('tear', 40.6, 45.4, STRONTIUM)
m.thing('heart', 3, 55.4)
m.thing('hint', 6, 47, 26)
m.thing('lamp', 48.5, 41.5, 0)
m.thing('zone', 48.5, 41, BACK_0, 4)
m.thing('door', 52.4, 41.5, BACK_0, 1)
m.thing('door', 45.2, 41.5, RED, 1)
m.thing('chord', 45.2, 37.7, 'h2', 0)

# ---- East: the shaft where water burns ----
m.draw(76, 0, """
HHHHHHHHHHHHHHHHHH
##,,,,,,,,,,,,,,,#
##,,,,,,,,,,,,,,,.
##,,,,,,,,,,,,,,,.
##,,,,,,,,,,,,,,,.
####444444444#####
###O.........O####
###O.........O####
###O.....OOOOO####
###O.........O####
###O.........O####
###O.........O####
###O.........O####
###O.........O####
###O.........O####
###OOOOO.....O####
###O.........O####
###O.........O####
###O.........O####
###O.........O####
.............O####
.............O####
.............O####
####.........O####
####.........O####
####.........O####
####ooooooooo#####
####ooooooooo#####
####ooooooooo#####
####ooooooooo#####
##################
""")
m.thing('tide', 80, 6, 9, 20)
m.thing('sluice', 79.5, 20, 3)
m.thing('foe', 81.8, 14.5, 'gloomling')
m.thing('foe', 87, 7.5, 'gloomling')
m.thing('cache', 86.6, 7.5, 30)
m.thing('tear', 90.3, 3.7, 'open', SODIUM)
m.thing('zone', 75.6, 21, INTO_EAST, 5)
m.thing('door', 76.6, 22.5, INTO_EAST, 1)
m.thing('hint', 79, 21.5, 24)

# ---- East: the lake where ice is warm ----
m.draw(92, 1, """
###################################
.##################################
...OOOOOOOOOOOOOOOOOOOOOOOOOOO#####
....''''''''''''''''''''''''''.####
##...''''''''''''''''''''''''''.###
##....''''''''''''''''''''''''''.##
###...''''''''''''''''''''''''''.##
###...''''''''''''''''''''''''''.##
###...''''''''''''''''''''''''''...
####..''''''''''''''''''''''''''...
####..''''''''''''''''''''''''''...
########''''''''''''''''''''#####..
########~~~~~~~~~~~~~~~~~~~~#####..
########~~~~~~~~~~~~~~~~~~~~#####..
########~~~~~~~~~~~~~~~~~~~~#####..
########~~~~~~~~~~~~~~~~~~~~#####..
########~~~~~~~~~~~~~~~~~~~~~~###..
#########~~~~~~~~~~~~~~~~~~~~~###..
##########~~~~~~~~~~~~~~##########.
##################################.
""")
# The shaft down from there. The last two columns are rock from top to bottom: the picture ends in the last but one, and
# whoever is at a wall on that side ought to see it.
m.box(126, 1, 1, 35, '#')
m.box(123, 5, 1, 1, '#')
m.box(124, 6, 1, 3, '#')
m.box(124, 12, 2, 12, '.')
m.thing('warm', 99, 12, 22, 9)
m.thing('gale', 99, 3, 21, 10)
m.thing('foe', 117, 7.4, 'mask', 1)                            # it sleeps out there: he learns the ice alone
m.thing('tear', 121.4, 9, 'open', CRYOLITE)
m.thing('door', 123.4, 11.5, PALE, 1)
m.thing('chord', 123.4, 5.7, 'h6', 0)
m.thing('hint', 97, 10, 27)
m.thing('heart', 119.4, 17.4)
m.thing('frame', 94, 1.5, 33, 18)

# ---- East: those who float, and lamp 1 ----
m.draw(93, 24, """
??????BBBBBBBBBBBBBBBBBBBBBBBBB..?
??????B,,,,,,,,,,,,,,,,,,,,,,,B..?
??????B,,,,,,,,,,,,,,,,,,,,,,,B..?
??????B,,,,,,,,,,,,,,,,,,,,,,,B..?
??????B,,,,,,,,,,,,,,,,,,,,,,,B..?
BBBBBBB,,,,,,,,,,,,,,,,,,,,,,,B..?
B,,,,,B,,,,,,,,,,,,,,,,,,,,,,,B..?
B,,,,,B,,,,,,,,,,,,,,,,,,,,,,,B..?
B,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,..?
,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,..?
,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,..?
,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,..?
BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB
""")
m.box(76, 33, 18, 3, '.')
m.thing('brawl', 100, 25, 23, 11)
m.thing('bars', 123.5, 35.5, 0)
m.thing('bars', 99.5, 35.5, 1)
m.thing('lamp', 96.5, 35.5, 1)
m.thing('zone', 95, 34, BACK_1, 3)
m.thing('door', 77.5, 35.5, BACK_1, 1)
m.thing('wall', 112, 31.8, 'feature-c')
for x, y, what, n in ((116, 27.6, 'mask', 1), (102, 26, 'gloomling', 1), (122, 26, 'gloomling', 1),
                      (107, 27.6, 'mask', 2), (120, 28.6, 'mask', 2),
                      (111.6, 26.8, 'mask', 3), (102.4, 28.6, 'mask', 3), (112, 26, 'gloomling', 3), (121, 26, 'gloomling', 3),
                      (104.8, 31, 'mask', 4), (118.4, 31.4, 'mask', 4), (111.8, 30.4, 'mask', 4)):
    m.thing('wave', x, y, what, n)

# ---- East, below: the foundry of shadows ----
m.draw(76, 40, """
####################################################
####,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,##
####,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,##
####,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,##
,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,##
,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,##
,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,##
XXXXXXXXXXXXXXXXXXXXXXXXXXXXX,,,,XXXXXXXXXXXXXX,,,##
############################X,,,,X############X,,,##
############################X,,,,X############X,,,##
""")
for x, w in ((83, 4), (89, 4), (97, 3), (101, 3), (112, 5)):
    m.thing('press', x, 41, w, 6)
m.thing('pool', 105, 47, 'calm', 4, 3)
m.thing('door', 77.6, 46.5, FIVE, 1)
m.thing('chord', 73, 43.4, 'h01236', FIVE)
m.thing('watch', 74.2, 46.5, 0)
m.thing('watch', 94.9, 46.5, 0)                               # half way, where nothing falls on him
m.thing('foe', 107, 47.5, 'reacher')
m.thing('hint', 80.5, 45.5, 28)
m.thing('tear', 120, 43.4, 'open', MAGNESIUM)
m.thing('door', 122.4, 46.5, WHITE, 1)
m.thing('chord', 122.4, 40.4, 'h5', 0)

# ---- East, below: those who watch ----
m.draw(97, 50, """
BBBBBBBBBBBBBBBBBBBBBBBBB,,,,BB
B,,,,,,,,,,,,,,,,,,,,BB,,,,,,BB
B,,,,,,,,,,,,,,,,,,,,BB,,,,,,BB
B,,,,,,,,,,,,,,,,,,,,BB,,,,,,BB
B,,,,,,,,,,,,,,,,,,,,BB,,,,,,BB
B,,,,,,,,,,,,,BB,,,,,,,,,,,,,BB
B,,,,,,BB,,,,,BB,,,,,,,,,,,,,BB
,,,,,,,BB,,,,,BB,,,,,,,,,,,,,BB
,,,,,,,BB,,,,,BB,,,,,,,,,,,,,BB
BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB
""")
m.thing('foe', 99, 54.6, 'watcher', 0, 0)
m.thing('foe', 108.5, 51.3, 'watcher', 4, 1)
m.thing('foe', 116.9, 52.6, 'watcher', 8, 2)
m.thing('tear', 108.6, 55.4, SULPHUR)
m.thing('hint', 122, 57.5, 29)
m.thing('watch', 124.6, 58.5, 0)

# ---- East, below: the mouth, and lamp 2 ----
m.draw(76, 50, """
B#####BBBBBBBBBBBBBBBB
B#####B,,,,,,,,,,,,,,B
B#####B,,,,,,,,,,,,,,B
,,,,,,B,,,,,,,,,,,,,,B
,,,,,,B,,,,,,,,,,,,,,B
,,,,,,B,,,,,,,,,,,,,,B
,,,,,,,,,,,,,,,,,,,,,B
BB,,,,,,,,,,,,,,,,,,,,
##,,,,,,,,,,,,,,,,,,,,
##BBBBBBB,,,,,,,,,BBBB
#########,,,,,,,,,####
#########,,,,,,,,,####
#########,,,,,,,,,####
######################
""")
m.thing('pool', 85, 59, 'calm', 9, 4)
m.thing('pool', 82, 57, 'sleeps', 15, 2)
m.thing('brawl', 82, 51, 15, 12)
m.thing('bars', 97.5, 58.5, 0)                                  # in the doorway: between bars and a wall behind them he would be stuck
m.thing('bars', 81.6, 56.5, 1)
for x, y, what, n in ((84, 52, 'gloomling', 1), (95, 52, 'gloomling', 1), (89.5, 59.5, 'maw', 2)):
    m.thing('wave', x, y, what, n)
m.thing('lamp', 78.6, 58.5, 2)                                  # far enough from the bars: from in there it neither catches nor warms
m.thing('zone', 79.6, 58, BACK_2, 3)
m.thing('door', 76.6, 56.5, BACK_2, 1)

# ---- Behind the gate: Marl's round, with seven lights between arches ----
m.draw(43, 52, """
#,,,,,,,,,,
#,,,,,,,,,,
#,,,,,,,,,,
#,,,,,,,,,,
#,,,,,,,,,,
#,,,,BBBBBB
B,,,,B#####
,,,,,B#####
,,,,,B#####
,,,,,B#####
,,,,,B#####
,,,,,B#####
BBBBBB#####
""")
m.thing('gate', 51.5, 56.5, 0)
m.thing('frame', 44, 44.25, 10, 14.75)                        # in the picture of the hall it would be cut off
m.thing('door', 53.4, 56.5, 1, 8)                             # it wants all eight colours,
m.thing('chord', 57, 50.6, 'h01234567', ALL)                  # and says so to him who stands before it
m.thing('zone', 47.6, 55.5, THROUGH, 3)
m.box(1, 58, 43, 1, 'B')
m.box(2, 59, 42, 5, ',')
m.box(6, 64, 38, 2, 'B')
for x in (41.6, 35.5, 29.5, 23.5, 17.5, 11.5):
    m.thing('bay', x, 63.5, 3)
for x in (45.6, 38.5, 32.5, 26.5, 20.5, 14.5, 8.5):
    m.thing('watch', x, 63.5, 'round')
m.thing('tablet', 47.2, 63.5, 1)
m.thing('tube', 24.6, 63.5, 'damp-tube-2')
# The shaft at its end. Half way down it a door, and behind that the table.
m.box(1, 58, 1, 24, 'B')
m.box(2, 59, 4, 18, ',')
m.box(6, 66, 1, 6, 'B')
m.box(6, 70, 22, 2, 'B')
m.box(6, 67, 4, 3, ',')
m.box(10, 66, 16, 4, ',')
m.box(26, 65, 1, 6, 'B')
m.thing('beads', 8.6, 66.3, KEPT)
m.thing('door', 6.6, 69.5, KEPT, 1)
m.thing('table', 12, 69.5, 12)
m.thing('cache', 24.6, 69.5, 80)
# Whoever stored powder here has also left his tag.
m.box(1, 77, 7, 6, 'B')
m.box(2, 77, 5, 1, '=')
m.box(2, 78, 5, 4, ',')
m.thing('keg', 4.2, 76.5)
m.thing('tally', 3.6, 80.6, 22)
m.thing('cache', 5.4, 81.5, 40)

# ---- Those who have never been warm ----
m.box(6, 72, 30, 5, '.')
m.box(7, 71, 28, 1, 'O')
m.box(8, 77, 25, 3, '.')
m.box(33, 77, 3, 3, 'B')
m.box(8, 80, 28, 1, '#')
m.box(17, 76, 7, 4, 'X')
m.cave(11.8, 73.6, 3.4, 1.9, ' ', '.')                       # one more row, and its ragged edge hangs out below the ledge
m.cave(28.6, 73.8, 3.4, 2, ' ', '.')
m.thing('pool', 8, 77, 'wild', 25, 3)
# From each shore up to the island like flat stairs: whoever runs keeps his feet on them in both directions.
for i in range(3):
    m.thing('memory', 8 + i * 3, 76.65 - i * .3, 3)
    m.thing('memory', 30 - i * 3, 76.65 - i * .3, 3)
m.thing('bowl', 20.5, 75.5, FIRE)
m.thing('huddle', 20.5, 75.5, 7, WARM)
m.thing('shy', 32.6 + 1, 76.5)
m.thing('tablet', 6.4, 76.5, 2)
# The way on, and down. From below one comes out in Marl's round again.
m.box(35, 71, 1, 3, 'B')
m.thing('door', 35.5, 76.5, WARM, 1)
m.box(35, 65, 6, 26, 'B')
m.box(36, 66, 4, 25, ',')
m.box(35, 74, 1, 3, ',')
m.box(36, 64, 4, 2, 'B')
m.thing('plug', 36, 64, 4, FOUND)
for y in (68.5, 80, 84.4):
    m.thing('wall', 38, y, 'slit')
m.box(28, 85, 8, 7, 'B')
m.box(29, 86, 11, 5, ',')
m.box(35, 91, 5, 1, 'B')
m.thing('zone', 37.5, 90, FOUND)
m.thing('tablet', 34.6, 90.5, 4)
m.thing('watch', 31, 90.5, 0)
m.thing('wall', 32.6, 87.6, 'decor-j')

# ---- The deepest place, below the mouth ----
m.box(87, 63, 5, 3, 'X')
m.box(88, 63, 3, 2, 'B')
m.box(88, 65, 3, 1, '.')
m.thing('won', 89, 55, FED)
m.thing('sink', 89, 61, FED)
m.thing('plug', 88, 63, 'sings', 3, FED)
m.tunnel([(89.5, 66.5), (91, 69), (95, 70.5), (100, 71.5)], 1.7)
m.cave(111, 78, 14, 12.5)
m.cave(111, 74.5, 9.5, 6.5, ' ', '.')
for y in range(84, 92):
    m.box(98 + (y - 84) // 3, y, 27 - (y - 84) // 3 * 2, 1, '~')
m.box(107, 83, 9, 9, '#')
m.box(108, 82, 7, 1, '#')
m.box(101, 84, 3, 8, '#')
m.box(119, 84, 2, 8, '#')
m.box(110, 65, 3, 4, '#')
m.box(111, 69, 1, 1, '#')
m.thing('foe', 111.5, 81.5, 'cradle')
m.thing('tablet', 115.2, 82.5, 3)
m.thing('watch', 102.4, 83.5, 0)
m.thing('cache', 107.6, 82.5, 60)

# ---- The last hall: open to the black sea between its pillars ----
m.box(40, 77, 50, 19, 'B')
m.box(41, 78, 48, 13, ',')
# Nothing holds on to its ceiling and the upper half of its walls.
m.box(40, 77, 21, 1, 'O')
m.box(68, 77, 22, 1, 'O')
m.box(40, 78, 1, 8, 'O')
m.box(89, 78, 1, 8, 'O')
for middle in (48, 56, 64, 72):
    for y in range(79, 91):
        half = min(y - 78, 3)
        m.box(middle - half, y, 2 * half + 1, 1, ' ')
for x in (44.5, 52.5, 60.5, 68.5, 76.5):
    m.pillar(x, 78, 91)
m.box(40, 91, 50, 5, 'O')
m.box(40, 86, 1, 5, ',')
# The shaft that leads down to it from the great hall, and what keeps its light out:
# glass too, since whoever fights below shoots at the ceiling in every colour.
m.box(60, 58, 9, 20, 'X')
m.box(61, 58, 7, 12, ',')
m.box(61, 70, 7, 8, 'O')
m.thing('gate', 40.5, 90.5, 3)
m.thing('arena', 41, 78, 48, 17)
m.thing('hall', 41, 78, 48, 23)
m.thing('boss', 64.5, 88, 'shape')
# What the hall becomes while it remembers: ledges above a train, stepping stones
# over the flood, two balconies for the one who sings.
m.thing('pool', 41, 88, 'flood', 48, 3)
for x in (45, 56, 67.5, 79):
    m.thing('memory', x, 86.2, 'hall', 5, 1)
for i, x in enumerate((43, 50.5, 58, 65.5, 73, 80.5)):
    m.thing('memory', x, 87.6 - i % 2 * .8, 'hall', 4, 2)
for x in (48, 76):
    m.thing('memory', x, 87, 'hall', 5, 4)
m.thing('foe', 79.6, 88, 'marl-chair')
m.thing('tally', 79.6, 89.2, 23)
m.thing('hearth', 84.7, 90.5)
m.thing('tablet', 75.2, 90.5, 5)

m.thing('tear', 64.5, 4, 'kept', POTASSIUM)                    # with whoever has Wick's shape

# ---- What the dark remembers of the six strata above, here and there on its walls ----
# Nothing of it is of any use. None of it hangs where something is that has to be seen.
m.thing('hang', 29.2, 9.5, 'hang-c')                           # over the first pool
m.thing('wall', 9, 23, 'decor-l')                              # in the cupboard
m.thing('wall', 32.9, 10.8, 'decor-f')                         # where one comes up to the lake
m.thing('wall', 49.9, 28.5, 'decor-a')                         # the name of the station
m.thing('wall', 102, 32.7, 'decor-i')                          # in the hall of the masks, to both sides of the harp
m.thing('wall', 121.2, 32.4, 'decor-k')
m.thing('wall', 108.2, 43, 'decor-h')                          # above the pit in the foundry
m.thing('wall', 122.2, 54.6, 'decor-g')                        # before those who really watch
m.thing('hang', 47.4, 52.5, 'hang-d')                          # behind the gate
m.thing('wall', 4.45, 73, 'decor-a')                           # where one comes down to those who have never been warm
m.thing('wall', 95.2, 70.4, 'decor-b')                         # on the way to the nest

# ---- What is always to be heard: air in the three shafts, and breath where the Damp once slept (sound.h) ----
for x, y, loop, r in ((8, 4, 5, 9), (3.8, 65, 5, 9), (37.6, 77, 5, 11), (111.5, 74, 7, 10)):
    m.thing('hum', x, y, loop, r)

# ---- Where the draught leads, one after the other (draught.h) ----
# A colour, and what it opens: orange the railway, green the garden, red the lamp and
# the shaft that burns; white is only to be had with green, red, yellow and pale blue.
# Each has the signal of its colour, so that the map can show where it is to whoever has
# asked a door that waits for it.
for x, y, *signal in ((24, 22.2, ORANGE), (6, 31.2, GREEN), (40.6, 45.4, RED), (48.5, 41.5),   # and the first lamp
                      (90.3, 3.7, YELLOW), (121.4, 9, PALE), (96.5, 35.5),                     # the second
                      (120, 43.4, WHITE), (108.6, 55.4, BLUE), (78.6, 58.5),                   # the third
                      (66, 56.4, VIOLET)):                                                     # who has it waits for him in the hall
    m.thing('goal', x, y, *signal)
m.thing('goal', 54.8, 55.5, THROUGH)                           # the gate, which only opens to him who stands before it
m.thing('goal', 5.9, 66.3, KEPT)                               # the long walk
m.thing('goal', 20.5, 75.5, FIRE)                              # the bowl
m.thing('goal', 33.6, 76.5, WARM)                              # the shy one
m.thing('goal', 40.5, 90.5)                                    # the last hall
m.thing('goal', 84.7, 90.5)                                    # and the hearth
# What Marl says about each of them: somebody who has gone down here before him, and has not much breath left. First comes
# where it is, for whoever asks is mostly somewhere else.
m.advice(
    'My clock hangs in the room below the first lake. Keep a glass alight there until its hand is round. Burn what drinks it.',
    'Left of the great hall runs a train. Its rails are only there in its own light: run with it. Signals want green fire.',
    'Below the railway is a grey garden. Its three flowers want fire all at once. A brazier burns on without you.',
    'At the right end of the garden red has opened a door. The first lamp is behind it. I used to polish that one.',
    'High on the right of the great hall is a black shaft. Light the oil in it, jump in, hold leap. The lid wants yellow.',
    'At the top of the black shaft, on the right, is a lake. Fire makes ice of it, and the ice is warm. Spit low, walk on it.',
    'Behind the lake a shaft goes down to the hall of masks. White fire hurts them. The lamp is at the far end.',
    'Low on the right of the great hall the door with five gems is open. White fire drives up the presses behind it.',
    'Below the presses, at the far right, three eyes keep deep blue. Posts hide you. White dazzles one: then burn it out.',
    'Left of the three eyes a mouth lies before the last lamp. Its lips are hard. When it draws breath, spit down its throat.',
    'In the great hall is somebody with your shape, and the last colour. Run after it, all the way up. It wants to be caught.',
    'At the foot of the great hall, on the left, is the gate. All eight are back. It sinks for whoever stands before it.',
    'Below the gate was my round. Its seven glasses have to burn at once. An arm that takes one gives it back if you burn it.',
    'Behind the door at the end of my round small cold ones sit round a bowl. They do no harm. Make them a fire in it.',
    'Right of the bowl one of them sits alone. It is shy. Stand still until it chirps, then go to the fire. It will follow.',
    'In the lowest hall it waits, and wears your shape. It has your fires, too. It has never learnt what they are for.',
    'Look, light: my chair is on the right, and behind it the last hearth. It is cold. Stand in it until it burns.')

# ---- What Wick is told when he looks at something ----
# What the dark remembers. It has seen all this from below, and never been told what it is for.
m.say('hang-c', 'A cage for a lamp. It got the bars right, and forgot the lamp.')
m.say('decor-l', 'Two caps, side by side. It has kept them for whoever comes back for them.')
m.say('decor-f', 'Hooks for brass tags. It has hung up some of its own, to be counted in. There is nothing on them.')
m.say('decor-a', 'The name of the station. It knew that there has to be a word, and took the one it has heard most.',
      'The same word again. Below here, something small holds its breath.')
m.say('decor-i', 'A window, out of true. It remembers that light came through one, and singing with it.')
m.say('decor-k', 'A viol that has run like wax. Nobody has ever let it hold one.')
m.say('decor-h', 'Pipes that lead nowhere. It has listened at them for years. That is how it knows the voice.')
m.say('decor-g', 'This eye is only painted. The next ones are not.')
m.say('hang-d', 'A drop of glass, to catch a light in. It has been hanging here for a long time.')
m.say('decor-b', 'A dial with moons for hours. It has only ever known the night.')
# What the dark waits for before it lets go of a flame, and what is left where one has been.
m.say('tear-0', 'Orange, held fast by the dark. Nobody has kept watch with it for a long time.')
m.say('tear-1', 'Green, held fast by the dark. It came down here by train.')
m.say('tear-2', 'Red, held fast by the dark. It misses a garden in flower.')
m.say('tear-7', 'Deep blue, held fast by the dark. It does not like to be stared at.')
m.say('tear', 'An empty glass. The flame that was in it shines in the great window now.')
# And the parts of the riddles.
m.thing('spot', 22, 22.2, 'dial')
m.say('dial', 'A clock for one watch. In the dark it loses count.')
m.say('watch', 'A glass that keeps a fire for whoever has gone on. It warms, and not only you.')
m.say('watch-0', 'A watch light. It burned for whoever was still down here. It warms, and not only you.')
for x, y in ((54.5, 9.5), (74.5, 9.5), (73.2, 14.4)):
    m.thing('spot', x, y, 'rose')
m.say('rose', 'A window for eight colours. The dark has kept them apart.')
m.say('semaphore', 'A signal, and it says stop. The train does as it is told.')
m.say('flower', 'A glass flower. The real ones grew upstairs, in the light.')
m.say('press', 'A press with nobody at the lever. It comes down in the dark, and there is one light that it cannot bear.')
m.say('beads', 'Seven beads on one thread. Each of them has a glass, somewhere in this gallery.')
for x in (13.8, 17.6, 21.4, 24.6):                              # it is a long one
    m.thing('spot', x, 68.4, 'table')
m.say('table', "The Stokers' table. Eight cups, and seven chairs. The eighth has been carried further down.")
m.say('shy', 'One that does not dare to come closer. It is cold, and it is afraid of whatever moves.')

# ---- Since a saved game knows things by their numbers, what has come later stands here at the end ----
# Out of the hall there are ways to all colours but the first and the last: some of their light falls in through them.
for x, y, hue, door in ((53.4, 29.6, COPPER, INTO_WEST), (53.4, 29.6, STRONTIUM, INTO_WEST), (75.4, 21.6, SODIUM, INTO_EAST),
                        (75.4, 21.6, CRYOLITE, INTO_EAST), (75.4, 45.6, MAGNESIUM, 0), (75.4, 45.6, SULPHUR, 0)):
    m.thing('gleam', x, y, hue, door)

# The game lets a watch light down to the next floor, wherever that is: beside a ledge it ends in the pool below.
for kind, x, y, args in m.things:
    if kind == 'watch' and (m.is_open(x, y + 1) or m.at(x, y + 1) == '~'):
        print(f'{m.name}: the watch light at {x}, {y} stands on nothing')

m.save(7)
