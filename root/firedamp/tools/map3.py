#!/usr/bin/env python3
"""The Drowned Cistern: python3 tools/map3.py writes data/3.map.

Everything is hung around one great hall, whose lake can stand at three levels
(the things "water", "level" and "valve", see stratum3.c): at the lamp bearer's
waist, below her feet, or not at all. The way: down the nine steps to the brim of
the lake and over it to the pump house; its sluice is blocked. Through the attic to
the sodium store, and from there under water back into the blocked sluice (first
level). Then west the baths, where the nova is (lamp 0), and east the corridor of
faces and the lock (second level). On the floor of the hall the door to the crypt
(lamp 1), where the pipe of the fountains is opened. With the lake at the brim again
the pipe leads into the fountain court, where potassium is, and from there a long way
under water to the foot of the hall (lamp 2). There the gate is, behind that the
Weir, and at the end the hearth."""
import math

from mapkit import Map

m = Map('The Drowned Cistern', 128, 96, seed=3)

HIGH, MIDDLE, LOW = 24, 40, 60       # first rows of water in the hall; LOW is its floor

# Hues of lights.
FIRE, GREEN, RED, YELLOW, VIOLET, WHITE, PALE, BLUE = range(8)


def light(x, y, hue, reach):
    """A light that is always there; reach in blocks."""
    m.thing('light', x, y, hue, reach)


def lake(x, y, w, h):
    """An area that the lake fills, as far down as its level."""
    m.thing('water', x, y, 'lake', w, h)


def shore(x, row, levels, signal=0):
    """The door of a doorway in the left or right wall of the great hall, three rows high
    down to this one. It is open while the lake stands at one of these levels, a bit for
    each. The gap between the door and the hall belongs to the lake, up to the metal and
    no farther: were it left out, the lake would run into it as soon as somebody swims
    by, and the air from there would climb through the water. Beside it hangs a glass on
    which these levels are lit; but with a signal it is shut until that is on, and opens
    from the other side."""
    m.thing('flood', x, row, levels, signal)
    lake(43.3 if x < 64 else 83.5, row - 2, 1, 3)
    if not signal:
        glass(44.5 if x < 64 else 83.5, row - 5.2, 34, levels)


def valve(x, y, n):
    """A valve on the wall, which sends the lake to level n."""
    m.thing('wall', x, y, 'decor-d')
    m.thing('foe', x, y - .125, 'valve', n)


def wheel(x, y, n):
    """A wheel on the wall that is turned once: 0 the lock, 1 the pipe, 2 the last drain."""
    m.thing('wall', x, y, 'decor-d')
    m.thing('foe', x, y - .125, 'wheel', n)


def glass(x, y, tall, levels=0):
    """The lake in small, on the wall: as many cells high as that, hanging down from there."""
    m.thing('glass', x, y, tall, levels)


def hanging(x, ceiling):
    """A votive lamp on a chain. Like all of them it can be lit, and that is all there is to it."""
    m.thing('hang', x, ceiling + .5, 'hang-d')
    m.thing('foe', x, ceiling + 2.7, 'candle')


def ring(x, y, r, signal):
    """Eight votive candles around a place, which have to burn at once."""
    for k in range(8):
        a = math.pi / 8 + k * math.pi / 4
        candle(x + r * math.cos(a), y + r * math.sin(a), signal)


def candle(x, y, signal, how=0):
    """A votive lamp on the wall, one of those that send that signal together; how: CANDLE_ of stratum3_works.c."""
    m.thing('wall', x, y, 'decor-k')
    m.thing('foe', x, y + .05, 'candle', signal, how)


def fire(x, y):
    """A votive lamp whose fire leaps over to Wick when he needs it, as beside every place where one comes out of the
    lake."""
    m.thing('wall', x, y, 'decor-k')
    m.thing('niche', x, y)


# ---- The great hall ----
m.box(42, 6, 44, 56, 'X')
m.box(43, 7, 42, 54, 'B')
m.box(44, 8, 40, 52, ' ')
for x, w in ((44, 1), (55, 2), (71, 2), (83, 1)):
    m.box(x, 8, w, 52, ',')
m.box(44, 50, 40, 10, ',')           # no view of other people's water down there
for n, row in enumerate((HIGH, MIDDLE, LOW)):
    m.thing('level', 64, row, 'lake', n)
