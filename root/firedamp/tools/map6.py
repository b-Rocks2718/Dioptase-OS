#!/usr/bin/env python3
"""The Salt Cathedral: python3 tools/map6.py writes data/6.map.

Three naves lie one below the other, white, rose and violet, and the crossing
goes through all of them, with the organ in it. The way is an eight, and begins at
lamp 0 beside the organ: east through the rose nave, where buried light is led
upwards, back into the crossing above, west through the white nave, whose floor is
a mirror, down to the halls that answer (lamp 1), and back to the organ. It plays,
the glass in the floor breaks, and below lies the violet nave: sulphur in the
east, wisps and the crypt in the west (lamp 2), and in the middle the gate.

The things that only the Cathedral has are explained in stratum6.h. Sizes in
cells are written as such; everything else is in characters."""
import mapkit
from mapkit import Map

# Pictures and matter that are put into the world in the order they are listed, and
# halls that are seen as a whole. All of them come after the things that do something.
# A 'veil' is not among them, because it has to come before all others: it paints a whole
# wall anew, and the lamps are painted on it. Nor is a 'pane': things stand on some of them.
mapkit.STATIC += ('crystals', 'hanging', 'spire', 'shards', 'lancet', 'grille', 'cut', 'fill', 'mirror', 'stage')

m = Map('The Salt Cathedral', 128, 96, seed=6)


# ---- Tools for halls ----

def arch(u):
    """How high a pointed arch is at a distance u from its middle, both 0..1."""
    return max(0, 4 - (1 + min(u, 1)) ** 2) ** .5 / 3 ** .5


def vault(x0, x1, top, floor, bays=1, rise=3, c='.'):
    """A hall from x0 to x1 (the last column of space) whose ceiling is a row of
    pointed arches; floor is the first row that is solid."""
    w = (x1 - x0 + 1) / bays
    for x in range(x0, x1 + 1):
        u = abs((x + .5 - x0) % w / w * 2 - 1)
        for y in range(top + round(rise * (1 - arch(u))), floor):
            m.put(x, y, c)


def crystals(x, y, salt='lilac', n=3, h=40):
    """They stand on the ground below, or hang from the ceiling above if h is below 0."""
    m.thing('crystals' if h > 0 else 'hanging', x, y, salt, n, abs(h))


def shards(x, y, salt='lilac', n=3, h=40):
    m.thing('shards', x, y, salt, n, h)


def column(x, top, floor):
    """m.pillar, but without a gap wherever its pieces do not add up: the piece
    below the capital is partly behind the others."""
    y0, y1 = top * 16, floor * 16
    m.thing('wall', x, (y0 + 30) / 16, 'pillar-mid')
    y = y1 - 12 - 16
    while y - 16 > y0 + 12:
        m.thing('wall', x, y / 16, 'pillar-mid')
        y -= 32
    m.thing('wall', x, (y0 + 8) / 16, 'pillar-top')
    m.thing('wall', x, (y1 - 6) / 16, 'pillar-foot')


def door(x, top, floor, high=4):
    """A wall of dressed stone with a doorway in it that a slab stands in."""
    m.box(x, top, 1, floor - top, 'X')
    m.box(x, floor - high, 1, high, ',')


def stage(x0, y0, x1, y1):
    """A hall that is seen as a whole while Wick is between these places."""
    m.thing('stage', x0, y0, round((x1 - x0) * 16), round((y1 - y0) * 16))


# ---- Other walls: pale in the white nave, a curtain in the violet one ----
m.thing('veil', 3, 7, 'pale', 49, 20)
m.thing('veil', 78, 9, 'pale', 46, 23)
m.thing('veil', 3, 26, 'pale', 31, 11)
m.thing('veil', 3, 47, 'curtain', 122, 20)
m.thing('veil', 24, 68, 'curtain', 23, 24)

# ---- Ground: hard faults and veins of salt ----
m.seam([(0, 8), (20, 6), (44, 7)], 1.6, 'H')
m.seam([(82, 7), (104, 5), (127, 9)], 1.8, 'H')
m.seam([(0, 47), (24, 47.5), (50, 46.5)], 1.2, 'H')
m.seam([(78, 47), (100, 47.5), (127, 46)], 1.2, 'H')
m.seam([(0, 93), (127, 94)], 2.4, 'H')
m.seam([(88, 29.5), (98, 27.6), (106, 28)], .9, 'z')
m.seam([(121, 48.6), (127, 50)], 1.2, 'z')
m.seam([(0, 66), (3, 72), (2, 84)], 1.2, 'z')
m.seam([(86, 6), (100, 7.6), (112, 6.4)], 1, 'z')

# ---- The dig: all that people ever cut out of the salt ----
m.tunnel([(58, 0), (58, 5)], 1.9)
m.tunnel([(58, 5.7), (66, 5.9)], 2.2)
m.cave(70.5, 5.2, 5.2, 3.1)
m.box(54, 8, 24, 2, '#')
m.box(59, 4, 6, 1, '=')
m.seam([(52, 6), (57, 7.5)], 1.2, 'z')
m.cave(49.5, 5.6, 3, 1.7)
# They came upon a window, and light behind it, and left it alone.
m.box(70, 8, 4, 2, ' ')
m.thing('glass', 70, 8, 64, 6)
m.thing('light', 72, 9.6, 5, 14)
# And there they found out how the house works: a flower that opens for anybody who comes with a light, and with it a door.
m.box(74, 3, 4, 2, '#')
m.box(74, 5, 3, 2, '.')
m.box(74, 7, 4, 1, '#')
m.thing('iris', 72, 4, 'any', 13, 5)
m.thing('slab', 74.7, 6.5, 13, 1)
m.thing('start', 58, 4)
m.thing('tube', 67.3, 7, 'salt-arrive')
m.thing('tablet', 62.6, 7, 1)
m.thing('lantern', 68.5, 3.5, 3)
m.thing('tally', 49, 5.5, 19)
m.thing('cache', 75.9, 6.5, 30)
crystals(73, 3.4, 'white', 3, -24)
crystals(51.4, 5, 'white', 2, -14)

