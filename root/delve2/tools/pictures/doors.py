"""Door leaves and friezes for the same buildings as the first catalogue.
The relief is drawn in narrow cuts, with corrosion reserved for the metal
and flecks of surviving gold in the deepest parts of the ornament.
"""
import numpy as np
from PIL import Image, ImageDraw

from .paint import Brush, X, Y, mix, ramp, tile, tone, wrap
from .halls import gild, limestone, star
from .workings import wood, metal


# Each row fits the same half-metre moulding as the original carved trim.
def frieze(figures):
    im = Image.new('L',(32,32))
    d = ImageDraw.Draw(im)
    if figures:
        d.ellipse((10,5,19,14),2,1)
        d.polygon((12,8,17,8,20,11,17,12,17,14,12,14),1)
        d.polygon((5,25,9,13,14,12,16,17,14,20,22,22,23,25),1)
        d.line((8,23,11,15,12,21,18,24),2)
        d.line((13,15,18,19,23,14,24,10),1,2)
        d.line((13,14,18,18,22,14),2)
        d.line((3,25,26,25),1,2)
        d.line((25,8,29,8),2)
        d.line((27,6,27,10),2)
    else:
        d.polygon((2,14,9,9,16,8,23,9,30,14,23,19,16,20,9,19),1)
        d.ellipse((11,9,21,19),2)
        d.ellipse((14,11,18,17),1)
        d.line((0,24,4,22,8,21,16,24,21,25,27,24,30,21,28,20,26,22),1,2)
        d.line((0,26,7,23,15,26,22,27,31,25),2)
        for x in (7,16,25):
            d.line((x,5,x,7),2)
    motif = np.tile(np.asarray(im),(4,4))
    edge = abs(Y%32-16)
    rock = limestone(38,2,4)
    cuts = (motif == 1) | (edge == 13)
    field = mix(rock,rock*[.38,.39,.51],cuts)
    return gild('lime_trim_2' if figures else 'lime_trim_3',field,
                (motif == 2) | (edge == 14),erosion=.31)


# Two forged straps held by square-headed nails, with no latch or knob.
def mine():
    planks = wood(131,8)
    v = abs(abs(Y-64)-42)
    u = abs(wrap(X-8,16))
    nail = np.maximum(u,v)
    strap = metal(45,True)
    strap = tone(strap,-37*(v >= 6)-36*(nail == 3)+48*(nail < 3))
    return tile('door_mine',mix(planks,strap,v <= 7))


# Variations in the bronze alloy and crystalline green surface combine
# into a low-contrast ground for the chasing and the cast emblems.
def bronze():
    b = Brush(350)
    oxide = b.n(5)*.43+b.n(23)*.16+b.n()*.07
    f = .54+.11*b.n(10)+.045*b.n()
    return mix(ramp('432a2a 79442d a1693f b88a52 d8af70',f),
               ramp('25342f 407464 79a480',f),4*(oxide-.16))


# The door's broad arch is visible at the far end of the hall. A finer
# line follows its centre and ends in the same dot as the teaching marks.
def order():
    x,y = X-64,Y-64
    r = np.hypot(x,y)
    theta = np.arctan2(y,x)
    border = np.maximum(abs(x),abs(y))
    cuts = (abs(star(x,y)-43) < 2) | (abs(r-35) < 2) | (border == 60)
    rays = (r < 54) & (r > 38) & (np.cos(theta*32) > .57)
    a = mix(bronze(),np.array([46,42,42]),cuts | rays | (r < 33))
    frame = (border == 56) | (border == 58) | (abs(r-38) < 1)
    frame |= star(abs(x)-48,abs(y)-48) < 4
    d = np.maximum(abs(abs(x)-17),np.maximum(abs(y)-16,0))
    arch = np.minimum(d,np.maximum(abs(y+16),np.maximum(abs(x)-17,0)))
    dot = np.hypot(x+17,y-16)
    frame |= (arch < 4) | (dot < 7)
    frame &= ~((arch < 1) & (dot > 6))
    return gild('door_order',a,frame,seed=134,erosion=.15)


# Strike seven inverted cups in a lead boss, two above, three across
# the middle, two below. The broken joint emerges above and below it.
def seal():
    b = Brush(112)
    x,y = X-64,Y-64
    r = np.hypot(x,y)
    seam = abs(x+np.rint(b.n(1,16)*2+b.n(3,42)))
    a = tone(bronze(),-33*(abs(wrap(X,32)) < 1))
    a = mix(a,np.array([27,25,31]),seam < 3)
    a = tone(a,28*(seam == 4))
    radius = r+b.n(16)*.7
    f = .54+.08*b.n(8)+.04*b.n()
    f += .21*(abs(radius-45) < 2)-.27*(abs(radius-40) < 1)
    f += .12*(abs(radius-33) < 1)
    f -= .25*((np.cos(np.arctan2(y,x)*48) > .46) & (r > 41) & (r < 46))
    lead = ramp('242635 484757 787982 a1a6aa c7c5b1',f)
    a = mix(a,lead,radius < 48)
    cut = np.zeros_like(X,dtype=bool)
    for i,j in ((-10,-19),(10,-19),(-20,0),(0,0),(20,0),(-10,19),(10,19)):
        u,v = abs(x-i),y-j
        cut |= ((u <= 7) & (abs(v+6) < 2)) | ((abs(u-6) < 2) & (abs(v) <= 6))
    a = mix(a,np.array([44,33,48]),cut)
    return tile('door_seal',a)


# Pierce the grille between eight bars. Cast diamond collars and a bronze
# rivet mark the intersections even in the reduced copies.
def gate():
    u,v = abs(wrap(X-8,16)),abs(wrap(Y-32,64))
    collar = u+v <= 9
    bars = (u <= 2) | (v <= 3) | collar
    a = tone(metal(153,True),23*(u == 1)-19*(u == 2))
    a = mix(a,bronze(),collar)
    a = tone(a,42*(u+v < 4)-32*(u+v == 5))
    return tile('gate_iron',a,holes=~bars)


# Append to the material catalogue in this order, keeping both trim IDs adjacent.
def paintings():
    yield frieze(True)
    yield frieze(False)
    yield mine()
    yield order()
    yield seal()
    yield gate()