lake(44, HIGH, 40, LOW - HIGH)
m.thing('wall', 64, 20.9, 'landmark-a')
# Her lamp takes only violet fire. Then the gem on her breast bursts, and there is
# the second heart.
m.thing('foe', 68.44, 22.4, 'candle', 8, 4)
m.thing('heart', 61.1, 21.7)
m.thing('case', 61.1, 21.7, 8)
# What she stands on: an arcade, with a house at its foot. When the lake is at the middle level
# one can walk through it from side to side, and climb out at her feet at any time.
m.box(57, 27, 14, 2, 'B')
m.box(57, 29, 2, 31, 'B')
m.box(69, 29, 2, 31, 'B')
m.box(57, 39, 14, 1, 'B')
m.box(57, 36, 2, 3, ',')
m.box(69, 36, 2, 3, ',')
m.box(63, 27, 2, 2, ',')
# Balconies left and right, what is left of the walk between them, and iron steps that lead from
# each side down into the water, to a fire: who has fallen in sees it from everywhere. The same
# where one climbs out when the lake is at the middle level.
m.box(44, 21, 7, 1, 'B')
m.box(44, 22, 4, 1, 'B')
m.box(78, 21, 6, 1, 'B')
m.box(80, 22, 4, 1, 'B')
m.box(61, 23, 6, 1, '-')
for x, y in ((51, 22), (53, 23), (55, 24), (76, 22), (74, 23), (72, 24)):
    m.box(x, y, 2, 1, '-')
for x, y in ((55.9, 22.6), (72.1, 22.6), (44.6, 38), (83.4, 38)):
    fire(x, y)
light(68.4, 21, PALE, 20)
light(45, 30, YELLOW, 14)
for x, y in ((75, 27), (64, 25.6)):
    m.thing('foe', x, y, 'leaper')

# ---- East, above: the nine steps, and water from the fourth on ----
m.box(97, 1, 30, 20, 'B')
m.box(99, 3, 27, 6, ',')
m.box(118, 0, 5, 3, ' ')
for k in range(1, 10):
    m.box(117 - 2 * k, 9, 2, k, ',')
    if k > 4:
        m.box(117 - 2 * k, 13, 2, k - 4, '~')
m.box(101, 4, 5, 9, ' ')
m.box(108, 4, 5, 7, ' ')
m.box(97, 15, 2, 3, '~')
m.thing('start', 120, 3)
m.thing('tablet', 118.2, 8, 2)
hanging(106.5, 3)
light(104, 9, YELLOW, 16)
light(120, 3, PALE, 24)
m.free(109, 11)
# The basin it comes up in, and down over its rim to the lake.
m.box(85, 5, 13, 16, 'B')
m.cave(91.5, 9.5, 6, 3.6, '.')
m.box(86, 8, 4, 13, ',')
m.box(91, 11, 6, 7, ',')
m.box(91, 13, 6, 5, '~')
m.box(97, 15, 1, 3, '~')
m.box(85, 21, 6, 1, 'B')
m.box(84, 17, 2, 4, ',')
m.thing('stamp', 86.8, 20, 'clutter-d')
light(93.5, 9, GREEN, 18)

# ---- West, above: the pump house ----
m.box(25, 9, 19, 14, 'B')
m.box(27, 11, 15, 10, ',')
m.box(42, 17, 2, 4, ',')
# Each valve has its mark on the glass between them.
valve(29.5, 19.6, 0)
valve(33, 19.6, 1)
valve(38.8, 19.6, 2)
glass(36, 13, 84)
m.thing('tablet', 41.4, 20, 0)
light(34.5, 13, YELLOW, 22)
# ---- The attic, and down again behind the pump house ----
m.box(17, 1, 26, 8, 'B')
m.box(19, 3, 23, 5, ';')
m.box(28, 8, 2, 3, ';')
m.box(30, 4, 5, 3, ' ')
m.box(17, 8, 8, 12, 'B')
m.box(19, 8, 3, 10, ',')
m.box(19, 15, 7, 3, ',')
m.thing('foe', 20.5, 4, 'crab')
m.thing('foe', 34, 4, 'crab')
m.thing('cache', 40.5, 7, 30)
for x, name in ((38.5, 'decor-l'), (25.5, 'decor-b'), (33, 'decor-l'), (36.5, 'decor-b')):
    m.thing('stamp', x, 7, name)
m.thing('stamp', 23.5, 7, 'clutter-b')
m.thing('stamp', 39.3, 7, 'clutter-b')
light(29, 7, YELLOW, 14)
light(20.5, 12, GREEN, 14)
# A niche that the valves' song opens.
m.box(23, 11, 4, 2, ',')
m.thing('grate', 26.5, 12, 43)
m.thing('scratch', 34.4, 16.9)
m.free(29, 18)
m.thing('heart', 24, 12.4)
light(24, 11.5, RED, 9)
# In front of the store.
m.thing('tube', 26.3, 17, 'cistern-tube-2')
m.thing('tablet', 20.2, 17, 3)
m.thing('bowl', 22.6, 17, 1, 2)
m.thing('door', 18.5, 17, 1)

