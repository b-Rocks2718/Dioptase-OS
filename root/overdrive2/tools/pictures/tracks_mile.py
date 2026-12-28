"""The mile of neon at the blue hour: towers of glass with offices still lit, and screens as high as houses. What they
advertise belongs to our own world: a cassette, a fish on a plate, a moon with a straw in it, a comb, the mile itself."""
import numpy as np
from .paint import Brush, X, Y, mix, tile, tone
from .tracks_neon import (AMBER, BLACK, BLUE, CYAN, DIM, GOLD, GREEN, HOLE, MILK, NAVY, ORANGE, PINK, PLUM, RED, SKIN, STEEL, VIOLET, WHITE, Sheet)

LIT = {NAVY: 12, PLUM: 12, BLUE: 16, SKIN: 16, STEEL: 12, DIM: 12}


def glass(name, dark, pale, lamp, seed):
    """Sixteen by twelve metres of a glass front: panes that mirror the evening, floors, some offices with their light on."""
    b = Brush(seed)
    rng = np.random.default_rng(seed)
    col = mix(np.array(dark, float) + np.zeros((128, 128, 3)), pale, .28 + b.n(3, 5) * .2 + (X - Y) % 128 / 420)
    office = rng.random((8, 8)) < .4
    lit = office[Y // 16 % 8, X // 16 % 8] & (Y % 16 > 3) & (Y % 16 < 13) & (X % 16 > 1)
    shade = rng.uniform(.7, 1, (8, 8))[Y // 16 % 8, X // 16 % 8]
    col[lit] = (np.array(lamp, float) * shade[..., None])[lit]
    col[(X % 16 < 1) | (Y % 16 < 2)] = np.array(dark) * .55
    return tile(name, tone(col, b.n() * 2), np.where(lit, 20, 8))


def tape():
    """A cassette that smiles."""
    s = Sheet(PINK)
    d = s.pen
    for y in range(0, 128, 16):
        d.line((0, y + 8, 127, y + 8), VIOLET, 5)
    d.rounded_rectangle((14, 30, 113, 98), 9, MILK, BLACK, 4)
    d.rectangle((24, 38, 103, 52), ORANGE)
    d.rounded_rectangle((32, 58, 95, 86), 8, BLACK)
    for x in (45, 82):
        d.ellipse((x - 9, 62, x + 9, 80), WHITE)
        d.ellipse((x - 3, 67, x + 5, 75), BLACK)
    d.arc((44, 64, 84, 94), 25, 155, PINK, 5)
    s.words('RATTLE', (12, 104, 116, 124), WHITE, 5)
    return s.done('screen_tape', LIT)


def koi():
    """A fish over a bowl."""
    s = Sheet(BLUE)
    d = s.pen
    for r, ink in ((60, NAVY), (48, CYAN), (40, BLUE)):
        d.ellipse((64 - r, 66 - r, 64 + r, 66 + r), ink)
    d.polygon([(18, 58), (44, 30), (84, 34), (104, 58), (122, 40), (116, 80), (100, 66), (76, 82), (40, 80)], RED)
    d.polygon([(54, 34), (70, 16), (78, 36)], ORANGE)
    d.ellipse((34, 44, 46, 56), WHITE)
    d.ellipse((37, 47, 43, 53), BLACK)
    for x in (62, 76, 90):
        d.arc((x - 10, 44, x + 6, 72), 270, 90, GOLD, 4)
    s.words('KOI BAR', (10, 100, 118, 122), WHITE, 5)
    return s.done('screen_koi', LIT)


def moon():
    """A moon that somebody drinks with a straw."""
    s = Sheet(NAVY)
    d = s.pen
    rng = np.random.default_rng(4)
    for _ in range(26):
        x, y = rng.integers(2, 126, 2)
        d.rectangle((x, y, x + 1, y + 1), WHITE)
    d.ellipse((22, 14, 96, 88), GOLD)
    for x, y, r in ((48, 34, 8), (72, 56, 11), (44, 64, 6)):
        d.ellipse((x - r, y - r, x + r, y + r), AMBER)
    d.line([(118, 4), (100, 16), (68, 50)], PINK, 8)
    d.line([(118, 4), (100, 16), (68, 50)], WHITE, 2)
    s.words('LUNA', (16, 96, 112, 123), CYAN, 7, 6)
    return s.done('screen_moon', LIT)


def rays():
    """The mile itself: a road that runs into a sun of bars."""
    s = Sheet(VIOLET)
    d = s.pen
    d.rectangle((0, 0, 127, 60), PLUM)
    d.pieslice((24, 10, 104, 90), 180, 360, ORANGE)
    for y in (30, 38, 46):
        d.rectangle((24, y, 104, y + 2), PLUM)
    d.polygon([(58, 50), (70, 50), (122, 127), (6, 127)], BLACK)
    for y0, y1, w in ((56, 64, 1), (72, 86, 3), (96, 120, 5)):
        d.rectangle((64 - w, y0, 64 + w, y1), WHITE)
    d.line([(58, 50), (6, 127)], CYAN, 4)
    d.line([(70, 50), (122, 127)], PINK, 4)
    s.words('MILE', (30, 2, 98, 24), WHITE, 5)
    return s.done('screen_mile', LIT)


def wall():
    """Four metres of a low wall: gold tube, magenta arrows on plum."""
    s = Sheet(PLUM)
    d = s.pen
    d.rectangle((0, 112, 127, 127), BLACK)
    d.rectangle((0, 0, 127, 22), VIOLET)
    d.rectangle((0, 7, 127, 14), WHITE)
    for x in (12, 76):
        d.line([(x, 40), (x + 30, 70), (x, 100)], GOLD, 13, joint='curve')
    return s.done('wall_mile', {PLUM: 8})


def paintings():
    """In this order for good."""
    yield glass('glass_teal', (22, 44, 74), (92, 150, 190), (255, 222, 150), 91)
    yield glass('glass_violet', (46, 30, 84), (186, 110, 176), (190, 236, 255), 92)
    yield tape()
    yield koi()
    yield moon()
    yield rays()
    yield wall()
