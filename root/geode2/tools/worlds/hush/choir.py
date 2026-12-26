"""Eight stone desks in a low circle. Radial ivory lines continue up the
seating, so that even a short pulse of light gives the direction of the
centre. The two entrances cut ways through the higher tiers.
"""
import numpy as np
import worldkit as k
from .shell import B, one, X, Z, R

NOTES=(3,0,6,1,5,2,7,4)
# Nearest lattice points on a nine-block circle, clockwise from the north.
RING=((0,-9),(6,-6),(9,0),(6,6),(0,9),(-6,6),(-9,0),(-6,-6))


def tiers(w):
    """Alternate soft and resonant risers under the vertical bands of felt."""
    angle=np.arctan2(Z-120,X-120)
    stripe=np.cos(angle*16)>.15
    radial=(X==120)|(Z==120)|(abs(X-120)==abs(Z-120))
    doors=(abs(X-120)<=5)&(abs(Z-120)>=12)
    w.type[R<=25,33]=k.block("nightglass")
    w.type[((R>=5)&(R<6)) | ((R<10)&radial),33]=k.block("ivory")
    for i,r in enumerate((8,12,14,16,18,20,22)):
        band=(R>=r)&(R<=25)&~doors
        w.type[band,34+i]=k.block("old_tile" if i%2==0 else "nightglass")
        w.type[band&radial,34+i]=k.block("ivory")
    w.type[(R>=8)&(R<9),34]=k.block("ivory")
    wall=(R>=23.5)&(R<=25)&~doors
    w.type[wall,41:65]=k.block("old_pillar")
    w.type[wall&stripe,41:65]=k.block("felt")
    w.type[wall&stripe,42]=k.block("ivory")
    w.type[wall&stripe,59]=k.block("ivory")
    # Folds stand proud of the wall. Their longer hems brush the top step.
    w.type[(R>22)&(R<=24)&~doors&(np.cos(angle*16)>.8),41:65]=k.block("felt")
    # The first step round the desks is as wide as the two ways in, and nobody who is thrown
    # there gets caught behind a corner.
    for z in (109,131):
        for x in (113,114,115,125,126,127):
            B(w,(x,35,z),(x,41,z),"air")
    for z in (96,144):
        for x in (115,125):
            B(w,(x,34,z),(x,47,z),"ivory")
        B(w,(115,44,z),(125,45,z),"old_carved")
    for z,t in ((96,108),(132,144)):
        for x in (117,123):
            B(w,(x,33,z),(x,33,t),"ivory")


def desks(w):
    """Signal positions refer to the movable bells, one above their consoles."""
    for i,((a,b),pitch) in enumerate(zip(RING,NOTES)):
        x,z=120+a,120+b
        one(w,(x,35,z),"old_carved")
        one(w,(x,36,z),f"bell{pitch}")
        w.mark("signal",x,36,z,number=50+i)
    B(w,(118,34,118),(122,39,122),"crystal_violet")
    B(w,(119,34,119),(121,38,121),"air")
    for z in (118,122):
        B(w,(120,34,z),(120,37,z),"glass")
    B(w,(119,40,119),(121,41,121),"crystal_violet")
    B(w,(120,42,120),(120,44,120),"crystal_violet")
    w.mark("heart",120.5,34,120.5)
    w.mark("prop",120.5,34,120.5,model="singer",yaw=90)
    w.mark("flower",121.5,34,123.5,number=5)
    w.mark("mote",100.5,40,120.5,number=10)


def build(w):
    """The two gate leaves are the only gates in this world."""
    tiers(w)
    desks(w)
    w.mark("lamp",116.5,34,150.5,number=9,next=7,yaw=-90)
    w.mark("flower",115.5,34,150.5,number=4)
    w.mark("shard",120.5,34,153.5,scene=11)
