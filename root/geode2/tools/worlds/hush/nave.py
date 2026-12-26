"""A high timberless vault. The north aisle rises behind a parapet in four
stages. A suspended bell faces each wall, an empty sounding board before
each bell. The long return call follows these boards back down the aisle.
"""
import worldkit as k
from .shell import B, one, sun

WALLS = (97,111,125,139)
# Not over the last block of a step: who climbs the next one would hit their head.
STRIKES = (91,106,119,134)
# Beside the pale line in the middle of the way, not on it.
BOARDS = (95,109,123,137)
BOARD_Z = 46


def tread(x):
    """Foot level on the long shallow ascension."""
    return 34+max(0,min(13,(x-89)//4))


def vault(w):
    """Each rib has a broad foot and tapers to a keel in the ceiling."""
    B(w,(80,65,58),(160,67,60),"nightglass")
    for x in range(84,160,10):
        for sign in (-1,1):
            # Work out from the keel. Step down by larger amounts towards
            # the springing, where the rib becomes a free-standing column.
            for a,b,top,bottom in ((0,3,67,64),(4,6,66,62),(7,9,64,59),
                                   (10,11,61,55),(12,13,58,51),(14,14,53,34)):
                z=59+sign*b
                B(w,(x-1,bottom,z),(x+1,top,59+sign*a),"old_pillar")
                B(w,(x,bottom,z),(x,top,59+sign*a),"ivory")
        B(w,(x-1,34,71),(x+1,35,75),"old_carved")
        B(w,(x,36,72),(x,51,72),"ivory")
        B(w,(x-1,49,71),(x+1,51,74),"ivory")
        # Lower ribs lean over the choir stalls inside clap range.
        for z,y in ((71,43),(70,45),(69,47),(68,49),(67,51),(67,54),(67,57)):
            B(w,(x-1,y,z),(x+1,y+3,z),"old_pillar")
            B(w,(x,y,z),(x,y+3,z),"ivory")
        for z in (70,71):
            B(w,(x-1,34,z),(x+1,35,z),"old_carved")
    # Clusters of graduated pipes fill the blind bays between ribs.
    for i,x in enumerate(range(89,155,10)):
        for j in range(-3,4):
            h=45+2*abs(j)+(i%3)*4
            B(w,(x+j,34,76),(x+j,h,76),"reed")
            B(w,(x+j,h-1,76),(x+j,h,76),"ivory")
            if j%2==0:
                B(w,(x+j,34,75),(x+j,h-5,75),"nightglass")
    for z in (54,64):
        B(w,(80,33,z),(160,33,z),"ivory")
    for x in range(84,160,10):
        B(w,(x,33,54),(x,33,64),"nightglass")
    for i,pitch in enumerate((0,1,2,3,4,6,7,5)):
        x=84+10*i
        B(w,(x,37,65),(x,67,65),"iron")
        B(w,(x-1,38,65),(x if i==0 else x+1,38,65),"ivory")
        one(w,(x,36,65),f"bell{pitch}")
        one(w,(x,33,65),"old_carved")
    # North and south passages connect through the east and west end bays.
    B(w,(85,34,70),(91,44,76),"air")
    B(w,(152,34,70),(160,46,76),"air")
    w.mark("mote",84.5,34,37.5,number=4)
    w.mark("mote",139.5,34,72.5,number=5)
    w.mark("creature",124.5,34,62.5,kind=6,yaw=180)


def stair(w):
    """Four full-width partitions. All their cells must be within ten
    metres of a strike on the approach side. Leave every board top bare.
    """
    B(w,(90,34,39),(156,56,49),"violetrock")
    for x in range(90,156):
        y=tread(x)
        B(w,(x,y,40),(x,58,48),"air")
        B(w,(x,y-1,40),(x,y-1,48),"nightglass")
        B(w,(x,y-1,44),(x,y-1,44),"ivory")
        for z in (39,49):
            B(w,(x,y,z),(x,56,z),"felt")
            one(w,(x,y,z),"old_carved")
            if x%7==0:
                B(w,(x,y,z),(x,y+6,z),"ivory")
    # A tall arcaded wall below the singing gallery faces the lower floor.
    for x in range(95,156,10):
        B(w,(x-4,34,49),(x+2,43,49),"nightglass")
        B(w,(x-4,44,49),(x+2,44,49),"ivory")
        B(w,(x-1,34,49),(x-1,43,49),"ivory")
    for i,x in enumerate(WALLS):
        y=tread(x)
        B(w,(x,y,40),(x,y+4,48),f"brittle{i}")
        B(w,(x,y+5,40),(x,y+5,48),"old_carved")
        for z in (40,48):
            B(w,(x,y+6,z),(x,67,z),"iron")
        a=STRIKES[i]
        h=tread(a)+2
        B(w,(a,h+1,46),(a,67,46),"iron")
        one(w,(a,h,46),f"bell{i}")
        b=BOARDS[i]
        one(w,(b,tread(b),BOARD_Z),"old_carved")
    B(w,(148,47,40),(154,47,41),"ivory")
    for x in range(149,153):
        one(w,(x,48,41),"bell5")
    B(w,(151,49,44),(151,67,44),"iron")
    one(w,(151,48,44),"bell5")
    w.mark("mote",153.5,47,47.5,number=6)


def build(w):
    """The note in the last bay must travel back along the high walk."""
    vault(w)
    stair(w)
    # The same empty console under the second bell as under the others.
    w.fill(k.cylinder((90,33,52),(90,33.1,52),2.5),"nightglass")
    B(w,(89,33,51),(91,33,53),"ivory")
    one(w,(90,34,52),"old_carved")
    sun(w,2,90,48,52,68)
    for n,(x,y,z,yaw) in enumerate(((86,34,71,-90),(105,38,42,0),(147,47,46,180)),4):
        w.mark("lamp",x+.5,y,z+.5,number=n,next=n+1 if n<6 else 0,yaw=yaw)
    w.mark("flower",146.5,47,46.5,number=3)
