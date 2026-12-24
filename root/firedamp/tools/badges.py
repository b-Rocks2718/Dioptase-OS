"""The Stokers' check tokens. The same blank, different owners and tool marks.
Cut each sign in silhouette first. A bright lower lip catches light in the cut.
"""
from math import pi, tau
import numpy as np
from PIL import Image, ImageDraw

from paint import curve, spoke


def shovel(d):
    """Tam's D grip and the narrow pointed blade of a digging spade."""
    d.line([(20, 11), (12, 21)], 1, 3)
    d.polygon([(16, 11), (19, 8), (25, 12), (22, 15), (18, 15)], 1)
    d.polygon([(18, 11), (19, 10), (23, 12), (21, 13)], 0)
    d.polygon([(9, 14), (18, 21), (13, 26), (6, 26), (5, 21)], 1)
    d.line([(8, 22), (12, 18)], 0)


def hand(d):
    """Ansa's raised palm, thumb apart and a double crease at the wrist."""
    d.polygon([(8, 14), (19, 14), (20, 18), (25, 15), (26, 17),
               (22, 21), (20, 23), (20, 26), (12, 26), (12, 24), (9, 21)], 1)
    for x, y in [(8, 12), (11, 9), (14, 9), (17, 10)]:
        d.rectangle((x, y, x+1, 18), 1)
        d.line([(x+2, y), (x+2, 15)], 0)
    d.line([(12, 23), (19, 23)], 0)
    d.line(curve([(18, 21), (18, 18), (21, 17)]), 0)


def hare(d):
    """Corrie's long ears stream behind a running hare."""
    d.ellipse((6, 14, 19, 21), 1)
    d.ellipse((17, 11, 24, 16), 1)
    d.polygon([(14, 16), (19, 11), (23, 14), (16, 20)], 1)
    d.polygon([(19, 13), (11, 8), (16, 8), (22, 14)], 1)
    d.polygon([(18, 13), (10, 11), (14, 11), (20, 14)], 1)
    d.polygon([(9, 18), (11, 22), (5, 25), (9, 25), (14, 22), (12, 19)], 1)
    d.line([(15, 19), (19, 22), (24, 22)], 1, 2)
    d.ellipse((4, 15, 7, 18), 1)
    d.point((21, 13), 0)
    d.arc((8, 16, 13, 21), 255, 45, 0)


def kettle(d):
    """Ilse's squat tea kettle with a bent spout and hinged bail."""
    d.arc((8, 8, 21, 21), 144, 380, 1, 2)
    d.ellipse((6, 15, 22, 25), 1)
    d.rectangle((9, 23, 19, 25), 1)
    d.polygon([(19, 19), (23, 16), (24, 13), (27, 13), (22, 22), (19, 22)], 1)
    d.rectangle((10, 14, 19, 14), 1)
    d.rectangle((13, 12, 16, 13), 1)
    d.line([(10, 15), (19, 15)], 0)
    d.arc((8, 17, 17, 24), 165, 247, 0)


def needle(d):
    """Bram's thread loops back through a bright eye."""
    d.line(curve([(22, 12), (13, 7), (4, 12), (8, 17)]), 1, 2)
    d.line(curve([(8, 17), (13, 23), (24, 17), (21, 23)]), 1, 2)
    d.line(curve([(21, 23), (19, 26), (15, 24)]), 1)
    d.line([(6, 26), (22, 10)], 0, 5)
    d.polygon([(6, 26), (19, 9), (23, 8), (24, 11), (23, 13)], 1)
    d.line([(20, 13), (22, 10)], 0)


def four(d):
    """Odd's four deeply punched pips."""
    for x in (11, 20):
        for y in (13, 22):
            d.ellipse((x-3, y-3, x+2, y+2), 1)


