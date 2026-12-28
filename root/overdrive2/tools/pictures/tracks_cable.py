"""Above the clouds, for the Grand Prix: the sea of clouds in the sun, cabins of a cable railway as large as houses, the
timber of a trestle, a hollow tree from inside, glass that has the sky in it."""
import numpy as np
from .paint import Brush, X, Y, TAU, mix, ramp, tile, tone
from .tracks_noon import drawn, scaled


# Fifty metres by fifty of cloud from above: rounded heads in the sun, blue in the hollows.
def clouds():
    b = Brush(901)
    lump, gap, dx, dy = b.stone(5, 5, X + b.n(6) * 6, Y + b.n(6) * 6)
    small, g2, _, d2 = b.stone(11, 11, X + b.n(9) * 4, Y + b.n(9) * 4)
    lit = .62 + lump * .22 - dy * .45 - d2 * .16 + b.n(9) * .06 - np.clip(.22 - gap, 0, 1) * 1.2
    return tile('cloud_sea', tone(ramp('8fb0dc c2d6f0 f0f5fc ffffff', lit), b.n() * 2))


def cabin(name, paint, stripe, seed):
    """Twelve metres by nine of a great cabin's side: painted steel, a band of windows with people behind it, a stripe."""
    b = Brush(seed)
    col = tone(np.array(paint, float), b.n(30, 4) * 4 + b.n() * 3)
    col[(X % 43 < 1.5)] *= .74
    glass = (Y > 26) & (Y < 78) & (X % 43 > 4) & (X % 43 < 40)
    col[glass] = ramp('4c7eb4 86b8de d4ecfa', 1.05 - (Y - 26) / 56 + b.n(7) * .1)[glass]
    rng = np.random.default_rng(seed)
    for x in range(8, 128, 13):
        x = x + rng.integers(-3, 4)
        c = [(230, 70, 60), (250, 200, 70), (60, 130, 200), (70, 170, 110), (240, 130, 170)][rng.integers(5)]
        body = glass & (abs(X - x) < 5) & (Y > 56)
        head = glass & ((X - x) ** 2 + (Y - 50) ** 2 < 14)
        col[body] = c
        col[head] = (222, 170, 130)
    col[(Y >= 88) & (Y < 101)] = stripe
    col[Y < 7] = [250, 250, 246]
    col[Y > 119] = [66, 70, 86]
    rivets = (X % 8 - 4) ** 2 + (Y % 128 - 111) ** 2 < 3
    col[rivets] = [250, 250, 246]
    return tile(name, col, 0)


def trestle(d, rng):
    """Sixteen metres square of a timber trestle: four legs that lean, two levels, crosses between them."""
    wood, dark = (150, 104, 70), (112, 76, 54)
    for y in (4, 62, 122):
        d.line(scaled([(0, y), (128, y)]), fill=wood, width=26)
    for x in (4, 44, 84, 124):
        d.line(scaled([(x, 0), (x, 128)]), fill=wood, width=30)
    for x in (4, 44, 84):
        for y in (4, 62):
            d.line(scaled([(x, y), (x + 40, y + 58)]), fill=dark, width=15)
            d.line(scaled([(x + 40, y), (x, y + 58)]), fill=dark, width=15)


# Inside a tree: rings and long fibres, honey where light falls in, eight metres.
def hollow():
    b = Brush(906)
    v = Y + b.n(5, 3) * 3
    fibre = b.n(6, 90) * .5 + b.n(14, 128) * .35
    col = ramp('5a3420 8e5a30 c48a4c e8b872', .48 + fibre * .3 + .16 * np.sin(v * TAU / 32))
    knot = ((X - 40) / 1.6) ** 2 + (Y - 70) ** 2
    col[knot < 90] = ramp('3a2018 7a4a2a', (np.sin(np.sqrt(knot) * 1.6) + 1) / 2)[knot < 90]
    return tile('hollow_tree', tone(col, b.n() * 4))


# Bark, six metres: deep upright furrows with moss and snow in them.
def bark():
    b = Brush(907)
    u = X + b.n(5, 9) * 4
    ridge = abs((u % 16) - 8) / 8
    col = ramp('2e2020 5c4030 86644a', ridge + b.n(20, 40) * .16)
    moss = (b.n(9) > .9) & (ridge > .4)
    col[moss] = [96, 128, 62]
    snow = (b.n(12, 20) > 1.35)
    col[snow] = [236, 244, 255]
    return tile('bark', tone(col, b.n() * 4))


# Eight metres of glass and steel: the summit station, with sky, clouds and a peak in its panes.
def glass():
    b = Brush(908)
    col = ramp('eef6ff a8d0f0 5c98d4 2f66ac', np.clip((100 - Y) / 100 + b.n(4) * .1, 0, 1))
    peak = Y > 74 + 26 * abs(((X + 20) % 80) / 40 - 1) - 8
    col[peak] = [214, 226, 244]
    col[peak & (((X + 20) % 80) > 40)] = [130, 154, 196]
    frame = (X % 32 < 2.5) | (Y % 42 < 2.5)
    col[frame] = [240, 240, 244]
    return tile('summit_glass', col, 0)


def paintings():
    yield clouds()
    yield cabin('cabin_red', (214, 48, 42), (252, 236, 196), 902)
    yield cabin('cabin_yellow', (250, 190, 44), (40, 70, 130), 903)
    yield cabin('cabin_blue', (38, 100, 190), (250, 240, 220), 904)
    yield drawn('trestle', trestle, 905, 4)
    yield hollow()
    yield bark()
    yield glass()
