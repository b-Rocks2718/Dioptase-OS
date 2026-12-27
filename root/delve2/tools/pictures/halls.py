"""In the Halls the same eight-point compass turns up in stone, inlay and
thread. Old gilding survives best where a tool cut through the limestone.
"""
import numpy as np
from .paint import Brush, X, Y, TAU, mix, ramp, tile, tone, wrap
from .workings import wood

LIME = '564850 958574 b5a489 d3c8aa f5e8c6'
INK = '181729 282340 474574 615f90 7374a3'
GOLD = '664023 9c6332 c48a38 f2bd53 ffdf85'


# Shell inclusions, drag marks and ragged joints in warm oolitic limestone.
def limestone(seed, cols=2, rows=2, wear=.72):
    b = Brush(seed)
    c, edge = b.blocks(cols, rows, wear)
    fossil = b.n(45, 26)
    v = .36+c*.105+b.n(7)*.065+b.n(93, 24)*.045+b.n()*.029
    v -= .19*(fossil > 1.55) + .26*(edge < 1.1) + .14*(edge < .5)
    return ramp(LIME, v+.08*(edge < 2.6)-.16*(b.n(17) > 1.19/wear))


# Square leaf fragments change hue independently. Small patches retain their shine.
def gild(name, base, mask, seed=78, erosion=.25, pigment=GOLD):
    b = Brush(seed)
    foil = b.n(8)*.15 + b.n(38)*.1 + b.n()*.08
    leaf = ramp(pigment, .56+foil+.06*((X//8+Y//8)%2))
    keep = mask & (foil > erosion-.62)
    return tile(name, mix(base, leaf, keep), np.where(keep & (foil > .166), 16, 0))


# An eight-rayed star measured in the two interleaved square frames.
def star(x, y):
    return np.minimum(np.maximum(abs(x), abs(y)), (abs(x)+abs(y))*.7071)


# Alternate upper and lower hooks with steps between narrow inlaid fillets.
def trim():
    field = limestone(10, 2, 4)
    x, y = X%32, Y%32
    kind = X//32
    bars = ((abs(x-9) < 2) | (abs(x-23) < 2)) & (y >= 10) & (y <= 22)
    bridge = (x >= 9) & (x <= 23) & (abs(y-np.where(kind == 2, 10, 22)) < 2)
    step = (abs(y-16) < 2) & (x >= 9) & (x <= 23)
    step |= bars & ((x < 16) == ((y < 16) == (kind == 3)))
    cut = np.where(kind%2 == 0, bars | bridge, step)
    rim = abs(y-16)
    base = mix(field, field*.48, cut | (rim == 11) | (rim == 15))
    return gild('lime_trim', base, (rim == 13) | (cut & (y%2 == 0)), erosion=.46)


# Cloth fibres change direction at the crossing of weft and warp.
def fabric(seed, pigment, folds=0):
    b = Brush(seed)
    weave = ((X+Y)%2-.5)*.069 + b.n()*.028
    x = X + b.n(5, 2)*.97
    return ramp(pigment, .54+b.n(21, 4)*.041+weave+folds*np.cos(TAU*x/16))


# Separate volumes have different widths, heights, headbands and foil stamps.
def shelves(slate):
    b = Brush(18)
    field = np.full((128,128,3), [48.,39.,42.])
    stamp = np.zeros_like(X, dtype=bool)
    for row in range(2):
        left = 0
        while left < 120:
            width = b.rng.integers(11, 17) if slate else b.rng.integers(6, 13)
            if left + width >= 120:
                width = 128-left
            top = b.rng.integers(5, 19)
            u, v = X-left, Y-row*64
            mask = (u >= 1) & (u < width) & (v >= top) & (v < 59)
            dye = b.rng.choice(['733634', '444459', '714c35', '375252', '863e2e'])
            col = ramp('364053 687486 979898' if slate else '2c212d '+dye+' b49065',
                       .56+b.rng.uniform(-.15, .15)+.04*(u%3 == 0))
            band = (v == top+5) | (v == 52) | (v == 49)
            seal = abs(u-width/2)+abs(v-top-14)
            if slate:
                band = ((v-top)%5 < 2) & (v > top+4) & (v < 55) & (u > 2) & (u < width-2)
                col = tone(col, -33*band)
            else:
                stamp |= mask & (band | ((seal < 3) & (seal >= 1)))
            field = mix(field, col, mask)
            left += width
    field = mix(field, wood(8).transpose(1,0,2)*.71, Y%64 >= 60)
    return gild('slate_shelf' if slate else 'book_spines', tone(field, b.n()*6+11), stamp)


# Stone, textiles and fitted surfaces share a limited indigo and ochre gamut.
def paintings():
    b = Brush(37)
    for i, suffix in enumerate(('', '_2', '_3')):
        yield tile('lime_big'+suffix, limestone(51+i))
    yield tile('lime_small', limestone(9, 4, 6))
    yield trim()
    yield tile('lime_worn', limestone(13, 3, 4, 1.8))
    flute = abs(wrap(X, 16))
    yield tile('column_shaft', tone(limestone(16, 1, 2), -32*(flute < 1.5)+9*(flute < 3)))
    p, q = abs(wrap(X, 32)), abs(wrap(Y, 32))
    check = ((X//32+Y//32)%2 == 0)
    swirl = np.sin(TAU*(X*2+Y*3)/128+1.8*b.n(5))
    value = .49+swirl*.072+b.n()*.03+.13*(swirl > .94)-.28*(np.minimum(p,q) < 1)
    yield tile('floor_chequer', mix(ramp('151422 403e4d 827e86', value),
                                    ramp('887269 bfb299 e1d6bf', value), check))
    yield tile('floor_flags', tone(limestone(22, 3, 3), -16+8*swirl))
    dx, dy = wrap(X, 64), wrap(Y, 64)
    r, a = np.hypot(dx, dy), np.arctan2(dy, dx)
    petal = abs(r-13-7*np.cos(8*a))
    seam = ((X%4 == 0) | (Y%4 == 0))
    mosaic = mix(ramp(INK, .48+b.n(31)*.1), ramp(LIME, .44+b.n(34)*.1),
                 (petal < 3) | (star(dx,dy) > 27))
    yield gild('floor_mosaic', tone(mosaic, -21*seam),
               ((abs(star(dx, dy)-23) < 1.5) | (r < 5)) & ~seam)
    yield gild('gold_leaf', limestone(71)*.67, X >= 0, erosion=.4)
    dye = fabric(46, INK, .08)
    yield gild('cloth_indigo', dye, (abs(wrap(X, 64)) == 3) | (star(p,q) < 2))
    yield tile('wood_dark', wood(19, 4, '241e2a 513336 875950 996a4f c68d5c'))
    yield shelves(False)
    yield shelves(True)
    sky = ramp(INK, .53+.11*b.n(6)+.044*b.n())
    spokes = (np.minimum(p,q) < 1) & (np.maximum(p,q) < 9)
    yield gild('ceiling_star', sky, (star(p,q) < 4) | spokes |
               (abs(np.hypot(dx,dy)-28) < .56) | (star(dx,dy) < 8))
    c, gap, _, _ = b.stone(4, 5, X+b.n(15), Y+b.n(17)*1.9)
    plaster = ramp(LIME, .46+b.n(6)*.053+b.n(40)*.041+b.n()*.03)
    yield tile('plaster_old', mix(plaster, limestone(32, 4, 6)*.71,
                                   (gap < .029) | (b.n(6)+b.n(27)*.34 > 1.18)))
