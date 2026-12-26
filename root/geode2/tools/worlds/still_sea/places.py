"""A few gardens on the light side of each reef. Keep the sand between
them empty. Lanterns carry the line of the street through the dark.
"""
import numpy as np
import worldkit as k
from .basin import B

POSTS = [(122,46,197,-115),(78,45,181,-127),(85,45,137,-90),(106,45,112,-90),
         (108,24,65,4),(126,24,49,-146),(177,45,128,10),(193,69,126,19),
         (191,90,128,15),(121,45,140,-90)]


def reefs(w):
    """Only touch exposed sand or slate with a clear water column overhead.
    Coral is placed in its dormant state so the game can colour whole reefs.
    """
    rng = np.random.default_rng(71)
    water = k.block("water")
    beds = [k.block(m) for m in ("seabed","slate","chalk","sand")]
    for x,z in [(110,187),(117,202),(89,171),(77,160),(71,131),(57,126),
                (56,108),(79,87),(96,92),(132,99),(144,65),(155,91),
                (167,135),(170,156),(130,163),(144,156),(168,110)]:
        for _ in range(54):
            a,b = np.rint(rng.normal((x,z),(3,2))).astype(int)
            dry = np.flatnonzero(w.type[a,b,:44]!=water)
            if not len(dry):
                continue
            y = dry[-1]
            if y>=41 or w.type[a,b,y] not in beds:
                continue
            reed = rng.random()<.22
            length = min(42-y,int(rng.integers(3,8) if reed else rng.integers(1,4)))
            B(w,(a,y+1,b),(a,y+length,b),"kelp" if reed else "coral_dead")
            if reed and length>=6 and a%3==0:
                w.mark("prop",a+.5,y+1,b+.5,model="sea_grass",yaw=int(rng.integers(360)))


def route():
    """At the turn, pairs of lights become a single kerb round the quay."""
    posts = [(x,z) for z in range(177,146,-5) for x in (117,123)]
    posts.extend([(115,143),(110,142),(105,142),(101,139)])
    posts.extend((99,z) for z in range(135,108,-5))
    posts.extend([(101,105),(104,101)])
    posts.extend((104,z) for z in range(96,60,-5))
    posts.extend([(107,57),(110,54)])
    posts.extend([(114,51),(111,47),(111,42),(114,38),(118,36),(123,36),
                  (127,39),(129,43),(129,48),(126,52),(122,54),(117,54)])
    return posts,[(133,47),(139,50),(145,52),(151,54),(157,57),
                  (161,62),(164,68),(166,75),(167,82),(168,89),
                  (169,96),(170,103),(171,110),(173,117),(174,124)]


def road(w):
    """Leave two blocks of water over each cap so a boat can cross either
    way. Stop the piling on the first roof or arch beneath the street.
    """
    for number,line in enumerate(route(),21):
        for x,z in line:
            y = 40
            while w.type[x,z,y]==k.block("water"):
                y -= 1
            if y<40:
                B(w,(x,y+1,z),(x,40,z),"beam")
            B(w,(x,41,z),(x,41,z),"old_carved")
            w.mark("signal",x,41,z,number=number)


def build(w):
    """Leave two cells east of each post free for realm_enter's landing."""
    road(w)
    reefs(w)
    # The first spark points beyond the spout to the wheel. Two ledges
    # across the headland link the northern and eastern branches.
    forks={1:(10,2),10:(4,7),3:(4,),4:(5,),5:(6,),6:(),7:(8,),8:(9,),9:()}
    for n,(x,y,z,yaw) in enumerate(POSTS,1):
        links = forks.get(n,(n+1,))
        w.mark("lamp",x+.5,y,z+.5,number=n,next=links[0] if links else 0,
               next2=links[1] if len(links)>1 else 0,yaw=yaw)
    # Each sun answers with the position of the stop in its channel.
    for n,(x,y,z) in enumerate(((120,47,193),(120,35,45),(194,99,130)),81):
        w.mark("signal",x,y,z,number=n)
    for n,(x,y,z) in enumerate(((121,46,196),(84,45,137),(107,24,65),
                                 (190,90,128),(120,45,140),(124,6,123)),1):
        w.mark("flower",x+.5,y,z+.5,number=n)
