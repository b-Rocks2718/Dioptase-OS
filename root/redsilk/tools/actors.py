"""Pose and costume drawings for RED SILK. Coordinates are relative to the planted foot."""

from math import sin, cos, radians, hypot, pi, atan2, sqrt
from PIL import Image, ImageDraw

# The costume palettes go from rim light to deepest fold, then sash and trim.
CLOTH = [
    ('#594155','#302337','#1b1528','#e11a24','#ffd273'),  # courier
    ('#63889d','#303959','#151a33','#56dbed','#fff096'),  # heron
    ('#b4512d','#512132','#241127','#ff651d','#ffd66b'),  # stag
    ('#ffffe2','#ea9686','#8a2d50','#fe1952','#ffdf9d'),  # fox
    ('#7ec7c3','#277489','#1e3150','#66ffe1','#ffffb1'),  # storm
    ('#b691dd','#663e87','#352047','#f73482','#fff3a4'),  # empress
]
INK = '#090819'
IV = '#fff5cd'
HOT = '#ff3626'
STEEL = '#87a2bd'
# Body and blade offsets within each cell. Leave space overhead for polearms.
OX, OY = 104, 168
FRAMES = 92
SIZE = [1.0,1.06,1.23,.96,1.12,1.1]
LENGTH = [49,62,51,43,54,56]


def move(a, x, y):
    """Displace one joint independently of the character's facing."""
    return a[0]+x, a[1]+y


def along(a, b, t):
    """Point on the line through two joints, including extensions for loose sleeves."""
    return move(a,(b[0]-a[0])*t,(b[1]-a[1])*t)


def link(a, b, size, side):
    """Bend an equal-length pair of arm or leg bones to reach a pinned extremity."""
    dx,dy=b[0]-a[0], b[1]-a[1]
    n=max(.01,hypot(dx,dy))
    h=side*sqrt(max(0,size**2-n*n/4))
    return move(along(a,b,.5),-dy*h/n,dx*h/n)


def pose(n):
    """Pose keys give hip, lean, feet, forward hand and blade angle in screen degrees."""
    f=n%4
    x,y,lean=-3,-28,4
    front,back=(17,0),(-22,0)
    hand,angle=(20,-31),-25
    if n<4:
        y -= [0,1,2,1][n]
        hand=move(hand,0,-(n&1))
        angle+=2*n
    elif n<12:
        p=(n-4)*pi/4
        front=(19*cos(p),-13*max(sin(p),0))
        back=(-19*cos(p),13*min(sin(p),0))
        x,y,lean=-2,-25-abs(3*sin(p)),10
        hand=(12+6*sin(p),-24+4*cos(p))
        angle=9+8*sin(p)
    elif n<16:
        x,y,lean=-5,-24,5
        front=(15,0)
        hand=(21-f,-25-f)
        angle=-66-f*6
    elif n<20:
        x,y,lean=-6,-24+f*2,-6-f*2
        hand=(15-f*3,-32+f*3)
        angle=-55+26*f
    elif n<24:
        x,y,lean=-7,-22+f*5,-10-f*3
        hand=(12-f*5,-21+f*4)
        angle=14-f*7
        front=(20,-1-f*2)
        back=(-12+f*4,0)
    elif n<28:
        x,y,lean=-1,-23,6
        front=(16,-7-5*f)
        back=(-22,-9-f*2)
        hand=(19,-33+f*3)
        angle=-61+21*f
    elif n<32:
        x,y,lean=0,-17,17
        front=(21,0)
        back=(-29,-2-f)
        hand=(3,-13-f)
        angle=176+f*3
    else:
        swing,t=divmod(n-32,12)
        # The windup stretches while an attack is signalled. Keys 4..7 are
        # deliberately far apart so the runtime can fill a broad arc between tips.
        k=min(1,(t+1)/4)
        s=min(1,max(0,(t-3)/4))
        end=max(0,(t-7)/4)
        reach=sin(s*pi)
        x+=k*(-4+17*s)*(1-end)
        y+=k*(2+5*s)*(1-end)
        lean+=k*(-6+16*s)*(1-end)
        front=(17+10*k*(1-end),0)
        back=(-22-3*s*(1-end),0)
        targets=[
            ((5,-59),(33,-27),-147,24),
            ((14,-20),(28,-48),18,-101),
            ((-3,-56),(33,-19),-170,17),
            ((1,-19),(31,-16),-186,2),
            ((0,-45),(32,-39),-84,0)
        ]
        ha,hb,aa,ab=targets[swing]
        h=move(along(ha,hb,s),reach*10,-reach*(11 if swing==0 or swing==2 else 0))
        hand=along(hand,h,k*(1-end))
        angle+=(aa+(ab-aa)*s-angle)*k*(1-end)
        if swing==3:
            y+=7*k*(1-end)
            lean+=8*k*(1-end)
    return (x,y),lean,front,back,hand,angle


