"""Dressing shared across fronts. Work on the assembled land so a boundary
between two authors never cuts a settlement or a patch of growth in half.
"""
from stamps import *

NAMES = {'MORNING DOWNS':'EMERALD BASIN','THE HARBOUR':'THE CITADEL','THE FLATS':'THE SHALLOWS',
         'THE ROCKS':'THE CALDERA','STRIPED COUNTRY':'CRYO SPIRES','THE OLD LAND':'THE TAKEN LAND',
         'THE GOLDEN LAKE':'COOLANT LAKE','THE CORK':'RELAY','THE MOUTH':'THE MAW','THE TOWER OF DRIPS':'THE ARRAY',
         'THE LAST SEA':'ASH STRAIT','THE FUNNELS':'MAGMA FUNNELS','SEA':'THE SOUTH SEA'}


def clutch():
    """A tall, hooked pod rising among four smaller ones with luminous seams."""
    p = Picture(38,38)
    for x,y,r,h in [(-9,-9,7,11),(9,-6,7,14),(-9,7,6,16),(9,9,5,9),(0,0,8,34)]:
        u,v = p.x-x,p.y-y
        d = np.hypot(u,v)
        z = h*np.maximum(0,1-d/r)**.55
        seam = abs(u+2*np.sin(v*.6))<1.2
        p.ink(d<r,z,np.where(seam,VIOLET,np.where(u>1,14,0)),WALL_PLAIN,0)
    return p


def thorn(w,x,y):
    """Radial dark veins between the roots, keeping the road and river open."""
    p = w.around(x,y,96)
    r = p.distance(x,y)
    a = np.arctan2(p.y-y,p.x-x)
    vein = np.cos(a*9+.047*r+1.2*noise(p,29,906))
    mask = (r<68+15*vein)&(p.water==0)&(p.cover!=ROAD)&(p.cover!=MUD)
    p.paint(mask,STONE_BLACK)
    p.paint(mask&(vein>.32),MIRROR)
    put(w,clutch(),x,y)
    w.thing(THING_LAMP,x,y,0xf4e,460,z=32)


def crater(w):
    """The southwest lava outlet. A bomb can shatter the 7 m lip. The
    lowered channel below it runs straight through the enemy encampment.
    """
    p,d,t = pathfield(w,[(7010,3660),(6890,3540),(6860,3520)],56)
    u,v = local(p,6920,3570,225)
    bed = np.interp(u,[-100,-46,-24,-9,9,26,86],[336,344,347,359,359,344,336.5])
    h = bed+13*smooth(7,27,d)
    fade = smooth(43,10,d)*smooth(103,85,u)
    p.height[:] = mix(p.height,np.where(u>65,np.minimum(p.height,h),h),fade)
    p.paint(d<22,DAMP)
    wet = (u<0)&((p.water>0)|(d<22))
    p.water[wet] = np.maximum(0,352-p.height[wet])
    p.water[(d<22)&(u>=0)] = 0
    for x,y in ((6826,3541),(6887,3491)):
        thorn(w,x,y)


def dress(w):
    """Apply one material vocabulary to old survey data and new mission sites."""
    w.places[:] = [(NAMES.get(name,name),*rest) for name,*rest in w.places]
    w.things[:] = [(kind,NAMES.get(name,name),*rest) for kind,name,*rest in w.things]
    w.cover[(w.cover>=CLOTH_A)&(w.cover<=CLOTH_D)] = ICE
    w.cover[w.cover==PAPER] = ROCK
    w.cover[w.cover==WOOD] = STONE_BLACK
    p = w.window(670,3030,2930,4800)
    # Reserve open green behind the first intercept. The wooded shoulders
    # and outcrops sit off the centre line of the flight, in large patches.
    wood = noise(p,215,602)+.32*noise(p,91,693)
    rim = np.minimum(p.distance(1730,3630),p.distance(2270,3360))
    bench = (abs(rim-186)<17+7*noise(p,120,879))&(wood<.24)
    mask = (p.water==0)&np.isin(p.cover,[SAND,PEBBLES,ROCK,GRASS])&(p.y<3900)
    p.paint(mask,GRASS)
    p.paint(mask&(wood>.31),WEED_GREEN)
    p.paint(mask&(wood>.49),WEED)
    p.paint(mask&bench,GLASS)
    for x,y in ((1570,3540),(1592,3515),(2320,3534),(2354,3520)):
        put(w,shell(1,26),x,y)
    for x,y in ((477,3716),(1410,4715),(2800,3550),(5316,4188),(5970,4015),(6735,4020),
                (7320,3294),(7168,2740),(3660,1530),(7340,6750),(4318,7700)):
        thorn(w,x,y)
    crater(w)