# ---- The crossing: open to the depth, and at its foot the organ ----
vault(52, 76, 11, 45, 1, 6, ' ')
m.box(70, 10, 4, 4, ' ')
m.box(52, 45, 25, 2, 'X')
for x in (59.9, 69.1):
    column(x, 13, 33)
m.thing('wall', 64.5, 45 - 200 / 32, 'landmark-a')
m.thing('pedals', 64.5, 44, 29)
m.box(53, 45, 3, 2, ',')                # not a ragged wall: the edge of that would lie on the glass like a heap
m.box(73, 45, 3, 2, ',')
m.thing('disc', 53, 45, 48)
m.thing('disc', 73, 45, 48)
m.thing('bubble', 64.5, 39.05, 29)
m.thing('heart', 64.5, 39.05)
m.thing('late', 64.5, 42, 25, 29)
m.thing('light', 64.5, 20, 5, 34)
m.thing('light', 64.5, 38, 5, 22)
m.thing('hang', 64.5, 14, 'hang-c')
crystals(55, 14, 'rose', 5, -44)

# A chapel behind glass, where two are at their singing.
vault(78, 86, 26, 32, 1, 3)
m.box(81, 26, 3, 1, ',')               # the light of the crossing shall not come round corners
m.box(77, 28, 1, 4, '.')
m.thing('pane', 77.2, 27.5, 7, 72)
m.thing('foe', 80.5, 30.5, 'singer', 0, 1)
m.thing('foe', 84.5, 30, 'singer', 0, 1)
m.thing('light', 82.5, 27.5, 2, 18)
m.thing('lancet', 82.5, 31, 34, 56)

# ---- The rose nave: the first lamp, and a flower by itself ----
# In the doorways to the crossing there is no wall behind him: a strip of bare rock against the light there would look like
# something that one can climb. That of the hall begins with a jamb of brick, or its edge would be ragged.
m.box(77, 40, 2, 5, ' ')
vault(79, 95, 33, 45, 2, 3)
m.box(79, 40, 1, 5, ',')
column(79.2, 36, 45)
m.box(79, 45, 45, 1, 'B')
m.thing('wall', 83.2, 38.6, 'arch')
m.thing('lamp', 83.2, 44, 0)
column(87.5, 36, 45)
door(96, 33, 45)
m.thing('iris', 91.8, 40.5, 1, 2)
m.thing('slab', 96.5, 44, 1, 1)
m.thing('late', 90, 43, 20, 1)
crystals(86, 35, 'lilac', 4, -36)

# ---- A light that stays when Wick goes ----
m.box(97, 34, 13, 11, ',')
door(110, 33, 45)
m.thing('iris', 103, 38.6, 'quick', 2, 2)
m.thing('slab', 110.5, 44, 2, 1)
m.thing('candle', 103, 44, 'again', 20, 44)
m.thing('late', 101, 43, 21, 2)
m.thing('cache', 98.6, 44, 20)

# ---- The buried light, and a crystal that sends it where somebody turns it ----
m.box(111, 34, 13, 11, '.')
m.box(121, 44, 3, 1, 'X')
m.thing('foe', 113, 44, 'salter')
m.thing('source', 122.4, 43.25, 7, 4)
m.thing('foe', 115.5, 43.25, 'turner', 3, 6)
m.thing('iris', 115.5, 36.4, 3, 7)
m.box(114, 31, 3, 3, '.')
m.thing('hatch', 115.5, 32.4, 3, 1)
m.thing('late', 113, 43, 22, 3)

# ---- The well: the light goes up in it, and on through its upper door ----
m.cave(116, 22, 7.4, 10.5)
m.box(109, 14, 14, 17, '.')
m.cave(116, 14, 7.5, 3.2)
m.box(118, 27, 5, 1, 'X')
m.box(109, 24, 4, 1, 'X')
m.box(119, 21, 4, 1, 'X')
m.box(109, 20, 6, 1, 'X')
m.thing('foe', 115.5, 18.625, 'turner', 6, 4)
m.thing('foe', 119, 15, 'prismspider')
m.thing('cache', 110.4, 23, 40)
# A window at its other side, with a flower behind it.
m.box(123, 17, 4, 4, '.')
m.thing('pane', 123.3, 17, 6, 32)
m.thing('slab', 123.5, 20, 9, 1)
m.thing('iris', 125.4, 18.625, 9, 7)
m.thing('cache', 125.4, 20, 60)
crystals(110, 30, 'lilac', 4, 36)
crystals(122, 30, 'teal', 4, 34)
crystals(118.6, 12.6, 'rose', 5, -40)
crystals(111, 13, 'lilac', 3, -30)

