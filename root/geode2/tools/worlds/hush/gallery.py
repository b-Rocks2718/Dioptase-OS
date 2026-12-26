"""An ivory thread runs down the centre of the dark gallery. The first
bend has paired niches, the second has just one, and at the third the
thread ends where the soft floor begins.
"""
import worldkit as k
from .shell import B, one, sun, hall


def pier(w,x,z,h=48):
    """A pale foot and a stepped capital make the edges readable by touch."""
    B(w,(x-1,34,z-1),(x+1,34,z+1),"old_carved")
    B(w,(x,35,z),(x,h,z),"ivory")
    B(w,(x-1,h-3,z-1),(x+1,h,z+1),"old_pillar")
    B(w,(x-1,h-4,z),(x+1,h-4,z),"ivory")
    B(w,(x,h-4,z-1),(x,h-4,z+1),"ivory")


def niche(w,x,z,d,moving=False):
    """Set the same pale figure in every recess. Only one can step out."""
    B(w,(x-d,34,z-2),(x+2*d,40,z+2),"felt")
    B(w,(x-d,34,z-1),(x+d,39,z+1),"air")
    B(w,(x-d,33,z-1),(x+d,33,z+1),"ivory")
    B(w,(x-d,40,z-1),(x-d,40,z+1),"ivory")
    p=(x+.5,34,z+.5)
    yaw=180 if d==1 else 0
    if moving:
        w.mark("creature",*p,kind=6,yaw=yaw)
    else:
        w.mark("prop",*p,model="still_one",yaw=yaw)


def turns(w):
    """Keep the inlay within one stride of each intended standing place."""
    B(w,(39,33,120),(48,33,120),"ivory")
    B(w,(48,33,85),(48,33,120),"ivory")
    B(w,(48,33,85),(69,33,85),"ivory")
    B(w,(69,33,85),(69,33,92),"ivory")
    for z in (116,108,100,92,84):
        for x in (43,53):
            if z!=84 or x==43:
                pier(w,x,z)
    for z in (112,104,96):
        for x,d in ((40,-1),(56,1)):
            niche(w,x,z,d)
    for x in (54,61,68):
        for z in (80,90):
            if x!=68 or z!=90:
                pier(w,x,z)
    niche(w,76,85,1,True)
    B(w,(63,33,93),(75,33,108),"felt")
    for x in (64,74):
        for z in (94,102):
            pier(w,x,z)
    for z in (94,102):
        B(w,(64,43,z),(74,44,z),"ivory")
    B(w,(63,34,96),(64,35,100),"old_carved")
    B(w,(63,36,96),(64,40,100),"felt")
    B(w,(64,35,97),(65,35,99),"ivory")
    one(w,(65,36,98),"bell2")
    w.mark("shard",70.5,34,93.5,scene=10)
    w.mark("mote",56.5,34,104.5,number=1)
    # A walk behind the singers' stalls leads to a small practice room.
    B(w,(58,34,94),(61,38,115),"air")
    B(w,(52,34,110),(59,37,110),"air")
    B(w,(56,34,114),(60,39,121),"air")
    B(w,(56,33,114),(60,33,121),"felt")
    B(w,(57,34,121),(59,34,121),"ivory")
    w.mark("prop",58.5,34,119.5,model="stool",yaw=90)
    w.mark("keepsake",58.5,35,121.5,number=5)
    w.mark("mote",59.5,34,94.5,number=2)


def well(w):
    """Successive stone rings frame a drop of thirty. The pale line that runs
    through the gallery goes around it to the bridge, and at the bottom it
    leads to the way out: a net of rope under a gate that stands in the rim.
    """
    x,z=78,123
    for a in (65,91):
        for b in (111,119,127,135):
            pier(w,a,b,51)
    for a in (71,78,83):
        pier(w,a,136,51)
    for r,mat in ((10,"nightglass"),(9,"ivory"),(8,"nightglass"),(7,"old_carved")):
        w.fill(k.cylinder((x,33,z),(x,33.1,z),r),mat)
    w.fill(k.cylinder((x,33,z),(x,34,z),6.5),"ivory")
    for y in range(5,34,5):
        w.fill(k.cylinder((x,y,z),(x,y+1,z),6),"ivory" if y%10 else "nightglass")
    w.carve(k.cylinder((x,4,z),(x,34,z),5.5))
    for a,b in ((-5,-2),(5,-2),(-5,2),(5,2),(-2,-5),(2,-5)):
        B(w,(x+a,4,z+b),(x+a,33,z+b),"old_pillar")
    B(w,(74,4,119),(82,4,127),"air")
    B(w,(84,4,121),(84,36,125),"air")
    B(w,(78,3,123),(85,3,123),"ivory")
    B(w,(85,4,123),(85,33,123),"ivory")
    for c in (122,123,124):
        k.ladder(w,(84,4,c),30)
    for post,rope in ((120,121),(126,125)):
        B(w,(84,34,post),(84,37,post),"old_pillar")
        k.ladder(w,(84,33,rope),4)
    B(w,(84,37,120),(84,37,126),"old_pillar")
    # Whoever comes over the soft floor finds the line again and follows it
    # round the rim.
    B(w,(67,33,109),(67,33,132),"ivory")
    B(w,(67,33,132),(85,33,132),"ivory")
    B(w,(78,33,130),(78,33,132),"ivory")
    # A bridge leads out to an empty console under the bell of crystal. What
    # falls from it lands there, on a level with the eye of whoever stands
    # at the rim.
    B(w,(77,33,122),(79,34,129),"nightglass")
    B(w,(78,34,125),(78,34,129),"ivory")
    one(w,(78,35,123),"old_carved")
    sun(w,1,x,43,z,52)
    w.mark("mote",78.5,4,123.5,number=3)
    w.mark("creature",70.5,34,133.5,kind=6,yaw=-90)
    # The black glass walkway resumes on the far side, ending at the Nave.
    B(w,(87,33,71),(87,33,123),"nightglass")
    for n in range(73,124,4):
        one(w,(87,33,n),"ivory")


def build(w):
    """Give the player a post just before each change of surface."""
    turns(w)
    well(w)
    # A second way around the well goes to the southern threshold. Leave
    # a full seven-wide passage between the last piers of the colonnade.
    hall(w,81,139,89,151)
    for z in (140,146):
        B(w,(81,34,z),(81,45,z),"ivory")
        B(w,(89,34,z),(89,45,z),"ivory")
        B(w,(82,43,z),(88,45,z),"old_carved")
    B(w,(85,33,128),(85,33,152),"ivory")
    B(w,(86,33,152),(116,33,152),"ivory")
    for n,(x,z,yaw) in enumerate(((40,123,-40),(58,87,0),(87,118,-90)),1):
        w.mark("lamp",x+.5,34,z+.5,number=n,next=n+1,next2=9 if n==3 else 0,yaw=yaw)
    w.mark("flower",40.5,34,122.5,number=1)
    w.mark("flower",86.5,34,118.5,number=2)
