"""The harbour at dusk, for the Grand Prix: whole walls of containers in one picture, a ship's side, strings of coloured
bulbs over the road, water with the last sun on it."""
import numpy as np
from .paint import Brush, X, Y, TAU, mix, ramp, tile, tone
from .tracks_noon import drawn, scaled

PAINTS = dict(red=(206, 62, 46), teal=(28, 132, 116), gold=(232, 164, 42), blue=(44, 92, 168), cream=(226, 206, 164), plum=(132, 46, 88), orange=(232, 108, 36), white=(232, 232, 226))


# Two containers beside and four above one another, twenty-four metres by ten and a half: ribs, a dark joint, rust that
# runs down from the corners, a white number on some.
def stack(name, seed, paints):
    b = Brush(seed)
    i, j = X // 64, Y // 32
    col = np.array([PAINTS[p] for p in paints], float)[j * 2 + i]
    u, v = X % 64, Y % 32
    col *= (.86 + .14 * (np.floor(u / 3) % 2))[..., None]
    col *= (.9 + .16 * (31 - v) / 31)[..., None]
    rust = (b.n(20, 60) + b.n(50) * .6 > 1.75) & (v > 4)
    col[rust] = [112, 56, 36]
    edge = (u < 2) | (u > 61) | (v < 2) | (v > 30)
    col[edge] *= .5
    door = (u > 50) & (u < 60) & (v > 6) & (v < 14) & ((i + j + seed) % 3 == 0)
    col[door] = [240, 236, 222]
    return tile(name, tone(col, b.n() * 4))


# Twenty-four by twelve metres of a freighter: rail, white strake, black plates with rivets, a row of portholes with lamps
# behind them, red below the water line.
def hull():
    b = Brush(77)
    plates, seam = b.blocks(3, 6, .4)
    col = tone(np.array([34, 40, 58.]) + plates[..., None] * 5, b.n(5, 40) * 4 - 9 * (seam < 1))
    streak = (b.n(40, 5) > 1.5) & (Y > 30)
    col[streak] = [88, 52, 44]
    col[Y < 12] = [226, 222, 208]
    col[(Y >= 12) & (Y < 15)] = [198, 48, 40]
    col[Y > 104] = [166, 46, 42]
    col[(Y > 101) & (Y <= 104)] = [226, 222, 208]
    glow = np.zeros(X.shape, int)
    for row, step, on in ((40, 16, (0, 1, 3, 4, 5, 7)), (62, 16, (1, 2, 4, 6))):
        x = X % step - step / 2 + .5
        hole = x * x + (Y - row) ** 2
        k = X // step
        lit = np.isin(k, on)
        col[(hole < 20)] = [132, 128, 124]
        col[(hole < 11) & lit] = [255, 210, 118]
        col[(hole < 11) & ~lit] = [22, 26, 38]
        glow[(hole < 11) & lit] = 20
    return tile('hull', col, glow)


# Eight metres of a cable with coloured bulbs, hanging through; each bulb has its light round it.
def bulbs(d, rng):
    y_at = lambda x: 10 + 44 * (1 - ((x - 64) / 64) ** 2)
    d.line(scaled([(x, y_at(x)) for x in range(0, 129, 4)]), fill=(70, 60, 84), width=6)
    inks = [(255, 88, 70), (255, 206, 74), (96, 230, 140), (92, 190, 255), (255, 120, 210)]
    for i in range(8):
        x = 8 + i * 16
        y = y_at(x) + 11
        c = inks[(i * 2) % 5]
        d.ellipse(scaled([(x - 7, y - 7), (x + 7, y + 7)]), fill=tuple(int(v * .62) for v in c))
        d.ellipse(scaled([(x - 4.6, y - 4.6), (x + 4.6, y + 4.6)]), fill=c)
        d.ellipse(scaled([(x - 2.2, y - 2.6), (x + 1.6, y + 1.2)]), fill=(255, 255, 236))


# The basin with the sun going down over it: violet troughs, backs of copper. Sixteen by sixteen.
def water():
    b = Brush(515)
    y = Y + b.n(4) * 2 + b.n(9, 18)
    wave = np.sin(y * TAU / 16) + .8 * b.n(6, 30)
    col = ramp('2a2850 4c3f74 8a5a80 d8855e', np.clip(np.floor((wave + 2) * 1.6) / 7 + b.n(3, 17) * .07, 0, 1))
    glint = (wave > 1.1) & (b.n(12, 90) > .8)
    col[glint] = [255, 206, 128]
    return tile('dusk_water', col, glint * 16)


# A floor of dark concrete slabs with puddles of the sky and yellow lanes. Twelve by twelve.
def yard():
    b = Brush(88)
    slab, seam = b.blocks(3, 3, .3)
    col = tone(ramp('5a5560 7c7580 94909a', .5 + slab * .25 + b.n(8) * .1), b.n() * 5 - 26 * (seam < 1))
    line = (abs(X - 64) < 3) & (Y % 32 < 22)
    col[line] = [236, 178, 52]
    return tile('yard', col, line * 8)


def paintings():
    yield stack('stack_a', 1, ('red', 'cream', 'blue', 'gold', 'teal', 'red', 'orange', 'blue'))
    yield stack('stack_b', 2, ('teal', 'gold', 'white', 'red', 'blue', 'plum', 'cream', 'teal'))
    yield stack('stack_c', 3, ('blue', 'orange', 'red', 'teal', 'gold', 'white', 'plum', 'red'))
    yield hull()
    yield drawn('light_string', bulbs, 5, 2, 24)
    yield water()
    yield yard()
