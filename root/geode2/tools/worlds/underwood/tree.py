"""The great tree is built in three scales. Root streets rise and dive around a
ribbed hall, vertical folds split the bole, and the same folds turn outward
again at the lip of the crown. The central air above it is reserved for flight.
"""
import numpy as np
import worldkit as k
from .garden import ring
from .land import X, Z

B = k.brick
STUMPS = ((134,120),(127,132),(113,132),(106,120),(113,108),(127,108))


def bole(w):
    """A solid heartwood core under long corkscrew flutes. The radial folds
    persist for tens of metres so they read as bark even across the valley.
    """
    x,z,y = np.ogrid[96:145,96:145,19:81]
    dx = x-120-1.3*np.sin((y-28)/12)
    dz = z-120-1.7*np.cos((y-25)/14)
    phase = np.arctan2(dz,dx)+.013*y+.09*np.sin(y/7)
    radius = np.hypot(dx,dz)
    fold = 1.45*np.cos(7*phase)+.8*np.sin(13*phase+.14*y)+.55*np.sin(21*phase)
    base = 9.8 + .038*np.maximum(0,41-y)**2 + .047*np.maximum(0,y-65)**2
    mass = radius <= base+fold
    bark = np.where((fold > .3) | (radius < base-2), k.block("oldroot"),k.block("deadwood"))
    column = w.type[96:145,96:145,19:81]
    column[mass] = bark[mass]
    # Discontinuous seams pick out the turning grain in the dark. Place them
    # on the last occupied cell of the radial surface rather than in mid-air.
    for i,angle in enumerate((.28,1.06,1.94,2.44,2.7,3.46,4.28,5.18,5.77)):
        for h in range(36+i%4,77-i%3):
            if (h+4*i)%17 in (0,1,2,3):
                continue
            a = angle-.013*(h-54)-.09*np.sin(h/7)+.06*np.sin(h/3+i)
            ray = np.arange(6,23,.25)
            u = np.rint(120+1.3*np.sin((h-28)/12)+ray*np.cos(a)).astype(int)
            v = np.rint(120+1.7*np.cos((h-25)/14)+ray*np.sin(a)).astype(int)
            cells = np.flatnonzero(mass[u-96,v-96,h-19])
            if cells.size:
                j = cells[-1]
                w.type[u[j],v[j],h] = k.block("crystal_green")


def road(w, path, r0, r1):
    """Lay the trunk of a root and two parallel raised fibres. The broad
    centre remains round and climbable even where it leaves the soil.
    """
    w.fill(k.tube(path,r0,r1,samples=4),"oldroot")
    p = np.asarray(path,float)
    tangent = np.gradient(p[:,(0,2)],axis=0)
    normal = tangent[:,::-1]*[1,-1]/np.maximum(1,np.linalg.norm(tangent,axis=1)[:,None])
    r = np.linspace(r0,r1,len(p))
    for side in (-1,1):
        fibre = p.copy()
        fibre[:,(0,2)] += side*normal*r[:,None]*.77
        fibre[:,1] += .47*r
        w.fill(k.tube(fibre,.27*r0,max(.85,.27*r1),samples=4),"deadwood")


def streets(w):
    """Three arches gather around the hall. Keep their feet apart so the
    gate, wood and buried road can each be seen between the buttresses.
    """
    road(w,[(115,47,120),(108,37,129),(104,29,134),(96,24,131),(87,28,120)],7,2)
    road(w,[(126,43,125),(132,37,141),(142,43,154),(154,53,161),(167,55,160)],7,3)
    road(w,[(118,42,127),(114,38,146),(122,29,162),(134,24,175),(141,31,194),(153,24,204)],6,2.5)
    road(w,[(124,50,119),(133,41,113),(144,33,101),(152,28,100)],6,3)
    road(w,[(117,41,112),(119,37,93),(110,27,82),(102,23,70),(95,30,62)],6,2)
    road(w,[(115,44,118),(102,37,114),(96,25,103),(84,24,96),(72,27,101)],6,2)
    road(w,[(119,53,119),(109,42,106),(100,31,101),(96,24,89)],4,1)
    road(w,[(118,38,115),(130,35,92),(125,29,71),(114,26,59),(117,32,45)],5,2)
    # Two interior grain channels. Deliberate side windows reveal the
    # separate walking surfaces from below and admit a little daylight.
    k.gallery(w,[(111,28,150),(115,31,147),(115,35,141),(116,34,135)],3,4)
    B(w,(113,35,140),(115,37,141),"air")
    k.gallery(w,[(125,28,93),(121,32,94),(119,35,96),(119,36,103)],3,4)
    B(w,(118,36,99),(122,37,100),"air")
    B(w,(119,29,97),(120,38,98),"air")
    k.ladder(w,(119,28,97),9,"oldroot")
    B(w,(118,35,99),(120,35,103),"oldroot")
    B(w,(118,36,99),(120,38,103),"air")
    for x,y,z in ((116,34,135),(119,36,103)):
        B(w,(x-1,y-1,z-1),(x+1,y-1,z+1),"oldroot")
    # Keep the original earth path open where the long northern root crosses it.
    k.gallery(w,[(122,29,84),(130,29,83),(136,30,83)],5,6)
    B(w,(125,28,81),(133,28,85),"path")
    B(w,(134,29,81),(137,29,85),"mudstone")
    # A snapped, splintered limb turns the walk toward the hall.
    k.root(w,[(98,26,135),(104,36,141),(100,42,144),(96,44,140)],3.4,1.4,branches=1)
    for x,y,z in ((108,34,130),(129,37,139),(115,35,145),(121,34,95)):
        w.fill(k.ellipsoid((x,y,z),(1.4,2,1.4)),"crystal_green")


