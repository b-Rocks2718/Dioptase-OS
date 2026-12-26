"""A tilted headland with a sheltered bay to leeward. The path divides at
the front step. One arm winds up through grass to the beacon rock while the
other goes down through the orchard to the landing and up to the wood.
"""
import numpy as np
import worldkit as k
from ..underwood.garden import ring, stump

X,Z = np.ogrid[:240,:240]
B = k.brick
ROADS = [
    [(120,146),(120,135),(128,128),(131,120),(120,120)],
    [(120,135),(107,129),(92,132),(82,125),(86,113),(82,96)],
    [(120,140),(101,143),(90,151),(86,161),(84,165)],
    [(85,128),(79,140),(90,151)],
    [(128,128),(149,137),(162,130),(169,120)],
    [(150,136),(155,117),(148,96),(159,76)],
    [(150,98),(132,85),(125,73),(118,55)],
    [(84,104),(101,98),(110,79),(125,73)],
    [(125,73),(140,67),(157,72)],
    # From the ring of stones one sees the back of the tower: this one leads round to its door.
    [(130,82),(135,96),(134,109),(131,119),(124,123)],
]


def dist(x,z):
    """Use plan distances for broad contours with a common centre."""
    return np.hypot(X-x,Z-z)


def ground(w):
    """Blend turf down through a long tidal shelf into the dark offshore bed."""
    a = np.arctan2(Z-117,X-120)
    grain = k.noise(X,Z,scale=21,octaves=2,seed=41)
    edge = 78+4*np.sin(5*a)+6*np.cos(3*a+.5)+3*np.sin(9*a)+5*grain
    inland = np.minimum(edge-dist(120,117),dist(57,164)-24+2*grain)
    h = np.minimum(29+inland*.55,34+grain*2+1.3*np.sin(X/9+Z/21))
    h = np.maximum(19,np.maximum(h,24+np.minimum(inland+9,0)*.32))
    # Two lawns and an elevated saddle. The brook is kept below the line
    # from the front door to the clearing on the opposite bank.
    for x,z,r,y,slope in [(120,150,14,37,.38),(120,112,9,51,.85),
                          (82,94,11,38,.6),(118,50,12,39,.52),(164,66,13,38,.53)]:
        h = np.maximum(h,y-np.maximum(0,dist(x,z)-r)*slope)
    h = np.minimum(h,37+np.maximum(0,dist(120,150)-15))
    h = np.minimum(h,31+np.maximum(0,dist(93,117)-7)*.6)
    h = np.minimum(h,31+np.maximum(0,dist(84,165)-3)*.45)
    # The chalk headland breaks steeply on the seaward side.
    scar = np.hypot((X-187)*1.15,Z-119)+2*grain+1.3*np.sin(Z/4)
    ridge = 58+2*grain+.09*(Z-117)
    h = np.maximum(h,ridge-np.maximum(0,scar-12)*3.9)
    ridge = dist(120,112)+grain*2+np.sin(X/3)
    h = np.maximum(h,51-np.maximum(0,ridge-10)*1.05)
    # A shallow notch preserves the view from the doorstep to the wood.
    valley = k.curve_distance([(101,119),(109,129),(116,139)],X,Z)
    h = np.minimum(h,37+np.maximum(0,valley-3))
    h = np.rint(h).astype(int)
    # Worn lanes have irregular margins, with a continuous centre strip.
    path = np.minimum.reduce([k.curve_distance(route,X,Z) for route in ROADS])
    bank = k.curve_distance([(58,79),(65,89),(64,105),(76,112),(92,118),(77,125),(45,129)],X,Z)
    h = np.minimum(h, np.rint(28+np.maximum(0,bank-1.4)*.83).astype(int))
    w.fill(k.Y <= h[...,None],"stone")
    u,v = np.indices(h.shape)
    for depth in (2,1,0):
        cover = np.where(h<32,k.block("sand"),k.block("dirt" if depth else "grass"))
        cover = np.where(h<24,k.block("seabed"),cover)
        cover = np.where((scar<19)&(h>34)&((h<56)|(depth>0)),k.block("chalk"),cover)
        cover = np.where((dist(120,112)<16)&(h>39)&(h<51),k.block("cliff"),cover)
        w.type[u,v,h-depth] = cover
    w.type[u,v,h] = np.where((path<1.6+grain*.65)&(h>30),k.block("path"),w.type[u,v,h])
    w.fill((k.Y<30)&(w.type==0),"water")
    w.type[:,:,:3] = k.block("rind_black")
    # Two timber footbridges span the tide. A high dry way passes east of them.
    for x,z in ((84,115),(82,123)):
        B(w,(x-2,31,z-5),(x+2,31,z+5),"planks")
        for dx in (-2,2):
            for dz in (-4,4):
                B(w,(x+dx,27,z+dz),(x+dx,32,z+dz),"log")
    return h


