"""The offshore shelf and the long breakwater. Keep the navigable strip to the
southwest free of rocks. The broad wet bench at its side rises only at high sea.
"""
from stamps import *

BOUNDS = (0,0,SIZE,3420)
FEATHER = 32
REEFS = [(655,650),(1040,960),(2750,830),(3510,395),(4470,860),
         (4820,520),(5420,810),(6210,410),(6960,890),(7640,610)]
BANK = (1900,480)


def shelf(w):
    """Ridges of disturbed sand descend in steps to a sharp blue drop."""
    p = w.window(0,0,SIZE,1200)
    n = fractal(p,330,4,915)
    z = 141+7*n+9*ridges(p,460,921)+.65*ripples(p,34,76,926)
    z += 38*smooth(802,1220,p.y+58*n)-114*smooth(314,80,p.y-33*n)
    p.height[:] = mix(p.height,z,smooth(1200,996,p.y))
    weed = fractal(p,94,4,944)
    p.paint(p.y<1050,MUD)
    p.paint((p.y<1060)&(weed>.22),DAMP)
    p.paint((p.y<1040)&(weed>.56),WEED_GREEN)
    for j,(x,y) in enumerate(REEFS):
        q = w.around(x,y,94)
        for k in range(7):
            a = k*2.4
            d = q.distance(x+8*k*math.cos(a),y+8*k*math.sin(a))
            z = 25/(1+k*.66)*smooth(32,7,d+3*noise(q,17,j*8+k))
            q.height += z
            q.paint(z>1,ROCK)
            q.paint(z>8,WEED_GREEN)
    # This patch is wholly outside the 400 m sailing lane. The last
    # swell heaps it up from below. See the matching wet rectangle in r_sea.c.
    x,y = BANK
    q = w.around(x,y,600)
    rim = np.maximum(abs(q.x-x)-450,abs(q.y-y)-250)
    q.height[:] = mix(q.height,174+6*noise(q,155,944),smooth(134,-88,rim+45*noise(q,138,974)))
    q.paint((rim<0)&(q.height>173),WET)


def traces(w):
    """The same five round feet at successively lower relief, with one broken berth."""
    for j in range(11):
        x,y = 4270-180*j,1040-70*j
        p = w.around(x,y,104)
        r = p.distance(x,y)
        a = np.arctan2(p.y-y,p.x-x)
        n = noise(p,28,990+j)
        ring = abs(r-72+2*n)
        age = (1-j/11)**2
        h = smooth(9+j,4,ring)*smooth(-.6,.2,n+.35+age*.5)
        p.height[:] = mix(p.height,151-1.2*j+1.5*n,smooth(99,74,r))
        p.height += 11*age*h
        p.paint(r<90,DAMP)
        p.paint(h>.35,OLD if j<6 else MUD)
        for k in range(5):
            angle = k*math.tau/5+1.5+j*.08
            d = p.distance(x+40*math.cos(angle),y+40*math.sin(angle))
            rise = 29*age*smooth(16,10-j,d+1.7*n)*(1+.17*np.sin(a*12))
            p.height += rise
            p.paint(rise>1,PEBBLES)
        if j<7:
            w.thing(THING_LAMP,x+25,y+66,0x698,270,z=5)
            w.thing(THING_LAMP,x-63,y+43,0x698,210,z=6)
    put(w,quay(64),4180,1006,1)
    ribs = Picture(24,54)
    beam = 10*(1-(ribs.y/27)**2)
    ribs.rect(0,0,3,54,1,1,WALL_PLANKS)
    ribs.ink((abs(ribs.x)<beam)&((ribs.y+27)%6<2),1+abs(ribs.x)*.55,3,WALL_PLANKS)
    ribs.ink(abs(abs(ribs.x)-beam)<1,5,2,WALL_PLANKS)
    put(w,ribs,4202,1000)
    put(w,ribs,4156,1025,2)


def breakwater(w):
    """One long cuttable ridge, with a collecting ditch and closed returns at both ends."""
    p = w.window(3512,2820,5088,3380)
    u = abs(p.x-4300)
    y = p.y
    bank = smooth(2952,2994,y)*smooth(3048,3008,y)
    ridge = 241+(62+4*noise(p,72,914))*bank
    # The backs of the two arms rise above the last sea. Only the sluice
    # leading north to the gates pierces this inner bank.
    rear = smooth(3088,3132,y)
    h = mix(ridge,273+3*noise(p,92,819),rear)
    h = mix(h,225,smooth(3064,3092,y)*smooth(62,38,u))
    h = mix(h,np.maximum(h,291),smooth(632,656,u)*smooth(2952,3000,y))
    m = smooth(778,665,u)*smooth(2850,2940,y)*smooth(3376,3232,y)
    p.height[:] = mix(p.height,h,m)
    p.paint(m>.1,DAMP)
    p.paint((u<630)&(y>3050)&(y<3088),MUD)
    p.paint((u<620)&(abs(y-3000)<8)&(p.x%44<24),SHELLS)


def build(w):
    """Lay down the old beds before filling them to exactly the morning sea."""
    shelf(w)
    traces(w)
    p = w.window(0,0,SIZE,1200)
    p.water[:] = np.maximum(200-p.height,0)
    breakwater(w)
