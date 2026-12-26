"""The models that are only for the eye, and writes them to data/props.dat.

    python3 tools/props.py            write the file and tools/props.json
    python3 tools/props.py list       print names, numbers and sizes

A model is made of blocks. Units are centimetres and degrees; x is forward (what
the model faces), y to its left, z up; (0, 0, 0) is the middle of its foot. The
blocks of a group move together: the group is put at `at`, turned by yaw about z
and tilted by pitch (forward goes down), and may move:

    spin A        turns by A degrees a second
    sway A S      tilts to and fro by A degrees, S times a second
    bob A S       rises and sinks by A cm, S times a second
    turn A        turns by A degrees as the prop's signals come on,
    tilt A        or tilts,
    rise A        or rises by A cm
    awake         is there only while they are on,
    asleep        or only while they are not
    tick A S      turns by A degrees every S seconds, at once
    roll A        as spin, and
    step A S      as tick, but tilting over: for what turns on a wall

A skin is what a side looks like:
    "wood"        a picture of tools/gen_things.py, one repeat to the metre
    "#e84"        a colour (red, green, blue; 16 steps each) in the room's light
    "*fc8"        a colour that shines by itself
    "+421"        light that is added to what is behind it: halos, beams, glass
    None          nothing: leave out sides that nobody can see
Limits: 120 blocks and 40 groups in a model, all in all; a few dozen is good.
Of each block at most three sides are drawn, and all models that one sees at a
time should not have more than about 250 blocks.

detail: "all", or "near" (closer than 10 m) with a simpler "far" version (10 to
24 m) and a "tiny" one, and "close" (closer than 4 m) for the smallest things.

In a region file: prop at=X,Y,Z p0=NUMBER+1 p1=YAW [size=.. p7=1: solid]; in
carve.py: place.prop("name", x, y, z, yaw).
"""
import json
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

MOVES = {None: 0, "spin": 1, "sway": 2, "bob": 3, "turn": 4, "tilt": 5, "rise": 6, "awake": 7, "asleep": 8, "tick": 9, "roll": 10, "step": 11}
DETAILS = {"all": 0, "near": 1, "far": 2, "tiny": 3, "close": 4}
SIDES = ("front", "back", "left", "right", "top", "bottom")
TICKS = 60


def cm(v):
    """Store a length in the renderer’s fixed-point metres."""
    return int(round(v * 65536 / 100))


def angle(v):
    """Store a rotation in 65536ths of a turn."""
    return int(round(v * 65536 / 360))


def skin(s, pictures):
    """The number that models.h has for a skin."""
    if s is None:
        return -1
    if s[0] in "#*+":
        r, g, b = (int(c, 16) for c in s[1:])
        return {"#": 65536, "*": 131072, "+": 196608}[s[0]] + (b << 8 | g << 4 | r)
    return pictures[s]


class Group:
    """Blocks that share one pivot, motion and level of detail."""

    def __init__(self, at, yaw, pitch, detail, move):
        """Keep the motion in authoring units until the file is packed."""
        self.at, self.yaw, self.pitch, self.detail = at, yaw, pitch, DETAILS[detail]
        self.move = move.split() if move else [None]
        self.parts = []

    def block(self, x0, y0, z0, x1, y1, z1, look, **sides):
        """A block between two corners, all sides alike but those named: front
        back left right top bottom."""
        lo, hi = [min(a, b) for a, b in ((x0, x1), (y0, y1), (z0, z1))], [max(a, b) for a, b in ((x0, x1), (y0, y1), (z0, z1))]
        self.parts.append((lo, hi, [sides.get(s, look) for s in SIDES]))
        return self

    def reach(self):
        """How far it goes to the sides, down and up, in any position."""
        move, amount = self.move[0], float(self.move[1]) if len(self.move) > 1 else 0.0
        # A signal goes from zero to one, whereas a sine visits both extremes.
        angles = [self.pitch]
        if move in ("roll", "step"):
            angles.append(self.pitch + 360)
        elif move == "sway":
            angles.extend((self.pitch - amount, self.pitch + amount))
        elif move == "tilt":
            angles.append(self.pitch + amount)
        start, end = min(angles), max(angles)
        rises = (-abs(amount), abs(amount)) if move == "bob" else (0, amount if move == "rise" else 0)
        side, low, high = 0.0, 0.0, 0.0
        base = math.hypot(self.at[0], self.at[1])
        for lo, hi, _ in self.parts:
            for x in (lo[0], hi[0]):
                for y in (lo[1], hi[1]):
                    for z in (lo[2], hi[2]):
                        # A corner can reach furthest partway through a turn.
                        # Include every crossing of either local axis in the arc.
                        first = start + (math.degrees(math.atan2(z, x)) - start) % 90
                        tilts = [start, end]
                        while first < end:
                            tilts.append(first)
                            first += 90
                        for t in tilts:
                            c, s = math.cos(math.radians(t)), math.sin(math.radians(t))
                            px, pz = x * c + z * s, z * c - x * s
                            side = max(side, base + math.hypot(px, y))
                            for r in rises:
                                low, high = min(low, self.at[2] + pz + r), max(high, self.at[2] + pz + r)
        return side, -low, high


class Model:
    """Independent parts of a prop, all relative to its placement point."""

    def __init__(self):
        """Allocate the fixed group only for models that need one."""
        self.groups = []
        self.base = None

    def group(self, at=(0, 0, 0), yaw=0, pitch=0, detail="all", move=None):
        """Start a fresh set of local coordinates about at."""
        g = Group(at, yaw, pitch, detail, move)
        self.groups.append(g)
        return g

    def block(self, *a, **k):
        """A block of the group that stands still at the foot."""
        if not self.base:
            self.base = self.group()
        self.base.block(*a, **k)
        return self


MODELS = {}


def model(make):
    """Register a function that returns a Model under its name. The order of the
    functions is that of the numbers: add new ones at the end."""
    MODELS[make.__name__] = make
    return make


@model
def plant():
    """A house plant that has had a lot of time."""
    m = Model()
    m.block(-16, -16, 0, 16, 16, 26, "#a53", top=None).block(-18, -18, 22, 18, 18, 28, "#b64", top="#321")
    for i in range(7):
        a = i * 51.4
        m.group(at=(0, 0, 26), yaw=a, pitch=18 + 9 * (i % 3), move="sway 1.5 0.1").block(-1, -1, 0, 1, 1, 34 + 7 * (i % 4), "#462").block(
            -2, -8, 18 + 3 * (i % 3), 2, 8, 44 + 8 * (i % 4), "leaves")
    return m


# Lacquer and old brass are shared by the hotel and the station. The palest
# brass is reserved for edges, key bows and the feet of lamps.
WALNUT, DARK, BRASS, GOLD = "#743", "#432", "#c83", "#fc6"
CREAM, VELVET, ROSE = "#fed", "#922", "#c43"
IRON, RIM, PINE, GLASS = "#234", "#889", "#365", "*fd9"
PAIRS = (-1, 1)


def box(g, x, y, z, depth, width, height, color, **sides):
    """Centre the footprint at x, y and set its bottom on z, in centimetres."""
    g.block(x - depth/2, y - width/2, z, x + depth/2, y + width/2, z + height, color, **sides)


def legs(g, x, y, width, height, wood, start=0):
    """Leave daylight between the four feet of a piece of furniture."""
    for i in PAIRS:
        for j in PAIRS:
            box(g, x*i, y*j, start, width, width, height, wood, top=None)


def case(g, x, y, z, leather, strap):
    """A leather case with a raised handle, twin straps and a paper label."""
    box(g, x, y, z, 22, 66, 44, leather)
    for s in PAIRS:
        box(g, x, y + 21*s, z, 24, 5, 45, strap, bottom=None)
        box(g, x + 12, y + 21*s, z + 28, 2, 7, 5, BRASS, front=GOLD)
        box(g, x, y + 9*s, z + 44, 4, 4, 6, BRASS)
    box(g, x, y, z + 49, 5, 21, 4, DARK)
    box(g, x + 11, y - 8, z + 10, 1, 12, 9, "#fc9")
    box(g, x + 11.6, y - 8, z + 11, 0.5, 10, 3, "#378")


@model
def suitcase():
    """The well-travelled case with two buckles."""
    m = Model()
    case(m, 0, 0, 0, "#a53", DARK)
    return m


def china(g, x, y, z, hand=1):
    """Tea to the rim, with a gold lip and a hollow handle."""
    box(g, x, y, z, 9, 9, 2, "#cb9")
    box(g, x, y, z + 2, 13, 13, 9, CREAM)
    box(g, x, y, z + 11, 14, 14, 1.5, GOLD, top="#632")
    for h in (3, 9):
        box(g, x, y + 9*hand, z + h, 3, 7, 2, CREAM)
    box(g, x, y + 12*hand, z + 3, 3, 2, 8, CREAM)


@model
def cup():
    """One full cup, to sit on a sill or a tray."""
    m = Model()
    china(m, 0, 0, 0)
    return m


# AFTER YOU. Wall pieces stand with their backs at x = 0. Ceiling pieces hang
# from z = 0. Small ornaments use the same scale as the furniture they sit on.
def desk_bell(g, x, y, z):
    """A little stepped brass dome and a button just asking to be pressed."""
    for h, w, t, col in ((0, 21, 3, DARK), (3, 18, 2, BRASS), (5, 15, 5, GOLD),
                         (10, 11, 2, BRASS), (12, 2, 3, DARK), (15, 6, 2, GOLD)):
        box(g, x, y, z + h, w, w, t, col)


@model
def reception():
    """A high counter with a place to write, a ledger and a bell to the right."""
    m = Model()
    box(m, 0, 0, 0, 77, 248, 10, DARK, top=BRASS)
    box(m, 0, 0, 10, 69, 240, 66, WALNUT, front="wood")
    box(m, 0, 0, 76, 78, 249, 6, DARK, top="#a65")
    box(m, 24, 0, 82, 21, 243, 22, WALNUT)
    box(m, 21, 0, 104, 42, 254, 6, DARK, top="#a65")
    near = m.group(detail="near")
    for y in (-110, -38, 38, 110):
        box(near, 36, y, 10, 6, 10, 94, DARK)
        box(near, 36, y, 94, 8, 14, 6, BRASS)
    for y in (-74, 0, 74):
        box(near, 35, y, 21, 2, 53, 46, BRASS)
        box(near, 36, y, 23, 2, 49, 42, "#632")
    box(near, 40, 0, 84, 2, 246, 4, GOLD)
    desk_bell(m, 23, 69, 110)
    book = m.group((20, -44, 110), yaw=-8, detail="near")
    box(book, 0, 0, 0, 31, 44, 4, PINE)
    for i in PAIRS:
        box(book, 0, 10*i, 4, 28, 19, 2, CREAM)
    return m


@model
def key_rack():
    """A regiment of keys on green felt, with a few conspicuous absences."""
    m = Model()
    box(m, 4, 0, 0, 8, 136, 94, DARK)
    box(m, 8, 0, 5, 2, 126, 84, PINE)
    for z in (0, 94):
        box(m, 9, 0, z, 18, 145, 6, WALNUT, top=BRASS)
    hooks = m.group(detail="near")
    keys = m.group(detail="close")
    for row in range(3):
        h = 9 + 27*row
        for col in range(6):
            y = 20*col - 50
            box(hooks, 10, y, h + 18, 6, 4, 3, "#ca7")
            if (col, row) in ((1, 0), (4, 1), (3, 2), (5, 2)):
                continue
            box(hooks, 11, y, h + 11, 3, 9, 7, GOLD)
            box(hooks, 11, y, h, 2, 2.5, 12, BRASS)
            box(keys, 11, y + 2, h + 1, 2.5, 5, 3, GOLD)
            box(keys, 12.6, y, h + 13, 1, 4, 3, DARK)
    return m


@model
def coat_stand():
    """Seven winter coats and one tiny hat on a narrow stand."""
    m = Model()
    for a in range(0, 360, 90):
        box(m.group((0, 0, 13.36), yaw=a, pitch=16), 19, 0, -3, 38, 7, 6, DARK)
    box(m, 0, 0, 11, 10, 10, 184, WALNUT)
    box(m, 0, 0, 150, 25, 25, 17, BRASS)
    for i, col in enumerate(("#274", "#853", "#457", "#b43", "#645", "#367", "#c83")):
        h = 164 + (i*7 % 17)
        g = m.group((0, 0, h), yaw=360*i/7, pitch=-5)
        box(g, 13, 0, -6, 26, 4, 5, BRASS)
        box(g, 23, 0, -116 + i%3*13, 16, 25, 108 - i%3*13, col)
        box(g, 23, 0, -16, 12, 16, 15, col, front=DARK)
        box(g, 33, 8, -83, 8, 10, 65, col, bottom=DARK)
    scarf = m.group((0, 0, 168), yaw=22, pitch=-7, detail="near")
    box(scarf, 34, 0, -65, 6, 11, 65, "#db6")
    for z in (-58, -48):
        box(scarf, 34, 0, z, 7, 12, 4, "#a22")
    hat = m.group((0, 0, 192), yaw=90, pitch=13)
    box(hat, 0, 0, 0, 38, 33, 3, IRON)
    box(hat, 0, 0, 3, 25, 22, 18, IRON)
    box(hat, 0, 0, 4, 26, 23, 5, ROSE)
    return m


@model
def umbrella_stand():
    """Three rolled umbrellas, each leaning at a different angle."""
    m = Model()
    box(m, 0, 0, 0, 37, 44, 5, DARK)
    box(m, 0, 0, 5, 32, 39, 43, PINE)
    box(m, 0, 0, 46, 36, 43, 6, BRASS, top="#322")
    for y, a, tilt, col, h in ((0, 90, -15, "#943", 84), (2, 106, 14, "#344", 95), (-1, -10, 9, "#c72", 79)):
        g = m.group((0, y, 0), yaw=a, pitch=tilt)
        box(g, 0, 0, 42, 11, 11, h-49, col)
        box(g, 0, 0, h-12, 12, 12, 3, DARK)
        box(g, 0, 0, h-7, 3, 3, 20, WALNUT)
        box(g, 5, 0, h+12, 13, 4, 4, BRASS)
        box(g, 10, 0, h+6, 4, 4, 7, BRASS)
    return m


@model
def tea_table():
    """A linen runner between two saucers, handles turned outwards."""
    m = Model()
    box(m, 0, 0, 0, 44, 44, 6, DARK)
    box(m, 0, 0, 6, 16, 16, 60, WALNUT)
    for z in (7, 56):
        box(m, 0, 0, z, 22, 22, 6, BRASS)
    box(m, 0, 0, 66, 78, 85, 7, DARK, top="#a65")
    box(m, 0, 0, 73, 37, 88, 1, "#dba")
    for s in PAIRS:
        box(m, 0, 44*s, 48, 37, 2, 26, "white_cloth")
        box(m, 0, 44*s, 52, 38, 2.5, 3, BRASS)
        box(m, 0, 23*s, 74, 21, 21, 2, PINE, top=CREAM)
        china(m, 0, 23*s, 76, s)
    return m


def castors(m, x, y, radius):
    """Four dark wheels with brass hubs, rolling along y."""
    g = m.group(detail="near")
    for a in PAIRS:
        for b in PAIRS:
            box(m, a*x, b*y, 0, radius, 2*radius, 2*radius, IRON)
            box(g, a*(x + radius/2), b*y, radius/2, 2, radius, radius, BRASS)


def cover(g, x, y, z):
    """A silver cloche with an oversized gold handle."""
    for h, w, t, col in ((0, 43, 3, "#abc"), (3, 36, 9, "#ccd"), (12, 30, 6, "#dde"),
                         (18, 21, 4, "#eed"), (22, 3, 4, BRASS), (26, 9, 4, GOLD)):
        box(g, x, y, z+h, w, w, t, col)


@model
def breakfast_trolley():
    """A hot breakfast above a neatly folded stack of napkins."""
    m = Model()
    castors(m, 22, 35, 6)
    legs(m, 23, 36, 4, 68, BRASS, 12)
    for z in (13, 76):
        box(m, 0, 0, z, 53, 88, 5, WALNUT, top=CREAM)
    for i in range(3):
        box(m, 0, -11+i, 18 + 5*i, 35, 38, 4.8, "#edc")
    for x in (-21, 21):
        box(m, x, 40, 80, 4, 4, 21, BRASS)
    box(m, 0, 40, 98, 46, 5, 5, DARK)
    cover(m, 0, -18, 81)
    china(m, -8, 17, 81)
    return m


@model
def chandelier():
    """Two tiers of candle cups hang from the ceiling at z zero."""
    m = Model()
    box(m, 0, 0, -9, 31, 31, 9, BRASS)
    box(m, 0, 0, -115, 6, 6, 107, DARK)
    for z, width in ((-67, 21), (-93, 26), (-117, 14)):
        box(m, 0, 0, z, width, width, 13, BRASS)
    box(m, 0, 0, -133, 8, 8, 16, "*aec")
    for i in range(8):
        r, z = (64, -95) if i%2 == 0 else (39, -64)
        g = m.group((0, 0, z), yaw=i*45)
        box(g, r/2, 0, 0, r, 4, 5, BRASS)
        box(g, r, 0, -6, 6, 6, 22, BRASS)
        box(g, r, 0, 14, 18, 18, 4, GOLD)
        box(g, r, 0, 18, 11, 11, 19, GLASS, top="*fff")
        box(m.group((0, 0, z), yaw=i*45, detail="near"), r, 0, -21, 5, 5, 15, "*aed")
    return m


@model
def wall_lamp():
    """A green and gold sconce with a frosted tulip shade."""
    m = Model()
    box(m, 3, 0, 0, 6, 19, 46, PINE)
    box(m, 6, 0, 4, 3, 12, 38, BRASS)
    box(m, 18, 0, 10, 28, 6, 5, DARK)
    box(m, 30, 0, 5, 7, 7, 20, BRASS)
    box(m, 30, 0, 23, 18, 18, 5, GOLD)
    box(m, 30, 0, 28, 22, 22, 18, GLASS)
    box(m, 30, 0, 46, 28, 28, 9, "*ffe")
    box(m, 30, 0, 55, 29, 29, 3, BRASS, top=GLASS)
    return m


@model
def vase():
    """A porcelain vase with five cut flowers and their yellow hearts."""
    m = Model()
    for h, r, t, c in ((0, 17, 3, BRASS), (3, 20, 17, "#398"), (20, 14, 6, "#287"),
                        (26, 10, 6, "#398"), (32, 14, 3, GOLD)):
        box(m, 0, 0, h, r, r, t, c)
    for i, c in enumerate(("#e55", CREAM, "#c34", "#fa7", "#fcd")):
        g = m.group((0, 0, 32), yaw=72*i, pitch=(28, 36, 18, 40, 6)[i])
        h = 27 + i*2
        box(g, 0, 0, 0, 1.5, 1.5, h, "#483")
        box(g, 3, 0, 10, 8, 4, 4, "#682")
        box(g, 0, 0, h, 14, 7, 6, c)
        box(g, 0, 0, h-.4, 7, 14, 7, c)
        box(g, 0, 0, h+5, 5, 5, 3, GOLD)
    return m


def hands(m, x, z, length, running=False, long_color="#212"):
    """The short hand trails the long one, in the vertical plane facing +x."""
    for i, a in enumerate((-58, 53)):
        # On the platform the two trains count elapsed minutes and seconds.
        tick = ("step 6 60", "step 6 1")[i] if running else None
        g = m.group((x + i*2, 0, z), yaw=90, pitch=a, move=tick)
        color = long_color if i else "#212"
        box(g, 0, 0, -length*.16, length*(.18 - .07*i), 1.8, length*(.85 + .31*i), color)
    box(m, x+4, 0, z-3, 4, 6, 6, BRASS)


@model
def grandfather_clock():
    """A swinging brass pendulum between a carved foot and an enamel dial."""
    m = Model()
    box(m, 0, 0, 0, 49, 63, 18, DARK)
    box(m, 0, 0, 18, 51, 66, 5, WALNUT, top=BRASS)
    box(m, -7, 0, 23, 29, 49, 116, WALNUT, front="#321")
    for s in PAIRS:
        box(m, 13, s*23, 23, 15, 7, 116, WALNUT)
        box(m, 19, s*23, 28, 4, 4, 106, BRASS)
    pend = m.group((12, 0, 137), yaw=90, move="sway 7 0.55")
    box(pend, 0, 0, -87, 2.5, 3, 87, BRASS)
    box(pend, 0, 0, -95, 19, 6, 19, GOLD)
    box(pend, 0, -3, -91, 11, 3, 11, BRASS)
    box(m, 0, 0, 139, 49, 62, 64, WALNUT)
    box(m, 25, 0, 144, 3, 54, 54, BRASS, front="dial")
    hands(m, 28, 171, 22)
    box(m, 0, 0, 203, 54, 71, 7, DARK, top=BRASS)
    box(m, 0, 0, 210, 43, 43, 9, WALNUT)
    for s in PAIRS:
        box(m, 12, s*28, 210, 8, 8, 14, GOLD)
    return m


@model
def armchair():
    """A broad wingback in red velvet, with a row of covered buttons."""
    m = Model()
    legs(m, 32, 36, 9, 14, DARK)
    box(m, 0, 0, 14, 87, 92, 18, VELVET, bottom=DARK)
    box(m, 9, 0, 32, 72, 62, 17, ROSE)
    box(m, 45, 0, 36, 2, 60, 2, "#e87")
    for s in PAIRS:
        box(m, 1, s*40, 32, 80, 18, 27, VELVET)
        box(m, 3, s*40, 57, 84, 22, 13, ROSE)
        box(m, -32, s*40, 68, 32, 15, 32, VELVET)
        box(m, 45, s*40, 60, 2, 13, 7, "#a32")
    back = m.group((-32, 0, 31), pitch=-8)
    box(back, 0, 0, 0, 22, 76, 75, "#b33")
    box(back, 0, 0, 74, 20, 60, 8, ROSE)
    for y in (-19, 0, 19):
        box(back, 11, y, 44, 3, 4, 4, GOLD)
    return m


@model
def luggage_cart():
    """A porter's arch of polished brass over an improbable stack of luggage."""
    m = Model()
    castors(m, 28, 47, 9)
    box(m, 0, 0, 18, 72, 121, 9, BRASS, top=VELVET)
    for s in PAIRS:
        box(m, 0, s*54, 27, 6, 6, 120, BRASS)
        box(m.group((0, s*54, 146), yaw=90, pitch=-45*s), 0, 0, -2, 6, 6, 38, GOLD)
    box(m, 0, 0, 168, 6, 58, 6, GOLD)
    box(m, 0, 0, 174, 13, 13, 12, BRASS)
    for z, w, h, col in ((27, 95, 30, "#863"), (57, 80, 21, PINE), (78, 65, 36, "#934")):
        box(m, 0, 0, z, w*.6, w, h, col)
        for s in PAIRS:
            box(m, 0, w*.31*s, z+.3, w*.6+3, 5, h-.6, DARK)
        box(m, w*.3, 0, z+h*.4, 5, 14, 5, BRASS)
    return m


@model
def slippers():
    """Two soft house slippers awaiting feet of rather different sizes."""
    m = Model()
    for s in PAIRS:
        g = m.group((s*2, s*12, 0), yaw=180+s*8)
        box(g, 0, 0, 0, 34+2*s, 15, 3, DARK, top="#edc")
        box(g, 8, 0, 3, 18+2*s, 16, 8, VELVET, back="#422")
        box(g, 1, 0, 3, 5, 18, 10, CREAM)
        box(g, -1.8, 0, 3, 1, 12, 6, DARK)
        box(g, 10, 0, 11, 4, 6, 1, GOLD)
    return m


@model
def rope_barrier():
    """A red velvet rope with a shallow sag between two matching brass posts."""
    m = Model()
    for s in PAIRS:
        box(m, 0, s*80, 0, 32, 32, 6, DARK)
        box(m, 0, s*80, 6, 21, 21, 7, BRASS)
        box(m, 0, s*80, 13, 7, 7, 79, GOLD)
        box(m, 0, s*80, 84, 12, 12, 7, DARK)
        box(m, 0, s*80, 92, 15, 15, 14, BRASS, top=GOLD)
        g = m.group((0, s*77, 87), yaw=-90*s, pitch=29)
        box(g, 18, 0, -3, 38, 6, 6, ROSE)
        box(g, 4, 0, -4, 7, 8, 8, GOLD)
        box(m.group((0, s*45, 69), yaw=-90*s, pitch=9), 23, 0, -3, 47, 6, 6, ROSE)
    return m


@model
def pointing_hand():
    """An old-fashioned carved manicule, pointing to the reader's right."""
    m = Model()
    box(m, 5, -35, 0, 10, 28, 29, PINE)
    box(m, 6, -20, 0, 12, 10, 32, CREAM)
    box(m, 12, -20, 6, 3, 5, 5, BRASS)
    box(m, 6, -1, 4, 10, 30, 25, "#c85")
    box(m, 6, 29, 22, 9, 38, 7, "#ea7")
    box(m, 6, 48, 23, 7, 6, 5, "#ea7")
    for k in range(3):
        box(m, 9, 10+k*2, 4+k*6, 9, 13, 5, "#e96")
    box(m.group((6, -10, 27), yaw=90, pitch=60), 0, 0, 0, 7, 9, 22, "#fc8")
    return m