def spiral(w):
    """A winding stair along the inside of the tower, from the door to the room under the
    roof: the only way up, and nothing to fall through on the way.
    """
    ang = np.degrees(np.arctan2(Z-112,X-120))
    along_wall = (dist(120,112) >= 3.2) & (dist(120,112) <= 5.05)
    turn = 27.
    for i in range(23):
        top = 53+i                                   # where the feet are on this step
        # From the front edge of it backwards. It begins across from the door, and one who
        # comes in sees it climb along the wall before them.
        along = (-45-i*turn-ang) % 360
        step = along_wall & (along < turn)
        # Three free blocks over every step, also through the floor above.
        for y in range(top,top+3):
            w.type[:,:,y][step] = 0
        w.type[:,:,top-1][step] = k.block("old_slab" if i%3 else "old_carved")
    # A light in the wall beside the first step, and one after every six more.
    for i in (0,6,12,18):
        a = np.radians(-45-(i+.5)*turn)
        p = (120+round(5.9*np.cos(a)),54+i,112+round(5.9*np.sin(a)))
        B(w,p,p,"lantern")


def beacon(w):
    """The taper is in three long courses. Windows divide the top into eight
    slender piers, and in the middle of the roof a round hole is open to the
    sky. Below it stands the same stump as in the wood.
    """
    for y,end,r,mat in [(43,54,8,"old_brick"),(55,63,7,"old_plaster"),
                        (64,72,6,"old_plaster"),(73,74,8,"old_slab"),
                        (75,80,5,"old_brick"),(81,82,7,"old_roof")]:
        w.fill(k.cylinder((120,y,112),(120,end,112),r+.28),mat)
    for y,r in ((55,7),(63,7),(71,6),(80,6)):
        w.type[:,:,y][dist(120,112)<=r+.55] = k.block("old_carved")
    w.fill(k.cylinder((120,42,112),(120,50,112),8.6),"cliff")
    w.carve(k.cylinder((120,52,112),(120,72,112),5.05))
    w.carve(k.cylinder((120,75,112),(120,79,112),4.4))
    for d in (-1,1):
        for h in (58,66):
            B(w,(119,h,112+d*4),(121,h+2,112+d*7),"glass")
            B(w,(120+d*4,h,111),(120+d*7,h+2,113),"glass")
        for i in (-4,4):
            B(w,(120+i,75,112+d*3),(120+i,79,112+d*3),"old_pillar")
    B(w,(118,76,106),(122,79,118),"air")
    B(w,(114,76,110),(126,79,114),"air")
    B(w,(117,52,115),(123,58,120),"old_brick")
    B(w,(119,52,115),(121,56,120),"air")
    B(w,(119,52,120),(121,56,120),"old_carved")
    B(w,(116,48,120),(124,51,122),"cliff")
    B(w,(117,51,120),(123,51,122),"old_slab")
    for i in range(8):
        p = (120+round(3*np.cos(i*np.pi/4)),55+round(3*np.sin(i*np.pi/4)),121)
        B(w,p,p,"old_slab")
    # A rail in each of the four openings under the roof: one looks out and does not walk out.
    for z in (108,116):
        B(w,(118,76,z),(122,76,z),"grating")
    for x in (116,124):
        B(w,(x,76,110),(x,76,114),"grating")
    # Everything that is needed is in this room: something has stood here that reached up
    # through the hole, and pods lie in the eastern window. Much later a ladder hangs down
    # from the sky (w_island.c), as high over the floor as a seed and its root are long.
    w.carve(k.cylinder((120,80,112),(120,82,112),2.4))
    ring(w,120,74,112)
    stump(w,120,74,112,"n",2,1)
    B(w,(124,76,111),(124,76,113),"seed")
    B(w,(125,76,111),(125,76,113),"planks")
    B(w,(124,77,111),(125,77,113),"planks")
    w.mark("signal",120.5,52,120.5,number=1)
    w.mark("shard",120.5,48,126.5,scene=1)
    spiral(w)
    # In front of the ladder from the sky, where one hangs on it, going up or coming back.
    w.mark("exit",120.5,121,113.31,world="rind",yaw=-90)
    # One long white stair, with the last tread level with the road.
    for z in range(123,137):
        h = 51-(z-122)
        B(w,(119,34,z),(121,h-1,z),"cliff")
        B(w,(119,h,z),(121,h,z),"old_slab")
        B(w,(119,h+1,z),(121,53,z),"air")
