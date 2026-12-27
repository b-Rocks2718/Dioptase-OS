"""Iron, oil and brine. Keep the corrugations broad, so an entire stack
breaks into bands of colour under the lamps even in the smaller mips.
"""
import numpy as np
from PIL import ImageDraw
from .letters import lettering
from .paint import Brush, X, Y, TAU, mix, ramp, tile, tone, wrap
from . import rings as r

COLOURS = ['bd4331','22786b','dba02e','36557e','d2bc90','773748']


# Number each livery separately. The same pitted marine oxide eats
# through the enamel at both ends of the ribs.
def freight(b):
    for i,c in enumerate(COLOURS):
        rib = np.clip(1.3*np.cos(X*TAU/8),-.9,.9)
        rgb = tone(list(bytes.fromhex(c)),rib*16+b.n()*4+b.n(48,5)*6)
        label = (X>9)&(X<50)&(Y>14)&(Y<59)
        rgb[label] = (33,34,43)
        rgb[lettering(str(286+i*137),(13,20,47,53),3)] = (242,225,185)
        rail = (abs(Y-63.5)>57)|(abs(X-63.5)>60)
        rgb[rail] *= .62
        rgb[(abs(X-63.5)>60)&(abs(Y-63.5)>58)] = (38,36,40)
        wear = b.n(32,12)+b.n()* .35+rail*.8
        rgb[wear>1.65] = (99,54,35)
        yield tile('container_'+chr(97+i),rgb)


# The braces cross one open bay. Riveted flanges at either end continue
# into the next section in both directions.
def hard(b):
    ox = b.n(7)*.23+b.n(25)*.11+b.n()*.055+.48
    rust = ramp('542e28 914831 b57044 826355 654842',ox)
    rivet = wrap(X-9,16)**2+wrap(Y-5,64)**2 < 5
    metal = tone(rust,-23*(Y%64<2)-rivet*36)
    yield tile('rust_plate',metal)
    girder = (abs(wrap(X))<9)|(abs(wrap(Y))<8)|(abs(abs(X-63.5)-abs(Y-63.5))<8)
    paint = mix(metal,[192,56,27],np.clip((ox-.16)*3,0,1))
    paint[rivet] = (72,37,34)
    yield tile('crane_steel',paint,0,~girder)
    bolt = (abs(wrap(Y))<7)&(abs(wrap(X,16))<2)
    tube = tone([62,88,82],b.n(12,3)*10+b.n(64,10)*5-37*(abs(wrap(Y))<3)-42*bolt)
    yield tile('pipe_in',mix(tube,rust,(ox>.71)|(abs(wrap(Y))<7)&(ox>.5)&~bolt))
    seam = (abs(wrap(Y,64))<1)|(abs(wrap(X))<1)
    tank = tone([179,163,125],b.n(43,3)*7-31*seam+b.n()*3)
    tank[(Y>21)&(Y<41)] = (32,108,92)
    tank[(Y>44)&(Y<49)] = (36,67,66)
    yield tile('tank',mix(tank,rust,ox*(seam|(ox>.81))))
    stripe = (X+Y)%64 < 32
    yield tile('hazard',mix(mix([25,20,30],[229,141,22],stripe),rust,ox>.81),8*stripe)
    grit,edge = b.blocks(3,4)
    slab = tone([108,95,89],grit*13-33*(edge<1.2)+b.n(9)*10+b.n()*6)
    yield tile('quay',mix(slab,[49,56,62],np.clip(b.n(6,14)-.55,0,.8)))


# Broken coloured films separated by almost black ripples.
def slick(b):
    wave = b.n(7,63)*.6+b.n(4,22)
    skin = np.cos(4*b.n(4)+wave*.36)
    water = ramp('142937 34324a 2a4e53 634440',.5+.5*skin)
    water = tone(water,7*wave-19*(wave<-.84))
    glint = wave>2.55
    water[glint] = (193,107,43)
    return tile('water_oil',water,glint*12)


# Asymmetric jib cranes with little red beacons on their elbows. Each
# counterweight is at the short end, away from the hanging hook.
def crane(d,x,y,s):
    d.line([(x-9,63),(x,y),(x+9,63)],r.INK,2)
    d.line([(x-s*10,y+12),(x,y),(x+s*27,y+10)],r.INK)
    d.line((x-s*11,y+12,x+s*32,y+9),r.INK,3)
    d.rectangle((x-s*9-3,y+12,x-s*9+3,y+16),r.INK)
    d.line((x+s*23,y+10,x+s*23,y+26),r.SHALE)
    d.point((x,y-1),r.RED)
    d.line((x-2,y+15,x+2,y+15),r.AMBER)


# Low storage tanks against an industrial ridge, a long bridge to the
# west and several working cranes above the opposite wharf.
def skyline():
    far,near = r.layers()
    r.ridge(far,[(0,8),(183,15),(322,6),(512,2),(808,13)],r.BLUE,71)
    d = ImageDraw.Draw(far)
    for x in [38,144,157,331,439,743,759,930]:
        y = 16+x%23
        d.rectangle((x,y,x+4,63),r.SHALE)
        d.line((x,y+3,x+4,y+3),r.ROSE,3)
        d.point((x+1,y-1),r.RED)
    d = ImageDraw.Draw(near)
    for x in range(0,1024,16):
        if 420<x<610:
            continue
        y = 49+x%12
        d.rectangle((x,y,x+15,63),r.INK)
        d.ellipse((x,y-3,x+15,y+2),r.INK)
        d.line((x+4,y+2,x+6,y+2),r.AMBER)
    r.bridge(d,462,566)
    for x,y,s in [(41,23,1),(191,14,1),(238,7,1),(314,17,-1),(392,18,-1),
                  (666,12,1),(821,23,-1),(898,9,-1),(951,16,1)]:
        crane(d,x,y,s)
    # At night the high booms recede into sodium mist. Preserve the
    # warning lamps on top and the dark line of hulls at the bottom.
    for name,rgb,light,cut in r.panorama('harbour',far,near):
        vapour = np.clip((48-Y%64)/39,0,1)*(light==0)
        air = mix(rgb,[94,50,43],vapour)
        yield tile(name,air,np.where(vapour>.12,16,light),cut)


# Eight round ports in 24 metres. Two cabins are asleep, another has
# a blue light, and all are set into the same cream band of the liner.
def ports():
    window = np.hypot(wrap(X-8,16)*8, Y-59)
    plate = tone([172,156,114],Brush(432).n(42,8)*5)
    plate[Y>101] = (107,51,34)
    plate[Y<14] = (47,67,72)
    plate[window<36] = (94,95,90)
    plate[window<30] = (13,21,31)
    lit = (window<24)&(X//16!=2)&(X//16!=6)
    plate[lit] = (255,172,69)
    plate[lit&(X//16==5)] = (156,212,221)
    plate[(Y>56)&(Y<61)&(window<28)] = (26,37,43)
    yield tile('liner_ports',plate,lit*24)


# Keep the whole waterfront together in the public catalogue.
def paintings():
    b = Brush(904)
    yield from freight(b)
    yield from hard(b)
    yield slick(b)
    yield from skyline()
