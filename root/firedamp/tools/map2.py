#!/usr/bin/env python3
"""Rootwell: python3 tools/map2.py writes data/2.map.

The way: down the old well into the crown, where the roots of one tree spread
under the roof, and into its hollow trunk, which everything else hangs from.
West of the trunk the nursery: the orange court, the snap walk, the fig house,
the court of strontium and, through its crust, the glasshouse and lamp 0. East
the looms, opened by red fire that runs along a fuse: the silk hall, the
aqueduct, the bomb and, down the rolling way, lamp 1. Below, the deep: the
stair where the moths ate the light, the warrens and the burrow, the earth
under the roots and lamp 2. At the trunk's foot the gate, the hall of lanterns
of the Mother of Moths, and beyond it the hearth.

Things of this stratum's own (stratum2.c):
  root x y kind ex ey     a strand drawn into open space from (x, y) to the cell
                          (ex, ey); kind is root, thin, fuse, vine or moss
  grow x y kind ex ey     the same, and it grows back after it has burnt
  tree x y h              an orange tree h characters high on the ground below
  breath x y r            sparks that the air carries up out of a crack; with
                          r, also a bed of embers of radius r set into the
                          floor below, laid again as it burns
  glow x y hue n          a fungus lamp that reaches n blocks; moths drink it
  hole x y r              a slot 2r + 1 cells high through a wall, for a fuse
  seal x y w h            a plug of earth w x h cells, packed with stones, its
                          top in the middle at (x, y): one bomb anywhere near
                          brings all of it down, for good
  crust x y w h           a box of that size, in the same way, around crust:
                          once less than half of it is left, it is gone for good
  pane x y w h            a pane of glass of that size: a dash or a spit breaks it
  sandfall x y w h        sand runs into it when the burrow is taken
  foe x y hall-lamp n     one of the Mother's lanterns, on a chain of n x 4 cells
"""
import mapkit
from mapkit import Map

mapkit.STATIC = mapkit.STATIC + ('root', 'grow', 'tree', 'breath', 'glow', 'hole', 'seal', 'pane', 'crust')
m = Map('Rootwell', 128, 96, seed=2)


def strand(kind, *points, grow=False):
    """A strand along points in characters, one thing for each piece. The end of
    a piece is given in cells: the map knows no negative numbers. A fuse begins
    in the mouth of its bowl, which feels for fire only a few cells to each side
    of its middle."""
    for a, b in zip(points, points[1:]):
        m.thing('grow' if grow else 'root', a[0], a[1], kind, round(b[0] * 16), round(b[1] * 16))


# ---- Ground: earth where the roots went down, and hard faults ----
m.seam([(0, 45), (14, 47), (32, 44)], 6, 'd')
m.seam([(0, 57), (16, 58), (30, 56)], 5, 'd')
m.seam([(8, 66), (30, 67), (46, 66)], 4, 'd')
m.seam([(80, 3), (100, 2), (127, 4)], 1.6, 'd')
m.seam([(96, 60), (112, 62), (127, 58)], 2, 'd')
# Nothing breaks these: the bottom of the world, the gate's way, the hall and
# the hearth, so that no bomb finds another way in.
m.box(0, 93, 128, 3, 'H')
m.box(14, 70, 90, 26, 'H')
m.box(72, 60, 28, 10, 'H')

# ---- The well, and the crown of roots under the roof ----
m.cave(64, 11, 27, 7.5, '.')
m.cave(64, 10, 20, 5, ' ', only='.')
m.box(59, 0, 11, 6, 'B')
m.box(61, 0, 7, 6, ',')
m.thing('start', 64.5, 1.5)
# The cistern of lamp oil on the west side, which the roots drink from.
m.draw(38, 11, """
B,,,,,,,,B
BooooooooB
B~~~~~~~~B
BBBBBBBBBB
##########
""")
m.thing('tablet', 49, 15.5, 1)
# The first moth, alone with a lantern.
m.thing('lantern', 76.5, 6, 4)
m.thing('foe', 79, 9, 'moth')
m.free(74, 15)
# A cache behind a door that a bowl opens, and the bowl behind glass: a fuse
# goes in to it through a gap. Outside it hangs from above, clear of the way up
# to the door, which it would bar for a long while as it burns. Like the other
# fuses it grows back until its bowl is lit, and so E below it and a spit at the
# glass are answered (stratum2.c).
m.draw(84, 8, """
BBBBBBBB
G,,,,,,B
G,,,,,,B
,,,,,,,B
,,,,,,,B
BBBBBBBB
""")
m.thing('bowl', 87.5, 12.5, 1, 0)
m.thing('door', 84.5, 12.5, 1, 1)
m.thing('cache', 90, 12.5, 20)
m.thing('hole', 84.5, 9.4, 3)
strand('fuse', (87.5, 12.3), (86.6, 10.2), (85.4, 9.4), (83.6, 9.4), (82.4, 8.7), (81, 9), (80.3, 10.6), (80.1, 12), grow=True)
# Fungus all along the roof.
for x, y, hue, n in ((44, 8, 6, 12), (54, 5.2, 2, 10), (82, 6, 6, 10), (71, 16.6, 2, 8)):
    m.thing('glow', x, y, hue, n)

