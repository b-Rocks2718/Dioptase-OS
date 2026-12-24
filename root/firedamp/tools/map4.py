#!/usr/bin/env python3
"""The Rime Vaults: python3 tools/map4.py writes data/4.map.

The way: down the frozen fall, through the weigh house and across the loading
yard to the glacier chasm, which everything else is hung around. East of it,
over the snowfield and down among the ice columns, where the second leap is
(lamp 0). West of it, up the ice lift to the ringers and their belfry (lamp 1),
and under the belfry the vault where the lance is frozen in. The lance leads
out to the foot of the glacier, behind a door, and from there a shaft goes down
to the meltwater: a fight on the far bank, pale fire in the ice under it, and
the lake that freezes under pale fire (lamp 2). The long stair leads from the chasm's floor
to the hall where Tam sat down.

Ice is the rule of the place: a warm salamander finds no hold on a wall of it.
A leap and a dash upwards take him up 120 cells, seven characters and a half;
with the second leap between them 160 at the very best, and 125 when the keys
come early. So a wall of ice that keeps out who has no second leap is eight
characters high, none that has to be climbed is higher, and more than ten need
pale fire. Across, a leap and a dash reach 193 cells at best, with the second
leap 210 to 285: such gaps are twelve or thirteen characters wide. Snow gives
way under a leap and takes 14 cells off it. Water is no wall: Wick skips
across it for a few points of flame. A lance burns fourteen characters of ice away, and
what it leaves can be walked if it is not steep, so ice that has to keep a warm
salamander out is one character thick with rock behind it."""
from mapkit import Map, GROUND

m = Map('The Rime Vaults', 128, 96, seed=4)


def hall(x0, y0, x1, y1, wall=','):
    """A built room, its inside from (x0, y0) to (x1, y1), framed in masonry
    where there was ground."""
    for y in range(y0 - 1, y1 + 2):
        for x in range(x0 - 1, x1 + 2):
            if x0 <= x <= x1 and y0 <= y <= y1:
                m.put(x, y, wall)
            elif m.at(x, y) in GROUND:
                m.put(x, y, 'B')


def column(x, y0, y1, c):
    m.box(x, y0, 1, y1 - y0 + 1, c)


def shaft(x, y, reach=36, strength=2300):
    """Strong pale light from far above, for open places: snow under it is white."""
    m.thing('shaft', x, y, reach, strength)


def lamp(x, y, hue, reach=18):
    """A light that is always there. Pale (6) and white (5) for what falls in
    from outside, warm (0) only where people lived."""
    m.thing('light', x, y, hue, reach)


# "hint" things from 20 on are the stratum's last words about a place, for
# whoever has been about it for more than a minute (HINT_ of stratum4.c, in this
# order): 20 the frost, 21 a brazier, 22 the bell rope, 23 the lift, 24 the
# belfry's lights, 25 the vault's ice, 26 the nook, 27 the lake. Below 20 they
# show keys (teach.h). Secrets have none.

# ---- Ground: seams of ice in the rock, and hard beds between the levels ----
m.seam([(0, 20), (30, 19), (48, 21)], 1.2, 'i')
m.seam([(80, 18), (104, 19), (127, 18)], 1.3, 'i')
m.seam([(86, 54), (110, 62), (127, 60)], 2.4, 'i')
m.seam([(90, 66), (112, 70), (127, 72)], 1.6, 'H')
m.seam([(0, 62), (20, 63), (36, 62)], 1.4, 'i')
m.seam([(0, 93), (127, 94)], 1.5, 'H')

# ---- The frozen fall: the way in, open to the glacier behind it ----
m.box(4, 4, 9, 12, ' ')
m.box(6, 1, 4, 3, ' ')
m.box(4, 10, 2, 6, 'i')
column(4, 5, 9, 'i')
m.thing('start', 8, 3)
m.thing('tube', 10.5, 15.5, 'rime-arrive')
m.thing('cache', 5.4, 9.5, 20)
lamp(8, 8, 6, 20)

# ---- The weigh house: the first room out of the wind, and the first brazier ----
hall(15, 9, 29, 15, ';')
m.box(13, 13, 2, 3, ';')
m.box(30, 13, 2, 3, ';')
m.thing('hint', 16.5, 15.5, 21)
m.thing('brazier', 19.5, 15.5)
m.thing('tablet', 24, 15.5, 0)
m.thing('stamp', 27.5, 15.5, 'clutter-h')
m.thing('wall', 22, 11.6, 'decor-a')
m.thing('wall', 26.5, 12, 'window')
lamp(22, 11, 0, 12)
# The clerk's loft above it, across the yard side of the wall, which is ice.
hall(17, 3, 28, 5)
m.box(29, 3, 3, 3, ',')
column(31, 6, 12, 'I')
m.thing('tally', 19, 5.5, 13)
m.thing('cache', 22, 5.5, 30)
m.thing('stamp', 25.5, 5.5, 'clutter-g')
m.thing('wall', 21, 4, 'decor-c')
m.thing('stamp', 28.4, 5.5, 'decor-k')
lamp(23, 4, 3, 10)

