"""Tall ranks of reeds break into little chords along the edge of the paths.
There are two interlaced ways through them. A narrow band of felt wanders
through the ash, doubling back across the broad sounding floor.
"""
import math
import numpy as np
import worldkit as k
from .shell import B, one, sun, X, Z


def passage(w):
    """Black side aisles are broken up into short bays by pale ceiling ribs."""
    for z in range(85,149,10):
        for x in (152,163):
            B(w,(x,42,z-1),(x,49,z+1),"old_carved")
        B(w,(153,45,z),(161,48,z),"ivory")
        B(w,(153,33,z),(161,33,z),"old_tile")
        for x in (152,163):
            if x==152 and z==85:
                continue
            B(w,(x,34,z),(x,41,z),"ivory")
            B(w,(x,34,z-1),(x,35,z+1),"old_carved")
    for x in (154,160):
        B(w,(x,33,80),(x,33,159),"ivory")
    B(w,(155,33,78),(159,33,80),"old_tile")
    # One quiet alcove opens off the long straight passage.
    B(w,(163,34,114),(175,42,126),"air")
    B(w,(163,33,114),(175,33,126),"felt")
    B(w,(167,34,117),(169,41,123),"old_pillar")
    B(w,(167,42,117),(169,42,123),"ivory")
    k.cluster(w,(173,33,116),"violet",6,3)
    w.mark("mote",173.5,34,121.5,number=7)


def forest(w):
    """Leave seven blocks clear on the main loop. The ash is level with
    both paths so a footstep alone can give away a crossing.
    """
    field=(X>=61)&(X<=192)&(Z>=159)&(Z<=215)
    # A shallow basin with an uneven rim of violet rock.
    edge=np.hypot((X-126)/69,(Z-187)/33)
    bank=field & (edge>1+.047*np.cos(.22*X)+.035*np.sin(.46*Z)) & ~((abs(X-157)<=6)&(Z<=181))
    w.type[bank,33:61]=k.block("violetrock")
    floor=field & ~bank
    aisle=(((abs(X-159)<=4)&(Z<=204)) | ((abs(X-98)<=4)&(Z>=170)&(Z<=204)) |
           (((abs(Z-174)<=4)|(abs(Z-200)<=4))&(X>=94)&(X<=163)) |
           ((abs(Z-187)<=4)&(X>=98)&(X<=159)))
    aisle &= floor
    w.type[aisle,33]=k.block("nightglass")
    # Set narrow sounding ribs across the return walk like the frets of an instrument.
    w.type[aisle & ((X+3)%8==0) & (Z>=196),33]=k.block("reed")
    curve=186+10*np.sin((X-65)*.101)+3*np.sin((X-65)*.23)
    felt=floor & ((abs(Z-curve)<=1.35) |
                  (abs(X-151-6*np.cos((Z-174)*.17))<1.25) |
                  (abs(X-102-8*np.sin((Z-182)*.13))<1.3))
    w.type[felt,33]=k.block("felt")
    # A lower, irregular forest surrounds the clear bands. Group by root,
    # retaining one tall stem and shorter pipes at its sides.
    vacant=floor & ~aisle & ~felt
    for x,z,r in ((120,181,5),(150,193,6),(78,195,4),(177,182,4),(148,167,4)):
        vacant &= (X-x)**2+(Z-z)**2>r*r
    for u in range(63,191,5):
        for v in range(160,214,5):
            x,z=w.rng.integers(-1,2,2)+[u,v]
            if not vacant[x,z]:
                continue
            h=round(11+5*math.cos(x*.11+z*.2))+int(w.rng.integers(-3,5))
            for a,b,drop in ((0,0,0),(1,0,4),(0,1,7),(-1,0,9)):
                if not vacant[x+a,z+b]:
                    continue
                y=33+max(3,h-drop)
                B(w,(x+a,34,z+b),(x+a,y,z+b),"reed")
                one(w,(x+a,35,z+b),"ivory")
                if not drop:
                    one(w,(x,36,z),"ivory")
                    if h>=13:
                        one(w,(x,y-2,z),"ivory")


def build(w):
    """Place the note in a low clearing and its destination across the path."""
    passage(w)
    forest(w)
    for x,z in ((120,181),(150,193)):
        w.fill(k.cylinder((x,33,z),(x,33.1,z),3),"nightglass")
        B(w,(x-1,33,z-1),(x+1,33,z+1),"ivory")
        one(w,(x,34,z),"old_carved")
    one(w,(120,35,181),"bell6")
    sun(w,3,150,44,193,61)
    w.mark("creature",115.5,34,199.5,kind=6,yaw=0)
    w.mark("creature",174.5,34,182.5,kind=6,yaw=180)
    w.mark("mote",78.5,34,195.5,number=8)
    w.mark("mote",177.5,34,182.5,number=9)
    w.mark("lamp",157.5,34,164.5,number=7,next=8,yaw=90)
    w.mark("lamp",122.5,34,179.5,number=8,yaw=40)