# ---- The trunk: hollow, and open to the far view where it has rotted ----
m.tunnel([(64.5, 16, 7.2), (64, 24, 7.8), (65, 31, 7.4), (64.5, 39, 7.7)], 7)
m.tunnel([(64.5, 44, 7.6), (64, 52, 7.9), (65, 60, 7.4), (64.5, 66, 7.6)], 7)
m.box(57, 18, 15, 23, '.')
m.box(57, 43, 15, 25, '.')
m.cave(64.5, 31, 4.2, 6, ' ', only='.')
m.cave(64.5, 53, 4.2, 6.5, ' ', only='.')
# T1: west to the nursery.
m.box(57, 26, 5, 1, '=')
m.box(68, 26, 4, 1, '=')
m.thing('foe', 70, 33, 'grub')
m.free(66, 25)
# T2: the mother tree, the plug of rock in the floor, and two doors.
m.box(56, 41, 17, 2, 'H')
m.box(68, 41, 3, 2, '#')
m.thing('breath', 69.5, 41)
m.thing('stamp', 62.5, 40.5, 'feature-a')
m.thing('tube', 59.5, 40.5, 'root-tube-1')
m.free(70, 40)
for x, y, hue, n in ((58, 30, 6, 9), (71, 21, 2, 8), (57.5, 48, 2, 9), (71.5, 57, 6, 9)):
    m.thing('glow', x, y, hue, n)
# The looms door: red fire has to run up the fuse to the bowl behind glass. The
# fuse grows back until its bowl is lit. It hangs high enough to walk under, so
# that while it burns it does not bar the way to the door it opens; Wick spits
# up at it.
m.box(72, 37, 4, 4, '.')
m.draw(72, 32, """
GGG
G,,
G,,
""")
m.thing('bowl', 74, 34.5, 3, 2)
m.thing('door', 73.5, 40.5, 3, 1)
m.thing('hole', 72.5, 34.4, 3)
strand('fuse', (74, 34.3), (72.5, 34.4), (71.4, 35.2), (70.5, 37.6), grow=True)
# Below T2: landings down to the foot.
m.box(57, 50, 4, 1, '=')
m.box(68, 56, 4, 1, '=')
m.box(57, 61, 4, 1, '=')
m.box(56, 68, 17, 2, 'H')
m.thing('foe', 61, 47, 'moth')
m.thing('foe', 69, 62, 'grub')

# ---- West: the nursery ----
# N1, the orange court, under a glass roof that the crown stands on.
m.draw(38, 17, """
BBBBBBGGGGGGGGGGBBBB
B,,,,,,,,,,,,,,,,,,,
B,,,,,,,,,,,,,,,,,,,
B,,,,,,,,,,,,,,,,,,,
B,,,,,,,,,,,,,,,,,,,
,,,,,,,,,,,,,,,,,,,,
,,,,,,,,,,,,,,,,,,,,
,,,,,,,,,,,,,,,,,,,,
,,,,,,,,,,,,,,,,,,,,
BBBBBBBBBBBBBBBBBBBB
""")
m.box(44, 15, 10, 2, '.')
m.thing('foe', 47.5, 25, 'puff')
m.thing('foe', 55, 25, 'puff')
m.thing('foe', 47, 20, 'moth')
m.free(50, 25)
m.thing('glow', 39.5, 19, 2, 10)
m.thing('glow', 56, 21, 6, 8)
# Old web over most of the mouth of the trunk: a floor that leads west, to the
# gap beside the orange court's door (spits only burn small holes in web). Under
# the well, where Wick comes down, a ledge of brick, and Marl's first pipe on
# it: whoever arrives stands beside it and hears it, whichever way he goes on.
m.box(60, 18, 13, 1, 'x')
m.box(61, 18, 7, 1, 'B')
m.thing('tube', 62.2, 17.5, 'root-arrive')
# N2, the snap walk: the red ones bite.
m.draw(26, 21, """
BBBBBBBBBBBBB
,,,,,,,,,,,,,
,,,,,,,,,,,,,
,,,,,,,,,,,,,
,,,,,,,,,,,,,
BBBBBBBBBBBBB
""")
m.thing('foe', 31.5, 22.2, 'snap')
m.thing('lantern', 29, 22, 1)
m.thing('foe', 27.5, 24, 'moth')
m.thing('tablet', 36, 25.5, 3)
m.free(35, 25)
# N3, the fig house: shelves of glass under a skylight, and the fig.
m.box(12, 5, 8, 3, ' ')
m.draw(4, 8, """
BBBBBBBBGGGGGGGGBBBBBBB
B,,,,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,,,,B
B======,,,,,,,,,,,,====B
B,,,,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,,,,,
B,,,,,,,,,,,,,,,,,,,,,,
B,,,,,,,,,,,,,,,,,,,,,,
B,,,,,,,,,,,,,,,,,,,,,,
BBBBBBBBB,,,BBBBBBBBBBB
""")
m.box(1, 22, 3, 4, ',')
m.box(0, 21, 1, 6, 'B')
m.box(4, 23, 1, 3, ',')
m.thing('heart', 2.5, 25.5)
m.thing('foe', 9.5, 25.6, 'fig')
m.thing('lantern', 9.5, 17.2, 3)
m.thing('stamp', 17, 25.5, 'feature-c')
m.thing('tablet', 24, 25.5, 0)
m.thing('foe', 15, 12, 'moth')
m.thing('glow', 6, 10, 2, 10)
m.thing('glow', 24, 18.5, 6, 8)
m.thing('cache', 24.5, 16.5, 25)
# N4, the court of strontium. Its way on is a crust that only red fire burns.
m.draw(4, 27, """
BBBBBBBBB,,,BBBBBBBBBBBBBBBB
B,,,,,,,,,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,,,,,,,,33
B,,,,,,,,,,,,,,,,,,,,,,,,,33
B,,,,,,,,,,,,,,,,,,,,,,,,,33
B,,,,,,,,,,,,,,,,,,,,,,,,,33
BBBBBBBBBBBBBBBBBBBBBBBBBBBB
""")
m.thing('altar', 10.5, 37.5, 2)
m.thing('tube', 7, 37.5, 'root-salt')
m.thing('hint', 12.5, 37, 5)         # KEYS_SALT, of teach.h
m.free(14.5, 37)
m.free(27, 37)
m.thing('foe', 20.5, 28.2, 'cocoon', 2)
m.thing('glow', 28, 29, 2, 10)
for x in (8, 16, 24):
    m.pillar(x, 28, 38)