# ---- The triptych: three eyes, three colours, one chord ----
m.box(107, 15, 2, 5, '.')
vault(87, 106, 11, 24, 2, 4)
m.box(79, 24, 28, 1, 'B')
m.thing('wall', 96.5, 24 - 148 / 32, 'feature-a')
x0, y0 = 96.5 - 86 / 16, 24 - 148 / 16
m.thing('iris', x0 + 27 / 16, y0 + 62 / 16, 4, 2)
m.thing('iris', x0 + 86 / 16, y0 + 34 / 16, 5, 1)
m.thing('iris', x0 + 144 / 16, y0 + 62 / 16, 6, 7)
m.thing('candle', x0 + 27 / 16, 23, 'again', 16, 44)
column(88.4, 15, 24)
column(104.4, 15, 24)
m.thing('foe', 92, 17, 'singer')
m.thing('foe', 100, 16, 'singer')
m.thing('tablet', 102.6, 23, 0)
m.thing('late', 96, 20, 23, 5)
crystals(106.3, 23, 'lilac', 3, 34)
crystals(96.5, 14, 'rose', 5, -34)
door(86, 11, 24)
m.thing('slab', 86.5, 23, 4, 3)
# What the chord is for: a chapel between two doors that wear the same beads. The second one is clear, so that somebody who
# has got to the lever another way sees through it what he has not got.
vault(79, 85, 13, 24, 1, 3)
door(82, 13, 24)
m.thing('slab', 82.5, 23, 'clear', 4, 3)
m.thing('tally', 84.5, 22.4, 18)
m.thing('lancet', 84.5, 20.4, 34, 84)
m.box(77, 20, 2, 4, ' ')
for x in range(79, 82):                # the lever's chamber is lined with brick
    for y in range(13, 24):
        if m.at(x, y) == '.':
            m.put(x, y, ',')
# The lever opens the door beside it, and first of all, which is why the picture goes there, that of the west.
m.thing('door', 50.6, 17, 7, 1)
m.thing('door', 77.8, 23, 7, 1)
m.thing('lever', 80.4, 23, 7)

# ---- The white nave: its floor is a mirror ----
# The nave and what lies under its floor are together as high as a picture, not more: whoever hangs from the ceiling sees
# where his reflection stands.
MIRROR = 17.5                          # its middle; what is y above that is 2 * MIRROR - y below
m.box(50, 14, 2, 4, ' ')
vault(9, 49, 11, 18, 5, 1)
m.box(49, 14, 1, 4, ',')
for i, x in enumerate((13, 21.2, 29.4, 37.6, 45.8)):
    if i & 1:
        m.thing('lancet', x - 1.7, 16.2, 34, 80)
        m.thing('lancet', x + 1.7, 16.2, 34, 80)
    else:
        m.thing('wall', x, 13.7, 'arch')
for x in (17.2, 25.4, 33.6, 41.8, 49.8):
    column(x, 12, 17.25)
for x, salt, h in ((17.2, 'white', 18), (25.4, 'rose', 28), (33.6, 'lilac', 22), (41.8, 'white', 28)):
    crystals(x, 12.5, salt, 5, -h)
crystals(35.6, 17, 'white', 3, 17)
crystals(20, 17, 'rose', 3, 15)
m.thing('stamp', 27.4, 17, 'clutter-f')
# The mirror comes last, but the glass it lies in has to bear what stands on it.
m.thing('pane', 9, 17.25, 'mirror', 41 * 16, 12)
# The light is among the crystals that hang there: dark ones would look like thorns.
for x in (17.2, 25.4, 33.6, 41.8):
    m.thing('light', x, 14.2, 5, 20)
m.thing('tube', 48.6, 17, 'salt-tube-1')
m.thing('tablet', 10.6, 17, 5)
m.box(4, 11, 5, 25, '.')
m.box(1, 20, 2, 3, '.')
m.box(3, 20, 1, 3, '8')
m.thing('cache', 1.9, 22, 80)
# The other side: what is a ceiling above is a floor there. Who goes down the shaft
# sees a door, and what lies behind it. The row below the floor stays, for all that
# stands above.
for x in range(10, 50):
    for y in range(11, 16):
        if m.at(x, y) == '.':
            m.put(x, round(2 * MIRROR) - 1 - y, '.')
m.box(9, 18, 1, 8, 'X')
m.box(9, 20, 1, 4, ',')
# A step before that door, and a sill before the chest: whoever misses either wall of the shaft does not fall all the way.
m.put(8, 24, 'X')
m.put(4, 23, '#')
m.thing('mirror', 10, 9, 40, 136)
m.thing('cache', 47.4, 23.4, 35)
m.thing('door', 9.4, 23, 14, 1)
m.thing('plate', 13.1, 23.4, 14)
m.thing('heart', 22.9, 22.7)
m.thing('echo', 3, 8, 48, 37)
m.thing('frame', 0, MIRROR - 7.5, 51, 15)

# ---- The halls that answer: a plate, and two eyes ----
vault(4, 17, 28, 36, 1, 2)
m.box(4, 36, 30, 1, 'B')
m.thing('plate', 9.2, 35, 10)
door(18, 28, 36)
m.thing('slab', 18.5, 35, 10, 1)
m.thing('wall', 14, 36 - 104 / 32, 'arch')
m.thing('light', 9.2, 33, 5, 14)
crystals(5, 27, 'lilac', 3, -28)
vault(19, 32, 28, 36, 1, 2)
# They shut at once when their light goes: one alone cannot open both.
m.thing('iris', 20.6, 31.6, 'quick', 11, 4)
m.thing('iris', 31.4, 31.6, 'quick', 12, 1)
m.thing('late', 26, 33, 24, 12)
column(26, 29, 36)
m.thing('lancet', 23.2, 34.6, 34, 76)
m.thing('lancet', 28.8, 34.6, 34, 76)
crystals(26, 30, 'lilac', 5, -30)
crystals(26, 35, 'rose', 5, 24)
door(33, 28, 36)
m.thing('slab', 33.5, 35, 11, 2)