# ---- The loading yard: the first cold, and what there is to burn against it ----
m.box(32, 3, 18, 13, ' ')
m.box(31, 2, 4, 1, 'W')
column(33, 3, 12, '|')
m.box(37, 8, 9, 1, 'W')
column(37, 9, 15, '|')
column(45, 9, 15, '|')
m.box(40, 15, 3, 1, 'n')
m.thing('hint', 34.5, 15.5, 20)
m.thing('stamp', 35.5, 15.5, 'clutter-d')
m.thing('foe', 41.5, 7.5, 'rimeowl')
m.thing('icicle', 41.5, 9.3, 5, 14)
m.thing('foe', 43, 15.5, 'snowdrift')
m.thing('brazier', 48, 15.5)
lamp(41, 5, 6, 22)

# ---- The glacier chasm: all the ways open into it, and the great bell hangs in its ice ----
m.box(50, 2, 29, 57, ' ')
m.box(50, 16, 4, 2, '#')
m.box(54, 16, 21, 1, '=')
m.box(75, 16, 4, 2, '#')
m.box(74, 25, 5, 2, '#')
m.box(50, 40, 7, 2, '#')
m.box(73, 50, 6, 2, '#')
# A column of rock in the middle of its floor, with a head that is rock too:
# whoever falls into the chasm climbs it, on either side. A stay of the great
# bell's frame has come down and leans from the ledge of the first lamp onto its
# top, ten rows lower: the way over is that girder, in both directions. In the
# head a niche opens to the east, with a sill that stands out from the face, so
# that whoever climbs the east face from the floor comes to stand in its mouth.
# A pane of ice has grown across the niche, in front of what lies in it: thin
# ice, which a warm body or a warm fire opens (stratum4_ice.c). It is seen from
# the girder, which passes over it.
m.box(62, 41, 5, 18, '#')
m.box(61, 35, 7, 6, '#')
# The meltwater has worn a low way through its foot: the chasm's floor is one
# floor, and whoever has fallen east of the column walks through to the west
# wall, which is rock up to the lift.
m.box(62, 57, 5, 2, '.')
m.box(63, 38, 5, 2, ' ')
m.put(68, 40, '#')
m.thing('pane', 66.2, 38, 2)
m.thing('cache', 64.5, 39.5, 40)
lamp(64.5, 38.6, 3, 5)
m.thing('girder', 74, 24.9, 160, 160, 'west')
m.thing('wall', 64, 25, 'landmark-a')
m.thing('greatbell', 64, 25)
# The beam the great bell hangs from looks like something to stand on, so it
# is: a deck of iron on it, which no fire takes away. From the ledge of the
# first lamp it is a second leap up, and from its west end a leap to the wall.
m.box(57, 19, 14, 1, '-')
m.thing('brazier', 52, 39.5)
m.thing('brazier', 76.5, 49.5)
m.thing('brazier', 68.5, 58.5)
m.thing('tablet', 59.5, 58.5, 2)
# The rescue sledge stands loaded on the floor east of the column; the long stair begins west of it.
m.thing('stamp', 73.4, 58.5, 'feature-b')
m.thing('foe', 58, 12.5, 'rimeowl')
m.box(57, 13, 3, 1, 'W')
m.thing('icicle', 64.5, 17.5, 4, 40)
lamp(64, 22, 6, 34)
lamp(64, 45, 6, 26)
lamp(56, 55, 5, 16)

# ---- East, above: the snowfield. Whatever burns on it burns once ----
m.box(79, 13, 3, 3, ' ')
m.box(82, 3, 40, 13, ' ')
m.box(82, 16, 37, 1, 'n')
m.cave(92, 16.4, 4.5, 2.2, 'n')
m.cave(111, 16.4, 5, 2.6, 'n')
# A pond that has frozen over; under the ice somebody's box.
m.box(100, 16, 5, 3, '.')
m.thing('sheet', 100, 16, 5)
m.thing('cache', 102.5, 18.5, 40)
m.thing('brazier', 84, 15.5)
m.thing('stamp', 89, 15.5, 'clutter-g')
m.thing('stamp', 78.2, 15.5, 'clutter-e')
m.thing('stamp', 107.5, 15.5, 'clutter-d')
m.thing('brazier', 116.5, 15.5)
m.thing('foe', 96, 15.5, 'frosthound')
m.thing('foe', 106, 15.5, 'frosthound', 1)
m.thing('foe', 112, 13.5, 'snowdrift')
shaft(88, 11.5)
shaft(102, 11.5)
shaft(113, 11)
# Down a throat of ice at its far end.
m.box(119, 16, 3, 15, '.')
column(118, 18, 30, 'I')
column(122, 18, 30, 'I')

