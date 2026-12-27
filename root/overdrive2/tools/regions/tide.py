"""A motor road on two levels at low water. Each stretch of the shipping
channel has the very same chainage as the road on the bottom. The two
slipways come through the surface on opposite sides of the circuit.
"""
from kit import *

w = World("tide", horizon=5, dusk=(200, 4), dawn=(64, 4))
channel = w.road("Sea", [(0,0,0), (0,1100,0,240), (760,1100,0,240),
                         (760,-320,0,240), (0,-320,0,240), (0,0,0)],
                 width=22, bank=0, ground="water", sides=("soft","soft"), room="sea")
bottom = w.road("Deep", Line(channel.line.p-[0,0,9],channel.line.up), width=22, ground="wet")
for r in (channel,bottom):
    w.tie(r.end.out(0), r, 0)
banks = [(0,405), (765,950), (1820,2060), (2360,2740), (3720,channel.length)]
for a,b in banks:
    channel.ground("wet",a,b)

cause = w.road("Causeway", [(-580,-470,11), (-580,-315,6,110), (-350,-130,3,140),
                            (-17,-100,2,90), channel.at(100).into(-17)], ground="wet")
west = w.road("Foam", [bottom.at(450).out(-16), (-90,590,-7,85),
                        (-90,695,5,85), channel.at(840).into(-16)], width=10, lanes=2)
east = w.road("Spray", [bottom.at(1930).out(-16), (925,610,-8,130),
                         (920,480,7,110), channel.at(2470).into(-16)], width=10, lanes=2)
tanker = w.road("Tanker", [channel.at(590).out(16), (16,850,3,108),
                           (744,850,3,88), channel.at(2110).into(16)],
                width=10, lanes=2, bank=0, ground="steel")
tanker.bank(192,747,90,95)
mill = w.road("Mill", [bottom.at(2720).out(-16), (836,-491,-9,96),
                       (505,-336,-9,90), bottom.at(3490).into(-16)],
              width=10, lanes=2, ground="wet")

# A missed crossing drops onto a shortcut that bypasses the village.
spur = w.road("Spur", [channel.at(2580).out(16), (744,-65,1,94), (525,-65,1)], width=10, lanes=2)
span = w.road("Span", [spur.end.out(0), (425,-65,1)], width=10, lanes=2, flags=OLD_ROAD)
street = w.road("Village", [span.end.out(0), (265,-65,1,64), (265,605,6)],
                width=10, lanes=2, ground="cobbles")
shelf = w.road("Shelf", [bottom.at(2580).out(16), (744,-65,-9,94), (525,-65,-9)], width=10, lanes=2)
reef = w.road("Reef", [shelf.end.out(0), (16,-65,-9,140), bottom.at(320).into(16)],
              width=10, lanes=2, bank=0)
# The two exits over the old road have solid approaches on both shores.
def crossing(name, port, end):
    """A short span with a landing broad enough to turn round on."""
    start,forward,_,_ = port.port.frame(port.x)
    link = w.road(name, [port, tuple(start+forward*104)], width=10, lanes=2, flags=OLD_ROAD)
    return w.road(name+"Pier", [link.end.out(0), *end],width=10,lanes=2)


ring = crossing("Ring", street.end.out(0), [(265,818,8)])
port = crossing("Port", street.at(335).out(10), [(275,544,8,70),
                                                  (626,544,10)])
# The two graphs must split even at junctions only the other storey uses.
channel.cuts.update(bottom.cuts)
bottom.cuts.update(channel.cuts)
for i,(a,b) in enumerate(channel.edges()):
    w.thing("follow", channel, (a+b)/2, p=(i+1,))
for i,(r,region,there,name) in enumerate(((cause,0,2,"coast"),(port,2,3,"harbour"),(ring,6,1,"ring"))):
    w.thing("start", r, r.length-84 if i else 84, yaw=180 if i else 0, name="from_"+name, p=(i+1,))
    w.thing("exit", r, r.length-20 if i else 20, name="to_"+name, p=(region,there))
w.thing("start",cause,84,p=(0,))
w.thing("traffic",cause,95,p=(0,0,0,0,0,0))
w.thing("title",cause,205,p=(5,))
w.thing("rival",channel,292,x=3.8,name="sal",p=(6,0))