# ---- The stalls, and in a corner of them, behind bars, the second lamp ----
vault(34, 49, 27, 45, 1, 4)
m.box(50, 27, 2, 14, 'X')
m.box(4, 45, 46, 1, 'B')
m.box(34, 36, 3, 1, 'X')
m.thing('wall', 40, 45 - 106 / 32, 'feature-b')
for x, h in ((38.4, 74), (42.5, 96), (46.6, 74)):
    m.thing('lancet', x, 37, 38, h)
for x in (36, 44):
    m.thing('candle', x, 44, 'again', 16, 40)
m.box(45, 37, 5, 1, 'X')
m.box(45, 38, 1, 3, 'X')
m.box(46, 38, 4, 7, ',')               # not below its corner: there is the way in
m.box(49, 30, 1, 7, ',')               # nor round this one
m.thing('lamp', 47.9, 44, 1)
m.thing('light', 47.9, 41, 5, 9)
m.thing('brawl', 34, 27, 16, 20)       # into the ground, so that it begins for somebody who stands, too
m.thing('bars', 34.3, 35)
m.thing('bars', 33.5, 44)
m.thing('bars', 45.5, 44, 1)
# The cantors among them are the first who yield to one salt only, as the novice and the Choir do: no fire that finds its
# foe by itself wins this alone. Where a fight may ask for more, one of the last has two salts (2 + 8 * 3: strontium and
# sodium), and a singer comes with the censers (128); see MORE_TWIN in stratum6_foes.c and WAVE_BITES in thing.c.
for x, y, what, n, hue in ((41, 33, 'singer', 1, 0), (46, 35, 'cantor', 1, 1), (40, 44, 'salter', 1, 0),
                           (39.4, 30, 'censer', 2, 0), (44.6, 30, 'censer', 2, 0), (41, 44, 'salter', 2, 0), (42, 36, 'singer', 2, 128),
                           (38, 34, 'cantor', 3, 2 + 8 * 3), (46, 33, 'cantor', 3, 3), (42, 40, 'singer', 3, 0), (39, 44, 'salter', 3, 0)):
    m.thing('wave', x, y, what, n, hue)
# A door that opens for the echo.
m.thing('farewell', 36, 43, 14, 30)
m.box(50, 41, 2, 4, ',')
m.thing('slab', 51, 44, 30, 1)

# ---- The cloister: a way in, and the same way out ----
m.box(5, 40, 29, 5, '.')
for x in (10.5, 16.5, 22.5, 28.5):
    column(x, 40, 45)
for x in (7.5, 13.5, 19.5, 25.5, 31.5):
    m.thing('lancet', x, 43.8, 60, 56)
m.thing('cache', 8.4, 44, 45)
m.thing('tablet', 6, 44, 3)
m.thing('foe', 13.2, 44, 'horn', 60)         # what was sung there last is still in it

# ---- The violet nave: the crossing's foot, and the gate ----
vault(52, 76, 48, 64, 1, 4)
m.box(53, 46, 3, 6, '.')
m.box(73, 46, 3, 6, '.')
m.box(52, 64, 25, 2, 'X')
# (A doorway is as high as the gate that stands in it: whoever finds a gap above it needs no lamps.)
m.draw(59, 57, """
XXXXXXXXXXXX
XXXX,,,,XXXX
.,,,,,,,,,,.
.,,,,,,,,,,.
.,,,,,,,,,,.
.,,,,,,,,,,.
.,,,,,,,,,,.
XXXX,,,,XXXX
""")
m.box(63, 64, 4, 6, ',')
m.thing('gate', 60.6, 63, 0)
m.thing('gate', 69.4, 63, 0)
# Whoever comes back only for the Choir begins here, on the rim of the well between the gates: they stay shut for him.
m.thing('stand', 62, 63)
m.thing('light', 55, 52, 4, 26)
m.thing('light', 74, 52, 4, 26)
m.thing('hang', 57, 52, 'hang-d')
m.thing('hang', 72, 52, 'hang-d')
m.thing('lancet', 65, 56.4, 58, 112)
m.thing('lancet', 57.2, 60, 34, 116)
m.thing('lancet', 72.8, 60, 34, 116)
crystals(61, 56, 'lilac', 3, 30)
crystals(69, 56, 'rose', 3, 30)
crystals(65, 56, 'white', 5, 44)
crystals(52.8, 63, 'teal', 3, 40)
crystals(76.2, 63, 'lilac', 3, 40)
m.thing('blue', 57, 63, 'runs', 78, 0)
# It dives through a vein of salt in the floor when it is met again.
m.box(57, 64, 2, 3, '.')
m.thing('fill', 57, 64, 'salt', 32, 28)
m.thing('fill', 57, 65.75, 'dirt', 32, 4)
m.box(52, 66, 6, 3, '.')
m.box(57, 67, 2, 2, '.')
m.thing('blue', 53, 63, 'digs', 58, 1)
m.thing('tally', 53, 67.6, 20)
crystals(55.6, 68, 'lilac', 3, 20)

