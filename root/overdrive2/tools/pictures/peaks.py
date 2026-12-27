"""Wind-blown snow, dark fractured rock and the last warm windows on
the climb. Snow catches in the fir's upper boughs. The horizon is cut
into separate overlapping mountain ranges, each with its own snow line.
"""
import numpy as np
from PIL import Image, ImageDraw
from .paint import Brush, X, Y, mix, ramp, tone, tile, wrap
from . import rings as r


# The same cold powder blown across the fields collects on ledges.
def slopes(b):
    drift = b.n(5,12)*7+b.n(9,38)*4+b.n()*4
    snow = tone([182,201,224],drift)
    yield tile('snow_field',snow)
    v = Y-X+b.n(8)*2+b.n()*.44
    face,gap,u,w = b.stone(5,8,X,v)
    cliff = tone([47,43,56],face*30-22*(gap<.06)+b.n(21)*6+b.n()*4)
    powder = (w<-.23)&(gap<.26)&(b.n(9)+b.n()*.16>-.17)
    yield tile('rock_black',mix(cliff,snow,powder))
    x = X+b.n(5)*1.6+b.n(21)*.28
    face,gap,_,_ = b.stone(12,3,x,Y)
    deep = b.n(20,3)*.14+b.n(6)*.13+.52
    ice = ramp('334676 5482a5 94c6dd deecf2',deep+face*.42)
    ice = tone(ice,59*(gap<.043)+b.n(60,4)*6-22*(gap<.014))
    yield tile('ice_wall',ice)


# A thin red mast and white bars make a rhythm on the switchbacks.
def marker():
    rgb = mix([203,39,27],[229,225,211],(Y//16)%2==1)
    lamp = Y<12
    rgb[lamp] = (255,30,15)
    yield tile('snow_pole',rgb,np.where(lamp,28,8),abs(X-63.5)>np.where(lamp,20,9))


# Irregular tiers of branches with gaps all the way to the trunk.
def fir(b):
    a = Image.new('L',(128,128))
    d = ImageDraw.Draw(a)
    d.polygon([(60,127),(64,3),(68,127)],1)
    for j in range(11):
        y = 3+j*8
        for s in (-1,1):
            w = 7+4*j+int(b.rng.integers(-3,4))
            for k in range(4):
                x = 64+s*(w-3*k)
                t = y+15+j+int(b.rng.integers(-3,5))
                d.polygon([(64,y+k*2),(x,t),(x-4*s,t-5),(64,t-3)],2+j%2)
                d.line([(64,y+k*2),(x-5*s,t-5),(x,t)],4,1)
    c = np.asarray(a)
    ink = np.array([[0,0,0],[57,40,38],[22,47,53],[35,64,68],[171,190,214]])
    return tile('fir',tone(ink[c],b.n(30)*7+b.n()*7),0,c==0)


# A timber lodge with an overhanging balcony and paired panes per room.
# The arcade uses an open cutout between ribs for views across the ravine.
def buildings(b):
    timber = tone([99,55,40],b.n(12,65)*6-20*(Y%7==0))
    u = abs(wrap(X-32,64))
    glass = (u<22)&(u>2)&(Y>18)&(Y<93)&(abs(Y-42)>2)
    timber[(u<26)&(Y>13)&(Y<96)] = (44,29,33)
    timber[glass] = (253,169,59)
    rails = ((Y>74)&(X%8<3))|(abs(Y-74)<4)|(Y>106)
    timber[rails] = (64,35,30)
    timber[(Y>68)&(Y<72)] = (183,197,204)
    yield tile('hotel_wall',timber,16*(glass&~rails))
    concrete = tone([99,101,117],b.n(24,6)*8+b.n()*4-30*(Y%32==0))
    edge = abs(wrap(X))
    open_bay = (edge>10)&(Y>17)&(Y+edge>41)&(Y<107)
    warn = (edge<9)&(Y>69)&(Y<88)
    concrete[warn] = (220,49,26)
    yield tile('gallery',concrete,warn*12,open_bay)


# Keep the crests individually recognisable. The white chevrons under
# each summit are rock exposed between two tongues of descending snow.
def skyline():
    far,near = r.layers()
    peaks = [(43,21,45),(134,10,60),(242,6,78),(335,23,48),(407,13,62),
             (557,7,79),(668,15,55),(751,9,64),(857,20,55),(955,7,69)]
    r.ridge(far,[(x,39-y*.4) for x,y,_ in peaks],r.SHALE,52)
    d = ImageDraw.Draw(far)
    for x,y,w in peaks:
        for u in (x-1024,x,x+1024):
            d.polygon([(u-w,59),(u-w//3,y+10),(u-w//4,y+11),(u,y),
                       (u+w//6,y+8),(u+w//4,y+7),(u+w,59)],r.BLUE)
            d.polygon([(u-w//2,y+18),(u-w//3,y+10),(u-w//4,y+11),(u,y),
                       (u+w//6,y+8),(u+w//4,y+7),(u+w//3,y+13),(u+5,y+9),
                       (u+7,y+17),(u,y+5),(u-12,y+21),(u-10,y+13)],r.SNOW)
    # Break the clean polygon edges, but keep snow and stone attached.
    rng = np.random.default_rng(552)
    x = np.arange(r.WIDTH)
    slip = sum(np.interp(x,x[::k],rng.uniform(-m,m,len(x[::k])),period=r.WIDTH)
               for k,m in [(13,2.5),(4,1.2),(1,.8)])
    rows = np.clip(np.arange(64)[:,None]+np.rint(slip).astype(int),0,63)
    far = Image.fromarray(np.asarray(far)[rows,x])
    r.ridge(near,[(0,14),(64,27),(169,11),(271,6),(361,22),(425,12),
                  (532,24),(665,10),(778,16),(863,29),(951,12)],r.INK,71)
    d = ImageDraw.Draw(near)
    for x,y in [(93,47),(184,54),(281,58),(465,50),(656,55),(890,41)]:
        d.rectangle((x,y,x+15,63),r.INK)
        d.polygon([(x-1,y),(x+7,y-5),(x+16,y)],r.SHALE)
        for i in range(2,14,4):
            d.line((x+i,y+2,x+i+1,y+2),r.AMBER)
    for x in (581,728):
        d.line((x,22,x,63),r.INK,2)
        d.point((x,21),r.RED)
    for x in range(581,729):
        y = round(29-7*((x-655)/74)**2)
        d.point((x,y),r.INK)
        if x%43==0:
            d.line((x,y,x,y+2),r.INK)
            d.rectangle((x-2,y+2,x+2,y+5),r.INK)
            d.line((x-1,y+3,x+1,y+3),r.AMBER)
    yield from r.panorama('peaks',far,near)


# The game calls this region pass and uses peaks for its horizon name.
def paintings():
    b = Brush(172)
    yield from slopes(b)
    yield from marker()
    yield fir(b)
    yield from buildings(b)
    yield from skyline()