# ---- East, below: the second leap lies in a pit of ice, seven deep ----
# Seven, so that the three together get out of it however the keys are timed,
# as long as the dash goes up; the brazier is for whoever takes long over it.
m.box(113, 31, 9, 7, '.')
column(112, 31, 40, 'I')
column(122, 31, 40, 'I')
m.box(113, 38, 9, 4, 'I')
m.thing('gift', 116, 37.5, 1)
# The keys of the dash upwards hang over whoever stands down here and has not
# used it yet (hint 9: KEYS_DASH_UP of teach.h); those of the second leap come
# with the gift itself.
m.thing('hint', 114, 37.5, 9)
m.thing('brazier', 120.5, 37.5)
lamp(116, 34, 6, 16)
# The way out is over the west wall, seven up, and from the floor it would lie
# above the picture: so the pit is one picture with the opening in it, and a
# lantern burns in the opening.
m.thing('frame', 104, 26.5, 20, 15)
m.thing('lantern', 114.5, 28.2, 2)
# The hall of columns: a gap of thirteen over meltwater. Its roof and the bank
# a leap could end on are ice; whoever falls short swims, which costs flame, and
# a brazier stands on the bank one leaps from. The gap is one picture, so that
# nobody has to leap at a bank that is not in sight. The pit is open towards it.
m.box(82, 20, 30, 11, '.')
m.box(82, 25, 5, 6, '#')
m.box(112, 28, 6, 3, '.')
m.box(93, 31, 13, 10, '.')
m.box(93, 36, 13, 5, '~')
# The draught takes water for a way. For a warm body it is none: it leads over
# the gap, not through the pool and up a bank of ice.
m.thing('shun', 93, 36, 13, 5)
m.thing('frame', 90, 24, 20, 15)
m.box(82, 19, 30, 1, 'I')
column(112, 20, 27, 'I')
column(92, 31, 40, 'I')
m.thing('icicle', 99.5, 20.3, 6, 22)
m.thing('brazier', 108, 30.5)
# Somebody waits on the far bank.
m.box(88, 24, 3, 1, 'W')
m.thing('foe', 89.5, 23.5, 'rimeowl')
m.thing('lamp', 84, 24.5, 0)
m.thing('zone', 83.5, 24.5, 1, 2)
m.box(79, 22, 3, 3, '.')
m.thing('door', 80.5, 24.5, 1, 1)
lamp(98, 26, 6, 24)
lamp(84, 22, 5, 12)
# The bank one has to reach stands in a light of its own.
lamp(91.5, 30.3, 6, 10)

# ---- East, at the bottom: the stores. The racks are locked while they fight ----
m.box(79, 47, 3, 3, ',')
hall(82, 43, 106, 49)
# The racks are shelves on the wall, so that the floor under them is one floor
# and the air over them one air: nothing that hunts gets shut in behind a
# post. What stands on the floor is ice, which a ram goes through and a hound
# leaps.
for x in (86, 94, 102):
    m.box(x, 46, 4, 1, '=')
    m.box(x + 1, 45, 2, 1, 'I')
m.box(91, 48, 2, 2, 'I')
m.box(99, 48, 2, 2, 'I')
m.thing('tablet', 83.5, 49.5, 3)
# A brazier at the end one comes in by: whoever walks in wakes it in passing,
# and the first fight behind bars has a fire in it. What that is good for is
# seen there, by what the hounds do (stratum4_beasts.c); owl and ram do not mind it.
m.thing('brazier', 85.4, 49.5)
# The cutters' tools: the runners and the long saw under their racks, the axes between two.
m.thing('wall', 87.9, 48, 'decor-i')
m.thing('wall', 96, 47.7, 'decor-h')
m.thing('wall', 100, 45.3, 'decor-e')
m.thing('brawl', 82, 43, 25, 9)
m.thing('bars', 81.5, 49.5)
m.thing('bars', 107.5, 49.5)
for x, y, who, wave in ((89, 49.5, 'frosthound', 1), (104.5, 49.5, 'frosthound', 1),
                        (96, 43.5, 'rimeowl', 2), (88.5, 49.5, 'snowdrift', 2),
                        (95.5, 49.5, 'frosthound', 2), (103.5, 49.5, 'frosthound', 2),
                        (96.5, 49.5, 'iceram', 3), (87.5, 43.5, 'rimeowl', 3)):
    m.thing('wave', x, y, who, wave)