# ---- Violet, east: censers ----
m.box(77, 59, 2, 5, '.')
vault(79, 96, 50, 64, 2, 3)
m.box(79, 64, 18, 1, 'B')
for x, n in ((84, 5), (88, 8), (92, 5)):
    m.thing('foe', x, 54, 'censer', n)
column(87.5, 53, 64)
m.thing('tablet', 81, 63, 2)
for x in (83, 92.4):
    m.thing('lancet', x, 62, 40, 110)

# ---- Sulphur, in a pit ----
m.box(97, 55, 2, 4, '.')
m.cave(110, 58, 12.5, 8.6)
m.box(99, 60, 22, 7, '.')
m.box(97, 59, 5, 1, 'B')
m.box(98, 67, 24, 1, 'B')
m.thing('altar', 109, 66, 7)
m.thing('blue', 105, 66, 'runs', 109, 0)
m.thing('light', 109, 55, 7, 24)
m.thing('tube', 116.2, 66, 'salt-tube-2')    # not before the altar: there he has something else to read
m.box(118, 62, 1, 5, '.')
m.box(119, 62, 4, 9, '#')
m.box(119, 65, 3, 2, '.')
m.box(121, 65, 2, 7, '.')
m.box(120, 72, 4, 1, 'B')
m.thing('grille', 118.6, 62, 8, 80)
m.thing('bowl', 122, 71, 21, 7)
m.thing('late', 113, 64, 26, 21)
m.thing('slab', 97.5, 58, 'bowls', 21, 0)
m.thing('door', 100.5, 66, 21, 1)
m.box(98, 63, 2, 4, '.')
m.box(100, 63, 1, 4, ',')
m.box(97, 63, 2, 9, '.')
crystals(103, 66, 'lilac', 5, 60)
crystals(113.4, 66, 'teal', 5, 50)
crystals(109, 50, 'lilac', 7, -60)
crystals(118, 53, 'rose', 4, -40)
shards(109, 66, 'lilac', 9, 110)

# ---- Both ways at once ----
vault(81, 116, 69, 76, 4, 2)
m.box(81, 76, 36, 3, 'B')
m.thing('pane', 88.5, 76, 142, 6)
m.thing('pane', 99.6875, 76, 133, 6)
m.thing('cut', 91, 76.4, 240, 10)
m.thing('cut', 89.5, 76.4, 40, 26)
m.thing('cut', 105, 76.4, 40, 26)
m.thing('cut', 97.375, 76, 37, 7)
m.thing('grille', 97.375, 76, 37, 6)
m.thing('light', 98.5, 76.7, 7, 16)
m.thing('bowl', 90.75, 77.5, 22, 7)
m.thing('bowl', 106.25, 77.5, 23, 7)
for x in (89.25, 107.75):               # nothing stands beside the bars in the floor
    column(x, 70, 76)
for x in (84.6, 93.9, 103.1, 112.4):
    m.thing('lancet', x, 74.6, 62, 66)
m.thing('late', 98, 74, 27, 22)
m.thing('candle', 114, 75, 'again', 18, 44)
# The way back is up to the crossing, through the floor of its east door.
door(80, 69, 76)
m.box(78, 64, 2, 12, '.')
m.box(78, 76, 3, 1, 'B')
m.thing('hatch', 79, 64.4, 'bowls', 22, 2)
m.thing('door', 80.5, 75, 22, 2)
for x in (88, 92, 104, 108):
    m.thing('foe', x, 75, 'salter')

# ---- Violet, west: the harp ----
m.box(50, 59, 2, 5, '.')
vault(36, 49, 51, 64, 1, 4)
m.box(4, 64, 46, 1, 'B')
m.thing('wall', 42.8, 64 - 120 / 32, 'feature-c')
m.thing('foe', 42.8, 60.25, 'harp', 24)
m.thing('late', 45, 62, 28, 24)
m.thing('blue', 44, 63, 'runs', 38, 1)
door(35, 50, 64)
m.thing('slab', 35.5, 63, 24, 1)

# ---- The shrine of the wisps ----
vault(20, 34, 50, 64, 1, 4)
# Both at once, and neither stays open by itself.
m.thing('iris', 21.3, 61.1, 'quick', 25, 7)
m.thing('iris', 22.7, 61.1, 'quick', 26, 1)
m.thing('late', 21, 62, 29, 25)
m.thing('shrine', 27.5, 63, 5)
m.thing('wall', 33, 64 - 53 / 32, 'decor-g')
m.thing('wall', 27.5, 57.6, 'decor-b')
m.thing('hang', 27.5, 52, 'hang-b')
for x in (24.2, 30.8):
    m.thing('lancet', x, 61, 26, 110)
door(19, 50, 64)
m.thing('slab', 19.5, 63, 25, 2)

# ---- Down into the crypt ----
vault(4, 18, 49, 64, 1, 4)
m.thing('foe', 8, 54, 'singer')
m.thing('foe', 14.4, 54, 'censer', 4)
m.box(10, 64, 3, 5, '.')
for x in (8, 14.6):
    m.thing('lancet', x, 61.6, 48, 130)
column(11.3, 53, 64)
# Fire that creeps gets through below the bars.
m.thing('grille', 6, 60, 8, 64)
m.thing('bowl', 5, 63, 8, 7)
m.thing('late', 9, 62, 26, 8)
m.box(15, 64, 3, 1, '.')
m.box(15, 65, 3, 3, '.')
m.thing('hatch', 16.5, 64.4, 'bowls', 8, 1)
m.thing('cache', 16.4, 67, 60)

