"""The town grows in five rings. A lane spirals up each of the five identical
towers. Below them the little streets radiate out to the wall and to the yards
where the boats stand. Keep both the central fairway and the river mouths clear.
"""
from base import CENTRE,TOWERS
from stamps import *

BOUNDS = (3160,2780,5240,5060)
FEATHER = 72
AMBER = 0x6BF
FIGURES = dict(re.findall(r'#define FIG_(\w+) (\d+)',(GAME/'figures.h').read_text()))


def polar(degrees,radius,x=4300,y=4000):
    """Locate an object on a circular street, to the nearest metre."""
    a = math.radians(degrees)
    return round(x+math.cos(a)*radius),round(y+math.sin(a)*radius)


def lamp(w,x,y,height=5,size=260):
    """Warm light above the local roof, also visible across the moat."""
    w.thing(THING_LAMP,x,y,AMBER,size,z=height)


def spiral(w,x,y):
    """Support the long flight on the map itself. Each of four identical-size
    tiles adds only the local treads and parapet, staying within the quarter-metre height range.
    """
    p = w.around(x,y,112)
    u,v = local(p,x,y)
    r = p.distance(x,y)
    phase = np.arctan2(v,u)%math.tau/math.tau
    ramp = (r>=81)&(r<103)
    z = 268+np.floor(phase*150)
    p.height[ramp] = z[ramp]
    p.paint(ramp,OLD)
    # The tower's facade catches the sun above a dark glass gallery.
    p.paint(r<105,STONE_WHITE)
    p.paint((r<77)&(r>71),GLASS)
    for sx in (-1,1):
        for sy in (-1,1):
            q = Picture(108,108)
            dx,dy = q.x+sx*54,q.y+sy*54
            radius = np.hypot(dx,dy)
            phase = (np.arctan2(dy,dx)%math.tau)/math.tau
            step = np.floor(phase*150)
            rail = radius>99
            colour = np.where(rail,4,np.where(step%6==0,13,LIME))
            # All five centres and tile origins share the same coarse-cell alignment.
            cell = p.height[((dy+112)//4).astype(int),((dx+112)//4).astype(int)]
            tread = np.clip(270+step-cell+rail*(4+(step%8<2)*2),0,10)
            q.ink((radius>=82)&(radius<102),tread,colour,WALL_COURSES,3)
            light = np.abs(np.sin(phase*math.tau*12))<.18
            q.ink((radius>=82)&(radius<102),tread,np.where(light,LAMP,WHITE),WALL_WINDOWS,4)
            q.ink((radius>=66)&(radius<82),2,np.where(light,13,LIME),WALL_WINDOWS,4)
            put(w,q,x+sx*54,y+sy*54,level=False)


def crown(w,x,y,i):
    """A ring of four little houses, a tall lantern and a shared winding stair."""
    spiral(w,x,y)
    for j in range(4):
        cx,cy = polar(45+90*j,40,x,y)
        put(w,house((j+i)%8,2),cx,cy,j+1)
    beacon = Picture(26,26)
    beacon.ink(beacon.r<12,4,4,WALL_COURSES)
    beacon.ink(beacon.r<9,23,WHITE,WALL_WINDOWS,3)
    beacon.ink(beacon.r<10,26,6,WALL_PLANKS,1)
    beacon.ink(beacon.r<7,33,LAMP,WALL_WINDOWS,4)
    beacon.ink(beacon.r<8,39-beacon.r*.65,RED,WALL_SHELL,1)
    beacon = Picture(42,42)
    beacon.ink(beacon.r<20,10,WHITE,WALL_WINDOWS,4)
    beacon.ink(beacon.r<16,20,TEAL,WALL_WINDOWS,7)
    beacon.ink(beacon.r<17,21,LAMP,WALL_WINDOWS,4)
    h = 63 if not i else 41
    d = np.maximum(abs(beacon.x),.5*abs(beacon.x)+.866*abs(beacon.y))
    beacon.ink(d<12,h-(h-23)*d/12,np.where(beacon.x<0,JADE,13),WALL_WINDOWS,7)
    beacon.ink(d<2,h,LAMP)
    put(w,beacon,x,y)
    # Four coloured fans make each crown readable between the merlons.
    for quarter in range(4):
        dx,dy = polar(quarter*90+8,54,x,y)
        put(w,shell(i%3,18),dx,dy,quarter+1)
    w.thing(THING_LAMP,x,y,AMBER,620,z=(452 if i else 480),flags=THING_ABSOLUTE)
    for angle in (50,140,230,320):
        lamp(w,*polar(angle,94,x,y),height=7)
    if not i:
        w.thing(THING_FLAG,x+35,y,1,1,name='THE HARBOUR',yaw=-90)


def streets(w):
    """Street ends look out over the water. A small market occupies the south square."""
    p = w.around(*CENTRE,369)
    u,v = local(p,*CENTRE)
    r = p.distance(*CENTRE)
    axis = np.minimum(abs(u),abs(v))
    streets = (axis<10)|(abs(r-125)<7)|(abs(r-337)<7)|(abs(abs(u)-abs(v))<10)
    p.paint(streets&(r>108)&(r<365)&(p.height<269),ROAD)
    rng = np.random.default_rng(244)
    for side in range(4):
        for i in range(6):
            for j in (-1,1):
                along = 151+i*31
                offset = j*(32+rng.integers(-3,4))
                a,b = ((along,offset),(-offset,along),(-along,-offset),(offset,-along))[side]
                x,y = int(4300+a),int(4000+b)
                if side==3 and 1<=i<=3 or side==1 and i==4:
                    continue
                put(w,house((i+side+j)%8,int(rng.integers(1,4))),x,y,side+(2 if j<0 else 0))
                if i%3==1:
                    lamp(w,x,y,17)
    p.paint((abs(u)<81)&(abs(v+218)<55),ROAD)
    put(w,market(),4264,3780)
    put(w,market(),4336,3780)
    for i in (-2,-1,0,1,2):
        put(w,tent((8,RED,12,9,RED)[i+2]),4300+30*i,3740)
    put(w,well(),4300,3815)
    put(w,theatre(),4300,4274)
    for i in (-1,1):
        put(w,mill(),4300+i*73,4305)
    for angle in range(0,360,45):
        if angle%90==0:
            lamp(w,*polar(angle,122),7,330)


def yards(w):
    """Stepped docks on the bed face inwards. Mooring posts, cranes and
    cradles stay off the central navigation channel and out of the inlets.
    """
    p = w.around(*CENTRE,660)
    r = p.distance(*CENTRE)
    angle = np.degrees(np.arctan2(p.y-4000,p.x-4300))%360
    opening = np.zeros_like(r,dtype=bool)
    for a in (0,90,135,180,270):
        opening |= abs((angle-a+180)%360-180)<9
    # Stagger the retaining walls. High and low walks lead to the same landings.
    walk = (r>=526)&(r<562)&~opening
    steps = np.floor((r-526)/6)
    p.height[walk] = 231+6*steps[walk]
    p.paint(walk,OLD)
    p.paint((r>=568)&(r<579)&~opening,ROAD)
    p.paint((r>=439)&(r<449)&~opening,WOOD)
    for i in range(48):
        angle = i*7.5
        if min(abs((angle-a+180)%360-180) for a in (0,90,135,180,270)) < 10:
            continue
        turn = round((angle-90)/90)%4
        x,y = polar(angle,519)
        put(w,quay(42),x,y,turn)
        if i%3==0:
            lamp(w,x,y,9,360)
            w.thing(THING_FIGURE,x,y,int(FIGURES['CRANE']),100,0,yaw=angle+180)
        x,y = polar(angle,461)
        if i%2==0:
            put(w,stilts(),*polar(angle,443),turn)
        if i%3==1:
            put(w,shed(),*polar(angle,602),turn)
            put(w,house(i%8,2),*polar(angle+3,599),turn)
        # Long piers leave a strip of open water between keel and quay.
        if i%2:
            put(w,stilts(),*polar(angle,502),turn)
        if i%3==2:
            put(w,shell(i%3,22),*polar(angle,591),turn)
    for angle in (25,70,112,156,206,238,307,330):
        for delta in (-4,0,4):
            put(w,house(int((angle+delta)%8),3),*polar(angle+delta,637),round((angle-90)/90))
        lamp(w,*polar(angle,617),12,350)


def south_gate(w):
    """Two high jambs cut back from the stream, and between them dark leaves that stand open, each along its bank: a race goes
    through here."""
    for side,key in ((-1,'GATE_L'),(1,'GATE_R')):
        x = 4300+side*47
        p = w.around(x,3400,32)
        mask = (abs(p.x-x)<21)&(abs(p.y-3400)<20)
        p.height[mask] = 282
        p.paint(mask,OLD)
        put(w,battlements(36),x,3400)
        put(w,house(1,2),x,3410)
        lamp(w,x,3391,12,500)
        w.thing(THING_FIGURE,4300+side*26,3400,int(FIGURES[key]),100,0,0,5,
                yaw=90-side*82,flags=THING_ABSOLUTE,z=225)
        put(w,house(2,3),4300+side*38,3620)
    put(w,gate(70),4300,3660)


def build(w):
    """Finish the island before placing the northern hill and the public picture field."""
    streets(w)
    for i,(x,y) in enumerate(TOWERS):
        crown(w,x,y,i)
    yards(w)
    south_gate(w)
    p = w.around(3950,4780,175)
    p.height += 51*p.bump(3950,4780,164)
    drips(w,3950,4780,92,236,317,14)
    w.place('TOWER OF DRIPS',REGION_HARBOUR,3950,4780,174)
    w.place('SOUTH GATE',REGION_HARBOUR,4300,3400,115)
    w.thing(THING_VILLAGE,4300,4000,1,840,-1,name='THE HARBOUR')
    plateau(w,4710,4720,167,272,55)
    # The west field is visible from a high approach. A second mark follows the
    # hillside to the south-east. The final one is laid only on the game's cue.
    plateau(w,3500,3680,209,266,58)
    w.paint(w.distance(3500,3680)<205,DAMP)
    p = w.around(4960,3650,130)
    p.height += 37*p.bump(4960,3650,130)
    p.paint(p.distance(4960,3650)<115,DAMP)
