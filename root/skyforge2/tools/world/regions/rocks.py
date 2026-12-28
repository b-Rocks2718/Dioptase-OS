"""The black shelves. A broken amphitheatre cradles the high pool, with narrow
ledges for settlements and a chain of deeper, lower pools towards the surf.
Keep the two river beds from ways.py and give the south fork an escape to sea.
"""
from stamps import *
from ways import WAYS

BOUNDS = (4760,960,8192,5012)
FEATHER = 64
HIGH_POOL = (7050,3700)
# A low saddle above the wash. Both mouths of the main valley stay open.
FORK = [(6325,3357,313.7),(6280,3270,323),(6200,3140,286),
        (6010,3060,262),(5880,2910,238),(5830,2790,226)]


def basin(w,x,y,r,level,depth,seed):
    """A scalloped rock lip with colonies of green weed around a submerged bench."""
    p = w.around(x,y,r*1.66)
    n = fractal(p,r*.64,3,seed)
    d = p.distance(x,y)/r+.095*n
    h = level+10+12*n-depth*smooth(1,.54,d)-10*smooth(.52,.37,d)
    h = terraces(h,4,.46)
    p.height[:] = mix(p.height,h,smooth(1.55,1.09,d))
    p.water[d<1.5] = 0
    p.paint(d<1.31,ROCK)
    p.paint((d<1.09)&(d>.68)&(n<.12),WEED_GREEN)
    p.paint((d<.68)&(n<.5),PEBBLES)
    p.lake(x,y,level)


def stacks(w,x,y,r,h,n,seed):
    """An eroded cluster of polygonal columns, broad at the feet and split at the top."""
    rng = np.random.default_rng(seed)
    base = w.z(x,y)
    for i in range(n):
        a = i*2.4
        t = math.sqrt(i/n)
        cx,cy = x+r*t*math.cos(a),y+r*t*math.sin(a)
        width = r*rng.uniform(.14,.35)
        p = w.around(cx,cy,width*1.3)
        u,v = local(p,cx,cy,19)
        d = np.maximum(abs(v),abs(u)*.866+abs(v)*.5)/width
        z = base+h*(1-.72*t)*rng.uniform(.77,1.1)
        z = z-7*d-9*np.floor(3*d)
        m = (d<1)&(z>p.height)&(p.water==0)
        p.height[m] = z[m]
        p.paint(m,ROCK)
        p.paint(m&(d<.45),PEBBLES)


def crown(w):
    """A broad pool under the broken crown. Two seams of lighter crust betray the exits."""
    x,y = HIGH_POOL
    p = w.around(x,y,275)
    r = p.distance(x,y)
    a = np.arctan2(p.y-y,p.x-x)
    n = fractal(p,93,3,207)
    rim = 129+8*n+8*np.cos(5*a)
    p.water[:] = 0
    p.height[:] = mix(p.height,323+12*smooth(30,107,r)+26*smooth(rim-18,rim+19,r),
                      smooth(175,137,r))
    p.paint(r<171,ROCK)
    p.paint((r<115)&(n>.4),WEED_GREEN)
    # A stone diaphragm crosses each saddle. The surrounding shelves can be
    # opened anywhere with the Claw, and their exposed seams take a smaller drop.
    p.paint((r>118)&(r<255)&(p.x<7000),DAMP)
    p.paint((r>190)&(r<221),ROCK)
    p.paint((r>190)&(r<221)&((abs(p.y-3710)<30)|(abs(p.x-p.y-3340)<38))&(p.x<7000),CRUST)
    p.lake(x,y,352)
    for angle in range(-62,133,13):
        a = math.radians(angle)
        cx,cy = x+260*math.cos(a),y+260*math.sin(a)
        stacks(w,cx,cy,46+angle%24,58+72*math.sin(a+.56)**2,8,angle+302)
    for i in range(15):
        a = math.radians(i*12-52)
        put(w,shell(i%3,12+3*(i%5)),x+155*math.cos(a),y+155*math.sin(a),i)


def fork(w):
    """A spillway with one low plug. The two high branches still lead to the harbour."""
    pts = [q[:2] for q in FORK]
    p,d,t = pathfield(w,pts,78)
    lengths = np.r_[0,np.cumsum([math.dist(a,b) for a,b in zip(pts,pts[1:])])]
    centre = np.interp(t*lengths[-1],lengths,[q[2] for q in FORK])
    shoulder = centre+12*smooth(4,32,d)
    # Leave the main bed intact. A tapered meeting avoids an artificial ridge
    # where the tributary approaches the earlier bed at an oblique angle.
    m = smooth(70,17,d)*smooth(3356,3324,p.y)
    p.height[:] = mix(p.height,shoulder,m)
    p.paint((d<22)&(m>.2),DAMP)


