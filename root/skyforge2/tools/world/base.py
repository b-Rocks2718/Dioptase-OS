"""The lie of the land beneath the regions. Most brush strokes have a natural
stop at a contour, a stream or a break of slope. Keep the navigable corridors
in the common base so that every region can see and preserve them.
"""
from stamps import *
from ways import SOURCES, valleys

CENTRE = (4300,4000)
TOWERS = [(4300,4000),(4100,3800),(4100,4200),(4500,4200),(4500,3800)]


def shore(w):
    """Submerged banks, a shallow lagoon, creek mouths and wet combs above the wash."""
    p = w.window(0,0,SIZE,3100)
    x,y = p.x,p.y
    bend = 95*noise(p,660,83)+28*noise(p,185,84)
    tide = y+bend
    p.height += smooth(1200,300,y)*(3*fractal(p,320,4,87)+4*ripples(p,270,82,122))
    p.height += 10*smooth(135,22,np.abs(tide-1040))*smooth(2200,3100,x)*smooth(6000,5000,x)
    p.height -= 8*smooth(205,64,np.abs(tide-1370))*smooth(1800,3200,x)*smooth(6200,4800,x)
    p.height += 1.15*ripples(p,66,89,96)*smooth(1100,1430,y)*smooth(2880,2220,y)
    p.height += .58*ripples(p,29,75,90)*smooth(930,1450,y)*smooth(2430,2020,y)
    for line in [[(1510,2660),(1310,2350),(1490,2100),(1270,1860),(1380,1510),(1050,975)],
                 [(5830,2790),(5510,2440),(5600,2100),(5310,1940),(5250,1610),(4890,1100)]]:
        channel(p,line,226,191,38,110,cut_only=True)
    p.paint(p.height<222+4*noise(p,180,92),DAMP)
    p.paint(p.height<209+4*noise(p,340,93),WET)
    p.paint((np.abs(p.height-201)<.57)&(noise(p,97,95)>.17),FOAM)
    for i,(x,y) in enumerate([(2400,1920),(3900,2370),(540,2320),(4560,2050),(6200,1650)]):
        coil(p,x,y,98+16*i,7,2.4,14)
        stones(p,x,y,194,15,i,9,SHELLS)


def downs(w):
    """Wide grassless shoulders, high folded crowns and a sheltered starting spur."""
    p = w.window(0,2600,3180,5380)
    m = smooth(1,.52,((p.x-1500)/1480)**2+((p.y-3950)/1300)**2)
    z = np.maximum(0,.55+.75*fractal(p,910,5,10))*175
    p.height += m*np.minimum(z,154)
    p.height += 24*m*ridges(p,350,17)
    gullies(p,460,1.25,84)
    print_ridges(p,1230,4210,345,33,step=26,depth=4.5)
    print_ridges(p,780,4010,275,-30,'loop',26,4)
    p.height[:] = mix(p.height,350+48*p.bump(900,3300,250),smooth(360,150,p.distance(900,3300)))
    foot(p,1270,3630,215,23,21)
    stones(p,1280,3630,240,35,82)
    for x,y in [(1050,3900),(1100,3540),(1980,4360)]:
        drips(p,x,y,42,52,x,6)


def shelves(w):
    """A fractured shelf on the east, with water at several distinct levels."""
    p = w.window(5720,1600,SIZE,5180)
    m = smooth(5840,6880,p.x)*smooth(1790,2630,p.y)*smooth(5080,4300,p.y)
    ridge = 1-np.abs(fractal(p,940,6,60))
    step = terraces(140*np.clip(ridge,0,1),20,.86)
    p.height += m*step
    p.paint(m*(ridge+.17*noise(p,44,66))>.3,ROCK)
    for i,(x,y,z,r) in enumerate([(7480,2950,314,183),(6790,2480,282,144),
                                   (7410,4210,367,140),(6580,4380,314,106),(7870,3450,339,127)]):
        q = p.around(x,y,r*1.65)
        d = q.distance(x,y)+.16*r*fractal(q,84,3,63+i)
        mask = smooth(r*1.35,r,d)
        q.height[:] = mix(q.height,z+8-25*smooth(r*.89,r*.45,d),mask)
        q.paint(mask>.2,ROCK)
        q.lake(x,y,z)
        stones(q,x,y,r*1.25,32,101+i,17,ROCK)
        q.water[:] = np.where(q.water>0,np.maximum(0,z-q.height),0)


def north(w):
    """The dune sea rises to a grassy northern skyline and a woven western table."""
    p = w.window(0,5800,SIZE,SIZE)
    p.height += 78*smooth(5900,6500,p.y)*dunes(p,420,72,40)
    p.height += smooth(7080,8150,p.y)*(179+96*fractal(p,920,4,50))
    p.paint((p.height>472+37*noise(p,190,100))&(noise(p,75,95)>-.35),GRASS)
    for i,(x,y,r) in enumerate([(5900,6650,225),(4780,6850,129),(6360,6210,194),(4540,6270,164)]):
        funnel(p,x,y,r,78)
        stones(p,x,y,r*1.1,12,174+i)
    q = p.window(0,5850,3170,SIZE)
    layer = smooth(3100,2720,q.x)*smooth(5900,6220,q.y)
    old = q.height.copy()
    old_cover = q.cover.copy()
    q.height[:] = 408+8*noise(q,624,123)
    cloth(q,17,103,12)
    q.height[:] = mix(old,q.height,layer)
    q.cover[layer<.5] = old_cover[layer<.5]
    block(q,1340,7380,400,300,260,30,17,HARD_WHITE)
    round_block(q,590,7400,96,313,METAL)
    round_block(q,590,7400,86,38,HARD_RED)
    round_block(p,7450,6500,67,248,WOOD)
    tower(p,3850,7530,85,90)
    wall(p,[(3850,7530),(4100,7490),(4240,7560)],536)
    holes(w,[(3050,7280),(2990,6660)],6,24,18)


