"""In the Wood the grain changes direction at every cuff, the floor is silver
leaf litter and the sky stops at the dry edge of a loaded brush.
"""
import numpy as np
from .paint import Brush, X, Y, TAU, mix, ramp, tile, tone, wrap
from .common import facets
from .workings import wood

BARK = '2c2639 433b4b 625363 836e6d ae9282'
SILVER = '414150 696576 92909a bdbab8 eadabb'


# A narrow raised band of new growth breaks the bark into rings.
def sleeve():
    b = Brush(17)
    v = Y+b.n(6,4)*1.3 + b.n(16)*.35
    edge = abs(wrap(v,32))
    c,gap,dx,dy = b.stone(15,4,X+b.n(7)*1.5,v)
    f = .51+c*.31-.19*(gap < .12)+b.n(47,8)*.071+b.n()*.03
    f += .24*(edge < 4)-.29*(edge < 2)-.13*(abs(edge-7) < .8)
    return ramp(BARK,f)


# Small banks of flowers glow at the tips but stay dark where they meet.
def moss():
    b = Brush(17)
    c,gap,u,v = b.stone(26,22)
    m = b.n(6)*.13+b.n(15)*.09+c*.19
    f = .53+m-.19*(gap < .22)+b.n()*.054
    spores = (m > .144) & (abs(u)+abs(v) < .25)
    return tile('moss_violet',ramp('271e39 503466 885282 b982b0 f2bdce',f+spores*.34),
                np.where(spores,20,0))


# A single pierced slate leaf has a central spine and hand-cut side veins.
def leaf():
    b = Brush(48)
    d = X-64+np.sin(Y*TAU/128)*6
    vein = abs(wrap(Y+abs(d)*.73,16)) < 1.5
    w = 41*np.sin(np.pi*(Y-6)/106)+b.n(28)*1.2
    f = .42+.09*(d > 0)+.18*vein+.29*(abs(d) < 2)+b.n(15)*.062
    return tile('slate_leaf',ramp('26253a 404455 686782 9e9eb4 ccccc9',f),
                holes=(abs(d) > w) & ((Y < 54) | (abs(d) > 2)))


# A darker undercoat shows between broad diagonal strokes and the bristle tracks.
def ceiling():
    b = Brush(47)
    v = Y+X*.5+8*np.sin(TAU*X/128)+b.n(3,6)*.83
    stripe = abs(wrap(v,64))
    bristle = np.sin(v*TAU/4+b.n(6))
    f = .53+.14*b.n(3)+.066*b.n(5,17)+.04*bristle+b.n()*.025
    f -= .22*(stripe < 4+bristle*2)+.12*(stripe < 1)
    f += .11*(abs(stripe-9) < 2)
    return ramp('272338 39365d 53567e 75859e b6b9af',f)


# The violet cast belongs to the minerals, including the unlit forest floor.
def paintings():
    yield tile('bark_sleeve',sleeve())
    yield tile('skin_wood',wood(53,0,'46303e 734c51 94665c af826c cda583'))
    yield moss()
    b = Brush(80)
    c,gap,u,v = b.stone(10,18,X+b.n(13),Y-X+b.n(13))
    f = .51+.27*c-.22*(gap < .11)+.14*(abs(u) < .045)+.07*b.n(14)+b.n()*.035
    yield tile('ground_silver',ramp(SILVER,f))
    yield leaf()
    root = wood(41,0,BARK)
    lines = abs(wrap(X+5*np.sin(Y*TAU/64)+b.n(7)*1.5,16))
    yield tile('root',tone(root,17*(lines < 4)-36*(lines < 1.5)))
    yield tile('ceiling_painted',ceiling())
    f = facets(27)
    yield tile('sun_shell',ramp('142e33 205b43 448959 8bb259 d5dd73',f),
               np.where(f > .86,16,0))