@model
def service_bell():
    """A single service bell, presented on a tasseled cushion."""
    m = Model()
    box(m, 0, 0, 0, 31, 40, 9, VELVET)
    box(m, 0, 0, 4, 33, 42, 2, GOLD)
    for s in PAIRS:
        box(m, 13, 21*s, 0, 5, 4, 6, BRASS)
    desk_bell(m, 0, 0, 9)
    return m


@model
def cloche():
    """One covered dinner plate for the serving hatch."""
    m = Model()
    cover(m, 0, 0, 0)
    return m


@model
def shoe_shine():
    """A boot rest, two tins and a stiff brush in a walnut box."""
    m = Model()
    box(m, 0, 0, 0, 35, 51, 19, WALNUT, front="wood")
    box(m, 0, 0, 18, 37, 53, 4, DARK)
    box(m, 19, 0, 12, 4, 8, 9, BRASS)
    box(m, 0, 0, 22, 11, 9, 16, WALNUT)
    rest = m.group((0, 0, 36), pitch=-15)
    box(rest, 0, 0, 0, 33, 15, 5, DARK, top=VELVET)
    for x, c in ((-8, IRON), (8, "#832")):
        box(m, x, 16, 22, 13, 13, 5, c, top=BRASS)
    box(m, 0, -17, 22, 23, 9, 6, "#322")
    box(m, 0, -17, 28, 25, 10, 3, "#c85")
    return m


# ANY MOMENT NOW. Sunny enamel, tomato red and the blue of the washing.
MINT, ENAMEL, SUN, TOMATO = "#8ca", "#eee", "#fa3", "#e42"
LEAF, LIME, SKY = "#386", "#7b4", "#5ac"


@model
def clothes_line():
    """Two shirts and one sock move independently on their pegs."""
    m = Model()
    for s in PAIRS:
        box(m, 0, s*147, 0, 8, 8, 217, "pale_wood")
        box(m, 0, s*147, 209, 10, 10, 11, MINT)
    box(m, 0, 0, 202, 2, 294, 2, "#ecb")
    for y, col, trim, freq in ((-87, "white_cloth", SKY, .23), (73, SKY, ENAMEL, .29)):
        g = m.group((0, y, 203), move="sway 9 %g" % freq)
        box(g, 0, 0, -76, 5, 55, 73, col)
        box(g, 0, 0, -13, 7, 19, 10, trim)
        for s in PAIRS:
            box(g, 0, s*35, -30, 6, 18, 24, col)
            box(g, 0, s*35, -31, 7, 19, 6, trim)
            box(g, 0, s*21, -9, 7, 4, 13, SUN)
        if y > 0:
            for h in (-67, -51, -35):
                box(g, 0, 0, h, 5.6, 55.5, 6, trim)
    sock = m.group((0, -13, 203), move="sway 16 0.37")
    box(sock, 0, 0, -41, 6, 14, 40, "#f64")
    box(sock, 0, -6, -45, 7, 26, 12, "#f64")
    box(sock, 0, -19, -45, 7, 7, 12, ENAMEL)
    box(sock, 0, 0, -10, 7, 15, 6, ENAMEL)
    box(sock, 0, 0, -5, 8, 4, 10, SUN)
    return m


@model
def kitchen_counter():
    """A deep enamel sink set into a continuous worktop, 92 cm high."""
    m = Model()
    box(m, 0, 0, 0, 60, 173, 12, PINE)
    box(m, -2, 0, 12, 65, 178, 71, "#497")
    for y in (-59, 0, 59):
        box(m, 32, y, 13, 5, 56, 70, MINT)
        box(m, 36, y, 67, 5, 25, 4, PINE)
    box(m, 0, -34, 83, 74, 115, 9, "#ecb", top="pale_wood")
    box(m, 0, 84, 83, 74, 15, 9, "#ecb", top="pale_wood")
    for x in PAIRS:
        box(m, x*30, 50, 83, 14, 53, 9, "#ecb")
    box(m, 0, 50, 83, 46, 53, 1, "#8ba", top="#699")
    box(m, 0, 50, 84, 7, 7, .5, IRON)
    box(m, -24, 50, 92, 6, 6, 31, RIM)
    box(m, -12, 50, 119, 29, 6, 6, "#bcd")
    box(m, 0, 50, 111, 6, 6, 9, RIM)
    for s in PAIRS:
        box(m, -24, 50+s*17, 92, 8, 8, 8, RIM, top=SKY if s>0 else TOMATO)
    return m


@model
def stove():
    """A lidded soup pot on one burner and a dish towel on the oven rail."""
    m = Model()
    box(m, 0, 0, 0, 60, 69, 8, IRON)
    box(m, 0, 0, 8, 68, 78, 79, "#ddc")
    box(m, 0, 0, 87, 72, 82, 5, IRON)
    box(m, 34, 0, 17, 5, 67, 42, "#788", front=IRON)
    box(m, 39, 0, 59, 6, 67, 5, RIM)
    box(m, 43, 15, 29, 4, 25, 36, "orange_cloth")
    box(m, 43, 15, 34, 5, 26, 4, CREAM)
    for y in (-27, -9, 9, 27):
        box(m, 36, y, 72, 7, 9, 9, PINE, top=CREAM)
    for y in PAIRS:
        box(m, 0, y*19, 92, 31, 31, 3, RIM, top="#544")
    box(m, 0, -15, 95, 36, 36, 24, TOMATO)
    for s in PAIRS:
        box(m, 0, -15+s*22, 111, 11, 10, 5, IRON)
    lid = m.group((0, -15, 119), yaw=90, pitch=5)
    box(lid, 0, 0, 0, 39, 39, 4, "#ecd")
    box(lid, 0, 0, 4, 27, 27, 4, "#f65")
    box(lid, 0, 0, 8, 8, 8, 6, IRON)
    return m


def bail(m, height, width, color):
    """A hoop handle that clears the lid below it."""
    for s in PAIRS:
        box(m, 0, s*width, height-17, 4, 4, 18, color)
    box(m, 0, 0, height, 5, width*2+4, 5, color)


@model
def kettle():
    """An orange whistling kettle with its spout cocked upwards."""
    m = Model()
    box(m, 0, 0, 0, 23, 24, 3, IRON)
    box(m, 0, 0, 3, 28, 28, 16, SUN)
    box(m, 0, 0, 19, 20, 20, 4, CREAM)
    box(m, 0, 0, 23, 6, 6, 5, IRON)
    bail(m, 34, 12, IRON)
    g = m.group((0, -11, 10), yaw=-90, pitch=36)
    box(g, 0, 0, 0, 9, 9, 18, SUN)
    box(g, 0, 0, 17, 10, 10, 4, RIM, top=IRON)
    return m


@model
def watering_can():
    """A mint watering can with two handles and a perforated rose."""
    m = Model()
    box(m, 0, 0, 0, 22, 33, 29, "#4b9")
    box(m, 0, 0, 26, 24, 35, 4, MINT, top=PINE)
    bail(m, 44, 12, PINE)
    box(m, 0, 28, 5, 5, 5, 21, PINE)
    for z in (4, 23):
        box(m, 0, 22, z, 5, 13, 5, PINE)
    spout = m.group((0, -12, 5), yaw=-90, pitch=48)
    box(spout, 0, 0, 0, 7, 7, 43, "#4b9")
    box(spout, 0, 0, 42, 13, 13, 6, SUN, top="#963")
    for x in PAIRS:
        for y in PAIRS:
            box(spout, x*3, y*3, 48, 2, 2, .6, "#432")
    return m