def flames(d):
    """Jorun's crossed torches, with separate forks and collars."""
    for s in (-1, 1):
        def place(points):
            """Mirror the torch about the centre of the check."""
            return [(15+x if s > 0 else 16-x, y) for x, y in points]
        d.line(place([(6, 16), (-5, 26)]), 1, 2)
        d.polygon(place([(3, 15), (5, 18), (9, 17), (4, 12)]), 1)
        d.polygon(place([(5, 11), (6, 8), (7, 10), (10, 6), (10, 11),
                         (12, 10), (11, 14), (9, 15)]), 1)
        d.line(place([(6, 13), (9, 16)]), 0)
        d.line(place([(7, 12), (8, 11)]), 0)


def cap(d):
    """Petra's helmet with a projecting brim and round headlamp."""
    d.pieslice((6, 10, 24, 28), 180, 360, 1)
    d.rectangle((5, 19, 26, 21), 1)
    d.rectangle((8, 22, 17, 24), 1)
    d.line([(6, 19), (24, 19)], 0)
    d.arc((9, 10, 21, 28), 190, 267, 0)
    d.ellipse((17, 11, 25, 19), 0)
    d.ellipse((18, 12, 25, 18), 1)
    d.ellipse((20, 14, 23, 16), 0)


def fish(d):
    """Nils's fish swims against the pull of the chain."""
    d.polygon([(5, 17), (9, 13), (14, 12), (18, 13), (21, 16),
               (26, 12), (25, 17), (26, 22), (21, 19), (17, 22), (11, 22)], 1)
    d.polygon([(11, 13), (17, 9), (16, 14)], 1)
    d.polygon([(11, 21), (16, 25), (16, 21)], 1)
    d.ellipse((9, 16, 10, 17), 0)
    d.arc((7, 12, 13, 21), 310, 55, 0)
    d.line([(16, 16), (18, 17), (16, 18)], 0)


