"""Mission sites on the assembled land. Routes, rails and the orders that use
them are made together, so an edited bend cannot leave the driver on the old road.
"""
from stamps import *
from regions.downs import BED

# File records and runtime slots use the same numbers.
for header in ('ground.h','target.h'):
    for word,n in re.findall(r'^#define ((?:CAMP|KIND)_\w+) (\d+)',(GAME/header).read_text(),re.M):
        globals()[word] = int(n)


def unit(w,camp,kind,x,y,yaw=0,variant=0,route=0,speed=0,fire=1):
    """Give a camp a member, optionally following a numbered route. Negative speeds loop."""
    w.thing(THING_CAMP,x,y,camp,kind,variant,route,speed,fire,yaw=yaw)


def route_points(w,camp,route,points):
    """Waypoints are read in file order. The route numbers are local to a camp."""
    for x,y in points:
        unit(w,camp,KIND_NONE,x,y,route=route,fire=0)


def strip(w,camp,x,y,heading):
    """A grass aerodrome with a striped landing cross, windsock foot and fuel bunkers."""
    p = w.around(x,y,236)
    u,v = local(p,x,y,heading)
    edge = np.hypot(np.maximum(0,abs(u)-127),np.maximum(0,abs(v)-40))-25
    p.height[:] = mix(p.height,w.z(x,y),smooth(63,0,edge))
    p.paint(edge<21,GRASS)
    p.paint((abs(u)<154)&(abs(v)<24),ROAD)
    p.paint(((abs(u)<144)&(abs(v)<3)&(u%36<20))|
            ((abs(abs(u)-131)<4)&(abs(v)<19)),STONE_WHITE)
    p.paint((abs(abs(u)-103)<7)&(abs(v)<19)&(v%8<4),SHELLS)
    for sign in (-1,1):
        for k in range(-3,4):
            w.thing(THING_LAMP,x+k*44,y+sign*27,0x5AF,155,z=1)
    # All three airfields lie east-west so that the traffic circuit is shared.
    for dx in (-108,-48):
        put(w,tent(3),x+dx,y+53)
    put(w,well(),x-132,y-41)
    unit(w,camp,KIND_DEPOT,x+52,y+49,180,1,fire=0)
    unit(w,camp,KIND_FLAK,x+100,y-48,180)


def downs(w):
    """A column advances along the actual dry bed. The blade can open its upstream rim."""
    track = [p[:2] for p in BED[1:]]
    p,d,t = pathfield(w,track,14)
    p.paint((d>4)&(d<10),ROAD)
    route_points(w,CAMP_COLUMN,1,track)
    for x in range(2290,1960,-46):
        y = np.interp(x,*zip(*track))
        unit(w,CAMP_COLUMN,KIND_TRUCK if x in (2198,2060) else KIND_TANK,x,y,route=1,speed=3,fire=0)
    roadway(w,[(2390,4460),(2390,4100),(2356,4008)])
    strip(w,CAMP_FIELD_W,526,3740,0)
    strip(w,CAMP_FIELD_N,1450,4740,0)
    strip(w,CAMP_FIELD_E,2830,3590,0)


def harbour(w):
    """A high mooring on the east shoulder. Three gunboats wait on the flat moat bed."""
    for x,y,yaw in [(4300,4480,180),(3820,4000,90),(4780,4000,-90)]:
        unit(w,CAMP_DOCK,KIND_SHIP,x,y,yaw)
    x,y = 5380,4140
    p = w.around(x,y,129)
    r = p.distance(x,y)
    p.height[:] = mix(p.height,max(270,w.z(x,y)),smooth(128,92,r))
    p.paint(r<90,ROAD)
    p.paint((abs(r-66)<4)|(r<26),STONE_WHITE)
    for dx in (-55,55):
        for dy in (-55,55):
            put(w,well(),x+dx,y+dy)
            w.thing(THING_LAMP,x+dx,y+dy,0x59F,380,z=11)
    unit(w,CAMP_MAST,KIND_DEPOT,x,y,0,2,fire=0)
    unit(w,CAMP_MAST,KIND_FLAK,x-60,y)
    unit(w,CAMP_MAST,KIND_FLAK,x+60,y)


def build(w):
    """Apply only after all independent layers have been blended."""
    downs(w)
    harbour(w)
    railway(w)
    patrol(w)
    lookouts(w)
    northern_road(w)


def bend(points):
    """Round the approaches, leaving a long straight between each pair of curves."""
    out = []
    for i,b in enumerate(points):
        a,c = np.array(points[i-1]),np.array(points[(i+1)%len(points)])
        b = np.array(b)
        start = b+(a-b)*min(.29,154/math.dist(a,b))
        end = b+(c-b)*min(.29,154/math.dist(b,c))
        for u in (0,.25,.5,.75,1):
            out.append(tuple(np.rint((1-u)**2*start+2*(1-u)*u*b+u*u*end).astype(int)))
    return out


def roadway(w,points,rail=False):
    """Grade a narrow corridor. Leave water flowing beneath the two removable spans."""
    z = np.array([w.z(x,y) for x,y in points])
    if rail:
        z[:5] = 214
        z[5:10] = 214
        z[35:45] = 227
        points = points+[points[0]]
        z = np.r_[z,z[0]]
    for (x,y),(a,b),low,high in zip(points,points[1:],z,z[1:]):
        q,d,t = pathfield(w,[(x,y),(a,b)],36)
        mask = smooth(34,11,d)
        if rail:
            gap = abs(q.x-1340)<58
            mask *= ~gap
        h = mix(low,high,t)
        # Match the centres exactly on overlaps near a curve.
        q.height[:] = mix(q.height,h,mask)
        q.paint(mask>.68,ROAD)
        if rail:
            q.paint((abs(d-6)<2.1)&(mask>.95),METAL)
            q.paint((d<4)&(mask>.95)&((t*math.dist((x,y),(a,b)))%13<4),WOOD)
        else:
            q.paint((d<2.5)&(t*math.dist((x,y),(a,b))%32<13),STONE_WHITE)


