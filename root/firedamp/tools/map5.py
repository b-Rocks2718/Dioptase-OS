#!/usr/bin/env python3
"""The Slag Foundry. In its middle is a well, down which a ladle has been pouring for years. Three lines leave the well
and come back to it further down: the sorting line on the right, the press line on the left, the quench walk on the
right below them. Each has a lamp at its far end. From each lamp a pipe runs all the way back to the well and down to
the gate at its foot, and when the lamp burns, metal runs in it, and the belt of that line carries one home. Below all
of that lie the Foreman's hall and the hearth.
"""
from mapkit import Map

m = Map('The Slag Foundry', 128, 96, fill='H', seed=5)

# Signals. BOTH and those of the lamps are sent by stratum5.c: when the door of the quench walk has been opened, and
# when the metal has come to the gate.
EYE, GALLERY, SORTED, RELAY, STAND, DIE, PRESSED, POST, TREAD, POUR, KEY, WALKED, VALVE, BOTH = 1, 2, 3, 4, 5, 7, 8, 9, 10, 11, 12, 16, 17, 18
SHORT = 19                                       # from there as well: the lever beside the last lamp is of use
DIE_BOSS, LADLE_BOSS, LINE = 20, 21, 41
# The plates of data/all.fig, by what they show; one of them for each line, from its lamp to the gate.
FISH, MOON, STAR, ANCHOR, CUP, LEAF, SPOON = 2, 4, 5, 6, 7, 8, 12
OWN = (10, 11, 9)                                 # the hand, the wheel, the bird


def room(left, top, right, floor, wall=','):
    """Carve an inclusive row of bays ending just above a dressed floor."""
    m.box(left, top, right - left, floor - top, wall)
    m.box(left, floor, right - left, 1, 'B')


def lamp(x, y, hue, reach=20):
    """Put a coloured work light above a landing."""
    m.thing('light', x, y, hue, reach)


def line(n, *spots):
    """Hang the plate of a line wherever it is to be seen."""
    for x, y in spots:
        m.thing('sign', x, y, LINE + n, OWN[n])


# ---- The well of the Last Pour ----

m.box(49, 5, 22, 64, 'B')
m.box(51, 6, 18, 61, ' ')
m.thing('frame', 50, 6, 20, 63)
# The ladle stands on the upper deck; what runs over leaves through the deck, and falls all the way down.
m.box(51, 19, 16, 1, '-')
m.box(51, 36, 11, 1, 'M')
m.box(65, 36, 4, 1, 'M')
m.box(51, 53, 5, 1, '-')
m.box(66, 60, 3, 1, '-')
m.box(60, 67, 7, 3, 'M')
m.box(61, 67, 5, 2, 'l')
m.thing('wall', 59.2, 14.5, 'landmark-a')
m.thing('pour', 63.5, 14.2, 3)
m.thing('pour', 63.5, 20.7, 47)
m.thing('tube', 53, 18.5, 'slag-tube-1')
lamp(59.5, 13, 0, 33)
lamp(56, 33.5, 1, 20)
lamp(53, 50.5, 3, 18)
lamp(67.5, 57, 3, 18)
lamp(57, 63.5, 0, 24)
# Its doors: the plates over them say which line that is, and those at the gate which of them are done.
for y in (14, 31, 48):
    m.box(49, y, 2, 5, ',')
for y in (14, 31, 55, 62):
    m.box(69, y, 2, 5, ',')
line(0, (70, 13), (70, 30), (68.4, 64))
line(1, (50, 30), (50, 47), (68.4, 65.4))
line(2, (70, 54), (68.4, 62.6))
m.thing('coil', 54, 35.5, RELAY)
m.thing('door', 49.5, 35.5, RELAY, 1)

# ---- Where he falls in: a shallow bath of hot metal, and how it feels ----