# N5, the glasshouse: snapping plants all along, and moths to feed them.
m.box(34, 27, 16, 3, ' ')
m.draw(32, 30, """
BBGGGGGGGGGGGGGGGGBB
B,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,B
,,,,,,,,,,,,,,,,,,,B
,,,,,,,,,,,,,,,,,,,B
,,,,,,,,,,,,,,,,,,,,
,,,,,,,,,,,,,,,,,,,,
,,,,,,,,,,,,,,,,,,,,
,,,,,,,,,,,,,,,,,,,,
,,,,,,,,,,,,,,,,,,,,
BBBBBBBBBBBBBBBBBBBB
""")
for x, y in ((37.5, 40.6), (44.5, 40.6), (41.5, 31.2), (47.5, 31.2)):
    m.thing('foe', x, y, 'snap')
m.thing('foe', 43, 36, 'moth')
m.thing('foe', 47, 35, 'moth')
m.thing('foe', 34.5, 31.2, 'cocoon', 2)
m.thing('cache', 41.5, 40.5, 30)
# The way to lamp 0: red fire along a fuse that runs under the roof from the
# bowl behind glass and hangs down short of the pool, so that while it burns it
# does not bar the way over the pool to the door it opens.
m.box(49, 31, 2, 1, 'B')
m.box(49, 32, 1, 3, 'G')
m.box(49, 35, 2, 1, 'B')
m.box(46, 41, 4, 1, '~')
m.box(45, 42, 6, 1, 'B')
m.thing('bowl', 50.5, 34.5, 4, 2)
m.thing('hole', 49.5, 34.5, 3)
strand('fuse', (50.5, 34.3), (49.3, 34.5), (47.8, 35), (46, 35.4), (45.3, 36.8), (45.1, 38.6), grow=True)
m.thing('door', 51.5, 41.5, 4, 1)
# N6, lamp 0, and the way back into the trunk, which its lever opens. The lamp
# stands in the middle of the room, more than 44 cells (where it catches from
# Wick) from anywhere outside either door: it catches only once he is in there
# with it, and not through a shut door. Its lever is two characters from it, at
# the east door; "E" is for whichever is nearer, and says so above it.
m.draw(52, 34, """
BBBBBB
,,,,,B
,,,,,B
,,,,,B
,,,,,,
,,,,,,
,,,,,,
,,,,,H
BBBBBH
""")
m.thing('lamp', 54.4, 41.5, 0)
m.thing('lever', 56.6, 41.5, 5)
m.thing('door', 57.5, 40.5, 5, 1)

# ---- East: the looms ----
# L1, the silk hall: looms, silk, and a fight.
m.draw(76, 25, """
BBBBBBBBBBBBBBBBBBBBBBBBBB
B;;;;;;;;;;;;;;;;;;;;;;;;B
B;;;;;;;;;;;;;;;;;;;;;;;;;
B;;;;;;;;;;;;;;;;;;;;;;;;;
B;;;;;;;;;;;;;;;;;;;;;;;;;
B;;;;;;;;;;;;;;;;;;;;;;;;;
B;;;|;;;;;;;|;;;;;;;|;;;;B
B;;;|;;;;;;;|;;;;;;;|;;;;B
B;;=====;;;=====;;;=====;B
B;;;;;;;;;;;;;;;;;;;;;;;;B
B;;;;;;;;;;;;;;;;;;;;;;;;B
B;;;;;;;;;;;;;;;;;;;;;;;;B
;;;;;;;;;;;;;;;;;;;;;;;;;;
;;;;;;;;;;;;;;;;;;;;;;;;;;
;;;;;;;;;;;;;;;;;;;;;;;;;;
;;;;;;;;;;;;;;;;;;;;;;;;;;
BBBBBBBBBBBBBBBBBBBBBBBBBB
""")
for x0, x1 in ((77, 81), (86, 91), (96, 100)):
    m.box(x0, 26, x1 - x0, 1, 'x')