@model
def tomato_crate():
    """Slats low enough to see the tomatoes, one still green."""
    m = Model()
    box(m, 0, 0, 0, 46, 66, 6, WALNUT)
    box(m, 0, 0, 6, 40, 60, 10, "#912")
    legs(m, 20, 30, 5, 24, WALNUT)
    for s in PAIRS:
        for h in (6, 17):
            box(m, s*23, 0, h, 3, 67, 8, "#da7")
            box(m, 0, s*33, h, 46, 3, 8, "#ba7")
    for i in range(6):
        x, y = (i%2*2 - 1)*10, (i//2 - 1)*19
        z = (12, 16, 15, 11, 15, 13)[i]
        box(m, x, y, z, 17, 17, 16, (TOMATO, "#c32", LIME, TOMATO, "#d32", "#f64")[i])
        box(m, x, y, z+16, 6, 6, 3, "#583")
    return m


@model
def tomato_plant():
    """Twine ties the vine to a stake. The highest fruit is still green."""
    m = Model()
    box(m, 0, 0, 0, 34, 34, 28, "#a53")
    box(m, 0, 0, 24, 39, 39, 7, "#c74", top=DARK)
    box(m, -4, 0, 30, 4, 4, 126, "#ca7")
    box(m, 0, 0, 30, 5, 5, 107, "#592")
    for i, a in enumerate((70, -65, 165, 18, 108, -87, 19)):
        g = m.group((0, 0, 47+14*i), yaw=a, pitch=-22)
        box(g, 14, 0, 0, 31, 3, 4, "#581")
        box(g, 28, 0, 1, 18, 15, 5, LIME if i%2 else "#493")
        if i != 2:
            box(g, 20, 0, -14, 14, 14, 15, LIME if i==6 else TOMATO)
    for z in (66, 112):
        box(m, -2, 0, z, 10, 8, 3, "#eca")
    return m


@model
def apple_tree():
    """Weighted down to one side by a late crop of red apples."""
    m = Model()
    box(m, 0, 0, 0, 23, 24, 122, WALNUT)
    for i, a in enumerate((0, 90, 180, 270)):
        g = m.group((0, 0, 66+i*9), yaw=a, pitch=39)
        box(g, 0, 0, 0, 12, 12, 74, "#853")
        r = math.radians(a)
        x, y, z = 46*math.cos(r), 46*math.sin(r), 104+i*11
        box(m, x, y, z, 73, 75, 66, "canopy", top="#7a4")
        for j in PAIRS:
            box(m, x+35*math.cos(r)+j*19*math.sin(r), y+35*math.sin(r)-j*19*math.cos(r),
                z + 13 + 11*j, 15, 15, 15, TOMATO if j < 0 else "#e54")
    box(m, 0, 0, 160, 92, 89, 61, "canopy", top=LIME)
    box(m, -9, -2, 208, 57, 53, 33, "canopy")
    return m


@model
def beehive():
    """Two striped bees orbit the landing board in opposite directions."""
    m = Model()
    legs(m, 20, 24, 7, 21, DARK)
    box(m, 5, 0, 20, 72, 62, 6, "#ca6")
    box(m, 26, 0, 26, 4, 32, 6, DARK)
    for i, c in enumerate((SUN, "#ed9", "#fb3")):
        box(m, 0, 0, 26+i*22, 51, 57, 22, c)
        box(m, 26, 0, 38+i*22, 5, 19, 5, "#a63")
        box(m, 0, 0, 46+i*22, 52, 58, 2, "#c84")
    box(m, 0, 0, 92, 64, 72, 8, PINE)
    box(m, 0, 0, 100, 45, 56, 6, MINT)
    for z, speed, r in ((43, 85, 57), (81, -124, 69)):
        g = m.group((0, 0, z), yaw=30, move="spin %d" % speed, detail="near")
        box(g, r, 0, 0, 8, 13, 8, SUN)
        box(g, r, 0, -.5, 9, 4, 9, IRON)
        box(g, r, math.copysign(8, speed), 1, 7, 5, 7, DARK)
        box(g, r, 0, 8, 20, 6, 3, "#cef")
    return m


@model
def hammock():
    """A slung striped bed, swaying as a whole about its two knots."""
    m = Model()
    for s in PAIRS:
        box(m, 0, s*154, 0, 93, 16, 9, WALNUT)
        box(m, 0, s*154, 9, 11, 11, 128, "#b85")
        box(m, 0, s*154, 119, 15, 15, 8, DARK)
    cloth = m.group((0, 0, 123), move="sway 7 0.23")
    for i, (y, z, width) in enumerate(((0,-71,77), (38,-66,75), (70,-55,70), (100,-38,60), (122,-20,37))):
        for s in PAIRS if i else (1,):
            box(cloth, 0, y*s, z, width, 46 if i<2 else 30, (6, 12, 18, 21, 19)[i], ("#2a9", CREAM, SUN, "#e64", "#fb4")[i])
            if i == 4:
                box(cloth, 0, s*142, -4, 8, 24, 6, "#edc")
    return m


@model
def stool():
    """A short kitchen stool with a bright orange seat and two footrests."""
    m = Model()
    legs(m, 13, 13, 5, 42, "#ba7")
    for s in PAIRS:
        box(m, 13*s, 0, 15, 4, 26, 4, "#a74")
    box(m, 0, 0, 42, 39, 39, 7, "#e63", top=SUN)
    return m


def drum(m, cable, cheek):
    """Coils on a spindle, with a square crank on the near cheek."""
    box(m, 0, 0, 0, 56, 62, 7, IRON)
    for s in PAIRS:
        box(m, 23*s, 0, 7, 6, 9, 34, RIM)
        box(m, 18*s, 0, 11, 5, 56, 56, cheek)
    for x in (-13, -6.5, 0, 6.5, 13):
        box(m, x, 0, 16, 6, 46, 46, cable)
    box(m, 27, 0, 33, 8, 13, 13, IRON)
    box(m, 32, 7, 36, 4, 22, 6, RIM)
    box(m, 40, 16, 36, 13, 6, 6, DARK)


@model
def hose_reel():
    """A garden hose with a long loose end and a brass nozzle."""
    m = Model()
    drum(m, "#3a6", SUN)
    box(m, 13, 29, 4, 6, 9, 41, "#3a6")
    box(m, 13, 55, 0, 6, 56, 6, "#3a6")
    box(m, 13, 84, 0, 9, 18, 9, BRASS, left=DARK)
    return m


def rotor(m, x, z, span, color, speed):
    """Three paddles on a horizontal spindle, just clear of its mounting."""
    for angle in (0, 120, 240):
        blade = m.group((x, 0, z), yaw=90, pitch=angle+17, move="roll %g" % speed if speed else None)
        box(blade, 0, 0, span*.13, span*.22, 3, span*.47, color)
        box(blade, span*.08, 0, span*.46, span*.53, 4, span*.46, color)
    box(m, x+1, 0, z-span*.21, 10, span*.42, span*.42, PINE, front=SUN)


def extractor(speed):
    """The wheel's extractor with a deep orange surround."""
    m = Model()
    box(m, 5, 0, 0, 10, 94, 94, PINE)
    box(m, 10, 0, 5, 3, 84, 84, IRON)
    for s in PAIRS:
        box(m, 14, s*45, 0, 13, 6, 94, SUN)
        box(m, 14, 0, 44+44*s, 13, 84, 6, SUN)
    rotor(m, 15, 47, 40, "#bee", speed)
    return m


@model
def wall_fan():
    """It turns, whatever happens."""
    return extractor(156)


@model
def radio():
    """A transistor radio with a tuning scale, a bent aerial and a carrying strap."""
    m = Model()
    box(m, 0, 0, 0, 18, 44, 28, "#d53")
    box(m, 9, -7, 3, 2, 24, 22, GOLD, front="grille")
    box(m, 9, 14, 16, 2, 12, 9, CREAM, front=IRON)
    box(m, 11, 13, 17, 1, 2, 7, "*fa4")
    box(m, 11, 14, 4, 5, 8, 8, "#543", front=CREAM)
    for s in PAIRS:
        box(m, 0, s*16, 28, 3, 3, 11, DARK)
    box(m, 0, 0, 37, 4, 35, 3, DARK)
    aerial = m.group((-6, -18, 27), yaw=-90, pitch=33)
    box(aerial, 0, 0, 0, 1.5, 1.5, 44, RIM)
    box(aerial, 0, 0, 43, 3, 3, 3, SUN)
    return m


@model
def bird_mobile():
    """One balanced mobile of folded birds, turning slowly under the ceiling."""
    m = Model()
    box(m, 0, 0, -46, 1.7, 1.7, 46, "#ba8")
    g = m.group((0, 0, -46), move="spin 14")
    box(g, 0, 0, -2, 3, 116, 4, "#ba8")
    box(g, 0, 0, -2, 78, 3, 4, "#ba8")
    for x, y, h, color, facing in ((0, -54, 43, CREAM, 1), (0, 54, 34, "#fa4", -1),
                                    (-35, 0, 54, "#f86", 1), (35, 0, 28, "#9dd", -1)):
        box(g, x, y, -h, 1.4, 1.4, h, "#edc")
        box(g, x, y, -h-4, 26, 6, 7, color)
        box(g, x+11*facing, y, -h+2, 6, 6, 8, color)
        box(g, x+16*facing, y, -h+5, 5, 3, 3, TOMATO)
        for s in PAIRS:
            box(g, x-2*facing, y+8*s, -h, 13, 12, 3, color)
            box(g, x-6*facing, y+14*s, -h+2, 10, 6, 6, color)
    return m


@model
def wind_chime():
    """Five tubes of different lengths, with a leaf-shaped wooden clapper."""
    m = Model()
    box(m, 0, 0, -29, 2, 2, 29, DARK)
    box(m, 0, 0, -33, 34, 34, 6, BRASS, top=GOLD)
    for i in range(5):
        a = 72*i
        t = math.radians(a)
        g = m.group((13*math.cos(t), 13*math.sin(t), -33), yaw=a, move="sway 5 %g" % (.21+i*.03))
        length = 31 + (i*13)%24
        box(g, 0, 0, -10, 1.4, 1.4, 10, DARK)
        box(g, 0, 0, -10-length, 6, 6, length, GOLD if i%2 else "#def", bottom=IRON)
        box(g, 0, 0, -8-length, 7, 7, 4, "*986" if i%2 else "*789")
    g = m.group((0, 0, -33), move="sway 6 0.26")
    box(g, 0, 0, -80, 1.5, 1.5, 80, DARK)
    box(g, 0, 0, -35, 12, 12, 6, WALNUT)
    box(g, 0, 0, -84, 4, 14, 19, "#8ed")
    return m


@model
def bed():
    """The quilt top is at 50 cm. Place sleepy_robot there, facing the foot (+x)."""
    m = Model()
    legs(m, 91, 46, 8, 22, WALNUT)
    box(m, -100, 0, 0, 8, 107, 83, "pale_wood")
    box(m, 0, 0, 22, 203, 108, 8, "#a74")
    box(m, 0, 0, 30, 195, 102, 15, CREAM)
    box(m, 19, 0, 45, 159, 106, 5, "patchwork")
    for s in PAIRS:
        box(m, 19, s*53, 23, 160, 3, 25, "patchwork")
    box(m, -55, 0, 49, 13, 108, 2, MINT)
    box(m, -78, 0, 45, 34, 72, 9, "white_cloth")
    return m


@model
def sleepy_robot():
    """From supine to sitting, pivoting about the hips with the key still in hand."""
    return robot_pose("waking")


def robot_pose(pose):
    """Share the head, chest and legs between the moving toy and its tableaux."""
    m = Model()
    for s in PAIRS:
        box(m, 19, 10*s, 2, 42, 14, 16, "#599")
        box(m, 41, 10*s, 0, 15, 16, 23, PINE, front="#ec9")
    g = m.group((0, 0, 18), pitch=0 if pose == "stretching" else -90,
                move="tilt 90" if pose == "waking" else None)
    box(g, 0, 0, -7, 23, 32, 40, SUN)
    box(g, 11, 0, 9, 3, 19, 14, "#b63", front=CREAM)
    box(g, 0, 0, 33, 14, 16, 7, IRON)
    box(g, 0, 0, 39, 28, 43, 30, "#edb")
    box(g, 14, 0, 44, 3, 35, 20, IRON)
    for s in PAIRS:
        box(g, 0, 22*s, 50, 12, 6, 13, "#d73")
        if pose == "stretching":
            box(g, 16, s*8, 49, 1.5, 6, 10, "*9fc")
        else:
            box(g, 16, s*8, 52, 1.5, 9, 2, "*8ec")
        if pose != "waking":
            continue
        box(g, 0, s*22, 4, 16, 11, 24, "#599")
        box(g, 14, s*22, 4, 21, 10, 11, "#edb")
        box(g, 24, s*22, 3, 9, 13, 13, PINE)
    if pose != "waking":
        return m
    # The key's open bow can be read from the foot of the bed in either pose.
    box(g, 25, 21, 9, 4, 38, 4, GOLD)
    for y in (4, 12):
        box(g, 25, y, 1, 4, 4, 8, BRASS)
    for h in (1, 17):
        box(g, 25, 47, h, 4, 20, 4, GOLD)
    for y in (39, 55):
        box(g, 25, y, 5, 4, 4, 12, GOLD)
    return m


@model
def door_sign():
    """A small painted sun on a plaque hung from a single nail."""
    m = Model()
    box(m, 4, 0, 52, 8, 4, 4, BRASS)
    for s in PAIRS:
        cord = m.group((5, 0, 54), yaw=90, pitch=-s*39)
        box(cord, 0, 0, -32, 2, 2, 32, DARK)
    g = m.group((5, 0, 29.2), move="sway 4 0.19")
    box(g, 0, 0, -29, 5, 56, 29, WALNUT, front=PINE)
    box(g, 3, 0, -21, 2, 12, 12, SUN)
    for i in range(8):
        a = math.radians(i*45)
        box(g, 3, 11*math.cos(a), -16.5+11*math.sin(a), 2, 3, 3, GOLD)
    return m


# ONE MOMENT. Cold metal, warm interiors and suspended gestures. The old
# suitcase at index 1 is the smallest of the station's three cases.
SNOW, WINTER, LEATHER = "#def", "#578", "#953"


@model
def steamer_trunk():
    """An ocean-going trunk with brass corners and a hasp."""
    m = Model()
    box(m, 0, 0, 0, 52, 98, 57, PINE)
    box(m, 0, 0, 40, 54, 100, 4, DARK)
    for s in PAIRS:
        box(m, 0, s*34, 0, 55, 7, 59, LEATHER)
        for z in (0, 49):
            box(m, 0, s*45, z, 53, 10, 9, BRASS)
        box(m, 0, s*51, 22, 21, 7, 6, DARK)
    box(m, 28, 0, 31, 6, 12, 15, GOLD, front=BRASS)
    box(m, 31, 0, 35, 2, 3, 6, DARK)
    return m


@model
def hatbox():
    """A winter-blue hatbox tied in a conspicuously wide red ribbon."""
    m = Model()
    box(m, 0, 0, 0, 41, 46, 33, WINTER)
    box(m, 0, 0, 31, 45, 50, 7, "#8ab", top="#bcd")
    box(m, 0, 0, 0, 46, 7, 39, ROSE)
    for s in PAIRS:
        g = m.group((0, 0, 39), yaw=90*s, pitch=-24)
        box(g, 8, 0, 0, 15, 7, 6, ROSE)
    box(m, 0, 0, 38, 9, 8, 6, VELVET)
    return m


@model
def station_cart():
    """A low railway barrow, with the last piece of luggage still on it."""
    m = Model()
    castors(m, 31, 54, 12)
    box(m, 0, 0, 24, 79, 149, 9, PINE, top="wood")
    for s in PAIRS:
        box(m, s*32, -67, 33, 6, 6, 72, PINE)
        box(m, s*32, -67, 81, 7, 7, 6, BRASS)
    box(m, 0, -67, 102, 78, 8, 8, WALNUT)
    box(m, 0, 70, 33, 71, 6, 14, PINE)
    case(m, -14, -7, 33, "#923", DARK)
    return m


def station_time(running):
    """The two clocks start at the same instant. Only one leaves it behind."""
    m = Model()
    box(m, 0, 0, -45, 8, 8, 45, PINE)
    box(m, 0, 0, -7, 27, 27, 7, IRON)
    box(m, 0, 0, -46, 21, 42, 9, BRASS)
    box(m, 0, 0, -147, 23, 103, 103, PINE)
    box(m, 12, 0, -143, 4, 95, 95, BRASS, front="dial")
    box(m, -12, 0, -143, 4, 95, 95, IRON, back=PINE)
    hands(m, 16, -95.5, 40, running, "#b22")
    return m


@model
def station_clock():
    """Frozen between two ticks."""
    return station_time(False)


@model
def ticking_clock():
    """A clock that ticks once a second, with a shorter hand counting minutes."""
    return station_time(True)


@model
def gas_lamp():
    """A warm four-paned lantern under a cap of snow."""
    m = Model()
    for z, r, h, col in ((0, 44, 8, IRON), (8, 32, 11, PINE), (19, 23, 38, PINE),
                         (57, 25, 5, BRASS), (62, 13, 143, PINE), (205, 19, 9, BRASS),
                         (214, 30, 8, IRON), (222, 46, 6, PINE), (228, 38, 51, GLASS),
                         (279, 55, 7, PINE), (286, 48, 5, SNOW), (291, 32, 8, SNOW),
                         (299, 13, 11, IRON)):
        box(m, 0, 0, z, r, r, h, col)
    legs(m, 19, 19, 5, 51, PINE, 228)
    box(m, 0, 0, 263, 42, 42, 4, BRASS)
    return m


@model
def signal_mast():
    """A semaphore above a narrow inspection ladder. Its arm rises on signal."""
    m = Model()
    box(m, 0, 0, 0, 47, 54, 19, IRON)
    box(m, 0, 0, 19, 19, 17, 321, "#ccc")
    for z in (20, 114, 208):
        box(m, 0, 0, z, 20, 18, 47, "#344")
    for y in (-33, -10):
        box(m, -5, y, 15, 4, 4, 281, PINE)
    ladder = m.group(detail="near")
    for i in range(11):
        box(ladder, -5, -21, 37+24*i, 4, 25, 4, RIM)
    arm = m.group((14, 0, 283), yaw=90, move="tilt -44")
    box(arm, 52, 0, -12, 149, 9, 24, "#e43")
    box(arm, 96, 0, -13, 18, 10, 26, CREAM)
    box(m, 19, 0, 271, 9, 24, 24, IRON, front=BRASS)
    box(m, 0, 0, 314, 33, 31, 32, IRON, top=SNOW)
    for state, c in (("awake", "*5fb"), ("asleep", "*f43")):
        box(m.group(move=state), 18, 0, 320, 7, 20, 20, c)
    return m


@model
def ticket_window():
    """An unstaffed counter with brass bars, a speaking slot and two tickets."""
    m = Model()
    box(m, 4, 0, 0, 8, 162, 158, PINE)
    box(m, 9, 0, 13, 5, 138, 122, IRON)
    for s in PAIRS:
        box(m, 14, s*73, 4, 11, 9, 146, "#586")
    box(m, 22, 0, 0, 44, 173, 9, WALNUT, top="#b85")
    box(m, 12, 0, 136, 24, 174, 19, DARK, front=BRASS)
    for i in range(-4, 5):
        h = 45 if abs(i) < 2 else 9
        box(m, 15, i*15, h, 4, 4, 137-h, BRASS)
    box(m, 15, 0, 41, 5, 62, 6, GOLD)
    box(m, 15, 0, 103, 5, 139, 5, BRASS)
    box(m, 31, 0, 9, 21, 42, 3, BRASS, top=IRON)
    for i in (0, 1):
        box(m.group((31, 35+i*5, 9+i), yaw=15-24*i), 0, 0, 0, 9, 18, 1, "#edb")
    return m


@model
def iron_stove():
    """The waiting room stove with its pipe turning back towards the wall."""
    m = Model()
    legs(m, 25, 29, 8, 17, IRON)
    box(m, 0, 0, 17, 63, 74, 10, PINE)
    box(m, 0, 0, 27, 57, 68, 71, "#345")
    box(m, 0, 0, 98, 65, 76, 8, IRON)
    box(m, 31, 0, 46, 9, 50, 38, IRON)
    box(m, 36, 0, 51, 3, 38, 25, "*d52")
    for y in (-12, 0, 12):
        box(m, 39, y, 50, 4, 5, 27, IRON)
    box(m, 37, 24, 70, 9, 14, 6, BRASS)
    box(m, -10, 0, 106, 21, 21, 103, IRON)
    box(m, -33, 0, 189, 67, 21, 21, IRON)
    for z in (109, 170):
        box(m, -10, 0, z, 24, 24, 6, "#567")
    return m


def tipped_cup(m, tilt):
    """Keep the same handle, saucer and rim in the two moments of the spill."""
    box(m, 0, -6, 0, 25, 25, 2, "#ccd", top=CREAM)
    g = m.group((0, -9, 9), yaw=90, pitch=tilt)
    # The handle points up. The lip is hollow on the side facing the spill.
    box(g, 0, 0, 0, 10, 10, 2, "#abd")
    box(g, 0, 0, 2, 13, 13, 11, CREAM)
    box(g, 0, 0, 12, 14, 14, 2, WINTER, top="#742")
    box(g, -11, 0, 3, 2, 3, 9, CREAM)
    for h in (3, 10):
        box(g, -8, 0, h, 6, 3, 2, CREAM)


@model
def spilled_tea():
    """A single ribbon of tea, still joined to the lip of the falling cup."""
    m = Model()
    tipped_cup(m, 78)
    tea = m.group((0, 4, 9), yaw=90, pitch=-23)
    box(tea, 5, 0, -2, 13, 7, 4, "#b52")
    box(tea, 13, 0, 0, 7, 4, 3, "#d72")
    return m


@model
def pigeon():
    """Mid-upstroke above the platform, pink feet tucked under a barred tail."""
    m = Model()
    box(m, 0, 0, 6, 29, 15, 13, "#89a")
    box(m, 12, 0, 13, 12, 13, 12, "#477")
    box(m, 15, 0, 22, 12, 11, 10, WINTER)
    box(m, 23, 0, 23, 6, 5, 4, "#d94")
    box(m.group((-12, 0, 12), pitch=12), -9, 0, 0, 19, 17, 4, "#456")
    for s in PAIRS:
        box(m, 18, s*5.6, 27, 3, 1.2, 3, IRON, top=SUN)
        box(m, -8, s*4, 4, 10, 2, 2, "#c65")
        g = m.group((1, s*5, 13), yaw=90*s, pitch=-42)
        box(g, 10, 0, -2, 21, 19, 6, "#9ab")
        box(g, 26, s*3, -1, 14, 16, 4, "#abc")
        for r in (17, 23):
            box(g, r, s*2, -2.5, 3, 17, 7, "#455")
        for i in range(3):
            box(g, 34-i*2, s*(8-5*i), 0, 15-2*i, 5, 2, "#567")
    return m


@model
def newspaper():
    """Two pages caught opening in the air at a shallow V."""
    m = Model()
    for s in PAIRS:
        g = m.group((0, 0, 5), yaw=90*s, pitch=-18)
        box(g, 20, 0, 0, 41, 52, 1, "#edc", top="gazette", bottom="gazette")
    return m


@model
def blown_umbrella():
    """The wind has lifted the rim of the canopy far above its ferrule."""
    m = Model()
    box(m, 0, 0, 0, 4, 4, 91, DARK)
    box(m, 0, -6, 0, 5, 16, 5, LEATHER)
    box(m, 0, -12, 2, 5, 5, 12, LEATHER)
    box(m, 0, 0, 76, 33, 33, 6, "#534")
    for i in range(8):
        g = m.group((0, 0, 76), yaw=i*45, pitch=-32-i%3*5)
        box(g, 26, 0, -2, 35, 20, 4, "#933")
        box(g, 55, 0, -2, 33, 35, 4, "#a35" if i%2 else ROSE)
        box(g, 38, 0, 2, 78, 3, 3, IRON)
    return m


@model
def sledge():
    """A child's red runners under three wood slats and a pull cord."""
    m = Model()
    for s in PAIRS:
        box(m, 0, s*19, 0, 88, 6, 7, ROSE)
        box(m.group((43, s*19, 4), pitch=-46), 13, 0, -3, 28, 6, 6, ROSE)
        for x in (-31, 26):
            box(m, x, s*19, 7, 6, 6, 14, ROSE)
        box(m, 28*s, 0, 21, 13, 48, 4, VELVET)
        # The two lengths of cord meet just above the snow between the runners.
        box(m.group((60, s*19, 22), yaw=-s*35.2, pitch=32.5), 19.5, 0, -1, 39, 2, 2, DARK)
    for y in (-16, 0, 16):
        box(m, -3, y, 25, 96, 14, 5, "#dc9", top="pale_wood")
    return m


@model
def snow_shovel():
    """A broad red blade with a dusting of snow along its steel lip."""
    m = Model()
    box(m, 0, 0, 0, 6, 58, 37, ROSE)
    box(m, 4, 0, 0, 16, 58, 6, RIM, top=SNOW)
    for s in PAIRS:
        box(m, 4, s*27, 6, 11, 4, 31, VELVET)
    box(m, 1, 0, 20, 8, 9, 28, IRON)
    box(m, 0, 0, 47, 6, 6, 82, "#ca8")
    box(m, 0, 0, 126, 6, 20, 4, IRON)
    for s in PAIRS:
        box(m, 0, 8*s, 130, 5, 4, 12, IRON)
    box(m, 0, 0, 142, 6, 20, 5, ROSE)
    return m


@model
def lost_glove():
    """One striped wool glove set on an iron post where it can be found."""
    m = Model()
    box(m, 0, 0, 0, 29, 29, 9, IRON)
    box(m, 0, 0, 9, 13, 13, 90, PINE)
    box(m, 0, 0, 88, 18, 18, 6, BRASS)
    box(m, 0, 0, 99, 23, 23, 6, PINE, top=SNOW)
    g = m.group((0, 0, 105), yaw=90, pitch=11)
    box(g, 0, 0, 0, 16, 18, 18, "#c34")
    box(g, 0, 0, 2, 17, 19, 5, CREAM)
    for i, h in enumerate((9, 14, 16, 12)):
        box(g, i*4.5-6.75, 0, 18, 3.8, 9, h, "#d45")
    box(g, -11, 0, 11, 7, 8, 11, "#d45")
    return m


@model
def station_bell():
    """The platform bell and its motionless pull hanging from a wall bracket."""
    m = Model()
    box(m, 4, 0, 32, 8, 17, 58, PINE)
    box(m, 23, 0, 84, 46, 9, 8, IRON)
    box(m, 40, 0, 68, 7, 7, 17, DARK)
    for h, w, t, color in ((41, 43, 6, GOLD), (47, 34, 8, BRASS), (55, 28, 12, BRASS), (67, 19, 6, GOLD)):
        box(m, 40, 0, h, w, w, t, color, bottom=DARK)
    box(m, 40, 0, 31, 9, 9, 12, DARK)
    box(m, 40, 0, 4, 3, 3, 29, "#eb8")
    box(m, 40, 0, 0, 7, 7, 9, ROSE)
    return m


# BACK IN FIVE. Objects for the desk sit on z = 0, ready to add at z = 77 cm.
PAPER, PUTTY, INK = "#edc", "#ba9", "#223"


@model
def desk():
    """A shallow drawer on the right, a run of three on the left."""
    m = Model()
    box(m, 0, 0, 72, 89, 185, 5, "#955", top="pale_wood")
    box(m, -36, 0, 35, 6, 177, 37, WALNUT)
    for x in PAIRS:
        box(m, 34*x, 82, 0, 7, 7, 72, "#555")
    box(m, 0, -60, 0, 74, 51, 72, DARK)
    for i in range(3):
        box(m, 37, -60, 5+i*22, 7, 48, 20, "#a75")
        box(m, 42, -60, 17+i*22, 5, 17, 4, IRON)
    box(m, 0, 27, 58, 79, 117, 14, WALNUT)
    box(m, 41, 27, 63, 5, 17, 4, IRON)
    return m


@model
def desk_lamp():
    """The signal lights the bulb and changes the glass of the banker's shade."""
    m = Model()
    box(m, 0, 0, 0, 23, 25, 4, DARK)
    box(m, 0, 0, 4, 16, 18, 3, BRASS)
    box(m, -5, 0, 7, 4, 4, 32, BRASS)
    box(m, -5, 0, 36, 5, 43, 4, BRASS)
    for s in PAIRS:
        box(m, 1, s*20, 36, 15, 4, 4, BRASS)
    for move, shade, bulb in (("asleep", "#174", "#ca9"), ("awake", "*2c8", "*fea")):
        g = m.group((7, 0, 38), pitch=9, move=move)
        box(g, 0, 0, -8, 16, 30, 5, bulb)
        box(g, 0, 0, -5, 24, 36, 10, shade, bottom=bulb, left=PINE, right=PINE)
        box(g, 0, 0, -5, 25, 37, 1.5, BRASS, bottom=bulb)
        box(g, 0, 0, 5, 16, 32, 5, "#285" if move == "asleep" else "*198")
    box(m, 6, 16, 16, 1.3, 1.3, 17, GOLD)
    box(m, 6, 16, 14, 4, 4, 4, BRASS)
    return m


@model
def wooden_chair():
    """A plain chair with a bent-back crest and three vertical slats."""
    m = Model()
    legs(m, 20, 21, 5, 42, WALNUT)
    box(m, 0, 0, 42, 50, 51, 5, "#a74", top="wood")
    g = m.group((-21, 0, 47), pitch=-7)
    for s in PAIRS:
        box(g, 0, s*21, -1, 6, 6, 48, WALNUT)
    for y in (-10, 0, 10):
        box(g, 0, y, 0, 3, 6, 37, "#a75")
    box(g, 0, 0, 36, 7, 51, 12, "#a74")
    return m


@model
def monitor():
    """A deep CRT case, a green terminal and a keyboard on the same footprint."""
    m = Model()
    box(m, -11, 0, 0, 39, 48, 6, PUTTY)
    box(m, -11, 0, 6, 25, 28, 5, "#776")
    box(m, -21, 0, 11, 39, 49, 38, "#ba9")
    box(m, -2, 0, 9, 20, 63, 50, "#ddc")
    box(m, 8, 0, 16, 3, 54, 40, "#665", front=INK)
    box(m, 10, 0, 19, 2, 48, 34, INK, front="phosphor")
    box(m, 9, 22, 11, 3, 6, 3, PINE, front="*5f9")
    for s in PAIRS:
        for i in range(4):
            box(m, -30+i*5, 24.5*s, 26, 2, 1, 18, "#776")
    box(m, 28, 0, 0, 24, 59, 5, "#ccb", top="keycaps")
    box(m, 29, 39, 0, 15, 9, 6, "#ccb")
    return m


@model
def mug():
    """A chipped blue mug of cold coffee."""
    m = Model()
    box(m, 0, 0, 0, 15, 15, 16, "#39b")
    box(m, 0, 0, 15, 16, 16, 2, CREAM, top="#321")
    for h in (3, 12):
        box(m, 0, 11, h, 4, 8, 3, "#8ce")
    box(m, 0, 15, 3, 4, 3, 12, "#8ce")
    box(m, 8, -4, 14, 1, 3, 3, "#555")
    return m


@model
def papers():
    """The corners of three printouts escape from two uneven stacks."""
    m = Model()
    for s in PAIRS:
        for i in range(3+s):
            g = m.group((s*3, 16*s, 4*i), yaw=(3, -6, 9, -1)[i]*s)
            box(g, 0, 0, 0, 34, 25, 4, ("#dcb", PAPER, "#edb", "#ddc")[i])
            box(g, 0, 0, 3.5, 34.5, 25.5, .5, CREAM)
    note = m.group((3, 16, 16), yaw=13)
    box(note, 2, -5, 0, 11, 12, .7, "#fe7")
    box(note, 2, 6, 0, 21, 2, 2, "#357")
    return m


@model
def binders():
    """A shelf of labelled binders with a gap left by a borrowed volume."""
    m = Model()
    box(m, 17, 0, 0, 34, 146, 5, WALNUT, top="wood")
    for s in PAIRS:
        box(m, 13, 70*s, 5, 26, 5, 38, "#964")
    labels = m.group(detail="near")
    for i, color in enumerate((WINTER, "#478", PINE, PINE, "#b54", "#c75", None, "#776", "#468", PINE, "#787")):
        if color:
            y = i*12-60
            h = 33+i%3*3
            box(m, 16, y, 5, 29, 11, h, color, top=PAPER)
            box(labels, 31, y, h-9, 1.5, 8, 11, PAPER)
            box(labels, 31, y, 12, 1.5, 4, 4, INK)
    return m


@model
def server_rack():
    """Nine trays. Each activity lamp turns its bright face in and out of view."""
    m = Model()
    box(m, -4, 0, 0, 75, 75, 205, "#344")
    box(m, 34, 0, 5, 5, 66, 195, INK)
    lamps = m.group(detail="near")
    for i in range(9):
        z = i*21 + 10
        box(m, 37, 0, z, 6, 62, 18, "#567", front="metal")
        box(m, 40, -6, z+4, 3, 44, 10, IRON, front=INK)
        box(lamps, 42, 23, z+8, 3, 5, 5, "*fb5" if i == 6 else "*4d9")
        led = m.group((42, 14, z+10), move="tick 180 %g" % (.17 + (i*7)%9*.08), detail="near")
        box(led, 0, 0, -2, 3, 5, 4, "#233", front="*6fb")
    return m


@model
def cable_drum():
    """A heavy reel of black cable with a loose orange plug."""
    m = Model()
    drum(m, "#323", "#a75")
    for s in PAIRS:
        box(m, 20.6, 17*s, 52, 1, 11, 7, INK)
        box(m, 20.6, 17*s, 21, 1, 11, 7, INK)
    box(m, 12, -27, 9, 7, 6, 35, INK)
    box(m, 12, -30, 5, 10, 10, 15, "#e73")
    for s in PAIRS:
        box(m, 12+s*3, -30, 0, 2, 2, 5, RIM)
    return m


@model
def coat_hook():
    """A blue work coat with one sleeve tucked into a pocket."""
    m = Model()
    box(m, 4, 0, 97, 8, 17, 18, WALNUT)
    box(m, 10, 0, 102, 14, 4, 5, BRASS)
    box(m, 15, 0, 105, 4, 4, 8, BRASS)
    box(m, 12, 0, 0, 12, 46, 99, "#468")
    for s in PAIRS:
        box(m, 14, 8*s, 92, 15, 15, 13, "#568")
        box(m, 19, 13*s, 24, 4, 16, 19, "#579", top=PUTTY)
        g = m.group((13, s*24, 94), yaw=90*s, pitch=-7)
        box(g, 0, 0, -40, 14, 15, 41, "#346")
    box(m, 13, -29, 26, 14, 14, 29, "#346")
    box(m.group((17, 29, 55), yaw=90, pitch=39), 0, 0, -23, 12, 14, 27, "#346")
    for z in range(32, 90, 15):
        box(m, 19, 0, z, 2, 3, 3, PUTTY)
    return m


@model
def desk_fan():
    """A little three-bladed fan in an open square wire cage."""
    m = Model()
    box(m, 0, 0, 0, 25, 32, 5, "#677")
    box(m, -6, 0, 5, 6, 6, 27, "#677")
    box(m, -5, 0, 27, 17, 14, 14, PINE)
    rotor(m, 5, 34, 18, "#adb", 244)
    for s in PAIRS:
        box(m, 6, s*20, 13, 9, 2, 43, RIM)
        box(m, 6, 0, 33+20*s, 9, 40, 2, RIM)
        box(m, 0, 10*s, 33, 2, 20, 2, RIM)
    return m


@model
def cot():
    """A narrow iron cot with a blanket folded down to the foot."""
    m = Model()
    legs(m, 92, 37, 5, 40, IRON)
    box(m, 0, 0, 32, 191, 79, 6, "#555")
    box(m, 0, 0, 38, 188, 76, 15, "#cbc", top="white_cloth")
    for s in PAIRS:
        box(m, -92, s*37, 40, 5, 5, 30, IRON)
    box(m, -92, 0, 69, 6, 79, 6, IRON)
    box(m, -69, 2, 53, 36, 60, 11, "white_cloth")
    for i in range(3):
        box(m, 61+i, 0, 53+i*5, 47, 66-i, 5, ("#568", "#457", "#678")[i])
    for x in (46, 53):
        box(m, x, 0, 63, 4, 65, 6, "#da7")
    return m


@model
def calendar():
    """A circled date, a curled edge and the red pencil still in its loop."""
    m = Model()
    box(m, 2, 0, 0, 4, 47, 55, "#855")
    box(m, 5, 0, 2, 3, 43, 48, PAPER, front="month")
    box(m, 7, 0, 3, 4, 43, 3, "#db9", top=PAPER)
    for s in PAIRS:
        box(m, 5, s*12, 47, 7, 3, 10, RIM)
    box(m, 5, 24, 13, 4, 5, 6, DARK)
    box(m, 5, 25, 7, 3, 3, 24, "#c43", top="#edb")
    return m


@model
def wastebasket():
    """Five crumpled balls, including the one that missed."""
    m = Model()
    box(m, 0, 0, 0, 29, 29, 23, "#567")
    box(m, 0, 0, 22, 33, 33, 17, "#678")
    box(m, 0, 0, 38, 37, 37, 4, "#899", top=INK)
    for i, (x, y, z) in enumerate(((-8, -7, 40), (7, 8, 38), (8, -7, 40), (-6, 6, 44), (21, 28, 3))):
        g = m.group((x, y, z), yaw=i*52, pitch=24)
        box(g, 0, 0, 0, 14, 15, 13, CREAM if i%2 else "#cbb")
        box(g, 2, -2, 2, 11, 13, 14, PAPER)
    return m


@model
def cactus():
    """A single pink flower on a lopsided cactus in a chipped clay pot."""
    m = Model()
    box(m, 0, 0, 0, 17, 17, 13, "#a53")
    box(m, 0, 0, 12, 20, 20, 4, "#c74", top=DARK)
    box(m, 0, 0, 16, 10, 10, 31, "#493")
    for s in PAIRS:
        h = 28 + 4*s
        box(m, 0, 8*s, h, 6, 12, 6, "#6a5")
        box(m, 0, 13*s, h, 7, 6, 15, "#6a5")
    box(m, 0, 0, 47, 9, 5, 5, "#f69")
    box(m, 0, 0, 46, 5, 10, 5, "#d46")
    box(m, 0, 0, 52, 4, 4, 2, GOLD)
    return m


@model
def wheel_model():
    """A thread, a hub and four little gardens on the inside of a square wheel."""
    m = Model()
    box(m, 0, 0, -62, 1.5, 1.5, 62, "#dcb")
    g = m.group((0, 0, -101), move="spin 8")
    box(g, 0, 0, -9, 25, 18, 18, "#778", front="*4ca", back="*4ca")
    for s in PAIRS:
        box(g, 0, s*37, -40, 15, 7, 80, PUTTY)
        box(g, 0, 0, 37*s-3, 15, 70, 7, PAPER)
        box(g, 0, s*32, -19, 14, 5, 38, "#692")
        box(g, 0, 0, s*32-2, 14, 37, 5, "#692")
        box(g, 0, s*30, 7, 12, 9, 9, SUN)
        box(g, 0, -9, s*30-5, 12, 11, 9, MINT)
    box(g, 0, 0, -33, 4, 4, 66, "#899")
    box(g, 0, 0, -2, 4, 65, 4, "#899")
    return m


# COMMON GROUND. All four posts have the same profile. A narrow band under
# each light carries its colour even when the dark glass reflects only the tip.
def post(color):
    """A dark plinth and a floating-looking stone on a slim collar. They are
    dim until the prop is driven: until somebody stands there."""
    m = Model()
    # Four posts and their reflections share one frame. Across the glass
    # the collar and base merge into the shaft, but the cap stays distinct.
    box(m, 0, 0, 0, 34, 34, 126, INK, bottom=None)
    near = m.group(detail="close")
    for z, width, h, c in ((0, 53, 7, "#445"), (7, 43, 5, "#887"),
                           (106, 37, 8, DARK), (114, 42, 4, "#ba8")):
        box(near, 0, 0, z, width, width, h, c, bottom=None)
    # Keep the luminous block three-dimensional in the absence of room light.
    edge = "*" + "".join("%x" % (int(t, 16)*2//3) for t in color[1:])
    dull = "#" + "".join("%x" % (int(t, 16)//3 + 1) for t in color[1:])
    for move, face, side, lid in (("awake", color, edge, "*eed"), ("asleep", dull, dull, dull)):
        g = m.group(move=move)
        box(g, 0, 0, 126, 35, 35, 35, face, left=side, right=side, top=lid, bottom=None)
        close = m.group(move=move, detail="close")
        box(close, 0, 0, 161, 23, 23, 6, face, top=lid)
        if move == "awake":
            # Yarn approaches from the right. The tail climbs the near
            # face and catches under the two turns below the collar.
            box(g, 0, 0, 96, 40, 40, 7, "#"+color[1:], top=None, bottom=None)
            box(close, 19, 14, 3, 4, 5, 94, "#"+color[1:])
            box(close, 24, 14, 4, 12, 8, 7, "#"+color[1:])
            box(close, 0, 0, 87, 38, 38, 4, "#"+color[1:])
    return m


@model
def post_teal():
    """The teal light in the common hall."""
    return post("*2ec")


@model
def post_rose():
    """The amber-rose light in the common hall."""
    return post("*f86")


@model
def post_green():
    """The garden-green light in the common hall."""
    return post("*9e5")


@model
def post_ice():
    """The ice-blue light in the common hall."""
    return post("*9df")


@model
def long_shelf():
    """A three-metre display ledge with a fine brass line along its lip."""
    m = Model()
    box(m, 29, 0, 43, 58, 300, 7, "#445", top="#665")
    g = m.group(detail="near")
    box(g, 58, 0, 46, 2, 300, 2, "*964")
    for y in (-124, 0, 124):
        box(g, 4, y, 0, 8, 8, 43, IRON)
        box(m.group((5, y, 3), pitch=45, detail="near"), 0, 0, 0, 6, 6, 56, "#876")
    return m


@model
def brass_plate():
    """A sloped brass plate on a reading stand, edged in dark enamel."""
    m = Model()
    box(m, 0, 0, 0, 42, 50, 6, IRON)
    box(m, 0, 0, 6, 17, 24, 8, BRASS)
    box(m, 0, 0, 14, 9, 11, 92, "#554")
    g = m.group((0, 0, 105), pitch=39)
    box(g, 0, 0, -4, 46, 69, 6, DARK)
    box(g, 0, 0, 2, 42, 65, 2, BRASS, top="#fc7")
    for x in PAIRS:
        box(g, x*19, 0, 4, 1.5, 61, .4, "*a74")
    for x in PAIRS:
        for y in PAIRS:
            box(g, 17*x, 28*y, 4, 3, 3, 1, "#954")
    return m


# The push switches share a telltale all the way around the neck, clear of
# the moving cap. Both ends of its four-centimetre travel are at hand height.
def telltale(m, z, depth, width):
    """Keep the four sides of the lens visible from any approach."""
    for state, light in (("asleep", "*f32"), ("awake", "*1ec")):
        box(m.group(move=state), 0, 0, z, depth, width, 7, light, top=None, bottom=None)


@model
def pedestal_hotel():
    """The desk bell promoted to a stand of its own, with a pearl push."""
    m = Model()
    for z, size, height, finish in (
        (0, 21, 4, DARK), (4, 19, 3, BRASS), (7, 15, 13, WALNUT),
        (20, 16, 3, GOLD), (23, 11, 45, "wood"), (68, 15, 3, BRASS),
        (71, 18, 3, DARK), (81, 18, 3, DARK), (84, 21, 3, GOLD),
        (87, 20, 2, VELVET), (89, 13, 2, DARK), (91, 21, 2, GOLD),
        (93, 16, 4, BRASS), (97, 11, 3, GOLD),
    ):
        box(m, 0, 0, z, size, size, height, finish)
    telltale(m, 74, 15, 15)
    for s in PAIRS:
        box(m, 5.8*s, 0, 23, 1, 3, 45, BRASS)
    g = m.group(move="rise -4")
    box(g, 0, 0, 100, 4, 4, 3, DARK)
    box(g, 0, 0, 103, 9, 9, 3, CREAM)
    return m


@model
def pedestal_wheel():
    """An orange mushroom push plumbed into the garden's mint water pipe."""
    m = Model()
    box(m, 0, 0, 0, 21, 21, 5, IRON)
    box(m, 0, 0, 5, 15, 15, 6, "#499")
    box(m, 0, 0, 11, 10, 10, 58, MINT)
    # A bypass pipe with two elbows, tucked in on the side of the upright.
    box(m, 0, 11, 18, 5, 5, 42, BRASS)
    for z in (15, 57):
        box(m, 0, 5, z, 7, 18, 7, "#487")
        box(m, 0, 0, z-1, 13, 13, 9, IRON)
    box(m, 0, 0, 69, 17, 17, 5, IRON)
    telltale(m, 74, 16, 16)
    box(m, 0, 0, 81, 17, 17, 8, IRON)
    box(m, 0, 0, 89, 19, 19, 6, MINT, top=ENAMEL)
    box(m, 0, 0, 95, 10, 10, 5, "#b52")
    g = m.group(move="rise -4")
    box(g, 0, 0, 100, 21, 21, 4, "#e72")
    box(g, 0, 0, 104, 17, 17, 2, SUN)
    return m


@model
def pedestal_station():
    """A broad brass conductor's push on twin rods above a striped signal post."""
    m = Model()
    box(m, 0, 0, 0, 21, 21, 7, IRON)
    box(m, 0, 0, 7, 16, 16, 15, PINE)
    box(m, 0, 0, 22, 17, 17, 4, IRON)
    for i in range(5):
        box(m, 0, 0, 26+9*i, 10, 10, 9, CREAM if i%2 else ROSE)
    box(m, 0, 0, 71, 16, 21, 4, IRON)
    telltale(m, 75, 14, 19)
    box(m, 0, 0, 82, 16, 21, 5, IRON)
    box(m, 0, 0, 87, 14, 24, 8, PINE, top="#597")
    g = m.group(move="rise -4")
    for s in PAIRS:
        box(m, 0, 8*s, 95, 7, 6, 1, INK)
        box(m, 0, 8*s, 96, 4, 4, 5, SNOW)
        box(g, 0, 9.5*s, 101, 11, 7, 5, BRASS, top=GOLD)
    box(g, 0, 0, 100, 12, 12, 6, VELVET, top=ROSE)
    return m


@model
def pedestal_kernel():
    """A return key, a strip of masking tape and the wire down the back."""
    m = Model()
    box(m, 0, 0, 0, 21, 21, 5, "wood")
    box(m, 0, 0, 5, 12, 16, 71, "pale_wood")
    box(m, -7, 3, 1, 3, 3, 75, INK)
    box(m, 0, 0, 56, 13, 17, 8, "#ed9")
    box(m, -7, 3, 57, 4, 6, 5, "#ba6")
    box(m, 0, 0, 76, 16, 22, 4, INK)
    telltale(m, 80, 15, 21)
    box(m, 0, 0, 87, 16, 22, 8, INK)
    box(m, 0, 0, 95, 17, 23, 1, RIM)
    box(m, 0, 0, 96, 8, 10, 4, IRON)
    g = m.group(move="rise -4")
    box(g, 0, 0, 100, 16, 24, 3, PUTTY)
    box(g, 0, 0, 103, 14, 21, 2, PAPER, top=CREAM)
    # The notched return arrow lies flat on the cap.
    box(g, 1, 0, 105, 2, 14, 1, INK)
    box(g, -2, 6, 105, 4, 2, 1, INK)
    for x in (-1, 3):
        box(g, x, -4, 105, 2, 3, 1, INK)
    return m


# Set the origin of a surround on the wall at the midpoint of the sill.
# The uprights stand outside y = +/-50 and the lintel starts at z = 200.
def jambs(m, depth, width, finish):
    """A three-sided casing with its concealed face against the wall."""
    for s in PAIRS:
        box(m, depth/2, s*(50+width/2), 0, depth, width, 200, finish, back=None)
    box(m, depth/2, 0, 200, depth, 100+2*width, width, finish, back=None)


@model
def arch_hotel():
    """Fluted walnut pilasters, gilt capitals and a stepped hotel crest."""
    m = Model()
    jambs(m, 3, 14, "wood")
    for s in PAIRS:
        box(m, 4, 56*s, 18, 2, 8, 172, WALNUT)
        box(m, 5.5, 53*s, 18, 1, 2, 172, BRASS)
        box(m, 4.5, 58*s, 0, 3, 16, 16, DARK, top=BRASS)
        box(m, 4.5, 58*s, 16, 3, 16, 2, GOLD)
        box(m, 4.5, 58*s, 190, 3, 16, 7, BRASS)
        box(m, 4.5, 59*s, 197, 3, 18, 3, GOLD)
    box(m, 4, 0, 200, 2, 128, 3, BRASS)
    box(m, 4, 0, 203, 2, 128, 11, VELVET)
    box(m, 3, 0, 214, 6, 140, 4, BRASS)
    box(m, 2, 0, 218, 4, 134, 4, DARK, front=WALNUT)
    box(m, 5.5, 0, 201, 1, 16, 13, GOLD)
    for s in PAIRS:
        box(m, 5.5, 34*s, 207, 1, 36, 3, BRASS)
    box(m, 3, 0, 222, 6, 26, 4, BRASS)
    box(m, 3, 0, 226, 6, 14, 4, GOLD)
    return m


@model
def arch_wheel():
    """A padded hatch, with the gasket showing between the orange bolsters."""
    m = Model()
    jambs(m, 3, 15, IRON)
    for s in PAIRS:
        box(m, 3.5, 51.5*s, 0, 1, 3, 200, MINT)
        for z in (3, 53, 103, 153):
            box(m, 4.5, 60*s, z, 3, 10, 44, "orange_cloth", front="#f83", top=SUN)
        for z in (47, 97, 147):
            box(m, 4, 60*s, z, 2, 10, 6, PUTTY)
        box(m, 4, 59*s, 197, 2, 12, 18, MINT)
        box(m, 5.5, 59*s, 204, 1, 6, 6, ENAMEL)
        box(m, 4.5, 27*s, 205, 3, 48, 10, "orange_cloth", front="#f83")
    box(m, 3.5, 0, 200, 1, 106, 3, MINT)
    box(m, 4, 0, 205, 2, 6, 10, PUTTY)
    return m


@model
def arch_station():
    """Riveted green angle iron, with porcelain rosettes under a rain cap."""
    m = Model()
    jambs(m, 3, 13, PINE)
    rivets = m.group(detail="near")
    for s in PAIRS:
        box(m, 4, 52*s, 29, 2, 4, 171, "#9ca")
        box(m, 4, 61.5*s, 29, 2, 3, 171, IRON)
        box(m, 4.5, 58*s, 0, 3, 16, 25, IRON)
        box(m, 4.5, 58*s, 25, 3, 16, 4, "#9ca")
        for z in (38, 87, 136, 185):
            box(rivets, 4, 57*s, z, 2, 4, 4, "#bba")
        box(m, 4, 56*s, 200, 2, 14, 13, IRON)
        box(m, 5.5, 56*s, 203, 1, 7, 7, CREAM)
    box(m, 4, 0, 200, 2, 98, 3, "#9ca")
    box(m, 3, 0, 213, 6, 134, 5, IRON, top=PINE)
    box(m, 4, 0, 203, 2, 32, 10, INK)
    box(m, 5.5, 0, 205, 1, 26, 6, GLASS)
    return m


@model
def arch_kernel():
    """An unpainted timber liner, clipped cable and steel repair brackets."""
    m = Model()
    jambs(m, 3, 12, "pale_wood")
    for s in PAIRS:
        box(m, 4, 52.5*s, 0, 2, 5, 200, "#edb")
        box(m, 4, 59*s, 0, 2, 3, 209, INK)
        for z in (12, 102, 187):
            box(m, 5.5, 58*s, z, 1, 8, 6, "#ba7")
        box(m, 5.5, 58*s, 200, 1, 16, 12, RIM)
    box(m, 4, 0, 200, 2, 100, 4, "#edb")
    box(m, 4, -45.75, 207, 2, 23.5, 3, INK)
    box(m, 4, 20.75, 207, 2, 73.5, 3, INK)
    box(m, 4, -25, 204, 2, 18, 8, PUTTY)
    box(m, 5.5, -29, 206, 1, 5, 4, "*bd6")
    box(m, 3, -25, 212, 6, 18, 3, PUTTY)
    box(m, 5.5, 22, 205, 1, 7, 6, "#ba7")
    return m


# A set of pocket-sized objects on the same brass-edged foot. Under one
# step of additive light the details disappear before the silhouette does.
class Keepsake(Model):
    """At shelf distance the little carvings share a silhouette. Keep their
    full detail inside ten metres and one glint in the glass beyond that.
    """

    def group(self, at=(0, 0, 0), yaw=0, pitch=0, detail="near", move=None):
        """The pad and all movable parts come into focus together."""
        return super().group(at, yaw, pitch, detail, move)


def keepsake(height, width=24, depth=17):
    """A velvet pad inside a faint halo, with its top at 2.5 cm."""
    m = Keepsake()
    for level in ("far", "tiny"):
        box(m.group(detail=level), 0, 0, 0, depth*.7, width*.65, height*.62, "#ca7", top=CREAM)
    box(m, 0, 0, 0, depth, width, 1.3, INK)
    box(m, 0, 0, 1.3, depth, width, .6, BRASS)
    box(m, 0, 0, 1.9, depth-1, width-1, .6, PINE)
    box(m, 0, 0, .4, depth+1, width+1, height-.4, "+111")
    return m


@model
def keep_ticket():
    """A stub with two conductor's punches, resting on a low easel."""
    m = keepsake(20)
    box(m, -3, 0, 2.5, 4, 10, 10, DARK)
    g = m.group((5, 0, 2.6), pitch=-32)
    box(g, 0, 0, 0, .7, 24, 19, "#eb8", front="art_ticket")
    return m


@model
def keep_key():
    """A room key with an open bow, two different teeth and a red enamel fob."""
    m = keepsake(25, 21)
    box(m, 0, -4, 2.5, 2.5, 2.5, 13, GOLD)
    for z, w in ((3, 6), (7, 4)):
        box(m, 0, -4+w/2, z, 2, w, 2, BRASS)
    for y in (-8, 0):
        box(m, 0, y, 16, 2, 2, 6, GOLD)
    for z in (14, 22):
        box(m, 0, -4, z, 2, 10, 2, GOLD)
    # The tag hangs by a narrow loop through the side of the bow.
    box(m, 0, 2.5, 18, 1, 6, 1, BRASS)
    box(m, 0, 5, 14, 1, 1, 4, BRASS)
    box(m, 0, 5, 5, 2, 7, 10, BRASS)
    box(m, 1.25, 5, 6, .5, 5, 8, ROSE)
    box(m, 1.8, 5, 11, .6, 2, 2, GOLD)
    return m


@model
def keep_bird():
    """A folded crane with two swept wings and a neck bent over its breast."""
    m = keepsake(18, 24, 21)
    folded_bird(m)
    return m


def folded_bird(m):
    """The same folds in the crane on the shelf and the one in flight."""
    box(m, 0, 0, 2.5, 5, 11, 4, CREAM)
    for s in PAIRS:
        wing = m.group((s*2, 0, 5), yaw=90-90*s, pitch=-48)
        box(wing, 3, 0, 0, 8, 8, 1.5, "#bcd", top="#fff")
        box(wing, 8, -s, 0, 5, 5, 1.5, "#9bc", top=SNOW)
        box(wing, 12, -2*s, 0, 3, 3, 1.5, "#8ab", top=CREAM)
    box(m.group((0, -4, 5), yaw=-90, pitch=40), 0, 0, 0, 2.5, 3, 10, SNOW)
    box(m.group((0, 4, 5), yaw=90, pitch=19), 0, 0, 0, 3, 3, 10, CREAM)
    box(m.group((0, 7, 14), yaw=90, pitch=30), 2, 0, 0, 5, 2, 2, SUN)


@model
def keep_seed():
    """One sprout has already found the opening in a packet of tomato seeds."""
    m = keepsake(25)
    box(m, -1, 0, 2.5, 3, 19, 19, PAPER, front="art_seed", top=LEATHER)
    box(m, -1, 4, 21.5, 1.4, 1.4, 1, LEAF)
    for s in PAIRS:
        leaf = m.group((-1, 4, 21.7), yaw=90*s, pitch=-20)
        box(leaf, 2.5, 0, 0, 5, 3, 1.5, LIME, top="#ac4")
    return m


@model
def keep_stamp():
    """A used summit stamp held upright in the jaws of a little brass clip."""
    m = keepsake(25)
    g = m.group((3, 0, 2.6), pitch=-16)
    box(g, 0, 0, 0, .6, 22, 22, PAPER, front="art_stamp")
    box(m, 3, 0, 2.5, 3, 8, 2, BRASS, top=GOLD)
    return m


@model
def keep_tag():
    """A red cloakroom check with the loop of cord still through its eyelet."""
    m = keepsake(25)
    box(m, 0, 0, 2.5, 1.5, 19, 19, ROSE, front="art_tag")
    box(m, 0, 0, 21.5, 1, 10, 1.5, VELVET)
    for s in PAIRS:
        box(m, 0, s*3, 22.8, 1, 1.5, 1.4, PUTTY)
    box(m, 0, 0, 24, 1, 7, .7, PAPER)
    box(m, 1, 0, 20, 1.2, 3, 3, BRASS, front=GOLD)
    box(m, 1.8, 0, 21, .5, 1.5, 1.5, DARK)
    return m


@model
def keep_note():
    """The yellow note off the wall, tucked into a little green stand."""
    m = keepsake(25)
    g = m.group((3, 0, 2.6), pitch=-15)
    box(g, 0, 0, 0, .6, 22, 22, "#fd5", front="art_note_small")
    box(m, 2, 0, 2.5, 4, 14, 1.8, PINE, top=MINT)
    return m


@model
def keep_bulb():
    """Smoked glass with a break in the filament and a threaded brass cap."""
    m = keepsake(25, 19, 19)
    box(m, 0, 0, 2.5, 7, 7, 6, IRON)
    for z in (3, 5, 7):
        box(m, 0, 0, z, 8, 8, 1, BRASS)
    box(m, 0, 0, 8.5, 9, 9, 3, "#99a")
    box(m, 0, 0, 11.5, 14, 14, 9, "+123")
    box(m, 0, 0, 20.5, 10, 10, 3, "+123")
    box(m, 7, -4, 15, .6, 1.5, 4, SNOW)
    box(m, 5, -3, 21, 1, 2, 1, CREAM)
    for s in PAIRS:
        box(m, 0, 3*s, 11.5, 1, 1, 5, IRON)
        box(m.group((0, 3*s, 16), yaw=-90*s, pitch=42), 0, 0, 0, 1, 1, 3, DARK)
    return m


@model
def note_wall():
    """Mount at floor level facing +x. A signal takes the note, leaving the pin."""
    m = Model()
    box(m.group(move="asleep"), 1, 0, 132, 1, 46, 46, "#fc4", front="art_note")
    box(m, 1.5, 0, 174, 3, 1, 1, RIM)
    box(m, 3.5, 0, 172.5, 2, 4, 4, VELVET, front=TOMATO, top=ROSE)
    return m


# ONE MOMENT. Small additions for the baggage office, the footbridge and the
# waiting room. As with the ticket window, the backs of wall fittings are x=0.
@model
def bracket_lamp():
    """The post lamp's little cousin, hung from a forged wall bracket."""
    m = Model()
    box(m, 3, 0, 25, 6, 13, 58, PINE)
    box(m, 32, 0, 76, 64, 7, 6, IRON)
    box(m.group((5, 0, 37), pitch=43), 0, 0, 0, 4, 4, 55, "#597")
    box(m, 54, 0, 61, 6, 6, 15, BRASS)
    for z, r, h, c in ((0, 10, 8, BRASS), (8, 32, 5, PINE), (13, 29, 36, GLASS),
                        (49, 39, 5, PINE), (54, 29, 4, "#597"), (58, 15, 4, IRON)):
        box(m, 54, 0, z, r, r, h, c)
    for x in (40, 68):
        for s in PAIRS:
            box(m, x, s*14, 13, 3, 3, 36, IRON)
    box(m, 54, 0, 36, 32, 32, 3, BRASS)
    return m


@model
def bridge_rail():
    """A two metre run of railing with a timber cap and one iron diamond."""
    m = Model()
    box(m, 0, 0, 98, 14, 200, 7, "wood", top=LEATHER)
    box(m, 0, 0, 15, 8, 190, 6, PINE)
    for s in PAIRS:
        box(m, 0, 94*s, 0, 14, 12, 16, IRON)
        box(m, 0, 94*s, 16, 10, 10, 82, PINE)
        box(m, 0, 94*s, 88, 12, 12, 5, BRASS)
        for y in (42, 66):
            box(m, 0, y*s, 21, 5, 5, 77, "#597")
        for z, slope in ((21, 1), (59.5, -1)):
            g = m.group((0, s*(z-21), z), yaw=90*s, pitch=slope*45)
            box(g, 0, 0, 0, 5, 5, 54.5, PINE)
    box(m, 0, 0, 21, 4, 4, 77, "#597")
    box(m, 0, 0, 54, 8, 10, 10, BRASS)
    return m


@model
def luggage_rack():
    """A slatted wall shelf with a trilby and a long scarf over its lip."""
    m = Model()
    for s in PAIRS:
        box(m, 3, 57*s, 32, 6, 6, 54, PINE)
        box(m, 24, 57*s, 69, 48, 6, 5, PINE)
        box(m.group((4, 57*s, 36), pitch=45), 0, 0, 0, 4, 5, 49, IRON)
        box(m, 24, 57*s, 81, 48, 4, 4, BRASS)
    for x in (6, 18, 30, 42):
        box(m, x, 0, 74, 10, 122, 4, "wood")
    box(m, 47.5, 0, 74, 1, 122, 4, BRASS)
    box(m, 23, -27, 78, 36, 44, 3, "#c85")
    box(m, 23, -27, 81, 24, 28, 15, "#db8")
    box(m, 23, -27, 82, 25, 29, 5, IRON)
    box(m, 30, 31, 78, 40, 18, 5, "red_cloth")
    box(m, 48, 31, 6, 4, 18, 72, "red_cloth")
    for z in (10, 17, 24):
        box(m, 48, 31, z, 5, 19, 3, CREAM)
    for y in (24, 29, 34, 39):
        box(m, 48, y, 0, 3, 2, 6, VELVET)
    return m


@model
def platform_sign():
    """A double-sided enamel number two hung 1.16 m below the roof."""
    m = Model()
    for s in PAIRS:
        box(m, 0, 23*s, -45, 4, 4, 45, IRON)
        box(m, 0, 23*s, -7, 12, 12, 7, PINE)
    box(m, 0, 0, -116, 13, 72, 72, IRON)
    box(m, 0, 0, -113, 15, 66, 66, BRASS, front="art_platform", back="art_platform")
    return m


@model
def post_box():
    """A red pillar box with a cap of snow and its last collection card."""
    m = Model()
    for z, w, h, c in ((0, 58, 13, INK), (13, 53, 10, IRON), (23, 47, 92, "#b22"),
                        (115, 52, 6, VELVET), (121, 62, 8, ROSE), (129, 54, 5, SNOW),
                        (134, 39, 4, SNOW)):
        box(m, 0, 0, z, w, w, h, c)
    box(m, 24, 0, 92, 2, 35, 10, INK)
    box(m, 27, 0, 102, 10, 40, 5, VELVET, top=ROSE)
    box(m, 24, 0, 39, 3, 36, 44, VELVET, front="#922")
    box(m, 26, 0, 54, 2, 23, 24, PAPER)
    for z, w in ((62, 13), (68, 17)):
        box(m, 27.5, 0, z, 1, w, 2, IRON)
    box(m, 27, 0, 43, 4, 6, 6, BRASS)
    return m


@model
def coal_scuttle():
    """Twisted bail, three lumps of coal and a shovel leaning out of the pail."""
    m = Model()
    box(m, 0, 0, 0, 29, 31, 9, IRON)
    box(m, 0, 0, 9, 34, 36, 19, "#456")
    box(m, 0, 0, 28, 38, 39, 5, "#99a", top=INK)
    for s in PAIRS:
        box(m, 0, 19*s, 21, 4, 4, 27, IRON)
        box(m, 0, 21*s, 19, 6, 3, 6, BRASS)
    box(m, 0, 0, 48, 4, 42, 4, IRON)
    box(m, 0, 0, 47, 6, 18, 6, LEATHER)
    for x, y, yaw, h in ((9, -8, 20, 8), (8, 8, 47, 11), (-9, 3, 68, 7)):
        box(m.group((x, y, 33), yaw=yaw), 0, 0, 0, 11, 13, h, INK, top="#334")
    g = m.group((-9, -6, 31), yaw=-90, pitch=30)
    box(g, 0, 0, 0, 10, 3, 14, IRON)
    box(g, 0, 0, 14, 4, 4, 28, RIM)
    box(g, 0, 0, 42, 6, 6, 16, LEATHER)
    return m


@model
def waiting_table():
    """One full cup, a striped flask and a sandwich still in its paper."""
    m = Model()
    box(m, 0, 0, 0, 49, 54, 6, IRON)
    box(m, 0, 0, 6, 24, 24, 10, PINE)
    box(m, 0, 0, 16, 11, 11, 47, PINE)
    box(m, 0, 0, 63, 19, 19, 5, BRASS)
    box(m, 0, 0, 68, 57, 84, 6, "wood")
    china(m, 10, -20, 74, -1)
    box(m, -10, -6, 74, 13, 13, 29, VELVET)
    for z in (80, 94):
        box(m, -10, -6, z, 13.5, 13.5, 3, ROSE)
    box(m, -10, -6, 103, 14, 14, 3, RIM)
    box(m, -10, -6, 106, 12, 12, 9, CREAM)
    g = m.group((3, 19, 74), yaw=-16)
    box(g, 0, 0, 0, 25, 28, 1, PAPER)
    for z, h, color in ((1, 3, "#fc8"), (4, 2, LEAF), (6, 2, "#e86"), (8, 3, "#fc8")):
        box(g, 0, 0, z, 17, 18, h, color)
    box(g, 0, 7, 1, 18, 6, 11, CREAM)
    return m


@model
def open_case():
    """An open leather valise with a striped jersey and a small blue book."""
    m = Model()
    box(m, 0, 0, 0, 49, 77, 17, LEATHER, top=DARK)
    box(m, 0, 0, 17, 51, 79, 3, BRASS, top=VELVET)
    lid = m.group((-23, 0, 19), pitch=-12)
    box(lid, 0, 0, 0, 7, 77, 49, LEATHER)
    box(lid, 4, 0, 4, 2, 69, 41, VELVET)
    for s in PAIRS:
        box(lid, 6, 20*s, 2, 3, 4, 45, "#d96")
        box(m, 25, 25*s, 10, 3, 6, 10, BRASS)
        box(m, 27, 10*s, 9, 8, 3, 3, DARK)
    box(m, 31, 0, 9, 3, 23, 3, DARK)
    box(m, 1, -14, 20, 39, 41, 8, "white_cloth")
    for y in (-25, -15, -5):
        box(m, 1, y, 28, 39, 4, 1, WINTER)
    book = m.group((4, 20, 20), yaw=15)
    box(book, 0, 0, 0, 28, 19, 5, PAPER, top=WINTER)
    box(book, 0, -10, 0, 28, 3, 5, IRON)
    return m


@model
def station_parcels():
    """Three string-bound packages beside the goods lift, all still addressed."""
    m = Model()
    for x, y, z, yaw, d, w, h, stock, cord in (
        (0, -24, 0, -6, 62, 65, 43, "#b86", LEATHER),
        (4, -28, 44, 10, 48, 54, 32, "#da7", VELVET),
        (7, 36, 0, 14, 53, 31, 64, PUTTY, LEATHER),
    ):
        g = m.group((x, y, z), yaw=yaw)
        box(g, 0, 0, 0, d, w, h, stock)
        box(g, 0, 0, 0, d+1, 3, h+1, cord)
        box(g, 0, 0, 0, 3, w+1, h+.6, cord)
        box(g, 0, 0, h/2, d+2, w+2, 3, cord)
        box(g, d/2, -w/4, h*.69, 1, min(17, w/3), 8, PAPER)
        box(g, d/2, w/4, h-10, 1, 6, 7, WINTER)
    return m


@model
def station_lockers():
    """A bank of nine left-luggage lockers with one green door hanging open."""
    m = Model()
    box(m, 29, 0, 0, 58, 165, 181, IRON, front=INK)
    box(m, 30, 0, 181, 60, 169, 6, PINE)
    for y in (-54, 0, 54):
        for z in (7, 65, 123):
            ajar = y == 0 and z == 65
            if ajar:
                box(m, 60, 1, z, 6, 48, 3, RIM)
                box(m, 62, 7, z+3, 9, 23, 8, "#e86")
            door = m.group((59, y-26, z), yaw=-41 if ajar else 0)
            box(door, 0, 26, 0, 2, 52, 56, PINE, front="#587" if z == 65 else PINE)
            box(door, 2, 26, 37, 2, 22, 9, BRASS, front=PAPER)
            box(door, 3, 44, 18, 4, 6, 9, IRON, front=GOLD)
    return m


@model
def sitter():
    """The white workshop robot on the 47 cm chair, facing its desk. Driving
    the prop removes the whole figure, leaving the separate chair in place.
    """
    m = Model()
    body = m.group(move="asleep")
    # The dark joints keep the elbows and tucked ankles legible in silhouette.
    for side in PAIRS:
        box(body, 14, 10*side, 47, 36, 14, 13, "#ccc", top="#fff")
        box(body, 29, 10*side, 18, 12, 12, 30, "#bbc")
        box(body, 29, 10*side, 8, 9, 10, 11, INK)
        box(body, 35, 10*side, 0, 25, 13, 9, "#889")
    back = m.group((1, 0, 57), pitch=9, move="asleep")
    box(back, 0, 0, 0, 22, 29, 19, INK)
    box(back, 0, 0, 10, 25, 42, 31, "#ddd", top="#ffe")
    box(back, -13, 0, 17, 2, 21, 15, "#999")
    box(back, -14, 0, 27, 1, 11, 2, "*fc6")
    box(back, 0, 0, 41, 11, 14, 10, INK)
    for side in PAIRS:
        box(body, 7, 24*side, 87, 13, 12, 13, "#eef")
        box(body, 12, 22*side, 71, 10, 9, 17, "#ccd")
        box(body, 14, 22*side, 69, 10, 10, 9, INK)
        box(body, 28, 22*side, 72, 24, 9, 9, "#ddd")
        box(body, 44, 22*side, 77, 11, 9, 6, "#889")
    # The cuff faces the approach past the left shoulder. Each green strip
    # joins neighbouring pixels from the wrist font in tool.c (3 by 5).
    box(body, 33, 25, 73, 12, 16, 10, INK)
    cuff = m.group((33, 33, 85), yaw=121, pitch=-34, move="asleep")
    box(cuff, 0, 0, -10, 7, 26, 20, "#678")
    box(cuff, 4, 0, -9, 2, 24, 18, "#112")
    for y, z, w, h in ((1, 0, 1, 5), (0, 3, 1, 1), (0, 0, 3, 1),
                       (4, 4, 3, 1), (6, 0, 1, 4)):
        box(cuff, 5.25, 3*(y+w/2-3.5), 3*(z-2.5), .6, 3*w, 3*h, "*5e9")
    workshop_head(m.group((11, 0, 105), pitch=16, move="asleep"))
    return m


def workshop_head(head, awake=False):
    """The cream lid and grey earpieces identify the Maker at the desk and at the table."""
    box(head, 0, 0, -2, 32, 45, 34, "#eef", top="#fff", bottom="#aaa")
    box(head, 0, 0, 32, 29, 42, 4, "#ffe", back="*ba8")
    box(head, 16, 0, 3, 4, 34, 18, INK, front=INK if awake else "*284")
    box(head, -16, 0, 8, 2, 28, 11, "#99a", back=INK)
    for side in PAIRS:
        box(head, -1, 23*side, 6, 12, 5, 12, "#aaa")
        if awake:
            box(head, 18.5, 8*side, 8, 1.5, 5, 9, "*9fa")


@model
def balcony_rail():
    """Six metres of dark iron and a thin brass cap. The origin is at the
    centre of the long side, facing outwards from the balcony.
    """
    m = Model()
    # The upper rail tips inwards over the sill for the song. From the
    # doorway it would otherwise run exactly across the four lights below.
    rail = m.group(move="tilt -24")
    for end in (-300, -200, -100, 0, 100, 200, 300):
        box(rail, 0, end, 0, 7, 7, 83, "#567")
    box(rail, 0, 0, 24, 4, 600, 5, "#889")
    box(rail, 0, 0, 80, 8, 609, 6, "#976", top="#b96")
    return m


@model
def trailing_cable():
    """One heavy cable leaves the workshop wall and drops over the gallery lip."""
    m = Model()
    box(m, 153, 0, 833, 306, 11, 11, "#653", top="#da7")
    box(m, 307, 0, 0, 14, 14, 844, "#843", front="#c85")
    near = m.group(detail="near")
    for z in (18, 385, 785):
        box(near, 307, 0, z, 18, 18, 10, "#a98")
    box(near, 4, 0, 824, 8, 31, 29, IRON)
    return m


# The works at the axle. A drum is built up in courses behind a narrow tyre.
# Its flat face leaves room to put pointers on a separate shaft.
def round_plate(g, x, z, radius, depth, color, **sides):
    """Fill the inside of a tyre to the middle of its tread, facing +x."""
    box(g, x, 0, z-radius*.22, depth, 2*radius, radius*.44, color, **sides)
    for s in PAIRS:
        for a, b, w in ((.22, .5, .94), (.5, .72, .81), (.72, .89, .59), (.89, 1, .35)):
            box(g, x, 0, z+radius*min(s*a, s*b), depth, radius*2*w, radius*(b-a), color, **sides)


def tyre(m, x, z, r, tread, depth, metal, paint, studs=False):
    """Join sixteen chords in pairs across the axle, with an inset band of paint."""
    chord = 2*r*math.tan(math.pi/16)
    for i in range(8):
        g = m.group((x, 0, z), yaw=90, pitch=i*22.5)
        for s in PAIRS:
            box(g, 0, 0, s*(r-tread/2)-tread/2, chord, depth, tread, metal)
            box(g, 0, 0, s*(r-tread/2)-tread*.26, (r-tread*.26)*.394, depth+2, tread*.52, paint)
            if studs and i%2 == 0:
                box(g, 0, -depth/2-2, s*(r-tread/2)-tread*.19, tread*.38, 4, tread*.38, GOLD)


def lock_dial(m, opened):
    """A quarter-turn brings the next of four pointers into the little top window."""
    box(m, 29, 0, 69, 11, 102, 102, PINE, front=BRASS)
    box(m, 35, 0, 75, 3, 90, 90, GOLD, front=IRON)
    if not opened:
        for a in (-20, 90, 200, 270):
            g = m.group((37, 0, 120), yaw=90, pitch=a, move="step 90 .15")
            box(g, 0, 0, 0, 6, .8, 38, SUN)
    # The lower apron and cheeks hide the returning pointers. With the signal
    # on, a shutter closes in front of the mechanism and the needle centres.
    cover = m if opened else m.group(move="awake")
    box(cover, 38, 0, 121, 1, 49, 41, IRON)
    box(cover, 39, 0, 120, 1, 6, 38, "*9fc")
    for s in PAIRS:
        box(m, 40, s*33, 120, 3, 22, 42, PINE)
        box(m, 42, s*32, 136, 2, 6, 6, GOLD)
        box(m, 42, s*15, 159, 2, 3, 6, CREAM)
    box(m, 42, 0, 159, 2, 4, 6, MINT)
    box(m, 40, 0, 78, 3, 88, 48, PINE)
    box(m, 43, 0, 108, 6, 24, 24, BRASS, front=GOLD)
    box(m, 47, 0, 115, 3, 10, 11, IRON)
    box(m, 47, 0, 98, 3, 6, 19, IRON)


def vault(opened):
    """Swing the whole enamel door around the centre of the left hinge."""
    m = Model()
    round_plate(m, 12, 120, 112, 24, PINE, front=MINT)
    tyre(m, 14, 120, 120, 22, 26, BRASS, PINE, True)
    for s in PAIRS:
        box(m, 24, 0, 120+s*71-8, 7, 27, 16, PINE, front=ENAMEL)
        box(m, 26, s*75, 110, 9, 47, 20, BRASS, front=GOLD)
        box(m, 32, s*75, 110, 7, 18, 20, PINE)
        for h in (87, 141):
            box(m, 35, s*75, h, 18, 15, 12, BRASS)
        box(m, 45, s*75, 85, 10, 12, 70, GOLD)
        box(m, 14, -107, 120+s*46-10, 26, 26, 20, PINE)
        box(m, 14, -111, 120+s*46-15, 18, 18, 30, BRASS)
    lock_dial(m, opened)
    if opened:
        # From the threshold one sees the back of the door and the bolts.
        box(m, -3, 0, 113, 6, 181, 14, BRASS)
        box(m, -3, 0, 30, 6, 14, 180, BRASS)
        box(m, -7, 0, 95, 10, 50, 50, IRON, back=GOLD)
        box(m, -13, 0, 108, 6, 24, 24, PINE)
        # Centre its bounds on the open leaf. Extending them symmetrically
        # around the old mark can cross a region edge near the west wall.
        for g in m.groups:
            x, y, z = g.at
            g.at = (y, 14-x, z)
            g.yaw -= 90
    return m


@model
def axle_lock():
    """The pointer hunts left and right in three little steps until the key fits."""
    return vault(False)


@model
def axle_lock_open():
    """Open ninety degrees. Place at (+1.34, -1.20, 0) m in the closed door’s axes."""
    return vault(True)


@model
def flywheel():
    """A two-sided wheel with a dark clutch plate just behind each set of spokes."""
    m = Model()
    tyre(m, 0, 250, 250, 47, 52, PINE, SUN)
    # Each group can have one motion. Engaging the clutch hides the rolling
    # spokes inside the thicker plate and presents an identical fixed set.
    for stopped, depth in ((False, 16), (True, 28)):
        round_plate(m.group(move="awake" if stopped else "asleep"), 0, 250, 228, depth, IRON)
        for i in range(5):
            g = m.group((0, 0, 250), yaw=90, pitch=36*i, move="awake" if stopped else "roll 157")
            for s in PAIRS:
                box(g, 0, s*(depth/2+2), -213, 15, 5, 426, ENAMEL if i else GOLD)
    box(m, 0, 0, 210, 58, 80, 80, BRASS, front=SUN, back=SUN)
    box(m, 0, 0, 221, 64, 58, 58, PINE)
    box(m, 0, 0, 235, 72, 30, 30, BRASS, front=GOLD, back=GOLD)
    return m


@model
def cradle():
    """The foot is +x. Either sleeper rests on the quilt at the same x,y and z+.50."""
    m = Model()
    for s in PAIRS:
        # Two shoes across the bed, the ends kicked up clear of the floor.
        box(m, 50*s, 0, 0, 9, 56, 7, PINE)
        for side in PAIRS:
            shoe = m.group((50*s, 26*side, 3), yaw=90*side, pitch=-19)
            box(shoe, 20, 0, -2, 43, 9, 7, PINE)
            box(m, 50*s, 32*side, 6, 8, 8, 25, BRASS)
        box(m, 74*s, 0, 34, 6, 89, 50 if s < 0 else 30, MINT, top=PINE)
        box(m, 0, 43*s, 34, 143, 3, 48, "+123", top=None, bottom=None)
        box(m, 0, 43*s, 82, 154, 5, 4, PINE, top=MINT)
        for end in PAIRS:
            box(m, 74*end, 43*s, 33, 7, 7, 53, PINE, top=GOLD)
    box(m, 0, 0, 26, 156, 91, 9, PINE)
    box(m, 0, 0, 35, 142, 83, 10, CREAM)
    box(m, 16, 0, 45, 110, 82, 5, "patchwork")
    box(m, -34, 0, 49, 10, 83, 2, "#deb")
    box(m, -54, 0, 45, 34, 56, 9, "white_cloth")
    return m


def small_key(g):
    """A bow the size of a hand and two square teeth, with the fist at the origin."""
    box(g, -6, 0, -2, 33, 4, 4, GOLD)
    for x in (-21, -13):
        box(g, x, 0, -9, 4, 4, 7, BRASS)
    for s in PAIRS:
        box(g, 18, 0, 7*s-2, 18, 4, 4, GOLD)
        box(g, 18+7*s, 0, -5, 4, 4, 10, GOLD)


@model
def sleeper_key():
    """Asleep, with both hands over the blanket and one still holding the key."""
    m = robot_pose("lying")
    for s in PAIRS:
        box(m, -16, s*22, 10, 24, 11, 16, "#599")
        g = m.group((-9, s*22, 21), yaw=-s*90, pitch=20)
        box(g, 0, 0, -2, 10, 11, 24, "#edb")
        box(g, 0, 0, 19, 13, 13, 10, PINE)
    small_key(m.group((-9, 13, 45), yaw=65, pitch=-21))
    return m


@model
def sleeper_awake():
    """Sitting up with arms high, eyes open and the very same key held aloft."""
    m = robot_pose("stretching")
    for s in PAIRS:
        g = m.group((0, 20*s, 39), yaw=90*s, pitch=27)
        box(g, 0, 0, -4, 13, 15, 24, "#599")
        box(g, 0, 0, 20, 10, 11, 22, "#edb")
        box(g, 0, 0, 40, 13, 13, 11, PINE)
        if s < 0:
            box(g, -7, 0, 44, 5, 9, 9, MINT)
    small_key(m.group((0, 41, 80), yaw=65, pitch=-73))
    return m


@model
def hush_sign():
    """A cream card on two cords. The nail is at z=0, above the writing."""
    m = Model()
    box(m, 0, 0, -4, 7, 6, 4, BRASS)
    for s in PAIRS:
        g = m.group((0, 0, -2), yaw=90, pitch=-s*54)
        box(g, 0, 0, -47, 1.8, 1.8, 47, PINE)
    box(m, 0, 0, -89, 3, 120, 61, PINE)
    for i, side in enumerate(("left", "right")):
        box(m, 1.8, 56*i-28, -86, 1, 56, 55, CREAM, front="art_hush_"+side)
        box(m, 2, 76*i-38, -32, 2, 5, 4, GOLD)
    return m


@model
def winch():
    """A wire reel on a bolted bed with a high-visibility handle."""
    m = Model()
    box(m, 0, 0, 0, 62, 64, 7, IRON)
    for s in PAIRS:
        box(m, 24*s, 0, 7, 7, 12, 32, BRASS)
        box(m, 19*s, 0, 10, 5, 37, 60, PINE)
        box(m, 19*s, 0, 21, 5, 60, 38, PINE)
        box(m, 25*s, 0, 33, 10, 14, 14, RIM)
    for i in range(7):
        box(m, 5*(i-3), 0, 18, 5, 44, 44, "#abc" if i%2 else WINTER)
    box(m, 32, 10, 36, 5, 28, 8, RIM)
    box(m, 44, 20, 35, 21, 10, 10, SUN)
    return m


@model
def ice_block():
    """An open well for a half-metre light. The crowns break and the stumps fan out."""
    m = Model()
    # The low lip towards +x lets the light show between two taller fingers.
    for i, h in enumerate((58, 123, 91, 158, 141, 113, 153, 105)):
        a = math.radians(45*i)
        radius = (51, 54, 46, 58, 50, 51, 56, 49)[i]
        at = (radius*math.cos(a), radius*math.sin(a), 13)
        lean = (14, 6, 16, 9, 3, 15, 6, 12)[i]
        root = m.group(at, yaw=i*45)
        box(root, 1, 0, -13, 29, 36, 23, "#8bd", top=SNOW)
        if i%3 != 0:
            box(root, 23, 12, -13, 21, 18, 16+i*3, "#9ce", front="#bdf", top=SNOW)
        g = m.group(at, yaw=i*45, pitch=lean, move="tilt %d" % (51-lean+i%3*9))
        length = (23, 40, 32, 64, 39, 53, 51, 34)[i]
        box(g, 0, 0, -2, 22, 33, length, "#9ce", front="+235", back="+135", top=SNOW)
        box(g, 10, -12, 0, 3, 6, length, "#bdf")
        box(g, -3, 6, length-2, 15, 17, 10, "#ade", top=SNOW)
        top = m.group(at, yaw=i*45, pitch=lean, move="asleep")
        # Long clear faces, a frosted shoulder and a bright chipped edge.
        body = h-length-23
        box(top, 0, 0, length-3, 22, 33, body, "#bdf", front="+235", back="+135", top=SNOW)
        box(top, 10, -12, length, 3, 6, body, "#bdf")
        box(top, -2, -4, length+body-3, 16, 22, 11, "#bdf", top=SNOW)
        box(top, -2, -9, length+body+8, 9, 11, 5, SNOW)
    return m


@model
def frozen_steam():
    """A plume blowing towards -x from a funnel 1.19 m ahead of the origin."""
    m = Model()
    for x, y, z, d, w, h in ((119, 0, 0, 32, 32, 35), (111, 6, 25, 53, 50, 41),
                             (91, 11, 56, 82, 83, 71), (21, -20, 62, 122, 125, 110),
                             (-60, 27, 84, 128, 146, 116), (-110, -30, 79, 80, 89, 76)):
        box(m, x, y, z, d*.64, w*.66, h, SNOW, top=ENAMEL, bottom="#abd")
        box(m, x, y, z+h*.18, d, w*.65, h*.64, "#cde", top=SNOW, bottom="#abd")
        box(m, x, y, z+h*.19, d*.63, w, h*.62, "#cde", top=SNOW)
    for x, y, z, size in ((141, -19, 52, 18), (-74, -86, 109, 28), (3, 72, 64, 27),
                          (-138, 21, 168, 22), (64, -43, 152, 18), (-10, -61, 47, 13)):
        box(m, x, y, z, size, size, size, SNOW)
    return m


@model
def great_clock():
    """The dial in the high waiting room, at the very last tick before twelve."""
    m = Model()
    tyre(m, 17, 150, 150, 24, 31, PINE, BRASS)
    round_plate(m, 9, 150, 139, 18, CREAM)
    # When time stops, a second enamel face covers the running hands. Both
    # sets share the hour marks, so nothing but the hands changes at release.
    round_plate(m.group(move="asleep"), 23, 150, 139, 2, CREAM)
    for i in range(6):
        g = m.group((26, 0, 150), yaw=90, pitch=30*i)
        for s in PAIRS:
            length = 24 if i%3 == 0 else 15
            box(g, 0, 0, s*(124-length/2)-length/2, 11 if i%3 == 0 else 7, 3, length, INK)
    for stopped in (False, True):
        for i, (angle, length, width, color) in enumerate(((-1, 72, 13, INK), (-6, 100, 6, VELVET))):
            move = "asleep" if stopped else ("step 6 60", "step 6 1")[i]
            g = m.group(((26 if stopped else 19)+i*2, 0, 150), yaw=90, pitch=angle, move=move)
            box(g, 0, 0, -18, width, 1.5, length+18, color)
    box(m, 26, 0, 141, 14, 18, 18, BRASS, front=INK)
    box(m, 34, 0, 145, 3, 10, 10, GOLD)
    return m


@model
def tea_drop():
    """After the spill lands, the tea runs out from under the saucer."""
    m = Model()
    tipped_cup(m, 90)
    for x, y, w, d in ((0, 13, 18, 15), (6, 26, 21, 23), (0, 36, 13, 19),
                       (7, 42, 10, 12), (-5, 50, 4, 5), (18, 39, 5, 4)):
        box(m, x, y, 0, d, w, .7, "#963", top="#a52")
    box(m, 2, 8, 2, 10, 10, .5, "#b52")
    box(m, 13, 25, .7, 2, 13, .3, "#e94")
    return m


# The platform looks at either flank of the train. Both parts face down the
# track (+x), with their buffers meeting at x=-315 relative to the locomotive.
def rail_wheels(m, x, r, driving=False):
    """A pair of stepped iron wheels with a small boss proud of each rim."""
    for s in PAIRS:
        box(m, x, 83*s, r*.6, 2*r, 22, .8*r, IRON)
        box(m, x, 83*s, 0, .8*r, 22, 2*r, IRON)
        box(m, x, 83*s, r*.2, r*1.6, 22, r*1.6, IRON)
        if driving:
            box(m, x, 96*s, r*.46, r*1.08, 6, r*1.08, "#376")
            spoke = m.group((x, 100*s, r), pitch=37)
            box(spoke, 0, 0, -6, 1.74*r, 5, 12, RIM)
        box(m, x, (105 if driving else 96)*s, r*.78, .44*r, 9, .44*r, BRASS)


@model
def engine_front():
    """A short green tank engine with three driving axles and a single headlamp."""
    m = Model()
    for x in (-141, -6, 129):
        rail_wheels(m, x, 64, True)
    rail_wheels(m, 232, 37)
    box(m, 0, 0, 82, 590, 132, 59, IRON)
    box(m, -1, 0, 129, 603, 226, 16, PINE)
    box(m, 1, 0, 143, 604, 231, 5, RIM)
    box(m, 292, 0, 77, 21, 224, 55, VELVET)
    box(m, -302, 0, 84, 26, 112, 23, IRON)
    for s in PAIRS:
        box(m, 298, 73*s, 86, 34, 31, 34, IRON, front=RIM)
        # The bright coupling rod lies a little below the three centres.
        box(m, -6, 111*s, 37, 287, 8, 13, "#bcc")
        box(m, 222, 93*s, 50, 81, 46, 61, PINE, top=RIM)
        box(m, 152, 111*s, 66, 138, 9, 9, "#bcc")
        box(m, 113, 115*s, 33, 16, 8, 44, VELVET, top=BRASS)
    # The cab has open windows all the way through to the far side.
    box(m, -214, 0, 148, 172, 223, 89, "#164")
    box(m, -214, 0, 231, 174, 227, 8, BRASS)
    box(m, -214, 0, 239, 153, 122, 10, DARK)
    for x in (-291, -136):
        box(m, x, 0, 239, 19, 223, 99, PINE)
    for s in PAIRS:
        box(m, -203, 108*s, 239, 10, 8, 97, PINE)
        box(m, -217, 112*s, 174, 83, 5, 33, BRASS)
        box(m, -217, 115*s, 180, 71, 3, 21, VELVET)
        box(m, -285, 114*s, 55, 51, 12, 8, RIM)
        box(m, -285, 114*s, 92, 51, 12, 8, RIM)
        box(m, -265, 112*s, 55, 6, 6, 77, IRON)
    box(m, -214, 0, 334, 193, 244, 14, IRON)
    box(m, -214, 0, 348, 187, 195, 9, WINTER, top=SNOW)
    box(m, -238, 0, 355, 115, 153, 5, "#acd", top=SNOW)
    # A rounded boiler, dark smoke box and two polished retaining hoops.
    for x, d, w, skin in ((27, 324, 158, "#164"), (230, 96, 161, IRON),
                           (-51, 10, 164, BRASS), (121, 10, 164, BRASS)):
        box(m, x, 0, 221-w/2, d, w*.59, w, skin)
        box(m, x, 0, 221-w*.31, d, w, w*.62, skin)
        box(m, x, 0, 221-w*.42, d, w*.84, w*.84, skin)
    for s in PAIRS:
        box(m, 23, 87*s, 233, 293, 5, 5, "#ba7")
        box(m, 20, 81*s, 151, 279, 35, 14, IRON)
    box(m, 281, 0, 163, 8, 94, 116, RIM, front=INK)
    box(m, 282, 0, 176, 9, 119, 90, RIM, front=INK)
    for i in range(6):
        rim = m.group((287, 0, 221), yaw=90, pitch=i*30)
        for s in PAIRS:
            box(rim, 0, 0, 58*s-3, 32, 6, 6, RIM)
    box(m, 290, 0, 207, 10, 29, 28, BRASS)
    box(m, 220, 0, 299, 55, 55, 56, IRON)
    box(m, 220, 0, 351, 72, 72, 14, IRON)
    box(m, 220, 0, 365, 76, 76, 9, RIM, top=INK)
    box(m, 34, 0, 296, 69, 69, 32, PINE)
    box(m, 34, 0, 328, 49, 49, 13, BRASS)
    box(m, -94, -33, 289, 12, 13, 54, BRASS)
    box(m, -94, -33, 338, 16, 17, 8, GOLD)
    box(m, 285, 0, 266, 30, 16, 34, IRON)
    box(m, 291, 0, 281, 31, 44, 43, BRASS)
    box(m, 308, 0, 286, 5, 34, 33, "*fd8", front="*ffe")
    return m


@model
def tender():
    """Place 4.50 m behind engine_front, coal still heaped against the high end."""
    m = Model()
    for x in (-74, 71):
        rail_wheels(m, x, 44)
    box(m, 0, 0, 79, 270, 149, 39, IRON)
    box(m, -5, 0, 110, 245, 229, 18, PINE)
    box(m, -5, 0, 128, 247, 231, 6, BRASS)
    box(m, -7, 0, 134, 238, 220, 112, "#164")
    box(m, -7, 0, 246, 242, 224, 9, PINE)
    box(m, -125, 0, 134, 11, 220, 139, PINE)
    box(m, -59, 0, 253, 131, 173, 23, INK)
    for s in PAIRS:
        box(m, -7, 110*s, 164, 155, 4, 56, BRASS)
        box(m, -7, 113*s, 169, 145, 4, 46, PINE)
        box(m, -7, 116*s, 182, 55, 4, 21, "#ba7")
        box(m, 81, 111*s, 134, 9, 5, 111, IRON)
    for x, y, h in ((-87, -51, 32), (-22, -24, 24), (-57, 46, 47), (44, 1, 14)):
        box(m, x, y, 253, 59, 77, h, INK, top=IRON)
    return m


@model
def tiny_door():
    """A miniature vestibule, right down to the empty plate and the gold mat border."""
    m = Model()
    box(m, 3, 0, 0, 6, 50, 75, DARK)
    box(m, 6, 0, 2, 3, 41, 67, WALNUT, front="wood")
    for s in PAIRS:
        box(m, 6, s*22, 0, 6, 5, 72, "#a65")
        box(m, 7, s*22, 1, 7, 6, 9, BRASS)
    box(m, 6, 0, 69, 8, 50, 4, BRASS, top=GOLD)
    for z, h in ((8, 17), (31, 23)):
        box(m, 8, 0, z, 2, 28, h, DARK, front="#a65")
        box(m, 9, 0, z+2, 2, 24, h-4, WALNUT)
    box(m, 8, 0, 57, 2, 22, 9, BRASS, front=GOLD)
    box(m, 10, 0, 59, 2, 18, 5, CREAM)
    box(m, 11, 0, 48, 4, 7, 5, BRASS, front=GOLD)
    for s in PAIRS:
        box(m, 13, 4*s, 39, 3, 2.5, 11, GOLD)
    box(m, 13, 0, 38, 4, 11, 3, GOLD)
    box(m, 11, 16, 27, 7, 6, 6, GOLD)
    box(m, 24, 0, 0, 28, 48, 1, VELVET, top=BRASS)
    box(m, 24, 0, 1, 24, 44, .5, "red_cloth")
    return m


@model
def waiting_ticket_machine():
    """A lacquered dispenser, one long slip curling out over the brass lip."""
    m = Model()
    box(m, 0, 0, 0, 53, 59, 7, DARK)
    box(m, 0, 0, 7, 44, 52, 5, BRASS)
    box(m, 0, 0, 12, 27, 38, 74, WALNUT)
    box(m, 14, 0, 20, 3, 28, 57, BRASS, front=VELVET)
    box(m, 0, 0, 86, 46, 65, 7, BRASS, top=GOLD)
    box(m, 0, 0, 93, 42, 61, 51, VELVET)
    box(m, 0, 0, 144, 43, 53, 9, ROSE)
    box(m, 0, 0, 153, 39, 38, 5, BRASS)
    desk_bell(m, 0, 0, 158)
    for s in PAIRS:
        box(m, 20, 26*s, 93, 5, 5, 52, BRASS)
        box(m, 21, 17*s, 128, 5, 4, 6, GOLD)
    box(m, 22, 0, 121, 5, 23, 20, BRASS)
    box(m, 25, 0, 125, 5, 16, 12, DARK, front=CREAM)
    box(m, 22, 0, 101, 6, 41, 13, BRASS, front=GOLD)
    box(m, 25, 0, 105, 2, 33, 6, INK)
    box(m, 34, 0, 107, 18, 24, 1, PAPER)
    g = m.group((43, 0, 108), pitch=-18)
    box(g, 0, 0, -27, 1, 24, 27, PAPER, front="art_ticket")
    box(g, 0, 0, -41, 1, 24, 14, CREAM)
    box(g, 0, 0, -38, 1.4, 23, 2, VELVET)
    return m


@model
def broom_bucket():
    """A straw broom leaning against the rim of a galvanised bucket."""
    m = Model()
    box(m, 0, 9, 0, 31, 31, 9, WINTER)
    box(m, 0, 9, 8, 35, 35, 24, "#8ab")
    box(m, 0, 9, 31, 39, 39, 4, "#bcd", top=IRON)
    box(m, 0, 9, 34, 33, 33, 1.5, WINTER, top="#456")
    for s in PAIRS:
        box(m, 10, 9+18*s, 27, 24, 2, 3, IRON)
    box(m, 22, 9, 26, 4, 39, 4, IRON)
    box(m, 22, 9, 25, 5, 16, 6, WALNUT)
    box(m, 0, -20, 0, 13, 22, 16, "#ec9")
    box(m, 0, -20, 15, 11, 19, 9, "#ec8")
    box(m, 0, -20, 13, 14, 24, 5, VELVET)
    for i in (-8, 0, 7):
        box(m, 6, i-20, 0, 2, 2, 10, "#963")
    g = m.group((0, -20, 22), yaw=90, pitch=28)
    box(g, 0, 0, 0, 5, 5, 120, "#da7")
    box(g, 0, 0, 115, 6, 6, 9, SUN)
    return m


@model
def tidy_cart():
    """Five numbered grey cubes on two tiers, one space still free."""
    m = Model()
    castors(m, 20, 47, 9)
    box(m, 0, 0, 18, 57, 120, 8, PINE, top="#896")
    for s in PAIRS:
        box(m, s*23, -58, 23, 5, 5, 76, PINE)
    box(m, 0, -58, 95, 51, 6, 6, WALNUT)
    box(m, 0, 57, 26, 56, 5, 9, PINE)
    for i in range(5):
        y, z = 36*(i%3-1), 26+35*(i//3)
        box(m, 0, y, z, 35, 35, 35, "#888" if i%2 else "#999", top="#aab")
        box(m, 0, y, z+31, 35.5, 35.5, 2, "#667")
        box(m, 18, y, z+6, 1.5, 20, 20, PAPER, front="art_inventory_%d" % (12+i))
        box(m, 19, y, z+25, 2, 5, 6, BRASS)
    return m


@model
def list_board():
    """A metre-high wall slate with chalk left in the tray beneath row seventeen."""
    m = Model()
    box(m, 2, 0, 0, 4, 140, 100, WALNUT)
    for row in range(2):
        for col in range(2):
            box(m, 4, (col-.5)*65, 50-44*row, 2, 65, 44, PINE, front="art_ledger_%d%d" % (row, col))
    box(m, 6, 0, 2, 12, 134, 4, "#a75")
    box(m, 9, 37, 6, 2, 12, 2, CREAM)
    box(m, 9, -5, 6, 6, 15, 5, INK, top=PUTTY)
    return m


@model
def chair_back():
    """Use the seated chair's mark. This one slid back 38 cm and turned askew."""
    m = wooden_chair()
    a = math.radians(-19)
    for g in m.groups:
        x, y, z = g.at
        g.at = (x*math.cos(a)-y*math.sin(a)-38, x*math.sin(a)+y*math.cos(a), z)
        g.yaw -= 19
    return m


@model
def coat_and_hat():
    """The blue coat with a soft brown felt hat hanging over its collar."""
    m = coat_hook()
    g = m.group((22, 3, 108), yaw=90, pitch=-12)
    box(g, 0, 0, -2, 44, 37, 4, "#964")
    box(g, 0, 0, 2, 31, 28, 11, "#a75")
    box(g, 0, 0, 3, 32, 29, 4, DARK)
    box(g, 0, 0, 13, 24, 22, 4, "#a75")
    return m


@model
def light_switch():
    """A porcelain lever in a bakelite plate, down when dark and up when lit."""
    m = Model()
    box(m, 2, 0, 0, 4, 23, 32, DARK, front=PUTTY)
    box(m, 4, 0, 4, 4, 15, 24, "#543", front=INK)
    for z in (2, 29):
        box(m, 4, 0, z, 2, 3, 2, RIM)
    g = m.group((6, 0, 16), pitch=43, move="tilt -86")
    box(g, 6, 0, -3, 14, 8, 6, CREAM)
    box(g, 13, 0, -4, 6, 10, 8, "#fd9")
    box(m.group(move="awake"), 7, 0, 25, 2, 8, 2, "*af8")
    return m


def string_phone(side):
    """Matching ribbed cans on wall shelves, each with two metres of taut cord."""
    m = Model()
    for s in PAIRS:
        box(m, 3, s*21, 0, 5, 5, 17, PINE)
        box(m, 16, s*21, 12, 31, 5, 5, PINE)
    box(m, 21, 0, 17, 42, 58, 4, WALNUT, top="pale_wood")
    # The cord leaves the bottom. In the upright can it passes through the mouth.
    if side:
        g = m.group((9, -5, 32), yaw=21, pitch=90)
        box(m, 7, -6, 32, 1.5, 1.5, 200, PAPER)
        box(m, 8, -5, 30, 6, 4, 4, BRASS)
    else:
        g = m.group((21, 0, 21))
        box(m, 21, 0, 48, 1.5, 1.5, 200, PAPER)
    box(g, 0, 0, 0, 21, 21, 2, "#cde")
    box(g, 0, 0, 2, 19, 19, 20, WINTER, top=INK)
    for z in (3, 6, 17, 20):
        box(g, 0, 0, z, 20, 20, 1.5, "#bcd")
    box(g, 0, 0, 8, 20, 20, 8, ROSE if side else PINE)
    box(g, 10, 0, 9, 1, 9, 6, CREAM)
    for s in PAIRS:
        box(g, s*9, 0, 21, 3, 21, 6, "#bcd", top=SNOW)
        box(g, 0, s*9, 21, 15, 3, 6, "#bcd", top=SNOW)
    return m


@model
def tin_phone():
    """The green end of the line, upright on its shelf."""
    return string_phone(False)


@model
def tin_phone_side():
    """The red end tipped over on an identical shelf."""
    return string_phone(True)


# THE BRIDGES. Each pair has stopped in the middle of one row.
PINK_WOOL, LEAF_WOOL, ICE_WOOL = "#f79", "#7e6", "#8cf"


def knitting(first, second):
    """Two balls feed one striped scarf draped over a low wooden stand."""
    m = Model()
    near = m.group(detail="near")
    for s, dye in zip(PAIRS, (first, second)):
        box(m, 0, 38*s, 0, 42, 9, 7, DARK)
        box(m, 0, 38*s, 7, 7, 7, 89, WALNUT)
        box(m, 0, 38*s, 94, 11, 11, 7, BRASS, top=GOLD)
        # The tails meet the strands on the floor exactly half a metre apart
        # from the centre. Ridged wraps cross the front of each ball.
        box(m, 50, 50*s, 0, 26, 27, 31, dye)
        box(m, 50, 50*s, 5, 31, 33, 21, dye)
        wrap = m.group((66, 50*s, 15), yaw=90, pitch=s*33, detail="near")
        for z in (-5, 1):
            box(wrap, 0, 0, z, 25, 2, 3, CREAM)
        box(near, 36, 50*s, 15, 3, 3, 79, dye)
        box(near, 25, 50*s, 92, 24, 3, 3, dye)
        box(near, 14, 42*s, 92, 3, 18, 3, dye)

    box(m, 2, 0, 82, 12, 79, 9, WALNUT)
    for row in range(6):
        dye = first if row % 2 == 0 else second
        box(m, 10, 0, 17+row*12, 7, 66, 12, dye)
    for i in range(8):
        y = -28 + 8*i
        dye = second if i % 2 == 0 else first
        box(near, 10, y, 7+i%2*3, 5, 4, 11, dye)
        box(near, 11, y, 87, 7, 5, 11, dye)
        box(near, 14, y, 42, 2, 6, 10, dye)
        box(near, 14, y, 54, 2, 6, 10, first if dye == second else second)

    # One needle holds the live row. The other is through its last stitch.
    box(m, 10, 0, 91, 4, 110, 4, CREAM)
    box(m, 10, -55, 89, 8, 8, 8, GOLD)
    free = m.group((16, 28, 94), yaw=90, pitch=36)
    box(free, -31, 0, -2, 94, 4, 4, CREAM)
    box(free, -78, 0, -4, 8, 8, 8, GOLD)
    return m


# Knitting and the line in Common Ground. The order goes from the waiting
# room to the station, the same as the posts seen from the south.
WOOL = ("#2dc", "#f88", "#8e4", "#9df")


@model
def common_scarf():
    """Three sags in one scarf, four colours woven through one another.
    The middle of the cloth is 103 cm up at each brass collar.
    """
    m = Model()
    for i in range(12):
        # Four chords per span. The little overlap closes the mitres.
        z = (103, 68, 56, 68, 103)
        a, b = z[i % 4], z[i % 4+1]
        pitch = math.degrees(math.atan2(a-b, 100))
        x = 100*i-550
        width = math.hypot(100, a-b)+7
        col = WOOL[i//3]
        mid = (x, 0, (a+b)/2)
        g = m.group(mid, pitch=pitch)
        box(g, 0, 0, -20, width, 6, 40, None, left=col, right=col, top=col)
        # A pale welt and short bars of the neighbouring dye repeat on
        # both faces. The edge catches the light as the title goes round.
        hem = m.group(mid, pitch=pitch, detail="close")
        box(hem, 0, 0, -17, width, 7, 4, None, left=CREAM, right=CREAM)
        if i % 3 != 1:
            band = WOOL[(i//3 + (1 if i%3 else -1)) % 4]
            box(hem, 30 if i%3 else -30, 0, -13, 13, 7, 26, None, left=band, right=band)
    for sign in PAIRS:
        shade = WOOL[0 if sign < 0 else 3]
        x = sign*613
        box(m, x, 0, 39, 30, 8, 83, None, left=shade, right=shade, top=CREAM)
        tassel = m.group(detail="close")
        box(tassel, x, 0, 47, 31, 9, 6, None, left=CREAM, right=CREAM)
        for j in (-1, 0, 1):
            box(tassel, x+10*j, 0, 25+3*j, 6, 6, 15-3*j, None, left=shade, right=shade)
    return m


@model
def knitting_rose():
    """The hotel and the wheel have started a scarf."""
    return knitting(PINK_WOOL, LEAF_WOOL)


@model
def knitting_green():
    """The first snow is caught in a row of green."""
    return knitting(LEAF_WOOL, ICE_WOOL)


@model
def knitting_ice():
    """The station's blue alternating with the hotel's rose."""
    return knitting(ICE_WOOL, PINK_WOOL)


@model
def chair_scarf():
    """A short end of the same cloth over the bent crest, fringe on the outside."""
    m = Model()
    box(m, -26, 4, 95, 16, 29, 4, WOOL[0])
    box(m, -19, 4, 75, 4, 29, 21, WOOL[0])
    for i, dye in enumerate(WOOL):
        z = 79-16*i
        box(m, -32, 4, z, 5, 29, 16, dye)
        box(m, -35, 4, z+2, 1.5, 29, 2, CREAM)
    for j in range(5):
        box(m, -32, 4+6*(j-2), 20+j%2*3, 4, 3, 12-j%2*3, WOOL[-1])
    return m


@model
def attic_window():
    """A silhouette at twice life size, seen only from outside the glass.
    The tilted head and the chair have to read separately when the seat empties.
    """
    m = Model()
    # Only the south window opens on this little room. At title distance
    # there is room for the silhouette, its edge and their reflections.
    box(m, 0, 182, 144, 370, 176, 10, DARK, top="#b75")
    box(m, 120, 182, 0, 94, 157, 144, INK)
    box(m, -145, 182, 0, 15, 157, 144, WALNUT)
    box(m, -128, 163, 154, 9, 11, 76, BRASS)
    box(m, -128, 163, 225, 79, 44, 25, "#294", bottom=GLASS)
    box(m, 0, -40, 80, 100, 13, 112, WALNUT, top=BRASS)
    box(m, 0, 0, 84, 100, 94, 10, WALNUT)
    for s in PAIRS:
        box(m, s*42, -40, 0, 11, 11, 84, WALNUT)
    asleep = m.group(move="asleep")
    box(asleep, 0, 7, 94, 82, 64, 107, "#cc9")
    box(asleep, 0, 22, 199, 22, 18, 19, IRON)
    box(m.group((0, 22, 210), yaw=90, pitch=16, move="asleep"), 0, 0, 0, 65, 89, 70, "#ddc", top=CREAM)
    return m


def strand(m, points, dye, width=4):
    """Join short pieces of yarn in space. Each joint overlaps by one radius."""
    for a, b in zip(points, points[1:]):
        dx, dy, dz = (q-p for p, q in zip(a, b))
        yaw = math.degrees(math.atan2(dy, dx))
        pitch = math.degrees(math.atan2(-dz, math.hypot(dx, dy)))
        g = m.group(a, yaw=yaw, pitch=pitch, detail="near")
        r = width/2
        g.block(-r, -r, -r, math.hypot(dx, dy, dz)+r, r, r, dye,
                front=None, back=None)


@model
def windings():
    """Two turns round a tree with the last turn still on its way down."""
    m = Model()
    strand(m, [(15, -9, 1), (16, -13, 18), (-15, -14, 22), (-15, 14, 25),
               (15, 14, 28), (15, -14, 35), (-14, -14, 32), (-14, 15, 40),
               (15, 15, 43), (15, -14, 44), (22, -33, 2)], WOOL[2])
    return m


@model
def caught_fan():
    """A green snarl pulled nearly tight round the extractor spindle."""
    m = Model()
    strand(m, [(2, 41, -131), (6, 44, -14), (23, 25, 12), (23, 4, 52),
               (23, -11, 46), (23, -5, 34), (23, 12, 37), (23, 5, 58),
               (23, -9, 55), (23, -18, 33), (22, 16, 20), (17, 34, -22),
               (6, 20, -67), (3, 19, -131)], WOOL[2])
    return m


@model
def frost_tail():
    """The arc of a falling thread, frozen at the very tip of the curve."""
    m = Model()
    strand(m, [(0, 0, 0), (18, 0, -3), (39, 2, -13), (54, 1, -37),
               (71, -2, -47), (88, -2, -48), (101, 0, -39)], WOOL[3], 4.5)
    near = m.group(detail="near")
    for x, y, z, drop in ((18, 0, -3, 13), (39, 2, -13, 26), (71, -2, -47, 19),
                          (83, -2, -48, 8), (98, 0, -43, 14)):
        box(near, x, y, z-drop, 2.5, 3, drop, "#def", front="#79c")
        box(near, x, y, z-drop*.42, 5, 5, drop*.42, "#adf", left="#eff")
    return m


# ANY MOMENT NOW. Things put by for later, and what happens when later comes.


@model
def jam_jar():
    """A paper label, a red preserve and a brass screw cap."""
    m = Model()
    box(m, 0, 0, 0, 30, 30, 36, "#a32", front="#c43", top="#e64")
    box(m, 0, 0, 36, 26, 26, 4, "#843")
    box(m, 0, 0, 40, 29, 29, 5, BRASS, top=GOLD)
    box(m, 15, 0, 9, 2, 22, 15, CREAM)
    box(m, 16, 0, 15, 2, 14, 3, VELVET)
    box(m, 15, 12, 26, 1, 2, 7, "#f97")
    return m


@model
def bottled_planet():
    """The last jar in the pantry. Turn a small ringed planet in a jar of night."""
    m = Model()
    box(m, 0, 0, 0, 52, 52, 3, RIM)
    box(m, 0, 0, 3, 51, 51, 54, "+012")
    box(m, -24, 0, 3, 2, 51, 54, "#113")
    box(m, 0, 0, 57, 45, 45, 6, PINE)
    box(m, 0, 0, 63, 49, 49, 6, BRASS, top=GOLD)
    for s in PAIRS:
        box(m, 25, s*24, 5, 2, 2, 50, "+376")
    box(m, 26, 19, 36, 1, 2, 14, "*acf")
    for y, z in ((-16, 43), (13, 49), (-12, 8), (17, 15)):
        box(m, -12, y, z, 2, 2, 2, "*bdf")
    planet = m.group((0, 0, 30), move="spin 11")
    box(planet, 0, 0, -10, 18, 18, 20, "*f96", top="*fd9")
    box(planet, 0, 0, -6, 22, 22, 12, "*fc7", bottom="*a56")
    box(planet, 0, 0, 2, 23, 23, 3, "*fd9")
    ring = m.group((0, 0, 30), yaw=90, pitch=-23)
    for i in range(8):
        t = math.radians(i * 45)
        # Leave a gap between the brightest band and the ring.
        x, y = 19*math.cos(t), 19*math.sin(t)
        box(ring, x, y, 0, 4+13*math.sin(t)**2, 4+13*math.cos(t)**2, 2, "*fa8")
    return m


def counting_sheep(pitch, speed, fleece, nose):
    """Somersault in profile so both sleepers can count the same flock."""
    m = Model()
    g = m.group(pitch=pitch, move="roll %d" % speed)
    box(g, -3, 0, -13, 49, 30, 30, fleece)
    box(g, -6, 0, -10, 32, 36, 32, fleece)
    box(g, -29, 0, 2, 10, 11, 10, fleece)
    box(g, 23, 0, -3, 21, 21, 22, nose)
    box(g, 29, 0, -6, 14, 22, 9, "#f97")
    box(g, 20, 0, 15, 18, 25, 8, fleece)
    for s in PAIRS:
        box(g, 15, s*13, 11, 8, 9, 6, "#f97")
        box(g, 28, s*11, 7, 4, 2, 5, "*fff" if nose == INK else INK)
        for x in (-18, 12):
            box(g, x, s*9, -25, 8, 7, 13, nose)
    return m


@model
def first_sheep():
    """Go over the pillow feet first."""
    return counting_sheep(65, 35, CREAM, INK)


@model
def black_sheep():
    """The middle child goes the other way."""
    return counting_sheep(15, -44, INK, CREAM)


@model
def last_sheep():
    """Catch up with the first sheep every twelve seconds."""
    return counting_sheep(-65, 65, CREAM, INK)


@model
def small_hours():
    """An amber nightlight at the head of the cradle."""
    m = Model()
    box(m, 0, 0, 0, 19, 19, 5, PINE)
    box(m, 0, 0, 5, 5, 5, 26, GOLD)
    box(m, 0, 0, 17, 25, 25, 16, "*f96")
    box(m, 0, 0, 22, 28, 28, 7, "*fe9")
    box(m, 0, 0, 11, 38, 38, 28, "+321")
    return m


# IDLE's handiwork. The centimetre dimensions meet the knitted decal at each
# hem so that a floor run can fold out into the room without an extra seam.
@model
def idle_knitting():
    """A fat ball wound in two directions, the needles parked in an open stitch."""
    m = Model()
    box(m, 0, 0, 0, 20, 20, 34, "idle_wool")
    box(m, 0, 0, 4, 28, 28, 26, "idle_wool")
    box(m, 0, 0, 8, 34, 19, 18, "idle_wool")
    box(m, 0, 0, 8, 19, 34, 18, "idle_wool")
    for k in (-1, 1):
        g = m.group((0, 4*k, 15), yaw=90, pitch=28*k)
        box(g, 0, 0, -9, 2, 2, 47, "#fd8")
        box(g, 0, 0, 38, 5, 5, 4, "#e84")
    strand(m, [(13, 4, 7), (25, 9, 1), (29, -7, 1), (21, -4, 1), (32, 5, 1)], WOOL[0], 2.3)
    return m


@model
def mended_stool():
    """Different feet, a splice, two splints and a seat stitched back together."""
    m = Model()
    for x, y, wood in ((14, -14, WALNUT), (-14, 14, "#e95"), (14, 14, PINE), (-14, -14, DARK)):
        box(m, x, y, 0, 6, 6, 42, wood)
    box(m.group(detail="near"), 0, -14, 15, 28, 4, 4, WALNUT)
    box(m, 0, -11, 42, 42, 19, 7, "#d73")
    box(m, 0, 10, 42, 42, 21, 7, "#b64")
    g = m.group(detail="close")
    box(g, 18, -14, 4, 3, 6, 25, "#eba")
    box(g, 14, 18, 19, 6, 3, 18, "#965")
    for z, color in ((6, WOOL[0]), (24, GOLD)):
        box(g, 15, -14, z, 11, 8, 3, color)
        box(g, 14, 15, z+9, 8, 11, 3, color)
    for i in range(-2, 3):
        box(g, i*8, -1, 49, 2, 9, 1, WOOL[0])
    return m


def cutting(n):
    """Every cutting is the same plant with the next brass serial number."""
    m = Model()
    box(m, 0, 0, 0, 32, 32, 28, "#a43")
    box(m, 0, 0, 26, 37, 37, 5, "#d74", top="#321")
    box(m, 16.6, 0, 5, 2, 19, 18, GOLD, front=f"art_inventory_{n}")
    for i in range(5):
        leaf = m.group((0, 0, 29), yaw=72*i, pitch=12+10*i,
                       detail="near" if i%2 else "all")
        box(leaf, 0, 0, 0, 4, 13, 64-6*i, "leaves", top="#9b3")
    return m


@model
def cutting_12():
    """The oldest cutting in the row, beside the stair."""
    return cutting(12)


@model
def cutting_13():
    """The next numbered cutting on the sunken nursery floor."""
    return cutting(13)


@model
def cutting_14():
    """The cutting below the lowest point of the crystal."""
    return cutting(14)


@model
def cutting_15():
    """The last of the small pots in the nursery."""
    return cutting(15)


@model
def cutting_16():
    """One more for the dark end of the gallery."""
    return cutting(16)


@model
def petal_shade():
    """A low amber shade made of folded paper, hung by a twisted cord."""
    m = Model()
    box(m, 0, 0, -100, 3, 3, 100, DARK)
    box(m, 0, 0, -104, 13, 13, 10, BRASS)
    box(m, 0, 0, -122, 47, 47, 18, "*ea5")
    box(m, 0, 0, -145, 67, 67, 24, "*fc7", bottom="*ffe")
    box(m, 0, 0, -148, 70, 70, 4, "#0a9", bottom="*fd9")
    g = m.group(yaw=45, detail="close")
    box(g, 0, 0, -144, 64, 64, 28, "*fa5", bottom="*ffe")
    box(g, 0, 0, -147, 66, 66, 3, PINE, bottom="*fd9")
    box(m, 0, 0, -156, 18, 18, 8, "*ffe")
    return m


@model
def visitor_gallery():
    """Three gilt frames hanging in a row, each just a little wider than the last."""
    m = Model()
    for i in range(3):
        y, size = (i-1)*91, 65+i*7
        box(m, 3, y, 0, 6, size+7, size+7, WALNUT, front=BRASS)
        box(m, 6, y, 3.5, 3, size, size, None, front=f"idle_sketch_{i}")
    return m


@model
def counted_days():
    """The corners of two neighbouring tally panels meet to make one cloth."""
    m = Model()
    for y in (-50, 50):
        box(m, 2, y, 0, 4, 100, 94, WALNUT, front="idle_tally")
    return m


@model
def blue_puzzle():
    """Fifteen identical pieces in place and one by itself just off the board."""
    m = Model()
    box(m, 0, 0, 0, 60, 60, 1.8, DARK, top="idle_jigsaw")
    g = m.group((2, 51, 0), yaw=21)
    box(g, 0, 0, 0, 13, 13, 1.7, "#2a9")
    for x, y in ((-7, 0), (0, 7)):
        box(g, x, y, 0, 4, 4, 1.6, "#2a9")
    return m


@model
def woven_mat():
    """Three woven medallions with a fringe at the two short ends."""
    m = Model()
    for y in (-94, 0, 94):
        box(m, 0, y, 0, 144, 94, 1.4, PINE, top="idle_rug")
    g = m.group(detail="close")
    for y in PAIRS:
        for x in range(-66, 67, 12):
            box(g, x, y*145, 0, 7, 10, 1, "#e95")
    return m


@model
def scarf_shelf():
    """The scarf goes over the plant ledge and falls back against the wall."""
    m = Model()
    box(m, 31, 0, 0, 62, 38, 4, WOOL[0])
    box(m, 61, 0, -94, 4, 38, 96, "#1ba")
    g = m.group((61, 0, -94), pitch=30)
    box(g, 0, 0, -122, 4, 38, 123, "#1ba")
    for z in (-80, -70, -12):
        box(m, 63, 0, z, 1, 37, 4, "#9fe")
    return m


@model
def wrapped_pipe():
    """A handrail with two turns of knit, joining the floor runs at its feet."""
    m = Model()
    box(m, 0, 0, 77, 8, 208, 8, BRASS, top=GOLD)
    g = m.group(detail="close")
    for sign in PAIRS:
        box(m, 0, sign*73, 0, 9, 9, 78, PINE)
        box(g, 0, sign*73, 0, 19, 19, 6, BRASS)
        box(m, 0, sign*67, 72, 16, 40, 18, "#099", top=WOOL[0])
        box(g, 0, sign*64, 73, 17, 5, 18, "#9ed")
        box(m.group((0, sign*100, 0), yaw=90, pitch=-sign*18),
            0, 0, 0, 4, 38, 89, WOOL[0])
    box(m, 0, 0, 75, 12, 104, 13, WOOL[0])
    return m


# Three fragments of the last second in the Station's side rooms.
@model
def jumping_alarm():
    """Twin bells, splayed feet, a red second hand. Nothing under either foot."""
    m = Model()
    box(m, 0, 0, 6, 13, 33, 33, "#b32", top="#e63")
    box(m, 7, 0, 7, 2, 31, 31, GOLD)
    box(m, 9, 0, 8, 2, 29, 29, None, front="dial")
    hands(m, 11, 22, 12, long_color="#e22")
    for s in PAIRS:
        box(m, 0, s*10, 0, 7, 6, 7, BRASS)
        g = m.group((0, s*10, 37), yaw=90, pitch=22*s)
        box(g, 0, 0, 0, 3, 4, 9, DARK)
        box(g, 0, 0, 5, 14, 13, 5, BRASS)
        box(g, 0, 0, 10, 9, 10, 3, GOLD)
    box(m, 0, 1, 39, 3, 3, 9, DARK)
    box(m, 0, 1, 46, 5, 8, 4, GOLD)
    return m


@model
def night_call():
    """A telephone with a bed of its own for the receiver. Fit on a standard desk."""
    m = Model()
    # The dial turned towards the caller. Not a single finger in it.
    box(m, 3, -47, 0, 53, 60, 10, "#721")
    box(m, 2, -47, 10, 46, 57, 12, "#d32")
    box(m, -11, -47, 22, 22, 53, 12, "#c21")
    for s in PAIRS:
        box(m, -11, -47+s*19, 34, 10, 6, 9, "#e42")
    g = m.group((8, -47, 22), pitch=30)
    box(g, 0, 0, -5, 36, 47, 8, "#d32")
    box(g, 0, 0, 3, 30, 31, 2, INK)
    box(g, 0, 0, 5, 13, 13, 1, CREAM)
    for i in range(10):
        a = math.radians(30*i+50)
        box(g, 11*math.cos(a), 11*math.sin(a), 5, 4, 4, 1, "#db7")
    # The cable hangs below the desk, loops twice and ends on the pillow.
    strand(m, [(21, -26, 12), (46, -30, 5), (51, -27, -31), (52, -10, -47),
               (52, -2, -28), (51, -11, -18), (51, -14, -44), (52, 8, -49),
               (51, 18, -21), (49, 15, 14), (17, 14, 22)], INK, 3)
    for x in PAIRS:
        for y in (3, 80):
            box(m, x*19, y, 0, 5, 5, 35 if y == 3 else 19, WALNUT)
            box(m, x*19, y, 35 if y == 3 else 19, 6, 6, 5, GOLD)
    box(m, 0, 42, 8, 42, 80, 5, WALNUT)
    box(m, 0, 42, 13, 40, 78, 4, CREAM)
    box(m, 0, 16, 17, 33, 19, 5, "white_cloth")
    box(m, 0, 42, 22, 8, 55, 8, "#a11")
    for y in (15, 69):
        box(m, 0, y, 21, 20, 16, 12, "#e32", top="#f43")
    box(m, 0, 45, 17, 44, 34, 14, "patchwork")
    box(m, 0, 30, 29, 45, 8, 4, "#adc")
    return m


def loose_wheel(m, x, y, z, radius):
    """Six pairs of teeth around a hollow wheel on the clockmaker's bench."""
    for angle in range(0, 180, 30):
        g = m.group((x, y, z), yaw=90, pitch=angle, detail="near")
        for s in PAIRS:
            box(g, 0, 0, s*radius-radius*.22, radius*.56, 4, radius*.37, BRASS)
            box(g, 0, 0, s*radius-radius*.12, radius*.24, 3, radius*.4, GOLD)
        if angle%60 == 0:
            box(g, 0, 0, -radius, 3, 2, radius*2, BRASS)
    box(m, x, y, z-4, 9, 8, 8, IRON, front=GOLD)


@model
def unfinished_second():
    """The clock has sprung apart. Its hands keep their places in the air."""
    m = Model()
    # Mount the back against a wall and let the escapement drift out towards
    # the bare face, its two hands and their tiny fallen brass pin.
    box(m, 8, 0, -53, 15, 106, 106, PINE)
    box(m, 16, 0, -47, 3, 94, 94, IRON, front="#112")
    for s in PAIRS:
        box(m, 19, s*39, -41, 6, 7, 81, BRASS)
        box(m, 22, s*39, 34, 6, 8, 8, GOLD)
    box(m, 32, 0, -3, 33, 6, 6, BRASS)
    loose_wheel(m, 34, -12, 18, 22)
    loose_wheel(m, 56, 18, -19, 15)
    box(m, 82, -9, -39, 5, 78, 78, BRASS, front="dial")
    for i, (x, angle, length, color) in enumerate(((109, -5, 24, INK), (122, 1, 34, "#e32"))):
        g = m.group((x, -9, 0), yaw=90, pitch=angle)
        box(g, 0, 0, -6, 5-i*2, 3, length+6, color)
        box(g, 0, 0, -3, 6, 4, 6, GOLD)
    box(m.group((133, -11, -9), pitch=29), 0, 0, -1, 11, 2, 2, BRASS)
    box(m, 139, -11, -15, 4, 6, 6, GOLD)
    for x, y, z in ((28, -22, -32), (71, 25, 1), (89, -13, -53), (110, 16, -61)):
        box(m.group((x, y, z), pitch=y*4, detail="near"), 0, 0, 0, 9, 5, 5, "#b85")
    return m


# Snow and post on the loading dock.
@model
def parcel_hatch():
    """The parcel window's pendant sign shows the same stamp as the box inside."""
    m = Model()
    for s in PAIRS:
        box(m, 3, s*56, 0, 9, 12, 203, "#a53", front="#e95")
        box(m, 5, s*56, 2, 12, 16, 21, PINE)
        box(m, 5, s*56, 175, 12, 16, 22, BRASS)
        box(m, 9, s*56, 182, 6, 7, 7, "*fd8")
    box(m, 11, 0, 200, 25, 138, 14, PINE, front=BRASS, bottom="*fd8")
    box(m, 12, 0, 214, 30, 144, 6, SNOW)
    # Only a finger thick. Its face turns towards the arriving passenger.
    box(m, 44, 92, 251, 88, 7, 7, BRASS)
    for s in PAIRS:
        box(m, 45+s*24, 92, 239, 4, 4, 13, IRON)
        box(m, 45+s*24, 92+s*10, 228, 4, 4, 13, IRON)
        box(m, 45+s*24, 92+s*5, 238, 4, 14, 3, IRON)
    g = m.group((45, 92, 144), yaw=-67)
    box(g, 0, 0, 0, 9, 88, 81, BRASS)
    box(g, 0, 0, 5, 11, 71, 71, PINE, front="box_station", back="box_station")
    box(g, 0, 0, 81, 16, 92, 5, SNOW)
    box(g, 0, 0, -4, 14, 92, 5, PINE)
    return m


@model
def shovelful():
    """One last scraped bank of snow and the spray already over the lip."""
    m = Model()
    for x, y, w, h in ((-49, -5, 46, 13), (-21, -8, 39, 25),
                       (6, 0, 55, 29), (37, -2, 27, 19)):
        box(m.group((x, y, 0), yaw=x*.3), 0, 0, 0, w, 48, h, "#9bc", top="#cde")
        box(m, x, y, h, w*.64, 31, h*.4, "#bcd", top=SNOW)
    for x, y, z, size in ((21, 42, 28, 16), (11, 54, 24, 8), (45, 42, 19, 10),
                          (30, 71, 14, 11), (47, 69, -9, 7), (39, 82, -12, 17),
                          (15, 93, -42, 12), (61, 107, -68, 8), (30, 115, -108, 11)):
        g = m.group((x, y, z), yaw=z*5, pitch=2*y, detail="near")
        box(g, 0, 0, 0, size, size, size, "#bce", top=SNOW)
    return m


def capstan(drive):
    """A low octagonal flywheel. The green well between the flanges
    of its brass winch has all but disappeared under the winding.
    """
    m = Model()
    for i in range(4):
        tyre = m.group(yaw=22.5+45*i)
        for s in PAIRS:
            box(tyre, 0, s*178, 0, 154, 22, 24, PINE, top=SUN)
        spoke = m.group(yaw=45*i, move=drive)
        box(spoke, 0, 0, 6, 354, 16, 12, CREAM if i else GOLD)
    box(m, 0, 0, 19, 85, 85, 12, BRASS)
    box(m, 0, 0, 31, 63, 63, 29, WOOL[2])
    end = m.group(move=drive)
    box(end, 0, 0, 60, 86, 86, 12, PINE, top=GOLD)
    box(end, 30, 0, 72, 17, 17, 22, SUN)
    # The turns that missed the groove have caught on the handle.
    for angle, y in ((27, -15), (-39, 18)):
        loop = m.group((0, 0, 74), yaw=angle, pitch=6, move=drive)
        box(loop, 0, y, 0, 105, 10, 9, WOOL[2], top="#ad5")
    return m


@model
def winding_on():
    """Wind the four households onto the two ends of one axle."""
    return capstan("spin 154")


@model
def paid_out():
    """Stop both the winch and its spokes at once."""
    return capstan(None)


def ventilator(drive):
    """Large fans in the two outer bearings of the northern bulkhead."""
    m = Model()
    box(m, 0, 0, 0, 231, 231, 10, PINE, top=IRON)
    for i in range(3):
        blade = m.group(yaw=60*i+14, move=drive)
        box(blade, 0, 0, 10+i, 208, 23, 6, "#8cc" if i else CREAM)
    box(m, 0, 0, 17, 54, 54, 21, BRASS, top=SUN)
    return m


@model
def fan_on():
    """Spin with the axle under power."""
    return ventilator("spin -206")


@model
def fan_off():
    """Show the colours of the individual blades when the air stops."""
    return ventilator(None)


def drawstring(length, loose):
    """Keep both ends of a strand attached as the middle bellies out.
    Model +z runs from the floor up to one of the two winches.
    """
    m = Model()
    d = 68 if loose else 7
    h = length
    # The two lengths cross and double back through one another on the drum.
    path = [(0, 0, 2), (0, d, h*.4), (0, d*.45, h*.73), (0, 23, h-29),
            (0, -47, h-22), (-10, -12, h+58), (4, 58, h-8), (10, -16, h-49)]
    strand(m, path, WOOL[2], 10)
    for g in m.groups[:4]:
        g.detail = DETAILS["all"]
    return m


@model
def lawn_line():
    """The longest of the four strands runs down to the lawn."""
    return drawstring(1000, False)


@model
def lawn_slack():
    """Bow towards the deck as the last turn comes off the spool."""
    return drawstring(1000, True)


@model
def deck_line():
    """The line to the observers' deck is a metre shorter."""
    return drawstring(900, False)


@model
def deck_slack():
    """The third floor gives back a loop of yarn."""
    return drawstring(900, True)


@model
def wall_line():
    """The two side walls use matching lengths of green wool."""
    return drawstring(750, False)


@model
def wall_slack():
    """Leave the end on the winding as the strand loosens."""
    return drawstring(750, True)


def hub_vault(opened):
    """The axle lock's dial in a lighter octagonal casting. The large
    flywheels share its outline, and all three can be seen in one view.
    """
    m = Model()
    for depth, width, height in ((24, 213, 88), (23, 161, 161), (22, 88, 213)):
        box(m, 12, 0, 120-height/2, depth, width, height, PINE, front=MINT)
    for i in range(4):
        rim = m.group((14, 0, 120), yaw=90, pitch=45*i)
        for s in PAIRS:
            box(rim, 0, 0, s*108-12, 96, 28, 24, BRASS, right=GOLD)
    for s in PAIRS:
        box(m, 14, -107, 120+s*46-15, 25, 25, 30, PINE)
        box(m, 28, s*75, 110, 12, 48, 20, BRASS)
        box(m, 37, s*75, 85, 10, 12, 70, GOLD)
    lock_dial(m, opened)
    if opened:
        box(m, -4, 0, 110, 8, 183, 20, BRASS)
        box(m, -11, 0, 99, 9, 42, 42, PINE, back=GOLD)
        for g in m.groups:
            x, y, z = g.at
            g.at = (y, 14-x, z)
            g.yaw -= 90
    return m


@model
def hub_lock():
    """Face the lawn while SPIN tries the keyhole."""
    return hub_vault(False)


@model
def hub_lock_open():
    """Keep the bolts and the keyhole on the leaf as it swings open."""
    return hub_vault(True)


@model
def last_crop():
    """A squat espalier. Let the whole silhouette of the planet
    show through the window above the fruit.
    """
    m = Model()
    box(m, 0, 0, 0, 26, 27, 127, WALNUT)
    for s in PAIRS:
        box(m, s*49, 0, 99+12*s, 92, 83, 58, "canopy", top="#8b4")
        box(m, s*49, -41, 106+12*s, 19, 17, 20, TOMATO)
        box(m, s*90, 0, 119+12*s, 19, 17, 20, "#f64")
    box(m, 8, 0, 128, 97, 95, 62, "canopy", top=LIME)
    box(m, -12, -48, 132, 18, 18, 18, TOMATO)
    return m


@model
def last_can():
    """A broad handle, flared rose and open rim beneath the ball of water."""
    m = Model()
    box(m, 0, 0, 0, 23, 33, 29, "#4b9")
    box(m, 0, 0, 26, 25, 36, 5, MINT, top="#277")
    box(m, 0, 26, 6, 5, 5, 21, PINE)
    for z in (5, 23):
        box(m, 0, 21, z, 5, 12, 5, PINE)
    spout = m.group((0, -12, 5), yaw=-90, pitch=48)
    box(spout, 0, 0, 0, 8, 8, 44, MINT)
    box(spout, 0, 0, 42, 14, 14, 7, SUN, top="#963")
    return m


@model
def kitchen_island():
    """A long enamel cupboard bolted to the eastern wall, 102 cm to its top."""
    m = Model()
    box(m, 0, 0, 0, 120, 355, 94, "#396")
    box(m, 0, 0, 94, 133, 380, 8, CREAM, top="pale_wood")
    for i in (-1, 0, 1):
        box(m, 61, i*116, 12, 7, 110, 81, MINT)
        box(m.group(detail="near"), 66, i*116, 74, 8, 43, 7, PINE)
    return m


@model
def second_helping():
    """Lift two cups, a plate and its three tomatoes into different orbits.
    Off-centre pivots let everything roll as it leaves the worktop.
    """
    m = Model()
    for s in PAIRS:
        g = m.group((167*s, 139*s, 0), move="tilt %d" % (s*63))
        x = -167*s
        box(g, x, 0, 0, 36, 36, 42, CREAM, top="#632")
        box(g, x, 24*s, 9, 10, 17, 24, SUN)
    box(m.group(move="rise 99"), 0, 0, 0, 93, 165, 6, "white_cloth", top="#fc5")
    for x, y, h in ((-21, -50, 164), (16, 0, 334), (-8, 51, 219)):
        g = m.group((x, y, 6), move="rise %d" % h)
        box(g, 0, 0, 0, 40, 40, 36, TOMATO, top="#f83")
        box(g, 0, 0, 36, 20, 13, 7, LEAF)
    return m


@model
def spin_cycle():
    """The washing rises as far as its pegs allow. One sock has no peg."""
    m = Model()
    for s in PAIRS:
        box(m, 0, 220*s, 0, 13, 13, 292, "pale_wood")
        g = m.group((0, s*109, 278), move="tilt %d" % (s*82))
        cloth = SKY if s < 0 else CREAM
        hem = CREAM if s < 0 else "#fa4"
        box(g, 0, 0, -124, 8, 96, 124, cloth)
        box(g, 0, 0, -37, 9, 159, 33, cloth)
        box(g, 0, 0, -17, 11, 36, 17, hem)
        box(g, 0, 0, -115, 10, 96, 11, hem)
    box(m, 0, 0, 277, 4, 440, 5, "#deb")
    sock = m.group((0, 0, 220), move="rise 176")
    box(sock, 0, 0, 0, 10, 21, 58, TOMATO)
    box(sock, 0, -9, -6, 12, 39, 20, TOMATO)
    box(sock, 0, 0, 43, 12, 23, 9, CREAM)
    return m


@model
def lookout():
    """A brass telescope aimed through the northern window above the laundry."""
    m = Model()
    for a in (0, 120, 240):
        leg = m.group((0, 0, 146), yaw=a, pitch=-25)
        box(leg, 0, 0, -161, 11, 11, 161, "pale_wood")
    box(m, 0, 0, 134, 38, 38, 30, PINE)
    g = m.group((0, 0, 174), pitch=-39)
    box(g, 0, 0, -18, 192, 36, 36, BRASS)
    box(g, 83, 0, -28, 53, 56, 56, GOLD, front="#3ac")
    box(g, -92, 0, -10, 74, 20, 20, PINE)
    return m


@model
def off_duty():
    """One slipper turns over before the other has left the deck."""
    m = Model()
    for s in PAIRS:
        g = m.group((s*126, s*19, 0), move="tilt %d" % (s*77+24))
        box(g, -126*s, 0, 0, 48, 25, 6, PINE, top=CREAM)
        box(g, 11-126*s, 0, 6, 26, 25, 13, TOMATO)
        box(g, 3-126*s, 0, 6, 8, 26, 15, CREAM)
    return m


@model
def spill():
    """The last water in the can rounds up above its rose and sheds two drops."""
    m = Model()
    sphere = m.group((0, -49, 137), yaw=28, move="bob 13 .105")
    box(sphere, 0, 0, 0, 34, 34, 54, "#5bc", top="#bff")
    box(sphere, 0, 0, 10, 51, 51, 34, "#4ae", top="#9ef")
    box(sphere, -25, 6, 34, 3, 14, 8, "*cff")
    for x, h in ((-22, 99), (19, 68)):
        box(m.group((x, -44, h), move="bob 14 .15"), 0, 0, 0, 14, 14, 14, "#8df")
    return m


@model
def windfalls():
    """Petals, fresh leaves and dark crumbs of earth drop upwards from the bed."""
    m = Model()
    for i in range(8):
        x, y, z = 83*i%263 - 131, 54*i%167 - 83, 48 + 113*i%285
        turn = "roll" if i%2 else "spin"
        g = m.group((x, y, z), yaw=i*40, pitch=i*19, move=f"{turn} {9+2*i}", detail="near")
        if i%3:
            box(g, 0, 0, 0, 24, 14, 5, WOOL[2] if i%2 else "#fab")
        else:
            box(g, 0, 0, 0, 12, 13, 10, WALNUT)
    return m


# WATCH YOUR STEP. The garden gate and the little lamp above it.


@model
def porch():
    """A garden gate with a pitched copper cap. The path goes along
    local +x. Even the underside of the beam is above head height.
    """
    m = Model()
    for s in PAIRS:
        box(m, 0, s*151, 0, 30, 29, 17, PINE)
        box(m, 0, s*151, 17, 17, 18, 238, "pale_wood")
        box(m, 0, s*151, 76, 21, 22, 10, BRASS)
        box(m, 0, s*151, 191, 21, 22, 38, "*fd7")
        box(m, 0, s*151, 225, 31, 31, 11, PINE)
        slope = m.group((0, 0, 303), yaw=90, pitch=s*18)
        box(slope, s*95, 0, -8, 194, 64, 16, PINE, top="#278")
        box(slope, s*94, 0, -3, 190, 68, 6, BRASS)
    box(m, 0, 0, 235, 23, 327, 17, WALNUT)
    box(m, 0, 0, 234, 25, 273, 5, "*f93")
    return m


@model
def porch_light():
    """A warm window under a pitched roof. Local +z points at the reader
    so that the same lamp can go on the floor above a trapdoor.
    """
    m = Model()
    box(m, 0, -5, 0, 91, 74, 12, PINE)
    box(m, 0, -6, 12, 69, 55, 11, "*fd7")
    box(m, 0, -10, 24, 69, 6, 3, "#943")
    box(m, 0, -6, 24, 6, 55, 3, "#943")
    for s in PAIRS:
        roof = m.group((0, 42, 0), yaw=s*30)
        box(roof, -s*31, 0, 0, 68, 14, 27, BRASS, top="*f93")
    box(m, 0, -5, 8, 97, 83, 28, "+310")
    return m


@model
def door_mat():
    """A coir mat with woven red ends and two muddy clogs left beside it."""
    m = Model()
    box(m, 0, 0, 0, 86, 187, 5, WALNUT)
    box(m, 0, 0, 5, 73, 166, 2, "#b74")
    for s in PAIRS:
        box(m, 0, s*71, 7, 73, 13, 1, VELVET)
        box(m, 0, s*60, 7, 73, 4, 1, GOLD)
        shoe = m.group((-5+7*s, -124+s*13, 0), yaw=180+s*10)
        box(shoe, 0, 0, 0, 45, 20, 6, DARK)
        box(shoe, 0, 0, 6, 46, 21, 9, "#e83", top=GOLD)
        box(shoe, -10, 0, 15, 18, 14, 1, DARK)
        box(shoe, 10, 0, 15, 22, 21, 6, "#fb3")
        box(shoe, 4, 0, 15, 5, 23, 8, "#b32")
    return m


@model
def garden_path():
    """Three warm, uneven flags set in the turf, worn pale at the centres."""
    m = Model()
    for i, drift in enumerate((-8, 6, -2)):
        g = m.group((i*62, drift, 0), yaw=drift/2)
        box(g, 0, 0, 0, 55, 111, 4, "#865")
        box(g, 0, 0, 4, 53, 98, 1, "#ca8")
        box(g, 0, 0, 5, 42, 76, 1, "#db9")
    return m


@model
def porch_post():
    """A freestanding fingerpost at the end of the kitchen floor.
    Local +x faces the arriving traveller. The hand points to their right.
    """
    m = Model()
    box(m, 0, 0, 0, 46, 46, 12, PINE)
    box(m, 0, 0, 12, 14, 14, 179, "pale_wood")
    box(m, 0, 0, 103, 16, 16, 11, BRASS)
    box(m, 0, 0, 117, 15, 97, 47, WALNUT)
    box(m, 9, -5, 136, 5, 60, 10, "*fc6")
    for s in PAIRS:
        g = m.group((11, 33, 141), yaw=270, pitch=39*s)
        box(g, 13, 0, -5, 34, 6, 10, "*fc6")
    return m


# HERE. The little opal shades on the hall side of the door belong to the
# same set as the big one over the table.
@model
def lamp_rail():
    """The dark lintel carries its own brass lip and eight pendant sockets."""
    m = Model()
    box(m, 1, 0, 13, 18, 300, 17, WALNUT, front=DARK)
    box(m, 12, 0, 16, 38, 298, 4, BRASS, front=GOLD)
    return m


@model
def last_lamp():
    """One keepsake lights one opal. The bottom is visible from the shelf."""
    m = Model()
    box(m.group(detail="near"), 20, 0, 8, 12, 12, 8, BRASS)
    for move, glass, rim, light in (("asleep", "#667", "#887", "#887"),
                                    ("awake", "*fd8", "*f97", "*fff")):
        box(m.group(move=move), 20, 0, -8, 15, 18, 16, glass, top=rim, bottom=light)
        box(m.group(move=move, detail="near"), 20, 0, -12, 10, 12, 4, rim, bottom=light)
    return m


# Seven mismatched places. Chairs face +x, with the centre of the seat over
# the origin. Two of the legs carry on above the seat to support the crest.
def dining_chair(wood, seat, width=54, high=97):
    """Leave enough clearance under the crest to see the scarf from either side."""
    m = Model()
    for side in PAIRS:
        y = (width/2-4)*side
        box(m, 18, y, 0, 6, 6, 43, wood)
        box(m, -21, y, 0, 6, 6, high, wood)
    box(m, 0, 0, 40, 48, width, 7, wood, top=seat)
    box(m, -21, 0, high-15, 8, width+2, 15, wood, top="#c95")
    return m


def thread_chair(who):
    """Wool folds over the crest and hangs nearly to the floor on the outside."""
    wood = (PINE, WALNUT, "#c85", "#456")[who]
    dye = WOOL[who]
    m = dining_chair(wood, "wood")
    y = (who-1.5)*4
    box(m, -21, y, 97, 15, 29, 4, dye)
    box(m, -15, y, 67, 4, 29, 31, dye)
    box(m, -27, y, 29, 4, 29, 69, dye)
    box(m, -27, y, 37, 5, 30, 3, CREAM)
    g = m.group(detail="close")
    for j in (-1, 0, 1):
        box(g, -27, y+j*10, 19, 3, 5, 10, dye)
    return m


@model
def idle_chair():
    """Sea green with IDLE's end of the knitting."""
    return thread_chair(0)


@model
def yield_chair():
    """Rose and the dark polished walnut of the dining room."""
    return thread_chair(1)


@model
def spin_chair():
    """Green on the honey-coloured timber of the wheel."""
    return thread_chair(2)


@model
def halt_chair():
    """Ice blue on the iron frame of a platform seat."""
    return thread_chair(3)


@model
def last_chair():
    """The low chair left out from the table. Its check hangs by the old cord."""
    m = dining_chair("#b64", "red_cloth", 44, 78)
    box(m, -26, 1, 49, 2, 19, 19, ROSE, back="art_tag")
    for y in (-2, 4):
        box(m, -26, y, 68, 2, 2, 12, GOLD)
    box(m, -22, 1, 78, 11, 8, 2, GOLD)
    box(m, -28, 1, 65, 2, 4, 4, BRASS, back=GOLD)
    return m


@model
def maker_at_tea():
    """At last the Maker has lifted their head. One hand still steadies the cup."""
    m = dining_chair(WALNUT, "wood")
    for s in PAIRS:
        box(m, 13, 10*s, 47, 36, 14, 13, "#ccc")
        box(m, 29, 10*s, 8, 12, 12, 40, "#bbc")
        box(m, 35, 10*s, 0, 25, 13, 9, "#889")
        box(m, 5, 25*s, 72, 13, 10, 27, "#ddd")
        box(m, 24, 24*s, 80, 36, 10, 9, "#ccd", top="#ffe")
        box(m, 46, 24*s, 79, 12, 9, 10, INK)
    box(m, 1, 0, 57, 22, 29, 19, INK)
    box(m, 1, 0, 67, 25, 42, 31, "#ddd", top="#ffe")
    box(m, -12, 0, 77, 3, 21, 15, "#999", back=INK)
    box(m, 1, 0, 98, 11, 14, 12, INK)
    head = m.group((3, 0, 106), yaw=21, pitch=-2)
    workshop_head(head, awake=True)
    return m


@model
def wheel_at_tea():
    """Two feet sticking out and a hand held up in greeting, newly free of the key."""
    m = dining_chair("#b74", "patchwork")
    toy = robot_pose("stretching")
    for g in toy.groups:
        x, y, z = g.at
        g.at = (x-4, y, z+47)
        m.groups.append(g)
    box(m, 0, -22, 68, 12, 11, 23, "#599")
    box(m, 19, -22, 80, 30, 10, 10, "#edb")
    box(m, 37, -22, 79, 10, 11, 12, PINE)
    wave = m.group((0, 22, 89), yaw=90, pitch=39, move="sway 5 .24")
    box(wave, 0, 0, -5, 11, 12, 37, "#599")
    box(wave, 0, 0, 31, 14, 11, 15, "#edb")
    box(wave, -8, 1, 32, 6, 9, 7, PINE)
    return m


@model
def long_tea():
    """Four coloured saucers, two plain and one very small. Handles turned to hands."""
    m = Model()
    legs(m, 145, 73, 11, 72, WALNUT)
    box(m, 0, 0, 63, 320, 164, 9, DARK)
    box(m, 0, 0, 72, 350, 194, 7, "#b73", top="wood")
    box(m, 0, 0, 79, 352, 54, 1, CREAM, top="white_cloth")
    for s in PAIRS:
        box(m, 176*s, 0, 49, 2, 54, 31, "white_cloth")
    # Clockwise from the knitting, with the Maker at the head.
    for x, y, dye, angle, scale in ((-123, 66, WOOL[0], -92, 1), (10, 68, SUN, -88, 1),
                                     (123, 66, WOOL[2], -108, 1), (152, -11, PINE, 180, 1),
                                     (122, -68, WOOL[3], 104, 1), (0, -74, ROSE, 90, .7),
                                     (-124, -65, WOOL[1], 73, 1)):
        g = m.group((x, y, 80 if angle == 180 else 79), yaw=angle)
        box(g, 0, 0, 0, 32*scale, 30*scale, 2, dye)
        box(g, 0, 0, 2, 16*scale, 16*scale, 14*scale, CREAM, top="#632")
        box(g, 0, -10*scale, 2+3*scale, 5*scale, 7*scale, 8*scale, GOLD)
    # A round-bellied green pot, its spout turned towards the empty place.
    pot = m.group((52, 0, 80), yaw=-132)
    box(pot, 0, 0, 0, 29, 29, 26, PINE)
    box(pot, 0, 0, 5, 35, 35, 14, "#487")
    box(pot, 0, 0, 26, 25, 25, 3, GOLD)
    box(pot, 0, 0, 29, 7, 7, 6, PINE)
    box(m.group((42, -11, 90), yaw=-132, pitch=44), 0, 0, 0, 9, 9, 25, "#487", top=DARK)
    box(pot, -28, 0, 5, 5, 5, 17, BRASS)
    for z in (4, 19):
        box(pot, -21, 0, z, 17, 5, 4, GOLD)
    # The first, uneven slice has been cut from the loaf nearest the door.
    box(m, -73, 0, 80, 64, 37, 2, "#eaa", top="pale_wood")
    box(m, -65, 0, 82, 36, 25, 17, "#c63", front="#fd9", back="#fc8")
    box(m, -65, 0, 98, 35, 19, 4, "#e94")
    box(m.group((-93, 0, 82), yaw=8), 0, 0, 0, 16, 24, 4, "#d83", top="#fec")
    return m


@model
def breakfast_light():
    """A repaired bulb below a wide green shade. Hang it from the ceiling."""
    m = Model()
    box(m, 0, 0, -132, 3, 3, 132, DARK)
    box(m, 0, 0, -136, 14, 14, 14, BRASS)
    box(m, 0, 0, -145, 42, 42, 9, PINE)
    box(m, 0, 0, -153, 73, 73, 9, "#486", bottom="*fe9")
    box(m, 0, 0, -156, 80, 80, 3, GOLD, bottom="*fd8")
    box(m, 0, 0, -162, 11, 11, 6, BRASS)
    box(m, 0, 0, -177, 17, 17, 15, "*fff")
    box(m, 0, 0, -181, 11, 11, 4, "*fec")
    box(m, 0, 0, -181, 26, 26, 26, "+321")
    return m


@model
def paper_flight():
    """The crane off its velvet pad, held up by a thread just behind the wings."""
    m = Model()
    folded_bird(m)
    box(m, 0, 0, 6, .8, .8, 92, "#887")
    return m


@model
def cutting_17():
    """Tomatoes at last. The pot carries the next nursery label in dark ink."""
    m = Model()
    box(m, 0, 0, 0, 36, 36, 28, "#a43")
    box(m, 0, 0, 27, 41, 41, 6, "#d74", top=DARK)
    box(m, 18.5, 0, 6, 2, 22, 17, GOLD, front=CREAM)
    label = m.group(detail="close")
    for y, z, w, h in ((-5, 9, 2, 11), (-7, 16, 3, 2), (4, 18, 8, 2), (7, 9, 2, 9)):
        box(label, 20, y, z, 1, w, h, None, front=INK)
    box(m, 0, 0, 32, 4, 4, 90, "#592")
    for i, angle in enumerate((35, -71, 173, 62, -36)):
        vine = m.group((0, 0, 53+16*i), yaw=angle, pitch=-17)
        box(vine, 13, 0, 0, 34, 15, 5, "leaves", top=LIME)
        if i in (0, 1, 3):
            box(vine, 20, 0, -14, 14, 14, 15, TOMATO if i != 3 else SUN)
    return m


@model
def spare_key():
    """The red hotel fob and brass key hang from a peg, just inside the door."""
    m = Model()
    box(m, 4, 0, 23, 13, 4, 4, WALNUT, front=GOLD)
    for y in PAIRS:
        box(m, 7, y*6, 16, 2, 2, 11, GOLD)
    for z in (15, 27):
        box(m, 7, 0, z, 2, 14, 2, GOLD)
    box(m, 7, 0, -6, 3, 3, 22, GOLD)
    for z, w in ((-5, 8), (0, 5)):
        box(m, 7, -w/2, z, 2, w, 3, BRASS)
    box(m, 7, 9, 7, 2, 9, 16, GOLD, front=ROSE)
    return m


@model
def home_post():
    """A punched ticket in a deep frame and an envelope pinned by its open flap."""
    m = Model()
    box(m, 2, 0, 0, 6, 72, 57, WALNUT, front=GOLD)
    box(m, 5, 0, 3, 2, 66, 51, PINE)
    box(m, 6, 0, 12, 2, 48, 33, CREAM, front="art_ticket")
    box(m, 1, 0, -53, 3, 55, 32, PAPER, top="#b86")
    for side in PAIRS:
        fold = m.group((2.9, 0, -39), yaw=90*side, pitch=26, detail="close")
        box(fold, 14, 0, -1, 29, 1, 2, "#b86")
    box(m, 3, 18, -37, 1.5, 13, 13, CREAM, front="art_stamp")
    box(m, 2, 0, -22, 2, 43, 9, "#eb9", front=CREAM)
    box(m, 4, 0, -18, 3, 4, 4, BRASS, front=ROSE)
    return m


@model
def breakfast_rug():
    """IDLE's three medallions woven large under the feet of the company."""
    m = Model()
    for x in (-176, 0, 176):
        box(m, x, 0, 0, 176, 408, 1.2, "#785", top="idle_rug")
    return m


@model
def morning_sash():
    """A five metre station window. Leave the sun a clear pane above the table."""
    m = Model()
    for y in (-150, -50, 50, 150):
        box(m, 0, y, 0, 8, 5, 200, "#345")
    box(m, 0, 0, 133, 9, 500, 6, PINE)
    box(m, 8, 0, -6, 29, 512, 8, WALNUT, top="pale_wood")
    return m


# COMMON GROUND. A long span of paper lanterns hangs above the scarf.
def festoon(colours):
    """Half of the span, from the middle up to a pier. Stand it at cord height."""
    m = Model()
    # Put pivots in the middle of the chords so their swept bounds stay
    # inside the region. The low point and the pier are 17 m apart.
    for (x, z), (u, v) in (((-850, 0), (0, 256)), ((0, 256), (850, 1240))):
        pitch = math.degrees(math.atan2(z-v, u-x))
        wire = m.group(((x+u)/2, 0, (z+v)/2), pitch=pitch)
        length = math.hypot(u-x, v-z)
        box(wire, 0, 0, -4, length+7, 8, 8, None, left="*fa5", right="*fa5")
    # The paper is open at the ends. Up close add the cap and the light
    # below it. Beyond ten metres save those faces in the glass as well.
    for detail in ("near", "far", "tiny"):
        g = m.group(detail=detail)
        lid, light = ("*fc8", "*ffe") if detail == "near" else (None, None)
        for (x, z, w), dye in zip(((-479, 112, 118), (10, 268, 123), (619, 973, 135)), colours):
            box(g, x, 0, z-160, w, w, 160, "paper_"+dye, top=lid, bottom=light)
    return m


@model
def west_lamps():
    """The blue-green end of the string, over IDLE and YIELD."""
    return festoon(("rose", "teal", "ice"))


@model
def east_lamps():
    """The other half, rising past the balcony."""
    return festoon(("green", "ice", "rose"))


@model
def balcony_lights():
    """Small lanterns on individual silk threads. Four notes nearest the singers."""
    m = Model()
    g = m.group(detail="near")
    for x, h, dye in ((-209, 216, "teal"), (-105, 266, "rose"), (51, 190, "green"), (196, 164, "ice")):
        box(g, x, 0, -h, 2, 2, h, "*fb5")
        box(g, x, 0, -h-43, 34, 34, 43, "paper_"+dye, bottom="*ffc")
    return m


# AGAIN. The studs go all the way to the glass. Leave the centre of the
# conduit bare so the dotted signal remains visible from the other room.
@model
def switch_run():
    """Brass edges of the L-shaped circuit from the cell to the door."""
    m = Model()
    for side in PAIRS:
        bend = side*16
        box(m, bend, (200+bend)/2, 0, 4, 200-bend, 1.5, "#754", top="#eb8")
        box(m, (250+bend)/2, bend, 0, 250-bend, 4, 1.5, "#754", top="#eb8")
        box(m, bend, 323, 0, 4, 46, 1.5, "#754", top="#eb8")
        for y in (194, 305):
            box(m, bend, y, 0, 8, 12, 4, INK, top=GOLD)
    return m


def tell_lamps(m, x, y, z, depth, width, height):
    """Match the amber and teal of the engine's own door lamp."""
    for motion, ink in (("asleep", "*fa3"), ("awake", "*2fd")):
        box(m.group(move=motion), x, y, z, depth, width, height, ink)


@model
def relay_frame():
    """The two bright jambs of the lane run to the floor on opposite sides."""
    m = Model()
    for side in PAIRS:
        y = side*143
        box(m, 0, y, 0, 16, 14, 300, DARK, back="#754")
        box(m, -6, y, 0, 9, 15, 37, INK, top=GOLD)
        tell_lamps(m, -9, y, 38, 3, 5, 201)
        box(m, 0, y, 242, 22, 15, 58, INK)
        for h in (250, 269):
            box(m, -11, y, h, 3, 15, 7, BRASS, back=GOLD)
    box(m, 0, 0, 289, 15, 300, 11, IRON)
    return m


@model
def switch_hood():
    """The matching guard round the return key. Its light catches the ivory cap."""
    m = Model()
    box(m, 0, 0, 0, 65, 55, 3, INK, top="#763")
    for side in PAIRS:
        y = side*24
        box(m, -25, y, 0, 8, 8, 158, IRON)
        tell_lamps(m, -20, y, 26, 3, 4, 110)
    box(m, -18, 0, 150, 32, 59, 8, INK, bottom="*fec", top=BRASS)
    box(m, -1, 0, 149, 5, 59, 5, GOLD)
    return m


@model
def switch_diagram():
    """A chalkboard clamped to the top of the waiting glass, facing the visitor."""
    m = Model()
    box(m, 0, 0, 0, 6, 210, 68, INK, front=WALNUT)
    for i, tile in enumerate(("drop", "key", "door")):
        box(m, 4, (i-1)*66, 4, 3, 66, 60, None, front="again_"+tile)
    for y in PAIRS:
        box(m, 0, 79*y, 64, 9, 8, 11, BRASS, front=GOLD)
    return m


# BETWEEN TICKS and THE WAITING ROOM. Both exits have the same two-metre span.
@model
def station_leaves():
    """Stand on the sill, facing into the room. The left leaf swings less
    far back against the wall so it clears the stove at the terminus."""
    m = Model()
    # A boot-polished sill, a shallow lamp and a hood over its glass.
    box(m, 2, 0, 0, 38, 200, 2, DARK, top="#964")
    box(m, 2, 0, 2, 23, 161, 1, BRASS)
    box(m, 2, 5, 3, 14, 112, .5, GOLD)
    box(m, 6, 0, 287, 12, 228, 13, PINE, bottom=BRASS)
    box(m, 10, 0, 274, 18, 83, 19, GLASS, bottom="*fea")
    box(m, 10, 0, 293, 23, 97, 5, IRON, front=BRASS)
    for s, swing in ((-1, 64), (1, 34)):
        box(m, 6, s*107, 0, 12, 14, 297, DARK)
        box(m, 10, s*42, 273, 20, 5, 20, BRASS)
        hinge = (11, s*104, 0)
        leaf = m.group(hinge, yaw=-s*swing)
        box(leaf, 0, s*49, 4, 10, 98, 281, WALNUT, front="#a53")
        box(leaf, 6, s*49, 4, 3, 98, 24, BRASS)
        box(leaf, 6, s*49, 142, 3, 74, 130, DARK)
        box(leaf, 8, s*49, 148, 2, 64, 118, WINTER, front="#7ab")
        # The big vertical pull must still read from the other end of the room.
        box(leaf, 6, s*82, 78, 4, 20, 66, DARK)
        box(leaf, 21, s*82, 85, 8, 8, 52, BRASS, front=GOLD)
        for z in (85, 129):
            box(leaf, 13, s*82, z, 17, 8, 8, BRASS, top=GOLD)
        near = m.group(hinge, yaw=-s*swing, detail="near")
        box(near, 9, s*63, 152, 2, 6, 114, "#9bd")
        box(near, 10, s*49, 148, 2, 64, 7, "#acf")
        box(near, 10, s*49, 230, 3, 65, 6, WALNUT)
        box(near, 6, s*39, 42, 3, 55, 80, WALNUT)
        box(near, 8, s*39, 49, 2, 43, 66, "wood")
        # From the stove or the last bench the near leaf is seen from
        # behind. The same pane has a push rail on this side.
        box(near, -6, s*49, 4, 3, 98, 24, None, back=BRASS)
        box(near, -6, s*49, 142, 3, 74, 130, None, back=DARK)
        box(near, -8, s*49, 148, 2, 64, 118, None, back="#7ab")
        box(near, -10, s*49, 230, 3, 65, 6, None, back=WALNUT)
        box(near, -7, s*82, 78, 4, 20, 66, None, back=BRASS)
        box(near, -12, s*57, 108, 9, 73, 12, BRASS, back=GOLD, front=None)
    return m


# COMMON GROUND. All four lights stand at the gallery edge and face east.
# A person on the floor sees the apron even when the sill is out of sight.
def gallery_lights(first, second):
    """Carry the two colours from the door head to a pair of lamps under the lip."""
    m = Model()
    for s, hue in ((-1, first), (1, second)):
        # A pair at the head and another at the edge of the landing. Keep the
        # lit paper on the two visible faces to save work in the mirror.
        box(m, -296, s*85, 302, 6, 164, 62, None, front="paper_"+hue)
        box(m, 11, s*62.5, -112, 24, 117, 112, None, front="paper_"+hue)
    return m


@model
def gallery_rose_green():
    """The light over the bridge between the hotel and the wheel."""
    return gallery_lights("rose", "green")


@model
def gallery_green_ice():
    """The light over the bridge between the wheel and the station."""
    return gallery_lights("green", "ice")


@model
def gallery_ice_rose():
    """The light over the bridge between the station and the hotel."""
    return gallery_lights("ice", "rose")


@model
def gallery_workshop():
    """An incandescent frame, a pool on the landing and a bright core to the cable."""
    m = Model()
    near = m.group(detail="near")
    for s in PAIRS:
        box(m, -295, s*164, 0, 8, 28, 395, None, front="*f96")
        box(near, -295, s*149, 0, 11, 8, 311, None, front="*ffc")
    box(m, -295, 0, 299, 9, 356, 12, None, front="*fc6")
    box(near, -295, 0, 296, 11, 306, 15, None, front="*ffe", bottom="*fd8")
    box(m, -295, 0, 390, 9, 356, 9, None, front="*fc7")
    box(near, -134, 0, 0, 336, 284, 2, None, top="+742")
    box(m, 17, 0, -93, 34, 284, 95, None, front="*f92", bottom="*fa3")
    box(m, 35, 0, -68, 4, 263, 49, None, front="*ffe")
    box(m, 16, 191, -797, 6, 11, 839, None, front="*fa4")
    box(near, -142, 191, 43, 311, 10, 3, None, top="*fc6", right="*fb6")
    return m


@model
def still_fan():
    """The same extractor while there is no air to move."""
    return extractor(0)


def main():
    """Pack the models in registration order and index them for carve.py."""
    import gen_things
    pictures, _, _ = gen_things.numbers()
    head, body, notes = [], [], {}
    first = 8 + 20 * len(MODELS)
    for i, (name, make) in enumerate(MODELS.items()):
        m = make()
        nparts = sum(len(g.parts) for g in m.groups)
        if nparts > 120 or len(m.groups) > 40:
            raise SystemExit("props: %s has %d blocks in %d groups, more than 120 in 40" % (name, nparts, len(m.groups)))
        side, low, high = (max(v) for v in zip(*(g.reach() for g in m.groups)))
        head += [first + 4 * len(body), len(m.groups), cm(side), cm(low), cm(high)]
        for g in m.groups:
            kind, amount, speed = g.move[0], float(g.move[1]) if len(g.move) > 1 else 0.0, float(g.move[2]) if len(g.move) > 2 else 0.0
            if kind in ("spin", "roll"):
                a, s = angle(amount) / TICKS, 0
            elif kind in ("tick", "step"):
                a, s = angle(amount), max(1, round(speed * TICKS))
            else:
                a, s = (cm if kind in ("bob", "rise") else angle)(amount), speed * 65536 / TICKS
            body += [cm(v) for v in g.at] + [angle(g.yaw), angle(g.pitch), g.detail, MOVES[kind], int(round(a)), int(round(s)), len(g.parts)]
            for lo, hi, looks in g.parts:
                body += [cm(v) for v in lo] + [cm(v) for v in hi] + [skin(s, pictures) for s in looks]
        notes[name] = {"number": i, "side": round(side), "low": round(low), "high": round(high), "blocks": nparts}
    with open(os.path.join(HERE, "../data/props.dat"), "wb") as f:
        np.array([0x32525043, len(MODELS)] + head + body, "<i4").tofile(f)
    with open(os.path.join(HERE, "props.json"), "w") as f:
        json.dump(notes, f, indent=1)
        f.write("\n")
    with open(os.path.join(HERE, "../props.h"), "w") as f:
        f.write("#ifndef CLEAVE_PROPS_H\n#define CLEAVE_PROPS_H\n\n/* Written by tools/props.py: the numbers of the models that the game itself\n"
                " * uses. */\n")
        for name, n in notes.items():
            if name.startswith(("pedestal_", "sitter")):
                f.write("#define PROP_%s %d\n" % (name.upper(), n["number"]))
        f.write("\n#endif\n")
    if sys.argv[1:] == ["list"]:
        for name, n in notes.items():
            print("%3d %-20s %3d blocks, %3d cm to the sides, %3d high" % (n["number"], name, n["blocks"], n["side"], n["high"]))
    print("props: %d models, %d bytes" % (len(MODELS), 4 * (2 + len(head) + len(body))))


if __name__ == "__main__":
    main()
