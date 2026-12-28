"""Draw south-first metre pictures in the game's three planes. Pictures are shared
by content, so a street of a hundred houses can cost just a handful of roofs.
"""
from terrain import *

# Wall shades occupy the first sixteen slots. The lamp stays bright in shadow.
PALETTE = [0x503433,0x875447,0xb1795d,0xd6a36e,0xf5d592,0xfff2d6,0x293a51,0x355673,
           0x508899,0x71bcb2,0xae3c34,0xe9613d,0xffb335,0xf8cea4,0x866475,0xc79989,
           0xffffe589,0xefe7d5,0xfcfbef,0xb94645,0xd5c2aa,0x3f6269,0x1a2936,0x74938a]
LAMP, LIME, WHITE, RED, SHELL, TEAL, INK_BLUE, JADE = range(16,24)
# Cover colours are also available to flat pictures.
PALETTE += [int(r)*65536+int(g)*256+int(b) for r,g,b in re.findall(
    r'{(\d+), (\d+), (\d+), GRAIN_', (GAME/'cover.c').read_text())]
COVER_FIRST = 24
PALETTE[:24] = [0x141129,0x30253e,0x495776,0x8198ad,0xb8cfdb,0xe3faf9,0x102338,0x1c4158,
                0x187084,0x37b4b8,0x672b80,0xe65730,0xffb45e,0x8fd7e9,0x482369,0x5f8b9a,
                0xff81ffef,0xe4ebed,0xfaffff,0xff7544,0xb3c9d8,0x257f91,0x141028,0x60dcca]
VIOLET = len(PALETTE)
PALETTE.extend([0xfff257f8,0xff6fffe8,0xffa6ceff])


class Picture:
    """A metre canvas. Heights are quarter metres, 255 leaves the ground untouched."""

    def __init__(self, width, depth):
        """Set up local coordinates at pixel centres relative to the middle."""
        if not 1 <= width <= 128 or not 1 <= depth <= 128:
            raise ValueError(f'stamp dimensions {width} by {depth} outside 1..128')
        self.img = np.zeros((3,depth,width),'u1')
        self.img[0] = 255
        self.y,self.x = np.mgrid[:depth,:width].astype('f')+.5
        self.x -= width/2
        self.y -= depth/2
        self.r = np.hypot(self.x,self.y)
        self.a = np.arctan2(self.y,self.x)

    def ink(self,mask,z,colour,wall=WALL_PLAIN,shade=2):
        """Overpaint selected pixels, leaving the rest of the picture alone."""
        height = np.rint(np.asarray(z)*4)
        if np.any((height<0)|(height>254) if height.ndim == 0 else ((height<0)|(height>254))&mask):
            raise ValueError('stamp relief must fit 0..63.5 m')
        for plane,value in zip(self.img,(height,colour,wall+16*shade)):
            np.copyto(plane,value,where=mask,casting='unsafe')
        return self

    def rect(self,x,y,width,depth,z,colour,wall=WALL_PLAIN,shade=2):
        """A rectangular roof, step or awning."""
        return self.ink((np.abs(self.x-x)<width/2)&(np.abs(self.y-y)<depth/2),z,colour,wall,shade)


def put(w,pic,x,y,turn=0,level=True):
    """Place by centre. Quarter turns are counterclockwise and do not duplicate art."""
    image = pic.img if isinstance(pic,Picture) else pic
    turn = int(turn)%4
    _,h,b = image.shape
    if turn%2:
        h,b = b,h
    a,c = round(x-b/2),round(y-h/2)
    w.at(a,c)
    w.at(a+b-1,c+h-1)
    w.stamps.append((a,c,image,turn,STAMP_LEVEL*level))


def house(kind=0,size=1):
    """Eight street silhouettes, each on one of four plots, with a lit front door."""
    r = (6,8,10,12)[size]
    h = (6,9,12,15)[size]
    p = Picture(2*r+6,2*r+6)
    x,y = p.x,p.y
    # A segmented pressure dome, with a ring of light beneath its glass cap.
    p.ink(p.r<r+1,h*.52,20,WALL_WINDOWS,4)
    ribs = np.cos(p.a*(6+2*(kind%3)))>.87
    crown = h*.52+np.sqrt(np.maximum(0,r*r-p.r*p.r))*.84
    p.ink(p.r<r,crown,np.where(ribs,WHITE,(13,TEAL,JADE)[kind%3]),WALL_WINDOWS,7)
    p.ink((p.r<r)&(p.r>r-1.5),h*.67,LAMP,WALL_WINDOWS,4)
    p.rect(0,-r,r,4,h*.39,LIME,WALL_WINDOWS,6)
    p.rect(0,-r-1,r*.55,2,h*.41,LAMP,WALL_WINDOWS,6)
    if kind%4==0:
        p.ink(p.r<2,h+9,WHITE,WALL_PLAIN,3)
        p.ink(p.r<1,h+11,LAMP)
    return p


def mill():
    """A round stone plinth with a narrow spindle and a copper roof."""
    p = Picture(30,30)
    p.ink(p.r<14,8,WHITE,WALL_WINDOWS,4)
    p.ink(p.r<8,17,TEAL,WALL_WINDOWS,7)
    p.ink(p.r<3,35,13,WALL_PLAIN,4)
    p.ink(p.r<2,39,LAMP)
    return p


