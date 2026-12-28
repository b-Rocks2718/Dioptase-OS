"""Islands in a northern summer: wooden houses in ox-blood and ochre with white corners, bare granite polished by ice, a sea
of deep blue, birches, the inside of a boathouse, a white fence, buoys on a rope."""
import numpy as np
from .paint import Brush, X, Y, TAU, mix, ramp, tile, tone, wrap
from .tracks_noon import K, drawn, scaled


def boarded(name, wall, seed, door=None):
    """Four by three metres of upright boards: two white-framed windows of six panes, a white corner board."""
    b = Brush(seed)
    board = X // 8
    shade = np.random.default_rng(seed).uniform(-9, 9, 16)
    col = tone(np.array(wall, float), shade[board] + b.n(46, 6) * 5 + b.n() * 3)
    col[X % 8 < 1] *= .72
    x = abs(X % 64 - 31.5)
    frame = (x < 15) & (Y >= 26) & (Y < 88)
    col[frame] = [250, 248, 240]
    pane = (x < 12) & (Y >= 30) & (Y < 84)
    col[pane] = [66, 104, 146]
    col[pane & (Y < 48)] = [150, 196, 226]
    col[pane & ((x < 1) | (Y % 18 < 2))] = [250, 248, 240]
    box = (x < 17) & (Y >= 88) & (Y < 96)
    col[box] = [236, 230, 214]
    col[box & (b.n(40) > .4) & (Y < 93)] = [240, 84, 110]
    col[Y < 5] = [250, 248, 240]
    return tile(name, col, 0)


def granite():
    """Twelve metres of rock without an edge: grey and rose, long scratches, lichen in rings, a little pool."""
    b = Brush(71)
    col = ramp('7d7a80 9a928f b59f95 c9b8ab', .5 + b.n(5) * .2 + b.n(17, 9) * .1)
    col = tone(col, b.n() * 5 + b.n(60) * 4)
    col[b.n(5, 64) > 1.75] *= .84
    lichen = b.n(11) > 1.25
    col[lichen] = mix(col, [206, 190, 96], .55)[lichen]
    col[(b.n(6) > 1.85)] = [92, 128, 160]
    return tile('granite', col, 0)


def deep():
    """Sixteen metres of a cold, deep sea under a fresh wind: navy, short waves, white crests here and there."""
    b = Brush(72)
    y = Y + b.n(6) * 2.2 + b.n(14, 22) * .9
    wave = np.sin(y * TAU / 16) + .8 * b.n(8, 32)
    col = ramp('0b3566 12508a 1d6aa6 3d8fc4', np.floor((wave + 2) * 1.5) / 6 + b.n(3, 9) * .12)
    crest = (wave > 1.3) & (b.n(17, 64) > .8)
    col[crest] = [238, 248, 252]
    return tile('sea_north', col, crest * 8)


def birch(d, rng):
    """White stems with black marks, a light crown that trembles."""
    for x, lean in ((52, -5), (70, 6)):
        d.line(scaled([(x, 128), (x + lean, 40)]), (240, 240, 232, 255), 5 * K)
        for y in range(48, 126, 9):
            q = x + lean * (128 - y) / 88
            d.line(scaled([(q - 2, y), (q + 2, y + 1)]), (52, 48, 52, 255), 2 * K)
    greens = [(118, 178, 66), (88, 150, 58), (156, 206, 86), (70, 128, 56)]
    for _ in range(150):
        a, r = rng.uniform(0, TAU), rng.uniform(0, 1) ** .6
        x, y = 62 + 40 * r * np.cos(a), 40 + 38 * r * np.sin(a)
        s = rng.uniform(4, 8)
        d.ellipse(scaled([(x - s, y - s * .7), (x + s, y + s * .7)]), (*greens[rng.integers(4)], 255))


def boathouse():
    """Eight by four metres inside a boathouse: beams, light through the gaps of the boards, two boats hung on the wall."""
    b = Brush(73)
    col = tone([104, 66, 44], np.repeat(np.random.default_rng(5).uniform(-12, 12, 22), 6)[:128][None, :] + b.n(50, 5) * 6)
    gap = (X % 12 < 1) & (b.n(9, 4) > -.3)
    col[gap] = [255, 232, 170]
    for y0, hull in ((30, [226, 74, 58]), (78, [250, 246, 232])):
        x = (X - 64) / 54
        boat = (abs(x) < 1) & (Y > y0) & (Y < y0 + 22 * np.sqrt(np.clip(1 - x ** 2, 0, 1)) + 1)
        col[boat] = np.array(hull, float) * .92
        col[boat & (Y < y0 + 4)] = [52, 70, 110]
        col[boat & ((Y - y0) % 7 == 6)] *= .82
    beam = (Y < 9) | (X % 128 < 6)
    col[beam] = [74, 46, 34]
    return tile('boathouse', col, np.where(gap, 16, 0))


def fence(d, rng):
    """Four metres of white pickets."""
    for x in range(2, 128, 12):
        d.polygon(scaled([(x, 128), (x, 34), (x + 4, 26), (x + 8, 34), (x + 8, 128)]), (250, 248, 240, 255))
    for y in (54, 96):
        d.rectangle(scaled([(0, y), (128, y + 8)]), (236, 234, 226, 255))


def buoys(d, rng):
    """Eight metres of a rope with red and white floats on it."""
    d.line(scaled([(0, 70), (32, 78), (64, 70), (96, 78), (128, 70)]), (240, 236, 220, 255), 3 * K)
    for k, x in enumerate((0, 32, 64, 96, 128)):
        c = (236, 60, 44, 255) if k % 2 == 0 else (252, 250, 244, 255)
        d.ellipse(scaled([(x - 13, 58), (x + 13, 92)]), c)
        d.rectangle(scaled([(x - 13, 72), (x + 13, 78)]), (252, 250, 244, 255) if k % 2 == 0 else (236, 60, 44, 255))


def shingle():
    """Four metres of a roof of black tiles with moss on it."""
    b = Brush(74)
    col = tone([66, 64, 76], b.n(12) * 5 + b.n() * 3)
    col[Y % 16 < 2] = [40, 38, 50]
    col[(X + (Y // 16 % 2) * 8) % 16 < 1] = [46, 44, 56]
    col[b.n(9) > 1.7] = [104, 124, 62]
    return tile('roof_black', col, 0)


def paintings():
    """In this order for good."""
    yield boarded('house_red', (170, 44, 34), 61)
    yield boarded('house_ochre', (226, 166, 60), 62)
    yield boarded('house_white', (238, 232, 216), 63)
    yield granite()
    yield deep()
    yield drawn('birch', birch, 64)
    yield boathouse()
    yield drawn('fence_white', fence, 65, 2)
    yield drawn('buoys', buoys, 66, 2)
    yield shingle()
