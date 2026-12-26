"""Three workings share an iron-edged stone threshold. The jetty, the
wind cave and the crane each frame a different view back across the island.
"""
import numpy as np
import worldkit as k
from .land import B, dist


def shaft(w,x,y,z,name,crystal):
    """Line a walkable shaft in old stone. The ladder reaches just below
    the lid and gives a way back after the player has cut through. The floor
    has the colour of the world below, the same as its sign in the sky.
    """
    B(w,(x-3,y-15,z-3),(x+3,y,z+3),"old_brick")
    B(w,(x-2,y-14,z-2),(x+2,y-1,z+2),"air")
    B(w,(x-3,y,z-3),(x+3,y,z+3),"iron")
    B(w,(x-2,y,z-2),(x+2,y,z+2),"old_slab")
    k.ladder(w,(x-2,y-14,z),14)
    B(w,(x-2,y-15,z-2),(x+2,y-15,z+2),crystal)
    B(w,(x+2,y-11,z),(x+2,y-11,z),"old_window")
    for dz in (-3,3):
        B(w,(x,y-13,z+dz),(x,y-13,z+dz),"old_window")
        B(w,(x-1,y-14,z+dz),(x+1,y-14,z+dz),crystal)
    # Whoever comes back up from there has the ladder before them.
    w.mark("exit",x+.5,y-14,z+.5,world=name,yaw=180)


def jetty(w):
    """A boathouse with its roof still on, and broad stairs into the bay."""
    B(w,(56,31,163),(85,31,167),"planks")
    B(w,(54,31,160),(65,31,170),"planks")
    for x in (55,64,71,78,84):
        for z in ((160,170) if x<=64 else (163,167)):
            B(w,(x,21,z),(x,32,z),"log")
            if x<=64:
                B(w,(x,32,z),(x,38,z),"beam")
    for x in (55,64):
        B(w,(x,37,160),(x,37,170),"beam")
    for z in range(159,172):
        y=41-abs(165-z)//2
        B(w,(53,y-1,z),(66,y,z),"old_roof")
    # A net hangs from the ridge into the water, for swimmers and for those who come over
    # the deck, and above it the roof has a gap as wide as the net.
    B(w,(60,36,167),(62,42,170),"air")
    B(w,(60,29,171),(62,39,171),"ropework")
    k.stairs(w,[(73,31,167),(73,24,174)],4,"tidestone")
    # Whoever swims finds a rope on either side, near the shore as well.
    for x,z in ((68,162),(81,162),(81,168),(60,159)):
        k.ladder(w,(x,28,z),4)
    for x in (70,79):
        B(w,(x,32,163),(x,32,163),"ropework")
    shaft(w,59,31,165,"still_sea","crystal_blue")
    w.mark("prop",70.5,30,169.5,model="rowing_boat",yaw=13)


def headland(w):
    """Fluted chalk and two sea stacks. Approach the cave along a hollow
    road, then climb the back of the nose to look out to sea.
    """
    for x,z,r,h in ((185,106,6,59),(190,126,8,61),(193,118,5,58),
                    (197,131,5,52),(198,108,4,46),(205,120,4,46),(213,126,2,35)):
        w.fill(k.cone((x,19,z),(x,h,z),r+2,r),"chalk")
        w.fill(k.cylinder((x,h-1,z),(x,h,z),r+.15),"grass")
    for x in (178,183,188,193):
        w.fill(k.cone((x,29,134),(x-1,53,132),4.3,1.75),"chalk")
    # The walls, threshold and wind-cut vault continue below the turf.
    B(w,(168,29,116),(189,33,124),"chalk")
    B(w,(164,33,118),(188,33,122),"path")
    w.carve(k.cylinder((166,36,120),(188,36,120),4.7))
    B(w,(166,33,116),(189,33,124),"chalk")
    B(w,(166,34,117),(189,38,123),"air")
    B(w,(180,34,115),(181,42,125),"old_brick")
    B(w,(179,34,117),(179,39,117),"old_pillar")
    B(w,(179,34,123),(179,39,123),"old_pillar")
    B(w,(179,39,118),(179,39,122),"old_carved")
    shaft(w,185,33,120,"drift","crystal_white")
    B(w,(183,33,118),(187,33,122),"air")
    w.mark("zone",172.5,34,120.5,kind="wind",size=10,height=6,depth=7,yaw=180)
    for j in range(27):
        z=145-j
        y=33+j
        B(w,(175,24,z),(177,y,z),"chalk")
        B(w,(175,y+1,z),(177,64,z),"air")
    B(w,(175,59,116),(184,59,119),"grass")
    B(w,(175,60,116),(184,64,119),"air")
    B(w,(178,34,127),(182,52,132),"chalk")
    B(w,(175,34,117),(177,39,123),"air")
    w.mark("mote",185.5,59,117.5,number=4)


