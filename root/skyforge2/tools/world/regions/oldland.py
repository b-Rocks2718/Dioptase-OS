"""The Old Land. A watch court on the shoulder of the last dunes and four
paired landings in the river. Their beds show through only a little water.
"""
from stamps import *
from ways import WAYS

BOUNDS = (2860, 5748, 8192, 8192)
FEATHER = 56
COURT = (3890, 7570)


def steps(w):
    """Compress the fall between landings. Each pair shares a shallow
    throat with the main bed, so even the small hollows fill from the river.
    Keep the grade at the fourth water's junction at the foot of the stair.
    """
    for y in (7240, 6650, 6010):
        p = w.around(3170, y, 135)
        p.water[p.distance(3170, y) < 130] = 0
    p = w.window(3120, 6090, 3840, 7590)
    x, y, z = np.array(WAYS[4][0][:23][::-1]).T
    axis = np.interp(p.y, y, x)
    side = p.x - axis
    d = abs(side)
    bed = np.interp(p.y, y, z)
    floor = np.zeros_like(d)
    for i, cy in enumerate((6330, 6670, 7010, 7350)):
        # The channel continues to fall across each bench, feeding it from
        # the uphill side. A truly flat main bed stalls the shallow front.
        dy = p.y - cy
        grade = np.interp(cy, y, z)
        bed = mix(bed, grade, smooth(170, 122, abs(dy)))
        for sign, length in ((1, 232), (-1, 150)):
            u = (side - sign*(84 + (i%2*2-1)*13) + dy*.14) / length
            v = -dy / length
            u *= (-1)**i
            for a,b,rx,ry in [(0,-.28,.155,.22),(.055,-.05,.122,.27),(0,.14,.212,.18)] + [
                    (-.16+.085*j,.415-.008*j*j,.069-.007*j,.078-.008*j) for j in range(5)]:
                r = np.hypot((u-a)/rx, (v-b)/ry)
                floor = np.maximum(floor, smooth(1.23, .78, r))
            # Narrow grooves under the high-water line feed the outer cups.
            for j in range(5):
                groove = abs(u + .16 - .085*j)
                floor = np.maximum(floor, smooth(.035, .018, groove)*smooth(.43, .4, v)*smooth(.12, .18, v))
            # A seam joins the instep to the channel.
            seam = abs(dy - sign*.15*side)
            floor = np.maximum(floor, smooth(11, 4, seam)*smooth(102, 78, d))
    bank = 7*smooth(5, 27, d) + 5*smooth(40, 152, d)
    bank *= 1 + .24*noise(p, 56, 718)
    grade = mix(bed, np.interp(p.y, y, z), .45)
    bench = mix(grade + bank, bed - .5, floor*smooth(5, 10, d))
    inside = smooth(240, 168, d)*smooth(6120, 6200, p.y)*smooth(6120, 6200, p.y + .76*side)*smooth(7570, 7510, p.y)
    p.height[:] = mix(p.height, bench, inside)
    p.paint(inside > .4, SAND)
    p.paint(((d < 11 + 5*noise(p, 31, 719)) | (floor > .76)) & (inside > .4), DAMP)
    p.paint((floor > .12) & (floor < .65), SHELLS)


def court(w):
    """A buried moat and a cross of towers. Keep sand in the middle for a
    low pass. The central crown has fallen almost to the level of the quay.
    """
    x, y = COURT
    p = w.around(x, y, 376)
    u, v = local(p, x, y)
    r = np.hypot(u, v)
    wear = fractal(p, 55, 3, 720)
    rim = r + wear*7
    z = 503 + wear*1.7 - 6*smooth(35, 16, abs(rim-203))
    z += 11*smooth(12, 4, abs(rim-176))*smooth(18, 38, abs(u))*smooth(18, 38, abs(v))
    z += 36*smooth(-95, 194, v)
    # Do not touch the lake, or the channel immediately west of the court.
    blend = smooth(360, 220, r)*smooth(7760, 7710, p.y)*smooth(3630, 3690, p.x)
    p.height[:] = mix(p.height, z, blend)
    p.paint(blend > .5, SAND)
    p.paint((abs(rim-176)<11) & (abs(u)>28) & (abs(v)>27) & (blend>.7), OLD)
    p.paint((abs(rim-204)<18) & (blend>.65), DAMP)
    p.paint((abs(r-73)<4) | ((np.minimum(abs(u), abs(v))<6) & (r<170)), ROAD)
    for dx,dy,h in [(0,0,9), (-118,-118,79), (118,-118,58), (-118,118,66), (118,118,87)]:
        d = np.hypot(u-dx, v-dy)
        rho = d + 3*wear
        p.height += h*smooth(53, 31, rho) + 4*smooth(38, 20, d)
        p.paint(rho<50, OLD)
        p.paint((rho<32)&(wear>.02), GRASS)
        p.height -= 5*smooth(5, 1, abs(rho-24))*smooth(-.3, .2, wear)


