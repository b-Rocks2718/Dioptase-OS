"""Domestic patterns repeat almost correctly. The block printer's two rose
colours wander off register and the joiner's door is slightly out of square.
"""
import numpy as np
from PIL import Image, ImageDraw
from .paint import Brush, X, Y, TAU, ramp, mix, tone, tile, wrap
from .halls import fabric
from .workings import wood

ROSE = '522c3b 813943 a35855 bd7771 e8b891'
CREAM = '826256 a3846a c5a17c e4c699'
OAK = '321e29 62373a 8b4a3e a66341 d4965a'


# Each stem bends through a diamond lattice. A pair of almond-shaped leaves
# sits beneath every print, on either side of its central vein.
def paper(seed, stripe=False):
    b = Brush(seed)
    x, y = X+b.n(6)*.27, Y+b.n(9)*.36
    a = ramp(CREAM, .56+b.n(7)*.048)
    if stripe:
        u = abs(wrap(x, 32))
        a = mix(a, ramp(ROSE, .7+.09*np.cos(x*TAU/4)), (u < 6) | (abs(u-10) < 1))
        a = mix(a, a*.68, abs(u-15)+abs(wrap(y, 16)) < 2.8)
    else:
        d = abs(wrap(x, 32))-8-7*np.cos(y*TAU/64)
        a = mix(a, a*[.58,.67,.61], abs(d) < 1)
        for shift in (0, 32):
            u, v = wrap(x-shift, 64), wrap(y-shift, 64)
            p = abs(u)-12
            q = v-12
            leaf = ((p+q*.54)/8)**2+((q-p*.54)/4)**2
            a = mix(a, np.array([93,99,66]), leaf < 1)
            a = mix(a, np.array([145,144,88]), (leaf < .84) & (q < p*.54-.85))
            r, theta = np.hypot(u,v), np.arctan2(v,u)
            for radius, ink, phase in ((12,.21,0), (9,.71,2), (7,.34,3), (4,.8,1)):
                edge = radius+radius*.18*np.cos(5*theta+phase)
                colour = ramp(ROSE, ink+.1*np.sin(5*theta+phase))
                a = mix(a, colour, r < edge)
            a = mix(a, np.array([103,49,49]), r < 2)
    wear = b.n(6)*.57+b.n(24)*.23+b.n()*.08
    a = mix(a, ramp(CREAM, .56+b.n(22)*.1), np.clip(wear+.02, .06, .84))
    return tone(a, b.n()*4-17*(abs(wrap(x, 64)) < .66))


# Narrow old panels have inset beads and a heavy horizontal cap rail.
def panels():
    a = wood(82, 4, OAK)
    u, v = abs(wrap(X, 32)), abs(wrap(Y-6))
    edge = np.minimum(u-5, v-12)
    a = mix(a, wood(18, 0, OAK).transpose(1,0,2), v < 8)
    return tone(a, 16*(edge > 0)-32*(edge == 0)-18*(edge == 3)-22*(v == 8))


# A single skew outline recurs in both the painted and chalk doors.
def door(chalk):
    shape = [(12,126),(15,9),(107,6),(114,126)]
    b = Brush(34)
    mask = Image.new('L', (128,128))
    draw = ImageDraw.Draw(mask)
    draw.line(shape, 1, width=3)
    draw.ellipse((86,64,97,75), outline=1, width=2)
    if chalk:
        a = paper(91)
        return mix(a, np.array([246,221,184]), np.asarray(mask)*(.92+b.n()*.24))
    a = wood(12, 5, OAK)
    draw.polygon(shape, fill=2, outline=1, width=4)
    for v in (18, 75):
        draw.polygon([(24,v),(98,v-3),(100,v+39),(25,v+40)], fill=3, outline=1, width=3)
    draw.ellipse((86,64,97,75), fill=4, outline=1)
    panel = np.asarray(mask)
    a = mix(a, ramp(ROSE, .64+.1*b.n(13)), panel == 2)
    a = mix(a, ramp(CREAM, .5+.08*b.n(12)), panel == 3)
    a = mix(a, np.array([66,35,38]), panel == 1)
    return mix(a, np.array([210,142,52]), panel == 4)


# A repeating carpet medallion woven in three different pile colours.
def carpet():
    u, v = abs(wrap(X,64)), abs(wrap(Y,64))
    r = np.maximum(u,v)+np.minimum(u,v)*.45
    band = abs(r-23)
    field = fabric(26, ROSE)*.79
    field = mix(field, fabric(27, '292d33 47524c 887d55'), band < 4)
    flower = np.hypot(u-6,v-6)
    gold = (abs(band-5) < 1) | (abs(flower-4) < 1) | (u+v < 4)
    gold |= (abs(r-34) < 1.4) | (abs(u-v) < 1) & (r > 30)
    return mix(field, fabric(28, CREAM), gold)


# Printed rose and striped papers use the same discoloured backing stock.
def paintings():
    b = Brush(93)
    yield tile('paper_rose', paper(91))
    yield tile('paper_rose_2', paper(23))
    yield tile('paper_stripe', paper(20, True))
    yield tile('wainscot', panels())
    boards = wood(26, 5, '4a2b2c 804832 995c3c c88c56 e1b57e')
    yield tile('boards', boards)
    chips = b.n(9, 4)*.65+b.n(41,15)*.31+b.n()*.14
    yield tile('boards_painted', mix(boards, boards*.57+[51,72,74], (chips+.57)*4))
    yield tile('ceiling_plaster', ramp(CREAM, .45+b.n(5)*.062+b.n(36)*.034+b.n()*.023))
    yield tile('door_leaf', door(False))
    yield tile('carpet', carpet())
    u, v = abs(wrap(X, 32)), abs(wrap(Y, 32))
    a = ramp('806753 bca785 ded1a7', .51+b.n(17)*.044)
    a = mix(a, np.array([55,84,88]), (u+v < 7) | (u+v == 9))
    yield tile('tile_kitchen', tone(a, -57*(np.minimum(u,v) < 1)+b.n()*4))
    curtain = fabric(30, ROSE, .24)
    yield tile('curtain', tone(curtain, 20*(abs(wrap(Y-7)) == 3)))
    yield tile('chalk_door', door(True))