# ---- The sodium store: the driest room of the city, under a tank ----
m.box(1, 1, 18, 19, 'B')
m.box(3, 8, 15, 10, ';')
m.box(2, 8, 1, 10, 'W')
m.box(3, 18, 15, 1, 'W')
m.box(9, 3, 8, 4, '~')
m.box(9, 7, 8, 1, 'G')
m.box(18, 15, 1, 3, ',')
m.box(3, 3, 5, 4, ';')               # the pay office
m.box(8, 4, 1, 3, 'W')
m.box(11, 16, 6, 2, 'y')
m.box(12, 15, 4, 1, 'y')
m.thing('altar', 5, 17, 3)
m.thing('store', 13.5, 17)
m.thing('tally', 4, 5.4, 9)
m.thing('cache', 6, 6, 60)
light(5, 12, YELLOW, 24)
light(5, 4, YELLOW, 9)
# The sluice below: a shaft, a tunnel, a cell that has kept its air, and logs.
m.box(11, 20, 5, 13, 'B')
m.box(12, 20, 3, 12, ',')
m.box(16, 28, 27, 5, 'B')
m.box(15, 29, 29, 3, ',')
m.box(19, 23, 13, 5, 'B')
m.box(20, 24, 11, 4, '.')
m.box(20, 28, 3, 1, ',')
m.box(28, 28, 3, 1, ',')
lake(12, 29, 32, 3)
lake(12, 24, 3, 5)
lake(20, 28, 3, 1)
lake(28, 28, 3, 1)
m.thing('jam', 41.5, 30.5, 0)
m.free(42.5, 30.5)
m.thing('stamp', 25.4, 27, 'clutter-d')
m.thing('tablet', 24, 26, 4)
m.thing('cache', 27.3, 27, 20)
light(25, 25, FIRE, 12)

# ---- West, below: the baths, dry again when the lake is at the middle level ----
m.box(1, 33, 41, 24, 'B')
m.box(42, 36, 2, 3, ',')
shore(42.9, 38, 6)
# The one who is still on duty, and a flame in the wall that never tires.
m.box(33, 34, 9, 5, ',')
m.thing('wall', 38.5, 36, 'decor-k')
m.thing('foe', 38.5, 36.05, 'candle', 0, 2)
m.thing('foe', 34.6, 38, 'pump')
m.thing('gully', 30, 38, 12)
# The basin: three of his buckets fill it, and the slab in the doorway behind hangs on its float.
m.box(32, 35, 1, 4, ',')
m.box(19, 34, 13, 5, ',')
m.box(22, 34, 7, 4, ' ')
m.box(21, 39, 9, 5, ',')
m.thing('water', 21, 39, 'basin', 9, 5)
m.thing('level', 25, 39.5, 'basin', 0)
m.thing('level', 25, 43.5, 'basin', 1)
m.box(25, 39, 1, 5, 'B')
m.thing('stamp', 25.5, 38, 'decor-k')
m.thing('foe', 25.5, 37.95, 'candle', 0, 1)
m.thing('slab', 18.5, 38)
m.thing('float', 22.6, 34)
m.thing('foe', 30.6, 38, 'pump')
m.thing('shift', 31, 38)
light(20, 36, GREEN, 14)
light(30.5, 36, YELLOW, 14)
# The great bath: a fight behind bars. When it is won the water runs off through its
# floor, and the chimney to the store is free.
m.box(2, 34, 16, 11, ',')
m.box(5, 35, 9, 4, ' ')
m.box(7, 45, 11, 2, '~')
m.box(18, 36, 1, 3, ',')
m.box(16, 39, 2, 1, 'B')
m.box(14, 41, 2, 1, '-')
m.box(11, 43, 2, 1, '-')
m.thing('water', 7, 45, 'bath', 11, 2)
m.thing('level', 12, 45, 'bath', 0)
m.thing('level', 12, 45, 'bath', 1)
m.thing('level', 12, 47, 'bath', 2)
for x in (9.2, 14.8):
    m.thing('wall', x, 44, 'decor-e')
m.thing('brawl', 2, 34, 16, 14)
m.thing('bars', 17.5, 38, 0)
for n, x, y, who in ((1, 9, 46, 'leaper'), (1, 14, 46, 'leaper'), (1, 5.4, 44, 'pump'),
                     (2, 6, 35, 'crab'), (2, 14, 35, 'crab'), (2, 12, 46, 'leaper'),
                     (3, 5.4, 44, 'pump'), (3, 9, 46, 'leaper'), (3, 14, 46, 'leaper')):
    m.thing('wave', x, y, who, n)
m.thing('stamp', 3.1, 44, 'clutter-d')
hanging(13.5, 34)
light(4, 37, YELLOW, 18)
light(16, 37, YELLOW, 18)
light(12, 46, GREEN, 22)
m.box(3, 21, 9, 3, ',')
m.box(3, 21, 3, 13, ',')
m.thing('plug', 3, 33, 3)
light(4.5, 26, GREEN, 12)
# Under it: the nova, and right behind it what it is good for down here. Eight candles hang around the middle of a basin
# that is full to its rim, four of them in the water, where they only burn as long as a nova keeps that away. Nothing else
# is there to think of. The basin runs empty when all of them burn.
m.box(9, 47, 3, 2, ',')
m.thing('plug', 9, 47, 3)
m.box(3, 49, 10, 5, ',')
m.thing('shrine', 5.2, 53, 2)
m.thing('hint', 16, 53, 23)
m.box(13, 51, 6, 3, ',')
m.box(19, 47, 8, 6, ',')
m.box(20, 53, 6, 3, ',')
m.box(19, 56, 8, 1, 'X')
m.thing('water', 20, 53, 'ring', 6, 3)
m.thing('level', 23, 53, 'ring', 0)
m.thing('level', 23, 56, 'ring', 1)
ring(23, 53.3, 2.1, 2)
light(23, 49, GREEN, 9)
light(23, 54, BLUE, 9)
m.box(27, 51, 1, 3, ',')
m.thing('door', 27.5, 53, 2)
# The first lamp, and back into the foyer.
m.box(28, 48, 8, 6, ',')
m.thing('lamp', 30.4, 53, 0)
m.box(36, 51, 1, 3, ',')
m.thing('lever', 33.4, 52.6, 3)
m.thing('door', 36.5, 53, 3)
m.box(37, 39, 3, 15, ',')