room(5, 9, 25, 18, ';')
m.box(12, 2, 5, 8, ' ')
m.box(11, 18, 8, 2, 'M')
m.box(12, 18, 6, 1, ';')
m.box(13, 18, 3, 1, 'l')
m.thing('start', 14.5, 17.6)
m.free(15, 17.6)
m.thing('tube', 21.5, 17.5, 'slag-arrive')
m.thing('wall', 8, 13.5, 'window')
m.thing('wall', 24.6, 14.9, 'decor-c')
lamp(15, 15, 0, 22)
lamp(21.5, 14, 3, 16)
# The gallery reminds him of what fire can do: it burns, it makes kettles burst, and green fire runs along iron.
room(25, 12, 49, 19, ';')
m.thing('tablet', 27.5, 18.5, 0)
m.thing('foe', 33.5, 18.5, 'kettle')
m.thing('hint', 30, 18.5, 21)
m.box(38, 12, 1, 7, 'W')
m.thing('cache', 41, 18.5, 25)
m.box(40, 19, 9, 1, 'M')
m.thing('coil', 43.5, 18.5, GALLERY)
m.thing('hint', 42, 18.5, 23)
m.box(46, 12, 3, 2, 'B')
m.thing('door', 47.5, 18.5, GALLERY, 1)
m.thing('wall', 35, 15, 'window')
lamp(35.5, 14.5, 3, 20)
lamp(43.5, 14.5, 1, 18)
# The upper auction loft is visible only through a broken sign over the gallery.
room(33, 7, 46, 12)
m.box(30, 8, 4, 5, ',')
m.box(29, 12, 5, 4, ',')
m.box(29, 16, 5, 1, '-')
m.thing('wall', 32, 10.9, 'breach')
m.thing('wall', 38.4, 9.5, 'decor-l')
m.thing('tally', 44, 11.7, 14)
m.thing('cache', 45, 11.5, 45)
lamp(44.5, 9.4, 3, 14)

# ---- The sorting line ----

# The assay office. White fire goes through the iron in front of the eye over the door.
room(71, 10, 84, 19, ';')
m.box(84, 10, 2, 9, 'X')
m.box(84, 19, 2, 1, 'B')
m.box(84, 15, 2, 4, ';')
m.box(82, 11, 2, 2, 'M')
m.thing('altar', 75.5, 18.5, 5)
m.thing('tube', 79, 18.5, 'slag-tube-2')
m.thing('hint', 78.5, 18.4, 22)
m.thing('foe', 83, 12, 'white', EYE)
m.thing('sign', 80.6, 12, EYE, MOON)
m.thing('door', 84.8, 18.5, EYE, 1)
m.thing('wall', 77, 13.5, 'window')
m.thing('wall', 72.7, 15.6, 'decor-h')
lamp(75.5, 14.5, 5, 20)
lamp(81.5, 15.5, 5, 14)
# The first warden has a pit to himself, with a bench across it to get behind him.
room(86, 13, 98, 27)
m.box(86, 19, 4, 1, '-')
m.box(92, 22, 4, 1, '-')
m.box(94, 27, 2, 1, 'l')
m.box(93, 28, 4, 1, 'M')
m.thing('tablet', 87.6, 18.5, 3)
m.free(88, 18.4)
m.thing('foe', 92, 26.6, 'warden')
m.thing('furnace', 95, 26.6)
m.thing('wall', 92, 17, 'arch')
lamp(88, 16, 3, 18)
lamp(95, 25, 0, 16)
# The sorting hall is one picture, once he is well inside: from its threshold one still sees who follows him.
room(99, 13, 119, 27, ';')
m.box(98, 22, 1, 5, ';')
m.box(98, 27, 1, 1, 'B')
m.box(119, 22, 1, 5, ';')
m.box(119, 27, 1, 1, 'B')
m.thing('frame', 101, 13, 16, 15)
m.thing('brawl', 99, 13, 20, 14)
m.thing('bars', 98.5, 26.5)
m.thing('bars', 119.5, 26.5, 1)
m.box(102, 22, 4, 1, '-')
m.box(112, 22, 4, 1, '-')
for x, y, who, wave in ((107, 26.4, 'kettle', 1), (113, 26.4, 'kettle', 1), (113, 26.4, 'warden', 2), (108, 26.4, 'kettle', 2), (110, 26.4, 'press', 3)):
    m.thing('wave', x, y, who, wave)