lamp(94, 44.5, 6, 20)
# The pantry behind them, where they lived at the end.
m.box(107, 47, 2, 3, ';')
hall(109, 43, 122, 49, ';')
m.thing('tablet', 111, 49.5, 4)
m.thing('wall', 115.5, 45.3, 'feature-c')
m.thing('stamp', 113.5, 49.5, 'clutter-b')
m.thing('stamp', 118, 49.5, 'clutter-h')
m.thing('brazier', 116, 49.5)
m.thing('tally', 121, 49.5, 11)
m.thing('cache', 120, 49.5, 40)
lamp(115, 45, 0, 14)

# ---- West: the ice lift. Who has no second leap stays below ----
# From the floor at its foot it is ten of ice to the ringers' floor, 154 cells
# above Wick's chest. It gets a foot on an edge that is at most 20 cells above
# its chest (stratum4.c, EDGE_REACH), so it has to rise by 134. A leap and a dash
# straight up are good for 124 at the very best, and for 119 by hand: that ends
# ten cells short. With the second leap between them it is 160, and Wick
# arrives on top (tools/shut4.txt holds the lift to both). Played with the
# keys: when the leap key is held, the second leap may come 12 to 28 ticks
# after the first and the dash 6 to 30 after that. A first leap held for less
# than 12 ticks, or a second one for less than 8, never gets up: a leap that is
# let go of rises less, which the screen of the keys says.
m.box(46, 37, 4, 3, '.')
m.box(42, 27, 4, 13, '.')
column(41, 30, 39, 'I')
column(46, 27, 36, 'I')
# One picture from the lift's foot to the ringers' floor and their room, with the
# door to the belfry at its left edge. It ends where the cave at the lift's foot
# opens to the chasm, so that whoever climbs the chasm's wall keeps the chasm
# in sight.
m.thing('frame', 29, 22, 21, 19)
m.thing('hint', 47.5, 39.5, 23)
m.thing('wall', 47.6, 38, 'decor-g')
lamp(44, 30, 5, 12)
# The ringers' room: a bell, its rope in ice, and a brazier under the rope. The
# bell hangs clear of the light over the door, which waits for it.
hall(31, 24, 41, 29, ';')
m.box(42, 27, 1, 3, '.')
m.thing('tablet', 40.3, 29.5, 1)
m.thing('bell', 34, 24.5, 0, 10)
m.put(35, 27, 'I')
m.thing('brazier', 35.6, 29.5)
m.thing('hint', 38, 29.5, 22)
m.thing('wall', 38.5, 26.3, 'window')
lamp(38, 26, 0, 12)
# The door to the belfry listens for that bell, and the ice before it breaks.
m.box(29, 27, 2, 3, ',')
column(30, 27, 29, 'I')
m.thing('door', 29.5, 29.5, 4, 1)
m.thing('chime', 31.5, 25.8, 4, 0)
m.thing('icicle', 38, 24.3, 3, 16)

# ---- West: the belfry. Owls sleep in it, and the bells have an order ----
# The bells hang from iron, which no fire takes away from under them.
hall(16, 20, 28, 43)
m.box(24, 30, 5, 1, '=')
m.box(16, 36, 5, 1, '=')
m.box(23, 40, 6, 1, '=')
m.box(16, 26, 4, 1, '=')
m.box(21, 23, 8, 1, '-')
m.box(16, 32, 6, 1, '-')
m.box(22, 37, 7, 1, '-')
# Three bells of three sizes (notes 7, 4 and 1: each is a fifth above the next
# larger one), and by the top door three lights of the same three sizes, in the
# order in which they are to be rung.
m.thing('bell', 26, 24.5, 7)
m.thing('bell', 18.5, 33.5, 4)
m.thing('bell', 25.5, 38.5, 1)
m.thing('chime', 19, 24.0, 2, 174)
# The belfry is narrower than the picture and one and a half pictures high: the
# picture keeps its middle and only rises and sinks, so that the door and the
# lights beside it are never behind the lamp in the corner of the screen. It
# reaches below the floor, whose thin end is the way on.
m.thing('frame', 15, 20, 14, 28)        # down into the mouth of the vault's shaft, and the light in it
m.thing('hint', 25.5, 29.5, 24)
for x, y in ((23, 22.5), (17, 31.5), (23, 36.5)):
    m.thing('foe', x, y, 'rimeowl')