# On each gallery a loom with its silk still strung: wood and web, and both burn.
for x in (80, 88, 96):
    m.box(x, 30, 3, 1, '=')
    m.box(x, 31, 1, 2, '|')
    m.box(x + 2, 31, 1, 2, '|')
    m.box(x + 1, 31, 1, 2, 'x')
m.thing('tablet', 79.5, 40.5, 2)
# The brawl's room reaches a row into the floor: it begins once Wick is 20 cells
# inside it, and he comes in along the floor.
m.thing('brawl', 77, 26, 24, 16)
m.thing('bars', 77.5, 40.5, 0)
m.thing('bars', 101.5, 30.5, 0)
m.thing('bars', 102.5, 39.5, 0)      # the crust behind it burns, and the fight's own fire may do that
# No weevil here: the first one is alone on the rolling way, where its charge
# is sure to end at a wall.
for x, y, what, n in ((84, 39, 'grub', 1), (95, 39, 'grub', 1), (85, 30, 'moth', 2), (92, 29, 'moth', 2),
                      (89, 39, 'grub', 2), (80, 35, 'grub', 3), (97, 35, 'grub', 3), (88, 28, 'moth', 3),
                      (95, 28, 'moth', 3), (90, 39, 'grub', 4), (82, 30, 'moth', 4), (96, 30, 'moth', 4)):
    m.thing('wave', x, y, what, n)
m.thing('foe', 84.5, 26.4, 'cocoon', 2)
m.thing('foe', 93.5, 26.4, 'cocoon', 2)
m.thing('cache', 91.5, 32.5, 30)
m.thing('glow', 78, 28, 2, 9)
m.thing('glow', 99, 34, 6, 9)
# Jorun's dye room: green fire and red fire together open it. Its two bowls
# stand apart on the hall's floor, each with its sign beside it, which the door
# shows too: each lights its own half of the door. Nothing else stands there.
m.draw(101, 34, """
BBBBBBB
,,,,,,B
,,,,,,B
,,,,,,B
,,,,,,B
,,,,,,B
BBBBBBB
""")
m.thing('door', 101.5, 39.5, 10, 2)
m.thing('bowl', 92.5, 40.5, 10, 1)
m.thing('bowl', 96.5, 40.5, 11, 2)
m.thing('tally', 105, 39.5, 6)
# L2, the aqueduct across the chasm: water above, water below, roots between.
m.cave(111, 16, 13, 9.5, ' ')
m.tunnel([(101, 29), (103, 25.5), (105.5, 23.4)], 2.2, '.')
# Under the aqueduct's west end the rock reaches up to it: the tunnel comes up
# beside the bridge, not under it, whose underside held whoever leapt there.
m.box(104, 22, 2, 4, '#')
m.box(104, 21, 14, 1, 'B')
m.box(105, 20, 12, 1, '~')
m.put(104, 20, 'B')
m.put(117, 20, 'B')
# The chasm below it, where the water it lost has gathered; its pillars stand
# in it. The way over is by the roots, up to the roof and down again, to a
# shelf that leads into the chimney.
m.box(106, 24, 11, 5, ' ')
m.box(106, 26, 11, 3, '~')
for x in (107, 111, 115):
    m.box(x, 22, 1, 7, 'B')