m.thing('furnace', 101, 26.6)
m.thing('wall', 109, 18.5, 'feature-c')
lamp(103.5, 19, 1, 22)
lamp(114, 19, 3, 22)
# The lamp, and a warm stone in the loft over it.
room(120, 18, 127, 27)
m.thing('lamp', 122.8, 26.6, 0)
line(0, (121, 22))
m.box(125, 12, 2, 6, ',')
room(116, 7, 127, 12)
m.box(125, 12, 2, 1, ',')
m.thing('heart', 118, 11.5)
m.thing('cache', 121, 11.5, 30)
m.thing('wall', 121, 9.5, 'slit')
lamp(122.8, 21, 0, 23)
lamp(119, 9.5, 2, 18)
# Under the line a belt runs back to the well.
room(71, 31, 127, 36)
m.box(125, 27, 2, 4, ',')
m.thing('belt', 74, 35.5, 'left', 50, LINE)
m.thing('foe', 108, 31.3, 'snuffer')
m.thing('foe', 90, 35.5, 'kettle')
m.thing('lever', 73.5, 35.5, SORTED)
m.thing('door', 70, 35.5, SORTED, 1)
for x in (82, 98, 114):
    m.thing('wall', x, 33.6, 'window')
m.thing('wall', 90, 33.4, 'decor-b')
lamp(74, 33, 3, 17)
lamp(90, 33, 6, 16)
lamp(106, 33, 3, 16)
lamp(121, 33, 6, 17)

# ---- The press line ----

# The relay loft: a fire that stays, and the first thing that asks for one.
room(31, 29, 49, 36, ';')
m.thing('shrine', 44.5, 35.5, 4)
m.thing('hint', 40.5, 35.6, 26)
m.thing('foe', 37.5, 35.5, 'trivet', STAND)
m.thing('sign', 37.5, 32.3, STAND, ANCHOR)
m.box(30, 31, 1, 5, ';')
m.box(30, 36, 1, 1, 'B')
m.thing('door', 30.5, 35.5, STAND, 1)
lamp(44.5, 31.5, 0, 18)
lamp(37.5, 33.5, 3, 14)
# The press hall is one picture, too: the die comes down once for each pull at one of its levers.
room(9, 30, 29, 44, ';')
m.box(29, 31, 1, 5, ';')
m.box(29, 36, 1, 1, 'B')
m.thing('frame', 11, 30, 16, 15)
m.thing('brawl', 9, 30, 20, 14)
m.thing('bars', 29.5, 35.5)
m.thing('bars', 8.5, 43.5, 1)
for x, y, who, wave in ((13, 43.5, 'kettle', 1), (24, 43.5, 'kettle', 1), (13, 43.5, 'warden', 2), (25, 31.3, 'snuffer', 2), (12, 43.5, 'press', 3), (24, 43.5, 'kettle', 3)):
    m.thing('wave', x, y, who, wave)
m.thing('ram', 18.5, 43.5, DIE, 76)
m.thing('sign', 18.5, 37.2, DIE, SPOON)
# The levers stand clear of the painted press, and a pipe leads from each of them to its head.
m.thing('lever', 25, 43.5, DIE, 1)
m.thing('lever', 12.2, 43.5, DIE, 1)
for branch, corners in ((0, ((25, 43.6), (25, 36), (23.6, 36))), (1, ((12.2, 43.6), (12.2, 36), (13.4, 36)))):
    for x, y in corners:
        m.thing('pipe', x, y, DIE, branch)
