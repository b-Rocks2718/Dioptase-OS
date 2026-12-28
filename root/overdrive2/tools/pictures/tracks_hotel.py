"""Inside a grand hotel, for the Grand Prix: guests in evening dress, a chandelier, carpet, a kitchen, steps of marble."""
import numpy as np
from .paint import Brush, X, Y, TAU, mix, ramp, tile, tone
from .tracks_noon import drawn, scaled


# Eight metres by three and a half: people in evening dress who have come down from dinner, glasses raised.
def guests(d, rng):
    skins = [(240, 190, 150), (206, 146, 104), (142, 92, 66), (250, 208, 170)]
    gowns = [(196, 34, 60), (32, 122, 110), (236, 190, 70), (96, 60, 170), (240, 236, 226), (226, 96, 150)]
    for row in range(2):
        for j in range(10):
            x, y = 6 + j * 13 + rng.uniform(-2, 2) + row * 5, 30 + row * 34 + rng.uniform(-4, 4)
            skin = skins[rng.integers(4)]
            if (j + row) % 2:                                    # a dinner jacket
                d.polygon(scaled([(x - 6, y + 9), (x + 6, y + 9), (x + 6, y + 66), (x - 6, y + 66)]), fill=(28, 26, 38))
                d.polygon(scaled([(x - 2.4, y + 9), (x + 2.4, y + 9), (x, y + 28)]), fill=(250, 248, 240))
                d.rectangle(scaled([(x - 2, y + 10), (x + 2, y + 12)]), fill=(200, 40, 50))
            else:
                g = gowns[rng.integers(6)]
                d.polygon(scaled([(x - 4, y + 11), (x + 4, y + 11), (x + 3.4, y + 26), (x + 9, y + 66), (x - 9, y + 66), (x - 3.4, y + 26)]), fill=g)
                d.line(scaled([(x - 3, y + 12), (x + 3, y + 12)]), fill=skin, width=18)
            d.ellipse(scaled([(x - 4, y - 3), (x + 4, y + 7)]), fill=skin)
            d.pieslice(scaled([(x - 4.6, y - 4.6), (x + 4.6, y + 6)]), 180, 360, fill=[(40, 28, 30), (200, 160, 80), (120, 60, 40), (190, 190, 196)][rng.integers(4)])
            if rng.random() < .55:
                s = rng.choice((-1, 1))
                d.line(scaled([(x + s * 5, y + 13), (x + s * 10, y + 5), (x + s * 9, y - 6)]), fill=skin if (j + row) % 2 == 0 else (28, 26, 38), width=9)
                d.polygon(scaled([(x + s * 9 - 2, y - 13), (x + s * 9 + 2, y - 13), (x + s * 9, y - 7)]), fill=(255, 226, 130))


# Six metres by five: three rings of crystal, candles of light.
def chandelier(d, rng):
    d.line(scaled([(64, 0), (64, 60)]), fill=(200, 150, 70), width=8)
    for y, r, n in ((44, 26, 6), (72, 46, 10), (98, 60, 13)):
        d.arc(scaled([(64 - r, y - 9), (64 + r, y + 9)]), 0, 360, fill=(236, 186, 90), width=9)
        for t in np.linspace(0, 1, n):
            x = 64 + r * np.cos(np.pi * t)
            z = y + 9 * np.sin(np.pi * t)
            d.line(scaled([(x, z), (x, z + 12)]), fill=(214, 236, 255), width=6)
            d.ellipse(scaled([(x - 4, z - 11), (x + 4, z - 1)]), fill=(255, 226, 140))
            d.ellipse(scaled([(x - 2, z - 8), (x + 2, z - 3)]), fill=(255, 255, 240))
        for t in np.linspace(.1, .9, 5):
            d.line(scaled([(64, max(y - 40, 6)), (64 + r * np.cos(np.pi * t), y)]), fill=(190, 214, 240), width=3)


# Fifteen metres wide, eight long: oxblood with gold vines along both edges, medallions down the middle.
def carpet():
    b = Brush(955)
    col = ramp('6e1220 98202e b43038', .5 + b.n(40, 70) * .14 + b.n(6) * .08)
    x = abs(X - 63.5)
    vine = abs(x - 50 - 3 * np.sin(Y * TAU / 32)) < 1.8
    leaf = ((x - 50 + 5 * np.sin(Y * TAU / 32)) ** 2 + ((Y % 16) - 8) ** 2 < 9)
    border = (abs(x - 58) < 1.4) | (abs(x - 42) < 1.0)
    col[vine | leaf | border] = [232, 176, 80]
    r = np.hypot(X - 63.5, (Y - 63.5) * .9)
    a = np.arctan2(Y - 63.5, X - 63.5)
    med = abs(r - 22 - 4 * np.cos(a * 6)) < 1.6
    col[med | (r < 5)] = [232, 176, 80]
    col[(r > 7) & (r < 13)] = [40, 52, 96]
    col[x > 61] = [236, 220, 190]
    return tile('carpet', tone(col, b.n() * 4))


# Eight metres by four of a kitchen: white tiles, copper pans on a rail, a stove with fire in it, a steel table.
def kitchen():
    b = Brush(956)
    col = tone(np.array([232., 238, 236]), b.n() * 3)
    col[(X % 8 < 1) | (Y % 8 < 1)] *= .84
    col[abs(Y - 26) < 1.5] = [90, 90, 100]
    for k, cx in enumerate(range(10, 128, 17)):
        r = 5.5 + k % 3
        pan = (X - cx) ** 2 + (Y - 37) ** 2 < r * r
        col[pan] = [214, 122, 62]
        col[(X - cx + 2) ** 2 + (Y - 35) ** 2 < 4] = [255, 214, 160]
        col[(abs(X - cx) < 1) & (Y > 26) & (Y < 32)] = [90, 90, 100]
    low = Y > 72
    col[low] = tone([176., 184, 194], b.n(90, 6) * 9)[low]
    col[(abs(Y - 73) < 2)] = [236, 242, 248]
    fire = (X > 40) & (X < 88) & (Y > 86) & (Y < 118)
    col[fire] = [40, 34, 40]
    glow = fire & (Y > 96 + 6 * np.sin(X * TAU / 12) + b.n(30, 12) * 3)
    col[glow] = ramp('ff7a28 ffb838 ffee9a', (Y - 92) / 24)[glow]
    return tile('kitchen', col, glow * 20)


# A flight of steps from above, four metres square with four steps: white treads, a shadow under each nose.
def stairs():
    b = Brush(957)
    v = Y % 32
    col = ramp('cfc0a8 ece2d0 fbf6ea', .6 + b.n(8, 30) * .16 + (v / 32 - .5) * .3)
    col[v < 5] = [120, 98, 84]
    col[(v >= 5) & (v < 8)] = [255, 252, 240]
    return tile('marble_steps', tone(col, b.n() * 3))


def paintings():
    yield drawn('guests', guests, 951, 3)
    yield drawn('chandelier', chandelier, 952, 2, 24)
    yield carpet()
    yield kitchen()
    yield stairs()