def railway(w):
    """Track, two trestles, a rock cutting with a covered gallery and a siding."""
    points = bend([(810,1640),(4520,1640),(5070,1920),(5030,2390),(4620,2780),
                   (3860,2840),(2980,2720),(2600,2410),(750,2410),(494,2110),(510,1790)])
    # Replace the first and last sharp grades by the surveyed deck heights.
    for i in (0,1,7,8):
        for x,y in points[i*5:i*5+5]:
            p = w.around(x,y,45)
            p.height[:] = mix(p.height,214 if i<2 else 227,smooth(44,14,p.distance(x,y)))
    roadway(w,points,True)
    route_points(w,CAMP_RAIL,1,points)
    for i in range(8):
        unit(w,CAMP_RAIL,KIND_TRAIN,3210-45*i,1640,variant=1+(i-1)%3 if i else 0,route=1,speed=-45)
    for y,z in ((1640,214),(2410,227)):
        # The deck is drawn with its target in ground.c. The banks end at its abutments.
        for x in (1276,1404):
            p = w.around(x,y,42)
            p.height[:] = mix(p.height,z,smooth(38,10,p.distance(x,y)))
            for sign in (-1,1):
                w.thing(THING_LAMP,x,y+sign*13,0x38F,245,z=6)
        unit(w,CAMP_RAIL,KIND_BRIDGE,1340,y,variant=z,fire=0)
    q = w.window(1850,1510,2250,1770)
    d = abs(q.y-1640)
    lip = smooth(167,88,abs(q.x-2050))*smooth(16,33,d)*smooth(126,39,d)
    q.height += lip*(42+9*noise(q,55,185))
    q.paint(lip>.26,ROCK)
    for x in (1946,2154):
        for y in (1620,1660):
            w.thing(THING_LAMP,x,y,0x8FF,210,z=8)
    for i in range(7):
        put(w,tent(1+i%3),3560+i*37,1598)
    unit(w,CAMP_RAIL,KIND_FLAK,3690,1570)


def patrol(w):
    """Three shallow patrols over shoals shallow enough for a single raised bank."""
    for i,(x,y) in enumerate(((4860,865),(5750,554),(7000,730))):
        points = [(round(x+364*math.cos(a)),round(y+165*math.sin(a)))
                  for a in np.arange(16)*math.tau/16]
        p,d,t = pathfield(w,points+[points[0]],196)
        floor = 186+1.4*noise(p,118,73+i)
        mask = smooth(188,62,d)
        p.height[:] = mix(p.height,floor,mask)
        p.water[:] = np.maximum(0,200-p.height)
        p.paint(mask>.74,MUD)
        route_points(w,CAMP_FLEET,i+1,points)
        unit(w,CAMP_FLEET,KIND_SHIP,*points[8],-90,2,route=i+1,speed=-17)
        for j in (2,6,10,14):
            w.thing(THING_LAMP,*points[j],0x5BE,130,z=17)
    # Two sheet-pile wharfs face south from the shallow bank.
    for x in (6040,6260):
        for i in range(3):
            put(w,quay(60),x,1190-i*59,1)
        unit(w,CAMP_FLEET,KIND_FLAK,x,1200)


def lookouts(w):
    """A chain of radar bowls on dry shoulders above the Rocks. Camps face the valley."""
    for x,y,a in [(5960,3950,240),(6690,3970,170),(7290,3340,232),(7140,2680,30)]:
        p = w.around(x,y,96)
        r = p.distance(x,y)
        p.height[:] = mix(p.height,w.z(x,y),smooth(94,61,r))
        p.paint(r<63,ROAD)
        p.paint((abs(r-56)<3)|(abs(r-25)<3),STONE_WHITE)
        unit(w,CAMP_RADAR,KIND_DISH,x,y,a,fire=0)
        unit(w,CAMP_RADAR,KIND_SITE,x-37,y-25,a)
        unit(w,CAMP_RADAR,KIND_FLAK,x+43,y+12,a)
        for i in range(3):
            put(w,tent(6),x-30+i*24,y+40)


def northern_road(w):
    """A supply column crosses the back of the dunes, ending by the eastern guns."""
    points = [(7970,6700),(7680,6800),(7300,6670),(6970,6880),(6620,6830),
              (6260,7090),(6110,7500),(5810,7860),(5380,8080),(4800,8080),(4530,7820),(4210,7760)]
    roadway(w,points)
    route_points(w,CAMP_SUPPLY,1,points)
    for i in range(12):
        x = 7330+i*49
        y = np.interp(x,*zip(*points[:3][::-1]))
        unit(w,CAMP_SUPPLY,KIND_TANK if i%4==0 else KIND_TRUCK,x,y,180,route=1,speed=21)
    for x,y in points[1:-1]:
        unit(w,CAMP_SUPPLY,KIND_LIGHT,x,y+33)
        w.thing(THING_LAMP,x,y-18,0x59F,270,z=4)
        if x in (6970,6110,5380):
            unit(w,CAMP_SUPPLY,KIND_FLAK,x-49,y-64)
    for i,(x,y) in enumerate([(3890,7570),(3772,7452),(4008,7452),(3772,7688),(4008,7688)]):
        unit(w,CAMP_KEEP,KIND_BUNKER,x,y,i*72)
        unit(w,CAMP_KEEP,KIND_LIGHT,x+17,y+9)
        unit(w,CAMP_KEEP,KIND_SITE if i else KIND_FLAK,x-18,y-8)