# Paint the remembered street first. Its verges and reflectors belong to
# the present, so that a driver can aim even with the lamps switched off.
for r in w.roads:
    if r.flags & OLD_ROAD:
        surface(w,r,kind="old",step=8,far=16)
        for sign in (-1,1):
            rail(w,r,sign,s0=8 if r.name=="Port" else 0,tex="old_rail")
w.style = 20
for side,a,b in [(-1,218,316), (1,232,288), (-1,355,458), (1,562,680), (-1,648,755)]:
    row(w,street,side,a,b,heights=(2,3),depth=7,gap=3,seed=a,off=18 if a==562 else 2.3,signs=False)
gantry(w,street,702,"old_sign")
w.style = 0
for key,faces in w.faces.items():
    w.faces[key] = [(tex,flags|OLD,layer,p,uv) for tex,flags,layer,p,uv in faces]

# Top and bottom have separate skies. The underside is lower, to leave
# the car and the skimming wake clear of it.
for x in range(-840,1180,84):
    for y in range(-672,1360,84):
        for z,tex,flags in ((-.12,"sea",0),(-9.4,"sea_floor",GLOW),(-.4,"sea",GLOW)):
            if (x < -240 or x > 1000 or y > 1200 or y < -510) and z < -.2:
                continue
            points = [(x,y,z),(x,y+84,z),(x+84,y+84,z),(x+84,y,z)]
            if z == -.4:
                points.reverse()
            # The underside is close overhead. Two broad swells per tile
            # keep the fast, short ripples on the outside of the water.
            period = 256 if z == -.4 else 640
            w.face(points,[(0,0),(0,period),(period,period),(period,0)],tex,flags,tag=("tide",x,y))

for r in w.roads:
    if r == channel or r.flags & OLD_ROAD:
        continue
    kind = "steel_deck" if r == tanker else "cobbles" if r == street else "asphalt"
    surface(w,r,kind=kind,wet=r not in (cause,bottom,mill,shelf,reef),step=8,far=24,
            lanes=1 if r == tanker else r.lanes)
for a,b in banks:
    surface(w,channel,a,b,wet=True,step=8,far=24)
    for lo,hi in pieces(channel,a,b):
        s = steps(lo,hi,16)
        for sign in (-1,1):
            inner = np.c_[s*0+sign*10,s*0-.04]
            outer = np.c_[sign*(27+np.sin(s/26)*5),s*0-.09]
            strip(w,channel,s,*((inner,outer) if sign>0 else (outer,inner)),"mud",size=(10,10))
# Nobody can get underneath the approach. The solid caisson goes down
# to the waterline on each side, on the same grid as the road above.
for a,b in pieces(cause,None,None):
    tag = ("road",cause.name,round(a,1))
    for layer,long in ((NEAR,8),(FAR,24)):
        s = steps(a,b,long)
        for sign in (-1,1):
            x = s*0+cause.half*sign
            lip = np.c_[x,s*0]
            foot = np.c_[x,-cause.place(s,x)[:,2]-.5]
            strip(w,cause,s,*((foot,lip) if sign<0 else (lip,foot)),"concrete",layer=layer,tag=tag)
for r in (cause,port,ring,street,spur):
    lamps(w,r,side=0,off=.4,s0=8 if r is spur else 0,height=7,colour=(254,213,140),size=.8,power=72,reach=9)