# ---- The crypt ----
vault(4, 22, 69, 81, 2, 3)
m.box(4, 81, 19, 1, 'B')
m.thing('brawl', 4, 69, 19, 14)
m.thing('bars', 23.5, 80)
# Here the one between the censers changes its salt after each song (64), and one with two comes to the spider's aid.
for x, y, what, n, hue in ((11.4, 80, 'salter', 1, 0), (15.6, 80, 'salter', 1, 0), (19, 80, 'salter', 1, 0), (18, 74, 'cantor', 1, 6),
                           (13, 73, 'cantor', 2, 5 + 64), (8, 71, 'censer', 2, 0), (18, 71, 'censer', 2, 0),
                           (12, 77, 'prismspider', 3, 0), (16.6, 80, 'salter', 3, 0), (19.6, 80, 'salter', 3, 0), (17, 74, 'cantor', 3, 1 + 8 * 4 + 128)):
    m.thing('wave', x, y, what, n, hue)
m.box(23, 77, 2, 4, ',')
for x in (11.4, 14, 18, 20.6):
    m.thing('wall', x, 81 - 41 / 32, 'decor-f')
for x in (6.4, 9, 17, 19.6):
    m.thing('wall', x, 77.3 - 41 / 32, 'decor-f')
m.thing('wall', 13, 75.4, 'decor-k')
m.thing('wall', 16.1, 80, 'decor-c')
for x in (5.6, 21.3):
    m.thing('candle', x, 80, 'again', 16, 36)

# ---- The novice's hall, and the third lamp ----
vault(25, 44, 70, 91, 1, 6)
m.box(24, 91, 26, 1, 'B')
m.thing('lancet', 33, 88, 72, 210)
for x in (27.4, 38.2):
    m.thing('lancet', x, 87.4, 48, 140)
m.thing('lancet', 42.4, 82.6, 32, 70)
m.thing('foe', 33, 82, 'novice', 28)
m.thing('candle', 37.2, 90, 'again', 16, 40)
m.thing('tablet', 27, 90, 4)
# The lamp's chamber, and the way up from it to the harp.
m.box(40, 84, 5, 3, 'X')
m.box(40, 87, 1, 4, ',')
m.box(41, 85, 6, 6, ',')
m.thing('slab', 40.5, 90, 28, 1)
m.thing('lamp', 43.4, 90, 2)
m.box(47, 64, 2, 27, ',')
m.thing('hatch', 48, 64.4, 28, 1)

# ---- The Choir: a hall that is open to the depth, and crystals to stand behind ----
vault(51, 78, 70, 91, 1, 5, ' ')
m.box(51, 72, 3, 5, '#')
m.box(76, 72, 2, 5, '#')
m.box(78, 72, 2, 4, ',')
m.box(78, 76, 1, 1, '#')
m.box(50, 91, 38, 2, 'X')
m.thing('arena', 51, 71, 28, 21.6)
m.thing('boss', 65, 80, 'choir')
for x, salt, h in ((54.4, 'teal', 54), (59.6, 'rose', 78), (70.4, 'lilac', 78), (75.6, 'white', 54)):
    m.thing('spire', x, 90, salt, h)
# In the corners behind them somebody can warm himself.
for x in (52.5, 77.6):
    m.thing('candle', x, 90, 'again', 16, 40)
m.box(79, 86, 9, 5, ',')
m.thing('gate', 81.5, 90, 1)

# ---- The hearth, and the way down ----
vault(88, 112, 79, 91, 2, 3)
m.box(87, 91, 38, 1, 'B')
m.thing('hearth', 97, 90)
m.thing('blue', 91, 90, 'stays')
m.thing('wall', 106, 91 - 104 / 32, 'arch')
m.thing('cache', 110.6, 90, 40)
m.box(113, 86, 2, 5, ',')
m.thing('gate', 114, 90, 2)
# Where the choir kept what it did not carry down; and one sees that it did go down.
m.box(115, 82, 8, 9, ',')
m.thing('wall', 116.4, 86.4, 'decor-e')
m.thing('wall', 118.9, 86.4, 'decor-l')
m.box(120, 91, 3, 3, '.')
m.thing('way', 121.5, 93.5, 7)

# ---- Small fires in the wall, where nothing else burns that somebody could warm himself at ----
for x, floor in ((112, 24), (89.75, 64), (17.6, 64), (56.1, 64)):   # the well, the violet nave, the last bars, before the Choir
    m.thing('wall', x, floor - 57 / 32, 'decor-f')
    m.thing('niche', x, floor - 57 / 32)
    m.thing('foe', x, floor - 57 / 32, 'chime', 25)
m.thing('niche', 9, 77.3 - 41 / 32)                                 # one of those in the crypt