m.thing('furnace', 11, 43.6)
m.thing('wall', 18.5, 39.1, 'feature-a')
lamp(12.2, 39.4, 3, 20)
lamp(25, 39.4, 3, 20)
# Una left a tag over the casing of the press.
room(11, 23, 22, 28, ',')
m.box(18, 28, 3, 2, ',')
m.thing('wall', 19.5, 29.2, 'breach')
m.thing('wall', 16, 25.5, 'decor-c')
m.thing('tally', 13, 27.7, 16)
lamp(13.7, 25, 6, 16)
# The lamp, and the way down to the spare bench.
room(3, 37, 8, 44)
m.box(8, 39, 1, 5, ',')
m.box(8, 44, 1, 1, 'B')
m.thing('lamp', 6.4, 43.5, 1)
line(1, (4.6, 40.5))
m.box(3, 44, 2, 2, ',')
lamp(5.5, 39.5, 0, 20)
room(3, 46, 49, 53)
m.thing('tablet', 8, 52.6, 4)
m.thing('foe', 18, 52.4, 'warden')
m.box(12, 53, 2, 1, 'l')
m.box(11, 54, 4, 1, 'M')
m.thing('furnace', 13, 52.6)
m.thing('cache', 26, 52.6, 40)
m.thing('foe', 29, 52.5, 'kettle')
m.thing('foe', 40, 46.5, 'snuffer')
m.thing('belt', 19, 52.5, 'right', 14, LINE + 1)
m.thing('belt', 36, 52.5, 'right', 9, LINE + 1)
m.thing('lever', 45.5, 52.5, PRESSED)
m.thing('door', 49.5, 52.5, PRESSED, 1)
m.thing('wall', 9, 50.8, 'decor-i')
m.thing('wall', 24, 49.6, 'window')
m.thing('wall', 41, 49.6, 'window')
m.thing('wall', 34.5, 48.1, 'hang-b')            # over the pane: here they let things down
lamp(8, 49, 3, 16)
lamp(29, 49, 6, 16)
lamp(45, 49, 3, 16)
# The shelter under a pane in the floor. The tea tins are still there.
room(33, 56, 46, 61, ';')
m.box(33, 53, 3, 3, ',')
m.box(33, 53, 3, 1, 'G')
m.thing('pane', 33, 53, 3)
m.thing('tally', 43, 60.7, 15)
m.thing('cache', 40, 60.6, 55)
m.thing('wall', 41, 58.4, 'decor-i')
m.thing('wall', 36.6, 58.3, 'decor-h')
lamp(35, 58, 3, 17)
lamp(34.5, 54.4, 3, 15)

# ---- The quench walk ----