def long_steps(w):
    """Set the basins on small individual terraces outside the running valleys."""
    for k,(x,y) in enumerate([(3170,7240),(3000,6950),(3170,6650),(2890,6180),
                              (3170,6010),(3520,5030),(3240,4630)]):
        q = w.around(x,y,178)
        z = w.z(x,y)
        if k < 5:
            plateau(q,x,y,130,z,48)
        foot(q,x,y,234,187,24,bool(k%2))
        if k in (0,2,4):
            q.lake(x,y,z-7)


def belt(w):
    """Low strands stand out against the silhouette of a single long fallen trunk."""
    p = w.window(0,5000,SIZE,6100)
    d = np.abs(p.y-5500-140*noise(p,910,70)-50*noise(p,205,71))
    m = np.maximum(0,1-d/(230+90*noise(p,410,72)))
    strands = np.maximum(0,1-np.abs(noise(p,48,73)+.5*noise(p,24,74)))
    p.height += np.sqrt(m)*(12+44*strands**3)
    p.paint((m>.1+.09*noise(p,28,75))&(strands>.35),WEED)
    p.paint((m>.35)&(strands>.78)&(noise(p,140,76)>.35),WEED_GREEN)
    trunk(p,(500,5900),(3300,5450),base=302)


def citadel(w):
    """Dry docks and the wall across the southern canal. Occupy the island last."""
    p = w.around(*CENTRE,940)
    r = p.distance(*CENTRE)
    p.height[:] = mix(p.height,268,smooth(910,662,r))
    p.height -= 43*smooth(405,430,r)*smooth(565,540,r)
    p.paint((r>415)&(r<564),DAMP)
    channel(w,[(4300,3530),(4300,3400),(4300,3030)],225,225,80,20)
    for x,y in TOWERS:
        tower(p,x,y,96,150,base=268)
    a = np.arctan2(p.y-4000,p.x-4300)
    ring = (abs(r-383)<16)&((np.abs(p.x-4300)>52)|(p.y>4000))
    p.height[ring] = 309+6*((a[ring]*32/math.pi%1)<.52)
    p.paint(ring,DAMP)
    q = w.window(2940,2800,5660,3340)
    d = np.abs(q.distance(4300,5200)-2200)
    mask = smooth(76,22,d)*smooth(3320,3220,q.y)
    q.height[:] = mix(q.height,324+4*noise(q,82,90),mask)
    q.paint(mask>.05,DAMP)
    for x,y,turn in [(4300,4410,2),(4300,3590,0),(3890,4000,3),(4710,4000,1)]:
        put(p,quay(),x,y,turn)


def build():
    """Shape the dry land, establish the closed basins and fill the low sea."""
    w = World()
    w.height[:] = 200+(w.y-1200)/np.where(w.y<1200,26,40)
    w.height += 6*fractal(w,1365,5,1)
    # Secondary low ridges keep the plain navigable between the large forms.
    p = w.window(0,2300,SIZE,5250)
    m = smooth(2500,3300,p.y)*smooth(5250,4940,p.y)
    p.height += m*(17*ridges(p,513,158)+3*fractal(p,122,3,135))
    shore(w)
    downs(w)
    shelves(w)
    north(w)
    belt(w)
    citadel(w)
    for x,y,level in SOURCES:
        q = w.around(x,y,342)
        r = q.distance(x,y)
        q.height[:] = mix(q.height,level+15+6*fractal(q,164,3,110),smooth(340,199,r))
    valleys(w)
    long_steps(w)
    for x,y in [(2230,3520),(6240,6960),(4650,7550)]:
        plateau(w,x,y,126,w.z(x,y),92)
    w.water[:] = np.maximum(w.water,200-w.height)
    return w


def finish(w):
    """Add landmarks and settlements unless the regional layer supplied its own."""
    for region,name,x,y,radius in [(k,*row) for k,row in enumerate([
            ('MORNING DOWNS',1500,3900,1010),('THE HARBOUR',4300,4000,800),('THE FLATS',4000,2100,1220),
            ('THE ROCKS',7100,3500,950),('THE LAST SEA',6100,5540,600),('THE FUNNELS',5400,6500,1050),
            ('STRIPED COUNTRY',1500,7000,1150),('THE OLD LAND',4300,7750,950),None,
            ('SEA',4000,600,500)]) if row]:
        if not any(p[1]==region and p[5]==2 for p in w.places):
            w.place(name,region,x,y,radius,2)
    for name,region,x,y in [('THE GREY WALL',4,2060,5680),('THE LONG STEPS',7,3290,6700),
                            ('THE WHORLS',0,1230,4210),('THE WALL',1,4300,3000),('THE MOUTH',5,5300,6500)]:
        if not any(p[0]==name for p in w.places):
            w.place(name,region,x,y)
    if not any(t[0]==THING_FLAG and t[7]==0 for t in w.things):
        w.thing(THING_FLAG,900,3300,0,-1,name='FIRST LIGHT',yaw=45)
    for number,x,y in [(0,2230,3520),(2,3190,2390),(3,6810,3160),(4,6200,5090),(5,6240,6960),(6,2370,7310),(7,4650,7550)]:
        if not any(t[0]==THING_VILLAGE and t[7]==number for t in w.things):
            # A neighbouring finished region may already use a second flag.
            used = {t[7] for t in w.things if t[0]==THING_FLAG}
            flag = 8+number
            while flag in used:
                flag += 8
            village(w,x,y,number,13,number+12,flag=flag)
