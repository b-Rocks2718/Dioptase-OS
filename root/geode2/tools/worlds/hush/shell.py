"""Cut rooms out of violet rock. A broad level ambulatory connects north,
east and south. Three bends keep the entrance quiet even when the great
spaces are busy. All distances use the same floor datum of 34 at the feet.
"""
import numpy as np
import worldkit as k

B = k.brick
X,Z = np.ogrid[:240,:240]
R = np.hypot(X-120,Z-120)


def one(w,p,material):
    """Fit a single bell or inlaid block."""
    B(w,p,p,material)


def hall(w,x,z,u,v,h=12,floor="nightglass"):
    """A clear rectangular passage with its own sounding surface."""
    B(w,(x,34,z),(u,33+h,v),"air")
    B(w,(x,33,z),(u,33,v),floor)


def sun(w,n,x,y,z,roof):
    """A hung crystal bell with a dark hollow under the flared lip."""
    B(w,(x,y+2,z),(x,roof,z),"iron")
    for h,r in ((y+2,1),(y+1,1.6),(y,2.1),(y-1,2.5)):
        w.fill(k.cylinder((x,h,z),(x,h+.1,z),r),"crystal_violet")
    B(w,(x-1,y-1,z-1),(x+1,y-1,z+1),"air")
    one(w,(x,y,z),"star")
    one(w,(x,y-1,z),"ivory")
    w.mark("sun",x,y,z,region=n)


def arrival(w):
    """Descending bands of pale stone narrow down to a black threshold."""
    B(w,(27,40,115),(39,50,125),"air")
    B(w,(27,39,115),(32,39,125),"old_tile")
    B(w,(26,40,118),(26,46,122),"old_carved")
    B(w,(26,40,119),(26,45,121),"nightglass")
    B(w,(26,40,120),(26,45,120),"ivory")
    for i in range(7):
        x=32+i
        B(w,(x,40-i,115),(x,50-i,125),"air")
        B(w,(x,39-i,115),(x,39-i,125),"old_tile")
        B(w,(x,39-i,116+i//2),(x,39-i,124-i//2),"ivory" if i<4 else "nightglass")
        for z in (115,125):
            B(w,(x,40-i,z),(x,42-i,z),"old_slab")
    hall(w,39,113,54,127,15)
    w.mark("exit",28.5,40,120.5,world="island")
    w.mark("start",30.5,40,120.5)


def first_bell(w):
    """The one that somebody will strike, in its stand at the foot of the stair, with a
    clapper beside it. It stands left of the way on the border of two halls, so it is put up
    after both. Straight ahead one looks through a tall slit in the rock at a place where
    something falls and sounds. There is no way through to it."""
    z = 117
    B(w,(42,34,z-2),(44,34,z+2),"old_carved")
    for a in (z-2,z+2):
        B(w,(44,35,a),(44,40,a),"old_pillar")
    B(w,(43,40,z-2),(44,40,z+2),"ivory")
    B(w,(43,38,z-1),(43,39,z+1),"brass")
    B(w,(43,37,z-2),(43,37,z+2),"brass")
    B(w,(43,36,z),(43,48,z),"iron")
    one(w,(43,35,z),"bell0")
    B(w,(42,35,z+1),(42,35,z+2),"brass")
    one(w,(42,35,z+2),"ivory")
    B(w,(55,35,120),(60,42,123),"air")
    B(w,(57,35,120),(57,42,123),"wired_glass")
    for a in (119,124):
        B(w,(54,34,a),(54,43,a),"old_pillar")
    B(w,(54,43,119),(54,43,124),"ivory")


def build(w):
    """Keep the west well apart from the wide returning approaches."""
    w.type.fill(k.block("rind_black"))
    B(w,(19,3,20),(206,84,224),"rind_violet")
    B(w,(23,3,25),(201,77,220),"violetrock")
    w.region[:] = np.where(Z<91,2,np.where(Z>149,3,1))
    w.region[:78,:] = 1
    w.region[:78,150:] = 3
    w.region[R<=25] = 0
    arrival(w)
    hall(w,41,79,55,120,15)
    hall(w,48,79,75,91,15)
    hall(w,63,85,75,121,15)
    hall(w,61,107,93,139,18,"old_tile")
    hall(w,83,60,91,115)
    hall(w,80,32,160,76,34,"old_tile")
    hall(w,83,79,159,89,16)
    hall(w,152,54,162,189,16)
    hall(w,79,148,162,158,15)
    hall(w,61,159,192,215,27,"ash")
    # The upper and lower doors sit on the inside of short rock necks.
    w.carve(k.cylinder((120,34,120),(120,64,120),25))
    for z,t in ((89,100),(140,148)):
        hall(w,115,z,125,t,12)
    for z in (95,145):
        B(w,(115,34,z),(125,45,z),"gate")
    first_bell(w)
    # The bells that the three suns wait for, where they hang at first.
    for n,(x,y,z) in enumerate(((65,36,98),(151,48,44),(120,35,181)),81):
        w.mark("signal",x,y,z,number=n)
    # Where the pale line turns there is a glint in it, so faint that it lights nothing.
    for x,y,z in ((32,40,120),(39,34,120),(48,34,120),(48,34,85),(69,34,85),(69,34,92),
                  (67,34,109),(67,34,132),(78,34,132),(85,34,132),(85,34,152),(116,34,152),
                  (87,34,123),(87,34,73),(141,34,153),(120,34,153),(120,34,137)):
        w.mark("signal",x+.5,y,z+.5,number=90)
    w.mark("creature",157.5,34,108.5,yaw=90,kind=8)