# The door wants two at once: a fire that stays, and somebody on the tread.
room(71, 54, 86, 60)
m.box(78, 54, 1, 1, 'B')
m.thing('foe', 73, 59.5, 'trivet', POST)
m.thing('sign', 73, 56.3, POST, STAR)
m.thing('tread', 76, 59.5, TREAD, BOTH)
m.thing('sign', 76, 56.3, TREAD, LEAF)
m.thing('door', 78.5, 59.5, POST, 2)
m.thing('hint', 74.5, 59.4, 28)
m.box(79, 60, 7, 1, 'M')
m.thing('tablet', 80.7, 59.5, 1)
m.thing('coil', 83.5, 59.5, POUR)
m.thing('belt', 71, 59.5, 'left', 14, LINE + 2)
lamp(74.5, 56, 3, 18)
lamp(83, 56, 1, 16)
# The mould of the great key. Its shank is one bay wide and its shoulders three.
room(86, 38, 98, 57, ';')
m.box(86, 57, 5, 3, 'M')
m.box(94, 57, 4, 3, 'M')
m.box(91, 57, 3, 2, ';')
m.box(91, 59, 3, 1, 'M')
m.box(92, 59, 1, 1, ';')
m.box(86, 60, 12, 1, 'B')
m.box(85, 54, 1, 3, ',')
m.thing('cast', 92.5, 59.5, KEY, POUR)
m.thing('lever', 88.5, 56.5, VALVE, 1)
m.thing('sign', 96.4, 53.9, VALVE, CUP)
m.thing('hint', 91, 55.5, 30)
m.thing('wall', 92.5, 50.9, 'hang-d')
m.thing('wall', 89.4, 51.5, 'decor-l')
m.thing('wall', 92, 43.6, 'feature-b')
lamp(92.5, 52, 0, 26)
lamp(96, 41, 3, 18)
m.box(98, 52, 1, 5, ';')
m.box(98, 57, 1, 1, 'B')
m.thing('door', 98.5, 56.5, KEY, 1)
room(99, 51, 108, 57, ';')
m.thing('gift', 102, 56.6, 3)
lamp(102, 53, 6, 22)
# Under its floorboards Fitch's tag lies in a warm side pit.
room(90, 63, 106, 69, ',')
m.box(104, 57, 2, 7, ',')
m.box(104, 57, 2, 1, 'W')
m.box(94, 69, 4, 1, 'l')
m.box(93, 70, 6, 1, 'M')
m.thing('tally', 91.5, 68.7, 17)
m.thing('heart', 101, 68.7)
m.thing('cache', 92.6, 66, 70)
m.thing('wall', 94.9, 65.7, 'decor-k')
lamp(100, 66, 6, 17)
# Two flues with spikes on their walls. Under the first there is a bath, and the air over it carries a sail; under the
# second there is a stand, and nothing burns yet.
m.box(108, 44, 8, 21, ',')
m.box(108, 65, 8, 1, 'l')
m.box(107, 66, 10, 1, 'M')
m.box(116, 44, 1, 3, ';')
m.box(117, 44, 2, 10, ';')
m.box(119, 50, 1, 4, ';')
m.box(120, 37, 7, 17, ',')
m.box(117, 54, 10, 1, 'M')
m.box(108, 44, 1, 7, '^')
m.box(115, 48, 1, 14, '^')
m.box(120, 44, 1, 6, '^')
m.box(126, 38, 1, 12, '^')
m.thing('draft', 109, 44, 6, 21)
m.thing('draft', 121, 37, 5, 17)
m.thing('hint', 106.5, 56.5, 31)
m.thing('hint', 121.5, 53.5, 32)
m.thing('foe', 123.5, 53.5, 'trivet')
lamp(112, 60.5, 0, 23)
lamp(112, 50, 0, 17)
lamp(117.5, 47, 3, 14)
lamp(123, 41, 6, 18)
lamp(118, 52, 3, 12)
lamp(123.5, 47, 6, 20)
# The lamp, and the way back along the pipe.
room(106, 37, 120, 43)
m.thing('lamp', 112, 42.5, 2)
line(2, (109.8, 39.6))
m.thing('cache', 108, 42.6, 45)
room(99, 38, 106, 43)
m.thing('lever', 102, 42.5, WALKED)
m.box(98, 39, 1, 4, ';')
m.thing('door', 98.5, 42.5, WALKED, 1)
lamp(112, 39, 0, 22)
lamp(102, 40, 3, 16)

# ---- The metal, on its way from the lamps to the gate ----

for n, corners in enumerate((
        ((122.8, 23), (122.8, 19), (126.3, 19), (126.3, 31.7), (66.6, 31.7), (66.6, 64), (69, 64)),
        ((6.4, 40), (6.4, 37.7), (3.6, 37.7), (3.6, 46.7), (52, 46.7), (52, 65.4), (69, 65.4)),
        ((112, 39.6), (112, 38.5), (86.7, 38.5), (86.7, 54.6), (68.2, 54.6), (68.2, 62.6), (69, 62.6)))):
    for x, y in corners:
        m.thing('pipe', x, y, n)

# ---- The gate, and a narrow freight stair to the Foreman's floor ----

room(71, 62, 87, 67)
m.box(69, 62, 3, 5, ',')
m.thing('gate', 70.5, 66.5, 0)
m.thing('tablet', 75, 66.5, 2)
m.thing('wall', 80, 64.3, 'decor-g')
m.box(82, 67, 5, 22, ',')
m.box(83, 71, 4, 1, '-')
m.box(82, 77, 3, 1, '-')
lamp(75, 64, 2, 18)

# The hall. The two baths let Wick recover under a hammer or below a claw.
room(43, 73, 83, 90, ' ')
m.box(41, 73, 5, 12, 'M')
m.box(81, 73, 3, 12, 'M')
m.box(40, 85, 48, 5, ',')
m.box(46, 85, 35, 5, ' ')
m.box(46, 90, 35, 1, 'r')
for x in (48, 75):
    m.box(x, 90, 3, 1, ' ')
    m.box(x, 91, 3, 3, 'l')
    m.box(x, 94, 3, 1, 'M')