def quay(length=56):
    """Steps to the south with dark iron mooring rings on the coping."""
    p = Picture(length,20)
    p.ink(p.y<10,2+np.clip(np.floor(p.y+9),0,8)*.5,20,WALL_COURSES,2)
    for s in (-1,1):
        q = np.hypot(p.x-s*(length/2-6),p.y-3)
        p.ink((q<3)&(q>1),7,INK_BLUE)
    return p


def gate(width=64):
    """Two gatehouses with an open passage and matching parapets."""
    p = Picture(width,22)
    p.ink(abs(p.x)>8,22,LIME,WALL_WINDOWS,3)
    return p.ink((abs(p.x)>8)&(abs(p.y)>7)&((p.x%8)<4),26,4,WALL_COURSES)


def battlements(length=64):
    """Repeating stone teeth on a wall walk."""
    p = Picture(length,10)
    return p.ink(p.r>=0,2+4*((p.x%10)<6)*(p.y>0),4,WALL_COURSES)


def stairs(diameter=116,height=48,width=9):
    """One winding flight within a ring, climbing counterclockwise from the east."""
    p = Picture(diameter,diameter)
    m = (p.r<=diameter/2)&(p.r>diameter/2-width)
    return p.ink(m,1+np.floor((p.a%math.tau)/math.tau*height*2)*.5,4,WALL_COURSES,2)


def shed():
    """A ribbed boat shed, open at the south end."""
    p = Picture(22,36)
    m = (p.y>-14)|(abs(p.x)>8)
    return p.ink(m,9+np.sqrt(np.maximum(0,121-p.x**2))*.5,np.where(p.y%6<1,2,8),WALL_PLANKS)


def well():
    """Low coping around a dark throat and a pair of uprights."""
    p = Picture(16,16)
    p.ink(p.r<7,3,LIME,WALL_COURSES).ink(p.r<4,.5,INK_BLUE)
    return p.ink((abs(abs(p.x)-5)<1)&(abs(p.y)<1),8,2,WALL_PLANKS)


def theatre():
    """Terraced shell of seats above a pale round stage."""
    p = Picture(64,64)
    p.ink(p.r<12,1,LIME)
    return p.ink((p.r>=12)&(p.r<31)&(p.y>0),2+2*np.floor((p.r-12)/3),
                 np.where((p.a*6%1)<.2,13,WHITE),WALL_SHELL,15)


def tent(colour=RED):
    """Striped canvas pulled to a bright central point."""
    return house(colour%8,0)


def stilts():
    """A square timber landing with four tall corner posts."""
    p = Picture(18,18)
    return p.ink(p.r>=0,7,3,WALL_PLANKS).ink((abs(p.x)>7)&(abs(p.y)>7),10,1,WALL_PLANKS)


def market():
    """Two ranks of coloured awnings with a broad lane between."""
    p = Picture(52,42)
    p.ink(p.r<21,3,7,WALL_WINDOWS,4)
    p.ink((p.r<18)&(p.r>16),3.5,LAMP)
    p.rect(0,0,19,3,3.5,WHITE)
    for x in (-9,9):
        p.rect(x,0,3,17,3.5,WHITE)
    return p


def shell(kind=0,size=32):
    """Fluted fan, coiled whorl or long blue shell, six to a hundred metres across."""
    p = Picture(size,size)
    # A faceted outcrop that tapers to an offset tip.
    d = np.maximum(abs(p.x),.5*abs(p.x)+.866*abs(p.y))
    h = np.maximum(0,.46*size-d)
    return p.ink(d<size*.46,np.minimum(61,h*(1.27+kind*.2)),
                 np.where(p.x<0,TEAL,np.where(p.y>0,JADE,13)),WALL_PLAIN,7)


def village(w,x,y,kind,houses,seed,number=None,name='',flag=None):
    """Grow lanes from a square, rejecting damp or steep plots."""
    rng = np.random.default_rng(seed)
    number = kind if number is None else number
    flag = number if flag is None else flag
    p = w.around(x,y,225)
    r = p.distance(x,y)
    u,v = local(p,x,y)
    lane = np.minimum(abs(u),abs(v))
    plots = []
    for a in range(-5,6):
        for b in range(-5,6):
            if (not a or not b) or (b>1 and abs(a)<3):
                continue
            plots.append((math.hypot(a,b)+rng.random()*2,a,b))
    sites = []
    for rank,a,b in sorted(plots):
        if len(sites) == houses:
            break
        cx,cy = x+a*34+rng.integers(-2,3),y+b*34+rng.integers(-2,3)
        if not (p.bounds[0]+16<cx<p.bounds[2]-16 and p.bounds[1]+16<cy<p.bounds[3]-16):
            continue
        lot = p.around(cx,cy,16)
        if np.ptp(lot.height)>6 or lot.water.max()>0:
            continue
        size = int(rng.integers(0,4))
        lot.height[:] = mix(lot.height,lot.z(cx,cy),smooth(17,12,lot.distance(cx,cy)))
        put(w,house((kind+int(rng.integers(0,3)))%8,size),cx,cy,0 if b>0 else 2)
        sites.append((cx,cy))
    radius = max([math.dist((x,y),s) for s in sites]+[48])+18
    lanes = (lane<5)|((abs((v+17)%34-17)>14)&(abs(u)<radius*.78))
    p.paint(((r<radius)&lanes|(r<26))&(p.water==0),ROAD)
    put(w,well(),x,y)
    w.thing(THING_VILLAGE,x,y,number,round(radius),-1,name=name)
    w.thing(THING_FLAG,x+15,y,flag,number,name=name)
    # An open field beside it.
    p.paint((abs(u)<69)&(abs(v-119)<68)&(p.water==0),DAMP)
    return sites