# ---- East, below: the corridor of faces ----
m.box(86, 27, 24, 28, 'B')
m.box(84, 31, 2, 3, ',')
shore(84.9, 33, 6)
m.box(86, 29, 17, 5, ',')
m.thing('tablet', 87.6, 33, 1)
for x, late in ((91, 0), (95, 75)):
    m.thing('foe', x, 30.6, 'face', 0, late)
    m.box(int(x) - 1, 29, 1, 1, '^')
    m.box(int(x) + 1, 29, 1, 1, '^')
m.thing('gully', 86, 33, 14)
light(88, 31, YELLOW, 14)
light(93, 30, GREEN, 12)
# The one with the nose, across the shaft from what it had better not sneeze at.
m.box(100, 29, 3, 11, ',')
m.thing('foe', 98.6, 31.6, 'face', 4, 5)
m.box(105, 30, 4, 4, ',')
m.thing('peep', 103, 31.6, 2)
m.thing('tally', 107, 32.4, 7)
light(107, 31, YELLOW, 14)
# Two that have an argument.
m.box(86, 36, 17, 4, ',')
m.thing('foe', 90.4, 37.7, 'face', 9, 0)
m.thing('foe', 98, 37.7, 'face', 10, 113)
m.thing('gully', 89, 39, 14)
light(94.2, 37.5, RED, 14)
# The lock: a fight in water that comes and goes.
m.box(86, 40, 3, 3, ',')
fire(86.9, 41)
m.box(86, 43, 16, 10, ',')
m.box(84, 45, 2, 4, 'C')
m.box(84, 50, 2, 3, ',')
shore(84.9, 52, 4)
m.box(86, 45, 3, 1, 'B')
m.box(99, 45, 3, 1, 'B')
m.thing('wall', 93.5, 48.2, 'feature-a')
m.thing('brawl', 86, 43, 16, 10)
m.thing('water', 86, 43, 'lock', 16, 10)
m.thing('level', 93, 45, 'lock', 0)
m.thing('level', 93, 53, 'lock', 1)
m.thing('level', 93, 53, 'lock', 2)
m.thing('foe', 93.5, 44, 'sluice', 0, 300)
m.thing('bars', 88.5, 42, 0)
for n, x, y, who in ((1, 90, 50, 'leaper'), (1, 97, 50, 'leaper'), (1, 93, 51, 'leaper'),
                     (2, 91, 44, 'crab'), (2, 96, 44, 'crab'), (2, 90, 50, 'leaper'), (2, 97, 50, 'leaper'),
                     (3, 94, 50, 'pike'), (3, 88, 50, 'leaper'),
                     (4, 90, 50, 'pike'), (4, 95, 44, 'crab'), (4, 98, 50, 'leaper'), (4, 99.5, 51, 'leaper')):
    m.thing('wave', x, y, who, n)
light(88, 50, GREEN, 18)
light(99, 50, GREEN, 18)
light(93.5, 48, YELLOW, 14)
m.box(102, 50, 1, 3, ',')
m.thing('bars', 102.5, 52, 1)
m.box(103, 48, 5, 5, ',')
wheel(105, 51.6, 0)
glass(107.2, 48.6, 34)
light(105.5, 49, RED, 12)


# ---- The floor of the hall ----
# The pedestal is hollow, and below that stands the gatehouse, on the side where the
# last drain is.
for x in (57, 69):
    m.box(x, 42, 2, 8, ' ')
    m.pillar(x + 1, 42, 50)
m.box(57, 50, 14, 10, 'B')
m.box(60, 53, 6, 7, ',')
m.box(66, 55, 5, 5, ',')
m.thing('dry', 60, 53, 'lake', 6, 7)
m.thing('gate', 69.5, 59, 0)
m.thing('flood', 66.4, 59, 4)
# Whoever the Weir has put out wakes in there, beside the well. It is dry at every level
# of the lake. The kerb hides him from the fish that lie on the floor of the hall when
# the lake has gone, and keeps them from falling down the well.
m.box(65, 59, 1, 1, 'B')
m.thing('stand', 61.4, 59)
light(61.5, 55, FIRE, 12)
light(73, 56, GREEN, 16)
light(50, 57, GREEN, 16)
for x, y in ((75, 54), (53, 57)):
    m.thing('foe', x, y, 'leaper')

