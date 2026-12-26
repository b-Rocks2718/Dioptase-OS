"""A slide cut through a row of workshops. Follow the alternating openings and
blind brick ends to a circular shaft of daylight. Below the line of the roofs
the stores are almost intact, their doors still facing the buried street.
"""
import numpy as np
import worldkit as k
from .garden import ring, stump, sun
from .land import walk, X, Z

B = k.brick


def dig(w, points, width=3, height=5):
    """Bore a winding passage with a continuous compacted floor and worn lip."""
    k.gallery(w,points,width,height)
    spline = k.spline(points)
    for a,b in zip(spline,spline[1:]):
        for x,y,z in np.rint(np.linspace(a,b,round(np.linalg.norm(a-b)*2)+2)).astype(int):
            r = width//2
            B(w,(x-r,y-1,z-r),(x+r,y-1,z+r),"mudstone")
            B(w,(x-r,y,z-r),(x+r,y+height-2,z+r),"air")
            B(w,(x,y-1,z),(x,y-1,z),"loam")


def store(w, x, y, z, size=6):
    """A steep tiled roof pokes through the overburden above two storeys.
    Broken glass and soil in the rafters leave a clear central work floor.
    """
    r = size
    B(w,(x-r,y-1,z-r),(x+r,y+12,z+r),"old_brick")
    B(w,(x-r+1,y,z-r+1),(x+r-1,y+11,z+r-1),"air")
    B(w,(x-r+1,y-1,z-r+1),(x+r-1,y-1,z+r-1),"old_tile")
    for side in (-1,1):
        u = x+side*(r-1)
        B(w,(u,y,z-r+2),(u,y+2,z+r-2),"shelf")
        B(w,(u,y+3,z-1),(u,y+3,z),"clay")
        for v in (z-r,z+r):
            B(w,(u,y,v),(u,y+12,v),"beam")
            B(w,(u-side,y+7,v),(u-2*side,y+9,v),"glass")
        B(w,(u,y+5,z-r+1),(u-2*side,y+5,z+r-1),"planks")
    for i in range(r+2):
        B(w,(x-r-1+i,y+12+i,z-r-1),(x+r+1-i,y+12+i,z+r+1),"old_roof")
    # The flue is wide enough for whoever climbs the rope in it, from the
    # hearth up into the open above the roof.
    B(w,(x+2,y,z+1),(x+4,y+21,z+4),"old_brick")
    B(w,(x+3,y+1,z+2),(x+3,y+22,z+3),"air")
    B(w,(x+3,y+1,z+1),(x+3,y+3,z+1),"air")
    B(w,(x+1,y+20,z),(x+5,y+20,z+5),"old_carved")
    B(w,(x+3,y+20,z+2),(x+3,y+21,z+3),"air")
    k.ladder(w,(x+3,y+1,z+3),20,"ropework")
    B(w,(x-3,y,z+2),(x-1,y,z+3),"planks")
    B(w,(x-2,y+1,z+3),(x-2,y+1,z+3),"glowcap")


def breach(w):
    """Cross a transverse hall between a broken north partition and a thin
    wall to the south. The straight lane across the path belongs to the grub.
    """
    B(w,(148,34,84),(164,42,96),"old_brick")
    B(w,(147,35,85),(165,41,95),"air")
    B(w,(148,34,85),(164,34,95),"old_slab")
    for x in (149,155,163):
        B(w,(x,41,85),(x,41,95),"beam")
        for z in (85,95):
            B(w,(x,35,z),(x,40,z),"old_pillar")
    B(w,(153,35,83),(157,37,85),"air")
    B(w,(155,38,84),(157,38,84),"air")
    dig(w,[(155,35,84),(155,35,80),(152,35,75)],3,4)
    for x,z in [(153,86),(155,86),(156,87),(153,85),(152,88)]:
        B(w,(x,35,z),(x,35,z),"old_brick")
    # The first noise breaks the north partition across the player's path.
    B(w,(153,35,84),(157,38,84),"old_brick")
    for z in (86,94):
        B(w,(152,35,z),(152,35,z),"old_slab")
        B(w,(152,36,z),(152,36,z),"glowcap")
    B(w,(154,35,83),(154,35,83),"old_brick")
    B(w,(154,36,83),(154,36,83),"glowcap")
    B(w,(163,36,94),(163,36,94),"glowcap")
    B(w,(163,35,94),(163,35,94),"old_brick")