m.thing('brazier', 18, 43.5)
lamp(22, 28, 6, 22)
lamp(22, 40, 6, 16)
# The loft behind the chime.
hall(5, 20, 14, 25)
m.box(15, 23, 1, 3, ',')
m.thing('door', 15.5, 25.5, 2, 1)
m.thing('lamp', 8, 25.5, 1)
m.thing('cache', 11.5, 25.5, 35)
m.thing('wall', 12.9, 23.1, 'decor-j')
lamp(9, 22, 5, 12)
# The clock room. It stopped at a quarter to four. It is one picture, so that
# the bell over the clock and the lights under it that count its strokes are
# seen together.
hall(3, 30, 14, 41)
m.thing('frame', 2, 29, 13, 14)
m.box(15, 39, 1, 3, ',')
m.box(16, 42, 4, 1, '=')
m.thing('wall', 10, 35.4, 'feature-a')
m.thing('tube', 13.4, 41.5, 'rime-tube-1')
m.thing('bell', 10, 30.5, 5)
m.thing('chime', 10, 40.6, 3, 5555)
# The heart's niche is as low as its door, and walled up above it: a door
# stands 120 cells high at most, and what is open over one is a way round it.
m.box(3, 30, 3, 9, 'B')
m.box(3, 39, 2, 3, ',')
m.thing('door', 5.5, 41.5, 3, 1)
m.thing('heart', 3.8, 41.5)
lamp(10, 33, 5, 16)

# ---- West, below: the vault. The floor of the belfry is thin over it ----
m.box(12, 45, 32, 15, 'I')
m.box(26, 44, 3, 10, ',')
m.box(23, 44, 3, 1, 'I')
m.put(29, 44, 'I')
m.thing('sheet', 26, 44, 3)
# Once the lance has made the vault another door (signal 7), an iron grating
# lies across the mouth: nobody who rings the bells above falls down there
# again, and whoever comes up the shaft on pale fire lifts it.
m.thing('hatch', 26, 44, 3, 7)
# Masonry under the floor beside it: the only way down is where the ice is thin.
m.box(23, 45, 3, 1, 'B')
m.put(29, 45, 'B')
m.box(18, 54, 15, 5, ',')
m.thing('shrine', 19.5, 58.5, 3)
m.thing('hint', 29, 58.5, 25)
# The only way out costs flame: here is where to get it back.
m.thing('brazier', 23, 58.5)
m.box(13, 56, 3, 3, ',')
m.thing('cache', 14.5, 58.5, 60)
lamp(27.5, 55, 6, 14)
lamp(14.5, 57, 3, 5)
# Light comes up out of its mouth, too: once the ice is gone, the hole in the belfry's floor would be a dark corner.
lamp(27.5, 46.5, 6, 8)
# On its other side the ice has two bubbles in it, one behind the other, and
# light in them: they are on the way out, and show it to whoever has just seen
# what the lance does to the ice in front of the chest.
m.box(35, 57, 2, 2, ' ')
m.box(39, 57, 2, 2, ' ')
lamp(36, 58, 6, 6)
lamp(40, 58, 6, 7)
# Where the lance comes out: the foot of the glacier. Its door to the chasm
# opens from this side only, and under thin ice a shaft goes down to the
# meltwater, lined with ice: who goes down comes back with pale fire.
m.box(44, 56, 6, 3, '.')
m.box(45, 59, 2, 8, '.')
column(44, 59, 66, 'I')
column(47, 59, 66, 'I')
m.thing('sheet', 45, 59, 2)
m.thing('door', 47.5, 58.5, 7, 1)
m.thing('zone', 45, 58.5, 7, 2)
lamp(46, 64, 6, 9)