# ---- West, at the bottom: the crypt ----
m.box(1, 57, 43, 20, 'B')
m.box(42, 57, 2, 3, ',')
shore(42.9, 59, 4)
# Its way in is low, and silt has closed that up to the ceiling. The heap is so small that one dash gets through it from
# any height, and what is over it leads nowhere else.
m.box(17, 57, 25, 3, '.')
m.box(32, 57, 5, 1, 'B')
m.box(33, 58, 2, 2, 's')
m.put(35, 59, 's')
m.thing('hint', 40.5, 59, 25)
# Behind it a hall with a floor like a table, and at its end the pool. Nobody is here: a crab would follow him to the
# riddles in the water. So these jars have no legs, for once.
m.box(17, 60, 15, 4, '.')
for x in (21, 29):
    m.pillar(x, 57, 64)
for x in (23.3, 25.1, 26.8):
    m.thing('stamp', x, 63, 'decor-b')
m.thing('wall', 18.6, 61.6, 'decor-k')
m.thing('foe', 18.6, 61.65, 'candle', 0, 2)
light(25, 58, GREEN, 16)
# The pool of the jellies: what is in them runs through the water, and wakes the globes on either side. Nothing juts out
# into it, so that whoever dives in from the hall gets straight down to the door.
m.box(14, 61, 3, 3, '.')
m.box(3, 57, 11, 18, '.')
for x in (4.3, 12.7):
    m.thing('foe', x, 67.4, 'globe', 5)
m.thing('water', 3, 65, 'well', 11, 10)
m.thing('level', 8, 65, 'well', 0)
m.thing('nest', 6.8, 67.6, 'jelly')
m.thing('nest', 10, 70, 'jelly')
m.thing('hint', 15.5, 63, 26)
m.box(3, 61, 2, 1, 'B')
m.thing('cache', 4, 60, 40)
light(8.5, 59, GREEN, 14)
light(8.5, 72, GREEN, 24)
light(4, 71, BLUE, 14)
# Under water: a chapel with three candles, and above them a dome that has kept its air, with a fourth that burns.
m.box(14, 72, 3, 3, '.')
m.thing('door', 15.5, 74, 5)
m.box(17, 70, 12, 5, '.')
m.box(20, 67, 6, 3, '.')
m.thing('water', 14, 72, 'well', 3, 3)
m.thing('water', 17, 70, 'well', 12, 5)
for x in (18, 28):
    m.pillar(x, 70, 75)
candle(23, 68.4, 0, 2)
m.thing('niche', 23, 68.4)           # whoever comes here has swum for a while
for x, y in ((21.2, 73.2), (24.8, 73.2), (23, 71.7)):
    candle(x, y, 4)
m.thing('bubbles', 23, 74.6, 7)
m.thing('hint', 19, 73, 30)
light(23, 73, GREEN, 16)
light(18, 72, BLUE, 9)
# The second lamp, in a room that has kept its air, and the wheel of the fountains.
m.box(29, 72, 5, 3, '.')
m.thing('door', 29.5, 74, 4)
m.thing('water', 29, 72, 'well', 5, 3)
m.box(30, 65, 14, 6, ',')
m.box(31, 71, 3, 1, ',')
m.thing('water', 31, 71, 'well', 3, 1)
m.thing('tube', 34.7, 70, 'cistern-tube-1')
m.thing('lever', 36.3, 69.6, 6)
wheel(39.8, 69.6, 1)
m.thing('lamp', 42.6, 70, 1)
m.thing('wall', 34.2, 67.6, 'decor-k')
m.thing('foe', 34.2, 67.65, 'candle', 0, 2)
light(32, 73, FIRE, 12)
# Its lever opens the way back up: through the floor of the corridor and its ceiling into the shaft beside the first lamp.
m.box(38, 60, 3, 5, ',')
m.box(37, 54, 3, 3, ',')
m.thing('hatch', 38, 60, 3, 6)
m.thing('hatch', 37, 54, 3, 6)
m.thing('sign', 38.5, 58.5, 6, 4)

# ---- East, above: the pipe, and the court of the fountains ----
m.box(86, 22, 25, 5, 'B')
m.box(84, 24, 27, 3, ',')
m.thing('door', 85.6, 26, 42)
lake(84, 24, 26, 3)
m.thing('current', 87, 24, 'right', 24, 3)
m.thing('flood', 109.6, 26, 1)
glass(107.8, 24.2, 34, 1)
m.thing('hint', 106, 25, 24)
light(97, 25, GREEN, 12)
m.box(110, 21, 17, 26, 'B')
m.box(111, 23, 15, 21, ',')
m.box(113, 24, 11, 10, ' ')
m.box(110, 24, 1, 3, ',')
m.thing('wall', 118.4, 40.2, 'feature-b')
m.thing('water', 111, 41, 'court', 15, 3)
m.thing('level', 118, 41, 'court', 0)
for x, n, hue in ((114.2, 6, GREEN), (118.4, 10, BLUE), (122.6, 6, RED)):
    m.thing('jet', x, 41, n, hue)