def hall(w):
    """A vaulted convergence of three walks under the raised roots, with
    the shutter deep enough to read as the end of the central nave.
    """
    k.gallery(w,[(120,28,137),(120,28,125)],7,8)
    k.gallery(w,[(95,30,130),(105,28,136),(120,28,139),(133,28,132)],5,6)
    k.gallery(w,[(113,28,137),(104,28,127),(100,28,115),(105,28,102)],5,6)
    B(w,(114,27,130),(126,27,142),"oldroot")
    B(w,(118,27,125),(122,27,141),"old_slab")
    ring(w,120,27,137,4)
    for side in (-1,1):
        x = 120+side*5
        B(w,(x,28,132),(x,31,132),"old_pillar")
        B(w,(x,32,132),(x,32,132),"old_carved")
        B(w,(x,33,132),(x,33,132),"glowcap")
        w.fill(k.tube([(x,31,132),(x,36,133),(120,38,134)],2.2,1.5),"deadwood")
    B(w,(116,28,125),(124,36,125),"oldroot")
    B(w,(119,28,125),(121,32,125),"old_carved")
    for x in (118,122):
        B(w,(x,28,126),(x,33,126),"old_pillar")
        B(w,(x,31,126),(x,31,126),"old_carved")
    B(w,(118,33,125),(122,33,125),"old_carved")
    B(w,(119,33,126),(121,33,126),"star_out")
    w.mark("signal",120.5,28,125.5,number=1)


def shaft(w):
    """Short cross-shaft lifts with offset landings and a wider resting
    platform. Alternating ledges keep space directly over each planting site.
    """
    # A solid layer of smooth heartwood prevents free climbing beside the
    # planting shelves. A vertical seam on either side makes each stop legible.
    B(w,(115,28,115),(125,75,124),"log")
    B(w,(116,28,116),(124,76,124),"air")
    B(w,(116,27,116),(124,27,124),"oldroot")
    for i,h in enumerate((36,45,54,63,72)):
        left = i%2 == 0
        a,b = (116,119) if left else (121,124)
        B(w,(a,h-1,116),(b,h,124),"oldroot")
        B(w,(a,h,117),(b,h,117),"deadwood")
        B(w,(a,h+1,116),(a,h+1,116),"glowcap")
        B(w,(b,h+1,123),(b,h+2,123),"deadwood")
        if h == 54:
            B(w,(120,h,116),(122,h,118),"planks")
    B(w,(116,72,121),(124,72,125),"old_slab")
    B(w,(118,73,124),(122,82,131),"air")
    k.stairs(w,[(119,72,124),(119,79,131)],3,"oldroot")
    B(w,(118,80,130),(122,84,132),"air")
    # The floor before the crystal reaches over the lowest steps, so that
    # nobody who runs round it falls down the stair.
    B(w,(118,79,124),(122,79,126),"old_slab")
    # Ropes round the stairwell, open where the stair comes up, and at its
    # foot between the room of the lamp and the deep shaft beside it.
    for a,b in (((118,80,126),(122,80,126)),((123,80,126),(123,80,131)),((117,80,126),(117,80,129)),
                ((120,73,121),(124,73,121)),((119,73,116),(119,73,119))):
        B(w,a,b,"ropework")
    B(w,(116,73,121),(118,76,123),"air")