# ---- Below: the meltwater ----
m.box(35, 67, 20, 6, '.')
# The shaft's ice goes on along the roof to both sides of its mouth. From the
# floor a leap, a second one and a dash end 39 cells below the place from where
# Wick reaches the shaft's upper edge; from a roof of rock right beside the mouth
# the same would end within a few cells of it. Now the nearest rock of the roof
# is four characters away (tools/shut4.txt holds the shaft to this).
m.box(41, 66, 3, 1, 'I')
m.box(48, 66, 3, 1, 'I')
m.thing('brazier', 49, 72.5)
m.box(40, 73, 3, 1, '~')
# A gap of twelve with water in it, and a kerb on its far side that makes it
# count for thirteen; its roof and its far wall are ice.
m.box(23, 67, 12, 14, '.')
m.box(23, 78, 12, 3, '~')
m.thing('shun', 23, 78, 12, 3)
m.box(23, 66, 12, 1, 'I')
m.thing('frame', 19, 66.5, 20, 14.5)
# The far bank, a bed of hard rock in a block of ice: the one floor here that a
# lance opens is that of the nook at its end, and is lit up from below. They come
# out of the snow when somebody lands: then bars come down at the water's edge, so
# that a hound's leap ends at them and not over the gap, and the bars at the
# far end stay down until it is quiet again.
m.box(3, 73, 20, 20, 'I')
m.box(8, 67, 15, 6, '.')
# The bed ends one character short of the gap: its far wall is ice from the kerb
# down into the water, with no band of rock in it that somebody who swims could
# take hold of, only to hang under the ice above it.
m.box(8, 73, 14, 4, 'H')
m.box(7, 73, 1, 4, 'H')
# A kerb at its edge: what slides does not go into the water, and neither does
# who is pushed.
m.put(22, 72, 'H')
# Behind the ice of the gap's far wall the bed turns down: no lance and no
# draught goes under the bank from the water.
m.box(21, 77, 1, 4, 'H')
m.box(21, 81, 2, 1, 'H')
m.thing('brawl', 8, 67, 15, 8)
m.box(4, 70, 4, 3, '.')
# The nook's end wall is ice like its floor: a lance that is pointed down right
# in front of it goes into the wall's foot, and has to leave a way in there too.
m.box(2, 70, 2, 3, 'I')
m.thing('bars', 7.5, 72.5, 1)
m.thing('bars', 21.5, 72.5)
for x, y, who, wave in ((12, 72.5, 'frosthound', 1), (19, 72.5, 'frosthound', 1),
                        (15, 68.5, 'rimeowl', 2), (10, 72.5, 'frosthound', 2),
                        (17, 72.5, 'iceram', 3)):
    m.thing('wave', x, y, who, wave)
m.thing('hint', 5.4, 72.5, 26)
# No fire on this bank: whoever fights here has learnt in the stores what one is
# good for, and does without. The nearest brazier is the one over the gap.
lamp(15, 68.5, 6, 18)
# The altar of pale fire, in a chamber in the ice under that nook: three
# characters of ice over it, and a lance points down, too.
m.box(4, 76, 4, 5, '.')
# Its floor is hard rock: the lance that opens its roof ends there, and does
# not go on into a pit of ice under the altar.
m.box(2, 81, 9, 1, 'H')
m.thing('altar', 5.2, 80.5, 6)
lamp(6, 77.5, 6, 9)
m.box(8, 79, 5, 2, '.')
m.box(11, 81, 2, 6, '.')
m.box(11, 87, 9, 3, '.')
m.thing('tube', 17, 89.5, 'rime-tube-2')
# The lake. Its roof is ice, and so is all there is at its far end.
m.box(20, 86, 42, 4, '.')
m.box(20, 85, 42, 1, 'I')
m.box(22, 90, 34, 3, '~')
m.thing('hint', 20.6, 89.5, 27)
# A star to steer by, on the rock where the shore ends and the lake begins.
m.thing('wall', 21.8, 87.9, 'decor-f')
m.thing('foe', 56.6, 89.5, 'frosthound')
m.thing('foe', 60.4, 89.5, 'frosthound', 1)
lamp(38, 88, 6, 20)
# Up a chimney of ice to the lamp, and out to the brazier through a door that
# opens from this side.
m.box(59, 73, 3, 13, '.')
column(58, 73, 84, 'I')
column(62, 73, 89, 'I')
# The lamp's cellar. The long stair passes right over it and looks into it, and
# as a cave lit up in blue it looked from there like a pocket in the ice, which
# a lance would open. So it is a cellar of masonry, walled all round where it is
# not ice, with no light in it but what the lamp itself gives.
cellar = ([(x, y) for x in range(56, 61) for y in range(67, 73)] + [(61, y) for y in range(69, 73)]
          + [(55, y) for y in range(70, 73)])
for x, y in cellar:
    m.put(x, y, ',')
for x, y in cellar:
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            if m.at(x + dx, y + dy) == '#':
                m.put(x + dx, y + dy, 'B')
m.thing('lamp', 57.5, 72.5, 2)
m.thing('zone', 57.75, 72.5, 6, 2)
m.thing('door', 55.5, 72.5, 6, 1)

# ---- The long stair: thirty-one steps down to where he is ----
for k in range(31):
    for y in range(56 + k, 60 + k):
        if m.at(56 + k, y) != ' ':
            m.put(56 + k, y, ',')
    m.box(56 + k, 60 + k, 1, 2, 'W' if 15 <= k <= 17 else 'B')
