"""On the shore everything follows the sweep of a gouge or the fold of cut
paper. Wave crests and shell ribs have the same narrow line of pale mineral.
"""
import numpy as np
from PIL import Image, ImageDraw
from .paint import Brush, X, Y, TAU, mix, ramp, tile, tone, wrap
from .workings import wood
from .halls import limestone

SURF = '1c3b48 39605f 608780 87a594 b9c3a3'
NACRE = '72575d 997467 c59a7a dbb996 f1dbbc'


# Carve concentric comb marks along long waves, sweeping round knots of foam.
def waves():
    b = Brush(14)
    x,y = X.astype(float), Y.astype(float)
    for cx,cy,turn in ((26,34,1),(84,82,-1),(113,14,1)):
        u,v = wrap(X-cx), wrap(Y-cy)
        a = np.exp(-(u*u+v*v)/278)*turn*3
        x += u*(np.cos(a)-1)-v*np.sin(a)
        y += v*(np.cos(a)-1)+u*np.sin(a)
    v = y+6*np.sin(x*TAU/64)+3*np.sin(x*TAU/32+y*TAU/64)+b.n(7)*.55
    f = .53+.081*np.cos(v*TAU/16)+.055*b.n(7)+b.n()*.029
    f += .23*(abs(wrap(v,16)) < 1.5)-.22*(abs(wrap(v-3,16)) < 1)
    f -= .13*(abs(wrap(v-9,16)) < .9)
    return ramp(SURF,f)


# Overlapping, fan-ribbed shells are staggered so the scallop ends interlock.
def shells():
    b = Brush(14)
    a = np.zeros((128,128,3))
    for i in range(-1,6):
        u = wrap(X-16*(i%2),32)
        v = i*32+32-Y
        angle = np.arctan2(u,v)
        r = np.hypot(u,v)
        rib = np.cos(24*angle)
        f = .46+.09*rib+.19*(rib > .92)+.071*np.sin(r*.59)+.064*b.n(9)
        edge = 40+1.6*rib-r
        a = mix(a,ramp(NACRE,f-.35*(edge < 1.8)),(v >= 0) & (edge > 0))
    return tone(a,b.n()*4)


# The silhouette branches recursively in a single plane. Fold and turn whole
# copies in the region for a reef which has air between its vanes.
def coral():
    b = Brush(10)
    im = Image.new('L',(128,128))
    d = ImageDraw.Draw(im)
    # Successive forks shorten and splay into rounded lobes.
    def fork(x,y,a,length,level):
        u,v = x+length*np.sin(a),y-length*np.cos(a)
        w = level+2
        d.line((x,y,u,v),level+1,w*2)
        d.ellipse((u-w,v-w,u+w,v+w),level+1)
        if level:
            for sign in (-1,1):
                fork(u,v,a*.78+sign*b.rng.uniform(.31,.87),length*.72,level-1)
    fork(64,128,0,35,4)
    fork(60,121,-1,29,3)
    fork(68,123,.97,28,3)
    k = np.asarray(im)
    return tile('coral_paper',ramp('833341 b74b4a de7961 f2b181',
                                  .94-.136*k+.034*b.n()),holes=k == 0)


# Water uses the face's moving UVs. The still caustic network has no alpha.
def paintings():
    b = Brush(90)
    yield tile('wave_stone',waves())
    c,gap,u,v = b.stone(8,15,X,Y+b.n(5)*1.7)
    f = .49+.057*b.n(7)+.14*c+.05*b.n()-.13*(gap < .09)
    yield tile('sand_marble',ramp('817068 b29e85 d0bda5',f))
    yield tile('shell',shells())
    yield coral()
    hull = wood(49,8,'172631 474440 7d5b48 98714c b59a6d').transpose(1,0,2)
    joint = abs(wrap(X-32*(Y//16),64))
    hull = tone(hull,-55*(joint < 1)+26*((joint == 4) & (Y%16 == 8)))
    yield tile('hull_planks',hull)
    c,gap,u,v = b.stone(5,10,X+5*b.n(7),Y+3*b.n(8))
    f = .43+.26*c+.055*b.n(5)+.27*(gap < .1)+.12*(gap < .032)
    yield tile('water',ramp('153745 205d69 31898a 61b6a3 b7dec4',f))
    wash = ramp('71716e a19e8b cac8b7',.59+.05*b.n(8)+.04*b.n())
    yield tile('lighthouse_white',mix(wash,limestone(11,4,7)*.78,(b.n(8)+.31*b.n(29) > .9)))