m.box(121, 31, 5, 1, 'B')
m.box(122, 32, 4, 1, 'B')
m.thing('altar', 123.6, 30, 4)
light(123.6, 28, VIOLET, 14)
m.free(118, 38)
m.thing('fall', 110.4, 25.5, 520)
# Its drain opens when two lamps burn under water, which only violet fire can do.
for x in (112.4, 124.6):
    m.thing('wall', x, 42.9, 'decor-k')
    m.thing('foe', x, 42.95, 'candle', 7, 3)
m.box(117, 44, 3, 2, ',')
m.thing('hatch', 117, 44, 3, 7)

# ---- The Deep: what is under the fountains has never been dry ----
m.cave(116, 61.5, 9.5, 7.5)
m.tunnel([(114, 66), (113, 72), (114, 78)], 3.8)
m.cave(108, 80, 14, 6.8)
m.tunnel([(99, 79), (95, 73), (97.4, 66), (94, 62)], 3.4)
m.box(115, 46, 7, 9, 'B')
m.box(116, 46, 5, 9, ',')
m.thing('current', 116, 46, 'down', 5, 9)
m.box(86, 54, 16, 7, 'B')
m.box(87, 54, 14, 6, ',')
m.box(92, 60, 3, 2, ',')
m.thing('water', 110, 46, 'deep', 16, 9)
m.thing('water', 88, 55, 'deep', 38, 37)
m.thing('level', 117, 46, 'deep', 0)
m.thing('dry', 87, 54, 'deep', 14, 6)
# Two diving bells that still hold their air, open below over their whole width: one comes up in them from anywhere,
# beside a bench with a dry stack of wood and a fire that burns. The first hangs at the ceiling, right beside where one
# comes down.
m.box(89, 72, 8, 3, '.')
m.box(105, 52, 10, 5, '#')
m.box(105, 57, 2, 5, '#')
for x, y in ((107, 57), (87, 67)):
    m.box(x + 1, y, 6, 1, 'M')
    m.box(x, y + 1, 1, 4, 'M')
    m.box(x + 7, y + 1, 1, 4, 'M')
    m.box(x + 1, y + 1, 6, 4, ',')
    m.box(x + 1, y + 3, 3, 1, '-')
    m.thing('dry', x + 1, y + 1, 'deep', 6, 2)
    m.thing('fuel', x + 1, y + 1, 2, 2)
    fire(x + 5.6, y + 2)
    light(x + 4, y + 2, FIRE, 14)
    m.thing('bubbles', x + 7.8, y + 8, 10)
    m.thing('bubbles', x + .4, y + 7, 7)
m.free(111, 60)
# Sunken wood that burns if the fire is violet, and one passage that is full of it.
m.thing('fuel', 100, 84, 5, 2)
m.thing('fuel', 116, 73, 4, 3)
m.thing('foe', 117, 83, 'pike', 1)
m.free(113.5, 73)
# Nils is still at work down there, behind boards that he nailed up himself: in a third
# bell, which has kept its air as well, and a candle.
m.box(118, 76, 8, 13, '#')
m.box(118, 82, 7, 4, '.')
m.box(118, 77, 8, 5, 'M')
m.box(119, 78, 6, 4, ',')
m.thing('dry', 119, 78, 'deep', 6, 4)
m.box(121, 81, 4, 1, '-')
m.thing('fuel', 118, 82, 1, 4)
m.thing('wall', 119.9, 79.9, 'decor-k')
m.thing('foe', 119.9, 79.95, 'candle')
m.thing('tablet', 121.9, 80, 5)
m.thing('tally', 124, 79.4, 8)
m.thing('cache', 123.4, 85, 40)
light(123, 84, YELLOW, 12)
light(117, 60, GREEN, 18)
light(108, 82, BLUE, 20)
light(95, 68, GREEN, 14)
# The third lamp, and the last drain. The door to the hall opens from in here: whoever comes to the
# floor of the hall before that has not been in the court, and would miss the violet fire.
m.thing('lamp', 98.8, 59, 2)
wheel(89.4, 58.6, 2)
glass(91.6, 55, 34)
m.box(84, 57, 3, 3, ',')
shore(84.9, 59, 4, 47)
m.thing('wall', 95.8, 57, 'decor-k')
m.thing('foe', 95.8, 57.05, 'candle', 0, 2)

# ---- The hall of the Weir ----
# One comes down through the cupola onto the head of a pillar, which does not stand
# for long. Pieces of galleries hang above an arcade, and in the cupola and in a vault
# on either side of it air stays when the water rises to the ceiling. stratum3_weir.c
# knows the parts of this water by their order: the hall, its cupola in two steps, the
# two vaults and the drain; the last two are the ledges beside the vaults.
m.box(45, 61, 40, 34, 'X')
m.box(46, 62, 38, 33, 'B')
m.box(63, 60, 2, 3, ',')
m.box(47, 69, 36, 24, ',')
m.box(60, 64, 10, 5, ',')
m.box(61, 63, 8, 1, ',')
# Three openings in its ceiling keep their air when everything else is full, the cupola in the middle and a vault on
# either side. Beside each is a ledge above the water, with a fire.
for x in (50, 75):
    m.box(x, 65, 5, 4, ',')
