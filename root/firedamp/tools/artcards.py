#!/usr/bin/env python3
"""Paint Marl's memories and the morning. Run python3 tools/artcards.py to
make data/cards. Coordinates in the drawings put (0, 0) at the top left of
the middle 320 x 236 view, leaving room for the camera on all four sides.
"""
import os
from math import cos, sin, pi, tau, hypot, ceil
from pathlib import Path
from random import Random

# Set the BLAS budget before importing packui (which imports numpy).
for lib in ('OPENBLAS', 'OMP', 'MKL'):
    os.environ[lib + '_NUM_THREADS'] = '2'

import numpy as np
from PIL import Image, ImageDraw, ImageChops
from packui import PackUi

DATA = Path(__file__).resolve().parents[1] / 'data'
SIZE = 512, 384
SCREEN = 320, 236
CAPTION_ROWS = 40               # in cells, before the screen doubles them
OX, OY = ((a - b) // 2 for a, b in zip(SIZE, SCREEN))
SS = 3                         # subpixels for pen outlines, never for texture
# Paint in display colours, undoing the Cinder Galleries curve at the end.
EXPOSURE, GRADE = 2.32, (1.04, .98, .96)
INK, COAL = '151521', '201e2b'
OXIDE, COPPER, GOLD, WAX = '873831', 'd26538', 'ffb044', 'fff3b2'

# Top left of the opening and closing view on each plate, in story order.
PATHS = {
    'prologue-1': ((86, 66), (106, 82)),
    'prologue-2': ((113, 70), (79, 78)),
    'prologue-3': ((80, 82), (112, 66)),
    'prologue-4': ((66, 59), (126, 89)),
    'prologue-5': ((86, 69), (106, 79)),
    'hearth-1': ((54, 74), (138, 74)),
    'hearth-2': ((79, 83), (113, 65)),
    'hearth-3': ((122, 74), (70, 74)),
    'hearth-4': ((78, 68), (114, 80)),
    'hearth-5': ((75, 64), (117, 84)),
    'hearth-6': ((96, 90), (96, 58)),
    'last-chair': ((114, 72), (78, 76)),
    'dawn-1': ((96, 85), (96, 63)),
    'dawn-2': ((66, 77), (126, 71)),
    'dawn-3': ((112, 81), (80, 67)),
}


def rgb(c):
    """Allow premixed colours as well as literal swatches."""
    return tuple(bytes.fromhex(c)) if isinstance(c, str) else c


def mix(a, b, t):
    """Mix printing inks before the exposure correction."""
    return tuple(round(x + (y-x)*t) for x, y in zip(rgb(a), rgb(b)))


def path(coords):
    """Flat pairs are corners. A tuple holds the controls and end of a
    quadratic or cubic Bezier, for instance the curl at the end of a flame.
    """
    points = []
    it = iter(coords)
    for v in it:
        if not isinstance(v, tuple):
            points.append((v, next(it)))
        else:
            x, y = points[-1]
            a, b, u, w = v[:4]
            for i in range(1, 17):
                t, f = i/16, 1-i/16
                if len(v) == 4:
                    points.append((x*f*f + 2*a*f*t + u*t*t, y*f*f + 2*b*f*t + w*t*t))
                else:
                    points.append((x*f**3 + 3*a*f*f*t + 3*u*f*t*t + v[4]*t**3,
                                   y*f**3 + 3*b*f*f*t + 3*w*f*t*t + v[5]*t**3))
    return points


class Pen:
    """Local paper coordinates for repeating motifs at different distances."""

    def __init__(self, image, rng, x=0, y=0, sx=1, sy=1):
        """All pens on a sheet share the ink and the seeded stream of marks."""
        self.im, self.rng = image, rng
        self.d = ImageDraw.Draw(image, 'RGBA')
        self.x, self.y, self.sx, self.sy = x, y, sx, sy

    def at(self, x, y, s=1, flip=1):
        """A smaller block, optionally printed from the other side."""
        return Pen(self.im, self.rng, self.x+self.sx*x, self.y+self.sy*y,
                   self.sx*s*flip, self.sy*s)

    def xy(self, x, y):
        """Keep subpixel corners until the last step."""
        return round((OX+self.x+self.sx*x)*SS), round((OY+self.y+self.sy*y)*SS)

    def poly(self, c, *pts, a=255):
        """Cut a filled shape, with an optional translucent wash."""
        self.d.polygon([self.xy(*v) for v in path(pts)], rgb(c)+(a,))

    def line(self, c, w, *pts, a=255):
        """Keep a hairline even on distant drawings."""
        self.d.line([self.xy(*v) for v in path(pts)], rgb(c)+(a,),
                    width=max(1, round(w*self.sy*SS)), joint='curve')

    def box(self, c, x, y, u, v, a=255):
        """Square ends for beams, courses and glints."""
        self.poly(c, x, y, u, y, u, v, x, v, a=a)

    def oval(self, c, x, y, rx, ry=None, w=0, a=255):
        """Draw a boss or just its rim."""
        ry = rx if ry is None else ry
        i, j = self.xy(x, y)
        h, k = round(rx*abs(self.sx)*SS), round(ry*self.sy*SS)
        ink = rgb(c)+(a,)
        self.d.ellipse((i-h, j-k, i+h, j+k), fill=None if w else ink,
                       outline=ink, width=max(1, round(w*self.sy*SS)))

    def arc(self, c, w, x, y, rx, ry, start, end, a=255):
        """Sweep part of an ellipse clockwise in degrees, also on mirrored pens."""
        pts = []
        for i in range(49):
            t = (start+(end-start)*i/48)*pi/180
            pts.extend([x+rx*cos(t), y+ry*sin(t)])
        self.line(c, w, *pts, a=a)

    def glow(self, c, x, y, r, h=None, k=1):
        """Add a soft pool of light, clipped to its own patch of paper."""
        i, j = self.xy(x, y)
        rx, ry = r*self.sy*SS, (h or r)*self.sy*SS
        l, t = max(0, i-ceil(2.4*rx)), max(0, j-ceil(2.4*ry))
        u, v = min(self.im.width, i+ceil(2.4*rx)), min(self.im.height, j+ceil(2.4*ry))
        if u <= l or v <= t:
            return
        xx = (np.arange(l, u, dtype=np.float32)-i)/rx
        yy = (np.arange(t, v, dtype=np.float32)-j)/ry
        f = np.exp(-yy**2)[:, None]*np.exp(-xx**2)[None, :]
        light = Image.fromarray(np.minimum(255, f[..., None]*(np.array(rgb(c), 'f')*k)).astype('B'))
        self.im.paste(ImageChops.add(self.im.crop((l, t, u, v)), light), (l, t))


def paper(seed, base):
    """Start a new full-bleed sheet, including the untravelled margins."""
    return Pen(Image.new('RGB', tuple(n*SS for n in SIZE), rgb(base)), Random(seed))


def finish(p, name):
    """Lay in a little uneven ink, then sink the lower edge into shadow.
    This falloff lives on the painting so it travels with the moving view.
    The screen adds its own rounding noise after the palette lookup.
    """
    pic = np.asarray(p.im.resize(SIZE, Image.LANCZOS), dtype=np.float32)
    y, x = np.ogrid[-OY:SIZE[1]-OY, -OX:SIZE[0]-OX]
    tooth = 0
    for w, h, strength in [(24, 28, .055), (75, 83, .04), (120, 170, .035)]:
        fibre = np.random.default_rng(p.rng.getrandbits(32)).uniform(-1, 1, (h, w)).astype('f')
        tooth += np.asarray(Image.fromarray(fibre).resize(SIZE, Image.BICUBIC))*strength
    edge = np.clip(((x-160)/225)**2+((y-91)/181)**2, 0, 1)
    # Reserve the full caption strip even at the highest stop of an upward pan.
    top = min(v for _, v in PATHS[name])-OY
    band = top+SCREEN[1]-CAPTION_ROWS
    foot = np.clip(1+(y-band)/24, 0, 1)
    weight = (1+tooth-.32*edge)*(1-.83*foot*foot*(3-2*foot))
    pic = (pic-18)*weight[..., None]+18
    return np.clip(-np.log1p(-np.clip(pic/255, 0, .999)**2)/(EXPOSURE*np.array(GRADE)), 0, 1)


def star(p, x, y, r, colour=WAX):
    """A four-point catchlight with a long vertical cut."""
    p.poly(colour, x, y-r, x+.17*r, y-.16*r, x+.75*r, y, x+.14*r, y+.13*r,
           x, y+r, x-.15*r, y+.16*r, x-.7*r, y, x-.12*r, y-.12*r)


def sparks(p, x, y, w, h, n, colour=GOLD, lean=0):
    """Loose sparks drift together in the updraught."""
    for _ in range(n):
        t = p.rng.random()
        i, j = p.rng.gauss(x, w)+lean*t, y-h*t
        r = p.rng.uniform(.3, 1.35)*(1-.5*t)
        p.poly(colour, i-r, j, i+r, j+r*.3, i+lean*r/20, j-r*p.rng.uniform(1, 4),
               a=p.rng.randint(90, 245))
        if r > .85:
            p.glow(colour, i, j, 4*r, k=.27)


def blaze(p, x, y, r):
    """The Stokers' split tongue of fire from the Cinder mantel."""
    q = p.at(x, y, r/10)
    q.poly(GOLD, 0,8, -5,6, -7,2, -6,-4, -3,0, -1,-4, -2,-10, 3,-6, 4,-1, 7,-4, 7,2, 5,6)
    q.poly(WAX, -3,4, 0,-2, 3,4, 0,7)


def lamp(p, x, y, s=1, power=1):
    """A brass cage. Its handle holds even when the wick is out."""
    q = p.at(x, y, s)
    q.glow('ff6d17', 0, 0, 20, k=.56*power)
    q.oval(INK, 0,-10, 4,5, w=1.4)
    q.arc('b17647', .8, 0,-10, 4,5, 175,280)
    q.poly(INK, -8,-5, -3,-9, 3,-9, 8,-5, 7,-4, 6,-4, 6,6, 8,7, 7,10, -7,10, -8,7, -6,6, -6,-4)
    q.poly('79503d', -7,-5, -3,-8, 2,-8, -2,-6, 6,-5)
    q.line('cf8953', .7, -7,-5, -3,-8, 0,-8)
    q.box(mix('344154', GOLD, power), -4.6,-3.9, 4.6,5.7)
    q.poly(mix(COAL, WAX, power), -3,5, -2,0, 0,-3, 1,1, 3,4, 2,6)
    q.line('583638', 1, -5,-4, 5,6)
    q.line('b78252', 1, -6,7, 6,7)
    q.line('a89072', .7, -5.8,-4, -5.8,5)
    q.box('a99068', -4.6,-3, -3.8,.4)
    if power:
        q.glow('ffad39', 0,1, 7, k=.8*power)
        q.glow('ff7620', 0,0, 35, k=.18*power)


def arch(p, c, w, x, y, r, h, floor):
    """A vault traced in one sweep from floor to floor."""
    p.line(c, w, x-r,floor, x-r,y, (x-r,y-.56*h,x-.55*r,y-h,x,y-h),
           (x+.55*r,y-h,x+r,y-.56*h,x+r,y), x+r,floor)


def chain(p, x, top, end, scale=1, c=INK):
    """One link in profile between every two open ones."""
    q = p.at(x, top, scale)
    for y in range(0, int((end-top)/scale), 11):
        q.oval(c, 0,y, 2,4, w=1.3)
        q.line(c, 1.6, 0,y+2, 0,y+9)


def village(p, x, y, s=1, morning=False):
    """The same peaked roofs, square bell tower and swallowtail at both ends."""
    q = p.at(x, y, s)
    snow, wall = ('fff2c1', '8f6260') if morning else ('accbd3', '243147')
    for u, h in [(-55,9),(-48,12),(-36,8),(-26,16),(-14,12),(1,23),(12,13),
                 (18,9),(27,16),(35,13),(42,9),(54,7)]:
        b = -1+abs(u)*.04
        v = b-h
        if h == 23:
            q.line(wall, .8, u,v-9, u,v-15)
            q.poly(OXIDE, u,v-15, u+6,v-14, u+4,v-13, u+6,v-12, u,v-12)
            q.poly(wall, u-6,v, u,v-10, u+6,v)
            q.line(snow, 1.3, u-6,v, u,v-10)
        else:
            q.box(wall, u+2,v-4, u+4,v)
        q.poly(wall, u-6,b+2, u-6,v+3, u,v-2, u+6,v+3, u+6,b+3)
        q.line(snow, 1.8, u-7,v+4, u,v-2, u+7,v+4)
        for j in range(0,int(h)-5,5):
            q.box(GOLD, u-3,v+3+j, u-1,v+5+j)
            if h > 10:
                q.box(WAX, u+1,v+3+j, u+3,v+5+j)
        q.glow('ff842c', u-1,v+4, 5, k=.32)
    q.poly(snow, -68,5, (-52,-3,-35,3,-10,0), (12,-3,32,4,65,2), 70,11, -70,11)


def strata(p, centre, y, step, dawn=False):
    """Seven little vaulted chambers, joined by a winding flue cut through
    gently folded beds of coal. The sun has the same axis in the last reel.
    """
    for j in range(7):
        u = centre+([0, 2, -2, 1, -2, 0, 0][j] if dawn else [-9, 5, 16, -3, -14, 1, 8][j])
        v = y+j*step
        s = step/20
        q = p.at(u, v, s)
        for side in (-1, 1):
            f = q.at(0, 0, 1, side)
            for k in range(3):
                d = k*4
                e = f.rng.uniform(-12, 12)
                f.poly(['2d2938','222131','323142'][k], 9,d-9, 30,d-7, 67,d-10+e,
                       105,d-9+e, 155,d-24+e, 94,d-5+e, 64,d-7+e, 37,d-2, 24,d-4)
                f.line('434051', .7, 14,d-7, 34,d-5, 65,d-9+e, 89,d-9+e, a=120)
            f.box(INK, 10,-3, 32,5)
            f.line('904335', 1, 12,4, 34,4, 52,-2)
            f.line('734036', 1, 14,-4, 26,-4, 35,0)
            for i in (16,22,28):
                f.box('412d37', i,-4, i+1,4)
                f.box(COPPER, i+1,0, i+1.8,1.7)
        q.glow('da3811', 0,0, 27,8, .65)
        q.box(INK, -13,3, 13,7)
        arch(q, '773833', 3, 0,0, 10,8, 5)
        arch(q, 'f78031', 1, 0,0, 8,6, 4)
        q.poly(GOLD, -7,4, -7,0, (-6,-7,6,-7,7,0), 7,4)
        q.poly(WAX, -4,4, -4,-1, -2,0, 0,-5, 2,1, 4,-1, 4,4)
        q.line(GOLD, 1.4, -12,5, 12,5)
        q.glow('ff6f12', 0,0, 11,6, .95)
        q.glow('ff8b14', 0,0, 34,12, .23)
        if dawn:
            star(q, 0,0, 6)


def underneath():
    """Snow and chimney smoke are the only surface hints of the furnaces."""
    p = paper(610, '1c223b').at(0, 13)
    p.glow('498792', 164,29, 168,50)
    p.oval('d7e6d6', 214,4, 5)
    p.glow('cee7cf', 214,4, 18, k=.29)
    for _ in range(210):
        p.oval('cae7ed', p.rng.randrange(-60,384), p.rng.randrange(-55,39),
               p.rng.uniform(.24,.85), a=p.rng.randrange(72,235))
    for y, c in [(4,'536d88'), (17,'334563')]:
        for i in range(-95,420,33):
            u = i+p.rng.randrange(-8,17)
            v = y+p.rng.randrange(-16,9)+24*sin(i/54-1.3)
            p.poly(c, u-56,51, u,v, u+50,51)
            p.poly('b6d7dc', u-29,v+(51-v)*.51, u,v, u+13,v+(51-v)*.26,
                   u+1,v+4, u-5,v+4, a=95)
    p.poly('7b9db1', -96,22, (38,21,96,37,161,29), (287,27,339,2,417,20), 417,58,-96,58)
    for i in range(-92,417,3):
        if abs(i-163) < 40:
            continue
        y = 29-abs(160-i)*.04+6*sin(i*.03)
        h = p.rng.randint(4,17)
        p.poly('24344a', i-3,y, i,y-h, i+3,y)
    village(p, 158,30,.78)
    for i in [128,146,182]:
        p.line('b4d1da', 1.1, i,21, (i+2,12,i-12,15,i-22,8), a=150)
    p.poly('c5d9dd', -96,18, (40,8,107,32,159,30), (279,38,286,9,418,15), 418,80,-96,80)
    p.poly('191a29', -96,27, (31,12,97,42,158,36), (300,43,305,17,418,22), 418,319,-96,319)
    for _ in range(230):
        x, y = p.rng.uniform(-90,400), p.rng.uniform(40,215)
        d = p.rng.uniform(1,11)
        p.poly('333045', x,y, x+d,y-3, x+d*.6,y-.4, x-1,y+1, a=100)
    for sign in (-1, 1):
        for j in range(5):
            x = 160+sign*(41+j*9)
            p.line('444051', .8, x,38, x,63+j*18, x+sign*12,84+j*18, x+sign*12,181, a=142)
        p.glow('342135', 158+sign*56,88, 71,66, .4)
    xs = [151,165,176,157,146,161,168]
    for j in range(6):
        u, v = xs[j], 50+j*18
        end = xs[j+1]
        s = 1 if end > u else -1
        p.line('99513b', 1.1, u-18*s,v+3, u-23*s,v+3, u-23*s,v+8,
               end+20*s,v+8, end+20*s,v+15)
        p.oval(GOLD, u-23*s,v+8, .95)
        p.oval(COPPER, end+20*s,v+8, .95)
    strata(p, 160,50,18)
    return p


def profile(p, x, y, s=1, side=1, hair='cap', colour=INK, light='f3924f', sing=False):
    """Side-lit profile with the eye under the brim. The open lower lip
    is a little notch in the silhouette, legible even for the pump crew.
    """
    q = p.at(x, y, s, side)
    shade = mix(colour, light, .24)
    q.poly(colour, -6,12, -5,5, -9,-2, -6,-9, 3,-9, 7,-6, 7,-2, 9,1, 7,2,
           7,3, 4,3.6, 6.5,5 if sing else 4, 6,7, 2,8, 2,12)
    q.poly(shade, .5,-3, 7,-4, 6.6,-1, 9,1, 6,2, 6,3, 3,3.5, 1,2, 3,0)
    q.line(light, 1, 7,-4, 7,-2, 9,1, 7,1.5)
    q.line(light, .85, 6.6,5, 6,7, 3,8)
    q.line(colour, 1.25, 3,-1.4, 6,-2)
    q.oval(shade, -2,1.4, 1.7,2)
    q.line(colour, .8, -3,2, -3,1, -1,.8)
    if hair == 'cap':
        q.poly(colour, -9,0, -10,-6, -6,-10, 1,-11, 6,-9, 8,-6, 12,-5, 12,-4,
               5,-4, -3,-2)
        q.line(shade, 1.7, -9,-2, 5,-5, 11,-5)
        q.line(light, 1, -6,-10, 1,-11, 6,-9, 8,-6, 12,-5)
        q.oval(light, 5,-6.5, 1)
    elif hair == 'bun':
        q.oval(colour, -9,-7, 5,5)
        q.poly(colour, -6,7, -10,2, (-11,-12,4,-14,8,-6), 6,-4, 5,-6, -3,0)
        q.line(light, 1, -5,-10, (3,-13,8,-6), 6,-4)
        q.line(shade, 1, -11,-4, -6,-10)
    else:
        for i, j, r in [(-6,1,3),(-7,-4,4),(-4,-7,4),(1,-8,4),(5,-7,3),(7,-6,2)]:
            q.oval(colour, i,j,r)
            q.arc(shade, .75, i,j,r,r, 237,321)
        q.line(light, .8, 0,-12, 5,-10, 8,-8, 8,-6)


def fire(p, x, y, w, h, c):
    """A curling pennant of flame with an inward lick and a detached tip."""
    def points(*xy):
        """Scale each control point with the flame."""
        return tuple(x+v*w if i%2 == 0 else y+v*h for i,v in enumerate(xy))
    p.poly(c, *points(-.5,0), points(-.66,-.4,-.18,-.38,-.28,-.69),
           points(-.06,-.56,-.18,-.4), points(.37,-.61,-.09,-.75,.18,-1),
           points(.08,-.76,.65,-.63,.32,-.31), points(.54,-.38,.5,-.52),
           points(.75,-.23,.33,-.27,.49,0))
    p.poly(c, *points(-.14,-.72), points(-.24,-.89,-.10,-.88),
           points(-.09,-.82,-.14,-.77))


def stone_ring(p, x, y, r, h, width, n, colours, edge, start=180, stop=360):
    """Individual voussoirs, with just the inward arris catching light."""
    for j in range(n):
        a = (start+(stop-start)*j/n)*pi/180
        b = (start+(stop-start)*(j+.96)/n)*pi/180
        pts = []
        for t, d in [(a,0), (a,width), (b,width), (b,0)]:
            pts.extend([x+(r+d)*cos(t), y+(h+d)*sin(t)])
        p.poly(p.rng.choice(colours), *pts)
        p.line(edge, 1.2, *pts[:2], *pts[-2:])
        p.line(edge, .7, *pts[:4], a=110)


def stoker(p, x, y, s, side, high):
    """One worker pitches coal with the rear hand high. The other levers
    a fresh load up from the floor, knees bent and weight behind the spade.
    """
    q = p.at(x, y, s, side)
    rim, fold = 'ff9f47', '552b30'
    q.poly(INK, -8,-58, 7,-53, 5,-40, -12,-24, -19,-7, -16,-5, -15,0, -32,0,
           -31,-6, -27,-9, -25,-20, -20,-33)
    q.poly(INK, -4,-48, 12,-49, 20,-31, 19,-11, 23,-6, 31,-4, 31,0, 7,0, 6,-7, 9,-10,
           7,-24, -10,-40)
    q.line(rim, 1, 20,-27, 19,-11, 22,-7, 28,-5)
    q.poly(INK, -12,-66, (-9,-82,4,-88,16,-86), 25,-76, 17,-61, 15,-53,
           20,-46, 24,-32, 1,-31, -6,-40, -18,-39, -15,-52)
    q.poly(fold, 15,-79, 23,-75, 14,-54, 18,-51, 14,-49, 19,-36, 11,-34, 6,-51)
    q.line(rim, 1.4, 18,-62, 16,-54, 21,-45, 24,-33, 17,-32)
    q.line('8d4531', 1.5, -14,-53, 15,-55)
    q.box(GOLD, 9,-56, 11,-53)
    profile(q, 17,-91, 1.06, hair='cap' if high else 'bun')
    q.line(rim, 1.2, -7,-77, 1,-83, 11,-86)
    q.poly('983734', 3,-81, 11,-86, 23,-82, 24,-77, 16,-71)
    q.line(rim, 1, 7,-85, 21,-81, 24,-77)
    a, b = (-20,-77) if high else (-17,-42)
    u, v = (37,-74) if high else (34,-51)
    q.poly(INK, 19,-77, 27,-72, 27,-66, u,v-3, u+3,v+2, 26,v+10, 21,v+10, 15,-66)
    if high:
        q.line(INK, 7, 15,-68, 24,-64, u,v)
        q.line('803531', 1, 23,-60, u,v+4)
    if not high:
        q.line(rim, 1, 27,-72, 27,-66, u,v-3)
    dx, dy = (u-a)*.52, (v-b)*.52
    q.line(INK, 3.3, a-6,b-1, u+dx,v+dy)
    q.line('d56a33', .75, a-5,b-3, u+dx,v+dy-1.4)
    q.oval(INK, a-7,b-2, 3,6, w=2)
    f = q.at(u+dx, v+dy)
    f.poly(INK, -10,-4, -1,-9, 4,-7, 9,-9, 16,-2, 23,0, 20,6, 5,5, -6,2)
    f.line(rim, .8, -5,2, 10,6, 19,6)
    for i, j in [(u,v),(a,b)]:
        q.oval(INK, i,j, 5,5)
        q.line('a34b32', 1.3, i-2,j+4, i+1,j+5, i+4,j+2)
    q.poly(INK, 6,-78, 4,-66, -12,-57, -21,-58, a-5,b, a+4,b-3, -11,-68, -4,-80)
    q.line(fold, 3, 7,-78, 5,-68, -10,-58, -19,-60, a,b)
    q.line('a64f32', 1, -4,-80, 3,-81, 6,-78)
    q.line('945433', 1.4, -16,-66, -24,-63)


def shift():
    """Shovels cut across the white of the furnace. A third, much smaller
    silhouette brings a caged flame past their boots.
    """
    p = paper(336, '211927')
    p.glow('b64519', 165,121, 178,128)
    for y in range(-47,177,15):
        for x in range(-78+y%2*16, 417, 32):
            p.box(p.rng.choice(['2a1d29','34202c','542630']), x,y, x+31,y+14, 190)
    for s in (-1, 1):
        q = p.at(163,0,1,s)
        q.box('46232c', 99,58,123,163)
        q.box('873b2b', 101,58,105,159)
        q.box('ca532b', 97,71,100,154)
        q.line(COAL, 7, 132,-77, 132,164)
        for y in range(-19,173,28):
            q.box('503135', 126,y, 138,y+4)
            q.box('ae4d2e', 126,y, 129,y+2)
        chain(q, 146,-76,158,1.35)
    stone_ring(p, 163,80,99,64,23,23, ['642831','4e2430','813329'], 'ec6d30')
    arch(p, 'ae4123', 5, 163,80,98,62,157)
    arch(p, GOLD, 1.6, 163,80,94,58,155)
    p.poly('b93820', 70,155, 70,80, (70,5,256,5,256,80), 256,155)
    p.glow('ff6315', 167,118, 99,92,.84)
    for c, top, w in [('fb701e',31,43),('ffb72e',64,33),('ffe979',79,36),('fffac5',107,30)]:
        for i in range(82,247,21):
            fire(p, i,155,w, max(22,155-top-abs(i-160)*.39-p.rng.randint(-8,22)), c)
    p.glow('ffc23e', 161,130, 91,63,.63)
    sparks(p, 166,108,42,107,109,'fff9ae',18)
    p.oval('622b29',163,4,16)
    p.oval(GOLD,163,4,15,w=1.8)
    blaze(p,163,5,11)
    for i in range(66,263,12):
        p.box('612327', i,143, i+4,159)
        p.box('ff7920', i,145, i+1,154)
    p.box('7f312d', 52,151, 274,155)
    p.box(GOLD, 60,154, 267,155)
    p.box('49232c', -96,156, 420,310)
    p.glow('ff641c', 164,161, 120,15)
    for i in range(100):
        x, y = p.rng.randint(-65,345), p.rng.randint(156,194)
        p.line('211c27', p.rng.randint(1,3), x,y, x+p.rng.randint(1,27),y-1, a=150)
    for x in (77,247):
        p.oval(INK, x,173,48,4)
    stoker(p, 77,172,1.19,1,True)
    stoker(p, 247,168,1.07,-1,False)
    p.poly(INK, -96,145, 7,133, 37,155, 88,174, 164,181, 276,163, 354,125,
           417,138, 418,311,-96,311)
    for i in range(127):
        x = p.rng.randrange(-50,370)
        y = 183-abs(x-160)*.2+p.rng.randrange(-6,15)
        d = p.rng.randrange(3,10)
        p.poly(INK, x,y, x+d,y-5, x+d*2,y+5, x+d,y+9)
        p.line('9c422b', .9, x,y, x+d,y-5, x+d+3,y-4, a=160)
    # The child hurries left. The little backward foot has yet to land.
    q = p.at(165,181,1,-1)
    q.poly(INK, -7,-25, 4,-24, 6,-10, 4,-4, 12,-2, 12,1, 0,1, -3,-13, -8,-6,
           -16,-7, -19,-3, -22,-4, -19,-14, -12,-13)
    q.poly(INK, -11,-20, -7,-43, 0,-47, 6,-43, 10,-24, 13,-15, -2,-13, -14,-16)
    profile(q, 0,-51,.78,1,'curls')
    q.poly('a4382a', -8,-45, 5,-44, 9,-40, -5,-39, -15,-30, -22,-31, -14,-35)
    q.line('f17f30',1, 5,-43,8,-41,5,-40)
    q.line(INK, 6, 2,-37, 8,-31, 18,-37)
    q.line('bf562d', 1, 8,-28, 18,-34)
    q.oval(INK, 18,-37,3)
    lamp(q, 19,-23,.92)
    return p


def dead_sun(p, x, y, s):
    """The cold lowest hearth. Seven spokes have pierced, crescent-shaped
    ends. Seen from the stair first, later from the level of Marl's chair.
    """
    q = p.at(x, y, s)
    q.oval('202231', 0,0,63)
    stone_ring(q,0,0,50,50,12,35,['2d3341','283344','353946'],'526071',0,360)
    q.oval('1a1c29', 0,0,49)
    for r, c, w in [(50,'728393',1),(46,'4b535f',2),(43,'343b4b',1),(28,'404653',2)]:
        q.oval(c, 0,0,r,w=w)
    for j in range(7):
        t = -pi/2+tau*j/7
        u, v = cos(t), sin(t)
        q.poly('404757', 19*u-3*v,19*v+3*u, 34*u-5*v,34*v+5*u, 44*u,44*v,
               34*u+5*v,34*v-5*u, 19*u+3*v,19*v-3*u)
        q.line('79818a', .9, 19*u-3*v,19*v+3*u, 34*u-5*v,34*v+5*u, 44*u,44*v)
        q.oval(INK, 35*u,35*v,3.5)
        q.arc('81848a',1, 35*u,35*v,3.7,3.7, 10,145)
    q.oval('414757', 0,0,25)
    q.oval('11121b', 0,0,22.6)
    q.arc('7da0ae',1.2,0,0,24,24,189,317)
    for j in (-1,1):
        f = q.at(0,0,1,j)
        f.poly(COAL, 46,67, 49,19, 62,12, 69,31, 84,38, 83,69)
        f.line('485264', 2, 49,25, 62,15, 69,32, 83,38)
        f.box('363843', 55,29,60,60)
        f.oval('525260', 58,27,4)
        f.oval(INK, 58,27,2)


def damp():
    """The landing looks down on the last furnace. An unbroken black shape
    swallows the steps one by one, against the fall of the stair.
    """
    p = paper(437, '202337')
    p.glow('558193', 114,54, 107,79)
    for i in (41,184):
        chain(p, i,-70,95,.8,'38475a')
    for x in (61,72,161):
        p.line('90afbc', 1, x,-50, x,78, a=85)
    dead_sun(p,112,60,.72)
    # Receding walls, each built in perspective from the same vanishing point.
    for side in (-1,1):
        q = p.at(112,49,1,side)
        q.poly('282937', 60,-65, 350,-152, 350,235, 61,55)
        for i in range(-6,6):
            q.line('47404a', 1, 60,i*11, 310,i*57)
        for x in [61,82,114,161,228]:
            q.poly(INK, x,-150, x*1.1,-150, x*1.1,x*.93, x,x*.86)
            q.line('4f4650', 1.5, x,-130, x,x*.86)
        q.line('7c6160', 2, 60,36, 350,210)
        q.line(INK, 3, 60,39, 350,227)
    for j, x in enumerate([68,93,130,180,251]):
        s, y = x/120, 57-x*.096
        p.line(INK, s*3, 112+x*1.15,y-19*s, 112+x,y-19*s, 112+x,y-11*s)
        p.line('96664d', s, 112+x,y-20*s, 112+x*1.15,y-20*s)
        lamp(p,112+x,y,s,[0,0,.37,1,1][j])
        if j in (1,2):
            p.line('a8afb1', .95, 112+x,y-8*s, (107+x,y-18*s,122+x,y-19*s,107+x,y-34*s), a=130)
    p.box(INK, -96,99,430,310)
    for i in range(11):
        v, u = 97+4.8*(1.33**i-1)/.33, 104+4.8*(1.33**i-1)/.33
        w = (v-51)*1.3
        p.poly('566475', 112-w,v, 112+w,v, 119+w,u, 105-w,u)
        p.line('758997', 1.5, 113-w,v, 112+w,v)
        p.line('232736', 1.4+i*.35, 111-w,u-2, 113+w,u-2)
        p.line('ca794b', 1.5, 111+w*.51,v, 112+w,v)
        p.line('263445', 1, 101-w*.43,v, 103-w*.47,u)
    for side in (-1,1):
        q = p.at(112,0,1,side)
        q.line(INK, 6, 60,97, 291,267)
        q.line('8698a1', 1.3, 60,95, 291,265)
        for x in [55,85,133,202]:
            h, y = x*.54, 53+x*.78
            q.line(INK, .064*x, x,y-h, x,y)
            q.oval('313848',x,y-h,.067*x)
            q.arc('83939b',1,x,y-h,.067*x,.067*x,210,325)
        q.line(COAL, 4, 57,67, 261,115)
        q.line('876c63' if side>0 else '697f90', 1, 57,65, 261,113)
    p.glow('bd4815', 282,65, 55,95,.69)
    p.glow('3b638d', 102,92, 96,51,.46)
    # The Damp has no glints, even below the lit lantern. Leave small
    # islands of the treads surrounded by its long, advancing fingers.
    black = '10101a'
    p.poly(black, 54,87, (87,78,97,99,123,86), (137,83,158,83,172,91),
           179,102, (155,103,177,111,155,115), (149,117,176,124,169,130),
           (158,138,140,130,151,143), (178,153,152,159,160,167),
           (183,174,131,188,140,197), (109,225,12,181,44,170),
           (68,165,56,158,81,153), (99,147,60,145,67,136),
           (76,130,48,130,51,119), (62,112,41,106,55,103), 36,101)
    for x,y in [(89,106),(129,128),(73,115),(56,134),(88,151),(146,102),(181,123)]:
        p.poly('566475', x-6,y, x+2,y-1, x+7,y, x+2,y+1)
        p.oval(black, x+6,y-2, 1.6,1.2)
    for x, y, w in [(66,102,35),(121,111,51),(108,125,36),(83,144,32),
                    (137,159,32),(94,170,45),(57,189,46)]:
        p.poly(black, x-w,y, (x,y-5,x+w,y), (x+w*1.5,y+4,x+w*.4,y+5),
               (x,y+11,x-w,y))
        for d in [-1,1]:
            p.oval(black, x+d*(w+8),y+6,4,1.4)
    p.poly(black, 56,101,(48,109,29,107,28,115),(39,111,49,114,45,119),
           (61,117,59,131,72,126))
    p.poly(black, 149,128,(177,134,198,129,198,142),
           (197,150,176,140,176,151),(169,144,151,152,148,140))
    p.poly(black, 71,133,(41,142,75,150,21,152),(14,161,47,157,53,164),
           (41,165,56,172,72,171),(57,155,97,155,71,133))
    for i,j,r in [(37,120,3),(28,124,1.4),(192,132,2),(204,142,3),(211,146,1.8),
                  (197,152,5),(48,142,2),(41,145,3),(19,161,4)]:
        p.oval(black,i,j,r,r*.46)
    p.poly(black, -96,194, 45,189, 115,198, 206,191, 372,217, 416,311,-96,311)
    return p


def climber(p, x, y, s, hair, bundle=True):
    """A bundled evacuee reaching for the next high step, facing uphill."""
    q = p.at(x, y, s, -1)
    q.poly(INK, -8,-34, 3,-32, 0,-16, -11,-2, -5,0, -4,4, -18,4, -17,-3, -12,-14)
    q.poly(INK, 1,-30, 15,-27, 13,-11, 21,-9, 21,-6, 7,-6, 5,-24, -8,-20)
    q.poly(INK, -10,-17, -10,-44, 0,-52, 11,-54, 17,-38, 12,-34, 14,-21, 0,-16)
    profile(q, 12,-57,.79,1,hair)
    q.line('cc6c3b', 1.2, 10,-48, 17,-38, 12,-34, 15,-22)
    q.poly('7e3b34', -3,-47, 6,-52, 15,-49, 9,-46)
    if bundle:
        q.poly('322430', -8,-29, -21,-33, (-28,-50,-11,-58,-5,-49), 3,-44,-1,-32)
        q.line('92533a', 1, -22,-44, (-18,-54,-9,-53), -4,-49)
        q.line(INK,2, -20,-48, -13,-37, -14,-32)
        q.poly('5c3432',-10,-52,-16,-57,-7,-56,-6,-60,-3,-54)
    q.line(INK, 5.5, 5,-43, 12,-33, 24,-40)
    q.line('945039', 1, 5,-39, 12,-30, 24,-37)
    if hair == 'bun':
        q.poly('241923',-8,-36,10,-31,16,-12,4,-9,-21,-10)
        q.line('ae5236',1.4,-16,-11,0,-10,14,-12)
    if not bundle:
        q.line(INK,1.7,23,-43,26,-8)
        q.line('bd7840',1,24,-42,27,-9)
        q.line(INK,2,4,-39,-12,-44,-19,-36)
        q.poly('724342',-21,-38,-7,-36,-9,-27,-20,-27)
    else:
        lamp(q,24,-29,.65)


def down():
    """Warm light at the top, the blue of the drowned shaft at the foot.
    Marl's heavy apron and downcast head oppose the file.
    """
    p = paper(278, '222838')
    p.glow('39748a',237,133,166,133)
    p.glow('f88437',61,40,144,105)
    p.glow('ffe77b',-7,5,98,75,.92)
    for i in range(-94,431,52):
        y = 29+i*.47
        p.poly('302837', i-7,-61, i+9,-61,i+5,y-26,i+11,y+16,i-9,y+16, a=99)
        p.line('352e40',4,i,y-71,i+52,y-50,a=105)
        if i > 185:
            chain(p,i+41,-71,y,.7,'36475b')
    p.line('614050',1,-95,-63,(178,101,374,-28),a=140)
    p.line('322639',2,-95,-53,(121,92,402,-56),a=165)
    for i in range(-7,31):
        x, y = 14*i, 48+i*7
        p.box(INK,x,y,x+14,313)
        p.line('b9623b' if x<179 else '4c6573',1.2,x,y+6,x,y,x+14,y)
        p.line('382d39',1.3,x+1,y+3,x+14,y+3)
    p.line('302634',5,-97,25,417,282)
    p.line('805142',1,-97,22,417,279)
    for i,x in enumerate([-43,-15,13,41,72,104,136,165]):
        s = [.49,.5,.45,.54,.61,.46,.66,.63][i]
        climber(p,x,47+x*.5,s,['cap','bun','cap','curls'][i%4],i not in (2,5))
        if x == 72:
            # Somebody is getting a lift on a parent's shoulders.
            child = p.at(x,48+x*.5-40)
            profile(child,4,0,.35,-1,'curls')
            child.poly('7b3432',8,9,6,3,0,3,-2,11)
            child.line(INK,2,2,5,-7,9)
    sparks(p,122,106,79,100,71,'feb25c',-26)
    # Marl, a full head above the crowd. The dent in the left edge of
    # the leather, two square repairs and long waist ties recur on the chair.
    q = p.at(214,164)
    q.poly(INK, -13,-43, 3,-31, -10,-23, -18,-10, -12,-7, -11,-4,
           -26,-6, -27,-11, -24,-17, -23,-29)
    q.poly(INK, -5,-29, 8,-38, 17,-21, 12,-5, 22,-1, 22,2, 3,2, 3,-9, 7,-18)
    q.poly(INK, -19,-60, -11,-70, 1,-73, 16,-65, 17,-51, 11,-40, -8,-28, -19,-40)
    q.line('e0894a', 1.3, -20,-49, -18,-62, -10,-70, 2,-73)
    profile(q,7,-78,1.03,1,'cap',INK,'83b7c6')
    q.poly('a9a09a', -2,-80, 2,-80, 2,-75, 5,-72, 3,-70, -2,-73)
    q.poly('be462c', -10,-69, -2,-73, 14,-69, 12,-64, -4,-64, -28,-70)
    q.poly('633437', -7,-65, 5,-65, 10,-55, 13,-44, 21,-22, 3,-19,
           -16,-22, -14,-29, -17,-31, -14,-46)
    q.poly('95412e', -8,-63, 3,-63, -6,-45, -10,-26, -15,-26, -12,-44)
    q.line('ef9352', 1.1, -15,-43, -11,-60, -7,-64)
    q.line(INK, 3, -17,-43, 12,-47)
    q.line('ab5b3d', 2, -15,-45, -27,-38, -35,-40)
    for x, y in [(-6,-31),(0,-37)]:
        q.box('aa6242',x,y,x+4,y+4)
        q.line('ffaf5e',.9,x,y+4,x,y,x+4,y)
    q.poly(INK, 4,-64, 15,-62, 18,-46, 29,-39, 26,-32, 9,-38, 5,-46)
    q.line('93634c', 1.4, 17,-49, 18,-46, 28,-40)
    q.line('d97a42', 1.3, 21,-43, 18,-36)
    q.oval('7f4838',28,-36,4.8,4)
    lamp(q,30,-22,.94,.87)
    p.glow('ff8735',177,62,74,74,.36)
    return p


def old_hand(p, near):
    """A palm from the little finger up. Each fingertip is a little higher
    than the one in front, the pads cupped around the hollow in the coals.
    """
    p.poly(COAL, -130,-119, -26,-76, -14,-75, 17,-40, -4,-11, -41,10, -144,-8)
    p.poly('393042',-95,-103,-20,-55,-5,-29,-82,-43,-11,-21,-99,-21)
    p.poly('533037',-40,-59,-28,-67,-19,-41,-30,-20,-49,-9,-76,-14,-51,-26)
    p.line('955038',1.6,-55,-13,-36,-25,-22,-52,-25,-66)
    p.line('cf6b36',1,-27,-22,-20,-41,-18,-48)
    p.poly('342533', -32,-69, -12,-74, 15,-44, 32,-28, -7,4, -30,9, -46,-24)
    p.line('974231', 2, -39,-13, -25,6, 0,0, 31,-28)
    p.poly('b25333',-29,-5,-20,-2,-3,-12,1,-4,-25,6)
    p.oval('d9904f', -15,-5, 4)
    p.oval('653539', -14,-5, 2.4)
    p.line('ffd675', .9,-18,-7,-16,-9,-13,-9)
    # Shadows on the back of the hand. Sinews run at different angles to
    # the fingers and bend where the knuckles catch the red light.
    p.poly('683035', -16,-17, (0,-24,9,-42,13,-46), 27,-41, 52,-34, 70,-17,
           89,7, 75,26, 54,40, 29,33, 12,21, -4,11)
    p.poly('aa4831', 10,-40, 29,-39, 54,-31, 66,-17, 48,7, 21,-1, 33,11,
           12,3, 2,-8, -10,-13)
    for j in range(4):
        x = 35-j*6
        y = -17+j*12
        u = ([100,107,98,83] if near else [103,102,93,75])[j]
        v = [-8,7,22,34][j] + (2 if near else -2)
        c = ['cf6334','ad452b','85312a','642630'][j]
        p.poly('411f29', x,y-8, x+20,y-4, u-22,v-2, u-10,v-6,
               (u+5,v-11,u+5,v+1,u-4,v+6), u-23,v+12, x+17,y+20, x-9,y+10)
        p.poly(c, x-12,y-1, x+9,y-8, x+22,y-6, u-25,v, u-11,v-5,
               (u+3,v-11,u+4,v+1,u-3,v+4), u-21,v+9, x+17,y+15, x+6,y+11)
        p.poly('e57437', x-6,y+9, x+19,y+11, u-18,v+5, u-2,v-3,
               u-4,v+3, u-21,v+9, x+18,y+15)
        p.line('ffad4b', 1.4,x+10,y+13,x+18,y+15,u-21,v+9,u-6,v+4,u-2,v)
        p.line('6c2c2b', 1.3, u-23,v+7, u-23,v+2, u-25,v)
        p.line('6c2c2b', .95, u-20,v+6, u-21,v+1)
        p.poly('e78547', u-12,v-2, (u-10,v-6,u-4,v-5), u-3,v-2, u-11,v+2)
        p.line(GOLD, .8, u-11,v-3, u-7,v-5, u-4,v-5)
    # Bent thumb and a broad thumbnail, separated from the index by a
    # narrow dark cut. Short dry strokes follow the creases of the joint.
    p.poly('642831', 4,-18, 22,-42, (30,-49,41,-46,47,-44), 62,-39, 83,-39,
           (101,-33,97,-22,88,-20), 70,-19, 56,-22, 40,-16, 35,-6, 20,-4)
    p.poly('c95a2e', 9,-23, 24,-42, (30,-48,47,-43,56,-40), 69,-36, 85,-37,
           (94,-34,99,-27,87,-23), 74,-22, 53,-28, 32,-22, 18,-14)
    p.poly('8a362b', 12,-18, 30,-27, 41,-37, 45,-32, 60,-35, 52,-29, 32,-22)
    p.line('dd7141',1.2,11,-24,(23,-42,31,-42,39,-42),52,-38)
    p.line('542a2c',1.1,33,-24,(49,-28,54,-26,61,-23))
    p.poly('eb8e4d', 72,-32, 81,-36, (91,-38,94,-29,90,-27), 78,-26)
    p.line('ffc25c', 1.3, 76,-34, 84,-36, 90,-33, 92,-29)
    p.line(GOLD, 1.4, 56,-25, 70,-22, 87,-22, 93,-27)
    for i in range(3):
        p.line('6f302e', 1.3, 55+i*4,-39, 57+i*4,-35, 56+i*4,-32)
        p.line('602a30', 1, 10+i*4,-6, 26+i*5,-8, 36+i*4,-13)
        p.line('c55b32', 1, -1+i*4,-9, 13+i*5,-4, 19+i*5,4)
    for x, y in [(22,-30),(33,-40),(8,-15),(38,-20),(16,-22),(14,0),(28,13)]:
        p.oval('6f2a2b', x,y, p.rng.uniform(.9,1.9))


def cinders():
    """The spotted shell is the first sight of Wick's colours. The two
    cuffs come in from different heights, just before the hands withdraw.
    """
    p = paper(489, '251c2b')
    p.glow('8b271a',154,111,120,90)
    p.glow('ff6515',154,132,94,51)
    for _ in range(260):
        x, y = p.rng.uniform(-85,392), p.rng.uniform(101,211)
        r = p.rng.uniform(1.3,12)
        p.poly(p.rng.choice([OXIDE,INK,'4b1f2b','60242a']),x-r,y,x,y-r,x+r,y-r*.3,
               x+r*.8,y+r,x-r,y+r*.4)
        if p.rng.random()<.65:
            p.line(COPPER,1,x-r,y,x,y-r,x+r,y-r*.3)
    old_hand(p.at(285,74,1.08,-1),False)
    old_hand(p.at(36,94),True)
    p.glow('f44d12',160,120,60,42,.65)
    p.glow('ffac17',160,117,31,19)
    for x in range(129,193,4):
        p.oval(p.rng.choice([GOLD, COPPER, 'fff679']),x,124+p.rng.randrange(-2,4),4,3)
    # Slightly leaning ovoid, irregular collar of luminous spots.
    p.poly('ffb539',137,110, (133,94,148,61,162,60), (181,59,196,106,177,119),
           (169,125,142,125,137,110))
    p.poly('351c29',138,109, (134,93,150,61,162,60), (180,59,194,104,177,117),
           (169,122,145,123,138,109))
    p.poly('181827',141,102, (137,88,153,63,162,63), (180,61,190,101,177,110),
           (169,119,144,119,141,102))
    p.poly('44323c',145,86,(149,70,160,65,166,67), (157,67,150,79,145,86))
    p.line('87503b',1,141,98,(144,79,146,76,154,68))
    for i,j,r in [(141,95,1.4),(148,107,3),(156,101,1.7),(167,111,3.7),(174,101,2.4),
                  (182,104,1.5),(172,87,1.8),(163,97,.9),(150,90,.7)]:
        p.oval(COPPER,i,j,r,r*1.25)
        p.oval(GOLD,i,j+.6,r*.6,r*.75)
        p.glow('ff5a11',i,j,2.7*r,k=.4)
    for x in range(131,187,6):
        y = 122+p.rng.randrange(-2,4)
        p.poly('8f2f26',x-3,y,x,y-4,x+6,y-2,x+5,y+5)
        p.line(GOLD,1.4,x-3,y,x,y-4,x+6,y-2)
    p.glow('ff8516',162,122,31,8,.8)
    for _ in range(107):
        x = p.rng.uniform(-14,350)
        y = p.rng.uniform(122+min(36,abs(x-160)*.62),196)
        r = p.rng.uniform(2,13)
        p.poly(INK,x-r,y+3,x-r*.5,y-3,x+r,y,x+r*.8,y+r,x-r,y+r+5)
        p.line(p.rng.choice([OXIDE,COPPER,GOLD]),1.5,x-r,y+3,x-r*.5,y-3,x+r,y)
        p.glow('ff4910', x,y,r,4,k=.64)
    sparks(p,149,145,74,126,103, GOLD,14)
    return p


def wheel(p, x, y, r, spokes, iron, rim, hub):
    """An open winding wheel or the smaller castings under the tram."""
    for i in range(spokes):
        t = i*tau/spokes
        p.line(iron, max(1,r*.12), x,y, x+r*cos(t),y+r*sin(t))
    p.oval(iron, x,y,r,w=r*.22)
    p.oval(rim, x,y,r,w=max(.75,r*.045))
    p.oval(iron, x,y,r*.32)
    p.oval(hub, x,y,r*.19)
    p.oval(rim, x,y,r*.1)


def carriage(p, x, y):
    """An open shift car with paired benches. Let the last worker ride
    standing on the step, waving a cap through the steam.
    """
    q = p.at(x,y)
    q.glow('ff9e28', 40,-23,49,29,.94)
    q.box(INK,-4,-58,94,-54)
    q.poly('412735',-6,-58,2,-63,83,-63,95,-58)
    q.line('d56d36',.9,-5,-58,5,-62,82,-62)
    for i in (1,45,88):
        q.box('39212b',i-2,-55,i+1,2)
        q.line('98543c',1,i+1,-53,i+1,-1)
        q.poly(INK,i,-47,i,-56,i+9,-56)
    crew = [(9,.62,1,'cap'),(32,.51,-1,'bun'),(51,.56,1,'curls'),(77,.7,-1,'cap')]
    if x < 0:
        crew = [(12,.53,1,'bun'),(34,.58,1,'cap'),(56,.46,-1,'curls'),(74,.63,-1,'curls')]
    for i,s,side,hair in crew:
        z = q.at(i,-6,s,side)
        profile(z,1,-44,1,1,hair)
        z.poly(INK,-18,10,-17,-25,(-12,-36,3,-41,12,-30),20,1,9,15)
        z.poly('73302a',-13,-32,-4,-37,9,-34,12,-32,3,-29)
        z.line('cd7038',1.4,-13,-32,-3,-37,7,-35)
        z.line('3b2430',8,-7,-22,-1,-5,14,-9)
        z.oval('804331',15,-9,5,4)
    if x < 0:
        q.line('8f3e35',3,81,-27,71,-28,62,-22)
        q.line(INK,4.5,79,-19,69,-23,58,-21)
    if x > 0:
        q.line(INK,4.5, 58,-20,64,-31,61,-40)
        q.oval('532e2b',61,-40,2.8)
        q.poly(INK,56,-41,53,-46,56,-49,62,-49,65,-45,69,-44)
        q.line(COPPER,.8,53,-46,56,-49,62,-49,66,-45)
    lamp(q,25,-44,.6,.95)
    q.box('251b29',-3,-5,91,16)
    for i in range(3):
        q.box(['794034','5d3230','492b2b'][i],-1,-4+i*5,90,i*5)
    q.line('efa24f',1,-2,-5,90,-5)
    for i in (0,18,70,88):
        q.box(COAL,i-2,-6,i+2,16)
        for j in (-3,11):
            q.oval('c46d40',i,j,1)
    q.box(INK,-8,14,97,20)
    q.box('743f35',-6,16,93,17)
    for i in (14,74):
        wheel(q,i,24,9,6,INK,'8c5343','cb793a')
    blaze(q,43,3,6)


def train():
    """A hot rake of open cars heads right across the cool winding towers."""
    p = paper(338, '2d3049')
    p.glow('7b7480',95,39,140,99)
    p.glow('f6862c',219,111,195,77)
    for i in range(-115,458,51):
        y = p.rng.randrange(20,110)
        p.poly('393545',i-14,-74,i+21,-74,i+7,y,i+18,182,i-9,227,i-4,y+28,a=94)
    for i,j,r in [(-10,55,14),(56,30,22),(156,63,12),(337,43,26),(392,19,15)]:
        p.line('433447',1,i-101,j-56,(i-71,j-3,i,j-r))
        for z in (-1,1):
            p.line('3d3040',r*.17,i,j,i+z*r*1.4,j+63)
            p.line('433447',1.15,i+z*r,j,i+z*r,j+134)
        wheel(p,i,j,r,10,'403142','44334a','ce7342')
        p.line('483541',2,i-r-3,j+3,i+r+3,j+3)
        for u,v in [(0,8),(8,17),(17,25)]:
            p.line('483541',2,i-u,j+u*2.4,i+u,j+u*2.4,i-v,j+v*2.4,i+v,j+v*2.4,i-u,j+u*2.4)
    p.line('211f32',1.4,-110,-48,(63,38,236,-20,441,-60))
    # Rolling plumes, torn away to the left into the hoisting cables.
    for j in reversed(range(32)):
        x, y = 256-5*j, 59-min(33,j*2.5)+8*sin(j*.28)
        p.oval('482e3e',x,y,9+j*.46,p.rng.uniform(5,12),a=126)
        p.oval('2e2435',x+5,y-3,7+j*.29,p.rng.uniform(4,9),a=125)
    p.glow('ff9231',175,83,109,40,.57)
    p.box('332033',-96,155,416,310)
    for x in range(-90,420,36):
        p.line(INK,5,x,161,x,221,x+36,161,x+36,205,x,161)
    p.box(INK,-96,153,420,162)
    p.line('ef9246',1,-96,153,420,153)
    for x in [-104,-6,92]:
        carriage(p,x,120)
    q = p.at(190,120)
    q.glow('ff7723',17,-25,24,28,.9)
    q.box(INK,-1,-59,5,17)
    q.box(INK,30,-59,35,17)
    q.box(INK,-6,-60,40,-56)
    q.poly('4d2630',-5,-60,4,-64,35,-64,41,-60)
    profile(q,19,-40,.66)
    q.poly(INK,8,-5,10,-28,19,-36,25,-33,32,-12)
    q.box('5b302b',1,-16,37,8)
    lamp(q,7,-48,.48)
    q.box(INK,-5,6,104,19)
    q.poly(INK,53,-59,77,-59,71,-49,72,-21,58,-21,59,-49)
    for y in (-58,-54,-30):
        q.box('9b4931',54,y,76,y+2)
        q.line(GOLD,.9,68,y,76,y)
    q.box(INK,32,-25,92,12)
    q.oval(INK,90,-7,10,18)
    q.oval('743c2d',46,-25,7,8)
    q.oval(GOLD,46,-31,4,1)
    for y,c in [(-22,'784033'),(-20,'b25a30'),(-17,'542b2c'),(-9,'34212b'),(6,'7c3c2c')]:
        q.box(c,36,y,91,y+2)
    for i in (37,54,79,90):
        q.box('8b4a32',i,-24,i+2,6)
        q.line(COPPER,1,i,-22,i,-17)
    q.poly(INK,92,13,101,12,116,30,96,29)
    q.line(COPPER,1.4,92,13,101,12,116,30)
    for i in (12,43,78):
        wheel(q,i,20,13,8,INK,'a26441','ff9239')
    q.line('78382f',4,10,25,41,25,76,25,90,14)
    q.line('dd7635',1,11,23,76,23,90,12)
    for i in (10,41,76):
        q.oval(GOLD,i,24,1)
    q.oval('873e2c',99,-10,7,10)
    q.oval(WAX,101,-10,4.6,7.5)
    q.poly('ffcd68',101,-15,227,-45,227,36,101,-5,a=79)
    q.glow('ff9021',103,-10,20,k=.95)
    q.glow('ffab43',127,-10,42,13,.71)
    star(q,103,-9,7)
    sparks(q,62,-58,8,39,37,GOLD,-55)
    sparks(p,170,158,124,35,64,COPPER,25)
    return p


def leaf(p, x, y, u, v, r, c, rib=None):
    """A folded blade, with its vein running a little off centre."""
    length = max(.01,hypot(u-x,v-y))
    dx, dy = (y-v)*r/length, (u-x)*r/length
    i, j = (x+u)/2,(y+v)/2
    p.poly(c,x,y,(i+dx*1.85,j+dy*1.85,u,v),(i-dx*1.5,j-dy*1.5,x,y))
    if rib:
        p.line(rib,.85,x,y,(i+dx*.3,j+dy*.3,u,v))


def bough(p, x, y, s, side):
    """An orange branch, waxy leaves above the fruit and a little light below."""
    q = p.at(x,y,s,side)
    q.poly('20242c',-48,-97,-14,-58,(2,-41,-15,-13,16,26),-8,9,-22,-40)
    q.line('355043',2,-29,-71,-7,-42,-6,-23,13,14)
    for i in range(17):
        a = -2.3+3.6*q.rng.random()
        u, v = q.rng.uniform(-12,7),q.rng.uniform(-46,-6)
        k = q.rng.uniform(16,42)
        leaf(q,u,v,u+k*cos(a),v+k*sin(a),k*.23,
             q.rng.choice(['164035','285338','346441','427842','2a5340']), '7d9943')
    for i,j,r in [(-11,8,9),(6,-4,10),(22,22,7)]:
        q.line('6a783c',2,i-5,j-21,i,j-6)
        q.oval('a53c25',i,j,r)
        q.oval('e76820',i+1,j-1,r*.88)
        q.arc('ffb230',1.8,i,j,r-1,r-1,313,461)
        q.oval('ffc341',i+4,j-4,2,1)
        q.oval('86391f',i-1,j+1,.75)
        q.oval('86391f',i-3,j+3,.65)
        leaf(q,i,j-r,i-13,j-r+4,3.5,'326839','88a438')
        q.glow('ff8523',i+4,j,12,k=.28)


def nursery():
    """Night in the glasshouse. Two interlocking silhouettes reach the
    nursery lamp together. Moths are already coming out of the branches.
    """
    p = paper(97,'172838')
    p.glow('238779',142,39,172,145)
    p.glow('73c489',189,105,91,115)
    for x in range(-69,417,39):
        p.poly('173f41',x-12,-90,x+26,-72,(x-12,29,x+42,62,x+11,185),x,212,
               (x+2,82,x-22,72,x-12,-69),a=92)
    for r in (76,123,166,227):
        p.arc('1b4f50',3,165,133,r,r*1.1,170,370)
        p.arc('94d097',.7,165,133,r-2,r*1.1-2,194,331)
    for u in (-115,6,81,268,357,445):
        p.line('225551',3,u,196,(u,12,143,-72,164,-75))
        p.line('85cd98',1,u+2,195,(u+2,12,145,-72,165,-75))
    for i in range(230):
        x = p.rng.randrange(-82,409)
        y = p.rng.randrange(105,193)
        p.oval('285e48',x,y,12,9,a=83)
        if i%6 == 0:
            p.oval('fa9d43',x,y,3,2.8,a=160)
    # The heavy roots cross the painted leading at the side of the dome.
    for sign in (-1,1):
        q = p.at(163,0,1,sign)
        q.poly('172e32',193,206,(56,122,181,87,96,27),(57,-7,33,4,12,-59),
               81,-85,(73,8,149,-17,158,53), (171,104,111,96,193,141))
        q.line('275443',5,175,185,(80,77,198,81,82,-1))
        q.poly('193438',113,127,(114,91,43,130,38,91),
               (68,120,94,97,134,111))
    for x,y,s,d in [(29,119,.82,1),(78,56,1.15,1),(104,9,.67,1),
                    (303,112,1,-1),(275,39,1.26,-1),(239,17,.67,-1)]:
        bough(p,x,y,s,d)
    sparks(p,161,166,104,156,121,'fff3a3',10)
    p.glow('ff9827',191,71,56,56,.52)
    p.glow('ffda60',150,110,57,66,.5)
    for x,y,s in [(52,84,1),(83,120,.65),(240,71,.8),(231,128,.63),(181,17,.72)]:
        for d in (-1,1):
            q = p.at(x,y,s,d)
            q.poly('f7edba',0,2,(0,-6,7,-7,7,-5),(6,0,4,2,0,1))
            q.oval('f4be87',2,2,1.7)
    # A raised chin, hair gathered high, sleeves pushed back at the elbow.
    q = p.at(0,0)
    q.poly(INK,73,225, (95,156,82,125,119,119), 138,123, 149,148, 144,170,
           182,218)
    q.poly('213339', 81,197,91,150, (96,129,108,123,115,122), 130,132,
           125,159,106,194)
    q.poly('7d3833',84,145,95,133,110,129,126,142,121,152,113,147,107,147,89,161)
    q.line('ec8142',1,91,140,102,133,114,132)
    profile(q,122,112,1.35,1,'bun',INK,'ffb44d')
    q.line('b44b32',2.8,103,107,114,99,123,99)
    q.poly('b24c32',111,123,131,125,145,115,134,134,124,142)
    q.line('dd8e43',1.3,133,128,143,118)
    # Far arm runs behind the child's back.
    q.poly('552d2d',132,134,145,121,142,97,137,88,140,84,149,90,158,120,
           157,131,148,146)
    q.line(GOLD,1,141,87,149,90,158,120)
    q.poly(INK,153,115,165,119,180,128,170,140,174,147,169,148,161,142,165,131,
           155,127,142,122)
    q.poly('762e30',145,86,159,85,165,96,164,104,172,118,153,123,139,116,
           144,101,141,94)
    q.poly('c74e29',144,100,145,86,160,86,162,92,158,99,160,112,152,110,146,114)
    q.line('e78b3c',1,163,98,164,104,170,115)
    profile(q,153,77,1,1,'curls',INK,'ffb444')
    q.line('cf6936',1,151,67,156,66,161,70)
    q.poly(INK,144,110,156,119,155,135,161,142,158,146,147,142,143,132,134,120)
    q.line('ed9441',1.2,155,128,155,135,160,141)
    q.poly('361d27',152,89,161,85,171,81,180,72,184,74,177,86,162,97,155,97)
    q.line('fc9d41',1.6,158,87,170,81,180,71)
    q.poly('ae5033',169,83,175,86,183,75,185,68,181,67,179,73)
    q.line('78402e',1.6,183,73,190,63)
    # Near hand supports the bottom of the jacket.
    q.poly('28202b',101,137,119,130,132,145,149,126,154,114,163,109,166,111,
           161,118,170,115,170,119,158,131,153,141,136,161,119,163,108,157)
    q.poly('764038',124,143,132,146,151,123,154,114,164,109,161,118,169,116,
           160,127,141,152,130,157)
    q.line('ec9040',1.6,132,146,151,123,154,114,163,109)
    q.poly('345051',98,136,109,130,121,132,132,141,114,159,102,155)
    q.line('699076',2,129,140,115,155,110,157)
    chain(q,197,-78,40,.81,'344338')
    lamp(q,197,57,1.35)
    q.line('c34121',1.75,182,71,190,63)
    q.glow('ff7a1b',190,63,6,k=.76)
    star(q,190,63,6)
    p.poly('16232a',-96,127, (77,145,114,209,205,174),
           (257,151,353,121,430,146), 431,310,-96,310)
    for i in range(102):
        x = p.rng.uniform(-85,408)
        y = 203-abs(x-155)*.27+p.rng.uniform(-8,12)
        leaf(p,x,y,x+p.rng.uniform(-31,31),y-p.rng.uniform(11,44),p.rng.uniform(3,9),
             p.rng.choice(['18242b','1e3633','183033']),'35543e')
    for x,y,r in [(47,158,11),(63,153,7),(224,165,14),(239,159,8),(295,143,10)]:
        p.line('644655',1.5,x,y,x-3,y+13)
        p.oval('8e3f56',x,y,r,r*.37)
        p.line('fc99a3',1,x-r,y+1,x+r,y+1)
        p.glow('fc5063',x,y,r,k=.36)
    return p


def idol(p, x, s):
    """A tall fluted pier with a sleeping stone face under the capital."""
    q = p.at(x,0,s)
    q.box('233749',-24,-96,24,256)
    for d in (-1,1):
        z = q.at(0,0,1,d)
        z.box('365465',17,-52,22,235)
        z.line('689496',1,22,3,22,223)
        z.box('477080',12,74,14,196)
        z.poly('405f6a',0,4,23,4,21,32,15,41,12,66,0,75)
        z.poly('6d9291',0,25,14,15,21,21,16,33,3,27,0,51)
        z.poly('273a4a',4,30,18,35,15,39,4,36)
        z.line('99c4be',1.1,4,31,13,36,18,35)
        z.poly('294056',7,40,15,44,13,57,2,64)
        z.oval('638685',19,56,4,7,w=1.6)
    q.poly('86acaa',0,24,1,44,6,49,-4,49)
    q.line('162432',2,-7,57,0,55,8,57)
    q.line('78958d',1.4,-5,59,3,60)
    for y in (-4,4,75,83,142):
        q.box('293849',-28,y,28,y+6)
        q.line('7ca29b',1.2,-28,y,28,y)
        q.box('44666b',-26,y+3,26,y+5)
    for i in range(-2,3):
        q.poly('8b9f8d',i*10,4,i*10+4,10,i*10,16,i*10-4,10)


def pumper(p, x, y, s, side, hair, up):
    """The singers lean into opposite ends of the rocking beam. Their open
    mouths stand out against the falling water.
    """
    q = p.at(x,y,s,side)
    dx = 7 if up else -3
    q.poly(INK,-17,3,-13,-24,-5,-38,12,-39,22,5,8,8,2,-16,-2,4)
    q.poly('24303b',-18,-16,-13,-34,-20,-60,-10,-70,4,-74,17,-63,11,-36,
           14,-32,17,-19,-3,-22)
    q.poly('396269',-19,-58,-9,-67,-5,-62,-8,-36,-13,-41)
    q.poly('151e2e',-12,-38,4,-47,7,-61,16,-60,12,-38,16,-17,2,-25,-7,-28)
    q.line('7ba69b',1.3,-14,-47,-9,-39,-10,-29)
    q.line('ab693a',2,-13,-34,10,-38)
    # The forehead is tipped back to the light.
    h = q.at(dx-6,-78)
    h.poly(INK,-7,12,-6,1,6,0,9,11)
    profile(h,0,0,1,1,hair,INK,'ffc56c',True)
    h.poly('31192a',4,3,8,2.4,10,4,6,6)
    h.line(WAX,1,4,2.4,7.5,2)
    h.line('fec16c',1.25,5,6,8,5)
    q.poly('bc472d',-15,-64,dx-8,-71,dx+4,-68,14,-71,9,-62,2,-60,-8,-65)
    q.line('ec8c41',1,-9,-69,3,-67,13,-70)
    q.poly('8e332d',-9,-65,-22,-61,-28,-49,-20,-53,-17,-60)
    # Brass handle at a fixed height in each hand.
    v = -68 if up else -42
    for off in (10,0):
        q.line('291f29',8,off-2,-58,off+15,-46,off+32,v)
        q.line('955239',5,off+15,-46,off+32,v)
        q.line('db8043',1.1,off+15,-49,off+31,v-3)
        q.oval('512e2d',off+32,v,4.8)
        q.line('dc8849',1,off+30,v-3,off+34,v-4,off+36,v-2)
    q.poly('31515a',-11,-56,-7,-63,1,-62,13,-54,9,-43,-2,-45)
    q.line('719188',1.6,13,-55,7,-45,-1,-46)


def pumps():
    """A rocking brass pump in the Cistern. A broken reflection below the
    singers distinguishes water from the lightless, advancing Damp.
    """
    p = paper(41,'193848')
    p.glow('3cabb5',153,100,152,114)
    for i in range(-91,441,65):
        arch(p,'264353',8,i,73,33,44,160)
        p.box('3c6773',i-32,64,i-28,139)
    for x in (-15,99,126,211,256,363):
        p.poly('89dcca',x-2,-75,x+2,-75,x+11,147,x-17,152,a=146)
        p.line('d4eee0',1,x,-26,x,135,a=119)
    p.glow('7bead8',164,86,139,63,.73)
    p.glow('ffb055',149,78,81,38,.31)
    for x,s in [(-58,1.07),(34,1.23),(166,.73),(296,1.19),(389,.94)]:
        idol(p,x,s)
    p.glow('80faff',170,115,136,46,.38)
    for x in (40,288):
        chain(p,x,-74,44,.7,'382e36')
        lamp(p,x,53,.66,.93)
    p.box('1d394b',-96,142,420,313)
    pumper(p,-56,142,.7,1,'cap',False)
    # The piston, flanges, rocker boss and reach rod share the same axis.
    for x, h in [(143,23),(184,12)]:
        p.box('34232b',x-8,105,x+8,146)
        p.box('b46938',x-5,103,x-2,138)
        p.line('d9924e',1,x+4,110,x+4,145)
        for y in (104,115,135):
            p.box('67382e',x-11,y,x+11,y+5)
            p.line('da8240',1.5,x-9,y,x+9,y)
        p.line('322632',6,x,106,x,107-h)
        p.line('b88755',1.5,x-2,106,x-2,107-h)
    p.line('332732',8,165,146,165,89)
    p.line('875037',3,162,146,162,89)
    p.line('3f2a2e',8,104,75,227,108)
    p.line('da9149',1.4,104,71,227,104)
    p.oval('311e2a',165,90,11)
    p.oval('a96234',165,90,8,w=2)
    p.oval(GOLD,165,90,3)
    p.line('32242e',6,138,121,124,121,124,127)
    p.poly('83dbd0',120,126,127,126,129,134,132,145,115,145)
    p.line('3f2a2e',6,190,98,219,109)
    p.line('e7944c',1.4,192,96,218,105)
    pumper(p,79,148,1.06,1,'bun',True)
    pumper(p,248,156,1.13,-1,'cap',False)
    p.line('462e30',5,330,102,396,123)
    p.line('aa5a36',.9,330,100,396,121)
    pumper(p,312,151,.73,1,'curls',True)
    # Take a broken print of narrow strips from the waterline downwards.
    for y in range(144,213):
        shift = round(2*sin(y*1.42)+p.rng.uniform(-4,4))
        source = round((143-(y-144)*.8+OY)*SS)
        patch = p.im.crop((0,source,p.im.width,source+SS))
        patch = Image.blend(patch,Image.new('RGB',patch.size,'#16506a'),.56)
        p.im.paste(patch,(shift*SS,(OY+y)*SS))
    for x,y,r in [(77,145,29),(244,149,34),(141,145,22),(184,144,25),(313,158,21)]:
        p.oval('18323e',x,y,r,3)
        p.arc('b4f6e7',1.2,x,y,r+7,5,10,154)
        p.arc('83ddd8',.9,x,y,r,3,147,310)
    for _ in range(295):
        x, y = p.rng.uniform(-63,410),p.rng.uniform(137,193)
        c = GOLD if min(abs(x-64),abs(x-267))<10 else p.rng.choice(['87dece','185367','192537'])
        p.line(c,p.rng.uniform(.6,1.7),x,y,x+p.rng.uniform(2,17),y,a=p.rng.randint(75,213))
    return p


def bell(p, x, y, s):
    """Bells, far off in the icy belfry."""
    q = p.at(x,y,s)
    q.line('304460',2,0,-133,0,-16)
    q.box('38516e',-15,-20,15,-16)
    q.oval('4e637d',0,9,3)
    q.poly('415675',-15,8,(-5,-1,-12,-14,0,-16),(12,-14,5,-1,15,8))
    q.line('95cbdd',1,-14,7,14,7)
    q.line('81a6c2',1,-7,1,(-6,-13,-3,-12,-1,-13))


def tam():
    """A block larger than Tam's torso. Its passenger is quite certain
    which way they should go. A warm scarf flies against the blue ice.
    """
    p = paper(421,'203553')
    p.glow('548ad0',187,64,196,140)
    p.glow('98f6fa',192,117,118,113)
    for i in range(-135,422,90):
        arch(p,'344d70',12,i,66,45,83,175)
        arch(p,'9fc9db',1.7,i,66,39,79,175)
        if i < 90 or i > 256:
            bell(p,i,52 if i%4 else 28,1.12)
    for x in range(-69,420,8):
        y = p.rng.uniform(-27,33)
        p.poly('92c7df',x-12,-79,x+10,-74,x,y,x-3,y-24,a=126)
        p.line('d3f3f3',1,x,y,x+4,y-42,a=124)
    p.glow('b4eaff',147,88,123,87,.44)
    for i in range(-104,459,32):
        y = p.rng.uniform(125,169)
        p.poly('375479',i-11,y,i+25,y-7,i+26,202,i,204)
        p.line('a5d7de',2,i-11,y,i+25,y-7)
    p.poly('24374f',-100,170,(63,150,293,182,428,155),431,311,-100,311)
    p.line('86bed4',2,-91,169,(63,150,293,182,423,155))
    # The translucent load with its right end higher, wedged in a carrier.
    p.poly('15273d',79,67,172,51,191,58,204,117,178,134,92,140)
    p.poly('59b9d0',78,69,169,57,184,116,92,130)
    p.poly('b8f4ee',78,69,94,57,171,47,190,54,168,60)
    p.poly('438aaa',168,60,190,54,201,108,184,116)
    p.poly('8ddadb',79,71,126,64,91,116)
    p.poly('3a83aa',91,118,144,84,138,123,92,130)
    p.poly('61bad3',93,127,155,99,176,101,184,116)
    p.poly('dbffff',80,69,134,64,105,70,95,93,98,72)
    p.poly('fffbe4',137,64,164,60,139,106,147,79,128,96,a=135)
    p.line('e0ffff',1.6,91,127,78,69,166,58,182,115)
    p.line('c7ffff',.85,87,112,100,94,125,90,142,65)
    p.line('ebffff',.7,100,94,112,81,108,67)
    for _ in range(46):
        p.oval('e9ffff',p.rng.uniform(95,161),p.rng.uniform(71,113),p.rng.uniform(.35,1.1))
    for u in (100,158):
        p.line('3c3640',3,u-5,58,u-14,69,u,132)
        p.line('a69771',1,u-5,58,u-14,69,u,132)
    p.line('241d29',8,84,136,201,120,185,50)
    p.line('b07344',1.7,84,132,197,117,183,50)
    star(p,80,70,9,'f8ffff')
    # Broad shoulders take the yoke. An overgrown beard hides the buckle.
    p.poly(INK,169,127,184,112,214,104,226,125,212,146,179,177,155,180,
           144,172,156,162)
    p.poly(INK,198,116,220,112,233,132,231,155,245,163,245,171,214,173,205,165,204,145,186,142)
    p.poly('4e3340',193,92,(206,68,234,74,246,98),239,111,228,115,
           225,134,194,141,170,128)
    p.poly('743435',183,114,202,93,230,102,220,124,195,132,177,125)
    p.line('ec8147',2,184,114,197,94,205,91)
    p.line('a65d39',3,199,143,210,148,231,143)
    p.line('80543c',2,147,168,162,161,171,168)
    profile(p,226,65,1.42,1,'curls',INK,'ffb961')
    p.poly('44232b',216,63,221,70,228,71,235,69,240,70,245,86,241,83,
           239,91,227,87,225,90,215,80)
    p.poly('a04730',226,79,237,73,241,85,235,82,235,88)
    p.line('e49356',1.2,234,72,238,71,242,84)
    p.poly('a8362b',208,79,216,76,225,85,237,90,228,96,210,90,197,87)
    p.line('4d302e',9,187,66,198,78,211,84,234,96,221,123)
    p.line('ee9a53',1.7,187,61,201,76,212,80,237,93)
    p.poly('241e2b',203,90,(185,85,173,103,186,118),206,128,229,114,
           245,102,236,92,218,105,209,106)
    p.poly('8b4035',185,99,196,91,204,97,199,107,214,116,207,124,188,114)
    p.poly('925138',213,108,235,92,242,92,247,100,231,110,220,117)
    p.line('fdad61',1.7,215,106,234,92,242,93)
    p.line('d49c58',2,211,104,219,118)
    p.oval('5c302e',240,96,8,7)
    for y in [90,94,98]:
        p.line('cd7942',1.3,240,y,245,y+1,246,y+4)
    # Child seated astride the load, feet kicking, mouth open in laughter.
    q = p.at(129,38)
    q.poly(INK,-7,-2,5,-3,11,10,16,17,28,18,37,8,40,12,35,25,19,28,5,25,-6,17)
    q.poly('bb382e',-9,-4,3,-8,12,0,14,15,4,21,-9,18,-14,14)
    q.poly('ed5c34',-3,-4,6,-3,11,12,4,15,-5,10)
    q.poly(INK,-8,16,2,12,15,22,26,30,34,26,36,30,29,39,23,39,9,33,-5,28)
    q.poly('8b4f3a',20,27,26,30,34,26,36,30,29,36)
    profile(q,0,-12,.92,1,'curls',INK,'ffe4a1',True)
    q.poly('cb6d41',1,-16,6,-15,8,-13,7,-11,3,-10,7,-7,3,-5,-1,-9)
    q.line(INK,1,2,-13,3,-14,5,-13)
    q.poly(INK,2,-10,8,-11,6,-7,4,-7)
    q.line(WAX,1.1,2,-10,7,-11)
    q.line('fc9e57',1,4,-6,7,-7)
    q.poly('e23f2a',-3,-6,7,-5,4,-1,-14,-1,(-40,3,-43,-15,-75,-6),
           (-52,-24,-32,-8,-20,-8))
    q.line('ff863e',1,-68,-10,(-45,-21,-28,-2,-11,-6))
    q.line(INK,5,4,3,18,3,29,-6)
    q.line('df5230',5,3,2,17,2,23,-2)
    q.oval('633331',30,-6,3)
    q.line('693832',1.8,30,-7,36,-8)
    for _ in range(97):
        p.oval('d1ffff',p.rng.uniform(-35,370),p.rng.uniform(-35,171),p.rng.uniform(.28,.88),a=157)
    p.oval('1b2031',193,174,80,3,a=153)
    for x,y in [(193,160),(117,162),(263,162),(94,153),(171,167),(102,88)]:
        star(p,x,y,3,'caffff')
    return p


def casting():
    """Young Marl leans into a two-handed pouring shank. The mould is open,
    with the trumpet of the speaking tube nearest the viewer.
    """
    p = paper(712,'291a2c')
    p.glow('902d14',149,54,177,124)
    p.glow('e04a18',195,138,143,96)
    for i in range(-90,445,57):
        p.poly('331f31',i-11,-90,i+10,-90,i+13,51,i+22,67,i+22,138,
               i-21,138,i-21,65,i-11,53,a=144)
        arch(p,'d9521e',3,i,78,14,11,111)
        p.box('fe892c',i-12,82,i+12,116)
        p.glow('e74811',i,93,26,31,.85)
        p.box('38212b',i-13,23,i+13,28)
    for i in range(-115,411,33):
        p.line('502432',3,i,80,i+32,116,i+32,80,i,116)
    p.box('391e2a',-96,78,420,83)
    p.line('5b2630',1.5,-95,70,416,70)
    for i,j,r in [(-22,48,39),(30,-3,23),(284,21,39),(344,89,44)]:
        wheel(p,i,j,r,7,'462232','663333','ed7133')
        for k in range(18):
            a = k*tau/18
            p.line('582334',r*.133,i+(r-1)*cos(a),j+(r-1)*sin(a),
                   i+(r+5)*cos(a),j+(r+5)*sin(a))
    for x,y,s in [(24,171,1.4),(310,172,1.28),(367,97,1.2)]:
        chain(p,x,-69,y,s)
    p.glow('ff7023',137,75,81,69,.64)
    p.box('2d1926',-95,127,418,310)
    sparks(p,142,99,83,109,157,'ffb54d',33)
    # The apron, the left shoulder and the hand on the end of the shank.
    p.poly(INK,42,193,54,147,62,93,65,73,(65,60,82,52,98,54),107,70,
           103,93,112,113,130,153,125,190)
    p.poly('472332',48,173,67,127,63,120,71,80,86,66,101,75,
           100,91,107,113,114,134,113,164)
    p.poly('76302c',82,110,92,74,105,64,104,98,123,143,101,139,91,122,65,151)
    p.line('e47335',1.5,104,85,106,104,120,140)
    p.line(INK,5,61,109,109,107)
    p.line('bf6435',1.3,66,109,109,106)
    p.box(GOLD,90,105,93,109)
    p.line('6c3430',4,64,107,55,135,42,147)
    # Younger silhouette under the same cap. Looking down at the lip.
    q = p.at(104,46,1.27)
    profile(q,0,0,1,1,'cap',INK,GOLD)
    q.poly('97362b',-3,0,0,1,5,2,3,6,1,7,-1,5)
    q.line('ffd06a',1.3,8,1,6,2,6,5,4,7)
    q.poly(INK,-10,0,-6,2,-3,7,-7,10,-12,7)
    p.poly('b53427',76,54,90,50,99,57,110,59,107,67,97,70,88,62)
    p.line('ff9b47',1.5,85,52,92,50,101,56,109,59)
    p.poly(INK,98,70,108,69,119,91,129,79,141,89,122,110,109,106)
    p.poly('8f3929',108,73,118,91,126,79,134,86,119,103,111,96)
    p.line('feb445',1.5,109,70,119,90,129,79)
    p.line('211823',7,46,79,173,88)
    p.line('be542b',1.4,48,76,166,84)
    p.line('eda343',1,105,86,157,90)
    p.poly(INK,86,61,75,56,64,60,55,77,52,93,58,101,69,102,86,88,84,79,77,77,72,82)
    p.poly('512431',82,60,69,65,61,82,70,85,76,74)
    p.line('bd542f',2,64,62,72,58,80,61)
    p.poly('873328',54,89,57,96,68,99,80,88,72,79,63,87)
    p.line('f07d35',1.1,61,99,69,99,78,90)
    for x,y in [(82,80),(132,83)]:
        p.poly('401e29',x-11,y+6,x-7,y-4,x-3,y-9,x+5,y-9,x+9,y-2,
               x+7,y+4,x+1,y+9,x-8,y+8)
        p.poly('99402b',x-8,y-3,x-4,y-8,x+4,y-8,x+9,y-2,x+6,y+1)
        for i in range(3):
            p.line('eb7535',1.3,x-4+4*i,y-8,x-1+4*i,y-3)
    # Slung crucible and its incandescent inner edge.
    chain(p,174,-76,28,1.14)
    p.line(INK,4,157,90,156,48,(158,22,181,15,192,48),204,81)
    p.line('c46132',1.3,159,83,158,50,(162,30,176,27,184,37))
    p.poly('351c26',150,49,207,77,186,111,170,111,145,94)
    p.poly('66242a',150,57,157,64,156,86,177,105,189,101,182,110,166,108,148,94)
    p.poly('b63e21',181,103,198,75,207,80,186,109)
    p.poly(INK,148,44,167,43,212,69,210,84,200,81,149,55)
    p.poly('ff6e16',150,47,168,46,209,70,209,81,201,74)
    p.poly(WAX,158,50,170,50,208,71,208,78)
    p.line('f39333',1.6,149,55,195,79)
    p.line(INK,4,147,87,163,92,186,101)
    p.oval(INK,159,88,11)
    p.oval('a54229',159,88,8,w=2)
    p.oval('ffb44c',159,88,3)
    p.glow('fa5615',197,75,33,26,.52)
    # Negative space between the mould halves widens into a bell.
    p.poly('4a2430',24,161,270,106,352,127,157,193,41,188)
    p.poly(INK,39,158,270,110,325,124,321,139,94,197,39,179)
    p.poly('843227',39,158,266,110,325,124,95,183)
    p.poly('512332',54,159,271,114,309,123,95,180)
    for i in range(6):
        x = 80+i*34
        y = 149-i*7
        p.line(INK,2,x,y,x+38,y+16)
        p.oval('fc9d45',x+5,y+3,1.5)
        p.oval('bc542b',x+32,y+13,1.3)
    p.poly('ff7318',66,151,(110,156,163,139,273,116),292,121,
           (191,147,117,153,108,178))
    p.poly('fff39b',70,152,(106,157,163,141,273,118),285,121,
           (180,148,119,151,106,173))
    p.glow('ff5210',160,148,88,17,.64)
    p.glow('ff8620',209,135,41,24)
    p.poly('ff8119',198,71,(214,72,216,99,214,125),220,137,199,140,(211,124,206,90,198,71))
    p.poly('fffeda',199,71,(214,72,211,103,212,121),215,135,204,137,(213,93,203,79,199,71))
    p.glow('ff6012',209,108,12,43,.87)
    sparks(p,210,135,16,34,46,'fff585',10)
    star(p,213,134,11)
    return p


def prism(p, x, y, dx, h, r, colours):
    """Carve a long salt crystal. Three planes meet at each shoulder."""
    a,b,c,d = colours
    u, v = x+dx,y-h
    i, j = u-dx*r/h,v+r
    k = min(2*r,h*.42)
    p.poly(a,x-r,y,i-r,j,u,v,i+r,j+3,x+r,y)
    p.poly(b,x-r,y,i-r,j,u,v,i+r*.15,j+k,x+r*.16,y)
    p.poly(c,u,v,i+r,j+3,i+r*.15,j+k)
    p.poly(d,u,v,i-r,j,i+r*.15,j+k)
    p.line(c,1,x-r,y,i-r,j,u,v)
    p.line(d,1,i+r*.15,j+k,x+r*.16,y)


def choir():
    """Vanishing arcades and the last rows of tiny amber lamps meet at
    the same point, leaving most of the height of the nave to the salt.
    """
    p = paper(243,'22223c')
    p.glow('4f5a9b',160,68,155,108)
    p.glow('b0b6bf',160,117,85,90)
    salt = ('524978','817db0','c4c7d8','fffbe5')
    pale = ('8d88ba','bebedd','e2fcf8','fffdf0')
    dusk = ('333157','4c497b','888ebc','d5d9ec')
    for k in range(22):
        i = p.rng.randint(103,218)
        prism(p,i,135,(i-160)*.24,p.rng.randint(23,86),p.rng.randint(4,12),pale)
    p.glow('ffffb3',160,121,47,55,.21)
    for r in [25,39,58,83,118,168]:
        floor = 115+int(r*.54)
        apex = 114-1.46*r
        for d in (-1,1):
            q = p.at(160,0,1,d)
            # Planes of a pointed vault, forked and shot through with light.
            q.poly('413867',0,apex,r*.55,apex+r*.3,r*1.08,apex+r*.62,
                   r*1.2,floor,r*.83,floor,r*.8,apex+r*.89,r*.43,apex+r*.4)
            q.poly('d3e4e8',0,apex,r*.55,apex+r*.34,r*.83,apex+r*.84,
                   r*.94,floor,r*.82,apex+r*.96)
            for u,c in [(1,'a0b5d5'),(.88,'fbfff6'),(.76,'b3d0e3')]:
                q.line(c,1.6 if r>50 else .9,0,apex+(.99-u)*r,
                       r*.45,apex+r*.4,r*u,apex+r,r*u,floor)
            prism(q,r,floor,-r*.14,2.21*r,r*.15,pale if r<64 else salt)
            prism(q,r*.82,floor,-r*.09,1.48*r,r*.08,pale)
            prism(q,r*1.05,floor,.25*r,1.73*r,r*.17,salt)
            prism(q,r*.94,floor,-.23*r,1.15*r,r*.08,salt)
            q.line('efffff',1,r*.81,floor,r*.71,apex+r*.87,0,apex+r*.2)
    for sign in (-1,1):
        q = p.at(160,0,1,sign)
        for i in range(35):
            x = q.rng.uniform(62,245)
            prism(q,x,187,q.rng.uniform(-23,27),q.rng.uniform(30,130),
                  q.rng.uniform(3,14),q.rng.choice([dusk,salt]))
    p.poly('302465',123,121,124,78,160,37,197,78,197,122,a=135)
    for s in (-1,1):
        q = p.at(160,0,1,s)
        for i in range(6):
            prism(q,7+5*i,126,-i*2,[41,69,48,43,50,34][i]+q.rng.randint(-7,4),4.5,salt)
        q.line('d5c9ef',1,0,42,29,72,33,122)
    p.glow('a2e0ef',160,70,66,97,.1)
    p.glow('ffefba',160,116,51,42,.18)
    for x in (51,92,115,160,190,209,257,271):
        v = p.rng.randrange(12,90)
        star(p,x,v, p.rng.randint(4,12),'fffaeb')
        p.glow('ddf8ff',x,v,14,k=.43)
    sparks(p,157,126,72,156,158,'f9fbff',17)
    p.poly('383353',-96,169,123,121,197,121,425,173,430,319,-96,319)
    p.poly('8c84a1',31,170,140,121,184,121,291,170)
    for y in (121,124,128,133,139,148,159,173):
        p.box('2c2b49',149-(y-117)*2.7,y,171+(y-117)*2.7,y+4)
        p.line('b6a9c5',1.2,152-(y-117)*2.7,y,168+(y-117)*2.7,y)
    p.glow('ffb565',159,123,76,39,.38)
    for row,count in [(0,6),(1,7),(2,8),(3,9)]:
        for d in (-1,1):
            for i in range(count):
                s = (.155+.048*row)*p.rng.uniform(.86,1.14)
                y = 133+row*9+i*.45
                x = 160+d*(5+row*3+i*(6+row*1.87)+p.rng.uniform(-1,1))
                q = p.at(x,y,s,-d)
                q.poly(INK,-14,2,-12,-34,(-9,-49,6,-49,12,-34),14,2)
                q.oval(INK,1,-50,8,9)
                v = p.rng.choice([-25,-30,-37,-48])
                q.line(INK,5,3,-39,13,v+2,19,v-7)
                q.line('db6c34',2,10,-36,13,-19)
                q.oval(GOLD,17,v,4,6)
                q.oval(WAX,17,v,2,4)
                q.glow('ff6d13',17,v,17,k=.69)
                q.glow('ffd44b',17,v,6,k=.9)
    for d in (-1,1):
        q = p.at(160,0,1,d)
        for i in range(17):
            x = 113+i*6
            prism(q,x,205,q.rng.uniform(-39,23),q.rng.uniform(31,115),q.rng.uniform(5,14),dusk)
    return p


def trumpet(q, cold=False):
    """A speaking tube built like the one in paint.speaking_tube. The wide
    rolled lip, scalloped gussets and double ferrule can be recognised even
    when the pipe is seen from the other side, under the earth.
    """
    if cold:
        shadow, old, mid, gold, edge, green = '26202c','432e33','715040','b78050','f9bf77','315558'
    else:
        shadow, old, mid, gold, edge, green = '332332','753931','bd6432','ffa333','ffed97','34736a'
    q.poly(shadow,-27,159,-27,36,(-27,11,-15,-1,6,-9),35,-26,40,31,
           (25,26,-1,20,-3,27),-5,159)
    q.poly(old,-25,157,-25,34,(-24,7,-4,1,8,-6),35,-24,31,18,
           (-7,17,-10,19,-10,38),-10,157)
    q.poly(mid,-23,159,-23,34,(-23,14,-13,5,2,0),5,9,
           (-12,17,-15,22,-15,37),-16,160)
    q.line(gold,2,-21,140,-21,29,(-20,7,3,2,12,-4))
    q.line(edge,1,-20,76,-20,33,(-19,12,-9,7,2,2))
    q.line(green,2,-9,80,-8,33,-6,24)
    for y in (33,41,71):
        q.poly(shadow,-31,y,-28,y-2,-6,y-2,-1,y,-1,y+6,-7,y+8,-25,y+8,-31,y+5)
        q.box(old,-29,y,-3,y+4)
        q.line(gold,1.8,-30,y,-10,y-1,-2,y)
        q.line(mid,1,-27,y+5,-10,y+6,-2,y+4)
        q.box(gold,-23,y,-18,y+4)
        q.box(edge,-22,y,-20,y+3)
        q.line(green,1.5,-12,y+3,-5,y+5)
        q.oval(shadow,-8,y+2,1.5)
    q.poly(shadow,-14,7,(-4,0,19,-14,32,-34),38,32,(9,20,2,22,-7,21))
    q.poly(mid,-14,7,(-1,-2,19,-12,30,-32),32,22,(10,12,1,22,-8,17))
    q.poly(gold,-6,4,(10,-5,22,-18,31,-30),29,-12,(14,-8,5,6,-6,9))
    q.poly(edge,-8,7,(5,1,20,-16,26,-16),14,-1,0,4)
    q.poly(old,-6,16,23,8,33,27,(21,19,0,20,-4,19))
    q.poly(green,3,16,18,13,11,16,28,21,15,20)
    for x,y in [(-10,6),(-5,4),(1,0)]:
        q.line(shadow,2,x,y,(x+6,y+3,x+8,19))
        q.line(gold,1,x+1,y,(x+7,y+3,x+9,18))
    q.oval(shadow,34,0,20,36)
    q.oval(mid,34,0,19,35)
    q.arc(gold,3.2,34,0,18,34,141,355)
    q.arc(edge,1.3,34,0,18,34,184,315)
    q.arc(gold,1.5,34,0,17.5,34.5,18,113)
    q.arc(green,1.5,34,0,18,34,118,160)
    q.oval(old,35,0,14.6,30)
    q.oval(shadow,34,-2,13.2,27)
    q.oval(INK,31,-4,10,21)
    q.arc(mid,1.4,34,1,13.5,28,17,140)
    q.arc(gold,1,36,2,11,26,47,100)
    for x,y in [(20,-16),(18,-8),(31,31),(14,11),(5,9),(-21,57),(-14,63),(-18,49)]:
        q.oval(green,x,y,1.4,1)
        q.oval(shadow,x+1,y-2,.8)
    if not cold:
        star(q,45,-26,6)


def chair():
    """No light in the lamp, the bell of the pipe or the immense grate.
    Blue shaft light finds only the empty seat and Marl's patched leather.
    """
    p = paper(684,'171923')
    p.glow('385a74',129,49,104,118)
    for x in [-9,25,61,266,309]:
        p.box('222233',x-7,-75,x+7,175)
        p.box('2f3444',x-5,-75,x-2,170)
        chain(p,x+13,-73,137,.99,'181a26')
    dead_sun(p,202,51,1.46)
    p.box('181924',-96,125,416,311)
    for x in range(-90,423,42):
        p.line('33313a',1,x,125,x+(x-130)*1.6,243)
    for y in [125,130,138,152,176,207]:
        p.line('30333d',1,-95,y,416,y)
    for x,w in [(70,53),(131,13),(152,4)]:
        p.poly('9ecded',x,-74,x+w,-74,x+w+49,147,x-26,147,a=24)
    p.glow('5689a4',108,149,99,27,.66)
    for _ in range(153):
        x, y = p.rng.gauss(105,37),p.rng.uniform(0,153)
        p.oval('abd1d4',x,y,p.rng.uniform(.2,.94),a=p.rng.randint(35,160))
    p.oval('11121c',133,163,93,10)
    # An old kitchen chair viewed a little from above, turned to the pipe.
    p.poly('1b1720',70,52,77,54,89,169,81,172)
    p.poly('201c27',125,59,132,58,136,153,130,153)
    p.line('87543e',2,131,59,135,151)
    p.line('da904d',.8,132,62,133,104)
    p.poly('301f29',87,114,170,105,165,115,88,127)
    p.line('34232a',6,106,119,106,157)
    p.line('2a1f27',7,162,111,156,172)
    p.line('8f5b44',1.6,161,119,155,170)
    p.line('281e29',5,89,145,158,146)
    p.line('6b4539',1.3,98,143,159,144)
    p.poly('3e292e',82,105,134,99,171,107,171,115,117,127,83,121)
    p.poly('986046',82,105,134,99,171,107,116,119)
    p.poly('ca8655',111,106,144,103,165,108,121,116)
    p.line('ffd48a',1.4,120,118,171,107)
    for x in [96,113,127]:
        p.line('6d4436',1,x,104,x+32,116-(x-85)*.21)
    p.line('2c1d2a',7,115,124,113,174)
    p.line('875240',2,118,126,116,170)
    p.line('c68554',1,119,126,118,153)
    p.poly('673e32',70,52,128,57,130,68,72,62)
    p.line('e59658',1.4,70,52,128,57)
    for x,y in [(73,51),(129,56)]:
        p.oval('392730',x,y,5)
        p.arc('efac68',1.5,x,y,4,4,210,332)
    # Leather hangs in front of the back rail, folding inward at the seat.
    p.poly('39222c',77,60, (79,49,91,50,105,54),122,56,124,63,117,74,
           118,92,127,108,104,114,87,109,83,97,79,101)
    p.poly('79352d',81,57,(86,50,106,55,119,57),116,65,112,77,
           115,93,121,106,106,109,99,99,98,111,84,107,88,96)
    p.poly('aa5130',81,57,89,53,109,55,120,58,113,67,106,64,98,77,97,66,92,63,
           88,80,85,61)
    p.line('f79851',1.4,81,55,90,52,118,56,123,59)
    p.line('b15534',1.5,112,83,117,97,123,106,113,108)
    p.line('301f2b',3.2,84,76,114,79,125,94,142,103,144,111)
    p.line('8b4034',1.2,86,74,115,77,127,93,144,102)
    p.line('532d31',3,83,75,73,83,64,125,56,137)
    p.line('bd5935',1.2,81,77,74,84,66,121,59,133)
    for x,y in [(99,93),(106,86)]:
        p.box('a66142',x,y,x+5,y+5)
        p.line('ffb266',1,x,y+5,x,y,x+5,y)
    lamp(p,46,149,1.51,0)
    trumpet(p.at(241,110,.77,-1),True)
    return p


def answer():
    """Repeat the seven stone sockets of the cold sun, now full of light.
    The seven small chambers overhead flare in the shaft above the crown.
    """
    p = paper(719,'23182a')
    p.glow('982917',160,143,168,145)
    for sign in (-1,1):
        q = p.at(160,0,1,sign)
        for i in range(17):
            y = i*12-36
            q.poly('2e1a2a',10,y,129,y-21,239,y-13,265,y+27,143,y-5,67,y+6,a=120)
            q.line('823024',1,19,y,95,y-11,180,y-6,a=127)
        for i in range(7):
            x = q.rng.uniform(87,225)
            q.poly('221927',x,210,x+19,53,x+23,12,x+40,123,x+54,210)
            q.line('7c3122',1,x,209,x+19,53)
        chain(q,132,-73,193,1.26,'371c2a')
    p.glow('ff4713',160,146,105,74,.87)
    q = p.at(160,141)
    for i in range(75):
        t = tau*i/75
        r = q.rng.uniform(54,98)
        d = .018 if i%3 else .05
        q.poly('ff931f',37*cos(t-d),37*sin(t-d),r*cos(t+.12),r*sin(t+.12),
               40*cos(t+d),40*sin(t+d),a=q.rng.randrange(75,191))
    for j in range(7):
        t = tau*j/7-pi/2
        for d in (-1,1):
            q.line('f47519',1.5,52*cos(t+.28*d),52*sin(t+.28*d),
                   73*cos(t+.29*d),73*sin(t+.29*d),91*cos(t+.4*d),91*sin(t+.4*d))
    for i in range(21):
        t = i*tau/21
        u,v = cos(t),sin(t)
        r = q.rng.randrange(55,83)
        q.poly('ffae1f',46*u-8*v,46*v+8*u,
               (r*u-13*v,r*v+13*u,r*u+17*v,r*v-17*u),
               (r*u+9*v,r*v-9*u,46*u,46*v),a=151)
        q.line('ffe57b',1.2,46*u-5*v,46*v+5*u,
               (r*u-10*v,r*v+10*u,r*u+14*v,r*v-14*u),a=156)
    q.oval('9b2b21',0,0,48)
    stone_ring(q,0,0,42,42,6,35,['b84a21','ff801a','fdbf37'],'ffc044',0,360)
    q.oval('fa8716',0,0,40)
    q.oval(WAX,0,0,40,w=1.5)
    q.oval(WAX,0,0,32,w=1)
    for j in range(7):
        t = tau*j/7-pi/2
        u,v = cos(t),sin(t)
        q.poly('a12d20',17*u-3*v,17*v+3*u,29*u-6*v,29*v+6*u,41*u,41*v,
               29*u+6*v,29*v-6*u,17*u+3*v,17*v-3*u)
        q.oval('fffeb6',29*u,29*v,3.5)
        q.glow('ffcb22',29*u,29*v,8,k=.74)
    q.oval(GOLD,0,0,23)
    q.oval('ffffe7',0,0,20)
    q.glow('ffde51',0,0,25,k=.65)
    q.glow('ff9011',0,0,59,k=.3)
    q.glow('fff3ab',0,0,113,2,.9)
    q.glow('ffbb21',0,0,3,127,.88)
    p.line('ffe563',1.3,160,100,160,-41)
    strata(p,160,20,11,True)
    sparks(p,160,171,97,151,318,'ffc338',11)
    for x,y in [(87,106),(222,99),(232,124),(106,45),(52,162),(205,61)]:
        star(p,x,y,4)
        p.glow('ffc447',x,y,6,k=.48)
    for i in range(-95,417,7):
        y = 191-abs(i-160)*.29+p.rng.randint(-6,7)
        p.poly(INK,i-5,312,i,y,i+9,y-4,i+23,312)
        p.line(COPPER,1,i,y,i+9,y-4)
    return p


def sky(p, x, y):
    """Pearl clouds at sunrise with a lower bank of pink vapour."""
    p.glow('ff9451',x,y,297,86,.61)
    p.glow('ffe18b',x,y,118,76,.33)
    for _ in range(31):
        i, j = p.rng.uniform(-87,416),p.rng.uniform(-22,y+39)
        w = p.rng.uniform(11,79)
        p.poly('ffe5ae',i-w,j,i-w*.31,j-3,(i,j-9,i+6,j-4),i+w,j-2,
               i+w*.32,j+1,a=p.rng.randrange(56,135))
    p.oval('ffffc2',x,y,17)
    p.glow('ffedaf',x,y,31,k=.41)
    for i in range(3):
        pts = []
        for u in range(-104,424,12):
            v = y+17+i*13+8*sin(.043*u+i)+p.rng.uniform(-4,4)
            pts += [u,v]
        p.poly(['d38374','9e6471','625375'][i],*pts,421,240,-104,240)
        p.line('ffeeae',1,*pts,a=154)
    p.glow('ffb051',x,y,117,63,.37)


def cottage(q, wall, opened):
    """A timber gable, snow curling over the eaves. Drawn from the street,
    the front wall turns away from the viewer towards the bell tower.
    """
    q.poly('372a3b',-37,-91,-29,-94,-28,-127,-17,-127,-18,-67,-38,-71)
    q.box('ffedc0',-32,-129,-14,-125)
    q.poly(wall,-50,15,-47,-68,18,-74,58,-55,58,0,14,12)
    q.poly('372633',-44,-63,17,-111,59,-55,15,-73)
    q.poly('aa5b44',14,-75,58,-59,58,0,14,12)
    q.poly('7d3e3a',15,-68,58,-50,58,-44,16,-53)
    for j in (-50,-19):
        q.poly('332839',-35,j-7,-14,j-8,-15,j+10,-35,j+11)
        q.box('ffac58',-32,j-5,-18,j+7)
        q.line('5b393a',1.7,-33,j,-17,j)
        q.line('6b3839',1.7,-25,j-7,-25,j+8)
        q.line('f1d5ac',2,-37,j+11,-13,j+10)
    for y in range(-52,10,9):
        q.line('592f32',1,15,y,58,y*.81-9,a=121)
    q.poly('3c2630',13,-69,20,-67,20,11,13,14)
    q.poly('281e2c',26,10,26,-36,46,-30,46,4)
    q.poly('ffa04d',29,8,29,-32,44,-28,44,4)
    if opened:
        q.poly('56313a',44,4,44,-29,55,-33,54,0)
        q.line('ec904e',1,54,-33,54,-3)
        q.oval(GOLD,51,-14,1)
        q.glow('ff7a23',36,-7,13,17,.5)
    else:
        q.poly('582c33',29,8,29,-30,44,-26,44,4)
        q.oval(GOLD,40,-12,1)
    # Left pitch and right pitch carry drifts of different thickness.
    q.poly('3f3141',-60,-66,-19,-113,17,-119,67,-50,10,-64)
    q.poly('76657d',-61,-70,-17,-116,19,-122,13,-73)
    q.poly('eed6bb',-63,-76,-22,-120,19,-124,68,-58,64,-54,16,-111,9,-75)
    q.poly('ffedbd',-63,-79,(-54,-90,-24,-82,11,-86),15,-75,
           (1,-71,-21,-77,-42,-73),-63,-71)
    q.line('fffbc7',2.4,19,-123,67,-60)
    q.line('523441',2.5,13,-74,18,-116)
    for x,y,h in [(-41,-72,11),(-34,-72,6),(-8,-74,8),(6,-75,13),
                  (30,-94,7),(57,-64,12),(60,-63,6)]:
        q.poly('d8e3e2',x-1.6,y,x+1.5,y,x,y+h)
        q.oval('fffdbd',x,y+h+4,1,1.6)
        if h > 9:
            q.line('faf6df',1,x,y+h+10,x,y+h+13)
            star(q,x,y+h+14,3)


def neighbour(p, x, y, s, d, c, pose):
    """Bareheaded villagers peering down at the steam in their nightclothes."""
    q = p.at(x,y,s,d)
    q.poly(COAL,-9,-23,8,-26,11,-5,18,-2,18,0,4,0,0,-14,-4,-5,1,-2,
           1,1,-12,1,-13,-6)
    q.poly(c,-18,-13,-14,-26,-13,-48,(-9,-60,4,-59,10,-53),12,-38,17,-15,
           7,-13,1,-19,0,-13)
    q.poly('302539',-18,-13,-13,-47,-5,-53,-3,-36,-7,-18,4,-24,1,-14,a=155)
    q.line('e58d57',1.25,10,-53,13,-37,17,-16)
    q.line('4f2834',2,-11,-33,13,-35)
    q.line(COAL,6,3,-51,7,-33,13,-25)
    q.oval('96533e',13,-24,3)
    # Cap tip and nose point into the pool of light.
    bent = pose in ('reach', 'kneel')
    h = q.at(11 if bent else 8,-56,.94)
    h.poly('492f38',-8,-5,3,-7,9,-2,9,8,8,6,4,8,-3,6,-9,3)
    h.poly('bd673e',5,0,8,3,8,7,3,7,-2,4)
    h.line('ffad5d',1,8,4,8,7,4,8)
    h.poly(COAL,-9,2,-11,-6,-6,-12,2,-12,9,-6,11,3,2,-1,-4,3)
    h.line('f8a453',1,-6,-12,2,-12,9,-6,11,2)
    q.poly('b64a34',-7,-54,2,-50,11,-50,10,-44,-5,-48,-15,-45)
    if bent:
        q.line('593040',5,5,-46,18,-38,26,-17)
        q.line('da8757',1.5,6,-47,20,-39,28,-17)
        q.oval('cb703b',26,-15,3,4)
    if pose == 'child':
        q.poly('c5472c',-5,-57,-7,-63,1,-71,10,-68,20,-58,14,-56,1,-61)
        q.oval('f68b46',-6,-67,3.6)
        q.line('f18946',2,-7,-60,4,-63,17,-57)
        q.line('783225',4,-7,-43,-18,-32,-22,-38)
    elif pose == 'shawl':
        q.poly('742f38',-18,-55,-16,-59,-6,-63,2,-60,-6,-52,-8,-29,-12,-22)
        q.poly('b57054',-13,-52,-5,-58,4,-55,-1,-47,-7,-20,0,-16,-3,-7,
               -20,-9,-16,-19,-19,-30)
        q.oval('d4a289',1,-63,5,5)
        q.line('fdd095',1.2,3,-69,12,-67,17,-60)
        q.line('4f2c34',4,-2,-43,6,-30,15,-27)
    elif pose == 'kneel':
        q.line('583247',6,-5,-45,-15,-32,-9,-24)
        q.oval('dc7943',-9,-23,3)
        q.poly('634454',-11,-34,-24,-9,-2,-9,0,-17)


def thaw():
    """From an open doorway to the opposite doorstep across a wet street.
    Where people first touch the ground, the snow is already splitting.
    """
    p = paper(555,'565479')
    sky(p,178,29)
    p.glow('ffaf6d',161,84,76,36,.37)
    village(p,171,93,1.77,True)
    p.poly('b89498',-96,106,120,92,191,90,420,115,420,310,-96,310)
    p.poly('bf8b7c',21,167,148,95,173,93,312,190)
    for i in range(176):
        y = p.rng.uniform(97,188)
        x = p.rng.gauss(162,12+(y-92)*1.15)
        w = (y-92)*p.rng.uniform(.07,.42)
        p.poly('865565',x-w,y,x-.3*w,y-w*.1,x+w,y,x+w*.6,y+w*.12,a=p.rng.randrange(57,133))
    for z in (-1,1):
        q = p.at(159,0,1,z)
        for x,y,s in [(52,105,.35),(75,117,.55),(114,134,.94),(193,165,1.46)]:
            cottage(q.at(x,y,s,-1), '5e3946' if z==1 else '403348', True)
        for i in range(46):
            x = p.rng.uniform(48,241)
            y = 99+x*.37+p.rng.uniform(-1,15)
            q.oval('81708c',x,y+6,22,5)
            q.oval('cfbdbe',x,y,17,4)
            q.oval('fee4b9',x-4,y-2,14,3)
    p.glow('ffb05c',162,102,77,56,.29)
    for x,y,s,d,c,pose in [(127,111,.38,1,'814c4b','stand'), (202,118,.45,-1,'954436','stand'),
                           (100,125,.56,1,'373043','stand'), (272,142,.78,-1,'664258','shawl'),
                           (45,156,.87,1,'703338','stand'), (219,154,.77,-1,'55445b','kneel'),
                           (236,157,.52,-1,'984033','child'), (86,167,1.08,1,'543448','reach')]:
        p.poly('3f354e',x-8*s,y,x+11*s,y,x+(.32*x-66),y+s*27,x-.3*(160-x),y+s*21,a=170)
        neighbour(p,x,y,s,d,c,pose)
    for x,y,w in [(112,161,33),(178,143,18),(138,122,18),(195,164,27),(95,180,37)]:
        p.oval('6b4750',x,y,w,w*.124)
        p.oval('ce8455',x,y-1,w*.86,w*.08)
        p.line(WAX,1.4,x-w*.67,y,x+w*.45,y-1)
        p.glow('ff9731',x,y,w,w*.43,.54)
    for x,y,h in [(121,165,46),(148,139,29),(182,147,62),(201,165,41),(52,155,34),
                  (284,155,45),(163,110,30)]:
        p.poly('fff0d3',x-11,y,(x+13,y-h*.36,x-23,y-h*.46,x+8,y-h),
               (x-5,y-h*.42,x+23,y-h*.43,x+4,y),a=103)
        p.line('ffecd7',1.6,x-4,y,(x+14,y-h*.61,x-24,y-h*.4,x+10,y-h),a=156)
        p.glow('ffdbb1',x,y-h*.4,13,h*.42,.26)
    for x,y in [(164,136),(140,168),(49,131),(203,150),(293,152)]:
        star(p,x,y,3.4,'ffffc0')
    return p


def wick(q):
    """The neck fans out into three tongues of fire. An attentive gold eye
    looks back into the throat of the bell, the toes clasping the lip.
    """
    # The tip of the tail curls free of the brass.
    q.poly(INK,6,-24,(-39,-10,-55,-19,-59,1),(-62,13,-47,19,-43,10),
           (-46,25,-76,16,-66,-7),(-59,-22,-36,-14,-18,-30),(-9,-37,0,-37,6,-24))
    q.line('4c3e52',1.6,-63,5,(-71,-16,-37,-14,-18,-26))
    q.line('e97538',1,-63,10,(-56,20,-46,18,-44,13))
    # Far limbs are visible through the triangular spaces under the belly.
    q.poly('302333',6,-29,1,-19,6,-9,3,-3,-1,-6,-6,-22,-3,-32)
    q.poly('432436',24,-34,38,-35,49,-28,50,-22,46,-25,36,-29,30,-27)
    q.poly('191926',-27,-20,(-16,-41,3,-35,14,-41),(23,-44,32,-46,41,-43),
           53,-41,52,-36,41,-33,31,-33,21,-31,(4,-24,-12,-22,-27,-20))
    q.poly('4a3d50',-22,-25,(-8,-39,4,-31,15,-40),(12,-31,0,-30,-22,-25))
    q.line('a96a52',1.3,-22,-27,(-9,-37,1,-33,14,-41),23,-43)
    q.line('ac5434',1.7,-22,-21,(5,-23,14,-29,27,-32))
    # A spray of hot gills, each bending in a different current of air.
    q.glow('fe6518',27,-49,15,k=.72)
    for x,y,u,v in [(24,-43,1,-59),(28,-44,18,-73),(33,-43,34,-68)]:
        q.poly('dc341b',x-3,y+1,(x-13,y-12,u+4,v+10,u,v),
               (u+7,v+8,x+6,y-16,x+3,y))
        q.poly('ff9116',x-2,y,(x-9,y-11,u+4,v+11,u+1,v+5),
               (x-2,y-13,x+5,y-10,x+2,y))
        q.poly('fff8a3',x-2,y,(x-3,y-5,x-3,y-10), (x+4,y-7,x+2,y))
        q.glow('ffad1b',x,y-3,6,k=.5)
    # Low rounded snout and warmer skin under the jaw.
    q.poly('b45d33',32,-39,49,-43,62,-37,60,-32,54,-31,43,-32,36,-35)
    q.poly(INK,25,-33,(24,-40,30,-48,39,-49),(45,-52,51,-48,54,-44),
           (60,-42,66,-40,63,-36),(59,-33,47,-35,41,-35),39,-33)
    q.line('5e4a50',1.7,33,-46,41,-48,49,-47,57,-42,61,-41)
    q.line('ef9958',1.1,44,-33,54,-32,60,-33)
    q.oval('bd6433',59,-39,1)
    q.oval('724235',47,-43,5.6)
    q.oval('ffbe51',47,-43,4.5)
    q.oval('fff9a8',47,-44,3.5,3)
    q.oval(INK,47.5,-41.7,2.3,3.1)
    q.oval('fffee0',47,-44,1)
    # Back knee points forward, front elbow back, as on the live animal.
    q.poly(INK,-11,-30,(1,-35,7,-29,6,-23),-5,-13,-4,-6,-10,-4,-13,-15,-12,-20,
           -5,-25,-13,-25)
    q.line('554054',1.5,-10,-31,0,-30,4,-26)
    q.poly(INK,24,-39,27,-34,21,-30,27,-22,23,-19,14,-27,14,-32)
    q.line('504055',1.1,21,-37,16,-31,21,-28)
    for x,y in [(-7,-6),(25,-22)]:
        for i in range(3):
            q.line(INK,1.7,x,y,x+3*i-2,y+2,x+4*i-3,y+5-i)
            q.oval(INK,x+4*i-3,y+5-i,1)
    # Irregular, alternating flank spots recall the dark egg.
    for x,y,r in [(-61,8,.8),(-62,-4,1),(-55,-12,1.4),(-45,-14,1.4),
                  (-38,-19,1.85),(-27,-22,1.9),(-20,-27,2),(-11,-29,2.7),
                  (-2,-26,1.9),(5,-34,2.8),(10,-30,1.5),(16,-37,2.2),(31,-41,1.5)]:
        q.oval('ed5724',x,y,r*1.33,r)
        q.oval('ffbf35',x+.4,y-.1,r*.81)
        q.glow('ff6a15',x,y,r*2,k=.3)


def morning():
    """Morning on the hill. Fragments of old snow still shelter the first
    green blades and the low sun picks a rim out of the weathered tube.
    """
    p = paper(732,'675778')
    sky(p,79,44)
    for i in range(3):
        pts = []
        for x in range(-115,443,9):
            y = 95+13*i+11*sin(.024*x+i*.8)+p.rng.uniform(-2,1)
            pts += [x,y]
            if i != 1:
                h = p.rng.uniform(3,13)
                p.poly('63546a',x-3,y+1,x,y-h,x+4,y+2)
        p.poly(['90616b','665368','394256'][i],*pts,435,310,-115,310)
        p.line('ffda94',1.6,*pts)
        if i == 0:
            village(p,73,105,.56,True)
    p.glow('ff9d42',87,88,98,52,.29)
    p.poly('223343',-100,184,(42,150,190,179,241,137),(296,109,380,100,422,88),
           430,314,-100,314)
    for i in range(420):
        x = p.rng.uniform(-49,422)
        y = 166-.23*(x-80)+p.rng.uniform(-1,37)
        h = p.rng.uniform(4,19)
        leaf(p,x,y,x+p.rng.uniform(-12,14),y-h,h*.13,
             p.rng.choice(['48533e','364636','8a8a39','55632d','ad8c3b']))
    p.glow('ffbc54',165,105,109,65,.45)
    trumpet(p.at(154,113,1.10))
    wick(p.at(154,113,1.10))
    for i in range(16):
        x = p.rng.uniform(-19,397)
        y = 174-.12*(x-100)+p.rng.uniform(-4,39)
        p.poly('a8968a',x-29,y,(x-13,y-9,x+3,y+2,x+19,y-7),x+24,y+5,x-26,y+6)
        p.line('ffda92',1.5,x-29,y,(x-13,y-9,x+3,y+2,x+19,y-7))
    for i in range(322):
        x = p.rng.uniform(-86,416)
        y = 205-.13*(x-105)+p.rng.uniform(-16,26)
        r = p.rng.uniform(12,42)
        c = p.rng.choice(['222c31','25362f','394634','28263a','53623d'])
        u = x+p.rng.uniform(-16,22)
        leaf(p,x,y,u,y-r,r*.095,c,'79803e' if i%6 == 0 else None)
        if i%11 == 0:
            p.oval('fddd7a',u,y-r,1.4,2)
            p.glow('ffad35',u,y-r,4,k=.51)
    for i,j,h in [(23,174,65),(36,182,47),(254,182,63),(267,165,49),(302,167,89),(291,150,37)]:
        p.line('363532',1.2,i,j,(i+4,j-.74*h,i+12,j-h))
        for k in range(6):
            u, v = i+12-k,j-h+k*3
            leaf(p,u,v,u+6*(-1)**k,v-6,1.7,'9d6631','f8ba50')
        p.glow('ffbf5e',i+10,j-h,6,k=.45)
    for x,y in [(85,142),(126,162),(242,84),(317,124),(261,117),(72,121)]:
        star(p,x,y,3.2,'ffffd5')
    return p


PAINTINGS = (underneath, shift, damp, down, cinders, train, nursery, pumps, tam,
             casting, choir, chair, answer, thaw, morning)


def main():
    """Build one covering plate at a time. Seeds are fixed by story order."""
    pack = PackUi()
    for seed, (name, draw) in enumerate(zip(PATHS, PAINTINGS, strict=True), 1):
        print(name, flush=True)
        pack.plate(name, finish(draw(), name), seed=seed)
    print(pack.write(DATA/'cards'), 'bytes in data/cards')


if __name__ == '__main__':
    main()
