"""An arena in the rain: people under umbrellas and in yellow oilskins, a wall with blue light on it, wet turf, the face of
a floodlight, a scoreboard that only knows how many laps are left, a puddle."""
import numpy as np
from .paint import Brush, X, Y, TAU, mix, ramp, tile, tone
from .tracks_noon import K, drawn, scaled
from .tracks_neon import Sheet, BLACK, NAVY, STEEL, CYAN, WHITE, GOLD, AMBER, BLUE, MILK, DIM


def umbrellas(d, rng):
    """Eight metres of people in the rain: a row of coats, over them umbrellas in all colours."""
    coats = [(246, 200, 40), (236, 170, 30), (60, 96, 168), (200, 60, 60), (246, 200, 40), (70, 80, 110)]
    cloth = [(232, 52, 70), (40, 160, 226), (250, 196, 44), (80, 196, 110), (244, 120, 40), (176, 90, 226), (246, 246, 250), (240, 90, 160)]
    for row, low in ((0, 46), (1, 70)):
        for k in range(8):
            x = k * 17 + row * 8 + rng.integers(-2, 3)
            y = low + rng.integers(-4, 5)
            d.rounded_rectangle(scaled([(x - 1, y + 14), (x + 13, 132)]), 4 * K, (*coats[rng.integers(6)], 255))
            d.ellipse(scaled([(x + 1, y + 3), (x + 11, y + 15)]), (232, 176, 140, 255))
            if rng.random() < .72:
                c = cloth[rng.integers(8)]
                m, r, t = x + 6 + rng.integers(-3, 4), rng.integers(12, 16), y - rng.integers(4, 12)
                d.line(scaled([(m, t), (m, y + 24)]), (50, 46, 60, 255), 2 * K)
                d.pieslice(scaled([(m - r, t - r * .8), (m + r, t + r * .9)]), 180, 360, (*c, 255))
                for j in (-1, 0, 1):
                    d.line(scaled([(m, t - r * .8), (m + j * r * .55, t)]), tuple(int(v * .72) for v in c) + (255,), K)


def wall():
    """Four metres of a low wall: a line of cold light, white arrows on deep blue."""
    s = Sheet(NAVY)
    d = s.pen
    d.rectangle((0, 112, 127, 127), BLACK)
    d.rectangle((0, 0, 127, 24), BLUE)
    d.rectangle((0, 7, 127, 15), WHITE)
    for x in (12, 76):
        d.line([(x, 42), (x + 28, 70), (x, 98)], WHITE, 11, joint='curve')
    return s.done('wall_storm', {NAVY: 8, BLUE: 20})


def turf():
    """Twelve metres of soaked grass, mown in two shades, water standing in it."""
    b = Brush(81)
    col = mix(ramp('16482c 1f6438 2c7e44', .5 + b.n(20) * .22), [44, 112, 70], np.where((X // 64) % 2, .45, 0))
    pool = b.n(5) > 1.2
    col[pool] = mix(col, [92, 118, 150], .75)[pool]
    return tile('turf_wet', tone(col, b.n() * 5), 0)


def flood():
    """The face of a floodlight mast: twenty lamps in a frame."""
    s = Sheet(BLACK)
    for j in range(4):
        for i in range(5):
            x, y = 4 + i * 25, 4 + j * 31
            s.pen.rounded_rectangle((x, y, x + 20, y + 26), 4, WHITE, STEEL, 2)
    return s.done('floodlight', {STEEL: 16})


def paintings():
    """In this order for good."""
    yield drawn('crowd_rain', umbrellas, 82, 3)
    yield wall()
    yield turf()
    yield flood()