m.box(45, 81, 10, 1, '-')
m.box(73, 81, 8, 1, '-')
m.thing('arena', 43, 74, 41, 18)
m.thing('gate', 82.6, 89.5, 3)
m.thing('gate', 43.5, 89.5, 1)
m.thing('boss', 64, 89.5, 'foreman')
# Two machines can fell him, one at each end. Their plates are on them, and pipes lead there from the levers.
m.thing('lever', 53.5, 89.5, DIE_BOSS, 1)
m.thing('ram', 60, 89.5, DIE_BOSS, 190)
m.thing('sign', 60, 75.2, DIE_BOSS, SPOON)
m.thing('lever', 79.8, 89.5, LADLE_BOSS, 1)
m.thing('ladlerail', 77, 77, LADLE_BOSS, 13)
m.thing('sign', 73.5, 75.2, LADLE_BOSS, FISH)
m.thing('belt', 64, 89.5, 'left', 11, LADLE_BOSS)
for signal, corners in ((DIE_BOSS, ((53.5, 89.6), (53.5, 78.6), (58, 78.6))), (LADLE_BOSS, ((79.8, 89.6), (79.8, 78.6), (78.3, 78.6)))):
    for x, y in corners:
        m.thing('pipe', x, y, signal)
m.thing('wall', 60.8, 84.7, 'feature-a')
m.thing('wall', 56.4, 78.9, 'arch')
m.thing('wall', 72.2, 79.1, 'arch')
m.thing('wall', 63.8, 76.6, 'decor-a')
lamp(50, 86.2, 0, 16)
lamp(76.5, 86.2, 0, 16)

# The hearth is small. Somebody put a chair by the window before leaving.
room(17, 79, 41, 90, ',')
room(10, 85, 18, 90)
m.box(10, 90, 4, 4, '.')
m.box(19, 84, 3, 1, '-')
m.thing('tablet', 37, 89.6, 5)
m.thing('hearth', 28, 89.5)
m.thing('gate', 16.5, 89.5, 2)
m.thing('way', 11.8, 93.5, 6)
m.thing('wall', 24, 83, 'arch')
m.thing('wall', 33.9, 83, 'window')
m.thing('wall', 20.5, 88.2, 'decor-f')
m.thing('stamp', 20.3, 89.5, 'clutter-g')
lamp(22, 87.5, 3, 20)

for x, top, floor in ((45, 75, 81), (79, 75, 81), (19, 79, 84), (36, 79, 89)):
    m.pillar(x, top, floor)

# Where the draught leads, one after the other (draught.h); with a number: until that signal is on; with 0 and a number:
# for as long as it is.
# Beside the corner of a brawl it is about that.
for goal in ((43.5, 18.5, GALLERY), (75.5, 18.5), (83, 14.4, EYE), (101.4, 13.9), (122.8, 26.6), (73.5, 35.5, SORTED), (54, 35.5), (44.5, 35.5),
             (37.5, 35.5, STAND), (11.4, 30.9), (6.4, 43.5), (45.5, 52.5), (74.5, 59.5, BOTH), (83.5, 59.5), (90, 56.5, KEY), (102, 56.6), (117.5, 46.5),
             (123.5, 53), (112, 42.5), (102, 42.5, 0, SHORT), (70.5, 66.5), (45.5, 89.5), (28, 89.5), (11.8, 93.5)):
    m.thing('goal', *goal)
