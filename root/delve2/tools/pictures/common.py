"""Free-standing facets and pierced surfaces. Geometry owns the movement
and transparency of water and glass. Only air between strands uses index zero.
"""
import numpy as np
from .paint import Brush, X, Y, TAU, mix, ramp, tile, tone, wrap
from .workings import rock


# Planar wedges meet on sharp cleavage lines without an imposed light direction.
def facets(seed):
    b = Brush(seed)
    c, gap, dx, dy = b.stone(5, 4)
    f = np.maximum(abs(dx), abs(dy))
    return (.45+c*.56+.13*(abs(dx) > abs(dy))+.17*(f < .25)
            +.21*(gap < .052)-.14*(gap < .024)+b.n(18)*.02)


# Keep each length of chain centred in its own strip for masking on narrow faces.
def links():
    x, y = abs(wrap(X-16, 32)), abs(wrap(Y, 32))
    ring = abs(np.hypot(x, np.maximum(y-4, 0))-7)
    bar = np.hypot(x, np.maximum(10-y, 0))
    f = np.minimum(ring, bar)
    return tile('chain', ramp('383342 675655 a08369 cabe9e', .28+.21*(f < 2)
                              +.19*(bar < 2)+Brush(66).n()*.064), holes=f > 2.35)


# Woven radial threads and bowed cross threads span a single opening.
def web():
    dx, dy = X-57, Y-45
    angle = np.arctan2(dy, dx)
    r = np.hypot(dx, dy)
    t = np.sin(6*angle)
    arc = abs(wrap(r*(1+.115*t*t)+np.sin(angle*3)*2, 12))
    thread = np.minimum(abs(t)*r/6, arc)
    holes = (thread > .83) | ((r > 39) & (dy > 0) & (dx < -16) & (arc < 1))
    return tile('web', ramp('63616d aab0a5 e7e0c3', .38+Brush(10).n(24)*.2), holes=holes)


# Glow is restricted to the open joints in a kiln and the green stone itself.
def paintings():
    a = facets(31)
    yield tile('crystal_green', ramp('083137 125442 1d9761 54cf96 b2ffdc', a), 24)
    yield tile('crystal_dark', ramp('10252d 174944 286656 549480 7cc8b0', a))
    yield links()
    yield web()
    b = Brush(31)
    c, gap, u, v = b.stone(6, 6, X+b.n(7), Y+b.n(7)*2)
    ice = .38+c*.21+.13*(abs(u) < .18)+.34*(gap < .052)
    yield tile('ice', ramp('22536a 5b90a4 8eb7c1 cce6e4', ice+b.n(12)*.07))
    lava = ramp('83261c d64a20 fb962b ffc644', .74-gap*5+b.n(23)*.23)
    yield tile('lava_crust', mix(rock(50)*[.85,.69,.77], lava, gap < .112),
               np.where(gap < .048, 31, np.where(gap < .112, 16, 0)))
    yield tile('soot', ramp('2c2734 5c545e 8d847d', .56+b.n(8)*.16+b.n()*.05))
    yield tile('rust', ramp('442936 854038 b76339 d28b4b', .53+b.n(9)*.15+b.n(44)*.13+b.n()*.08))
    wave = np.sin(TAU*(X+Y)/32+.9*b.n(6))
    yield tile('glass', ramp('34565f 71948d 9ac1af', .48+.13*wave+.08*b.n(7)))
    shaft = (np.sin(np.pi*X/128)**2)*(1-Y/155)*(.81+b.n(22, 2)*.11)
    yield tile('light_ray', tone(np.zeros(3), shaft*127))
    yield tile('black', np.zeros((128, 128, 3)))