m.box(117, 22, 5, 3, '#')
m.box(122, 19, 2, 3, '.')
m.thing('wall', 111, 17.5, 'feature-b')
m.thing('cache', 117, 8.5, 25)
m.thing('foe', 108, 14, 'moth')
m.thing('foe', 117, 12, 'moth')
m.thing('glow', 106, 9, 6, 12)
m.thing('glow', 124, 16, 2, 9)
strand('root', (99, 7), (104, 11), (106, 19.6))
# The vine up to the cache ends high above the east end of the aqueduct: down
# to its stones, it held whoever came across, at the foot of the chimney.
strand('vine', (118, 7), (119, 11.6), (118.6, 15.6))
# L3, the bomb, and under its floor the way on, which only a bomb opens; a bed
# of embers beside it for the flame that costs. The roof no longer comes down
# into the chimney when the bomb is taken: that shut in whoever came back there
# with little flame.
m.tunnel([(122.5, 11), (125, 16), (125.5, 24), (122.5, 31)], 1.6, '.')
m.draw(106, 31, """
BBBBBBBBBBBBBBB,,,,B
B,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,B
B#######BBBBBBBBBBBB
""")
m.box(106, 34, 1, 7, 'X')
m.thing('shrine', 116.5, 38.5, 1)
# The plug in the floor is the only way out: whoever has just found the Bomb
# finds out here what it is for.
m.free(113, 38)
m.free(110.5, 38)
m.thing('breath', 121.5, 38, 7)
m.thing('glow', 108, 33, 2, 8)
# L4, the rolling way: a long slope down to the west, with two banks of packed
# stones across it, a character thick: a bomb that bursts anywhere near one
# brings all of it down. Each has a bed of embers on the near
# side. The way into it is through the shrine's floor, which is earth over the
# shaft. (A plug fills only what is open in its box, so the boxes reach well into
# the rock.)
m.tunnel([(110.5, 39.6), (110.5, 45)], 1.6, '.')
m.thing('seal', 110.5, 39, 64, 7)
m.tunnel([(124, 45, 2.6), (110, 47, 3), (96, 51, 3), (84, 55, 3), (78, 57, 2.8)], 3)
m.thing('seal', 103.5, 44, 16, 150)
m.thing('seal', 89.5, 48, 16, 150)
m.thing('breath', 111.2, 48, 7)
m.thing('breath', 93.5, 52, 7)
# Sparks from the foot of each bank, which keep the dressing off it too.
m.thing('breath', 103.5, 51.4)
m.thing('breath', 89.5, 55.6)
# The first weevil, alone below where Wick comes down, on a landing of brick:
# it charges up at him there and meets the landing's face as a wall, which
# throws it on its back before his eyes. (A weevil
# that charges down a step of the slope falls off it instead, and one that
# charges up a step of rock climbs it: the cave's steps are not steep enough.)
m.box(109, 49, 4, 1, 'B')
m.thing('foe', 107, 49, 'weevil')
m.free(111, 47)
m.thing('foe', 97, 50.5, 'weevil')
m.thing('foe', 84, 55, 'weevil')
m.cave(99, 55.5, 3, 1.6, '.')
m.thing('cache', 99, 56.5, 40)
# Odd's tag, under a crack in the floor that breathes sparks: earth over a
# shaft.
m.cave(121.5, 52.2, 2.6, 1.3, '.')
m.tunnel([(121.5, 47.5), (121.5, 51.5)], 0.8, '.')
m.thing('seal', 121.5, 48.5, 32, 7)
m.thing('tally', 121.5, 52.8, 5)
m.thing('breath', 121.5, 48.3)
# Lamp 1, and its door into the lower trunk. The lever is five characters
# from the lamp (see lamp 0).
m.box(73, 55, 6, 5, '.')
m.box(72, 56, 1, 4, '.')
m.thing('lamp', 78.4, 59.5, 1)
m.thing('lever', 73.5, 59.5, 6)
m.thing('door', 72.5, 59.5, 6, 1)

# ---- Below: the deep ----
m.box(52, 51, 5, 4, '.')
# D1, the stair where the moths ate the light.
for k in range(9):
    x0 = 52 - k * 3
    y0 = 52 + k * 1.3
    m.box(int(x0) - 3, int(y0) - 3, 4, 5, ',')
    m.box(int(x0) - 3, int(y0) + 2, 4, 1, 'B')
m.thing('tablet', 51, 52.5, 4)
m.thing('tube', 44.5, 54.5, 'root-tube-2')
for x, y in ((47.5, 53.5), (38.5, 57.5), (29.5, 59.5)):
    m.thing('bowl', x, y, 0, 0)
for x, y in ((42, 55), (34, 58), (30, 60)):
    m.thing('foe', x, y, 'moth')
m.thing('foe', 41.5, 52.2, 'cocoon', 2)
m.thing('foe', 36.5, 55.2, 'cocoon', 2)
m.thing('cache', 25.5, 60.5, 40)
# D2, the warrens: tunnels in the earth, and a fight in the grubs' hall. The
# way up to it leaves the stair half way down; fungus lights it from inside, so
# that it shows as a way and not as a seam in the earth.
m.tunnel([(36, 58), (31, 53), (25, 50.5)], 2.5, '.')
m.thing('glow', 32, 54.6, 6, 8)
m.thing('glow', 26.5, 50.6, 2, 8)
m.cave(16, 50, 8.5, 4.6, '.')
m.thing('brawl', 8, 46, 17, 10)
m.thing('bars', 24.5, 52.5, 0)
m.thing('bars', 9.5, 53.5, 0)
# Last a weevil again, with grubs that fall from the roof onto the floor it
# charges along.
for x, y, what, n in ((12, 53, 'grub', 1), (20, 53, 'grub', 1), (14, 47, 'moth', 2), (18, 47, 'moth', 2),
                      (11, 53, 'puff', 2), (18, 52.5, 'weevil', 3), (12, 49, 'grub', 3), (20, 49, 'grub', 3)):
    m.thing('wave', x, y, what, n)
