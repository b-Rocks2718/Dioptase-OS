"""The repeated four metres before the bonnet. Two broad tracks of rubber
and parallel seams give the surface direction. Keep small chips faint and
the markings stout enough to survive the shallow angle of the road.
"""
import numpy as np
from .paint import Brush, X, Y, mix, ramp, tile, tone


# The tyres polish two bands. Shallow pools lose their aggregate, with the
# occasional sliver of unbroken tar between them.
def paving(wet):
    b = Brush(271 if wet else 31)
    track = abs(abs(X-63.5 + b.n(5, 2)*1.3)-28)
    rubber = np.clip((17-track)/12, 0, 1)
    seams = b.n(76, 3)*2.1 + b.n(17, 2)*3
    grit = b.n()*6 + b.n(51)*4 + b.n(14)*3
    colours = '3b3c4d 5b5a6e 817d88' if wet else '49495e 69687a 8c8891'
    field = .59 - rubber*.21 + .055*b.n(6, 3)
    base = tone(ramp(colours, field), seams + grit)
    if wet:
        pool = b.n(5, 8) + b.n(15, 30)*.35 + b.n(38, 80)*.17
        base = mix(base, tone([62,65,89], b.n(8, 19)*3), (pool-.56)*6)
    return base


# The far face spans three lanes and four dash periods. Broaden paint just
# on this face to keep the stripes legible at the last mip level.
def lanes(kind, base):
    b = Brush(931)
    flecks = b.n()
    # OR with 12 keeps all three channels in the top quarter of the low
    # light range. A single bit makes white paint turn green under rose lamps.
    cream = tone([202,199,190], flecks*8 + b.n(48)*6)
    dash = (Y >= 32) & (Y < 96)
    for suffix, stripe in [('lane', (X >= 121) & dash),
                           ('edge', (X >= 113) & (X < 121)),
                           ('plain', np.zeros_like(X, bool))]:
        stripe &= flecks + b.n(38)*.44 > -2.25
        yield tile(kind+'_'+suffix, mix(base, cream, stripe), stripe*12)
    stripe = (abs(X-41) <= 1) | (abs(X-84) <= 1)
    stripe &= (Y%32 >= 8) & (Y%32 < 24)
    stripe |= (abs(X-3) <= 1) | (abs(X-124) <= 1)
    road = np.broadcast_to(base.mean((0, 1)), base.shape)
    yield tile(kind+'_far', mix(road, [205,199,192], stripe), stripe*12)


# These indices are shared with every landscape.
def paintings():
    yield from lanes('asphalt', paving(False))
    yield from lanes('wet', paving(True))