class Painting:
    """Native-scale cel painter. The same rig is dressed in six different costumes."""

    def __init__(self, who):
        """Choose proportion and ink colors before locating any joint."""
        self.cell=Image.new('RGB',(224,192))
        self.pen=ImageDraw.Draw(self.cell)
        self.scale=SIZE[who]
        self.hi,self.mid,self.lo,self.sash,self.trim=CLOTH[who]
        self.who=who

    def at(self, a):
        """Project a joint to the cell, rounding symmetrically around the stance."""
        return OX+round(a[0]*self.scale), OY+round(a[1]*self.scale)

    def line(self, color, *points, w=1):
        """Ink one polyline using screen-pixel weights even on the larger figures."""
        self.pen.line([self.at(p) for p in points],color,w)

    def poly(self, color, *points):
        """Close a fold, armor plate or blade face."""
        self.pen.polygon([self.at(p) for p in points], color)

    def patch(self, p, color, *pts):
        """Set a piece of the costume in the local coordinates of its attachment."""
        self.poly(color,*(move(p,a,b) for a,b in pts))

    def dot(self, p, color, r=0):
        """Draw small fittings and joints in their native pixel size."""
        x,y=self.at(p)
        if r:
            self.pen.ellipse((x-r,y-r,x+r,y+r),color)
        else:
            self.pen.point((x,y),color)

    def cone(self, a, b, u, v, col):
        """Taper a cloth or metal segment across its local normal."""
        t=atan2(b[1]-a[1],b[0]-a[0])
        x,y=sin(t),-cos(t)
        self.poly(col,move(a,x*u,y*u),move(b,x*v,y*v),move(b,-x*v,-y*v),move(a,-x*u,-y*u))

    def leg(self, h, foot, fore):
        """Hakama pleats split at the knee and overlap the wrapped shin."""
        k=link(h,foot,19,-1)
        self.line(INK,k,foot,w=6)
        self.line(self.hi if fore else self.lo,move(k,2,0),move(foot,2,-1))
        for j in range(4,9,2):
            pt=along(k,foot,j/10)
            self.line(self.mid,move(pt,-2,0),move(pt,2,-1))
        self.patch(foot,INK,(-4,0),(-2,-5),(2,-4),(7,-2),(7,0))
        self.line(self.hi,move(foot,2,-3),move(foot,5,-2))
        hem=along(k,foot,.44)
        self.cone(h,k,6,8,INK)
        self.cone(k,hem,8,7,INK)
        mid=move(k,4,0)
        self.poly(self.lo if fore else INK,h,mid,move(hem,5,2),move(hem,-5,0))
        self.poly(self.mid if fore else self.lo,h,move(k,6,-1),move(k,5,4))
        if fore:
            self.line(self.hi,move(h,4,-1),move(k,6,-1),move(k,6,2))
            self.line(self.mid,move(h,-1,1),move(k,-3,1),move(hem,-3,1))
            self.line(self.lo,move(hem,-4,0),move(hem,4,2))

    def coat(self, h, s, f):
        """Layer the coat lining, belt, fluttering tails and individual tassets."""
        hi,mid,lo=self.hi,self.mid,self.lo
        hem=move(h,-22-f,17-f)
        if self.who in [3,5]:
            hem=move(h,-27-f*2,22-f)
        self.poly(INK,s,move(h,-11,4),move(hem,-5,0),move(hem,4,1),move(h,3,14),move(h,6,-3))
        self.poly(lo,move(h,-6,-4),hem,move(h,4,13),move(h,3,2))
        self.poly(mid,move(h,-4,0),move(hem,5,-2),move(h,-8,9))
        self.line(hi,move(h,-7,-2),move(hem,1,-2))
        self.line(self.sash,move(hem,5,-1),move(h,-3,11),move(h,4,9))
        self.cone(s,h,11,8,INK)
        self.cone(s,h,9,6,lo)
        self.poly(mid,move(s,9,1),move(h,-3,1),move(h,6,-3))
        self.poly(hi,move(s,5,0),move(s,8,2),move(h,2,-7))
        self.line(mid,move(s,-7,-1),move(h,-7,-2))
        self.line(INK,move(s,-5,-2),move(h,4,-1),w=2)
        self.line(INK,move(h,-8,1),move(h,8,-2),w=6)
        self.line(self.sash,move(h,-8,-1),move(h,7,-3),w=2)
        self.dot(move(h,5,-2),self.trim,1)
        if self.who in [1,2,5]:
            for i in range(3):
                p=move(h,-4-i,1+i*3)
                self.patch(p,INK,(-4,0),(4,-1),(6,2),(-6,4))
                self.line(mid,move(p,-4,2),move(p,4,1))
                self.dot(move(p,-1,2),self.trim)

    def mask(self, s, f):
        """A different profile, eye slit and head ornament identify every rival."""
        hi,mi,lo,acc=self.hi,self.mid,self.lo,self.sash
        a=move(s,2,-9)
        self.dot(a,INK,round(7*self.scale))
        self.patch(a,INK,(0,-6),(7,-3),(8,3),(5,7),(-4,7))
        if self.who==0:
            self.patch(a,lo,(-17,3),(-6,-8),(-3,-10),(1,-10),(18,0))
            self.patch(a,INK,(-17,3),(-1,-8),(19,1),(-16,5))
            self.line('#fabe6d',move(a,-13,0),move(a,-4,-9),move(a,0,-10),move(a,15,-2))
            self.line('#905040',move(a,-13,0),move(a,1,-6),move(a,12,-2))
            self.line('#a6432d',move(a,-3,-8),move(a,4,-7))
            self.patch(a,INK,(-4,1),(-10,10),(-3,7))
            self.line(HOT,move(a,3,4),move(a,8,2))
            self.dot(move(a,6,3),IV)
            self.dot(move(a,8,6),hi)
        if self.who==1:
            self.patch(a,INK,(-7,3),(-6,-11),(-13,-18),(1,-13),(8,-5),(7,3))
            self.patch(a,mi,(-5,-3),(-11,-16),(-4,-11),(-1,-4))
            self.patch(a,IV,(0,-4),(7,-6),(10,-1),(14,3),(8,2),(6,7),(3,4))
            self.patch(a,STEEL,(1,-2),(4,0),(7,6),(4,5))
            self.line(INK,move(a,3,-1),move(a,8,-2),w=2)
            self.dot(move(a,6,-1),acc)
            self.line(acc,move(a,8,-7),move(a,1,-6),move(a,-7,-10))
            for j in range(5):
                p=move(a,-1,3+j*2)
                self.patch(p,lo,(0,-6),(-17-f-j,-10+j),(-10-j,-1),(1,4))
                self.line(mi,move(p,-14-j,-7+j),move(p,-3,1))
        if self.who==2:
            for x in [-1,1]:
                p=move(a,x*4,-4)
                self.line(INK,p,move(p,x*6,-9),move(p,x*5,-17),w=3)
                self.line(self.trim,p,move(p,x*6,-9),move(p,x*5,-17))
                for j in range(2):
                    self.line(self.trim,move(p,x*(4+j),-5-j*6),move(p,x*(10+j),-8-j*6),move(p,x*(11+j),-12-j*6))
            self.dot(move(a,1,-2),INK,10)
            self.patch(a,mi,(-9,-1),(-3,-8),(5,-8),(10,-1),(7,-2),(-9,3))
            self.patch(a,'#dc3721',(1,0),(7,-2),(9,2),(6,6),(1,4))
            self.line(INK,move(a,1,0),move(a,7,2),w=2)
            self.dot(move(a,6,1),IV)
            self.line(IV,move(a,3,3),move(a,5,6),move(a,8,4))
            self.line(self.trim,move(a,-1,-6),move(a,3,-3),move(a,8,-8))
        if self.who==3:
            self.patch(a,IV,(-6,-12),(2,-6),(8,-11),(8,0),(11,3),(5,7),(-3,4))
            self.patch(a,HOT,(-4,-10),(-3,-5),(0,-4))
            self.line(INK,move(a,0,-2),move(a,6,1),w=2)
            self.line(HOT,move(a,0,1),move(a,5,3))
            self.dot(move(a,9,3),INK)
            self.dot(move(a,-5,4),HOT,2)
            self.line(self.trim,move(a,-5,6),move(a,-6,12))
        if self.who==4:
            self.dot(move(a,-1,-3),self.trim,7)
            self.patch(a,INK,(-8,-3),(7,-2),(7,3),(3,7),(-5,6))
            self.line(acc,move(a,1,-1),move(a,8,-1))
            self.patch(a,IV,(-5,0),(0,3),(4,9),(-1,20),(-2,12),(-8,15))
            self.line(hi,move(a,-5,3),move(a,0,6),move(a,-4,15))
        if self.who==5:
            self.patch(a,IV,(-3,-6),(7,-4),(7,4),(4,7),(0,6))
            self.patch(a,INK,(-3,-5),(6,-3),(9,0),(1,2))
            self.dot(move(a,5,0),acc,1)
            for j in range(-2,3):
                p=move(a,j*3,-5)
                self.patch(p,self.trim,(-3,0),(j*4-1,-15+abs(j)*3),(3,0))
                self.line(lo,p,move(p,j*3-1,-8+abs(j)*2))
            self.dot(move(a,3,-6),acc,2)
            self.dot(move(a,2,-7),IV)
        self.patch(s,INK,(-10,-6),(2,-3),(10,-5),(6,2),(-5,2))
        self.line(acc,move(s,-8,-5),move(s,0,-2),move(s,7,-4),w=3)
        self.line(self.trim,move(s,1,-2),move(s,6,-4))

    def arm(self, s, hand, near):
        """Pin both hands to a moving grip, allowing the nearer sleeve to obscure the body."""
        p=move(s,-4 if near else 6,2)
        elbow=link(p,hand,16,1)
        self.cone(p,elbow,6,8,INK)
        self.cone(p,elbow,4,5,self.lo)
        self.line(self.mid,p,move(elbow,-4,2),w=2)
        self.line(INK,elbow,hand,w=7)
        self.line(self.mid,elbow,hand,w=4)
        self.line(self.hi,move(elbow,1,-2),move(hand,0,-2))
        self.line(self.sash,along(elbow,hand,.70),along(elbow,hand,.76),w=5)
        self.dot(hand,INK,3)
        self.line(self.hi,move(hand,-2,-2),move(hand,1,-2))
        if near:
            for j in range(4 if self.who==2 else 3):
                a=move(p,-3-j,3*j-2)
                self.patch(a,INK,(-4,0),(0,-3),(6,-1),(7,2),(-6,3))
                self.line(self.mid,move(a,-4,1),move(a,-1,-1),move(a,4,0))
                self.dot(move(a,3,0),self.trim)
            self.line(self.hi,move(p,-9,-2),move(p,-5,-6),move(p,-1,-6))

    def weapon(self, h, angle):
        """Return the visible cutting tip for the game's interpolated trailing arc."""
        a=radians(angle)
        dx,dy=cos(a),sin(a)
        length=LENGTH[self.who]/self.scale

        def local(t, r=0):
            """Rotate a point in the blade's own axial and transverse coordinates."""
            return move(h,t*dx-r*dy,t*dy+r*dx)

        def blade(c,*p):
            """Fill a facet of the current weapon."""
            self.poly(c,*(local(t,r) for t,r in p))

        start=-29 if self.who in [1,2,4] else -13
        self.line(INK,local(start),local(length),w=4)
        self.line(self.hi,local(start),local(length),w=2)
        self.dot(local(start),self.trim,1)
        if self.who in [0,3,5]:
            self.line(INK,local(5,-5),local(5,5),w=3)
            self.line(self.trim,local(5,-4),local(5,4))
            a=3 if self.who==5 else 1
            blade(INK,(7,-a-1),(length,-4),(length,0),(7,a+2))
            blade(STEEL,(7,-a),(length,-4),(length-4,-1),(7,a))
            self.line(IV,local(7,a),local(length-6,0),local(length,-4))
            if self.who==5:
                self.line(self.sash,local(7,0),local(length-9,-1))
            return local(length,-4)
        if self.who==1:
            self.line(self.sash,local(length-23),local(length-17),w=5)
            blade(INK,(length-22,0),(length-17,-6),(length+2,0),(length-17,5))
            blade(STEEL,(length-19,0),(length-16,-4),(length,0),(length-16,3))
            self.line(IV,local(length-20),local(length))
        elif self.who==2:
            blade(INK,(length-18,-8),(length,-9),(length,9),(length-18,8))
            blade(self.mid,(length-17,-6),(length-2,-8),(length-2,0),(length-17,0))
            for t in range(4,18,6):
                self.line(self.trim,local(length-t,-8),local(length-t,7),w=2)
                self.dot(local(length-t,-3),IV)
            self.line(IV,local(length,-9),local(length,9))
        else:
            self.dot(local(length-10),self.trim,10)
            self.dot(local(length-10),INK,8)
            self.dot(local(length-10),self.sash,5)
            self.dot(local(length-10),IV,3)
            for i in range(-1,2):
                self.line(self.trim,local(length-19,i*4),local(length-26,i*7))
        return local(length)

    def draw(self, n):
        """Compose in depth order and keep both anchors in the same coordinate system."""
        hip,lean,front,back,hand,angle=pose(n)
        f=n%4
        s=move(hip,lean,-21+lean*lean/24)
        tie=move(s,-7,-4)
        if self.who in [3,5]:
            for i in range(11):
                p=move(s,-4,-14+i)
                v=move(p,-26-i,((i*7+f)%9)+i*2)
                self.poly([self.mid,self.hi,IV if self.who==3 else self.lo][i%3],p,along(v,move(v,-5,-10),.8),move(v,10,3),move(s,0,10))
        if self.who==4:
            x,y=self.at(move(s,-7,-6))
            for r in [15,18,20]:
                self.pen.ellipse((x-r,y-r,x+r,y+r),outline=self.trim if r==18 else INK)
        if self.who==0:
            self.line(INK,move(hip,4,0),move(hip,-39,14),w=4)
            self.line(self.hi,move(hip,4,-2),move(hip,-39,12))
            self.dot(move(hip,-37,13),self.trim,1)
        self.leg(hip,back,False)
        self.leg(hip,front,True)
        self.arm(s,hand,False)
        self.coat(hip,s,f)
        self.mask(s,f)
        tip=self.weapon(hand,angle)
        grip=move(hand,-5*cos(radians(angle)),-5*sin(radians(angle)))
        self.arm(s,grip,True)
        if self.who==4:
            for i in range(6):
                self.dot(move(s,-10+i*3,3+round(5*sin(i*.63))),self.trim,2)
        return self.cell,[self.at(p) for p in (tie,hand,tip)]
