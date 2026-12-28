"""A lake of salt at sunrise, for the Grand Prix: a crust of large plates with a film of water on it, balloons, a camp,
the front of a sandstorm."""
import numpy as np
from .paint import Brush, X, Y, TAU, mix, ramp, tile, tone
from .tracks_noon import drawn, scaled


# Plates of salt with raised white rims, twelve metres by twelve; the water between shows a little of the sky.
def crust():
    b = Brush(431)
    x, y = X + b.n(8) * 2.2, Y + b.n(8) * 2.2
    plate, seam, _, _ = b.stone(4, 4, x, y)
    small, crack, _, _ = b.stone(11, 11, x, y)
    col = ramp('c9b4bc e6d6d2 f8eee2', .52 + plate * .3 + b.n(5) * .07 + b.n(40) * .03)
    col[crack < .05] *= .93
    rim = seam < .10
    col[rim] = [255, 250, 240]
    col[(seam >= .10) & (seam < .15)] *= .84
    return tile('salt_dawn', tone(col, b.n() * 3))


def balloon(a, b_, c):
    """Twelve metres by sixteen: gores in three colours, a light under the mouth, the basket."""
    def draw(d, rng):
        n = 9
        for i in range(n):
            u0, u1 = i / n * 2 - 1, (i + 1) / n * 2 - 1
            edge = lambda u: [(64 + 54 * np.sin(u * np.pi / 2) * w, y) for y, w in ((4, .12), (12, .5), (24, .8), (42, 1), (58, .97), (74, .74), (88, .42), (96, .22))]
            ring = edge(u0) + edge(u1)[::-1]
            d.polygon(scaled(ring), fill=(a, b_, c, b_)[i % 4])
        band = [(64 + 54 * np.sin(u * np.pi / 2), 42 + 7 * np.cos(u * np.pi / 2)) for u in np.linspace(-1, 1, 13)]
        d.polygon(scaled(band + [(x, y + 9) for x, y in band[::-1]]), fill=(255, 246, 226))
        d.polygon(scaled([(57, 96), (71, 96), (68, 104), (60, 104)]), fill=(255, 220, 110))
        for x in (56, 72):
            d.line(scaled([(x, 97), (64 + (x - 64) * .7, 113)]), fill=(90, 70, 70), width=4)
        d.rectangle(scaled([(57, 112), (71, 122)]), fill=(136, 86, 50))
    return draw


# Sixteen metres of a camp: a van with its awning out, two tents, washing, somebody on a roof.
def camp(d, rng):
    d.rectangle(scaled([(4, 74), (52, 116)]), fill=(240, 236, 224))
    d.rectangle(scaled([(4, 92), (52, 100)]), fill=(226, 96, 60))
    d.rectangle(scaled([(10, 79), (24, 90)]), fill=(255, 214, 130))
    d.rectangle(scaled([(30, 79), (46, 90)]), fill=(70, 100, 130))
    for x in (14, 42):
        d.ellipse(scaled([(x - 6, 108), (x + 6, 120)]), fill=(40, 36, 44))
    d.polygon(scaled([(50, 76), (74, 86), (74, 90), (50, 80)]), fill=(38, 130, 150))
    d.line(scaled([(73, 88), (73, 120)]), fill=(120, 96, 90), width=5)
    d.polygon(scaled([(74, 120), (90, 78), (106, 120)]), fill=(246, 178, 52))
    d.polygon(scaled([(88, 120), (90, 78), (96, 120)]), fill=(120, 66, 36))
    d.polygon(scaled([(100, 120), (114, 86), (127, 120)]), fill=(214, 62, 84))
    for x, c in ((20, (52, 122, 200)), (34, (250, 210, 60)), (62, (240, 110, 150)), (82, (60, 170, 110))):
        y = 66 if x < 40 else 104
        d.ellipse(scaled([(x - 3, y - 14), (x + 3, y - 8)]), fill=(214, 156, 112))
        d.polygon(scaled([(x - 4, y - 8), (x + 4, y - 8), (x + 5, y + 8), (x - 5, y + 8)]), fill=c)
        d.line(scaled([(x + 3, y - 6), (x + 9, y - 16)]), fill=(214, 156, 112), width=8)
    d.line(scaled([(27, 74), (27, 30)]), fill=(120, 96, 90), width=5)
    d.polygon(scaled([(27, 30), (50, 36), (27, 43)]), fill=(226, 62, 50))


# The front of the storm: boiling dust with the sun on its upper edges, open above.
def front():
    b = Brush(990)
    lump, gap, dx, dy = b.stone(6, 7, X + b.n(7) * 5, Y + b.n(7) * 5)
    top = 26 + 12 * np.sin(X * TAU / 64 + 1) + 9 * np.sin(X * TAU / 128 * 3) + b.n(16) * 5
    lit = np.clip(.5 + lump * .35 - dy * .5 + dx * .3 - (Y - 40) / 150, 0, 1)
    col = ramp('6a3a3c a45c44 dc9458 ffd694', lit)
    return tile('storm_front', tone(col, b.n() * 4), 0, Y < top)


def paintings():
    yield crust()
    yield drawn('balloon_a', balloon((230, 58, 48), (252, 196, 54), (240, 120, 40)), 41, 3)
    yield drawn('balloon_b', balloon((40, 110, 200), (70, 200, 190), (250, 246, 236)), 42, 3)
    yield drawn('balloon_c', balloon((150, 60, 170), (244, 110, 150), (255, 214, 90)), 43, 3)
    yield drawn('camp', camp, 44, 3)
    yield front()
