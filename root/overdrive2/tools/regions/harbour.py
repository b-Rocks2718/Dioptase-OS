"""THE HARBOUR. The quay runs anticlockwise around a brightly lit gas
holder. Its wide roads carry the Haul. The north and west basins are
reached through the container yard, over the crane rails or along the
keel of a ship. All coordinates and station distances are metres.
"""
import numpy as np
from kit import *
from kit.street import _panel, seven

w = World("harbour", horizon=2, dusk=(198, 5), dawn=(7, 7), seed=39)


# Find named junctions on the straight sides of the circuit by map position.
def nearest(r, x, y):
    return float(r.line.d[np.argmin(np.sum((r.line.p[:, :2] - [x, y])**2, axis=1))])


# Close the wide round on a straight where neither end is banked.
quay = w.road("Quay", [(145,0,8),(840,0,8,124),(840,600,8,130),
                       (0,600,8,124),(0,0,8,116),(145,0,8)],
              width=18, lanes=4, ground="concrete", bank=0)
w.tie(quay.end.out(), quay, 0)


# A port on the round, facing the direction of freight traffic.
def port(x,y):
    return quay.at(nearest(quay,x,y))


# The roof over the water is a road hanging 60 m above sea level.
# Roll the local axes back to level before beginning the descent.
bridge_end = port(310,0).into(15)
line = w.build([(-1030,-160,60),(-690,-160,60),("roll",180,225),
                (-355,-160,60),(-140,-160,36,195),(125,-15,10,170),
                (286,-15,8),tuple(bridge_end.port.frame(15)[0])],0,9,None,None)
bridge_road = w.road("Bridge",Line(line.p,-line.up),ground="steel",bank=0)
w.tie(bridge_end,bridge_road,1)

freight = w.road("Freight",[port(840,210).out(15),(855,349,8,88),(1000,425,9,115),
                 (1200,419,13,100),(1425,510,15)],ground="concrete")
stacks = w.road("Stacks",[port(631,600).out(15),(480,615,8,58),(480,807,8,58),
                (700,807,8,65),(700,1060,8,71),(220,1060,8,60),(220,894,8,48),
                (54,894,8,51),(-15,772,8,58),port(0,426).into(15)],
                sides=("wall","wall"),bank=0)
cut = w.road("Mesh",[stacks.at(nearest(stacks,480,710)).out(-10.5),
             (469.5,846,8,50), (305,851,8,42),(230.5,868,8,36),
             stacks.at(nearest(stacks,220,974)).back.into(10.5)],width=9,lanes=2,bank=0)

# Separate the loop's two tangents by more than a carriageway.
loop = w.road("Loop",[port(378,0).out(14),(476,-14,8,68),(575,-95,8,62),
              (710,-95,8),("loop",42,17),(946,-112,8,70),
              (1058,286,16,83),freight.at(567).into(11)],
              width=10,lanes=2,ground="steel",bank=0)

dock = w.road("Keel",[port(0,328).out(14),(-14,177,8,57),(-217,145,8,75),
              (-656,145,2.5,73),(-765,296,3,79),(-646,425,3,84),
              (-195,425,14,90),(-81,509,20,53),(22,441,16,37),
              port(0,346).into(-14)],width=10,lanes=2,ground="steel",bank=0)
dock.bank(nearest(dock,-325,145),nearest(dock,-630,145),-74,90)
slip = w.road("Slip",[dock.at(nearest(dock,-728,246)).out(-11),
              (-862,393,8,69),(-925,582,8,91),(-1170,677,4,100),
              (-1330,654,4)],width=12,lanes=3,ground="steel")

# Follow the reflectors in the last stretch over the water. Give the
# returning car a solid landing and time to switch on its old lamps.
crossing = w.road("Reflectors",[slip.end.out(),(-1437,638.4,4)],width=12,
                  lanes=3,ground="steel",bank=0,flags=OLD_ROAD)
shore = w.road("Landing",[crossing.end.out(),(-1590,616,4)],width=12,
               lanes=3,ground="steel",bank=0)

# The right half of the crown peels off onto a high service road.
bore = 7
pipe_start = stacks.at(nearest(stacks,397,1060)).out(28)
tube = w.road("Pipe", [pipe_start,(-600,1088,8)],width=2*np.pi*bore,lanes=1,ground="steel",bank=0)

outfall = w.road("Outfall",[tube.end.out(),(-779,1088,8,110),
                 (-1096,903,14,94),(-1180,715,8,40),slip.at(nearest(slip,-1040,630)).back.into(-12)],
                 ground="steel",bank=0)
# The high rails meet the dock at both ends. Cross the open slot by shunt.
rails = w.road("Rails",[dock.at(nearest(dock,-218,145)).out(-9),
               (-510,136,25,65),(-625,29,45,94),(-799,29,45,69),
               (-910,216,43,96),(-828,347,36,83),(-727,455,35,65),
               (-478,455,24,96),dock.at(nearest(dock,-286,425)).into(-9)],
               width=8,lanes=2,ground="steel",bank=0)
# Ride the upper right quarter until the shell peels open. Curved
# sections can only link at zero shift, so split on the first flat row.
crown = w.road("Crown",[tube.at(856).out(17.25),(-595,1114,33,110),
                (-761,1129,29,80),outfall.at(462).into(10.5)],
                width=9,lanes=2,ground="steel",bank=0)

# Two full turns on the inner wall. Ease the pitch to zero where each
# tangent meets a level deck so the approach has no sharp lip.
entry = port(840,388).out(-14)
leave = port(0,207).into(-14)
approach = level_line([tuple(entry.port.frame(entry.x)[0]),(826,479,8,39),(711,473,8,45),
                       (567,319,11,60),(410,319,12)],0)
theta = np.linspace(0,4*np.pi,800)
spiral = Line(np.c_[410-30*np.sin(theta),289+30*np.cos(theta),
                    12+54*ease(theta/(4*np.pi))],np.tile([0.,0.,1.],(len(theta),1)))
descent = level_line([(410,319,66),(260,319,51,85),(105,350,24,69),
                      (14,303,13,36),(14,244,8),tuple(leave.port.frame(leave.x)[0])],0)
holder = w.road("Drum",joined([approach,spiral,descent]),width=10,lanes=2,ground="steel")
w.tie(entry,holder,0)
w.tie(leave,holder,1)
top = approach.length+spiral.length
holder.bank(approach.length-55,top+55,-88,72)

# Optional routes across the basin and out from the crown.
basin = w.road("Basin",[slip.at(178).out(11),(-837,595,1,50),(-711,701,.4,74),
               (-490,620,1,76),(-343,448,22,68),dock.at(nearest(dock,-196,425)).into(-10)],
               width=10,lanes=2,bank=0)
landing = nearest(basin,-490,620)
basin.ground("water",196,landing)
jump = w.road("Flight",[holder.at(top+78).out(-9),(160,310,57,66),(89,200,36,79),
              (177,105,17,85),(305,83,10,82),(511,14,8,106),port(666,0).into(-13)],
              width=8,lanes=2,ground="steel",bank=0)

# The trolley runs west, straight above the recessed steel plate. Its
# invisible track locates the eye in the same visibility cells as a road.
dock.widen(1,54,124,4,19)
dock.widen(1,382,450,4,18)
hoist = w.road("Hoist",[(-20,239,8),(-380,239,8)],width=6,lanes=1,
               ground="steel",bank=0,flags=SECRET)
# An apron on the ship's roof, then a ramp over the northern gunwale.
# Its lip ends above Keel, so it cannot be driven up from below.
lip = dock.at(nearest(dock,-286,425)).frame()[0]
deck = w.road("Deck",[(-350,239,54.2),(-450,239,54.2),(-612,239,43,73),
              (-612,417,36,64),(-470,417,29,70),tuple(lip+[-45,0,3])],
              width=10,lanes=2,ground="steel",sides=("wall","wall"),bank=0,flags=SECRET)