# ---- Where the draught leads, one after the other (draught.h) ----
# To where he has to stand, not to what he does from there: that may be out of reach, and then the
# way would be the one through what is shut. A goal right below a flower is about that flower. The
# crystals that turn, and the triptych, are goals again whenever their flower is shut and still wanted
# (its signal + 32). With each goal goes what Marl says to somebody who asks what to do.
for goal in ((71.5, 8), (83.2, 44),                                          # the window, the first lamp
             (91.8, 42), (96.5, 44), (103, 40.4), (110.5, 44),              # two flowers, each with its door
             (114.6, 44, 0, 35), (115.5, 32.4), (114.2, 19, 0, 38),         # the crystals that turn
             (92.8, 20.4, 0, 36), (96.5, 18.2, 0, 37), (80.4, 23),          # the triptych, and the lever behind it
             (9.2, 35), (18.5, 35), (20.6, 33.4), (32.2, 35),               # the plate, the flowers for two
             (34, 27), (47.9, 44), (49.6, 44, 30), (64.5, 44),              # the stalls, the second lamp, the organ
             (109, 66), (116.6, 66, 21), (98.5, 75, 22), (98.5, 75, 23),    # sulphur, and where its fire creeps
             (44.6, 63, 24), (35.5, 63), (27.5, 63), (20.2, 63),            # the harp, the wisps, and their door
             (4, 69), (35, 90, 28), (43.4, 90), (80, 90),                   # the crypt, the novice, the Choir
             (97, 90), (121.5, 92.5)):                                      # the hearth, and on
    m.thing('goal', *goal)
m.advice(
    'The dig ends on the right, at a window in the floor. They left it alone. Step on it: it does not bear anybody.',
    'Down through the great hall. The first lamp stands at its foot, in the room to the right of the organ.',
    'A flower of stone hangs beyond the lamp. It opens in red light. Take red fire, and stand below it.',
    'The door on the right opens with the flower, and shuts soon after your light is gone. Stand below in red. Then go.',
    'The next flower shuts the moment your light goes. A candle burns on without you. Light the one below it red.',
    'The door on the right stays open only as long as the flower does. The candle holds it for five seconds, if it burns red.',
    'Old light shines in here, and falls on a crystal in a ring. Turn it until the light meets the flower above.',
    'The light has opened the lid in the ceiling. Climb the wall, run along the ceiling, and go up through it.',
    'At the top of the well hangs one more crystal. Turn it until its light goes left, into the next hall.',
    'Left of the well hang three flowers, and the door wants all at once. Light the candle below the left one red.',
    'The green one is high up in the middle. While the candle burns red take green fire, and leap right below it.',
    'Both doors on the left are open. Pull the lever behind them: it opens the gates on both sides of the great hall.',
    'Through the high gate west of the great hall, along the white nave, and down at its end. Stand on the plate there.',
    'The door is open only while somebody stands on the plate. Stand there a while, then go: your echo takes your place.',
    'Two flowers, and the door wants both at once. Burn violet, and wait below the left one for three seconds.',
    'One of you for each flower, and you are two. Three seconds below the left one, in violet. Then right, in green.',
    'The singers\' stalls let nobody out before they are silent. It is a long time since they had a listener.',
    'The stalls are silent, and the bars in the corner on the right are gone. The second lamp stands behind them.',
    'Somebody has gone out by the door on the right, and has left it open.',
    'The organ lacks one voice, that of the pedal that beats. It breaks the glass in the floor. There is the way down.',
    'Down through the broken glass, then east, past the swinging censers. In a pit lies the last salt. Take it.',
    'A bowl lies behind the golden bars, at the right end of the pit. Blue fire creeps below them: stand close, and spit.',
    'The door in the pit is open, and further down lie two bowls under a glass floor. Stand on its grating, and spit down.',
    'One of the bowls burns, and the door waits for both. Blue fire runs both ways: once more, and no crab on the grating.',
    'West of the great gates a harp plays. Its notes hang above it in a row. Spit each back in its colour, from the left.',
    'The harp is content, and the door to its left is open.',
    'In the next room stands a shrine. Touch it. It gives you wisps, three sparks that keep the colour they were lit in.',
    'Two flowers, blue and green, and you have one fire. Light the wisps green. Then take blue, and stand below them.',
    'Down the shaft on the far left lies the crypt. It lets nobody out before it is silent. The candles in it warm you.',
    'In the tall hall right of the crypt a novice sings alone. It was to mind the lamp until the others came back.',
    'The novice is silent, and the door on the right is open. The third lamp stands behind it.',
    'Up the shaft by the lamp, and down between the great gates. The seven of the Choir still sing there, for nobody.',
    'The hearth is to the right of the Choir\'s hall, and it is cold. Stand in it until it has taken your fire.',
    'At the far right, past the hearth, a shaft goes down to the last. That was six. Keep your light close.')

# ---- Halls that are pictures ----
stage(57, 32, 72, 47.9)            # the organ, and room for words below its pedals
stage(85.6, 10.2, 105.6, 24.4)     # the triptych, and the door behind it
stage(9, 10, 18, 25)               # the plate below the white nave, the door before it, and what lies behind
stage(109, 11, 123.6, 32)          # the well
stage(110, 32, 124, 46.2)          # the buried light
stage(4, 27, 18, 39)               # the plate
stage(19, 27, 33, 39)              # and two flowers
stage(34, 27.4, 50.5, 45.3)        # the stalls
stage(93, 68.4, 104, 76.6)         # both bowls
stage(36, 50.4, 49.6, 64.4)        # the harp
stage(20, 50.4, 35, 64.4)          # the shrine
stage(4, 50.4, 19, 64.4)           # the last bars
stage(4, 68.6, 23.8, 84.2)         # the crypt
stage(25, 77.6, 45, 91.2)          # the novice