def purse(d):
    """Wenna's drawstrings disappear into folds under the knot."""
    d.ellipse((7, 14, 23, 25), 1)
    d.polygon([(10, 10), (14, 11), (16, 9), (18, 11), (21, 10), (18, 14), (13, 14)], 1)
    d.line([(11, 14), (20, 14)], 0)
    d.arc((18, 12, 24, 16), 130, 385, 1)
    for x in (10, 15, 20):
        d.line([(x, 19), (x+(15-x)//2, 16)], 0)
    d.line([(14, 24), (18, 24)], 0)


def candle(d):
    """Hob's guttering stump in a saucer with a finger loop."""
    d.polygon([(5, 22), (22, 22), (18, 25), (9, 25)], 1)
    d.ellipse((19, 17, 25, 23), outline=1, width=2)
    d.rectangle((10, 15, 17, 21), 1)
    d.polygon([(12, 13), (13, 11), (16, 9), (15, 11), (16, 13), (14, 14)], 1)
    d.line([(11, 15), (11, 18), (12, 18), (12, 16), (15, 16)], 0)
    d.point((14, 13), 0)


def owl(d):
    """Maud's two pale eyes framed by a heart of feathers."""
    d.ellipse((8, 10, 23, 26), 1)
    d.polygon([(7, 8), (15, 12), (24, 8), (22, 17), (9, 17)], 1)
    for x in (12, 19):
        d.ellipse((x-2, 12, x+2, 16), 0)
        d.rectangle((x-1, 14, x, 15), 1)
    d.polygon([(14, 17), (17, 17), (15, 19)], 0)
    for x, y in [(12, 20), (17, 20), (15, 22)]:
        d.line([(x-1, y), (x, y+1), (x+1, y)], 0)


def lantern(d):
    """Siv's covered safety lamp and the small flame inside."""
    d.ellipse((13, 9, 18, 14), outline=1, width=2)
    d.polygon([(11, 12), (20, 12), (23, 15), (8, 15)], 1)
    for x in (10, 20):
        d.rectangle((x, 16, x+1, 23), 1)
    d.rectangle((9, 23, 22, 25), 1)
    d.polygon([(14, 21), (16, 17), (16, 19), (18, 21), (17, 22), (14, 22)], 1)


def glass(d):
    """Garth's hourglass, caught just before the last sand falls."""
    for y in (9, 24):
        d.rectangle((8, y, 22, y+1), 1)
    d.line([(9, 11), (10, 14), (20, 21), (21, 24)], 1, 2)
    d.line([(21, 11), (20, 14), (10, 21), (9, 24)], 1, 2)
    d.polygon([(12, 14), (18, 14), (15, 16)], 1)
    d.polygon([(10, 24), (15, 21), (20, 24)], 1)
    d.point((15, 19), 1)


def hammer(d):
    """Lotte's long-handled hammer with a tapered peen."""
    d.line([(19, 14), (8, 25)], 1, 3)
    d.polygon([(12, 13), (16, 9), (23, 15), (25, 20), (19, 18)], 1)
    d.line([(15, 14), (19, 10)], 0)
    d.polygon([(10, 12), (14, 9), (16, 11), (12, 15)], 1)


def chair(d):
    """Per's chair seen from the side, back raked and seat empty."""
    d.line([(8, 9), (10, 18), (9, 26)], 1, 3)
    d.line([(9, 18), (23, 18)], 1, 3)
    d.line([(21, 18), (22, 26)], 1, 3)
    d.line([(9, 23), (21, 23)], 1)
    d.line([(7, 10), (11, 10)], 1, 2)


def bird(d):
    """Una's swallow, with a forked tail and one outstretched wing."""
    d.polygon([(4, 20), (9, 19), (14, 16), (18, 15), (20, 13), (23, 13),
               (27, 15), (23, 16), (20, 19), (12, 21), (6, 25), (8, 21)], 1)
    d.polygon([(13, 18), (9, 15), (6, 8), (11, 11), (10, 8), (17, 13), (18, 17)], 1)
    d.line([(11, 14), (15, 17)], 0)
    d.point((21, 14), 0)


def match(d):
    """Fitch's match has just struck and is throwing off sparks."""
    d.line([(7, 25), (16, 16)], 1, 2)
    d.ellipse((13, 13, 18, 18), 1)
    d.polygon([(14, 14), (14, 11), (17, 12), (21, 7), (21, 11),
               (24, 10), (22, 15), (19, 17), (19, 14)], 1)
    for path in [[(9, 13), (5, 12)], [(11, 11), (10, 8)],
                 [(19, 20), (22, 24)], [(22, 18), (26, 19)], [(9, 17), (6, 18)]]:
        d.line(path, 1)


def star(d):
    """Dagny's star set in a broad circular band."""
    d.ellipse((7, 9, 23, 25), outline=1, width=2)
    d.polygon([spoke(15, 17, i*tau/10-pi/2, 5 if i%2 == 0 else 2) for i in range(10)], 1)


def spectacles(d):
    """Quern's round lenses with a high bridge and folded wire temples."""
    for x in (10, 21):
        d.ellipse((x-5, 14, x+5, 23), outline=1, width=2)
        d.line([(x-2, 19), (x, 17)], 1)
    for x, s in ((5, 1), (26, -1)):
        d.line([(x, 18), (x+3*s, 11), (x+5*s, 11)], 1)
    d.arc((13, 15, 18, 20), 180, 360, 1, 2)


def bat(d):
    """Rook's bat hangs head down from two toes, wings half folded."""
    d.line([(8, 10), (23, 10)], 1)
    for x in (13, 17):
        d.line([(x, 10), (15, 14)], 1, 2)
    d.polygon([(15, 12), (20, 12), (24, 14), (25, 22), (21, 19), (19, 21),
               (18, 25), (15, 23), (12, 25), (11, 21), (9, 19), (5, 22),
               (6, 14), (10, 12)], 1)
    for x, s in ((12, -1), (18, 1)):
        d.line([(x+s*3, 14), (x+s, 16), (x, 19)], 0)
        d.point((x-s, 21), 0)


def gecko(d):
    """Tilda's gecko grips the rim. Its tail turns back on itself."""
    d.ellipse((15, 9, 21, 14), 1)
    d.line(curve([(17, 12), (10, 19), (18, 19), (16, 23)]), 1, 4)
    d.line(curve([(16, 22), (16, 28), (5, 25), (8, 21)]), 1, 2)
    for x, y, s in [(15, 15, -1), (16, 15, 1), (14, 19, -1), (16, 19, 1)]:
        d.line([(x, y), (x+4*s, y+1), (x+6*s, y-2)], 1, 2)
        d.line([(x+5*s, y-3), (x+7*s, y-2)], 1)
    d.point((16, 11), 0)
    d.point((19, 12), 0)


def urn(d):
    """Ash's lidded urn has two small handles and a fluted foot."""
    d.ellipse((9, 13, 21, 23), 1)
    d.rectangle((11, 24, 19, 25), 1)
    d.rectangle((12, 21, 18, 24), 1)
    d.rectangle((10, 11, 20, 12), 1)
    d.polygon([(11, 10), (15, 9), (19, 10)], 1)
    d.line([(11, 13), (19, 13)], 0)
    for x in (6, 18):
        d.ellipse((x, 14, x+6, 20), outline=1, width=2)
    d.line([(10, 17), (20, 17)], 0)
    d.line([(11, 20), (19, 20)], 0)


def apron(d):
    """Marl's egg is the one unstruck part of the folded apron."""
    d.arc((11, 9, 19, 17), 177, 363, 1, 2)
    d.polygon([(10, 12), (20, 12), (21, 16), (25, 24), (18, 26), (12, 26),
               (6, 24), (9, 17)], 1)
    d.line([(6, 15), (8, 17), (22, 17), (25, 14)], 1, 2)
    d.polygon([(14, 15), (16, 15), (18, 19), (18, 21), (16, 23), (14, 23),
               (12, 21), (12, 19)], 0)
    d.line([(9, 20), (11, 23), (15, 24), (19, 23), (21, 20)], 0)


MARKS = (shovel, hand, hare, kettle, needle, four, flames, cap, fish, purse, candle, owl,
         lantern, glass, hammer, chair, bird, match, star, spectacles, bat, gecko, urn, apron)


def tally(n):
    """Build the rolled edge in steps, then wear a little plating off the blank."""
    im = Image.new('RGBA', (32, 32))
    d = ImageDraw.Draw(im)
    outside = [(12, 1), (19, 1), (21, 4), (26, 6), (29, 11), (29, 21), (26, 26),
               (20, 30), (11, 30), (5, 26), (2, 21), (2, 11), (5, 6), (10, 4)]
    d.polygon(outside, '#431')
    d.line(outside+[outside[0]], '#211', 3, joint='curve')
    d.polygon(outside, '#843')
    d.line(outside[8:]+outside[:5], '#da6')
    d.line([(3, 18), (3, 11), (6, 7), (11, 5), (13, 2), (19, 2)], '#ffc')
    d.line([(10, 28), (20, 28), (26, 24), (28, 20)], '#e95')
    d.ellipse((3, 5, 28, 28), '#631')
    d.ellipse((4, 6, 27, 27), '#d84')
    d.ellipse((4, 6, 27, 25), '#eb6')
    d.polygon([(6, 10), (11, 7), (17, 7), (6, 18), (5, 13)], '#fd9')
    d.line([(11, 6), (13, 3), (18, 3), (21, 6)], '#eb6', 2)
    # Fine cuts along the rim accumulate in different places on each check.
    rng = np.random.default_rng(473+n)
    for i in range(10):
        a = rng.uniform(0, tau)
        x, y = spoke(15.5, 16, a, 11+rng.uniform(-1, 2))
        d.line([(x, y), (x+1, y-1)], ['#a54', '#fc8', '#ffe'][i%3])
    d.ellipse((12, 2, 19, 8), '#ffe')
    d.ellipse((12, 1, 19, 7), '#942')
    d.ellipse((13, 2, 18, 7), '#311')
    d.ellipse((14, 3, 17, 6), (0, 0, 0, 0))
    cut = Image.new('1', im.size)
    MARKS[n](ImageDraw.Draw(cut))
    im.paste('#ffb', (0, 1, 32, 33), cut)
    im.paste('#212', (0, 0, 32, 32), cut)
    return im