def crown(w):
    """Ridges hiding the court from the low south approach. A grassy comb
    stretches eastwards, with a gap above the head of the second river.
    """
    p = w.window(3610, 7210, 8192, 8192)
    fall = smooth(7260, 7650, p.y)*smooth(4120, 4520, p.x)
    fall *= smooth(240, 480, p.distance(5600, 7400))
    ridges = dunes(p, 320, 48, 716)
    p.height += fall*(63*ridges + 14*fractal(p, 132, 4, 717))
    for x,y,h,r in [(3740,7310,119,170), (4100,7340,141,214), (4440,7630,143,299),
                    (5140,7840,74,249), (6030,7730,93,286), (6970,7650,101,246), (7730,7940,59,235)]:
        p.height += h*p.bump(x, y, r)
    tuft = noise(p, 77, 715) + .3*noise(p, 23, 710)
    p.paint((p.height>470) & (tuft>-.15) & (p.distance(3850,7850)>180), GRASS)


def spill(w):
    """A pale knuckle of hard sand under a thorn hedge. The centre is
    narrow enough to shatter in a single drop. Cut along the pale scar.
    """
    p = w.around(3730, 7768, 148)
    u, v = local(p, 3730, 7768, 36)
    mask = smooth(54, 12, abs(v))*smooth(112, 65, abs(u))
    saddle = 540.75 - .0017*u*u + .004*v*v
    p.height[:] = mix(p.height, np.minimum(p.height, saddle), mask*(p.water == 0))
    p.paint((abs(u)<72)&(abs(v)<14)&(p.water == 0), SHELLS)
    ridge = abs(u+4*np.sin(v*.14))<10
    p.paint(ridge & (abs(v)<79), OLD)
    for sign in (-1, 1):
        for k in range(8):
            along = 23 + k*7
            thorn = np.hypot((u + (k%3-1)*8)/7, (v - sign*along)/6)
            p.height += smooth(1.6, .2, thorn)*(9 + (k*13)%19)
            p.paint(thorn<1.4, WEED)


def ruins(w):
    """Broken courses, open rings and stairs hanging on the four shoulders.
    The intact moat in the south has the same iron rings on its landings.
    """
    x, y = COURT
    for i, (u,v) in enumerate(((-118,-118),(118,-118),(-118,118),(118,118))):
        p = Picture(86, 86)
        phase = (p.a + i*2) % math.tau
        crack = np.sin(phase*5) + .4*np.cos(phase*13)
        p.ink((p.r>22)&(p.r<31)&(crack>-.5), 2+2*crack, SHELL, WALL_COURSES, 2)
        p.ink((p.r>24)&(p.r<29)&(crack>.2)&(phase%.56<.33), 4+4*crack, LIME, WALL_COURSES, 3)
        p.ink((p.r>32)&(p.r<40)&(phase<3.4), np.floor(phase*4)+.5, SHELL, WALL_COURSES)
        put(w,p,x+u,y+v,level=False)
    for turn in range(4):
        angle = turn*math.pi/2
        for offset in (-51, 42):
            a = round(x+195*math.sin(angle)+offset*math.cos(angle))
            b = round(y-195*math.cos(angle)+offset*math.sin(angle))
            if b < 7740:
                put(w,quay(41),a,b,turn,level=False)
    # Shell tesserae in the eastern coping. A ring over the wing roots,
    # then the two swept wings, tail and a much smaller outstretched arm.
    p = Picture(80,72)
    p.ink(p.r<35,1,2,WALL_COURSES)
    x, y = p.x, p.y-9
    wing = (abs(x)<27)&(abs(y-3+abs(x)*.33)<3.8-abs(x)*.095)
    body = (abs(x)<2.5)&(abs(y)<13)
    tail = (abs(x)<9)&(abs(y+11)<1.7)
    head = np.hypot(x-13,y+19)<3
    arm = (abs(x-8)<5)&(abs(y+x+5)<1.6)
    coat = (abs(y+25)<4)&(abs(x-13)<(1-y/10))
    legs = (abs(y+31)<3)&(abs(abs(x-13)-2.5)<1.2)
    shells = wing|body|tail|head|arm|coat|legs
    p.ink(shells, 1.7+((x+y)%3)*.15, np.where((x-y)%4<2, WHITE, 13), WALL_SHELL)
    p.ink(abs(np.hypot(x,y-7)-4)<1, 2.6, 12)
    put(w,p,4066,7570,level=False)
    w.place('OLD HARBOUR', REGION_OLD_LAND, *COURT, 325)


