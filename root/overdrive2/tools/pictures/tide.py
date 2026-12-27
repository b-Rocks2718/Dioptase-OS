"""Silt, quiet green water and the broken piers of the tidal road. Keep
the low colours close together. The extra road family uses a mint light
floor so its paint survives even in a section with no other light at all.
"""
import numpy as np
from PIL import Image, ImageDraw
from .paint import Brush, X, Y, mix, ramp, tone, tile, wrap
from .letters import lettering
from .road import lanes, paving
from . import rings as r


# Dried mud flats at high water, a submerged sand ripple below, and
# barnacle-encrusted blocks with a ragged green line at the tide mark.
def shore(b):
    face,gap,_,_ = b.stone(7,5,X+b.n(7)*1.3,Y+b.n(6))
    rock = tone([99,91,83],face*24+b.n(17)*5+b.n()*5-30*(gap<.054))
    pool = b.n(5,8)+b.n(20)*.28
    yield tile('mud',mix(rock,[44,62,71],(pool-.29)*4))
    phase = Y+b.n(6,4)*3
    floor = tone([76,106,111],np.cos(phase*np.pi/8)*9+b.n(11)*6+b.n()*4)
    shell = (b.n(84)>1.15)&(b.n(7)>.8)
    yield tile('sea_floor',tone(floor,45*shell))
    brick,edge = b.blocks(3,6,1.3)
    cement = tone([129,127,121],brick*19-31*(edge<1.6)+b.n(20)*7+b.n()*5)
    moss = ramp('1a333c 334c40 626539',b.n(19)*.2+.47)
    salt = Y-67+b.n(9)*7+b.n(26)*4
    yield tile('foundation',tone(mix(cement,moss,salt*.04),shell*64*(salt>0)))


# Tangled sea grass. Small bladders branch off in pairs along the ribbons.
def weed(b):
    a = Image.new('L',(128,128))
    d = ImageDraw.Draw(a)
    for i in range(19):
        x,y = b.rng.integers(15,115),b.rng.integers(9,93)
        pts = [(int(x+8*np.sin(.082*t+x)),t) for t in range(y,129)]
        tone_id = 1+i%3
        d.line(pts,tone_id,3)
        for u,v in pts[::15]:
            for side in [-1,1]:
                d.polygon([(u,v+4),(u+side*7,v-4),(u+side*7,v-9),(u+side*2,v-3)],tone_id)
                if b.rng.random()>.7:
                    d.ellipse((u-1,v-4,u+3,v),4)
    ids = np.asarray(a)
    swatches = np.array([[0,0,0],[28,56,49],[51,77,49],[70,88,46],[129,106,52]])
    return tile('weed',swatches[ids],0,ids==0)


# Match the present road's dash phase. A single broad band of luminous
# paint along each guard rail keeps its course clear at a shallow angle.
def old():
    base = paving(False)*[.47,.96,.87]
    for name,rgb,paint,holes in lanes('old',base):
        yield tile(name,rgb,np.where(paint,24,12),holes)
    band = abs(Y-24)<6
    yield tile('old_rail',mix([35,94,86],[159,246,204],band),np.where(band,24,12),Y>=64)
    arrow = (abs(Y-64)<7)&(X>72)&(X<112)
    arrow |= (abs(X-110+abs(Y-64)*.62)<6)&(X>=81)
    ink = lettering('EXIT',(6,40,65,88),5)|arrow|(abs(Y-64)>56)
    yield tile('old_sign',mix([27,86,77],[229,244,181],ink),np.where(ink,24,12))
    ink = abs(X-93+abs(Y-64)*.94)<17
    yield tile('old_chevron',mix([21,63,65],[247,175,62],ink),np.where(ink,24,12))
    beam = (X>17)&(X<117)&(Y<31)&(Y>6)
    stem = (abs(X-64)<5)&(Y>=31)
    yield tile('old_lamp',mix([79,112,100],[127,255,175],beam),np.where(beam,28,12),~(beam|stem))


# Broken spans are separated by bare piles. The church roof and belfry
# are the only parts of the village still high enough to see.
def skyline():
    far,near = r.layers()
    r.ridge(far,[(0,11),(96,3),(229,1),(356,13),(493,2),(707,4),(812,14),(911,6)],r.BLUE,247)
    d = ImageDraw.Draw(near)
    for x in [53,104,145,228,241,264,307,463,501,664,706,843,923]:
        d.rectangle((x,58+x%5,x+4,63),r.INK)
        d.point((x,57+x%5),r.AQUA)
    for a,y,n in [(21,46,9),(277,51,6),(425,41,11),(723,52,5),(881,45,6)]:
        for i in range(n):
            x = a+16*i
            top = y+min(i,n-i)
            d.rectangle((x,top,x+2,63),r.INK)
            d.rectangle((x-2,top,x+4,top+1),r.INK)
            if (i+a)%5<3 and i<n-1:
                d.line((x,top,x+16,top+1),r.INK,3)
                d.line((x,top-6,x,top),r.SHALE)
                d.point((x,top-6),r.AQUA)
    for x in (170,190,206,381,625,637,665):
        d.polygon([(x-10,63),(x,56),(x+9,63)],r.SHALE)
    d.rectangle((187,37,198,63),r.INK)
    d.polygon([(185,37),(192,15),(200,37)],r.INK)
    d.line((192,11,192,19),r.INK)
    d.line((190,13,194,13),r.INK)
    for x in (189,194):
        d.rectangle((x,40,x+2,45),r.BLUE)
    yield from r.panorama('tide',far,near)


# The base terrain stays independent of the optional luminous faces.
def paintings():
    b = Brush(323)
    yield from shore(b)
    yield weed(b)
    yield from old()
    yield from skyline()