def silo(w):
    """Four climbs on one vertical line. The core passes the grate at y=83.
    The west and east approach bores both end at a two-block-thick wall.
    """
    x,z = 183,126
    w.carve(k.cylinder((x,44,z),(x,92,z),12))
    w.fill(k.cylinder((x,41,z),(x,43,z),12),"mudstone")
    w.fill(k.cylinder((x,44,z),(x,83,z),6.5),"old_brick")
    w.carve(k.cylinder((x,44,z),(x,82,z),4.5))
    for h in (50,60,70,80):
        w.fill(k.cylinder((x,h,z),(x,h+1,z),7.3),"old_carved")
        w.carve(k.cylinder((x,h,z),(x,h+1,z),4.5))
    # One-block viewing slots leave the noise line through the wall intact.
    for side in (-1,1):
        for j in (-2,2):
            u = x+side*6
            B(w,(min(x,u),45,z+j),(max(x,u),45,z+j),"air")
            # The north slots look directly across the tops of the shelves.
            h = 46 if side < 0 else 45
            B(w,(x+j,h,min(z,z+side*6)),(x+j,h,max(z,z+side*6)),"air")
    ring(w,x,44,z,3)
    # Its splinters stand away from the shelf with the seeds.
    stump(w,x,44,z,"s")
    for h, side in ((55,1),(66,-1),(77,1)):
        v = z+side*2
        B(w,(x-2,h,v),(x+2,h,v+side),"old_slab")
        B(w,(x-1,h,v+side),(x+1,h,z+5*side),"old_slab")
        B(w,(x,h-2,z+4*side),(x,h-1,z+4*side),"old_pillar")
        B(w,(x+2,h+1,v),(x+2,h+1,v),"clay")
        B(w,(x+2,h+2,v),(x+2,h+2,v),"seed")
        B(w,(x-2,h+1,v+side),(x-2,h+1,v+side),"glowcap")
    # Fit the shelf flush with the wall. A one-cell slot behind the pots
    # is easy to fall into and too deep to leave without digging.
    B(w,(x-2,44,z-4),(x+2,45,z-3),"shelf")
    B(w,(x-2,46,z-3),(x,46,z-3),"seed")
    B(w,(x+1,46,z-3),(x+1,46,z-3),"glowcap")
    w.fill(k.cylinder((x,82,z),(x,83,z),6.5),"grating")
    B(w,(x,82,z),(x,83,z),"air")
    # A climber needs headroom beside the third root to plant on its end.
    # The high rim still prevents a fall down the shaft from above.
    B(w,(x+1,82,z),(x+1,87,z),"air")
    for dx,dz in ((2,0),(-1,0),(0,1),(0,-1),(1,1),(1,-1)):
        B(w,(x+dx,84,z+dz),(x+dx,87,z+dz),"grating")
    for side in (-1,1):
        u = x+side*7
        for offset in (-3,3):
            B(w,(u,44,z+offset),(u,50,z+offset),"old_pillar")
            B(w,(u,47,z+offset),(u,47,z+offset),"old_window")
        B(w,(x+side*6,47,z-2),(x+side*6,47,z+2),"old_carved")
    # Rungs are set away from the two sight slots. The earthen rim has its
    # own handhold so a fall into the annulus never costs a seed.
    k.ladder(w,(183,44,134),41)
    k.ladder(w,(174,44,132),18,"oldroot")
    B(w,(182,83,132),(184,83,133),"old_slab")
    sun(w,x,96,z,3)
    w.fill(k.tube([(187,114,126),(184,107,124),(183,99,126)],2,1),"deadwood")