def lamps(w):
    """The lane up to the flag is empty. Seven fires in windbreaks stand
    above the hollow where the roofs used to be.
    """
    x,y = 4650,7550
    p = w.around(x,y,170)
    radius = p.distance(x,y)
    p.paint(radius<102, DAMP)
    p.paint(abs(radius-89)<6, ROAD)
    for i in range(7):
        angle = i*math.tau/7
        a,b = round(x+89*math.cos(angle)),round(y+89*math.sin(angle))
        q = Picture(24,24)
        q.ink(q.r<11,2,2,WALL_COURSES)
        q.ink(q.r<8,5,SHELL,WALL_COURSES)
        q.ink(q.r<4,13,6,WALL_PLANKS)
        q.ink(q.r<3,17,LAMP,WALL_SHELL,4)
        q.ink((q.r<4)&(q.r>3),14,3)
        put(w,q,a,b)
        w.thing(THING_LAMP,a,b,0x6BF,540,z=5)
    w.thing(THING_FLAG,x,y,15,7,name='SEVEN LIGHTS',yaw=162)
    w.thing(THING_VILLAGE,x,y,7,137,-1,name='SEVEN LIGHTS')
    w.place('SEVEN LIGHTS',REGION_OLD_LAND,x,y,140)


# Low ridges on the western slope that only a low sun draws, on a square of 24 units.
RIDGES = [[(12+4*math.cos(k*math.pi/8), 13+4*math.sin(k*math.pi/8)) for k in range(17)],
          [(8,7),(7,9),(11,13)], [(16,7),(17,9),(13,13)], [(12,9),(12,5)], [(7,18),(4,21)], [(17,18),(20,21)],
          [(1,2),(5,3.6),(9,2),(13,3.6),(17,2),(21,3.6),(23,2)]]


def traces(w):
    """One large sign on a high slope, one beside the little inlay, and
    the furthest cut very shallowly so the evening shadows draw its lines.
    """
    p = w.around(4200,7568,162)
    # Re-face the broken eastern wall as one broad reclining tablet.
    face = 515 + .26*(p.y-7568) + .09*(p.x-4200)
    p.height[:] = mix(p.height,face,smooth(157,102,p.distance(4200,7568)))
    p.paint(p.distance(4200,7568)<108, DAMP)
    x,y,size = 6330,7850,302
    p = w.around(x,y,320)
    r = p.distance(x,y)
    p.height[:] = mix(p.height, 607+.13*(p.y-y)+.04*(p.x-x), smooth(315,185,r))
    p.paint(r<180+8*noise(p,39,723), SAND)
    relief = np.zeros_like(p.height)
    for line in RIDGES:
        for (u,v),(a,b) in zip(line,line[1:]):
            dx,dy = a-u,b-v
            xx,yy = (p.x-x)*24/size+12-u,(p.y-y)*24/size+12-v
            t = np.clip((xx*dx+yy*dy)/(dx*dx+dy*dy),0,1)
            relief = np.maximum(relief,smooth(.71,.25,np.hypot(xx-dx*t,yy-dy*t)))
    p.height += 3.2*relief
    for a,b in ((4500,7510),(5940,7650),(6910,7580)):
        w.thing(THING_COLUMN,a,b,175,62,410,0x7f)
    p = w.window(4350,7450,8192,8120)
    # The two processions in r_oldland.c follow the same winding trail.
    path = 7670+106*np.sin((p.x-4370)*math.tau/916)+39*np.sin((p.x-4370)*math.tau/404)
    p.paint(abs(p.y-path)<5, ROAD)
    for a in range(4510,8110,302):
        b = round(7670+106*math.sin((a-4370)*math.tau/916)+39*math.sin((a-4370)*math.tau/404))
        put(w,shell(a%3,24),a,b+21,a%4,level=False)


def build(w):
    """Work up from the shared river to the old court and the east road."""
    steps(w)
    crown(w)
    court(w)
    spill(w)
    ruins(w)
    lamps(w)
    traces(w)
    w.place('THE TAKEN LAND',REGION_OLD_LAND,4630,7920,1410,2)
    w.thing(THING_GIANT, *COURT, GIANT_KING, name='THE WARDEN', yaw=-90)