for x in (47, 80):
    m.box(x, 65, 3, 3, ',')
for x in (57, 70):
    m.box(x, 64, 3, 3, ',')
for x, y in ((48.5, 66.6), (81.5, 66.6), (58.4, 65.6), (71.6, 65.6)):
    fire(x, y)
for x in (53, 61, 69, 77):
    m.box(x - 1, 70, 2, 3, ' ')
    m.thing('wall', x, 71.5, 'window')
    m.box(x - 1, 77, 2, 1, ' ')
    m.box(x - 3, 78, 6, 4, ' ')
    m.thing('wall', x, 79.25, 'arch')
    m.box(x - 1, 86, 2, 3, ' ')
    m.thing('wall', x, 87.5, 'window')
for x in (49, 81):
    m.pillar(x, 76, 93)
for x in (57, 73):
    m.thing('wall', x, 75.6, 'pillar-mid')
    m.pillar(x, 74, 93)
# The galleries are in pieces, none of them wide, so that one gets on to them from below at any place: one of stone
# below each lever, and one of planks, which burn. The planks hang higher, or they would be in the way of whoever is in
# the water and shoots at the lever.
for x in (48, 79):
    m.box(x, 75, 3, 1, 'B')
    m.thing('mends', x, 75, 3, 1)
for x in (55, 71):
    m.box(x, 73, 4, 1, '=')
    m.thing('mends', x, 73, 4, 1)
m.box(64, 77, 2, 16, 'B')
m.box(63, 76, 4, 1, 'B')
m.box(61, 75, 8, 1, 'B')
m.thing('mends', 61, 75, 8, 2)
m.thing('mends', 64, 77, 2, 16)
# The floor holds when the pillar falls on it: nobody shall get under the lid of the drain.
m.box(58, 93, 14, 2, 'X')
m.box(62, 93, 6, 2, ',')
m.box(62, 93, 6, 1, '-')
m.thing('water', 47, 69, 'weir', 36, 24)
m.thing('water', 60, 64, 'weir', 10, 5)
m.thing('water', 61, 63, 'weir', 8, 1)
m.thing('water', 50, 65, 'weir', 5, 4)
m.thing('water', 75, 65, 'weir', 5, 4)
m.thing('water', 62, 93, 'weir', 6, 2)
m.thing('water', 47, 65, 'weir', 3, 3)
m.thing('water', 80, 65, 'weir', 3, 3)
for n, row in enumerate((77, 93, 69, 95)):
    m.thing('level', 65, row, 'weir', n)
m.thing('lid', 63, 62, 2)
m.thing('arena', 46, 63, 38, 31)
m.thing('boss', 65, 90, 'weir')
# In reach of E from the gallery and from the wall beside it.
for x in (49, 81):
    m.thing('foe', x, 73.7, 'sluice', 1, 900)
light(52, 67, FIRE, 14)
light(78, 67, FIRE, 14)
light(65, 65, FIRE, 14)
light(53, 89, GREEN, 24)
light(77, 89, GREEN, 24)
light(61, 86, BLUE, 16)
light(69, 86, BLUE, 16)

# ---- The hearth: a fire under a lake ----
m.box(1, 77, 44, 18, 'B')
m.box(8, 83, 34, 10, ',')
m.box(42, 88, 5, 5, ',')
m.thing('gate', 45.75, 92, 1)            # flush with the wall of the hall: nobody shall hide in the doorway
m.box(9, 78, 32, 4, ',')
m.box(9, 82, 32, 1, 'G')
m.thing('water', 9, 78, 'roof', 32, 4)
m.thing('level', 24, 79, 'roof', 0)
m.thing('hearth', 25, 92)
m.box(2, 88, 6, 5, ',')
m.thing('gate', 6, 92, 2)
m.thing('way', 3, 92.5, 4)
for x in (13, 20, 30, 37):
    m.pillar(x, 83, 93)

# ---- What a new player is led to, one after the other ----
# With a number: until that signal has been on. 52 is only for having been there; 40 the
# sluice is free, 41 and 42 the wheels of the lock and of the pipe, 46 the basin is full, 47 the
# last wheel. With 0 and a second one: whenever that is on. 53, 54 and 55 say that the lake has to
# stand at its highest, middle or lowest level for what comes next, and does not.
m.thing('zone', 34.5, 19, 52, 4)
for x, y, *signals in ((34.5, 19, 52), (22.6, 17, 1), (5, 15.5), (41.5, 30.5, 40), (33, 19, 0, 54),
                       (25.5, 37, 46), (5.2, 52), (23, 52.4, 2), (30.4, 52), (33.4, 52.6, 3),
                       (87, 43.6), (105, 51, 41), (38.8, 19, 0, 55), (14.6, 63, 5), (23, 73, 4), (42.6, 69), (39.8, 69.6, 42), (36.3, 69.6, 6),
                       (29.5, 19, 0, 53), (123.6, 29), (118.5, 42, 7), (98.8, 58), (89.4, 58.6, 47),
                       (47, 90.5), (25, 91), (3, 91)):
    m.thing('goal', x, y, *signals)
