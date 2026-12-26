"""Where a shift runs at night. Three iron-jacketed returns terminate on the
front of the engine house. The bends are also the animation path, in order
from each shop to its own dark star. The ledges beside the mains catch light
even when the player can see only a few blocks beyond the lamp.
"""
from .iron import B, path, point


def badge(w,x,y,z,n,side=False):
    """Repeat the lit cross and its bezel on the corresponding shop lintel."""
    for i in range(-2,3):
        for j in range(-2,3):
            if i*i+j*j<=5:
                mat = ("gearwall","dial","ember")[n-1]
                point(w,(x if side else x+i,y+j,z+i if side else z),"star_out" if abs(i)+abs(j)<=1 else mat)
    point(w,(x,y-3,z),"old_window")


def fork(w):
    """Run the west stripe round the foot of the shed's stair and the east stripe over the slag."""
    B(w,(67,29,154),(171,29,156),"iron")
    B(w,(66,29,149),(77,29,151),"iron")
    path(w,[(67,29,146),(67,29,150),(76,29,150),(76,29,155),(171,29,155),(171,29,127)],"brass")
    for x in (78,89,100,112,128,139,150,161,172):
        B(w,(x,30,157),(x,31,157),"iron")
        point(w,(x,32,157),"lantern")
    # Turn the shop signs into the alley. Their doorways straddle the
    # stripe so the star is face-on from the fork, even past the shed.
    for x,n in ((79,2),(161,3)):
        for z in (152,158):
            B(w,(x,30,z),(x,40,z),"iron")
            point(w,(x+(1 if n==2 else -1),34,z),"lantern")
        B(w,(x,40,152),(x,40,158),"brass")
        badge(w,x,37,155,n,True)
        w.mark("signal",x,37,155,number=56+n)
    for x,y,z,n in ((114,39,211,1),(64,39,147,2),(171,39,137,3)):
        if n==3:
            for u in (165,177):
                B(w,(u,29,z),(u,42,z),"iron")
                point(w,(u,35,z+1),"lantern")
            B(w,(165,42,z),(177,42,z),"brass")
        badge(w,x,y,z,n)
        w.mark("signal",x,y,z,number=54+n)


def crown(w):
    """Frame the tall middle port with three round, backlit sockets."""
    B(w,(109,37,151),(131,46,151),"iron")
    B(w,(109,47,150),(131,47,152),"brass")
    for x in (109,116,124,131):
        B(w,(x,29,151),(x,47,152),"iron")
        for y in (30,35,46):
            B(w,(x-1,y,151),(x+1,y,152),"brass")
        point(w,(x,38,153),"lantern")
    for i,x in enumerate((114,120,126),1):
        badge(w,x,42,152,i)
    # Keep the portal readable through the gate at the entrance.
    for x in (117,123):
        B(w,(x,30,151),(x,36,151),"brass")
        point(w,(x,34,152),"old_window")
    for x in (112,128):
        B(w,(x,29,153),(x,29,181),"iron")
        for z in (166,178):
            B(w,(x,30,z),(x,32,z),"iron")
            point(w,(x,33,z),"lantern")


def cables(w):
    """The three feeders have a single visible core and bands at each bend.
    Signals 51..53 record the rectilinear route from the cage to the crown.
    """
    paths = (
        [(110,44,203),(110,48,203),(110,48,167),(114,48,167),(114,48,153),(114,43,153)],
        [(55,80,118),(81,80,118),(81,56,118),(81,56,153),(120,56,153),(120,43,153)],
        [(187,58,113),(187,62,113),(187,62,155),(126,62,155),(126,43,155),(126,43,153)])
    for n,route in enumerate(paths,51):
        for x,y,z in route:
            w.mark("signal",x,y,z,number=n)
        for (x,y,z),(a,b,c) in zip(route,route[1:]):
            # Run the jacket behind or above the core when seen from the yard.
            dx,dy,dz = (0,1,0) if a!=x else (1,0,0)
            B(w,(x+dx,y+dy,z+dz),(a+dx,b+dy,c+dz),"iron")
        path(w,route,"cable")


def windows(w):
    """Light the faces of distant buildings and mark the crane, pump and hammer."""
    for x,y,z in ((125,39,190),(144,57,190),(132,38,192),(148,50,177),
                  (83,46,177),(99,43,172),(67,42,156),(61,49,73),
                  (175,50,86),(171,36,90),(177,54,87),(188,37,97),
                  (159,44,80),(160,36,142),(151,33,120),(89,33,120)):
        point(w,(x,y,z),"lantern")
    for x,y,z,base in ((83,46,177,38),(99,43,172,38),(67,42,156,29),(160,36,142,29),(188,37,97,29)):
        B(w,(x,base,z),(x,y-1,z),"iron")
    for x in (35,49,59,72):
        for y in (34,44,54,64):
            B(w,(x,y,146),(x+2,y+1,146),"old_window")
    for h in (30,40,50):
        for z in (102,112,122,132):
            point(w,(70,h+10,z+2),"lantern")
            point(w,(35,h+10,z),"lantern")
    for z in (96,114,132):
        for x in (90,150):
            point(w,(x,32,z),"brass")
            point(w,(x-1 if x==90 else x+1,32,z),"lantern")
        for x in (z,z+4):
            point(w,(x,33,151),"old_window")
    for x in (116,124):
        for z in (144,130):
            B(w,(x,38,z),(x,45,z),"cable")
            point(w,(x,37,z),"lantern")
    for x in (102,138):
        for z in (98,142):
            point(w,(x,45,z),"lantern")


def build(w):
    """Run the cables last so that no later structure cuts the conductor."""
    crown(w)
    fork(w)
    windows(w)
    cables(w)