# What the machines say to key E; the stands, the coils, the levers and the doors have a word of their own. What stands
# where the Foreman stood still for good goes there with him (sight_stands).
m.thing('spot', 64, 86, 'after', 100, 90)
m.say('after', 'Behind the bars in its chest stands a cup of tea. It has been kept warm for a very long time.')
m.say('tread', 'A plate in the floor. It sinks under you, and it does not forget to rise again.')
m.say('cast', 'A mould for a key. It has waited for its metal since the last shift.')
m.say('ram', 'A press. It comes down on whoever is there. It has never asked who.')
m.say('furnace', 'A bath of red-hot metal. It is the end of whatever falls in. Nearly whatever.')
# What Marl says about each of them to whoever asks on the map.
m.advice(
    'Boards bar the gallery. Set them alight and walk through. Green fire wakes the coil behind them.',
    'Across the well, past the great ladle, grows a white crystal. Touch it. Magnesium: a fire that goes through iron.',
    'An eye sits over the next door, behind iron lids. White fire goes through them. Spit straight at it.',
    'Past the first warden the bars come down, for three waves. Wardens and presses are iron in front. Get behind them.',
    'The first lamp hangs behind the sorting hall, on the right. Go and stand beside it: it takes your fire by itself.',
    'Right of the lamp a shaft leads down to a belt, and that runs back to the well. Pull the lever at its end.',
    'The next line begins one deck below the ladle, left of the falling metal. A coil opens its door: green fire again.',
    'Left of the well the coil has opened a door. Behind it lies the Brazier, a fire that stays where you set it. Take it.',
    'The iron stand wants a fire that stays when you go. Set a brazier down right beside it.',
    'The press hall shuts behind you. Its levers work for you: pull one when something stands under the press.',
    'The second lamp hangs at the left end of the press hall, where the bars have gone up. Go and stand beside it.',
    'Left of the lamp the floor is open. Down there belts run to the right, past a warden. Pull the lever at their end.',
    'Down the well, on the right: a stand, and a plate in the floor. Set a brazier by the stand, then step on the plate.',
    'Behind the door that stand and plate have opened is a coil. Green fire wakes it, and metal runs into the mould beyond.',
    'Let the mould fill. When three lights burn over it, pull the lever on its left: water turns the metal into a key.',
    'The key has opened the door behind the mould. The Sail lies there. Leap, hold on to it, and the air carries you.',
    'To the right hot air rises over a bath, between spikes. Leap in, sail up on it, and get out at the top, on the right.',
    'Nothing burns under the second flue, so nothing rises in it. Set a brazier beside its stand. Then leap, and sail.',
    'With a brazier burning by the stand, leap and sail, up to the very top. The third lamp hangs there, on the left.',
    'The gate at the foot of the well is open. The lever left of the lamp opens the short way: drop down there, and go left.',
    'All three lines run, and the gate at the foot of the well opens. A stair behind it leads down to the Foreman.',
    'Behind the gate at the foot of the well waits the Foreman. He is iron all over. But his hall is full of tools.',
    'Left of his hall is the hearth, a small one, and it is cold. Stand in its mouth until it has taken your fire.',
    'The way down is left of the hearth. Below is the place where we stopped digging, and only sang.')

# ---- What Wick is told when he looks at what hangs and stands about ----
m.say('decor-a', 'The foundry. Below that, scratched with a nail: and not one cup of tea.')
m.say('decor-b', 'The needle is where it ought to be. Somebody keeps an eye on it, and has no eyes.')
m.say('decor-c', 'Tongs, for hands that kept further away from a fire than yours do.')
m.say('decor-f', 'An anvil, with a hollow in the middle. Nine hundred winters of small blows.')
m.say('decor-g', 'Three pipes, three voices. The short one whistles before the shift. It still does.')
m.say('decor-h', 'A mask against the smoke. The strap has been let out, for somebody with a beard.')
m.say('decor-i', 'Every tool is in its place. The machines have dusted them.',
      'The handles are burnt dark where the hands were.')
m.say('decor-k', 'It has dripped since the last shift. By now there is enough of it to lie down in.')
m.say('decor-l', 'Cast number four: three rings on one bar. The book says: for a gate. It does not say for which.')
m.say('hang-b', 'It has lifted every gate and every bell that you have seen. It has never been told where to.')
m.say('hang-d', 'It used to pour from morning to morning. It has had a long rest.')
m.say('feature-a', 'It makes a lamp out of a sheet of brass with one blow. Better not to lie down on the sheet.',
      'This one made the nails. Eleven a second. They are in everything.')
m.say('feature-b', 'The lung of the foundry. It is still breathing. Try not to be in the way.')
m.say('feature-c', 'What went in as rock came out as gravel, and once as gravel and a hat.')
m.say('landmark-a', 'The last pour. The ladle was tipped for it, and nobody has ever tipped it back.')
m.say('breach', 'Something went through here, and did not wait for the door.')
m.say('window', 'A window, so that the office could see the fire. The fire could see the office, too.')

m.save(5)