m.advice(
    'Down the steps, and over the lake to the house at its left end. The valves are in there. Stay dry: water drinks flame.',
    'The sluice is blocked. Up through the pump house ceiling, left along the attic, down to a bowl. It wants red fire.',
    'The red bowl has opened a door. Behind it is the driest room of the city, and a yellow crystal: sodium. Touch it.',
    'Where the yellow heap lay there is a hole now. Dive, keep right, and spit sodium at the wet logs. It hates water.',
    'What comes next opens when the lake stands at its middle mark. In the pump house, turn the middle one of the valves.',
    'A diver in the baths puts out what burns. So light the lamp over the dry basin, again and again: he fills it for you.',
    'The slab has sunk. The great bath behind it shuts you in. Win, and it runs dry: under its floor lies the Nova. Touch it.',
    'Eight candles hang round a basin, and all must burn at once. Jump into their middle, and let the Nova burst there.',
    'The candles have opened a door, and the first lamp is right behind it. Stand beside it: it takes your fire by itself.',
    'Pull the lever right of the lamp. Behind the door a shaft leads straight up, and you are back beside the great hall.',
    'Across the hall is a corridor where faces spit water. Fire into an open mouth keeps it quiet. Go on down, to the lock.',
    'In the lock, spit at the lever high up: the water runs out, and all teeth lie dry. The wheel is behind the bars.',
    'What comes next lies at the foot of the hall, under the lake. In the pump house, turn the right one of the three valves.',
    'Left, at the foot of the hall, past silt and jars, is a pool. Spit green fire at its jellies: that wakes both globes.',
    'Three candles hang under water, behind the door down in the pool. They need air: let the Nova burst among them.',
    'The door right of the chapel leads up into a dry room. The second lamp hangs at its far end. Stand beside it.',
    'Turn the wheel beside the second lamp. High up in the great hall it opens the pipe that feeds the fountains.',
    'The lever left of the wheel opens two hatches overhead. Climb straight up, and you are back beside the first lamp.',
    'The pipe is open, but the lake lies far below it. In the pump house, turn the left one of the valves: it rises again.',
    'The pipe at the right end of the lake draws you in. In the court behind it the middle jet lifts you to a violet crystal.',
    'Two candles stand in the water, at either end of the court. Only violet fire burns down there. Then the drain opens.',
    'Down the drain, and then left under water, a long way. Two bells hold air and a fire. The third lamp is past them.',
    'Turn the wheel left of the third lamp. The lake runs off for good, and under the lamp bearer the way to the well opens.',
    'Down the well lives the Weir. An eel, I think: nobody has seen both of its ends. The water in that hall is on its side.',
    'The hearth is left of the hall, with the lake for a ceiling. It is cold. Stand in its mouth until it takes your fire.',
    'The way down is left of the hearth. It gets cold below. We never had to pump there: the water stays put.')

# What the lake opens is shown when it has come to rest there: the baths, the crypt, the well, and the pipe to the fountains.
for x, y, n in ((42.9, 37.5, 1), (42.9, 58.5, 2), (67.5, 58, 3), (85.6, 25.5, 0)):
    m.thing('look', x, y, n)

m.thing('fill', 1, 1)
# What shines down there shows the way.
for x, y, r in ((114.5, 68.5, 26), (113.2, 75.5, 24), (109, 78.4, 26), (104, 78, 22), (99.5, 77, 26), (95.6, 74.8, 24), (97, 68.5, 20), (94.6, 63.4, 22)):
    m.thing('shimmer', x, y, r, 34)

# ---- What Wick is told when he looks at what hangs and stands about ----
m.say('decor-b', 'A jug as high as a child. It was for bringing water in. Nobody has needed it lately.',
      'This one is dry inside. It is the only dry thing for a long way.',
      'The handle is worn thin on one side. That is where the thumb went.')
m.say('decor-e', 'A shell of green tiles, laid by somebody who had never seen the sea.')
m.say('decor-l', 'Three jugs. The smallest is the most worn. Somebody was small, and wanted to help.')
m.say('hang-d', 'It swings a little, and there is no wind. The water moves, and the air makes room for it.')
m.say('feature-a', 'A gate for boats, rusted fast long ago. The wheel behind the bars is the one that still turns.')
m.say('feature-b', 'The fountain of the three shells. People made wishes here. One of them must have asked for more water.')
m.say('clutter-b', 'Lamp glass, packed in straw. Not one of them is broken.')
m.say('landmark-a', 'The lamp bearer. She was carved with dry feet. She has not lowered her arm.')
m.say('window', 'A window under a lake. Somebody believed in the view.')
# In the hall once it is empty (sight.h): the drain that it came up through, whether the pillar has broken it or not.
m.thing('spot', 65, 92.5, 'after', 100, 40)
m.say('after', 'An old trail of slime comes up out of the drain. The pipe below it is no wider than you are.')

m.save(3)