# The way up to Bram's tag leaves the hall's roof: Wick runs up the west wall,
# along the roof and round the lip into it. Nothing may hang from the lip: what
# meets it from below turns him back.
m.tunnel([(16, 46), (13, 43), (8, 43)], 1.9, '.')
m.thing('foe', 10, 43.5, 'puff')
# Bram's tag, behind the end of a tunnel where he left his pick. The step of
# earth in the tunnel's end keeps rock out of the wall between: where ground
# wanders into a character that has open ones below it, the land makes it rock,
# and rock stops a burrowing dash.
m.cave(2.8, 42.6, 1.9, 1.2, '.')
m.box(6, 43, 1, 1, 'd')
m.thing('tally', 3, 43.5, 4)
m.thing('stamp', 7.6, 44, 'decor-c')
m.free(13, 44)
m.tunnel([(8, 52), (5, 57), (7, 61)], 1.9, '.')
m.thing('foe', 6, 57, 'grub')
# D3, the burrow. Sand runs in behind it.
m.cave(8, 64, 4.5, 2.6, '.')
m.thing('gift', 8, 66.5, 2)
m.free(8, 64)
m.thing('sandfall', 6, 59, 3, 4)
# D4, under the roots: sand and earth, and what is buried in them. Sand from
# the burrow to the heart's case, which runs in behind the dash; earth beyond,
# which keeps the shape of the way the dash makes to lamp 2. (A wall of rock
# across the earth, to go round, merged with the rock above it into a slope
# that left no way a dash could follow.)
m.box(13, 62, 21, 6, 's')
m.box(34, 62, 13, 6, 'd')
m.box(13, 61, 34, 1, 'd')
m.box(13, 68, 34, 1, 'd')
m.cave(21, 64.5, 2.4, 1.5, '.')
m.thing('cache', 21, 65.5, 50)
# The second heart, in a case of brick under the stair's floor, with a lid of
# glass that a light inside shows from the stair. The burrow (or the bomb) goes
# down to it; a bomb or a few spits break the glass.
m.box(29, 63, 5, 3, 'B')
m.box(30, 63, 3, 2, ',')
m.thing('pane', 31.5, 63, 48, 4)
# The box of the crust east of the crystal (N4): once burnt it stays so, after
# a journey from a lamp too. Saves remember what was done by the numbers of
# things, and those that do nothing come after the others: here, next to the
# pane, it moves none that is remembered, and the dressing does not move it.
m.thing('crust', 31, 34, 32, 64)
m.thing('heart', 31.5, 64.5)
m.thing('glow', 31.5, 63.6, 6, 7)
m.cave(39, 64.5, 2.6, 1.5, '.')
m.thing('foe', 39, 65, 'grub')
m.box(47, 57, 10, 5, '#')
# Lamp 2, and its door into the foot of the trunk; lamp and lever are far
# enough apart for "E", as at lamp 0. (The room's top rows are opened after the
# dressing.)
m.box(47, 63, 9, 5, '.')
m.thing('lamp', 48.2, 67.5, 2)
m.thing('lever', 53.6, 67.5, 7)
m.thing('door', 56.5, 67.5, 7, 1)
m.box(56, 64, 1, 4, '.')

# ---- The gate, and the hall of lanterns ----
m.box(72, 63, 21, 5, '.')
m.box(88, 63, 5, 26, '.')
m.box(83, 84, 10, 5, '.')
m.thing('gate', 73.5, 67.5, 0)
m.free(90, 85)
# A live fire in a hollow of the wall beside the door of her hall, for whoever
# comes down the shaft with less flame than he could have (thing.h, niche).
m.box(93, 86, 1, 2, '.')
m.box(93, 85, 1, 1, 'B')
m.box(93, 88, 1, 1, 'B')
m.thing('niche', 93.5, 87.1)
m.thing('gate', 85.5, 88.5, 3)
m.box(44, 72, 39, 17, '.')
# The hall was built: masonry behind its lower half, and pillars between the
# lanterns.
m.box(44, 77, 39, 12, ',')
for x in (45.5, 52.5, 74.5, 81.5):
    m.pillar(x, 72, 89)
# The arena reaches two rows into the floor, so that the picture shows the
# ground Wick fights on.
m.thing('arena', 44, 72, 39, 19)
m.thing('boss', 63.5, 76, 'mother')
# Her lanterns, wrapped in silk, on chains of different lengths, all low enough
# to be seen above Wick on the floor, under the bar of her life (the roof above
# the middle one is higher).
for x, n in ((49, 26), (56, 30), (63.5, 32), (71, 30), (78, 26)):
    m.thing('foe', x, 72.2, 'hall-lamp', n)
# Brass galleries: fire does not take them away. They are between the lanterns,
# never under one: from the floor below each lantern a spit goes straight to it
# and to her while she drinks there (under them, newcomers spat at the brass).
m.box(44, 80, 3, 1, '-')
m.box(80, 80, 3, 1, '-')
m.box(58, 84, 3, 1, '-')
m.box(66, 84, 3, 1, '-')
for x0, x1 in ((46, 54), (58, 69), (73, 81)):
    m.box(x0, 72, x1 - x0, 1, 'x')
m.box(37, 84, 7, 5, '.')
m.thing('gate', 43.5, 88.5, 1)