m.box(87, 87, 3, 4, ',')
m.box(87, 91, 3, 1, 'B')
m.thing('gate', 88.5, 90.5, 0)
# His hat hangs where one hangs a hat: beside his door, under the last lantern.
m.thing('wall', 85.5, 86.85, 'decor-l')
for k in range(3, 30, 3):
    m.thing('lantern', 57 + k, 57.2 + k, 2)
# Under the wooden steps: the gambler's corner.
m.box(70, 79, 5, 5, '.')
for k in (15, 16, 17):
    column(56 + k, 62 + k, 83, '.')
m.thing('tally', 71, 83.5, 10)
m.thing('cache', 73.5, 83.5, 50)
lamp(72, 81, 3, 6)

# ---- The lamplighter's walk over the hall, with gratings to tend the lamps through ----
m.box(77, 76, 41, 2, ',')
m.box(79, 78, 39, 1, 'B')
for x in (97, 104, 111):
    m.box(x, 78, 2, 1, '-')
m.thing('tally', 116, 77.5, 12)
m.thing('cache', 114, 77.5, 45)

# ---- The hall where Tam sat down ----
m.box(92, 79, 26, 12, ',')
m.box(86, 91, 34, 2, 'B')
m.box(90, 87, 2, 4, ',')
m.box(118, 87, 2, 4, ',')
m.thing('arena', 92, 79, 26, 12)
m.thing('gate', 90.5, 90.5, 3)
m.thing('stand', 89.6, 90.5)
m.thing('gate', 118.5, 90.5, 1)
TAM = 103.5
m.thing('boss', TAM, 87, 'tam')
# The two braziers stand as far to his sides as his fists reach, and no farther: so both of them and he are in the
# picture together, and from beside them the keys find his ice. The hearth stands at the wall, and the left end of its
# mantel over the outer rim of the one on the right: nearer, and the mantel would stop what is fired at him from there.
m.thing('hearth', 115, 90.5)
m.thing('brazier', TAM - 7.3, 90.5, 1)
m.thing('brazier', TAM + 7.3, 90.5, 1)
m.thing('heart', TAM + 1.6, 90.3, 60)
lamp(TAM, 81, 6, 30)
# Behind it, the way down.
m.box(120, 87, 6, 4, ',')
m.box(120, 91, 6, 1, 'B')
m.box(124, 91, 2, 3, '.')
m.thing('tablet', 121.2, 90.5, 5)
m.thing('gate', 123, 90.5, 2)
m.thing('way', 125, 93.5, 5)

# ---- Props ----
for x, top, floor in ((17, 9, 16), (34, 24, 30), (84, 43, 50), (104, 43, 50), (94, 79, 91), (117, 79, 91)):
    m.pillar(x, top, floor)
# Snow goggles, hung over the stay in the weigh house: after it, so in front of it.
m.thing('wall', 17.2, 11.4, 'decor-b')

# ---- What is heard ----
# Wind where the vaults stand open and the cold comes from (loop 5): the shaft
# Wick comes down, the two halls under the roof, the chasm above the ice lift
# and below it. Water that drips (loop 1) over the meltwater and the lake.
for x, y, loop, reach in ((9, 8, 5, 8), (58, 8, 5, 18), (103, 8, 5, 18), (64, 26, 5, 15), (56, 50, 5, 11),
                          (30, 77, 1, 8), (38, 89, 1, 12)):
    m.thing('hum', x, y, loop, reach)

# ---- Where the draught leads, one after the other (draught.h) ----
# The second leap, lamp 0, the lights over the ringers' door and those over the
# loft's, lamp 1, the lance, the ice east of the vault, the nook over pale fire,
# pale fire, lamp 2, the gate, the place beside Tam, the hearth, the way on. Each
# stands on the thing that is done when it is, or waits for a signal.
# Where the lance has to open the way, the draught would rather go round to
# the far side of the next door: so it leads to the ice, the east end of the
# vault and the nook over the altar, until Wick is through (signals 7 and 9),
# and the line of the bore itself is shunned. The gate's goal stands on the
# side one comes from, until Wick has gone in (signal 10): on the gate itself
# it would be found from the hall. After it comes the place where one sits with
# Tam, which is done when his stone has been taken.
# The belfry's floor is thin at one end, and whoever stands there before the
# bells have rung is in the vault with the loft still shut above him. So the
# loft and all that lies below the belfry are two ways, done in either order:
# the draught and Marl are about what can be reached from where Wick is, and
# the gate waits for both.
GOALS = ((116, 37.5), (84, 24.5), (31.5, 25.8), (19, 24.0, 'loft'), (8, 25.5, 'loft'), (19.5, 58.5, 'deep'),
         (31.5, 58.5, 7, 'deep'), (5.4, 72.5, 9, 'deep'), (5.2, 80.5, 'deep'), (57.5, 72.5, 'deep'),
         (86.5, 89.5, 10), (TAM + 1.6, 90.3), (115, 90.5), (125, 93.5))