def crown(w):
    """A broad dished floor, forked open around the rim. No branch enters the
    central flight volume, and nothing in it lets one fall to the lower roads.
    """
    dx,dz = X-120,Z-120
    radius = np.hypot(dx,dz)
    angle = np.arctan2(dz,dx)
    edge = 22+1.4*np.sin(9*angle)+.8*np.cos(15*angle)
    # Its outermost ring is a lip that nobody goes over by walking backwards.
    top = 79+np.maximum(0, np.floor((radius-15)/2.8)) + 2*(radius > edge-1.7)
    underside = 66 + radius*.47 + .9*np.cos(8*angle)
    w.fill((radius <= edge)[...,None] & (k.Y >= underside[...,None]) &
           (k.Y <= top[...,None]),"oldroot")
    for i in range(10):
        a = i*np.pi/5+.11+.12*np.sin(i*2)
        def limb(r,h,turn=0):
            """Keep the fork on its own radial line until it clears the rim."""
            return (120+r*np.cos(a+turn),h,120+r*np.sin(a+turn))
        path = [limb(8,60),limb(18,71),limb(24,85),limb(26+i%3*3,100,.16),limb(34+7*np.sin(i*4),121,.28)]
        w.fill(k.tube(path,5,2),"deadwood")
        w.fill(k.tube([limb(25,87),limb(31,96,-.18),limb(48,108,-.23),limb(48+12*np.cos(i*2),119,-.28)],3,1),"oldroot")
        if i%2 == 0:
            k.cluster(w,limb(26,93),height=7,count=3,down=True)
        if i in (1,3,5,7,9):
            p = limb(19,76,.31)
            # Seen from below a well in the bark; up here only a dent.
            w.carve(k.cylinder((p[0],61,p[2]),(p[0],77,p[2]),1.6))
            w.carve(k.cylinder((p[0],80,p[2]),(p[0],83,p[2]),1.6))
    # The dents have bitten into the lip here and there.
    lip = ((radius <= edge) & (radius > edge-1.7))[...,None] & (k.Y >= 79) & (k.Y <= top[...,None])
    w.fill(lip & (w.type == 0),"oldroot")
    # An old callus below the first fork sheds vertical handholds, so the
    # continuous bark climb ends at the roads. The shaft carries the way on.
    collar = (radius < 32)[...,None] & (k.Y >= 48) & (k.Y <= 58)
    bark = (w.type == k.block("oldroot")) | (w.type == k.block("deadwood"))
    w.fill(collar & bark,"log")
    w.carve((radius < 16)[...,None] & (k.Y >= 80) & (k.Y < 104))
    # Walks of exposed end grain tie the six cut stumps to the centre.
    for x,z in STUMPS:
        for u,v in np.rint(np.linspace((120,120),(x,z),20)).astype(int):
            if np.hypot(u-120,v-120) > 4 and not (118 <= u <= 122 and v >= 124):
                B(w,(u,79,v),(u,79,v),"deadwood")
    w.fill(k.torus((120,79,120),4,.65),"old_slab")
    B(w,(118,80,118),(122,86,122),"crystal_green")
    B(w,(119,80,119),(121,84,121),"air")
    B(w,(120,80,118),(120,83,118),"glass")
    B(w,(120,80,122),(120,83,122),"glass")
    # Three dark stars on each side, over the windows as over the door below:
    # the queen gives them their light back (w_underwood.c).
    for i in (-1,0,1):
        for x,z in ((120+i,118),(120+i,122),(118,120+i),(122,120+i)):
            B(w,(x,85,z),(x,85,z),"star_out")
    for i,(x,z) in enumerate(STUMPS):
        B(w,(x-1,80,z-1),(x+1,81,z+1),"deadwood")
        w.mark("signal",x+.5,82,z+.5,number=10+i)
    B(w,(124,80,121),(124,80,121),"lantern")
    w.mark("heart",120.5,80,120.5)
    w.mark("prop",120.5,80,120.5,model="gardener",yaw=90)


def build(w):
    """Cut all interiors after the buttresses have joined the tree."""
    bole(w)
    streets(w)
    crown(w)
    hall(w)
    shaft(w)
    # The pendant clusters grow from shoulders, never in open air.
    for a,b in [((100,74,134),(107,72,129)), ((104,65,132),(110,64,126)),
                ((111,57,130),(114,57,125)), ((104,61,127),(112,61,123))]:
        w.fill(k.capsule(a,b,1.75),"log")
    for pt in [(104,65,132),(100,74,134),(111,51,115),(111,57,130),(104,61,127)]:
        k.cluster(w,pt,height=6,count=3,down=True)
    # Accents on the weather side of the roots. The western Y is seen from
    # the landing, with the second rising behind it when viewed from the caps.
    for path in [[(106,42,126),(110,50,126),(110,59,124),(106,65,127),(104,69,132)],
                 [(110,58,124),(106,65,122),(100,75,120),(97,83,118)],
                 [(112,39,110),(113,51,112),(115,57,111),(115,65,106),(112,70,103)],
                 [(133,41,130),(130,56,126),(133,64,127),(138,72,130)]]:
        w.fill(k.tube(path,1.4,.95),"crystal_green")
        for point in path[1::2]:
            B(w,point,point,"star")
