"""Draw the five horizons and the cover from geometry at native pixel resolution."""

from math import cos, sin, pi, exp, hypot
import random
from PIL import Image, ImageDraw

W = 464
INK = '#101020'
R = random.Random()
pick = R.choice
rand = R.randint
roll = R.random


def rgb(s):
    """Translate the painter's six-digit notation for component arithmetic."""
    return tuple(bytes.fromhex(s[1:])) if isinstance(s, str) else s


def mix(a, b, t):
    """Interpolate two ink colors, clamping outside the transition."""
    t = min(1, max(0, t))
    return tuple(round(x + (y-x)*t) for x, y in zip(rgb(a), rgb(b)))


def canvas(w, h):
    """Start a new plate, retaining a single drawing context through its layers."""
    global art, d
    art = Image.new('RGB', (w, h))
    d = ImageDraw.Draw(art)


def poly(c, *p):
    """Fill the closed contour given by the artist's pairs of coordinates."""
    d.polygon(p, c)


def line(c, *p, w=1):
    """Lay a connected stroke on the current layer."""
    d.line(p, c, w)


def oval(x, y, a, b, c):
    """Put a filled ellipse at a center with separate x and y radii."""
    d.ellipse((x-a, y-b, x+a, y+b), c)


def sky(w, h, top, mid, base, sx, sy, radius, sun, glow, moon=False):
    """Wash the paper with a passing band of sunlight and a particulate corona."""
    for y in range(h):
        for x in range(w):
            r = hypot(x-sx, y-sy)
            c = mix(top, mid, y/95) if y < 95 else mix(mid, base, (y-95)/70)
            c = mix(c, glow, .65*exp(-max(0, r-radius)/32))
            if r < radius:
                c = mix(sun, glow, ((y-sy)/radius+1)*.20)
                if moon and roll() < .1:
                    c = mix(c, mid, .09)
            # Small, correlated flecks survive quantization into twelve bits.
            speck = rand(-4, 4)
            art.putpixel((x, y), tuple(max(0, min(255, a+speck)) for a in c))
    for _ in range(w//5):
        x, y = rand(0,w), rand(8,117)
        bright = pick([base, mid, top])
        c = mix(art.getpixel((min(w-1,x), y)), bright, .30)
        a = rand(4, 48)
        line(c, x-a, y, x+a, y)
        if roll() < .45:
            for _ in range(rand(3, 7)):
                oval(x+rand(-a//2,a//2), y-1, rand(2, a//2), rand(0, 2), c)
    if moon:
        for _ in range(150):
            x, y = rand(0, w), rand(0, 105)
            if hypot(x-sx, y-sy) > radius+6:
                d.point((x,y), mix(mid, sun, roll()))


def pine(x, y, h, c):
    """Little firs break up the silhouette of each ridge."""
    line(c, x, y, x, y-h)
    for j in range(2, h, 2):
        a = j//4
        line(c, x-rand(0,a), y-h+j, x, y-h+j-2, x+rand(0,a), y-h+j)


def mountain(y, amp, freq, c, snow, trees=0):
    """Ridged noise, broken shaded faces and occasional snow fields along a horizon."""
    phase = roll()*7
    ys = []
    jitter = 0
    for x in range(W):
        jitter = max(-4, min(4, jitter+rand(-1, 1)))
        a = x*freq+phase
        h = sin(a)+.56*sin(2.1*a+phase)+.29*cos(4.6*a)+.17*sin(10*a)
        y0 = int(y - amp*h*.64+jitter)
        ys.append(y0)
        line(c, x,y0,x,195)
        if trees and rand(0,2) == 1:
            pine(x,y0+2,rand(3,trees),c)
    for x in range(2,W-2):
        if ys[x-2] >= ys[x] <= ys[x+2] and rand(0,2):
            for i in range(rand(2,8)):
                a, b = x+rand(0, 6), ys[x]+i
                t = rand(2,16)
                poly(snow, a,b, a-t,b+t*rand(1,3), a-2,b+rand(3,14), a+2,b+2)
    return ys


def mist(y, height, c, strength):
    """Diffuse valley ink in a strip without washing the next, nearer ridge."""
    for j in range(height):
        for i in range(art.width):
            k = j+int(2*sin(i/30.)+2*cos(i/12.))+rand(-1,1)
            p = (i,y+j)
            art.putpixel(p, mix(art.getpixel(p), c, k*strength/height))


def pagoda(x, y, floors, span, dark, light, lit):
    """Stack swept eaves around a spire with timber ribs and lantern windows."""
    h = max(5, int(span*.46))
    for i in range(floors):
        a = int(span*(1-i*.10))
        b = a*3//5
        d.rectangle((x-b,y-h,x+b,y), dark)
        if lit:
            for j in range(x-b+2,x+b,4):
                if rand(0,2):
                    d.rectangle((j,y-h+4,j+1,y-2), lit)
        line(light, x-b,y-2,x+b,y-2)
        y -= h
        poly(dark,x-a,y-2,x-a+4,y,x-b,y-1,x,y-h+1,x+b,y-1,x+a-4,y,x+a,y-2,
             x+a-2,y+2,x,y+3,x-a+3,y+2)
        line(light,x-a,y-3,x-a+3,y-1,x-b,y-2,x,y-h)
    line(dark,x,y,x,y-2*h)
    for j in range(h+1,2*h,3):
        line(dark,x-1,y-j,x+1,y-j)


def shrine(x, y, h, c, lit, rope=True):
    """A torii, its inset plaque, twisted straw ropes and folded paper strips."""
    a = h//3
    top = y-h
    b = max(2,h//20)
    for s in [-1,1]:
        u = x+s*a*3//4
        v = x+s*a*4//5
        poly(c,u-b,top,u+b,top,v+b,y,v-b,y)
        line(lit,u-b,top,u-b,top+18,v-b,y)
        d.rectangle((v-b-2,y-11,v+b+2,y),c)
        line(lit,v-b-1,y-11,v+b+1,y-11)
    d.rectangle((x-a-3,top+h//6,x+a+3,top+h//6+b),c)
    d.rectangle((x-b,top,x+b,top+h//6),c)
    poly(c,x-a*2,top-b*2,x-a,top-b//2,x,top,x+a,top-b//2,x+a*2,top-b*2,
         x+a*2-b,top+b,x,top+b*2,x-a*2+b,top+b)
    line(lit,x-a*2,top-b*2,x-a,top-b//2,x,top,x+a,top-b//2,x+a*2,top-b*2)
    d.rectangle((x-a-2,top+2*b,x+a+2,top+2*b+1),c)
    if rope:
        for i in range(-a,a+1):
            j = top+h//6+b+int(11*(1-(i/a)**2))
            d.point((x+i,j),c)
            if i % 8 == 0:
                line(c,x+i,j,x+i-1,j+3,x+i+1,j+3,x+i-1,j+7)


def bough(x, y, angle, length, width, c, shades, depth):
    """Taper a gnarled branch into two unequal forks ending in maple clusters."""
    px, py = x, y
    for i in range(4):
        angle += (roll()-.5)*.65
        x += length*cos(angle)/4
        y += length*sin(angle)/4
        r = max(1, width*(1-i*.14))
        a, b = r*sin(angle), -r*cos(angle)
        poly(c,px+a,py+b,px-a,py-b,x-a*.95,y-b*.95,x+a*.95,y+b*.95)
        if width > 3:
            line(shades[0],px+a,py+b,x+a,y+b)
        if i == 1 and depth:
            bough(x,y,angle+pick([-.9,.85]),length*.63,width*.46,c,shades,depth-1)
        px, py = x,y
    if depth:
        bough(x,y,angle-.42,length*.79,width*.6,c,shades,depth-1)
        bough(x,y,angle+.63,length*.46,width*.47,c,shades,depth-1)
    else:
        for j in range(36):
            xx, yy = int(x)+rand(-12,12),int(y)+rand(-6,6)
            k = pick(shades) if j > 8 else shades[0]
            a = rand(1,6) if j < 14 else rand(0,1)
            oval(xx,yy,a,a//2,k)


def lantern(x, y, roof, size, ink, glow):
    """Hang a warm, ribbed paper lamp from the roof line."""
    line(ink,x,roof,x,y+size+6)
    oval(x,y,size-1,size+1,ink)
    oval(x,y,size-2,size,glow)
    for off in range(-size+3,size,3):
        line(mix(glow,ink,.33), x-size+2,y+off,x+size-2,y+off)
    line('#fff7c0',x-1,y-size+2,x-1,y+size-2)


def shore(c, lit):
    """A ragged rank of bank grasses divides distant land from flooded ground."""
    for x in range(W):
        y = 172+round(2*sin(x/19)+cos(x/7))+rand(-2,2)
        line(c,x,y,x,191)
        if roll() < .34:
            a = rand(1,6)
            line(pick([c,c,lit]),x,y+1,x-a,y-rand(2,13))
    for i in range(70):
        x,y=rand(0,W),rand(174,179)
        line(lit,x,y,x+rand(1,12),y)


def horizon(stage):
    """Paint from far to near, leaving the last few rows as the waterline."""
    R.seed(610+stage)
    canvas(W,192)
    if stage == 0:
        sky(W,192,'#b5494a','#ffbf83','#ffdea3',248,77,42,'#fffccd','#ffe28f')
        mountain(109,45,.033,'#c46358','#e38260')
        pagoda(169,139,5,23,'#9d4751','#e58067',None)
        mist(101,42,'#ffd69b',.82)
        mountain(150,19,.028,'#94414a','#9b464e',12)
        shrine(293,168,69,'#733344','#ffab70')
        mist(136,32,'#f68869',.88)
        mountain(174,9,.054,'#743447','#793343',8)
        bough(15,193,-1.26,105,17,INK,['#571932','#a52132','#df282d','#f24734'],4)
        bough(456,191,-1.99,94,17,INK,['#521831','#92192d','#da2626','#f85a27'],4)
        shore('#54283b','#a44246')
    if stage == 1:
        sky(W,192,'#101735','#43729f','#f0bccc',194,67,31,'#ffffeb','#a1d7ea',True)
        mountain(115,59,.036,'#3d5683','#719fc5')
        mist(98,47,'#a8dbe8',.74)
        mountain(144,29,.023,'#334873','#466593',16)
        mist(128,39,'#a2cadf',.8)
        for layer in range(2):
            for _ in range(27):
                x = rand(-10, W+10)
                if layer == 1 and 110 < x < 355:
                    continue
                lean = rand(-43,43)
                c,l = [('#3d5677','#607e9e'),('#192039','#417397')][layer]
                a = 2+layer*2
                line(c,x,189,x+lean,-5,w=a*2)
                line(l,x-a,189,x+lean-a,-5)
                for y in range(rand(0,34),175,35):
                    u=x+lean*(189-y)//194
                    line(c,u-a-1,y,u+a+1,y)
                    line(l,u-a,y+1,u+a,y+1)
                    if rand(0,2)==0:
                        for i in range(5):
                            v=u+rand(-21,21)
                            poly(c,u,y,v,y-14,v+rand(-9,9),y-rand(6,21))
            if layer == 0:
                mist(86,81,'#a7c7dd',.86)
        shrine(291,167,90,'#1d2649','#739ec4')
        for x in (125,153,322,361):
            lantern(x,rand(85,141),0,6,INK,'#ff8822')
        shore('#223152','#547295')
    if stage == 2:
        sky(W,192,'#462941','#f96440','#ffd181',284,79,27,'#fff8b3','#ff983c')
        mountain(120,38,.024,'#943745','#b64341')
        for i in range(27):
            pagoda(rand(0,W),158,rand(1,4),rand(13,20),'#7d3244','#c5634e','#ffac52')
        pagoda(172,144,6,34,'#54233b','#e37b55','#ffc658')
        mist(95,61,'#ff9753',.68)
        for x in (35,96,346,395):
            pagoda(x,171,rand(3,5),42,'#451e36','#ed5d36','#ff993b')
        for y0 in (24,45):
            for x in range(W):
                y=y0+round(15*cos((x-197)/67))
                d.point((x,y),INK)
                if (x+y0*7)%37 == 0:
                    lantern(x,y+9,y,5,INK,'#ff7d25')
        mist(130,46,'#ff7238',.7)
        shore('#411936','#a3362c')
    if stage == 3:
        sky(W,192,'#193b5a','#63c5bb','#b4eed8',205,64,35,'#fffbd4','#baf4ce')
        mountain(89,49,.04,'#46878e','#629b98')
        mist(68,41,'#a4e3cc',.9)
        mountain(120,26,.052,'#236476','#326b7d',12)
        for x, y, a in [(148,77,22),(177,104,12),(258,94,23),(310,63,25),(339,91,17)]:
            for i in range(-a,a+1):
                j = int(y+3*sin(i/9)+rand(-3,3))
                line('#205269',x+i,j,x+i,186)
                if abs(i) < a-6:
                    line(pick(['#94dbd6','#84caca','#c5eeee']),x+i,j+3,x+i,172)
                elif rand(0,3) == 1:
                    pine(x+i,j+5,rand(9,26),'#22465e')
        mist(102,66,'#a8ece0',.9)
        shrine(246,166,108,'#22445a','#71e5d3')
        mountain(170,15,.032,'#21445a','#345967',9)
        for i in range(14):
            pine(pick([rand(12,114),rand(343,442)]),183,rand(105,195),'#142740')
        shore('#142c40','#356369')
    if stage == 4:
        sky(W,192,'#1a102c','#8b2562','#f44149',232,87,64,'#ff763d','#ff3045',True)
        for r in range(68,76,3):
            d.ellipse((232-r,87-r,232+r,87+r), outline='#fa5951')
        oval(232,87,59,59,'#2b153b')
        oval(232,84,56,56,'#1b122e')
        for i in range(80):
            t=roll()*pi*2
            r=rand(77,96)
            x,y=232+r*cos(t),87+r*sin(t)
            line('#ff6f4b',x,y,x+cos(t)*rand(0,8),y+sin(t)*rand(0,7))
        mountain(148,29,.047,'#62204d','#a72851')
        for x in [120,344]:
            pagoda(x,154,6,34,'#341637','#a54460','#ff8e57')
        mist(110,55,'#ff504b',.8)
        mountain(161,17,.026,'#451836','#682447',8)
        for i in range(3):
            shrine(232,175,46+i*26,'#301630','#d54952',False)
        bough(-11,194,-1.2,126,17,INK,['#28102c','#48122f','#771838'],4)
        bough(470,194,-1.89,103,18,INK,['#321435','#781539','#9d1d4d'],4)
        shore('#25132a','#57214c')
    return art


def stroke(path, width, color):
    """Drag a split brush over a polyline, leaving thin dry bristle marks at the ends."""
    for i in range(width*3):
        f=(roll()-.5)*width
        pts=[]
        wobble=rand(-1,1)
        for j,(x,y) in enumerate(path):
            u,v=path[max(0,j-1)]
            a,b=path[min(j+1,len(path)-1)]
            length=max(.1,hypot(a-u,b-v))
            t=rand(-3,1) if j==0 else rand(-3,5) if j==len(path)-1 else 0
            pts.extend([x+((a-u)*t+(v-b)*f)/length,y+((b-v)*t+(a-u)*f)/length+wobble])
        line(color,*pts,w=pick([1,1,2]))


def lettering():
    """Hand-drawn italic capitals with a slashed underline and a thread seal."""
    k='#110e1b'
    v='#d81c27'
    for path,width in [
        ([(28,24),(19,52),(12,71)],11), ([(17,29),(35,21),(50,23),(49,32),(37,41),(21,46)],9),
        ([(25,42),(32,50),(50,67)],9), ([(70,21),(56,62)],11),
        ([(60,27),(93,17)],9), ([(59,43),(81,36)],7), ([(55,62),(81,52)],9),
        ([(103,19),(93,56)],10), ([(97,21),(111,15),(125,18),(130,27),(124,39),(107,52),(94,55)],10)]:
        stroke(path,width,k)
    for path,width in [
        ([(51,77),(42,74),(23,80),(18,88),(35,93),(37,98),(22,110),(12,110),(8,105)],8),
        ([(62,72),(49,108)],9), ([(83,65),(69,103),(92,96)],10),
        ([(114,61),(99,102)],10), ([(135,58),(107,79),(137,100)],9)]:
        stroke(path,width,v)
    stroke([(17,121),(59,113),(125,106),(161,104)],4,v)
    for x,y in [(11,73),(47,19),(34,114),(132,47),(140,97),(78,61)]:
        for j in range(18):
            r=pick([0,0,0,1])
            oval(x+rand(-10,9),y+rand(-11,7),r,r,k if y<60 else v)
    d.rectangle((137,20,149,42),'#c51c23')
    for y in [22,32]:
        line('#ffe5b1',139,y,147,y,147,y+8,139,y+8,139,y)
        line('#ffe5b1',141,y+2,145,y+2,141,y+6,145,y+6)


def cover():
    """A close-up of the courier, drawn separately from the smaller combat poses."""
    R.seed(906)
    canvas(320,236)
    sky(320,236,'#f8cf93','#fff1c4','#e1a86f',216,85,79,'#f32420','#ff6a26')
    # Keep the title and menu on uninterrupted ivory paper.
    for y in range(236):
        for x in range(180):
            p=(x,y)
            art.putpixel(p,mix(art.getpixel(p),'#ffedc1',.86*(1-min(1,max(0,(x-117)/58)))))
    mountain(179,32,.023,'#c87757','#de9163')
    pagoda(146,186,5,15,'#883d38','#b65444','#ffb66b')
    mist(153,32,'#ffda92',.79)
    mountain(202,21,.024,'#8d3a37','#9b4836',9)
    bough(333,95,-1.81,55,9,INK,['#39132a','#631524','#c22223'],3)
    ink='#0e0c19'
    border='#262139'
    red='#cd1024'
    wine='#690d22'
    silk='#ff3425'
    gold='#fca44e'
    ivory='#ffedbf'
    # A block of ink runs down into the menu.
    poly(ink,0,121,86,116,159,108,150,122,132,135,138,142,123,147,154,152,
         136,168,151,188,176,186,188,237,0,236)
    for _ in range(135):
        x,y=rand(0,149),rand(113,127)
        line(ink,x,y+(145-x)//12,x+rand(1,15),y-1+(145-x)//12)
    # Hair and tied ends streaming out from under the brim.
    poly(ink,211,67,261,45,280,63,273,80,282,91,308,91,284,96,300,101,
         279,102,307,123,277,111,272,138,231,136,213,102)
    for _ in range(56):
        x,y=rand(249,270),rand(74,107)
        line(pick([ink,ink,border]),x,y,x+12,y+6,x+rand(27,58),y+rand(1,26))
    # Throat, cheek plane, black lacquer half-mask and a single visible eye.
    poly('#4e1e28',198,80,245,65,258,103,235,117,212,108)
    poly('#db6540',198,79,230,78,213,101,201,96,195,94)
    poly(ink,196,78,238,70,232,94,217,100,208,90,194,94)
    poly('#ff5625',199,89,225,79,208,90)
    line(ivory,202,88,214,85,209,88,202,88)
    d.point((205,87),red)
    poly(ink,192,94,203,92,213,98,241,89,229,118,204,127,198,116,193,113,195,104,190,102)
    line(gold,190,101,192,94,199,93,201,94)
    poly('#632439',192,99,200,95,210,101,222,100,208,105,203,100)
    line('#9c3433',194,109,202,111,213,108,205,113,197,112)
    for x in [196,200,204]:
        line('#c04b32',x,114,x+2,116)
    for x in range(224,255,4):
        line(ink,x,68,x+2,86,x-rand(0,9),rand(95,116),w=pick([1,2,4]))
    # Curved woven kasa, high on the trailing side, with a broken gold rim.
    poly(ink,151,102,168,75,210,26,217,22,224,22,264,31,306,47,280,61,225,81,174,99)
    poly('#59202d',157,96,177,70,213,26,220,24,282,39,255,40,194,77)
    for i in range(98):
        t=roll()
        x,y=155+148*t,99-46*t-5*t*t
        a=215+t*7
        c=pick([ink,ink,'#461929','#74242a','#2a1424'])
        line(c,a,24,(a+x)/2-2,(24+y)/2,x,y)
        if i%4==0:
            line('#a4382b',x,y,x+3*(a-x)/22,y+3*(24-y)/22)
    for t in [.15,.19,.43,.74,.93]:
        line(ink,214-64*t,23+77*t,220+86*t,23+24*t,w=2)
    line(ink,150,101,190,89,264,62,309,46,w=5)
    line(gold,150,98,186,87,254,63,304,46)
    line(ivory,152,98,174,91)
    line(gold,164,78,207,29,214,24)
    poly(ink,209,30,210,22,218,19,225,21,232,26)
    line(gold,210,25,213,21,219,20)
    line(red,198,40,228,32,248,32,230,35,197,43,w=2)
    for i in range(42):
        x=rand(151,305)
        y=101-(x-151)*55//154
        line(ink,x,y,x-4,y+rand(1,6))
    poly(silk,194,92,226,81,207,92)
    line(ivory,201,90,214,87,209,90,201,90)
    line(ink,207,88,207,90)
    # Windward shoulder and pleated coat.
    poly(ink,215,119,250,102,285,120,315,152,338,220,317,242,113,240,160,202,174,156)
    poly(border,174,171,190,145,221,133,191,178,206,166,165,216)
    poly('#4c2132',164,187,179,153,197,136,181,163)
    poly('#392039',181,205,234,141,256,146,206,177,221,173)
    poly(wine,191,231,260,151,276,179,233,220,256,190)
    for i in range(5):
        x,y=244-i*6,151+i*13
        poly(ink,x-6,y+9,x+20,y-8,x+60,y-4,x+72,y+9,x+68,y+15,x+17,y+10,x-7,y+18)
        poly(border,x,y+8,x+18,y-6,x+58,y-3,x+65,y+5,x+19,y+2)
        line('#794039',x-4,y+12,x+19,y+4,x+68,y+9)
        line(gold,x-2,y+11,x+11,y+6)
        for u in (17,22,45,50):
            line(pick([wine,red]),x+u,y+1,x+u-5,y+9,w=2)
            d.point((x+u,y),gold)
    # Scarf overlaps the knot on the collar and breaks into two tails.
    poly(wine,187,119,212,126,249,103,274,97,284,116,267,138,238,141,193,164,198,144)
    poly(red,189,120,213,127,251,104,274,97,263,116,267,127,229,134,197,150,201,139)
    poly(silk,190,119,211,127,232,117,214,132,205,134)
    poly(silk,213,138,245,117,269,108,251,120)
    line(gold,191,120,207,127)
    poly(red,260,115,278,103,309,113,331,103,327,131,302,136,282,121)
    poly(silk,267,115,283,106,307,115,325,110,316,121,300,119,284,113)
    poly(wine,261,121,291,126,322,147,283,135,274,139)
    line(silk,260,121,288,126,319,146)
    # The polished cutting edge crosses over the bottom of the coat.
    poly(ink,140,233,320,174,320,191,192,237)
    poly('#9b5660',145,234,320,177,320,183,165,236)
    line(ivory,147,233,253,197,319,177,w=2)
    line(silk,183,228,243,205,309,183)
    for i in range(14):
        x,y=rand(157,304),rand(27,203)
        if 185<x<246 and 74<y<126:
            continue
        poly(pick([red,silk,gold]),x,y,x+3,y-3,x+8,y-2,x+4,y)
    lettering()
    return art