for x, y, *till in GOALS:
    m.thing('goal', x, y, *till)
# Inside the belfry Marl says what the map says about its top door, and stratum4.c finds that by the goal's number.
assert GOALS[3][:2] == (19, 24.0), "the belfry's top door is not goal-3 any more: change GOAL_BELLS in stratum4.c with it"
m.thing('shun', 33, 58, 11, 1)
m.thing('shun', 4, 73, 3, 3)
m.thing('zone', 5.5, 79.5, 9, 2)
m.thing('zone', 91.5, 90.5, 10, 2)
# The shaft from the glacier's foot down to the meltwater is lined with ice, and the way that is looked for would lead
# up it all the same: so whoever is below without pale fire is led on to where that is, and not back. And from the
# belfry the shortest way of all is the fall through its thin floor: that one waits until the lamp of the loft burns.
# (The last of the things, so that the others keep their numbers.)
m.thing('shun', 45, 60, 2, 6, 'cold')
m.thing('shun', 26, 44, 3, 1, 'lamp1')

# ---- What Wick is told when he looks at a part of a riddle (key E, sight.h) ----
# One line for each bell and each row of lights, in their order above. A row has
# nothing more to say once it is complete; a bell's line has to be true before
# and after it has rung. None of them says which bell belongs to which light:
# whoever rings one sees its note fly there, and Marl can be asked.
m.say('bell',
      "The ringers' bell. Nobody has pulled its rope since the ice came.",
      'The smallest of three sisters. She was never late.',
      'The middle one of three sisters. Somebody has to be.',
      'The largest of three sisters. When she spoke, the snow came down.',
      "The clock's own bell. It struck the hours, until a quarter to four.")
m.say('chime',
      'A large bell of light by the door. It is listening.',
      'Three bells of light, each of another size. They are listening.',
      'Four small bells of light, all of one size. The clock above them has stopped at a quarter to four.')
# And about him, while he sleeps.
m.thing('spot', TAM, 86, 'after', 130, 90)
m.say('after', 'Nine knots in his scarf, all of them tied the same way. The tenth is by another hand.')

# ---- What Marl says to whoever asks on the map: one for each goal, in their order ----
# Each has to be true wherever it is heard: the loft may be done after the lake,
# and whoever has died asks from the last place he rested at. The first sentence
# is all that the first asking gets: it says what comes next and where, and
# leaves how to whoever asks again. No key is named: their caps hang over Wick
# where they are of use.
m.advice(
    'A second leap lies east, in a pit beyond the snow. Cross the chasm. Where the snow ends, drop down the throat of ice.',
    'The first lamp hangs west of the pit, over the water. Out of the pit: leap, leap again in the air, and dash straight up.',
    'West of the chasm, up the smooth ice, a bell rope ends in ice. Light the brazier under it: the door waits for that bell.',
    'The top door of the belfry waits for three bells. Spit at them in the order of its lights: large light, large bell.',
    "A lamp hangs in the ringers' loft, behind the top door of the belfry. The bells have opened that door.",
    "The Lance lies in the vault under the belfry. The way in: the belfry's floor is thin ice at its east end. Stand on it.",
    'Ice shuts the vault in, too thick to melt. Let the Lance go at its east wall. It burns a way out.',
    'Water runs under the vault, and west beyond it the ice of a nook glows. Stand on that ice, and let the Lance go down.',
    'A pale flame stands on the altar under the nook. Touch it. It is cold: ice holds you then, and water freezes under you.',
    'A lamp hangs east of the lake, up a chimney of ice. Run out on the water with pale fire, and climb the ice with it.',
    "Three lamps burn: Tam's gate will open. Pale fire climbs the ice shaft. A long stair goes down from the chasm floor.",
    # About Tam, as it stands with him (advises in stratum4_tam.c): there is ice on him; it is dark in his hall; the ice
    # is gone; and he sleeps.
    ('Tam sat down for a moment, years ago, and the ice has held him since. The ice is your enemy down there. He is not.',
     'It is dark in his hall now. His ice likes the dark.',
     'The ice is gone, and he is still cold. You are the warmest thing in his hall.',
     'He has let go of something that he kept warm all these years. It lies between his hands, and it is for you.'),
    'His hearth stands beside him and has been cold for years. Stand in its mouth until it has taken your fire.',
    'The way down is right of the hearth. Let him sleep. I have gone ahead.')
m.save(4)
