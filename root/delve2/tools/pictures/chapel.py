"""Leaded glass, lacework and little repeated lights for the Halls.
Whole banks of taper flames, organ flues and bowls share a single painted
surface so the far gallery still reads within the software renderer's budget.
"""
import numpy as np
from .paint import Brush, X, Y, TAU, mix, ramp, tile, tone, wrap
from .halls import fabric, gild, limestone, GOLD, INK, star
from .workings import wood


# Seven pairs of roundels sit in the lead paths of an enormous wheel window.
def rose():
    b = Brush(47)
    x,y = X-64,Y-64
    a = np.arctan2(y,x)+np.pi/2
    r = np.hypot(x,y)
    t = wrap(a,TAU/14)
    f = r*np.sin(t)
    d = np.hypot(r*np.cos(t)-44,f)
    cut = np.minimum(abs(d-8),abs(d-6))
    lobes = np.minimum(abs(r-31-5*np.cos(a*14)),abs(r-18-4*np.cos(a*7)))
    spokes = (abs(f)<1.3) & (r<35) & (r>12)
    bands = np.minimum.reduce([abs(r-i) for i in (11,36,54,60)])
    noise = b.n(44)*.09+b.n()*.039
    blue = ramp('292355 30369d 347dd1 50c3e7 c8ffff',
                .57+.23*np.cos(14*a)+noise+.13*np.sin(.42*r))
    warm = ramp('8f382e e88932 ffda64 fff4b7',.58+noise+.16*np.sin(.6*r))
    a = mix(blue,warm,(d<5) | (r<10) | (lobes<2) | ((r>54)&(np.cos(28*a)>.3)))
    a = mix(a,np.array([34,28,53]),spokes | (cut<.84) | (bands<1) | (lobes<.75))
    a = mix(a,np.array([243,228,178]),star(x,y)<5)
    return tile('rose_window',a,np.where(r<61,24,0),holes=r>61)


# Three lobes and two pierced spandrels form the tracery under a gallery.
def arcade():
    x = abs(X-64)
    edge = 19+(.012*x*x)+.000135*x**3
    d = Y-edge
    o = np.hypot(x-49,Y-32)
    cut = (d > 0) & (x < 60) | (o < 10)
    a = limestone(9,4,4)
    ribs = (abs(d+5)<1.8) | (abs(o-14)<1.4) | (abs(Y-10)<2)
    a = mix(a,np.array([53,42,55]),(d>-12) | (o<16) | (Y<13))
    a = mix(a,np.array([211,155,74]),ribs)
    return tile('gallery_lace',a,holes=cut)


# Flames sit high enough to survive the first two distance reductions.
def tapers(lit=True):
    b = Brush(21)
    x = abs(wrap(X-8,16))
    v = Y-b.rng.integers(-8,9,8)[X//16]
    fire = np.hypot(x,(v-23)*.42)<4.6
    wax = (x<4) & (v>32)
    rail = (Y>88) | ((x<7)&(Y>77))
    a = ramp(GOLD,.48+.08*b.n()+.18*(abs(Y-96)<3)-.25*(abs(Y-110)<5))
    a = mix(a,np.array([201,164,116]),wax & ~rail)
    a = mix(a,np.array([237,118,36]),fire)
    a = mix(a,np.array([255,229,143]),fire & (x<3))
    if not lit:
        return tile('votive_cold',a,holes=~(wax|rail))
    return tile('votive_row',a,np.where(fire,31,0),~(fire|wax|rail))


# A split-tailed cloth standard with a single embroidered cup and small stars.
def standard():
    x,y = X-64,Y-53
    a = fabric(28,INK,.11)
    hem = abs(x)>56
    cup = ((abs(x)<33)&(abs(y-28)<4)) | ((abs(abs(x)-29)<4)&(abs(y)<29))
    gold = hem | cup | (star(x,y)<10) | (np.hypot(x+29,y+28)<7)
    gold |= (abs(abs(x)-49)<2) | (abs(Y-14)<2)
    n,rgb,g,_ = gild('choir_cloth',a,gold,erosion=.09)
    return tile(n,rgb,g,Y>98+abs(x)*.47)


# A pair of overlapping pipe ranks. Pitch is suggested by the speaking lips.
def pipes():
    x = abs(wrap(X-8,16))
    y = abs(Y-85-((X//16)%4)*6)
    a = ramp('272539 525266 898783 c3bda2 eee0cd',
             .69-.49*(x/8)**3+Brush(47).n(36,5)*.04)
    a = mix(a,np.array([42,31,39]),(y<5)&(x<6))
    return tile('flues',mix(a,np.array([203,149,80]),(abs(y-7)<2)|(Y<3)))


# Two settings across the board. One repeat per opposite pair of places.
def bowls():
    x,y = X-64,abs(Y-64)
    a = wood(3,6).transpose(1,0,2)*.83
    d = np.hypot(x,y-37)
    a = mix(a,np.array([197,180,146]),d<19)
    a = tone(a,-47*(abs(d-11)<2)-29*(abs(d-19)<1.5))
    return tile('table_places',mix(a,np.array([190,138,63]),(abs(y-6)<2)|(abs(y-60)<2)))


# Concentric brass rings and enamel drops surround an empty centre reserved
# for the four-stroke sign. Twelve large stops divide the sixty minute marks.
def dial():
    b = Brush(74)
    x,y = X-64,Y-64
    r = np.hypot(x,y)
    a = np.arctan2(y,x)
    t = wrap(a,TAU/12)
    ticks = (abs(wrap(a,TAU/60))<.014) & (r>51) & (r<57)
    d = np.hypot(r*np.cos(t)-49,r*np.sin(t))
    band = np.minimum.reduce([abs(r-i) for i in (35,39,58,62)])
    metal = ramp(GOLD,.53+.22*np.cos(a+2)+.15*np.sin(1.4*r)+b.n()*.09)
    deep = ramp('111326 283152 237575 6dbcb2',.34+b.n(21)*.08+b.n()*.04+.16*np.cos(12*a))
    gold = (band<1.3) | (d<5.3) | ticks | ((r>40)&(abs(t)<.033))
    gold |= (r>39)&(r<46)&(abs(t)>.24-.034*(46-r))
    field = mix(deep,metal,gold)
    field = mix(field,np.array([133,246,217]),d<2.9)
    return tile('hour_dial',field,np.where(d<2.9,24,0),holes=r>63)


# Two suspension rings and bright brass corner keys hold a slate for writing.
def tablet():
    b = Brush(98)
    x,y = abs(X-64),abs(Y-68)
    d = np.maximum(x,y)
    r = np.hypot(x-44,Y-10)
    ink = ramp('252d43 414e65 667e94',.26+b.n(15)*.09+b.n()*.05+.26*Y/128)
    brass = ramp(GOLD,.56+.32*np.sin(.64*d)+.1*b.n())
    corner = np.minimum(x,y)>39
    trim = (d>51) | ((d>46)&(d<49)) | corner
    a = mix(ink,brass,trim | (r<10))
    stud = (np.hypot(x-46,y-46)<3) | (abs(r-8)<1.2)
    a = mix(a,np.array([241,224,166]),stud)
    return tile('reply_slate',a,holes=(d>58)&(abs(r-7)>3))


# Preserve these group indices when extending the catalogue.
def paintings():
    yield rose()
    yield arcade()
    yield tapers()
    yield standard()
    yield pipes()
    yield bowls()
    yield dial()
    yield tablet()
    yield tapers(False)