# Banks of lights have separate styles so the current can run down the alley.
def meetings():
    p,f,u,d = dock.frame(89,6)
    _panel(w,p+u*.06,d,f,5,8,"rust_plate")
    for side in (-1,1):
        _panel(w,p+u*.09+f*side*3.5,d,f,5,.85,"hazard")
        _panel(w,p+u*.09+d*side*2.3,f,d,6.2,.4,"hazard")
    seven(w,dock,54,1)
    seven(w,stacks,nearest(stacks,480,710)-42,-1)
    # Divide the high runway into short trusses for clipping and mip selection.
    # East mast straddles Quay.9, Keel.0, Drum.1 and Hoist cleanly with portal legs outside all carriageways.
    for x, y in ((24.0, 239), (-25.5, 256), (-392, 254)):
        for axis in (east, north):
            _panel(w, (x, y, 75), axis, up, 5.5, 134, "crane_steel", tag=("mast", int(x)),
                   flags=BOTH | CLEAR | GLOW, uv=(128, 2816))
        w.lamp((x, y, 148), red, 1.2, LAMP_BLINKS, 20, 40, tag=("mast", int(x)))
    _panel(w, (-1, 247, 145), unit(np.array([49.5, -17.0, 0.0])), up, 53, 6, "crane_steel",
           tag=("mast", 24), flags=BOTH | CLEAR | GLOW, uv=(768, 128))
    _panel(w, (-392, 247, 145), north, up, 22, 6, "crane_steel", tag=("mast", -392), flags=BOTH | CLEAR | GLOW, uv=(512, 128))
    for i in range(11):
        _panel(w,(-24.5-35*i,239,145),east,up,35,6,"crane_steel",
               tag=("runway",i//6),flags=BOTH|CLEAR|GLOW,uv=(640,128))
    w.thing("lights",dock,89,6,name="trolley",p=(28,2))
    w.lamp(p+u*.5,blue,.7,0,10,14,style=28)
    w.lamp(p+u*4,amber,.4,0,12,40,glow=False)
    w.thing("lights",dock,416,6,name="beacon",p=(29,2))
    p,f,u,d = dock.frame(416,6)
    _panel(w,p+u*.06,d,f,5,10,"rust_plate")
    w.lamp(p+u*2,(252,238,194),1,0,20,36,style=29)
    # The flare of the drum is just outside the mouth of Mesh, on the left.
    s = nearest(stacks,480,710)-14
    p,f,u,d = stacks.frame(s,-7)
    w.thing("figure",stacks,s,-7,yaw=155,name="people.harbour",p=(0,105,1,2))
    w.lamp(p+up*1.45,(255,96,18),.72,0,14,56)
    for i in range(12):
        p,f,u,d = cut.frame(13+20*i)
        for side in (-1,1):
            _panel(w,p+d*5*side+u*2.7,d,u,.24,5.4,"post")
        _panel(w,p+u*5.4,d,u,10.4,.4,"rust_plate")
        w.style = 30+i
        w.lamp(p+u*5.1,(128,230,244),.95,0,24,54)
        _panel(w,p+u*5.12,d,u,7.2,.24,"station_window",flags=GLOW|BOTH)
        w.style = 0
    w.thing("figure",dock,245,-5.55,yaw=180,name="moped.harbour",p=(0,0,2))
    w.thing("photo",bridge_road,366,-8,2.3,name="photo_2",p=(2,2,0,200,5))


# A straight bore can use long straight strips. Shorten them only where
# the walls fold over. The crowns at either end open into two flat fans.
def cylinder():
    tube.cuts.update((120,820))
    tube.pipes.append((120,820))
    tube.room("tunnel",120,820).curl(84,856,bore,36)
    for a,b in pieces(tube,0,None,60):
        tag = ("pipe",round(a))
        folding = a<120 and b>84 or a<856 and b>820
        n = 12 if folding or a>=120 and b<=820 else 4
        for layer,length in [(NEAR,5 if folding else 20),(FAR,12 if folding else 60)]:
            s = steps(a,b,length)
            for j in range(n):
                u = np.full(len(s),tube.width*(j/n-.5))
                z = np.zeros(len(s))
                strip(w,tube,s,np.c_[u,z],np.c_[u+tube.width/n,z],
                      "pipe_in" if n==12 else "steel_deck",ROAD,layer,tag,size=(4,6))
    for s in range(126,820,60):
        tag = ("pipe",s//60*60)
        x = np.linspace(-tube.half,tube.half,13)
        p,q = tube.place(s-.26,x,.1),tube.place(s+.26,x,.1)
        for j in range(12):
            w.face([p[j],q[j],q[j+1],p[j+1]],[(0,32),(0,0),(128,0),(128,32)],
                   "hazard",GLOW,NEAR,tag)
        w.lamp(tube.place(s,0,bore),(107,209,250),reach=31,power=85,glow=False,tag=tag)
        for side in (-1,1):
            w.lamp(tube.place(s,side*11,.25),(104,220,247),.35,0,16,14,tag)


red, amber, blue = (255,65,30),(255,151,44),(80,206,239)
up = np.array([0,0,1.])
east = np.array([1.,0,0])
north = np.array([0,1.,0])


# A row of staggered amber and blue safety lights. Keep the big steel
# spans legible against the black water, even viewed from a lower road.
def markers(r):
    for i,s in enumerate(np.arange(15,r.length,30)):
        if r is stacks and i%2:
            continue
        if r is rails and 490<s<570:
            continue
        side = 1 if i%2 else -1
        left,right = r.halves(s)
        x = (right if side>0 else -left)
        p,f,u,d = r.frame(s,x)
        tag = ("road",r.name,round(np.floor(s/PIECE)*PIECE,1))
        if (r is jump and 67<s<126) or (r is holder and top-370<s<top):
            continue
        high = 6 if r in (quay,freight) else 1.4
        _panel(w,p+u*high/2,d,u,.38,high,"hazard",tag,BOTH,NEAR)
        w.lamp(p+u*high,blue if i%4==2 else amber,.55,LAMP_ROW,9 if r in (holder,jump,loop) else 16,22,tag,glow=i%4==0)


# Trussed portal crane. Crossed panels give the legs depth at either
# approach angle without obscuring the web of holes in the steel.
def crane(p,d,span,h):
    f = np.cross(up,d)
    for side in (-1,1):
        foot = p+d*span*.5*side
        for axis in (f,d):
            _panel(w,foot+up*h/2,axis,up,5,h,"crane_steel",flags=CLEAR|BOTH|GLOW,uv=(128,128*round(h/6)))
        if h != 32:
            w.lamp(foot+up*(h+5),red,.85,LAMP_BLINKS)
        w.lamp(foot+up*(h-2),amber,1,0,24,50,glow=False)
    _panel(w,p+up*(h+2),d,up,span*1.85,5,"crane_steel",flags=CLEAR|BOTH|GLOW,uv=(128*round(span*.3),128))
    _panel(w,p+up*(h+4.8),d,f,span*1.85,3,"rust_plate",uv=(128*round(span*.2),128))
    cab = p+up*(h+3)+d*span*.68
    _panel(w,cab,d,up,10,5,"container_c")
    # Warm lit operator cabin window so every crane reads as manned in the night fog.
    _panel(w,cab-f*.18,d,up,6.2,2.2,"station_window",flags=BOTH|GLOW,uv=(128,64))
    _panel(w,cab+f*.18,d,up,6.2,2.2,"station_window",flags=BOTH|GLOW,uv=(128,64))


# Continuous steel edge dressing (outer flange, inner guide strip, white shoulder line,
# optional cross-girders) matching the city underside language while staying lean on NEAR.
def dress_steel_edge(r, s0, s1, *, flange="crane_steel", strip_tex="sign_b",
                     flange_h=0.75, step=28.0, skip_l=(), skip_r=(),
                     shoulder=True, ribs=False, rib_every=24.0, marks=False):
    """Lay visible edge flanges, luminous guide strips and optional deck cross-girders."""
    def blocked(s, gaps):
        return any(a <= s <= b for a, b in gaps)

    for a, b in pieces(r, s0, s1):
        tag = ("road", r.name, round(a, 1))
        # Subdivide curved pieces more finely so inside-bend chords never clip into the carriageway.
        fa = r.frame(a, 0.0)[1]
        fb = r.frame(b, 0.0)[1]
        seg_step = min(step, 8.0) if float(np.dot(fa, fb)) < 0.985 else step
        s_fl = steps(a, b, seg_step)
        if len(s_fl) < 2:
            continue
        mid_s = 0.5 * (a + b)
        hl_a, hr_a = r.halves(a)
        hl_m, hr_m = r.halves(mid_s)
        hl_b, hr_b = r.halves(b)
        for sk, h_edge, gaps in ((-1, max(hl_a, hl_m, hl_b), skip_l), (1, max(hr_a, hr_m, hr_b), skip_r)):
            if blocked(a, gaps) or blocked(mid_s, gaps) or blocked(b, gaps) or h_edge > r.half + 0.35:
                continue
            n = len(s_fl)
            P = np.c_[np.full(n, sk * (h_edge + 0.32)), np.zeros(n)]
            Q = np.c_[np.full(n, sk * (h_edge + 0.52)), np.full(n, flange_h)]
            if sk < 0:
                P, Q = Q, P
            strip(w, r, s_fl, P, Q, flange, BOTH, NEAR, tag, size=(1.8, flange_h))
            if strip_tex:
                B0 = np.c_[np.full(n, sk * (h_edge + 0.24)), np.full(n, 0.16)]
                B1 = np.c_[np.full(n, sk * (h_edge + 0.24)), np.full(n, 0.34)]
                if sk > 0:
                    B0, B1 = B1, B0
                strip(w, r, s_fl, B0, B1, strip_tex, BOTH | GLOW, NEAR, tag, size=(8.0, 0.2))
            if shoulder:
                W0 = np.c_[np.full(n, sk * (h_edge - 0.72)), np.full(n, 0.02)]
                W1 = np.c_[np.full(n, sk * (h_edge - 0.52)), np.full(n, 0.02)]
                if sk < 0:
                    W0, W1 = W1, W0
                strip(w, r, s_fl, W0, W1, "wall_white", ROAD | GLOW, NEAR, tag, size=(4.0, 0.22))
    if ribs:
        hw = r.half
        for idx_g, s in enumerate(np.arange(s0 + rib_every * 0.5, s1 - 8.0, rib_every)):
            p, f, u, d = r.frame(s, 0.0)
            tag = ("road", r.name, round(np.floor(s / PIECE) * PIECE, 1))
            w.face([p - d * hw - f * 0.28 + u * 0.03, p - d * hw + f * 0.28 + u * 0.03,
                    p + d * hw + f * 0.28 + u * 0.03, p + d * hw - f * 0.28 + u * 0.03],
                   [(0, 32), (0, 0), (128 * 3, 0), (128 * 3, 32)],
                   "hazard" if idx_g % 4 == 0 else "rust_plate", ROAD, NEAR, tag)
            if marks and idx_g % 3 == 1 and s + rib_every * 0.5 < s1 - 10.0:
                mp, mf, mu, md = r.frame(s + rib_every * 0.5, 0.0)
                mtex = "road_marks_7" if idx_g % 9 == 4 else "road_marks_arrow"
                w.face([mp - md * 1.4 - mf * 2.4 + mu * 0.04, mp - md * 1.4 + mf * 2.4 + mu * 0.04,
                        mp + md * 1.4 + mf * 2.4 + mu * 0.04, mp + md * 1.4 - mf * 2.4 + mu * 0.04],
                       [(0, 128), (0, 0), (128, 0), (128, 128)], mtex, ROAD | CLEAR | GLOW, NEAR, tag)


# The seaward faces read in the opposite direction. Keep the
# trusses two-sided and give each sign a different painted back.
def sign_bridge(r,s,front,wide=8,high=4):
    gantry(w,r,s,front,wide=wide,high=high)
    tag = ("gantry",r.name,s)
    faces = w.faces[tag,w.style]
    first = len(faces)-1
    back = "board_city" if r in (bridge_road,quay) else "board_harbour"
    if front == "old_sign":
        back = front
    tex,flags,layer,c,uv = faces[first]
    faces[first] = (tex,flags & ~BOTH,layer,c,uv)
    w.face(c[[3,2,1,0]],uv,back,flags & ~BOTH,layer,tag)


# The asphalt ends at the tide line. Follow paired navigation lights
# out to the ferry, with a black sheet of rippled oil under the skirt.
def moorings():
    for a,b in [(0,196),(landing,basin.length)]:
        surface(w,basin,a,b,kind="concrete",step=7,far=24,wet=True)
    for a,b in pieces(basin,196,landing):
        s = steps(a,b,10)
        x = np.ones_like(s)
        strip(w,basin,s,np.c_[-x*20,x*0],np.c_[x*20,x*0],"water_oil",WET,size=(16,16))
    for s in np.arange(196,landing,30):
        for side in (-1,1):
            p,f,u,d = basin.frame(s,side*5.8)
            _panel(w,p+u,d,u,.6,2.5,"hazard",flags=BOTH)
            w.lamp(p+u*2.2,red if side<0 else blue,.55,LAMP_ROW,12,24)


# At the shared forks the lighting and crane feet straddle both
# carriageways. Leave a margin outside the diverging lanes.
def quay_edge(s,k):
    offset = quay.halves(s)[int(k>0)]+.85
    if k>0 and (s<337 or 826<s<970 or 1350<s<1510 or 2070<s<2370):
        offset = 24
    if k<0 and (365<s<545 or 1000<s<1090 or 2100<s<2440):
        offset = 31 if 2100<s<2255 else 21 if 2255<s<2280 else 22
    return k*offset


# The orange glass heads face both ways. Stand the post clear outside the
# carriageway edge while the lamp arm reaches over the outer lane.
def sodium(r,start,end):
    for i,s in enumerate(np.arange(start,end,30)):
        for k in (-1,1):
            if r is quay and k < 0 and 2245 < s < 2295:
                continue
            a,b = r.halves(s)
            x = k*((b if k>0 else a)+1.95)
            if r is quay:
                x = quay_edge(s,k) + k*1.15
            p,f,u,d = r.frame(s,x)
            tag = ("road",r.name,round(np.floor(s/PIECE)*PIECE,1))
            high = 7.4
            head = p+u*high-k*d*2.5
            _panel(w,p+u*high/2-k*d*.45,k*d,u,3.5,high,
                   "quay_lamp",tag,BOTH|GLOW|CLEAR,NEAR)
            # Both lamps light the paving. Alternate the reflected streaks.
            w.lamp(head-u*.63,(255,132,32),.68,0,21,58,tag,glow=i%4==1+k)


# Pack the working port into alternating pockets along the straight
# sides of the circuit. The long side has one paint scheme per tier.
def freight_row(r,start,side,count):
    for i in range(count):
        s = start+24*i
        x = (abs(quay_edge(s,side))+2.45 if r is quay else r.half+3.3)
        p,f,u,d = r.frame(s,side*x)
        h = 2.8*(3+(i+side)%3)
        tex = "container_"+"cfbead"[(int(start)//8+i)%6]
        _panel(w,p+up*h*.5,-side*f,up,24,h,tex,flags=BOTH|GLOW,uv=(256,128*round(h/2.8)))
        _panel(w,p-f*12+d*side*2.6+up*h*.5,d,up,5.2,h,"rust_plate",layer=NEAR)
        if i==count-1:
            _panel(w,p+f*12+d*side*2.6+up*h*.5,d,up,5.2,h,tex,uv=(128,128*round(h/2.8)))


# Night shift. The doors of one bay are still open, light on the wet apron.
def shed(r,s,side):
    x = abs(quay_edge(s,side))+4 if r is quay else r.half+5
    p,f,u,d = r.frame(s,side*x)
    p = p-up*1
    _panel(w,p+up*7,side*f,up,56,14,"rust_plate",uv=(896,256))
    for k in (-1,1):
        _panel(w,p+f*k*28+d*side*6+up*7,d,up,12,14,"garage_wall",uv=(384,384))
        _panel(w,p+f*k*16-d*side*.12+up*5,-side*f,up,9,8,"garage_door")
    _panel(w,p+up*5-d*side*.12,f,up,10,8,"station_window",flags=BOTH|GLOW,uv=(384,128))
    _panel(w,p+up*13.7-d*side*1,f,d,56,3,"rust_plate",uv=(896,96))
    w.lamp(p+up*6-d*side*1.4,blue,1.3,0,24,95,glow=False)


# The ship stands on the inside of the north wharf. The portholes
# alternate with dark bays, and hawsers come down to the mooring posts.
def liner():
    for i in range(5):
        p,f,u,d = quay.frame(1530+30*i,-16)
        _panel(w,p+up*8,f,up,30,24,"rust_plate",uv=(256,256))
        _panel(w,p+up*10+d*.3,f,up,30,3,"liner_ports",flags=BOTH|GLOW,uv=(160,128))
        _panel(w,p+up*18+d*.3,f,up,30,4,"container_e",uv=(256,128))
        if i%2==0:
            w.lamp(p+up*20,red,.7,LAMP_BLINKS,10,16)
            a,b = p+up*13,p+f*14+d*5
            _panel(w,(a+b)/2,unit(b-a),up,np.linalg.norm(b-a),.24,"post")


# The heavy transfer cranes are deliberately lower than the towers
# out to sea. Their cabs and beams cross the driver's field of view.
def wharf():
    sodium(quay,15,quay.length)
    sodium(bridge_road,600,1200)
    for r,s,side,count in [(bridge_road,663,1,4),(bridge_road,928,-1,3),
                           (bridge_road,1280,1,4),(quay,48,-1,4),(quay,382,-1,3),
                           (quay,719,-1,4),(quay,1170,1,3),(quay,1810,-1,4),
                           (quay,2190,1,2),(quay,2570,1,3)]:
        freight_row(r,s,side,count)
    for r,s,side in [(bridge_road,837,1),(bridge_road,1110,1),(quay,232,-1),
                     (quay,611,1),(quay,917,-1),(quay,1280,-1),
                     (quay,1735,-1),(quay,1980,-1),(quay,2380,-1)]:
        shed(r,s,side)
    liner()
    for s in (120,293,590,735,937,1250,1490,1710,1910,2175,2410,2550):
        p,f,u,d = quay.frame(s)
        left,right = quay_edge(s,-1)-4,quay_edge(s,1)+4
        crane(p+d*(left+right)/2,d,right-left,15)
    for s in (692,874,1078):
        p,f,u,d = bridge_road.frame(s)
        crane(p,unit(np.cross(f,up)),21,20)
    # Valve gallery, four courses with a dark seam between them.
    for s in (480,510,540,570):
        p,f,u,d = quay.frame(s,14)
        for j in range(4):
            _panel(w,p+up*(1.4+j*2.2),f,up,30,2,"pipe_in",uv=(512,128))
    for s in (700,755,787,839):
        p,f,u,d = bridge_road.frame(s)
        _panel(w,p-d*8+up*3,d,up,2,8,"crane_steel",flags=CLEAR|BOTH)
    for s in np.arange(0,quay.length,15):
        k = -1 if s>1250 else 1
        if abs(quay_edge(s,k))>11:
            k = -k
        if abs(quay_edge(s,k))>11:
            continue
        p,f,u,d = quay.frame(s,quay_edge(s,k))
        _panel(w,p+u*.46,d,u,.72,.95,"hazard",flags=BOTH,layer=NEAR)


# An auxiliary gas drum, between the harbour proper and the ramps.
def pressure_vessel():
    centre = np.array([-125.,-77.,0.])
    for i in range(18):
        a,b = np.pi*i/9,np.pi*(i+1)/9
        x,y = [centre+34*np.array([np.cos(t),np.sin(t),0]) for t in (a,b)]
        _panel(w,(x+y)/2+up*36,unit(y-x),up,12,72,"tank",uv=(128,896))
        if i%3==0:
            w.lamp(x+up*73,red,1.25,LAMP_BLINKS,16,35)
            _panel(w,x+up*38,unit(y-x),up,2,76,"crane_steel",flags=CLEAR|BOTH,uv=(128,1280))


# Longshore light. Bridge begins in the same steel underside world as the city's
# great bridge (girders, orange flange, blue-white magnet lamps), rolls upright into
# the harbour reveal (lit cranes, unloading freighter, welder's scaffold, orange fog),
# and finishes through a steel harbour entrance arch onto the quay.
def approach_span():
    # 1. City-bridge underside (s = 0..340) + 180-degree roll (340..565): same steel world as city.py.
    for x in (-940, -700):
        crane(np.array([x, -160., 0]), north, 44, 76)
        box(w, (x + 60, -160, 74), (120, 22, 3), east, "rust_plate", metre=12)
    dress_steel_edge(bridge_road, 0.0, 568.0, flange="crane_steel", strip_tex="sign_b",
                     flange_h=0.78, step=28.0, shoulder=True, ribs=True, rib_every=22.0, marks=True)
    # Overhead steel cross-beams & warm/cool underside bays along the inverted approach (clear of 2.6 m camera).
    for idx_u, s in enumerate(np.arange(36.0, 336.0, 56.0)):
        p, f, u, d = bridge_road.frame(s, 0.0)
        utag = ("br_under", idx_u)
        for sk in (-1, 1):
            _panel(w, p + d * (sk * 6.9) + u * 3.6, d, u, 0.65, 7.2, "crane_steel", utag, CLEAR | BOTH, NEAR, (64, 256))
        _panel(w, p + u * 6.9, d, u, 14.4, 1.4, "crane_steel", utag, CLEAR | BOTH, ALWAYS, (256, 64))
        _panel(w, p + u * 7.6, d, f, 14.4, 12.0, "under_deck" if idx_u % 2 == 0 else "rust_plate",
               utag, BOTH, NEAR, (128, 128))
        # Orange steel flange bar accent across the underside bay.
        _panel(w, p + u * 6.15, d, u, 13.6, 0.36, "hazard", utag, BOTH | GLOW, NEAR, (256, 32))
    # Suspended maintenance gondola with warm lit cabin window hanging outside the inverted deck.
    gp, gf, gu, gd = bridge_road.frame(195.0, -9.2)
    gtag = ("br_gondola", 0)
    box(w, gp + gu * 1.4, (5.2, 2.5, 2.3), gf, ("crane_steel", "rust_plate"), gtag, ALWAYS)
    _panel(w, gp + gu * 1.4 + gd * 1.32, gf, gu, 3.6, 1.3, "liner_ports", gtag, BOTH | GLOW, ALWAYS, (128, 64))
    w.lamp(gp + gu * 1.6 + gd * 2.1, (255, 205, 110), 0.58, 0, 18.0, 52.0, gtag)
    # Blue-white magnet lamps + alternating warm/cool underside bay wash up through the roll.
    for idx_l, s in enumerate(np.arange(18.0, 540.0, 26.0)):
        tag = ("road", bridge_road.name, round(np.floor(s / PIECE) * PIECE, 1))
        in_roll = s >= 340.0
        for sk in (-1, 1):
            col = (85, 225, 255) if s < 480.0 else (255, 148, 42)
            w.lamp(bridge_road.place(s, sk * 5.85, 0.52), col, 0.42, LAMP_ROW, 11.0, 0.0, tag)
        warm = idx_l % 2 == 0
        bar_col = (255, 165, 68) if (warm or s >= 460.0) else (82, 185, 255)
        w.lamp(bridge_road.place(s, 0.0, 5.4), bar_col, 0.0, 0, 26.0, 62.0 if not in_roll else 46.0, tag, glow=False)
    # Open portal truss frames at the start and end of the 180-degree roll (framing the harbour reveal!).
    for idx_p, s in enumerate((340.0, 540.0)):
        p, f, u, d = bridge_road.frame(s, 0.0)
        ptag = ("br_portal", idx_p)
        for sk in (-1, 1):
            _panel(w, p + d * (sk * 7.2) + u * 4.5, d, u, 1.4, 9.0, "crane_steel", ptag, CLEAR | BOTH, ALWAYS, (64, 256))
            w.lamp(p + d * (sk * 7.2) + u * 9.3, red, 0.78, LAMP_BLINKS, 14.0, 20.0, ptag)
        _panel(w, p + u * 8.2, d, u, 15.8, 1.8, "crane_steel", ptag, CLEAR | BOTH, ALWAYS, (256, 64))
        _panel(w, p + u * 7.1, d, u, 14.8, 0.35, "hazard", ptag, BOTH | GLOW, ALWAYS, (256, 32))

    # 2. Descending reveal into the harbour (s = 568..1350): steel parapets, orange fog, cranes, ship, welder.
    dress_steel_edge(bridge_road, 568.0, 1345.0, flange="crane_steel", strip_tex="hazard",
                     flange_h=0.82, step=28.0, skip_r=((1205.0, 1295.0),),
                     shoulder=True, ribs=True, rib_every=28.0, marks=False)
    for side in (-1, 1):
        beside(w, bridge_road, side, [("crane_steel", 0, 3, 5)], 0, 331, 20, 40, CLEAR | BOTH)
        beside(w, bridge_road, side, [("hazard", 0, -.55, 3)], 335, 900, 14, 30, BOTH)
    # Extra high portal crane right past the roll (s = 595) framing the harbour reveal in orange fog!
    p595, f595, _, _ = bridge_road.frame(595.0)
    crane(p595, unit(np.cross(f595, up)), 22, 22)
    # Welder's scaffold + dazzling cold arc light right at (-275, -152, 57) where r_harbour.c spits sparks!
    wtag = ("br_welder", 0)
    box(w, (-275.0, -151.0, 56.2), (6.0, 2.2, 1.4), east, ("crane_steel", "rust_plate"), wtag, ALWAYS)
    _panel(w, (-275.0, -152.2, 57.6), east, up, 6.0, 1.2, "hazard", wtag, BOTH, NEAR, (128, 32))
    w.lamp((-275.0, -152.0, 57.2), (145, 232, 255), 0.72, LAMP_BLINKS, 22.0, 72.0, wtag)
    # Orange harbour fog floodlight wash along the open descent (s = 560..1180).
    for s in np.arange(575.0, 1180.0, 42.0):
        tag = ("road", bridge_road.name, round(np.floor(s / PIECE) * PIECE, 1))
        w.lamp(bridge_road.place(s, 0.0, 7.5), (255, 132, 30), 0.0, 0, 34.0, 62.0, tag, glow=False)

    # 3. Unloading cargo freighter moored in the south-west approach basin (-250, -228, 0) + sea crane (-305, -92, 0):
    # Immediately visible below and ahead as the car rolls upright into the harbour!
    stag = ("br_ship", 0)
    box(w, (-250.0, -228.0, 5.5), (108.0, 22.0, 11.0), east, ("rust_plate", "steel_deck"), stag, ALWAYS, bottom=False)
    _panel(w, (-250.0, -216.8, 7.6), east, up, 92.0, 2.8, "plane_skin", stag, BOTH, ALWAYS, (512, 64))
    _panel(w, (-250.0, -216.7, 9.6), east, up, 64.0, 2.0, "liner_ports", stag, BOTH | GLOW, ALWAYS, (256, 64))
    # Aft bridge deckhouse with glowing cabin decks and red masthead beacon.
    box(w, (-292.0, -228.0, 16.5), (18.0, 18.0, 11.0), east, ("station_wall", "steel_deck"), stag, ALWAYS, bottom=False)
    _panel(w, (-292.0, -218.8, 18.5), east, up, 15.0, 3.2, "liner_ports", stag, BOTH | GLOW, ALWAYS, (128, 64))
    _panel(w, (-282.8, -228.0, 18.5), north, up, 15.0, 3.2, "liner_ports", stag, BOTH | GLOW, ALWAYS, (128, 64))
    w.lamp((-292.0, -228.0, 28.0), red, 1.0, LAMP_BLINKS, 20.0, 40.0, stag)
    # Coloured cargo containers stacked on the ship's deck + orange berth glow.
    for ci, (cx, cy, ctex) in enumerate(((-252.0, -224.0, "container_a"), (-232.0, -231.0, "container_c"),
                                         (-212.0, -224.0, "container_b"), (-212.0, -232.0, "container_d"))):
        box(w, (cx, cy, 13.8), (15.0, 6.2, 5.6), east, (ctex, "rust_plate"), stag, ALWAYS, flags=GLOW, bottom=False)
    # Tall unloading portal crane straddling the moored ship + container hanging on its hook!
    crane(np.array([-240.0, -228.0, 0.0]), north, 34, 34)
    box(w, (-240.0, -222.0, 24.5), (13.0, 3.6, 3.4), east, ("container_b", "rust_plate"), stag, ALWAYS, flags=GLOW)
    for dy_c in (-1.4, 1.4):
        _panel(w, (-240.0, -222.0 + dy_c, 31.0), east, up, 0.28, 10.0, "hazard", stag, BOTH, ALWAYS)
    for lx in (-282.0, -240.0, -202.0):
        w.lamp((lx, -214.0, 13.5), (255, 138, 32), 0.95, 0, 38.0, 72.0, stag)
    # Seaward gantry crane on the north-west side of the descent (-305, -92, 0) holding a container high over the water!
    ctag = ("br_hook", 0)
    crane(np.array([-305.0, -92.0, 0.0]), east, 34, 48)
    box(w, (-305.0, -92.0, 35.0), (14.0, 3.8, 3.8), east, ("container_c", "rust_plate"), ctag, ALWAYS, flags=GLOW)
    for dx_c in (-4.5, 4.5):
        _panel(w, (-305.0 + dx_c, -92.0, 42.5), east, up, 0.30, 11.5, "hazard", ctag, BOTH, ALWAYS)
    w.lamp((-305.0, -92.0, 32.0), (255, 146, 38), 0.88, 0, 36.0, 68.0, ctag)

    sign_bridge(bridge_road, 952, "board_harbour")
    station(w, bridge_road, 1250, 1)
    w.thing("figure", bridge_road, 1244, x=6.4, name="attendant", p=(2, 105))

    # 4. Grand Harbour Entrance Arch on Bridge approach (s = 1150, well clear of Quay.0):
    # Twin trussed gate towers (clear outside road) + glowing board_harbour (board_city on back).
    ap, af, au, ad = bridge_road.frame(1150.0, 0.0)
    atag = ("br_arch", 0)
    for sk in (-1, 1):
        base = ap + ad * (sk * 8.2)
        for ax in (af, ad):
            _panel(w, base + au * 8.5, ax, au, 2.4, 17.0, "crane_steel", atag, CLEAR | BOTH | GLOW, ALWAYS, (128, 768))
        w.block(bridge_road, 1150.0, 1.2, sk * 8.2, 1.2, 0.0, 17.0, kind="hard")
        w.lamp(base + au * 17.6, red, 0.95, LAMP_BLINKS, 18.0, 34.0, atag)
        w.lamp(base - ad * (sk * 1.4) + au * 6.8, (255, 145, 36), 0.72, 0, 26.0, 62.0, atag)
    # Heavy steel arch girder spanning at u = 7.4..10.4 m (plenty of clearance over 2.6 m camera!).
    _panel(w, ap + au * 8.9, ad, au, 18.8, 3.0, "crane_steel", atag, CLEAR | BOTH | GLOW, ALWAYS, (512, 128))
    _panel(w, ap + au * 7.25, ad, au, 16.4, 0.45, "hazard", atag, BOTH | GLOW, ALWAYS, (384, 32))
    # Wide glowing harbour name sign in the kit's lettering (`board_harbour` front, `board_city` back).
    _panel(w, ap - af * 0.35 + au * 9.6, ad, au, 13.6, 4.4, "board_harbour", atag, GLOW, ALWAYS, (128, 128))
    _panel(w, ap + af * 0.35 + au * 9.6, -ad, au, 13.6, 4.4, "board_city", atag, GLOW, ALWAYS, (128, 128))


# Blocks of stacked boxes with a different company at each end. Reuse
# road stations so the rows turn with the road and clear its forks.
def yard():
    for side in (-1,1):
        for i,s in enumerate(np.arange(30,stacks.length-29,30)):
            if side==-1 and (s<144 or s>1700 or 160<s<370 or 1150<s<1310):
                continue
            if side==1 and 920<s<1170:
                continue
            if any(abs(s-a)<48 or abs(s-b)<48 for a,b in stacks.edges()) or abs(s-490)<36:
                continue
            hl, hr = stacks.halves(s)
            if (hr if side > 0 else hl) > 7.5:
                continue
            edge_x = (hr if side > 0 else hl) + 2.6
            p,f,u,d = stacks.frame(s,side*edge_x)
            height = 2.6*(3+(i+side)%3)
            for level,high in [(0,height-2.6),(height-2.6,2.6)]:
                tex = "container_"+"abdcef"[(i*5+side+int(level))%6]
                _panel(w,p+u*(level+high/2),-side*f,u,30,high,tex,
                       uv=(256,128*round(high/2.6)),flags=BOTH|GLOW)
            _panel(w,p+u*height/2+d*side*3-f*15,d,u,6,height,"container_e",
                   layer=NEAR,uv=(128,128*round(height/2.6)))
            _panel(w,p+u*height+d*side*3,f,d,30,6,"rust_plate",layer=NEAR)
    station(w,stacks,490,2,side=-1)
    for i,s in enumerate([353,873]):
        p,f,u,d = stacks.frame(s)
        crane(p,d,26,30)
        name = "lift"+str(i)
        w.thing("gate",stacks,s,name=name)
        w.block(stacks,s,1.1,0,6,high=4,thing=name)
        w.thing("sound",stacks,s,p=(4,160))
        for offset in (-60,60):
            board(w,stacks,s+offset,1,"hazard",4,2)
    barrier(w,cut,55,"mesh_gate","mesh")
    barrier(w,cut,365,"boards")
    for s,name in [(55,"mesh_gate"),(365,"boards")]:
        p,f,u,d = cut.frame(s)
        crane(p,d,48 if s==55 else 18,24)
        w.group = name
        for side in (-1,1):
            _panel(w,p+u*13+d*(4*side),d,u,.18,22,"rust_plate")
        w.group = None
    w.thing("area",cut,426,target="boards",p=(500,900,1))
    w.thing("sign",cut,22,target="mesh_gate",p=(1,))


# Western working basins: Keel.0 dry-dock mole, Slipway with half-built hull and
# arc welders, Outfall & Pipe.3 with rushing water and rats' eyes, Reflectors & Landing
# with moored crew boat, bollards, ropes, and asleep gulls.
def west_docks():
    # --- 1. Keel.0 (0..339.5): dry-dock mole, amber shipyard lights, caisson hut & service gantry ---
    dress_steel_edge(dock, 16.0, 324.0, flange="rust_plate", strip_tex="hazard",
                     flange_h=0.72, step=24.0,
                     skip_l=((230.0, 262.0),),
                     skip_r=((46.0, 132.0),),
                     shoulder=True, ribs=True, rib_every=28.0)
    for idx_k, s in enumerate(np.arange(26.0, 320.0, 34.0)):
        tag = ("road", dock.name, round(np.floor(s / PIECE) * PIECE, 1))
        col = (255, 168, 56) if idx_k % 2 == 0 else (92, 198, 255)
        w.lamp(dock.place(s, 0.0, 5.4), col, 0.0, 0, 24.0, 52.0, tag, glow=False)
        for sk in (-1, 1):
            if (sk > 0 and 46.0 <= s <= 132.0) or (sk < 0 and 230.0 <= s <= 262.0):
                continue
            p, f, u, d = dock.frame(s, sk * 5.65)
            _panel(w, p + u * 0.55, d, u, 0.55, 1.1, "post", tag, BOTH, NEAR, (32, 64))
    # Lit dockmaster's caisson hut + overhead dry-dock service portal framing Keel.0 around s = 175.
    kp, kf, ku, kd = dock.frame(175.0, 0.0)
    ktag = ("keel_mole", 0)
    hut_p = kp - kd * 11.2
    box(w, hut_p + ku * 3.0, (12.0, 6.2, 6.0), kf, ("rust_plate", "block_roof"), ktag, ALWAYS, bottom=False)
    _panel(w, hut_p + kd * 3.16 + ku * 3.2, kf, ku, 8.6, 2.2, "station_window", ktag, BOTH | GLOW, ALWAYS, (192, 64))
    w.lamp(hut_p + kd * 4.2 + ku * 3.6, (255, 186, 78), 0.78, 0, 24.0, 64.0, ktag)
    w.block(dock, 175.0, 6.2, -11.2, 3.2, 0.0, 6.0, kind="hard")
    # Overhead steel service frame at s = 210 (u = +7.4 m, well clear of camera!).
    p2, f2, u2, d2 = dock.frame(210.0, 0.0)
    for sk in (-1, 1):
        _panel(w, p2 + d2 * (sk * 6.8) + u2 * 4.2, d2, u2, 1.3, 8.4, "crane_steel", ktag, CLEAR | BOTH, ALWAYS, (64, 256))
    _panel(w, p2 + u2 * 7.8, d2, u2, 14.8, 1.6, "crane_steel", ktag, CLEAR | BOTH, ALWAYS, (256, 64))
    _panel(w, p2 + u2 * 6.85, d2, u2, 13.6, 0.35, "hazard", ktag, BOTH | GLOW, ALWAYS, (256, 32))
    w.lamp(p2 + u2 * 6.5, (255, 172, 62), 0.72, 0, 26.0, 62.0, ktag)

    # --- 2. Slip.0 / .1 / .2 (0..813): shipyard slipway, half-built steel hull & electric blue welders ---
    dress_steel_edge(slip, 14.0, slip.length - 10.0, flange="rust_plate", strip_tex="hazard",
                     flange_h=0.78, step=26.0,
                     skip_r=((150.0, 206.0), (485.0, 545.0)),
                     shoulder=True, ribs=True, rib_every=28.0)
    # Shipyard cranes straddling/flanking the slipway with lit operator cabs!
    for idx_sc, s in enumerate((110.0, 285.0, 445.0, 635.0)):
        sp, sf, su, sd = slip.frame(s, 0.0)
        crane(sp - sd * 3.0, unit(np.cross(sf, up)), 26, 22 if idx_sc < 3 else 18)
    # Half-built steel ship hull on keel blocks & open skeletal ribs right beside Slip.0 & Slip.1 (seaward left)!
    htag = ("slip_hull", 0)
    for hi, s in enumerate(np.arange(68.0, 465.0, 28.0)):
        hp, hf, hu, hd = slip.frame(s, -20.0)
        # Unfinished lower rust-red hull plating tapering at bow/stern + open steel rib frames rising above!
        h_plate = 12.5 if 110.0 <= s <= 410.0 else 7.8
        _panel(w, hp + up * (h_plate * 0.5), hf, up, 27.0, h_plate, "rust_plate", htag, BOTH, ALWAYS, (256, 128))
        _panel(w, hp - hd * 12.0 + up * (h_plate * 0.5), hf, up, 27.0, h_plate, "plane_skin", htag, BOTH, ALWAYS, (256, 128))
        # Open steel skeletal rib arches & scaffolding staging rising to 22 m!
        _panel(w, hp + up * 11.5, hd, up, 3.2, 21.0, "crane_steel", htag, CLEAR | BOTH | GLOW, ALWAYS, (128, 512))
        _panel(w, hp - hd * 6.0 + up * 18.0, hd, up, 14.0, 2.2, "crane_steel", htag, CLEAR | BOTH, ALWAYS, (256, 64))
        # Electric arc-welder blue-white flashes along the half-built hull ribs & scaffold!
        if hi % 2 == 0:
            w.lamp(hp + hd * 2.2 + up * (h_plate + 1.8), (138, 236, 255), 0.96, LAMP_BLINKS, 34.0, 88.0, htag)
        else:
            w.lamp(hp + hd * 2.4 + up * 5.0, (255, 194, 88), 0.72, 0, 28.0, 62.0, htag)
    # Slipway lighting: cold electric welder blue-white on Slip.0/.1, warm amber tapering to cyan on Slip.2.
    for idx_sl, s in enumerate(np.arange(24.0, slip.length - 16.0, 32.0)):
        tag = ("road", slip.name, round(np.floor(s / PIECE) * PIECE, 1))
        if s < 515.0:
            col = (128, 224, 255) if idx_sl % 2 == 0 else (255, 188, 86)
        else:
            col = (255, 168, 64) if s < 710.0 else (85, 220, 255)
        w.lamp(slip.place(s, 0.0, 5.8), col, 0.0, 0, 26.0, 56.0, tag, glow=False)
        for sk in (-1, 1):
            if sk > 0 and (150.0 <= s <= 206.0 or 485.0 <= s <= 545.0):
                continue
            w.lamp(slip.place(s, sk * 6.05, 0.9), col, 0.42, LAMP_ROW, 10.0, 0.0, tag)
    # Stacked hull plates & steel staging bays on Slip.2 left side (s = 560..695) so Slip.2 is never bare!
    s2tag = ("slip2_yard", 0)
    for si, s in enumerate((575.0, 625.0, 675.0)):
        sp, sf, su, sd = slip.frame(s, -11.5)
        box(w, sp + up * 3.0, (16.0, 4.6, 6.0), sf, ("container_b" if si % 2 == 0 else "rust_plate", "steel_deck"),
            s2tag, ALWAYS, bottom=False)
        w.lamp(sp + sd * 3.0 + up * 3.4, (255, 178, 72), 0.65, 0, 20.0, 54.0, s2tag)

    # --- 3. Reflectors (0..108, OLD_ROAD): OLD-flagged edge rails & reflector posts (appear with old lamps!) ---
    rtag = ("refl_edges", 0)
    for s in np.arange(8.0, crossing.length - 4.0, 14.0):
        for sk in (-1, 1):
            rp, rf, ru, rd = crossing.frame(s, sk * 6.15)
            _panel(w, rp + ru * 0.55, rd, ru, 0.28, 1.1, "post", rtag, BOTH | OLD, NEAR, (16, 64))
            _panel(w, rp + ru * 0.92 - rd * (sk * 0.14), rf, ru, 0.28, 0.36, "sign_b", rtag, BOTH | GLOW | OLD, ALWAYS, (64, 64))
    for a, b in pieces(crossing, 0.0, crossing.length):
        s_r = steps(a, b, 22.0)
        n_r = len(s_r)
        for sk in (-1, 1):
            P = np.c_[np.full(n_r, sk * 6.06), np.zeros(n_r)]
            Q = np.c_[np.full(n_r, sk * 6.22), np.full(n_r, 0.56)]
            if sk < 0:
                P, Q = Q, P
            strip(w, crossing, s_r, P, Q, "old_rail", BOTH | OLD, NEAR, rtag, size=(2.0, 0.56))

    # --- 4. Landing (0..155): timber/steel jetty kerb, bollards, ropes, lit crew boat & asleep gulls ---
    dress_steel_edge(shore, 4.0, shore.length - 12.0, flange="wood_deck", strip_tex="wall_white",
                     flange_h=0.58, step=22.0, shoulder=True, ribs=True, rib_every=24.0)
    ltag = ("landing_pier", 0)
    for li, s in enumerate(np.arange(14.0, shore.length - 14.0, 18.0)):
        for sk in (-1, 1):
            lp, lf, lu, ld = shore.frame(s, sk * 6.35)
            # Heavy iron mooring bollard + warm brass jetty lamp!
            _panel(w, lp + lu * 0.48, ld, lu, 0.48, 0.96, "rust_plate", ltag, BOTH, NEAR, (32, 64))
            _panel(w, lp + lu * 0.48, lf, lu, 0.48, 0.96, "rust_plate", ltag, BOTH, NEAR, (32, 64))
            if li % 2 == 0:
                w.lamp(lp + lu * 1.05, (255, 204, 118), 0.48, LAMP_ROW, 16.0, 34.0, ltag)
            # Pale sleeping gulls perched neatly along the outer jetty rail & bollards!
            if sk < 0 and li % 2 == 1:
                for gx in (-0.32, 0.18):
                    _panel(w, lp + lf * gx + lu * 1.08, lf, lu, 0.34, 0.24, "screen_white", ltag, BOTH, NEAR, (32, 32))
        w.lamp(shore.place(s, 0.0, 4.8), (255, 204, 118), 0.0, 0, 22.0, 50.0, ltag, glow=False)
    # Warm-lit crew boat moored right beside Landing (s = 74, left seaward side x = -14.5) with mooring ropes!
    bp, bf, bu, bd = shore.frame(74.0, -14.5)
    btag = ("crew_boat", 0)
    box(w, bp - up * 1.4, (28.0, 7.6, 3.6), bf, ("rust_plate", "wood_deck"), btag, ALWAYS, bottom=False)
    box(w, bp - bf * 2.5 + up * 1.9, (12.0, 5.6, 3.2), bf, ("station_wall", "block_roof"), btag, ALWAYS, bottom=False)
    _panel(w, bp - bf * 2.5 + bd * 2.86 + up * 2.1, bf, up, 9.6, 1.4, "liner_ports", btag, BOTH | GLOW, ALWAYS, (192, 64))
    _panel(w, bp + bf * 3.55 + up * 2.1, bd, up, 4.8, 1.4, "liner_ports", btag, BOTH | GLOW, ALWAYS, (128, 64))
    # Mast + warm glowing amber-gold crew-boat lantern visible all the way down Reflectors!
    _panel(w, bp - bf * 4.5 + up * 6.5, bf, up, 0.32, 6.2, "post", btag, BOTH, ALWAYS)
    w.lamp(bp - bf * 4.5 + up * 9.8, (255, 212, 122), 0.92, 0, 32.0, 68.0, btag)
    w.lamp(bp + bd * 4.2 + up * 2.4, (255, 200, 112), 0.72, 0, 26.0, 62.0, btag)
    # Two taut mooring hawsers tying the crew boat bow & stern to the jetty bollards!
    for ds_r, s_bol in ((-9.0, 68.0), (9.0, 86.0)):
        a = bp + bf * ds_r + bd * 3.6 + up * 0.2
        b = shore.place(s_bol, -6.35, 0.65)
        _panel(w, (a + b) * 0.5, unit(b - a), up, np.linalg.norm(b - a), 0.18, "post", btag, BOTH, NEAR)
    # Small warm-lit timber landing shelter on the right shoulder (s = 46, x = +10.2, clear outside road).
    sh_p, sh_f, sh_u, sh_d = shore.frame(46.0, 10.2)
    box(w, sh_p + up * 2.1, (10.0, 4.6, 4.2), sh_f, ("wood_deck", "block_roof"), ltag, ALWAYS, bottom=False)
    _panel(w, sh_p - sh_d * 2.36 + up * 2.2, sh_f, up, 6.8, 1.8, "station_window", ltag, BOTH | GLOW, ALWAYS, (128, 64))
    w.lamp(sh_p - sh_d * 3.2 + up * 2.6, (255, 206, 124), 0.62, 0, 20.0, 52.0, ltag)
    w.block(shore, 46.0, 5.2, 10.2, 2.5, 0.0, 4.2, kind="hard")
    w.thing("figure", shore, 53.0, 7.6, 0.0, name="attendant.landing", yaw=-90, p=(2, 105))

    # --- 5. Pipe.3 (856..997) & Outfall.0 / .1 (0..896): storm culvert, rushing water & rats' eyes ---
    p3tag = ("pipe3_sluice", 0)
    # Concrete culvert wingwalls outside Pipe.3's full 22 m half-width + overhead sluice-gate beam at s = 975 (well below Crown!).
    for sk in (-1, 1):
        for s in (885.0, 935.0, 975.0):
            pp, pf, pu, pd = tube.frame(s, sk * 24.5)
            _panel(w, pp + up * 4.5, pf, up, 42.0, 9.0, "rock_wet", p3tag, BOTH, ALWAYS, (256, 128))
    sp3, sf3, su3, sd3 = tube.frame(975.0, 0.0)
    for sk in (-1, 1):
        _panel(w, sp3 + sd3 * (sk * 23.5) + up * 5.0, sd3, up, 1.8, 10.0, "crane_steel", p3tag, CLEAR | BOTH, ALWAYS, (64, 256))
    _panel(w, sp3 + up * 8.6, sd3, up, 49.0, 2.2, "crane_steel", p3tag, CLEAR | BOTH, ALWAYS, (512, 64))
    _panel(w, sp3 + up * 7.3, sd3, up, 46.0, 0.45, "hazard", p3tag, BOTH | GLOW, ALWAYS, (512, 32))
    for s in (880.0, 925.0, 970.0):
        w.lamp(tube.place(s, 0.0, 6.2), (68, 228, 174), 0.72, 0, 32.0, 74.0, p3tag)

    # Outfall.0/.1: wet concrete storm-channel walls, sea-green drain light, rushing waterfalls & rats' eyes!
    dress_steel_edge(outfall, 8.0, outfall.length - 18.0, flange="barrier_concrete", strip_tex="sign_e",
                     flange_h=0.88, step=26.0,
                     skip_l=((262.0, 328.0),),
                     skip_r=((262.0, 328.0), (432.0, 496.0), (850.0, 896.0)),
                     shoulder=True, ribs=True, rib_every=28.0)
    # Overhead steel pipe-bridges / sluice gantries spanning Outfall (high u = +7.4 m, clear of camera!).
    for gi, s in enumerate((145.0, 385.0, 585.0, 755.0)):
        op, of, ou, od = outfall.frame(s, 0.0)
        gtag = ("outfall_gantry", gi)
        for sk in (-1, 1):
            _panel(w, op + od * (sk * 7.4) + ou * 4.4, od, ou, 1.4, 8.8, "crane_steel", gtag, CLEAR | BOTH, ALWAYS, (64, 256))
        _panel(w, op + ou * 8.0, od, ou, 16.4, 1.8, "pipe_in", gtag, BOTH, ALWAYS, (256, 64))
        _panel(w, op + ou * 6.95, od, ou, 15.2, 0.35, "hazard", gtag, BOTH | GLOW, ALWAYS, (256, 32))
        w.lamp(op + ou * 6.6, (72, 232, 168), 0.78, 0, 28.0, 68.0, gtag)
    # Rushing outfall waterfalls & white-foam spillway chutes pouring from overhead culvert mouths right beside the road!
    for wi, s in enumerate((95.0, 220.0, 540.0, 685.0)):
        wp, wf, wu, wd = outfall.frame(s, -8.2)
        wtag = ("outfall_flow", wi)
        # Tall wet-rock culvert headwall + pipe discharge mouth pouring white water down right beside the left parapet!
        box(w, wp - wd * 3.8 + up * 4.5, (16.0, 5.2, 9.0), wf, ("rock_wet", "concrete"), wtag, ALWAYS, bottom=False)
        _panel(w, wp - wd * 1.15 + up * 6.4, wf, up, 11.0, 3.2, "pipe_in", wtag, BOTH, ALWAYS, (128, 64))
        # Shimmering white-foam cascade pouring from z = +6.5 m down past the left window to the sea!
        _panel(w, wp - wd * 0.95 + up * 3.0, wf, up, 9.2, 6.8, "foam", wtag, BOTH | GLOW, ALWAYS, (256, 256))
        _panel(w, wp - wd * 0.85 + up * 1.2, wf, up, 10.6, 5.2, "river", wtag, WET | BOTH | GLOW, ALWAYS, (256, 256))
        _panel(w, wp - wd * 2.8 - up * (wp[2] - 0.35), wf, wd, 16.0, 7.5, "foam", wtag, BOTH | GLOW, ALWAYS, (256, 128))
        w.lamp(wp - wd * 0.4 + up * 3.8, (76, 240, 184), 0.95, 0, 30.0, 78.0, wtag)
    # Sea-green storm-channel light along Outfall + pairs of tiny glowing yellow rats' eyes in dark right drain niches!
    for idx_o, s in enumerate(np.arange(30.0, outfall.length - 30.0, 34.0)):
        if 265.0 <= s <= 325.0:
            continue
        tag = ("road", outfall.name, round(np.floor(s / PIECE) * PIECE, 1))
        col = (68, 228, 172) if idx_o % 3 != 2 else (255, 162, 56)
        w.lamp(outfall.place(s, 0.0, 5.6), col, 0.0, 0, 26.0, 54.0, tag, glow=False)
    r_eye_tag = ("outfall_rats", 0)
    for s in (75.0, 195.0, 365.0, 565.0, 660.0, 790.0):
        rp, rf, ru, rd = outfall.frame(s, 6.45)
        # Dark drain grate niche + two close pinpoint yellow-amber eyes gleaming low by the kerb!
        _panel(w, rp + ru * 0.44, rf, ru, 1.4, 0.62, "rust_plate", r_eye_tag, BOTH, NEAR, (64, 32))
        for ds_e in (-0.08, 0.08):
            w.lamp(rp + rf * ds_e - rd * 0.08 + ru * 0.38, (255, 228, 92), 0.11, LAMP_BLINKS, 3.0, 0.0, r_eye_tag)
# Open steel gasholder drum with external lattice guide-frame rings, ladders, red lamps,
# and clean north-face openings for both Drum tangents.
def tower():
    def ring(t, z, r=32):
        """Wall position at a bearing clockwise from the two openings."""
        return np.array([410 + r * np.sin(t), 289 + r * np.cos(t), z])
    for i in range(32):
        a, b = (i - 16) * np.pi / 16, (i - 15) * np.pi / 16
        p, q = ring(a, 0), ring(b, 0)
        d = unit(q - p)
        high = 68 + 4 * (i % 4 == 0)
        in_slit = 11 <= i < 20
        for z, h in ([(0, 5), (20, 32)] if in_slit else [(0, high)]):
            _panel(w, (p + q + up * (2 * z + h)) / 2, d, up, 6.35, h, "tank", flags=BOTH, uv=(128, 128 * h / 7))
        # External steel lattice guide-frame rings wrapping the colossal gasholder (8 chords x 2 tiers).
        if i % 4 == 0:
            c = (i - 12) * np.pi / 16
            slit_quad = any(11 <= k < 20 for k in range(i, i + 4))
            for rz in (42.0, 70.0):
                if slit_quad and rz > 60.0:
                    continue
                rp0, rp1 = ring(a, rz, 33.8), ring(c, rz, 33.8)
                _panel(w, (rp0 + rp1) * 0.5, unit(rp1 - rp0), up, 26.2, 3.0, "crane_steel",
                       tag=("drum_ring", int(rz)), flags=BOTH | CLEAR | GLOW, layer=ALWAYS, uv=(512, 64))
        if i % 4 == 0:
            if i == 12:
                # Keep upper west tangent exit (z = 52..74) completely clear on pier 12.
                _panel(w, ring(a, 25, 33.6), d, up, 3.0, 50.0, "crane_steel", flags=BOTH | CLEAR, uv=(128, 1280))
            else:
                _panel(w, ring(a, 39, 33.6), d, up, 3.0, 78.0, "crane_steel", flags=BOTH | CLEAR, uv=(128, 2048))
            w.lamp(ring(a, 78, 33.6), red, 1.1, LAMP_BLINKS, 14, 24)
            w.lamp(ring(a, 48, 34.4), red, 0.72, LAMP_BLINKS, 12, 20)
        elif i % 8 == 2 and not in_slit:
            # Exterior vertical access ladder & cage with glowing amber inspection landing light!
            _panel(w, ring(a, 36, 33.9), d, up, 1.4, 66.0, "crane_steel",
                   tag=("drum_ladder", i), flags=BOTH | CLEAR, layer=NEAR, uv=(64, 1536))
            w.lamp(ring(a, 36, 34.5), (255, 138, 42), 0.55, 0, 16.0, 32.0, tag=("drum_ladder", i))
        for z in (18, 38, 56):
            if i % 4 == 0:
                col_in = (255, 118, 42) if z != 38 else (95, 208, 255)
                w.lamp(ring(a, z, 23), col_in, 0.42, 0, 20, 52)


# Gasholder approaches (Drum.0/.1), high Crown catwalk, crane Flight, vertical Loop,
# and eastern Freight highway: each with a distinct edge, light colour, and landmarks.
def upper_and_east():
    # --- 1. Drum.0 (0..1007) & Drum.1 (1007..1432): furnace-red/copper gasholder viaducts ---
    # Dress approach (16..512) and upper exit/descent (952..1410), leaving the banked inner spiral open.
    dress_steel_edge(holder, 16.0, 512.0, flange="rust_plate", strip_tex="hazard",
                     flange_h=0.78, step=42.0, shoulder=False, ribs=False)
    dress_steel_edge(holder, 952.0, holder.length - 115.0, flange="rust_plate", strip_tex="hazard",
                     flange_h=0.78, step=42.0, skip_l=((978.0, 1036.0),),
                     shoulder=False, ribs=False)
    # Overhead red-lit gas-main pipe arches leading into Drum.0 + steel trestle portals on Drum.1!
    for di, s in enumerate((135.0, 365.0, 1110.0, 1295.0)):
        dp, df, du, dd = holder.frame(s, 0.0)
        dtag = ("drum_arch", di)
        for sk in (-1, 1):
            _panel(w, dp + dd * (sk * 6.5) + du * 4.4, dd, du, 1.3, 8.8, "crane_steel", dtag, CLEAR | BOTH, ALWAYS, (64, 256))
            w.lamp(dp + dd * (sk * 6.5) + du * 9.0, red, 0.65, LAMP_BLINKS, 14.0, 18.0, dtag)
        _panel(w, dp + du * 8.0, dd, du, 14.4, 1.8, "pipe_in" if s < 500.0 else "crane_steel",
               dtag, CLEAR | BOTH, ALWAYS, (256, 64))
        _panel(w, dp + du * 6.95, dd, du, 13.4, 0.35, "hazard", dtag, BOTH | GLOW, ALWAYS, (256, 32))
        w.lamp(dp + du * 6.5, (255, 108, 42), 0.72, 0, 26.0, 62.0, dtag)
    # Lit gas-compressor manifold house beside Drum.0 approach (s = 225, right side x = +12.5)!
    cp, cf, cu, cd = holder.frame(225.0, 12.5)
    ctag = ("drum_comp", 0)
    box(w, cp + up * 4.2, (16.0, 7.6, 8.4), cf, ("tank", "block_roof"), ctag, ALWAYS, bottom=False)
    _panel(w, cp - cd * 3.86 + up * 4.4, cf, up, 11.5, 2.6, "station_window", ctag, BOTH | GLOW, ALWAYS, (192, 64))
    w.lamp(cp - cd * 4.8 + up * 4.8, (255, 124, 46), 0.85, 0, 28.0, 68.0, ctag)
    w.block(holder, 225.0, 8.2, 12.5, 4.0, 0.0, 8.4, kind="hard")
    # Warm furnace-copper light along Drum approach & descent.
    for s in list(np.arange(35.0, 515.0, 36.0)) + list(np.arange(965.0, holder.length - 25.0, 36.0)):
        tag = ("road", holder.name, round(np.floor(s / PIECE) * PIECE, 1))
        w.lamp(holder.place(s, 0.0, 5.4), (255, 112, 42), 0.0, 0, 26.0, 54.0, tag, glow=False)
        for sk in (-1, 1):
            if sk < 0 and 978.0 <= s <= 1036.0:
                continue
            w.lamp(holder.place(s, sk * 5.05, 0.88), (255, 118, 46), 0.38, LAMP_ROW, 9.0, 0.0, tag)

    # --- 2. Crown (0..625): high silver-blue catwalk over the giant pipe + expansion loops & vent stacks ---
    dress_steel_edge(crown, 48.0, crown.length - 18.0, flange="crane_steel", strip_tex="sign_b",
                     flange_h=0.74, step=36.0, shoulder=False, ribs=True, rib_every=36.0)
    for ci, s in enumerate((95.0, 215.0, 340.0, 475.0)):
        kp, kf, ku, kd = crown.frame(s, 0.0)
        ktag = ("crown_arch", ci)
        for sk in (-1, 1):
            _panel(w, kp + kd * (sk * 5.8) + ku * 4.2, kd, ku, 1.2, 8.4, "crane_steel", ktag, CLEAR | BOTH, ALWAYS, (64, 256))
        _panel(w, kp + ku * 7.8, kd, ku, 13.0, 1.6, "pipe_in", ktag, BOTH, ALWAYS, (256, 64))
        _panel(w, kp + ku * 6.85, kd, ku, 12.0, 0.32, "sign_b", ktag, BOTH | GLOW, ALWAYS, (256, 32))
        w.lamp(kp + ku * 6.4, (145, 202, 255), 0.72, 0, 26.0, 60.0, ktag)
    # Tall red-beacon pressure vent stacks standing beside Crown (left side x = -7.8 m).
    for vi, s in enumerate((170.0, 305.0, 435.0)):
        vp, vf, vu, vd = crown.frame(s, -7.8)
        vtag = ("crown_vent", vi)
        _panel(w, vp + up * 9.0, vf, up, 1.8, 18.0, "tank", vtag, BOTH, ALWAYS, (64, 384))
        _panel(w, vp + up * 9.0, vd, up, 1.8, 18.0, "tank", vtag, BOTH, NEAR, (64, 384))
        w.lamp(vp + up * 18.6, red, 0.85, LAMP_BLINKS, 18.0, 28.0, vtag)
    for s in np.arange(32.0, crown.length - 20.0, 36.0):
        tag = ("road", crown.name, round(np.floor(s / PIECE) * PIECE, 1))
        w.lamp(crown.place(s, 0.0, 5.2), (145, 198, 255), 0.0, 0, 24.0, 54.0, tag, glow=False)
        for sk in (-1, 1):
            w.lamp(crown.place(s, sk * 4.55, 0.85), (145, 206, 255), 0.36, LAMP_ROW, 9.0, 0.0, tag)

    # --- 3. Flight (0..910): crane's flight with jib portals, suspended operator cabs & runway gold light ---
    # Leave wing-jump gap (68..126) completely open!
    dress_steel_edge(jump, 8.0, 64.0, flange="crane_steel", strip_tex="hazard",
                     flange_h=0.72, step=32.0, shoulder=False, ribs=False)
    dress_steel_edge(jump, 130.0, jump.length - 18.0, flange="crane_steel", strip_tex="hazard",
                     flange_h=0.72, step=42.0, shoulder=False, ribs=False)
    # Bright landing touchdown beacons framing the far lip of the Flight gap (s = 132).
    lp, lf, lu, ld = jump.frame(132.0, 0.0)
    ftag = ("flight_jib", 0)
    for sk in (-1, 1):
        _panel(w, lp + ld * (sk * 5.0) + lu * 2.2, ld, lu, 0.9, 4.4, "hazard", ftag, BOTH | GLOW, ALWAYS, (64, 128))
        w.lamp(lp + ld * (sk * 5.0) + lu * 4.6, (255, 196, 68), 0.85, 0, 24.0, 62.0, ftag)
    # Crane jib lattice portal frames along the Flight descent + two hanging lit crane operator cabins!
    for fi, s in enumerate((225.0, 395.0, 580.0, 765.0)):
        jp, jf, ju, jd = jump.frame(s, 0.0)
        jtag = ("flight_jib", fi + 1)
        for sk in (-1, 1):
            _panel(w, jp + jd * (sk * 5.6) + ju * 4.4, jd, ju, 1.3, 8.8, "crane_steel", jtag, CLEAR | BOTH | GLOW, ALWAYS, (64, 256))
            w.lamp(jp + jd * (sk * 5.6) + ju * 9.0, red, 0.62, LAMP_BLINKS, 14.0, 18.0, jtag)
        _panel(w, jp + ju * 8.0, jd, ju, 12.6, 1.8, "crane_steel", jtag, CLEAR | BOTH | GLOW, ALWAYS, (256, 64))
        _panel(w, jp + ju * 6.9, jd, ju, 11.6, 0.34, "hazard", jtag, BOTH | GLOW, ALWAYS, (256, 32))
        w.lamp(jp + ju * 6.4, (255, 196, 68), 0.72, 0, 26.0, 58.0, jtag)
        if fi in (0, 1):
            # Lit crane operator cabin slung just outside the right boom (high clear of Quay.2!).
            cab_p = jp + jd * 8.8 + ju * 4.2
            box(w, cab_p, (6.4, 3.6, 3.8), jf, ("container_c", "rust_plate"), jtag, ALWAYS, bottom=False)
            _panel(w, cab_p - jd * 1.86, jf, ju, 4.8, 1.6, "station_window", jtag, BOTH | GLOW, ALWAYS, (128, 64))
            w.lamp(cab_p - jd * 2.6, (255, 206, 98), 0.78, 0, 24.0, 56.0, jtag)
    for s in list(np.arange(20.0, 62.0, 24.0)) + list(np.arange(148.0, jump.length - 20.0, 34.0)):
        tag = ("road", jump.name, round(np.floor(s / PIECE) * PIECE, 1))
        w.lamp(jump.place(s, 0.0, 5.2), (255, 196, 68), 0.0, 0, 24.0, 54.0, tag, glow=False)
        for sk in (-1, 1):
            w.lamp(jump.place(s, sk * 4.05, 0.85), (255, 196, 68), 0.36, LAMP_ROW, 9.0, 0.0, tag)

    # --- 4. Loop (0..1486): steel flanges, cyan/gold speed-gate hoops & shore tank farm ---
    dress_steel_edge(loop, 18.0, loop.length - 22.0, flange="crane_steel", strip_tex="hazard",
                     flange_h=0.76, step=36.0, shoulder=False, ribs=True, rib_every=36.0)
    # Tall overhead steel speed-gate hoops flanking the loop entry, exit, and high eastern viaduct!
    for li, s in enumerate((135.0, 260.0, 625.0, 775.0, 955.0, 1135.0, 1315.0)):
        lp, lf, lu, ld = loop.frame(s, 0.0)
        ltag = ("loop_hoop", li)
        for sk in (-1, 1):
            _panel(w, lp + ld * (sk * 6.5) + lu * 4.4, ld, lu, 1.3, 8.8, "crane_steel", ltag, CLEAR | BOTH | GLOW, ALWAYS, (64, 256))
        _panel(w, lp + lu * 8.0, ld, lu, 14.4, 1.7, "crane_steel", ltag, CLEAR | BOTH | GLOW, ALWAYS, (256, 64))
        strip_t = "sign_b" if s < 650.0 else "hazard"
        _panel(w, lp + lu * 6.95, ld, lu, 13.4, 0.36, strip_t, ltag, BOTH | GLOW, ALWAYS, (256, 32))
        lcol = (85, 228, 255) if s < 650.0 else (255, 178, 52)
        w.lamp(lp + lu * 6.4, lcol, 0.72, 0, 26.0, 60.0, ltag)
    # Lit dockside storage tank farm standing on the south-east shore beside Loop (s = 760..1080, right side)!
    for ti, s in enumerate((790.0, 920.0, 1045.0)):
        tp, tf, tu, td = loop.frame(s, 22.0)
        ttag = ("loop_tank", ti)
        box(w, tp + up * 9.0, (16.0, 16.0, 18.0), tf, ("tank", "block_roof"), ttag, ALWAYS, bottom=False)
        _panel(w, tp - td * 8.15 + up * 10.0, tf, up, 12.0, 2.2, "hazard", ttag, BOTH | GLOW, ALWAYS, (192, 32))
        w.lamp(tp + up * 19.0, red, 0.95, LAMP_BLINKS, 20.0, 32.0, ttag)
        w.lamp(tp - td * 10.0 + up * 8.0, (255, 172, 54), 0.78, 0, 28.0, 64.0, ttag)
    for idx_lp, s in enumerate(np.arange(32.0, loop.length - 26.0, 36.0)):
        tag = ("road", loop.name, round(np.floor(s / PIECE) * PIECE, 1))
        in_loop = 310.0 <= s <= 610.0
        lcol = (85, 228, 255) if (in_loop or idx_lp % 3 == 0) else (255, 178, 52)
        w.lamp(loop.place(s, 0.0, 5.5), lcol, 0.0, 0, 26.0, 56.0, tag, glow=False)
        for sk in (-1, 1):
            w.lamp(loop.place(s, sk * 5.05, 0.85), lcol, 0.38, LAMP_ROW, 9.0, 0.0, tag)

    # --- 5. Freight.0 / .1 (0..732): concrete port parapets, customs checkpoint, intermodal yard ---
    dress_steel_edge(freight, 18.0, freight.length - 24.0, flange="barrier_concrete", strip_tex="hazard",
                     flange_h=0.86, step=26.0,
                     skip_l=((622.0, 654.0),),
                     skip_r=((528.0, 610.0), (622.0, 654.0)),
                     shoulder=False, ribs=False)
    # Port freight-customs checkpoint gantry & lit customs booth (s = 165, left shoulder x = -11.5)!
    fp, ff, fu, fd = freight.frame(165.0, 0.0)
    ft_tag = ("freight_gate", 0)
    for sk in (-1, 1):
        _panel(w, fp + fd * (sk * 7.6) + fu * 4.5, fd, fu, 1.5, 9.0, "crane_steel", ft_tag, CLEAR | BOTH, ALWAYS, (64, 256))
    _panel(w, fp + fu * 8.2, fd, fu, 16.8, 2.0, "crane_steel", ft_tag, CLEAR | BOTH, ALWAYS, (384, 64))
    _panel(w, fp + fu * 7.05, fd, fu, 15.6, 0.38, "hazard", ft_tag, BOTH | GLOW, ALWAYS, (384, 32))
    booth_p = fp - fd * 11.4
    box(w, booth_p + up * 2.8, (11.0, 5.2, 5.6), ff, ("garage_wall", "block_roof"), ft_tag, ALWAYS, bottom=False)
    _panel(w, booth_p + fd * 2.66 + up * 3.0, ff, up, 8.2, 2.0, "station_window", ft_tag, BOTH | GLOW, ALWAYS, (192, 64))
    w.lamp(booth_p + fd * 3.6 + up * 3.4, (255, 198, 96), 0.78, 0, 26.0, 66.0, ft_tag)
    w.block(freight, 165.0, 5.8, -11.4, 2.8, 0.0, 5.6, kind="hard")
    # Stacked intermodal container freight yard along Freight.0 left side (s = 235..495) + second gantry at 495!
    fy_tag = ("freight_yard", 0)
    for yi, s in enumerate((250.0, 305.0, 360.0, 445.0)):
        yp, yf, yu, yd = freight.frame(s, -12.8)
        tex = "container_" + "aced"[yi % 4]
        box(w, yp + up * 4.2, (24.0, 6.4, 8.4), yf, (tex, "rust_plate"), fy_tag, ALWAYS, flags=GLOW, bottom=False)
        w.lamp(yp + yd * 4.2 + up * 5.2, (255, 152, 46), 0.68, 0, 26.0, 58.0, fy_tag)
    p495, f495, u495, d495 = freight.frame(495.0, 0.0)
    for sk in (-1, 1):
        _panel(w, p495 + d495 * (sk * 7.6) + u495 * 4.5, d495, u495, 1.5, 9.0, "crane_steel", fy_tag, CLEAR | BOTH, ALWAYS, (64, 256))
    _panel(w, p495 + u495 * 8.2, d495, u495, 16.8, 2.0, "crane_steel", fy_tag, CLEAR | BOTH, ALWAYS, (384, 64))
    w.lamp(p495 + u495 * 6.8, (255, 152, 46), 0.78, 0, 28.0, 64.0, fy_tag)
    # Warm highway sodium floodlights along Freight.0/.1!
    for s in np.arange(36.0, freight.length - 30.0, 36.0):
        tag = ("road", freight.name, round(np.floor(s / PIECE) * PIECE, 1))
        w.lamp(freight.place(s, 0.0, 6.2), (255, 152, 46), 0.0, 0, 28.0, 60.0, tag, glow=False)
        for sk in (-1, 1):
            if sk > 0 and 528.0 <= s <= 610.0:
                continue
            w.lamp(freight.place(s, sk * 6.1, 1.0), (255, 162, 52), 0.42, LAMP_ROW, 12.0, 0.0, tag)


# A deep hull with a high red oxide boot stripe and a forecastle.
def ship():
    for side in (-1,1):
        chain = [(-711,280),(-640,164),(-335,164),(-191,216),(-161,280)]
        for (x,y),(a,b) in zip(chain,chain[1:]):
            p,q = np.array([x,280+side*(y-280),0]),np.array([a,280+side*(b-280),0])
            for z,h,tex in [(0,8,"rust_plate"),(8,25,"plane_skin")]:
                _panel(w,(p+q)/2+up*(z+h/2),unit(q-p),up,np.linalg.norm(q-p),h,
                       tex,uv=(np.linalg.norm(q-p)*8,128*h/8))
            w.lamp(p+up*34,red,.9,LAMP_BLINKS,40,90)
    # Broad hatch covers read as bands of colour from the crane. Their
    # baked colour is independent of the road lights on the decks below.
    for x in range(-610,-340,60):
        _panel(w,(x,280,33),east,north,60,232,"rust_plate",flags=BOTH|GLOW,uv=(128,512))
        for y in (207,351):
            _panel(w,(x,y,33.3),east,north,49,52,
                   "container_e" if y==207 else "container_a",flags=BOTH|GLOW)
    _panel(w,(-270,280,33),east,north,140,124,"rust_plate",flags=BOTH|GLOW,uv=(256,256))
    box(w,(-395,280,40),(98,98,28),east,"tank",metre=9)
    crane(np.array([-312.,280,47]),north,42,32)
    for s in [704,887]:
        p,f,u,d = dock.frame(s)
        crane(p,unit(np.cross(f,up)),78,55)


# A slide projector and six by four white boxes, one on the hook.
def cinema():
    for i in range(6):
        for j in range(4):
            w.group = "screen_box" if (i,j)==(0,3) else None
            _panel(w,(9-12*i,35,10.6+5.2*j),-east,up,12,5.2,"container_e")
    w.group = "screen_box"
    for x in (5,13):
        _panel(w,(x,35,37),east,up,.24,21,"rust_plate")
    w.group = None
    w.thing("gate",quay,nearest(quay,0,170),name="screen_box")
    w.group = "projector"
    _panel(w,(-21,35.2,18.4),-east,up,36,20.25,"screen_white",flags=FILM,uv=(128,72))
    w.group = None
    w.thing("film",quay,nearest(quay,0,195),name="projector",p=(3,155))
    crane(np.array([-21.,35,0]),east,164,42)


# Separate running rails and the open span of the flight out of the drum.
def spans():
    for a,b in [(0,388),(644,rails.length)]:
        surface(w,rails,a,b,kind="steel_deck",step=6)
    # The two breaks overlap neither each other nor the turnout.
    lengths = [(388,445),(445,580),(580,644)]
    for a,b in [span for lo,hi in lengths for span in pieces(rails,lo,hi)]:
        s = steps(a,b,6)
        for lo,hi in [(-4,-.7),(.7,4)]:
            if (lo>0 and a<445) or (lo<0 and a>=580):
                continue
            x = np.ones_like(s)
            strip(w,rails,s,np.c_[x*lo,x*0],np.c_[x*hi,x*0],"tram_rail",ROAD|WET)
    for a,b in [(0,68),(126,jump.length)]:
        surface(w,jump,a,b,kind="steel_deck",step=5)
    jump.ground("nothing",68,126)
    for r,a,b in [(rails,388,644),(jump,68,126)]:
        for s in (a,b):
            for side in (-1,1):
                w.lamp(r.place(s,r.half*side,1),red,.85,LAMP_BLINKS,20,60)
    for s,side in [(388,1),(445,1),(580,-1),(644,-1)]:
        p,f,u,d = rails.frame(s,side*2.4)
        _panel(w,p+u*.48,d,u,3.1,.94,"hazard",flags=BOTH|GLOW)
        w.lamp(p+u*1.1,red,.6,LAMP_BLINKS,8,12)
    for s in [322,683]:
        p,f,u,d = rails.frame(s)
        crane(p,unit(np.cross(f,up)),20,16)


# A crane holds the whole load together over the east road.
def freight_barrier(r,s,name):
    p,f,u,d = r.frame(s)
    crane(p,d,22,24)
    w.group = name
    for i in range(3):
        _panel(w,p+u*(1.4+i*2.8),d,u,14,2.8,
               "container_"+"aec"[i])
    for side in (-1,1):
        _panel(w,p+u*15+d*(5*side),d,u,.23,16,"hazard")
    w.group = None
    w.block(r,s,.7,0,7,high=8,thing=name)
    w.thing("gate",r,s,name=name)


# The freight wall is one solid load, released by Ines. Old lamps
# illuminate another crossing out over the sea on the western slipway.
def routes():
    for i,(r,destination) in enumerate([(bridge_road,(1,2)),(freight,(3,1)),(shore,(5,2))],1):
        w.thing("start",r,60 if i==1 else r.length-60,yaw=0 if i==1 else 180,p=(i,))
        w.thing("exit",r,12 if i==1 else r.length-12,p=destination)
    w.thing("title",bridge_road,632,p=(2,))
    for i,(a,b) in enumerate(quay.edges()):
        w.thing("follow",quay,(a+b)/2,p=(i+1,))
    w.thing("rival",quay,686,x=3.6,name="ines",p=(3,0))
    w.thing("traffic",quay,300,p=(0,0,0,0,0,0))
    sign_bridge(quay,nearest(quay,840,210)-114,"board_flats_right",17,5)
    p,f,u,d = quay.frame(770)
    _panel(w,p-d*11+u*12,d,u,2,24,"crane_steel",("gantry",quay.name,770),BOTH|CLEAR,uv=(128,1024))
    sign_bridge(freight,405,"board_flats")
    sign_bridge(slip,507,"board_tide")
    sign_bridge(slip,720,"old_sign")
    sign_bridge(shore,55,"old_sign")
    sign_bridge(stacks,97,"board_harbour")
    sign_bridge(outfall,646,"board_harbour")
    sign_bridge(dock,nearest(dock,-728,246)-114,"board_tide_left",15,5)
    station(w,outfall,294,3,dark=True,name="hut")
    # The switch cabin overlooks the right-hand lane of the freight tram.
    _panel(w,(698,618,19),north,up,2,24,"crane_steel",flags=CLEAR|BOTH,uv=(128,1024))
    box(w,(697,619,13),(12,7,10),east,"rust_plate")
    _panel(w,(697,615.4,16),east,up,11,3,"station_window",flags=BOTH|GLOW)
    _panel(w,(703.2,619,16),north,up,7,3,"station_window",flags=BOTH|GLOW)
    w.thing("sound",quay,nearest(quay,410,600),p=(3,320))
    freight_barrier(freight,638,"freight_wall")

    for i,(r,s) in enumerate([(cut,32),(loop,55),(basin,135),(jump,22),(slip,546)],1):
        w.thing("sign",r,s,p=(i,))
    for r,s,name,k,n in [(crown,145,"tape",0,6),(cut,262,"valve",2,3),
                         (deck,55,"paint",3,4),(dock,416,"card",4,3)]:
        w.thing("pick",r,s,x=6 if name=="card" else 0,name=name,p=(k,n))


cylinder()
for r in w.roads:
    if r is tube or r is hoist:
        continue
    if r is deck:
        # The thin steel apron and its raised kerbs share a single mesh
        # at both distances. No road below it casts light up onto it.
        for a,b in pieces(r,0,None):
            s = steps(a,b,12)
            x = np.ones_like(s)
            strip(w,r,s,np.c_[-x*5,x*0],np.c_[x*5,x*0],"steel_deck",ROAD|WET|GLOW)
            for side in (-1,1):
                strip(w,r,s,np.c_[x*5*side,x*0],np.c_[x*5*side,x*.52],
                      "hazard",BOTH|GLOW,size=(None,6))
        continue
    if r is basin:
        moorings()
        continue
    if r is crossing:
        for a,b in pieces(r,0,None):
            s = steps(a,b,12)
            x = np.ones_like(s)
            for j in range(3):
                strip(w,r,s,np.c_[x*(4*j-6),x*0],np.c_[x*(4*j-2),x*0],
                      "old_lane",ROAD|OLD|GLOW,size=(4,4))
        for s in np.arange(0,r.length,15):
            for side in (-1,1):
                w.lamp(r.place(s,5.8*side,1),blue,.4,LAMP_ROW,8,6)
        continue
    if r not in (rails,jump):
        material = "steel_deck" if r.grounds[0][2]=="steel" else "concrete"
        surface(w,r,kind=material,step=4.85 if r in (holder,quay,bridge_road,jump) else 7,far=24,wet=True,lanes=1 if material=="steel_deck" else 2)
    if r is not quay:
        markers(r)
sea(w,0,-880,-240,-560,-80,cell=80,tex="water_oil",cover=40)
for side in (-1,1):
    beside(w,quay,side,[("quay",10,0,8)],step=24,far=48,flags=BOTH)
    beside(w,loop,side,[("crane_steel",0,-1.6,4)],step=14,far=25,flags=BOTH|CLEAR)
approach_span()
wharf()
west_docks()
pressure_vessel()
yard()
tower()
upper_and_east()
ship()
cinema()
spans()
routes()
meetings()

from kit.stretch import stretch
stretch(w, 5, (bridge_road, 178, None), (quay, nearest(quay,310,0), nearest(quay,631,600)),
        (stacks, 0, stacks.length-85))
stretch(w, 6, (quay, 60, nearest(quay,0,328)), (dock, 0, dock.length-88))
w.write("build/harbour.raw")