# ---- What Wick is told when he looks at what hangs and stands about ----
m.say('decor-b', 'A rose of coloured salt. It took a winter, and they had one to spare.')
m.say('decor-c', 'Five candles. Whoever came to sing brought one, and nobody took theirs home.')
m.say('decor-e', 'A staff to beat the time with. In front of it the floor has a hollow.')
m.say('decor-f', 'A splinter, kept like a saint. Below it: he was a digger, and he hummed.',
      'One splinter for everybody who sang here. The small ones are for the children.')
m.say('decor-g', 'It was held up when everybody had stopped singing. They say that this was the best part.')
m.say('decor-k', 'The psalms of the last mass. The organist had ten pedals, and read them one by one, from the left.')
m.say('decor-l', 'A viol without a bow. One had to hum to it.')
m.say('hang-b', 'Beads on threads, to see whether the air moves. It does. It is singing.')
m.say('hang-c', 'A lamp of rose glass, for the evenings. They could not tell any more when it was evening.')
m.say('hang-d', 'The banner for the feast of salt. It has been washed too often, and that is why it is this pink.',
      'The other banner. The two carriers were married, and always argued about the pace.')
m.say('feature-a', 'Nobody carved this. They only dug away the rest.')
m.say('feature-b', 'Five seats. The diggers sang in their boots, and nobody minded.')
m.say('feature-c', 'A harp that is taller than anybody who played it. It took two people, and one of them had to stand.')
m.say('landmark-a', 'The organ. It took eleven of them to give it breath. By now it has found some of its own.')
m.say('clutter-f', 'A bowl of crystals, for whoever wants to take one. Nobody ever did.')

# ---- What everything says that is part of a riddle, to whoever looks at it (sight.h) ----
# These of the kinds above by themselves, the others where he stands before them. What takes no fire
# says the same to whoever spits at it (stratum6.h).
m.say('candle', 'A candle. Whoever left last was to blow them all out. On the last evening nobody wanted to be that.')
m.say('glass', 'A window in the floor, and light below it. It was cleaned every Saturday, on one\'s knees.')
m.say('disc', 'Glass in the floor, and a hall far below. The children used to lie on it and wave.')
m.say('bubble', 'Something warm, in a ball of crystal, in the middle of the rose. Whoever put it there took the ladder along.')
m.say('harp', 'A harp that plays by itself. It used to have company.')
# The altar of the hall where the choir sang.
m.thing('spot', 65, 87.5, 'after', 110, 50)
m.say('after', 'Scratched into the altar, very small: verse three is for whoever comes after.')
for x, y, what in ((72, 6, 'any'), (91.8, 42, 'red'), (103, 42, 'red'), (117.6, 41, 'old'), (125.4, 19, 'old'),   # the flowers
                   (92.8, 21, 'red'), (96.5, 21, 'green'), (100.1, 21, 'old'),
                   (20.6, 33, 'violet'), (31.4, 33, 'green'), (21.3, 62, 'blue'), (22.7, 62, 'green')):
    m.thing('spot', x, y, 'flower-' + what)
m.say('flower-any', 'A flower of stone. They come up wherever somebody has sung for long enough.')
m.say('flower-red', 'A flower of stone, red at heart. There was one like it on the banner of the diggers.')
m.say('flower-green', 'A flower of stone, green at heart. It is said to be the one that sleeps most soundly.')
m.say('flower-violet', 'A flower of stone, violet at heart. The children called it Auntie, and always greeted it.')
m.say('flower-blue', 'A flower of stone, blue at heart. No bee has ever found it.')
m.say('flower-old', 'A flower of stone, as blue at heart as the old light. The two have known each other for very long.')
m.thing('spot', 64.5, 43, 'keys', 160, 40)
m.say('keys', 'Ten pedals, worn hollow. The organist weighed as much as twelve of you, and played in felt shoes.')
m.thing('spot', 121.5, 43, 'lotus', 44, 60)
m.say('lotus', 'A lotus of old light. It was here before the cathedral, and they built all of it around it.')
m.thing('spot', 9.2, 34, 'step', 46, 40)
m.say('step', 'A plate. Two pairs of boots have worn it down, one beside the other.')
m.thing('spot', 29.5, 16, 'floor', 41 * 16, 40)
m.say('floor', 'A mirror for a floor. Whoever came in here took off their boots first.')
for x, y, w in ((77.2, 30, 28), (122.6, 18.4, 28), (92.9, 75, 142), (103.9, 75, 133)):
    m.thing('spot', x, y, 'crystal', w, 76)
m.say('crystal', 'Clear crystal. Somebody has breathed on it, and drawn a face.')
m.thing('spot', 98.5, 75, 'grating')
m.say('grating', 'A golden grating. It is only leaf. They had one good year.')
for x, y in ((117.4, 65), (7.4, 62)):
    m.thing('spot', x, y, 'gold')
m.say('gold', 'Golden bars, from the one good year.')

# ---- What doors say that something else opens than flowers ----
m.say('slab-10', 'Shut. The salt is worn here, at the height of a shoulder.')
m.say('slab-21', 'It has shut behind you, without a sound.')
m.say('slab-24', 'Shut. Somebody has leant an ear against it so often that it shines.')
m.say('slab-28', 'Shut. Behind it a lamp hums to itself.')
m.say('slab-30', 'Shut, and without a bead.')
m.say('hatch-8', 'Shut. It smells of cold wax.')
m.say('hatch-22', 'Shut. Cold air comes up around its edge.')
m.say('hatch-28', 'Shut. Below it somebody sings, always the same verse.')
m.say('door-14', 'Shut. It has no handle on this side.')

m.save(6)
