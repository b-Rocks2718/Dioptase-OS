"""A long shelf of white sand in the west falls away abruptly into a deep
sound. Three broken rows of arches cross the horizon between the two banks.
The dome of rock flattens over the eastern cliff.
"""
import numpy as np
import worldkit as k

X,Z = np.ogrid[:240,:240]
B = k.brick
LEVEL = 44


def dist(x,z):
    """Horizontal radius in blocks from the axis of a stack or shaft."""
    return np.hypot(X-x,Z-z)


def basin(w):
    """Use independent wall and ceiling contours to keep a tall navigable
    shoreline. The drowned town has a much quieter floor than the open sea.
    """
    ripple = k.noise(X,Z,scale=23,seed=31,octaves=2)
    r = dist(120,120)
    wall = r+5*ripple+1.5*np.sin(Z/6)+2*np.sin(X/8)
    rise = np.maximum(0,wall-63)
    roof = 119+6*k.noise(X,Z,scale=34,seed=39)-rise**2*.017
    roof = np.maximum(roof,116-.16*dist(198,126))
    shape = wall[...,None]+.0016*(k.Y.astype(float)-53)**2
    w.type.fill(k.block("rind_black"))
    for margin,hue in ((9,"blue"),(5,"opal"),(4,"blue")):
        w.fill((shape<110+margin)&(k.Y<roof[...,None]+margin),"rind_"+hue)
    open_sea = (shape<110)&(k.Y<roof[...,None])
    w.carve(open_sea)
    h = np.maximum(13+5*ripple,39-1.02*np.maximum(0,X-78)+3*ripple)
    h = np.maximum(h,23-np.maximum(0,dist(120,60)-44)*.46)
    h = np.maximum(h,16-np.maximum(0,r-101)*.4)
    h = np.minimum(h,5+.64*dist(193,166))
    h = np.minimum(h,5+.8*np.maximum(0,r-22))
    h = np.rint(h).astype(int)
    w.fill(open_sea & (k.Y<=h[...,None]),"slate")
    w.fill(open_sea & (k.Y==h[...,None]) & (h[...,None]>=22),"seabed")
    w.fill((k.Y<LEVEL)&(w.type==0),"water")
    # Keep the boundary well away from each destination. The heart occupies
    # the tower footprint and the stretch of deep water over the galleries.
    w.region[:] = np.where(Z<91+.23*(X-115)+4*ripple,2,np.where(X<134+5*ripple,1,3))
    w.region[r<27] = 0
    for x,z in ((48,147),(71,192),(119,70),(145,58),(179,98),(200,144),(106,168),(152,155)):
        k.cluster(w,(x,round(roof[x,z])+2,z),"blue",height=15,count=5,down=True)
    for x,z in ((118,189),(96,186),(111,165),(141,147),(166,132),(95,137),(64,143),(82,92)):
        k.cluster(w,(x,h[x,z]-1,z),"blue",height=7,count=3)


def tower(w):
    """Twelve stone ribs hold a round tank. Through each opening under it
    one sees a long arc of the far wall or another line of arches.
    """
    w.fill(k.cone((120,4,120),(120,44,120),31,9),"chalk")
    w.fill(k.cylinder((120,43,120),(120,62,120),8.55),"old_brick")
    for i in range(12):
        a = np.pi*i/6
        x,z = round(120+7*np.cos(a)),round(120+7*np.sin(a))
        B(w,(x-1,44,z-1),(x+1,78,z+1),"old_pillar")
        B(w,(x-1,70,z-1),(x+1,72,z+1),"old_carved")
        if i%3==1:
            B(w,(x,67,z),(x,68,z),"old_window")
    w.fill(k.cylinder((120,63,120),(120,76,120),4.5),"chalk")
    for h,top,r,mat in [(45,46,10,"tidestone"),(60,61,10,"old_slab"),
                        (75,77,11,"old_slab"),(78,86,13,"tidestone"),(86,88,14,"old_carved")]:
        w.fill(k.cylinder((120,h,120),(120,top,120),r),mat)
    w.fill(k.cylinder((120,79,120),(120,86,120),11.5),"water")
    w.carve(k.cylinder((120,87,120),(120,89,120),11.5))
    for i in range(8):
        a = np.pi*(i+.5)/4
        x,z = round(120+13*np.cos(a)),round(120+13*np.sin(a))
        B(w,(x,78,z),(x,86,z),"brass")
        B(w,(x,81,z),(x,82,z),"old_window")
    for d in (-1,1):
        w.fill(k.tube([(120+8*d,35,121),(120+8*d,46,125),(120+6*d,56,126)],2,1),"chalk")
    k.cluster(w,(120,46,129),"blue",height=8,count=4)


def channel(w,dx,dz):
    """Build a falling channel with two dry treads between raised rims.
    Each arch has a dark keystone and thick feet below the water.
    """
    def run(t,y,side,t2,y2,side2,mat):
        """Rotate the same course into one of the three cardinal directions."""
        B(w,(120+dx*t-dz*side,y,120+dz*t+dx*side),
          (120+dx*t2-dz*side2,y2,120+dz*t2+dx*side2),mat)
    west = dx<0
    end = 54 if west else (76 if dx else 65)
    for t in range(8,end+1):
        h = 62-t//6
        if west and 22<=t<=32 or dx>0 and 39<=t<=43 or dz<0 and 49<=t<=54:
            continue
        # Portals repeat every fourteen blocks. The voussoirs thicken
        # over each abutment, leaving the underside of the crown thin.
        edge = abs((t-7)%14-7)
        drop = (7,5,4,3,2,1,1,1)[edge]
        run(t,h-1-drop,-1,t,h,2,"old_brick")
        for side in (-1,2):
            run(t,h,side,t,h+1,side,"old_slab")
        run(t,h,0,t,h,1,"tidestone")
        if edge<=1:
            run(t,13,-1,t,h-2,2,"old_pillar")
            run(t,18,-2,t,43,3,"tidestone")
            run(t,h-8,-2,t,h-7,3,"old_carved")
        if edge==7:
            run(t,h-2,-1,t,h-2,2,"old_carved")
    if west:
        # The missing three treads end at the spout. A removable two-block
        # stop closes both lanes. The head is broad enough to carry a spring.
        run(49,55,0,49,55,1,"chalk")
        run(33,58,-1,33,58,2,"old_carved")
        run(59,35,-2,59,52,-2,"old_pillar")
        run(59,35,3,59,52,3,"old_pillar")
        run(59,52,-2,59,52,3,"tidestone")
        run(58,52,-1,61,52,2,"tidestone")
        run(58,53,-1,61,53,-1,"old_slab")
        run(58,53,2,61,53,2,"old_slab")
        run(61,52,0,61,52,1,"air")
        run(61,53,0,61,53,1,"old_slab")
        # The lost beds can be laid against the surviving far kerb.
        # A low timber shelf gives a side view of the broken course.
        B(w,(62,52,118),(66,54,118),"old_slab")
        B(w,(62,51,121),(66,51,123),"planks")
        for x in (62,66):
            B(w,(x,40,123),(x,51,123),"log")
        for x in range(67,71):
            B(w,(x,52,122),(x,54,123),"old_brick")
            B(w,(x,55,123),(x,56,123),"chalk")
        B(w,(66,52,122),(66,53,123),"old_slab")
        B(w,(65,52,122),(65,52,123),"old_slab")
        B(w,(62,52,123),(62,52,123),"lantern")
