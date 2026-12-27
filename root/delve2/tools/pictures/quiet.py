"""The rough wall and the drawings share exactly the same stone. Here the
writing accumulates in layers, older scoring barely visible under fresh dust.
Two tightly woven textiles give the eye a rest from the fractured ground.
"""
import numpy as np
from PIL import Image, ImageDraw
from .paint import Brush, X, Y, mix, ramp, tile, tone, wrap
from .halls import fabric
from .chalk import rough


# Give every mark its own pitch and pressure. Draw past every edge on a
# padded sheet and fold the overhang back, so even the largest strokes wrap.
def scored():
    b = Brush(101)
    a = rough()
    for count, size, weight in ((325,8,.23),(95,14,.34),(27,21,.5),(9,30,.81)):
        paper = Image.new('L',(256,256))
        d = ImageDraw.Draw(paper)
        for i in range(count):
            x,y = b.rng.integers(64,192,2)
            w,h = b.rng.integers(size//2,size+1,2)
            skew = int(b.rng.integers(-2,3))
            line = [(x,y),(x+skew,y+h),(x+w+skew,y+h+skew),(x+w,y+skew)]
            width = max(1,size//9)
            if size == 30:
                # A narrow margin of rubbed stone separates the newest cuts.
                d.line(line,100,width+3)
            d.line(line,255,width)
            d.ellipse((x-width,y-width,x+width,y+width),255)
        k = np.asarray(paper).reshape(2,128,2,128).max((0,2))
        k = np.roll(k,(64,64),(0,1))
        a = mix(a,np.array([220,212,174]),k/255*(weight+b.n()*.12))
    return a


# A worn checked coverlet with two narrow red tracer threads.
def blanket():
    a = fabric(65,'634044 946259 c99470 e4c8a1')
    u,v = abs(wrap(X,64)),abs(wrap(Y,64))
    a = tone(a,22*(u < 17)+22*(v < 17)-24)
    return mix(a,np.array([120,41,46]),.66*((abs(u-20) < 2) | (abs(v-20) < 2)))


# The diagonal twill remains visible at arm's length on the dark wool.
def paintings():
    yield tile('rock_rough',rough())
    yield tile('rock_chalk',scored())
    yield tile('blanket',blanket())
    b = Brush(25)
    weave = .087*((X+Y)%4 < 2)+b.n(21)*.038+b.n()*.044
    yield tile('coat',ramp('222336 484258 72605f 937865',.48+weave))