def quarry(w):
    """Cut three benches into the hill, then leave a block standing to carry
    a timber crane. The cage hangs a little clear of the closed shaft.
    """
    for i in range(3):
        a,b,h = 149+3*i,57+2*i,37-3*i
        B(w,(a,24,b),(178-i*3,h,78-i*2),"stone")
        B(w,(a,h+1,b),(178-i*3,46,78-i*2),"air")
        B(w,(a,h,b),(178-i*3,h,b+1),"slate")
    for j in range(9):
        B(w,(157,31,72+j),(160,31+j,72+j),"stone")
        B(w,(157,32+j,72+j),(160,43,72+j),"air")
        # Of wood, so that it is seen to be a stair where all is of one stone.
        B(w,(158,31+j,72+j),(159,31+j,72+j),"planks")
    # Four lights keep the stair findable at night, from below and above.
    for x in (156,161):
        B(w,(x,32,73),(x,32,73),"lantern")
        B(w,(x,38,79),(x,38,79),"lantern")
    shaft(w,166,31,66,"works","crystal_yellow")
    B(w,(153,37,64),(157,39,68),"stonebrick")
    B(w,(154,40,65),(156,56,67),"beam")
    B(w,(150,54,65),(167,55,67),"beam")
    B(w,(150,50,65),(152,53,67),"iron")
    for z in (65,67):
        w.fill(k.capsule((156,45,z),(165,54,z),.86),"beam")
        for x in (165,167):
            B(w,(x,39,z),(x,53,z),"ropework")
            B(w,(x,34,z),(x,39,z),"iron")
    for h in (34,39):
        B(w,(164,h,64),(168,h,68),"grating")
    B(w,(153,41,66),(153,41,66),"wheel")
    k.ladder(w,(154,40,68),17)
    k.ladder(w,(154,35,69),6)
    # And from the floor of the pit up to it.
    k.ladder(w,(155,32,69),3)
    # On top a lookout with a pane to the north, or whoever comes up in a hurry is over the
    # far side before they know that they are up.
    B(w,(153,56,63),(157,56,64),"planks")
    B(w,(153,57,63),(157,57,63),"planks")
    B(w,(153,58,63),(157,58,63),"glass")
    for x in (153,157):
        B(w,(x,57,63),(x,59,63),"beam")
    B(w,(153,59,63),(157,59,63),"planks")
    B(w,(157,58,63),(157,58,63),"lantern")
    w.mark("mote",166.5,56,66.5,number=5)


def circle(w):
    """Eight weathered uprights follow the arc of the north beach. The
    lintel on the seaward side is almost lost in the bank behind them.
    """
    for i in range(8):
        a = (i+.5)*np.pi/4
        x,z = 118+round(10*np.cos(a)),52+round(10*np.sin(a))
        height = (6,7,5,7,8,7,9,6)[i]
        B(w,(x-1,36,z-1),(x+1,38+height,z+1),"slate")
        B(w,(x-1,39+height,z),(x+1,39+height,z+1),"mossrock")
        if i==4:
            B(w,(x-1,44,z-2),(x+1,44,z-2),"oldroot")
            k.ladder(w,(x-2,39,z),10,"oldroot")
    for x,y,z,r in ((118,42,36,9),(112,39,38,6),(125,39,39,6)):
        w.fill(k.ellipsoid((x,y-4,z),(r,9,r*.82)),"cliff")
    B(w,(115,37,32),(121,45,43),"old_brick")
    B(w,(116,40,33),(120,44,42),"air")
    B(w,(117,40,32),(119,43,32),"crystal_violet")
    for x in (116,120):
        B(w,(x,42,32),(x,42,32),"old_window")
    B(w,(117,40,43),(119,44,43),"old_carved")
    B(w,(117,40,44),(119,45,47),"air")
    B(w,(116,39,43),(120,39,46),"old_slab")
    w.mark("signal",118.5,40,43.5,number=3)
    w.mark("exit",118.5,40,35.5,world="hush")