# ---- The hearth, and the way down ----
# The wall over the gate reaches down to its top: nobody climbs over it.
m.draw(15, 78, """
BBBBBBBBBBBBBBBBBBBBBBB
B,,,,BBB,,,,,,,,,,,,,,B
B,,,,BBB,,,,,,,,,,,,,,B
B,,,,BBB,,,,,,,,,,,,,,B
B,,,,BBB,,,,,,,,,,,,,,B
B,,,,BBB,,,,,,,,,,,,,,B
B,,,,,,,,,,,,,,,,,,,,,,
B,,,,,,,,,,,,,,,,,,,,,,
B,,,,,,,,,,,,,,,,,,,,,,
B,,,,,,,,,,,,,,,,,,,,,,
B,,W,,g,,,,,H,,,,,T,,,,
BBBBBBBBBBBBBBBBBBBBBBB
""", H=('hearth',), T=('tablet', 5), g=('gate', 2), W=('way', 3))

# ---- Strands, roots and trees: last, so that nothing stands on them by mistake ----
# The well: the roots took the stairs.
strand('root', (61.4, 0), (61.9, 3), (61.3, 6))
strand('root', (66.6, 0), (66.1, 4), (66.8, 6.5))
# The crown: thick roots from the well, across the roof, into the oil and down
# into the trunk.
strand('root', (60, 5.6), (54, 7.4), (47, 8.6), (43.6, 12.2))
strand('root', (68.6, 5.6), (74, 7.6), (80, 7.2), (86, 6.2))
strand('thin', (61, 6), (58.6, 11), (58, 15.6))
strand('thin', (67.6, 6), (70, 11), (71.2, 17.4))
strand('thin', (50, 8.2), (47.4, 10), (46.5, 12.2))
strand('vine', (73, 7.4), (73.4, 12))
strand('moss', (39, 15.6), (37.6, 13))
# The trunk: roots down its walls, clear of the way into the orange court (a
# root that has caught stays solid for some seconds while it burns).
strand('root', (71.6, 19), (71.2, 25.6))
strand('thin', (57.4, 27), (57.8, 34), (57.4, 40.2))
strand('vine', (71.6, 27), (71.4, 33))
strand('root', (57.4, 44), (57.8, 49.6))
strand('thin', (71.6, 44), (71.2, 55.6))
strand('thin', (57.4, 51), (57.8, 60.6))
# The orange court: vines down the walls, and the trees.
strand('vine', (39, 18.2), (39.3, 21))
strand('vine', (56.4, 18.2), (56.1, 20.6))
m.thing('tree', 43, 25.5, 6)
m.thing('tree', 51.5, 25.5, 5)
# The fig house and the court: roots in through the roof.
strand('root', (5, 9), (8, 12), (9, 16.6))
strand('thin', (25, 9.2), (24.4, 13), (25, 16.6))
strand('vine', (5.2, 18.2), (5.4, 21.6))
strand('thin', (6, 28.2), (5.4, 33))
# The silk hall.
strand('root', (100.5, 26), (99.4, 30.6))
# The stair: roots that came down for the oil, and drank the light.
strand('root', (49, 49.6), (44, 51), (40, 49.6))
# No roots in the hall of lanterns: one that a spit has lit burns for some
# seconds and fills the roof with smoke for half a minute, and on the machine the
# fight, or the hall's burning after it, drops to fifteen pictures a second.

# ---- Dressing: what the nursery left behind ----
# Everywhere but in the hall, which has its own. No powder kegs among it: one
# would open the bomb's ways without the bomb. Nothing that looks like what is
# used either: no barrel (barrels burn), no flask, no pipe like Marl's, no
# medallion like a socket.
CLUTTER = 'clutter-a clutter-b clutter-d clutter-e clutter-f clutter-g'
HANGS = 'hang-a hang-b hang-c hang-d'
DECOR = 'decor-d decor-f decor-g decor-i decor-k decor-l'
for seed, area in ((5, (1, 1, 127, 46)), (6, (1, 46, 127, 71)), (7, (1, 71, 43, 95)), (8, (84, 71, 127, 95))):
    m.dress(seed, CLUTTER, HANGS, DECOR, .5, area, even=True)
# Nothing on the floor just outside the doors of her hall: her burning oil runs
# out through them when the gates go down, and a basket of wood that it reached
# there burnt for half a minute, at fifteen pictures a second.
m.things = [t for t in m.things if not (t[0] in ('stamp', 'stampm') and 84 <= t[2] <= 89.5 and (35 <= t[1] <= 44 or 83 <= t[1] <= 95))]
# Changes to the map after its dressing: a change to what is open, or to what
# stands where, before it deals the whole of the dressing out anew.
# The room of lamp 2 as high as the band of sand and earth before it: dashes
# from the burrow come out of the sand at the band's top, whatever height they
# began at, and rock across its top rows stopped them there, under the stair,
# one character short of the room.
m.box(47, 61, 9, 2, '.')
# Shelves of fungus where the way to the grubs' hall leaves the stair and where
# it arrives at their bars. A newcomer who had come down to the chest at the
# stair's foot took that for the end of the way: the moths had drunk the fungus
# lamps in the tunnel, and nothing showed that it went on. The caps shine by
# themselves, the green ones were planted to find the way back by (the shelf's
# line), and a light in the tunnel's mouth that no moth drinks shows its shape.
m.thing('wall', 33, 56.5, 'decor-k')
m.thing('light', 33, 56.5, 6, 6)
m.thing('wall', 27.5, 50.5, 'decor-k')