def shelves(w):
    """Half-submerged passages in the low shelf and concentric ledges farther inland."""
    # Restore the two existing high pools to a descending sequence below W3.
    for i,(x,y,r,level,depth) in enumerate([
            (7410,4210,157,340,42),(6580,4380,135,318,53),(7870,3450,165,338,46),
            (7480,2950,213,314,57),(6790,2480,172,275,52),(7190,2290,137,239,36),
            (7740,2510,135,298,35)]):
        basin(w,x,y,r,level,depth,410+i*5)
    # These bowls share one surface. Their submerged passage is deep enough to
    # fly through below the lip, and exposes the steps as the sea level changes.
    p = w.window(6980,1710,8150,2190)
    d = np.minimum(p.distance(7260,1960),p.distance(7830,1970))
    ring = 13*noise(p,87,506)+d
    h = terraces(243-82*smooth(184,59,ring),8)
    # Leave the upper pool's existing water and its bank untouched.
    p.height[:] = mix(p.height,h,smooth(212,173,ring)*smooth(2132,2100,p.y))
    # A raised spine seals the submerged connection from the lower flats.
    q,dist,t = pathfield(p,[(7260,1960),(7450,1930),(7630,2010),(7830,1970)],118)
    q.height[:] = mix(q.height,np.maximum(q.height,235),smooth(102,70,dist))
    p.paint(ring<199,ROCK)
    channel(p,[(7260,1960),(7450,1930),(7630,2010),(7830,1970)],183,172,31,42,cut_only=True)
    # Hollow the two ends of the spine under the tide. The western floor
    # gives the whole sign room, the last step is where the ribbon hangs.
    for x,y,z in [(7260,1960,158),(7830,1970,146)]:
        p.height[:] = mix(p.height,z,smooth(112,62,p.distance(x,y)))
    if p.lake(7260,1960,222).sum()>11000:
        raise ValueError('The Twin Deeps spill past the southern sill')
    p.paint((p.water>12)&(noise(p,98,509)>.07),WEED_GREEN)
    for i,(x,y,r,h) in enumerate([(7750,3850,190,129),(7540,4560,140,105),(6390,4330,77,104),
                                  (6980,2890,129,93),(7700,2240,90,72),(6630,3070,66,84),
                                  (6590,2090,85,78),(6190,3710,105,101),(8020,3050,100,88)]):
        stacks(w,x,y,r,h,25,324+i)
    for i,(x,y,r) in enumerate([(7610,3250,161),(7220,2660,105),(7080,4430,115),(6960,2210,92)]):
        for k in range(16):
            a = k*2.4
            cx,cy = x+r*math.sin(a)*.77,y+r*math.cos(a)*.82
            if not w.water[w.at(cx,cy)]:
                put(w,shell((i+k)%3,12+6*(k%4)),cx,cy,k)



def soundings(w):
    """The narrow bed of the last flood still shows below the broad dry banks.
    A plug above the fork leaves both choices open. The creek ends below the tide.
    """
    # Survey stakes on the rounded bend keep the old grade unbroken. Cross
    # the last sand bar at a short fall, straight into deep sea water.
    upper = [(6890,3540,373),(6860,3520,336.5)]
    upper += [(x,y,z-9) for x,y,z in WAYS[2][1][2:8]]
    # Leave a deeper turning pool where a broad cut through the fork would
    # otherwise spread the water too thinly to carry the Bell around the bend.
    upper += [(6344,3358,302),(6325,3357.8,301.8),(6270.4,3362,301.3),(6221,3372.2,298.2)]
    upper += [(6176.8,3388.4,297),(6000,3470,292)]
    routes = [upper,[(6334,3374,302),(6325,3357,301.8),(6312,3331,299),
                     (6298,3305,314),(6258,3234,291),(6200,3140,275),(6010,3060,253),
                     (5880,2910,229),(5830,2790,216),(5510,2440,208),(5598,2160,204),(5598,2100,203),
                     (5598,2099,193),(5310,1940,191),(5250,1610,188),(4890,1100,184)]]

    # Limit all work to a few metres either side of these beds.
    for route in routes:
        pts = [q[:2] for q in route]
        p,d,t = pathfield(w,pts,18)
        lengths = np.r_[0,np.cumsum([math.dist(a,b) for a,b in zip(pts,pts[1:])])]
        z = np.interp(t*lengths[-1],lengths,[q[2] for q in route])
        old = p.height+p.water
        # Avoid a semicircular step where the pilot channel meets a pass.
        bed = mix(p.height,np.minimum(p.height,z),smooth(8,3.2,d))
        p.height[:] = mix(p.height,bed,smooth(0,18,t*lengths[-1]))
        # Short falls at the changing tide marks end in water deeper than the rim.
        for tide in (202,212,228,248):
            low = (d<3.6)&(p.height<tide)&(p.height>tide-5)
            p.height[low] = tide-5
        p.water[:] = np.where(p.water>0,old-p.height,np.maximum(200-p.height,0))
        p.paint(d<7,MUD)
    # One stone race at the last fall. At low tide the water would otherwise
    # spread in a thin fan before entering the creek. Centre it on a cell row.
    p = w.window(5560,2070,5632,2176)
    dist = abs(p.x-5598)
    m = smooth(2170,2130,p.y)*smooth(2080,2100,p.y)*smooth(21,13,dist)
    h = np.where(p.y>=2100,203+(p.y-2100)*.016,193)
    bank = np.where(dist<2,h,216)
    p.height[:] = mix(p.height,bank,m)
    p.water[:] = np.maximum(200-p.height,0)
    p.paint((m>.5)&(dist<8),PEBBLES)


