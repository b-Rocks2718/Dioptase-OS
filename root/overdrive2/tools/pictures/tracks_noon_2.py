"""More for the tracks by daylight: the open sea under a high sun, a lemon grove, vines, the wall of an old fort."""
import numpy as np
from .paint import Brush, X, Y, TAU, mix, ramp, tile, tone, wrap
from .road import lanes
from .tracks_noon import drawn, scaled


# The open sea at noon: long swells in two blues with the light of the sky on their backs. Sixteen by sixteen.
def sea():
    b = Brush(511)
    y = Y + b.n(4) * 1.8 + b.n(10, 20) * .6
    wave = np.sin(y * TAU / 16) + .7 * b.n(6, 32)
    col = ramp('0a4c8c 1263a6 1f7fbe 48a6d2', np.floor((wave + 2) * 1.5) / 6 + b.n(3, 17) * .1)
    glint = (wave > 1.1) & (b.n(13, 98) > 1.1)
    col[glint] = [226, 246, 250]
    return tile('sea_noon', col, glint * 8)


# A lemon tree: a round dark crown full of fruit, four by four and a half metres.
def lemon(d, rng):
    d.line(scaled([(64, 127), (63, 80)]), fill=(112, 78, 56), width=26)
    d.line(scaled([(63, 96), (44, 74)]), fill=(112, 78, 56), width=14)
    greens = [(22, 74, 50), (34, 104, 56), (58, 138, 62), (102, 172, 74)]
    for i in range(150):
        a, k = rng.uniform(0, TAU), np.sqrt(rng.random())
        x, y = 64 + 50 * k * np.cos(a), 52 + 42 * k * np.sin(a)
        g = greens[int(np.clip(1.6 - (y - 52) / 26 + (x - 64) / 60 * -.6 + rng.uniform(-1, 1), 0, 3))]
        d.ellipse(scaled([(x - 9, y - 7), (x + 9, y + 7)]), fill=g)
    for i in range(30):
        a, k = rng.uniform(0, TAU), np.sqrt(rng.random()) * .95
        x, y = 64 + 50 * k * np.cos(a), 54 + 42 * k * np.sin(a)
        d.ellipse(scaled([(x - 4.4, y - 5), (x + 4.4, y + 5)]), fill=(254, 214, 40))
        d.ellipse(scaled([(x - 3, y - 4), (x + .5, y)]), fill=(255, 244, 150))


# Sun on short green grass with flowers in it: friendlier than the pasture of the coast at dusk. Twelve by twelve.
def meadow():
    b = Brush(93)
    patch, gap, a, c = b.stone(14, 20, X + Y + b.n(7) * 2, Y)
    col = ramp('3d7a3a 5c9a42 86b64c b2cc62', .42 + .16 * b.n(5) + .1 * b.n(11) + .2 * patch)
    col = tone(col, b.n() * 7)
    k = b.n(60)
    col[k > 2.0] = [250, 240, 220]
    col[k < -2.1] = [240, 84, 92]
    return tile('meadow', col)


# The fort: great pale blocks, a line of sun on every course.
def fort():
    b = Brush(441)
    block, seam = b.blocks(3, 5, .8)
    col = tone(ramp('c29a6c e2c08c f6e0b0', .5 + block * .42 + b.n(14) * .08), b.n() * 5)
    col[seam < 1.4] *= .7
    return tile('fort_wall', col)


# Asphalt that many summers have bleached: warm grey, two darker tracks, a mended seam.
def bleached():
    b = Brush(37)
    track = abs(abs(X - 63.5 + b.n(5, 2) * 1.3) - 28)
    rubber = np.clip((17 - track) / 12, 0, 1)
    base = ramp('76757c 969499 b4b2b2', .62 - rubber * .26 + .06 * b.n(6, 3))
    base = tone(base, b.n() * 6 + b.n(51) * 4 + b.n(17, 2) * 3)
    seam = abs(X - 64 - 3 * np.sin(Y * TAU / 128)) < 1
    base[seam] *= .8
    return base


def paintings():
    yield sea()
    yield drawn('lemon', lemon, 31, 4)
    yield meadow()
    yield fort()
    yield from lanes('noon', bleached())