for r in (bottom,mill,shelf,reef,west,east):
    lamps(w,r,side=0,off=.4,s0=8 if r is shelf else 0,height=6.8,arm=3,colour=(118,255,183),size=1.4,power=115,reach=9)
    for s in np.arange(18,r.length,120):
        sign = -1 if int(s//120)%2 else 1
        x = sign*(r.halves(s)[int(sign>0)]+.85)
        if r not in (shelf,reef,west) and r.place(s,x)[2] < -5:
            # Grow on the outside of the paired roads, never between them.
            if r is mill and (s<160 or s>mill.length-275):
                x = -abs(x)
            if r is bottom:
                if s<350 or 2480<s<2720:
                    x = -r.halves(s)[0]-2.1
                if 2900<s<3510:
                    x = abs(x)
            cross(w,r.place(s,x,-.25),3,3+w.random.random()*2,"weed",layer=NEAR)

# The underside of the water cuts off the compiler's sky rays. Model
# scattered light as a broad sheet above the submerged carriageway.
# These sources affect only the bake, so they use no halo slots.
station_style = 130
for r in (bottom,reef,mill,shelf,west,east):
    for s in np.arange(0,r.length,6):
        if r.place(s)[2] > -4:
            continue
        # Follow the extra paving at slipways too. At the station the
        # forecourt and the adjoining road use different light circuits.
        for side,half in zip((-1,1),r.halves(s)):
            for x in np.arange(3,half+2,6):
                spot = r.place(s,side*x,5)
                w.lamp(spot,(61,191,164),reach=13,power=9,glow=False)
                if r==bottom and abs(s-704)<30:
                    w.lamp(spot,(61,191,164),reach=13,power=9,glow=False,style=station_style)

# Near the surface that sheet would lie over the water, whose underside keeps its light off the road: there it
# comes down to the slipways, closer and dimmer, until they reach the open sky.
for r in (west,east):
    for s in np.arange(0,r.length,2.5):
        deep = -r.place(s)[2]
        if .5 < deep <= 4.8:
            high = deep*.75
            left,right = r.halves(s)
            for x in np.arange(-left+1.2,right,2.5):
                w.lamp(r.place(s,x,high),(61,191,164),reach=6,power=9*(1+high*high)/26*(.35+high*.12),glow=False)

# The approach and submerged bulbs burn steadily. Their pools, seen through the
# moving shoals, float above the much dimmer light down the middle.
for key,lights in w.lights.items():
    w.lights[key] = [(p,c,size,flags & ~LAMP_ROW,reach,power,glow)
                     for p,c,size,flags,reach,power,glow in lights]

# A channel of red and white poles for a skirt. Gaps follow the forks.
for r in [channel]+[r for r in w.roads if r.flags & OLD_ROAD]:
    for s in np.arange(12,r.length,30 if r==channel else 15):
        for sign in (-1,1):
            half = r.halves(s)[int(sign>0)]
            if half>r.half+3:
                continue
            p,f,u,d = r.frame(s,sign*(half+.3))
            tag = ("stake",r.name,s,sign)
            h = 2.2 if r==channel else .9
            # Turn each marker slightly inwards so one plate can be
            # read from the approach and broadside at the next fork.
            v = d*.19+f*(sign*.085)
            w.face([p-v-u,p-v+u*h,p+v+u*h,p+v-u],[(0,128),(0,0),(16,0),(16,128)],
                   "hazard",BOTH,NEAR,tag)
            w.lamp(p+u*h,(255,94,54) if sign<0 else (184,250,236),.82,0,4,0,tag)

# The night staff. The forecourt sign is the only part of the station
# that shows above the shipping channel.
station(w,cause,564,1,side=-1)
station(w,bottom,704,2,side=1,style=station_style)
# Switch just the tall sign, leaving the six tubes and the pumps live.
station_key = (("station","station_2"),station_style)
for items,match in ((w.lights,lambda bulb: bulb[0][2]>0),
                    (w.faces,lambda face: face[0]==w.picture("station_sign"))):
    items[(station_key[0],8)] = [item for item in items[station_key] if match(item)]
    items[station_key] = [item for item in items[station_key] if not match(item)]
# Move the sign and bulb together beyond the deck above the station.
for key in (station_key,(station_key[0],8)):
    for tex,_,_,points,_ in w.faces[key]:
        if tex in (w.picture("pillar"),w.picture("station_sign")):
            points[:,0] += 10
for bulb in w.lights[(station_key[0],8)]:
    bulb[0][0] += 10
w.thing("figure",cause,561,-5.1,name="attendant.jetty",yaw=52)
w.thing("figure",bottom,702,9.8,name="attendant.diver",yaw=-64)
w.thing("figure",cause,579,-8.4,name="estate.waiting",yaw=23)
w.thing("figure",bottom,722,13,name="van.sunk",yaw=-35)
w.thing("figure",street,306,-6.3,name="attendant.waiting",yaw=110)
w.thing("figure",street,311,-7,name="phone_box.crossing")
w.thing("figure",street,335,-6.7,name="attendant.crossing",yaw=65)
w.thing("figure",street,339,-7,name="saloon.crossing",yaw=167)

# A few remnants of the interchange, visible from the opposite carriageway.
for s in (2200,2255,3075,3130,3160):
    p,f,u,d = channel.frame(s,-34)
    box(w,p-u,(7,5,19),f,"pillar",bottom=False)
    box(w,p+u*9,(8,24,3),f,"quay")
    w.lamp(p+u*11,(255,108,52),.85,LAMP_BLINKS,5,2)

# The second rising slip has no board. The shoal leads to it.
for r,s,name in [(cause,370,"tide"),(cause,775,"tide"),(channel,1250,"tide"),
                 (bottom,338,"left")]:
    gantry(w,r,s,"board_"+name,high=2 if r==bottom else 4,bottom=4.6 if r==bottom else 5.6)
for r,s,name in [(channel,476,"tanker_right"),(channel,2510,"ring_right"),
                 (bottom,2530,"mill_left"),(street,221,"harbour_right")]:
    gantry(w,r,s,"board_"+name,wide=17,high=3 if r==bottom else 5,bottom=4.6 if r==bottom else 5.6)
for s in [230,338,440,678]:
    board(w,street,s,-1,"old_chevron",wide=2,high=2,bottom=1)

# The nave, with open ends. The two bell towers are at different heights.
def spire(x,y,z,h,wide):
    """Four dark facets taper from the belfry up to its single red light."""
    corners = [(x+u*wide,y+v*wide,z) for u,v in ((1,1),(1,-1),(-1,-1),(-1,1))]
    for a,b in zip(corners,corners[1:]+corners[:1]):
        w.face([a,(x,y,z+h),b],[(0,512),(128,0),(256,512)],"roof_tile",BOTH)
    w.lamp((x,y,z+h+.3),(255,72,39),.88,LAMP_BLINKS,6,2)


def answer(r,s,style,name):
    """The adjacent windows and their reflections answer a headlight flash."""
    w.thing("lights",r,s,name=name,p=(style,1))
    w.style = style


# The surface road passes within nine metres of the bell. Only the
# underwater approach can ring it, so the region handles this flash.
w.thing("lights",bottom,1416,name="bells",p=(1,2))
w.style = 1
for sign in (-1,1):
    x,y,z = bottom.place(1410,sign*17)
    h = 29 if sign>0 else 16
    box(w,(x,y,z+h/2),(10,10,h),tex="foundation",bottom=False)
    box(w,(x,y,z+h-2),(11,11,4),tex="windows",flags=WINDOWS)
    spire(x,y,z+h,22 if sign>0 else 12,6)
    for s in range(1380,1460,12):
        p,f,u,d = bottom.frame(s,sign*12.6)
        box(w,p+u*3.4,(2.3,2.3,7),f,"pillar",bottom=False,top=False)
        w.lamp(p-d*sign*1.3+u*3.6,(255,164,65),.5,reach=12,power=26)
    box(w,bottom.place(1416,sign*8,7.75),(84,17,1.5),tex="foundation")
    # Pointed arches are open across the lanes. Keep the gilt reveal
    # on each arch in the same light circuit as the windows above it.
    for s in (1376,1400,1424,1456):
        p,f,u,d = bottom.frame(s)
        v = d*sign
        a,b,c = p+v*11+u*3,p+v*7+u*5,p+u*7
        for lo,hi in ((a,b),(b,c)):
            w.face([lo,lo+u*.48,hi+u*.48,hi],[(0,16),(0,0),(128,0),(128,16)],
                   "station_edge",BOTH|GLOW)
        w.face([a,b,p+v*7+u*7,p+v*11+u*7],[(0,128),(128,64),(128,0),(0,0)],
               "foundation",BOTH)
        w.face([b,c,p+v*7+u*7],[(0,64),(224,0),(0,0)],"foundation",BOTH)

# The wall between these last two pillars has washed away. Only the
# rim and twelve coloured panes remain, with water visible between them.
p,f,u,d = bottom.frame(1434,11.8)
p = p+u*3.5
tag = ("glass",0)
for i in range(12):
    angle = np.pi*i/6
    a,b,c = [f*np.cos(t)+u*np.sin(t) for t in (angle,angle+np.pi/12,angle+np.pi/6)]
    w.face([p+3.3*a,p+3.3*c,p+3*c,p+3*a],[(0,0),(128,0),(128,16),(0,16)],
           "station_edge",BOTH|GLOW,NEAR,tag)
    w.face([p+.45*b,p+1.94*a,p+2.88*b,p+1.94*c],[(64,0),(0,64),(64,128),(128,64)],
           "station_window" if i%2 else "station_edge",BOTH|GLOW,NEAR,tag)
w.lamp(p-d*.32,(255,189,76),.56,reach=8,power=14,tag=tag)

w.style = 0
w.thing("sound",channel,1416,p=(5,240))

# The split hull stands on its side. On the straight the car's wheels
# grip its vertical steel deck and the ribs go past like sleepers.
for s in range(345,660,45):
    p,f,u,d = tanker.frame(s)
    box(w,p+u*5-d*6,(45,1,13),f,"rust_plate",up=u,bottom=False)
    box(w,p+u*11,(45,13,1),f,"rust_plate",up=u)
    box(w,p-u*1,(45,14,1.8),f,"rust_plate",up=u)
    box(w,p+u*5+d*6,(1,1,12),f,"hazard",up=u)
    # The rib lights float on the inside of the capsized hull.
    for sign in (-1,1):
        a = p+sign*d*4.75
        w.face([a, a+u*10, a+u*10+f*.42, a+f*.42],
               [(0,128),(0,0),(12,0),(12,128)],"hazard",BOTH|GLOW)
        w.lamp(a+u*3,(255,146,60),1.1,reach=8,power=48)
# Short enamel strips follow the rolled deck between the widely spaced
# transverse ribs. The water covers the low edge once the deck is
# upright, so bring that line just inboard of the waterline.
for s in range(312,696,12):
    for sign in (-1,1):
        x = 2.55 if sign>0 else -4.6
        a,b = tanker.place(s,x,.08),tanker.place(s+7,x,.08)
        c,d = tanker.place(s+7,x+sign*.2,.08),tanker.place(s,x+sign*.2,.08)
        w.face([a,b,c,d],[(0,0),(128,0),(128,16),(0,16)],"station_edge",BOTH|GLOW,NEAR)
for s in (760,940):
    p,f,u,d = tanker.frame(s)
    box(w,p+d*11,(35,6,15),f,"tank",up=u)
    w.lamp(p+d*8+u*2,(255,180,56),.62,reach=15,power=24)
answer(tanker,435,2,"bridge")
box(w,tanker.place(453,0,0)+[0,0,11],(64,14,7),tex="windows",flags=WINDOWS)
for s in (430,448,466):
    w.lamp(tanker.place(s)+[0,7.5,12],(255,210,128),.95,reach=16,power=55)
w.style = 0

# The mill has two sluices. They lift in succession, with the same swell.
for i,s in enumerate((230,335)):
    name = "sluice_"+str(i)
    p,f,u,d = mill.frame(s)
    for sign in (-1,1):
        box(w,p+sign*d*7+u*6,(8,4,15),f,"foundation")
    box(w,p+u*6,(6,15,2),f,"quay")
    w.group = name
    box(w,p+u*1.5,(.7,10,3),f,"hazard")
    w.group = None
    w.thing("gate",mill,s,name=name,p=(0,0,450,8))
    w.block(mill,s,.4,0,5,high=3,thing=name)
answer(mill,276,3,"mill_house")
house(w,mill.place(276,-22,-.8),(35,18),yaw=88,wall="foundation",floors=6,flags=WINDOWS)
w.lamp(mill.place(276,-12,6),(255,180,80),1,reach=21,power=48)
w.style = 0

# A beacon buried up to the lantern. The beam sweeps across Span.
box(w,(478,-86,-6.5),(6,6,6),tex="wall_white")
box(w,(478,-86,-3.7),(8,8,.7),tex="rust_plate")
box(w,(478,-86,-1.2),(5,5,.7),tex="rust_plate")
for x,y in ((1,1),(1,-1),(-1,1),(-1,-1)):
    box(w,(478+2*x,-86+2*y,-2.5),(.28,.28,2),tex="post")
for r,s,i in [(cause,290,4),(channel,3240,5),(reef,412,6),(east,280,7)]:
    answer(r,s,i,"keepers_"+str(i))
    p,f,u,d = r.frame(s,-r.half-17)
    house(w,p-u,(24,10),wall="foundation",floors=2,flags=WINDOWS)
    for k in (-7,0,7):
        w.lamp(p+f*k+d*7+u*3,(255,179,79),.62,reach=19,power=50)
    w.style = 0

# There is no support behind the screen. Both faces use the same frames.
mid,f,u,d = channel.frame(3305)
mid = mid + u*10.2
w.group = "film_6"
film_wall(w,mid,f,25.6,14.4,backing=False)
film_wall(w,mid,-f,25.6,14.4,backing=False)
w.group = None
w.thing("film",place=mid,name="film_6",p=(6,260))
for r,s,x,name,kind,n in [(bottom,1418,-5,"tape_drowned",0,11),(mill,462,1,"mill_valve",2,6),
                          (tanker,492,-.5,"deck_card",4,6),(street,699,-3,"tape_old",0,12),
                          (port,294,1,"slip_paint",3,7),(ring,75,0,"pier_card",4,8)]:
    w.thing("pick",r,s,x,name=name,p=(kind,n))

from kit.stretch import stretch
stretch(w, 11, (channel, 162, None), (channel, 0, 148))
# Things are appended after the replay flags. Saved visits to the older
# lights, gates and finds keep their indices.
w.thing("figure",channel,367,11.65,name="moped.tide",yaw=161,p=(0,0,2))
# The tripod stands in the silt. Looking across the passing car, it
# frames the wheel of glass between two columns on the opposite side.
w.thing("photo",bottom,1455,-8,-.25,name="photo_5",p=(5,3,29,400,-9))
seven(w,bottom,2518,1)
seven(w,bottom,1355,-1)
w.thing("lights",bottom,702,name="keeper_sign",p=(8,2))
w.thing("lights",street,272,name="doorsteps",p=(9,2))

# A patch of amber on the water marks the submerged station even when
# the rest of the village is dark. The keeper switches on both lenses.
for h in (4.6,15):
    w.lamp(bottom.place(690,15,h),(255,166,49),1.2,reach=8,power=22,style=8)
for s in (270,303,375,403):
    p,f,u,d = street.frame(s,-6.4)
    box(w,p+u*.42,(.26,.26,1.65),f,"post",bottom=False)
    w.lamp(p+u*1.3,(255,188,81),.36,reach=8,power=14,style=9)
for s,x,who in ((246,-6.2,"attendant.door"),(399,6.5,"couple.door")):
    w.thing("figure",street,s,x,name=who,yaw=135 if x>0 else -125)

# The road salt has eaten through one side of each drowned car.
# Their remaining lamps are selected when drawing the figures.
for i,(s,side,car) in enumerate(((217,-1,"estate"),(1004,-1,"hatch"),(1684,1,"saloon"),
                               (2238,-1,"van"),(3134,1,"estate"),(3572,-1,"pickup"))):
    x = side*(float(bottom.halves(s)[int(side>0)])+2.7)
    w.thing("figure",bottom,s,x,-.5,name=car+".sub"+str(i),yaw=side*149)
    w.lamp(bottom.place(s-2,x-side*.65,.17),(255,187,96),.4,reach=7,power=8,glow=False)
    cross(w,bottom.place(s+1,x-side,-.42),2.7,3.2,"weed",layer=NEAR)

# A roof, a bench and the timetable, with the old poles still in line.
p,f,u,d = bottom.frame(1144,13.8)
tag = ("shelter",0)
for y in (-3.6,3.6):
    for x in (-1.25,1.25):
        box(w,p+u*1.32+f*y+d*x,(.18,.18,3.65),f,"rust_plate",tag,bottom=False)
box(w,p+u*3.15,(8.5,3.55,.32),f,"station_edge",tag)
box(w,p+u*.23+d*.45,(6.9,1,.65),f,"wood_deck",tag,bottom=False)
box(w,p+u*1.14+d*1.25,(6.9,.16,1.86),f,"station_wall",tag,bottom=False)
box(w,p-f*3.7+u*2.12,(.14,1.32,1.68),f,"station_window",tag,bottom=False)
w.lamp(p+u*2.9,(254,184,91),.56,reach=9,power=20,tag=tag)

# The sign at the old bend has almost disappeared into the grass.
for s,side in ((152,-1),(2040,1),(2975,-1),(3790,1)):
    board(w,bottom,s,side,"board_left" if side>0 else "board_right",wide=2.5,high=2,bottom=1)
    x = side*(float(bottom.halves(s)[int(side>0)])+1.6)
    cross(w,bottom.place(s-.45,x,-.41),3.4,3.67,"weed",layer=NEAR)

# Keep the hull clear of the channel beside the roof. The presence flag
# lets the region hide it while the moving boat is still on the water.
w.thing("figure",channel,709,-13.8,-.33,name="sal.anchor",yaw=-151,p=(0,0,2,0,1))

w.write("build/tide.raw")