def barnacle(row):
    """Chalky ribbed shell houses with striped inner lips and a lantern in the door."""
    p = Picture(30,30)
    r = p.r+np.cos(10*p.a)*.85
    lip = 17+row*3+np.sin(3*p.a)
    p.ink(r<13,4,LIME,WALL_COURSES)
    p.ink(r<12,lip-(r-7)*1.5,np.where(np.cos(10*p.a)>.6,WHITE,SHELL),WALL_WINDOWS,3)
    p.ink(r<7,lip,TEAL if row%2 else RED,WALL_SHELL,6)
    p.ink(r<5,lip-2,INK_BLUE,WALL_SHELL,7)
    p.rect(0,-11,7,4,6,RED,WALL_SHOPS)
    p.rect(2,-12,2,2,7,LAMP)
    return p


def terraces_town(w):
    """Three bowed streets climb south from a dry quay. Seen end-on they form steps."""
    for row in range(3):
        y = 3280-row*48
        p = w.window(6330,y-36,6710,y+74)
        bend = ((p.x-6520)/32)**2
        line = p.y-y-bend
        m = smooth(189,148,abs(p.x-6520))*smooth(33,20,abs(line))
        p.height[:] = mix(p.height,342+row*28,m)
        p.paint(m>.76,ROCK)
        p.paint((m>.9)&(line>13),ROAD)
        for j in range(-3,4):
            x = 6520+j*42+(row%2)*16
            cy = y+round(((x-6520)/32)**2)
            if not j and row==1:
                continue
            put(w,barnacle((row+j)%3),x,cy,2)
            if j%2==0:
                w.thing(THING_LAMP,x,cy+14,0x4CF,340,z=10)
    w.thing(THING_FLAG,6536,3232,11,3,name='CHALK STEPS',yaw=90)
    w.thing(THING_VILLAGE,6520,3288,3,156,-1,name='CHALK STEPS')
    w.place('CHALK STEPS',REGION_ROCKS,6520,3288,155)
    # A message on the lee slope, and its partner in the silty bed of the Deeps.
    for n,x,y,r,when in [(4,6790,3200,172,1),(11,7260,1960,72,0),(17,5770,2180,196,0)]:
        p = w.around(x,y,r)
        p.paint(p.distance(x,y)<.72*r,DAMP if n==4 else PEBBLES)
    # Shelter on the western cliff edge. Two more columns carry a visitor
    # from the shelf, over the Crown and on to the southern ledges.
    for x,y in [(6440,4380),(7690,3690),(6830,2850)]:
        w.thing(THING_COLUMN,x,y,158,87,470,0x3f)
    w.thing(THING_GIANT,*HIGH_POOL,GIANT_BELL)

def build(w):
    """Frame the upper falls with the crown and build the route past the western ledge."""
    shelves(w)
    crown(w)
    fork(w)
    soundings(w)
    terraces_town(w)
    w.place('THE ROCKS',REGION_ROCKS,7030,3460,1330,2)
    w.place('THE CROWN',REGION_ROCKS,7050,3700,310)
    w.place('THE TWIN DEEPS',REGION_ROCKS,7560,1960,356)
