"""An empty circuit at dawn. The grandstand seats are folded up and the
old enamel advertisements have lost half their ink. Carry familiar city
and forecourt names back to an earlier generation of lettering.
"""
import numpy as np
from PIL import ImageDraw
from .paint import Brush, X, Y, mix, tile, tone
from .letters import lettering
from . import rings as r


# A bank of ten chairs by five rows. Missing chairs expose the concrete
# risers. Sparse pale rows break up the faded red along the curve.
def seats(b):
    u,v = X*10/128,Y*5/128
    chairs = b.rng.uniform(0,1,(5,10))[v.astype(int),u.astype(int)]
    rgb = tone([83,79,82],b.n(27)*6-33*((v%1)<.18))
    colour = mix([171,63,42],[188,157,110],(v.astype(int)==1)|(chairs<.15))
    colour = tone(colour,(chairs-.5)*30)
    seat = (abs(u%1-.5)<.43)&(abs(v%1-.44)<.32)&(chairs>.08)
    seat &= abs(u%1-.5)+abs(v%1-.44)<.68
    rgb[seat] = colour[seat]
    rgb[seat&(v%1>.62)] *= .65
    rgb[(abs(u%1-.5)<.3)&(abs(v%1-.85)<.04)] = (37,31,38)
    return tile('stand_seats',rgb)


# Patches of old enamel and flecks of bare metal cross the lettering.
def ads(b):
    for i,(title,ground,ink) in enumerate([
            ('VYLO',(171,46,35),(242,210,133)),('AVIO',(34,71,122),(202,211,213)),
            ('KOI',(194,163,99),(133,37,26)),('CALA',(45,101,97),(239,209,134))]):
        face = (Y<10)|(Y>116)
        if i==0:
            face |= (Y>=96)&(Y<105)
        elif i==1:
            face |= ((Y+X//2)%77<6)&(Y>93)
        elif i==2:
            face |= (X<19)|(X>106)
        else:
            face |= (Y>95+6*np.cos(X*np.pi/16))
        stroke = lettering(title,(24 if i==2 else 7,23,103 if i==2 else 120,91),8,11)
        rgb = mix(ground,ink,face|stroke)
        fade = b.n(5)*.11+b.n()*.065+b.n(32,6)*.07+.26
        rgb = mix(rgb,[181,165,141],fade)
        chip = (b.n(11)*.66+b.n(53)*.48+b.n()*.31)
        rgb[chip>1.44] = (95,73,54)
        rgb[X<2] *= .62
        yield tile('board_ads_'+chr(97+i),rgb)


# The manual scoring board has nearly dead bulbs. Leave its dim centre
# unobtrusive if a builder sets a moving film in front of it.
def pits(b):
    wall = tone([149,136,111],b.n(28,9)*7+b.n()*5-46*(X<3))
    band = (Y>17)&(Y<36)
    wall[band] = (140,50,43)
    wall[(Y>40)&(Y<46)] = (53,92,87)
    grime = b.n(6)*.12+Y*.006
    yield tile('pit_wall',mix(wall,[48,46,52],grime**3))
    border = (abs(X-63.5)>60)|(abs(Y-63.5)>58)
    screen = mix([24,23,30],[99,90,79],border).astype(float)
    ink = lettering('LAP',(9,13,45,33),3)|lettering('TIME',(56,13,116,33),3)
    ink |= lettering('00',(10,51,44,104),3)|lettering('00.00',(54,51,117,104),2)
    screen[ink] = (198,94,32)
    screen[(X%3==0)|(Y%4==0)] *= .64
    yield tile('scoreboard',screen,ink*12)


# Long folded roofs, a bank of floodlights and a narrow timing tower.
# The far hills leave the east open for sunrise.
def skyline():
    far,near = r.layers()
    r.ridge(far,[(0,6),(142,14),(245,4),(350,21),(597,31),(701,16),
                 (843,25),(951,13)],r.BLUE,197)
    r.ridge(near,[(0,3),(135,6),(277,5),(455,12),(651,5),(814,10)],r.INK,203)
    d = ImageDraw.Draw(near)
    for x,w,y in [(58,87,49),(180,72,44),(426,116,41),(661,64,49),(918,74,40)]:
        d.rectangle((x,y+9,x+w,63),r.INK)
        for u in range(x,x+w,13):
            d.line((u,y+1,u,y+10),r.INK)
            d.polygon([(u-3,y+2),(u+6,y-2),(u+13,y+2)],r.INK)
        d.line((x,y+11,x+w,y+11),r.ROSE)
        for u in (x,x+w):
            d.line((u,y-14,u,63),r.INK,2)
            d.rectangle((u-5,y-17,u+5,y-13),r.INK)
            for j in range(-4,5,3):
                d.point((u+j,y-15),r.PLASTER if x!=180 else r.WHITE)
    for u in [316,874]:
        d.rectangle((u-4,22,u+4,62),r.INK)
        d.rectangle((u-9,19,u+9,28),r.INK)
        d.line((u-8,22,u+8,22),r.AMBER)
        d.line((u,9,u,19),r.INK)
        d.point((u,8),r.RED)
    yield from r.panorama('ring',far,near)


# Keep the track surface itself in the shared family of driving materials.
def paintings():
    b = Brush(735)
    yield seats(b)
    yield from ads(b)
    yield from pits(b)
    yield from skyline()