def build(w):
    """Two routes to the silo skirt a solid core. A third follows the chimney
    stair to the light and looks back down onto the grating.
    """
    apron = np.hypot((X-181)*.96,(Z-120)*.68)
    # Keep the long bores below a substantial roof even at the slide margins.
    stone = np.clip(62-(apron-37)*1.55, 29, 58)
    apron_mask = (apron < 56) & (X >= 136)
    w.fill(apron_mask[...,None] & (k.Y <= stone[...,None]) & (k.Y > 25), "loam")
    w.fill(apron_mask[...,None] & (k.Y <= stone[...,None]-4) & (k.Y > 25), "mudstone")
    for x,z in ((157,95),(195,153),(191,81)):
        k.vein(w,(x-7,36,z-8),(x+8,52,z+9),"gravel","mudstone")
    store(w,174,41,103)
    store(w,161,43,145)
    store(w,204,44,108,5)
    store(w,196,45,156)
    breach(w)
    walk(w,[(111,27,85),(127,28,83),(136,29,83)],4)
    dig(w,[(130,29,83),(139,30,83),(143,32,88),(148,35,90)],5,7)
    dig(w,[(164,35,90),(169,38,92),(174,41,99),(174,41,106)],3,5)
    dig(w,[(174,41,107),(170,41,114),(163,42,118),(161,44,126),(174,44,126)],3)
    dig(w,[(165,44,126),(157,43,134),(159,43,144),(161,43,148)],3)
    dig(w,[(192,44,126),(203,44,126),(209,44,118),(204,44,108)],3)
    dig(w,[(204,44,107),(199,44,98),(187,42,96),(177,41,103)],3)
    dig(w,[(201,44,126),(207,44,137),(202,45,149),(195,45,156)],3)
    dig(w,[(194,45,156),(178,43,149),(163,43,145)],3)
    # The passage has cut through the foot of a flue. Its rope still hangs down to the hand.
    B(w,(207,45,111),(207,48,111),"ropework")
    # The two high passes meet at an exposed, broken chimney top.
    dig(w,[(160,43,148),(151,45,151),(147,48,158),(154,53,165),(161,58,163),(167,59,153)],5)
    walk(w,[(167,58,153),(166,58,147),(167,58,138),(171,58,128)],3,"path")
    k.ladder(w,(164,44,150),16,"oldroot")
    B(w,(163,44,151),(165,63,152),"air")
    B(w,(162,58,151),(168,58,153),"old_slab")
    B(w,(164,58,151),(165,58,151),"air")
    silo(w)
    # A shelf beside the chimney looks over the exposed masonry in the pit.
    B(w,(165,59,140),(173,65,152),"air")
    B(w,(166,58,141),(171,58,152),"loam")
    B(w,(165,58,150),(168,58,153),"old_slab")
    B(w,(165,58,151),(165,58,151),"air")
    B(w,(224,44,81),(224,46,81),"mudstone")
    # Reveal worked stone and fungi at turns, never in the blind stretches.
    for x,y,z in [(140,31,81),(166,37,92),(166,43,117),(159,44,138),
                  (207,45,117),(198,45,129),(186,43,150),(151,48,156)]:
        B(w,(x,y,z),(x,y,z),"glowcap")
    for x,y,z in [(140,31,81),(166,43,117),(207,45,117)]:
        B(w,(x,y-1,z),(x,y-1,z),"mudstone")
    # Loose aggregate left against a newly cut roof settles before play.
    from worldkit.terrain import SOLID, shift
    for _ in range(4):
        loose = (w.type == k.block("gravel")) & ~shift(SOLID[w.type],2,1)
        w.fill(loose,"mudstone")