# ---- Where the draught leads, one after the other (draught.h) ----
# Each goal stands on what is to be done there, so that it is the nearest thing
# to it: the altar of strontium; the bowl behind glass that red fire up its fuse
# lights; lamp 0 behind the door that the bowl opens, and its lever; the looms'
# bowl; the silk hall's brawl (its corner); the bomb's shrine; lamp 1 beyond the
# banks of earth that the bomb opens, and its lever; the warrens' brawl (just
# inside its corner, which is earth); the burrow; lamp 2 in the earth that the burrow goes through, and its lever; gate 0,
# until it has opened; the door of her hall at the foot of the shaft behind it, until she is done; the hearth; the way
# down. Hearts, tags and caches are left to whoever looks for them.
for x, y in ((10.5, 37.5), (50.5, 34.5), (54.4, 41.5), (56.6, 41.5), (74, 34.5), (77, 26), (116.5, 38.5), (78.4, 59.5),
             (73.5, 59.5), (9.5, 47.5), (8, 66.5), (48.2, 67.5), (53.6, 67.5), (73.5, 67.5), (85.5, 88.5), (27.5, 88.5), (18.5, 88.5)):
    m.thing('goal', x, y)
m.things.sort(key=lambda t: (t[0] == 'hole') + 2 * (t[0] in ('root', 'grow', 'tree')))
# What Marl says of each when asked on the map, in the same order (mapkit.advice).
m.advice(
    'West, past the orange trees and a snapping plant, is the fig house. Down a gap in its floor, touch the red crystal.',
    'Red fire burns the crust east of the crystal. Beyond, in the glasshouse, light the hanging fuse with it.',
    'The bowl has opened the door past the pool, at the east end of the glasshouse. A lamp stands in the room behind it.',
    "Pull the lever at the east door of the lamp's room. The door opens into the hollow trunk again.",
    'Across the trunk is the looms door, under a bowl behind glass. Light the fuse that hangs from it with red fire.',
    'Past the looms door, the silk hall shuts behind you. Grubs and moths come in waves. After the last, the bars go up.',
    "Leave the silk hall high in its east wall. Leap and dash over the aqueduct's water. Down the chimney, leap for the Bomb.",
    "Packed stones close the shrine's floor, and the slope to a lamp below it. A bomb breaks them.",
    "Pull the lever at the west door of the lamp's room. The door opens into the lower trunk.",
    "West of the rolling way, on a ledge across the trunk, is a dark stair. At its foot a tunnel climbs to the grubs' hall.",
    "A tunnel goes down from the west end of the grubs' hall. In the cave at its foot lies the Burrow: a dash that digs.",
    'Sand fills the way back. Dash east through the sand and the earth beyond it, to the lamp under the roots.',
    "Pull the lever at the east door of the lamp's room. The door opens onto the foot of the trunk.",
    "The great gate at the trunk's foot has seen all three lamps. It sinks for whoever stands before it.",
    "The Mother's hall is at the foot of the shaft behind the gate. She drinks light, and forgets herself over it.",
    'The hearth is west of her hall, through the gate she kept shut. Stand in its mouth until it has taken your fire.',
    'The way down is left of the hearth, past the gate it opened. Below, it is wet: mind your flame.')

# ---- What Wick is told when he looks at what hangs and stands about ----
m.say('decor-c', 'Bram hung up his hook here and went on with his hands. The earth behind it is still loose.')
m.say('decor-d', 'A fern. It has turned all its leaves towards you since you came in.',
      'This one has never seen a flame before. It leans anyway.')
m.say('decor-f', 'A chart of the well: one root, four circles. Somebody has written beside it: still growing.',
      'The same root a year later, on a larger sheet. The old one had become too small.')
m.say('decor-g', 'A dial for the moon. It is no use down here, except to those who miss it.',
      'The pink hand points at the next harvest. It has pointed there for a while.')
m.say('decor-i', 'Three pots. The labels say: orange, orange, orange. So it was true.',
      'Somebody watered them to the last day. The wall has been doing it since.')
m.say('decor-k', 'Red caps for the sick, green ones to find the way back by. The shelf has gone to seed, and does well.',
      'Nobody has picked these. They have picked the shelf.')
m.say('decor-l', 'The print of a cap, in a frame, like the portrait of an aunt.',
      'Every cap leaves a star of its own. The keepers knew them all by sight.')
m.say('hang-a', 'Seeds on a chain, out of the reach of moths.',
      'One of them glows a little. It still wants to become something.')
m.say('hang-b', "They come down by a hand's breadth a year. Whoever measured that was patient.")
m.say('feature-a', 'A tree has grown around the great moon clock, and keeps it going. Nobody asked it to.')
m.say('feature-b', 'The old water bridge. The water has found another way since: up, through the roots.')
m.say('feature-c', 'The nursery. Half of the panes are gone, and what grew inside has moved out.')
m.say('clutter-b', 'A basket for caps, half full. The supper that it was for is long over.')
m.say('clutter-f', 'It glows by itself. The moths have looked into it, and prefer you.')
m.say('clutter-g', 'Cuttings, tied up in bundles. The label says: for upstairs.')

m.save(2)
