"""The other face of the circuit. A few white lines in a sea of teal make
the crowd and the timing lights legible through the grain of the old lamps.
Only the flag is made of ordinary cloth.
"""
import numpy as np
from PIL import Image, ImageDraw
from .paint import Brush, X, Y, TAU, tile, tone, mix, wrap


# Build the terrace from back to front. Bright palms on bent arms, caps
# with long peaks and two-tone jerseys separate fans at racing speed.
def fans():
    rng = np.random.default_rng(569)
    im = Image.new('RGB',(128,128))
    d = ImageDraw.Draw(im)
    ice, mint, dim, shade = (201,255,230),(67,218,164),(13,117,113),(7,50,68)
    for row in range(3):
        for j in range(11):
            x = int(6+j*11.6+rng.integers(-2,3))
            y = int(26+row*39+rng.integers(-6,6))
            shirt = (mint,dim,shade,dim,mint,ice)[rng.integers(6)]
            for side in (-1,1):
                high = rng.integers(-19,12)
                wrist = (x+side*int(rng.integers(5,11)),y+high)
                d.line([(x+side*3,y+10),(x+side*7,y+5),wrist],shirt,3)
                d.line([wrist,(wrist[0],wrist[1]-4)],ice,2)
            d.polygon([(x-4,y+6),(x+4,y+6),(x+6,y+22),(x+4,y+36),
                       (x-4,y+36),(x-5,y+17)],shirt)
            d.line([(x-4,y+10),(x-4,y+25)],ice if j%3 else mint,1)
            d.ellipse((x-3,y-6,x+3,y+6),mint if j%2 else ice)
            d.line((x-2,y-3,x-2,y+3),dim,2)
            if (row+j)%4==0:
                d.rectangle((x-3,y-8,x+3,y-4),dim)
                d.line((x-3,y-4,x+5,y-4),ice,2)
    d.line((87,70,81,3),ice,2)
    d.polygon([(82,3),(91,1),(105,6),(116,4),(114,20),(106,22),(92,18),(84,22)],ice)
    d.polygon([(83,6),(91,4),(105,9),(115,7),(115,13),(105,16),(93,10),(84,13)],dim)
    rgb = np.asarray(im)
    return tile('old_crowd',rgb,20,~rgb.any(axis=2))


# Reflector behind a fluorescent tube, with two crimped silver collars.
def neon():
    v = abs(Y-63.5)
    rgb = tone([12,55,69],np.zeros_like(v))
    rgb[v<44] = (22,131,127)
    rgb[v<29] = (63,221,177)
    rgb[v<14] = (208,255,232)
    rgb[((X<3)|(X>124))&(v>18)] = (92,144,146)
    return tile('old_arch',rgb,24,v>56)


# The gantry is four times as wide as it is high. Each light is inset
# in its own black bowl, with a hot centre and a hood over the lens.
def start():
    u = wrap(X-63.5,24)*4
    r = np.hypot(u,Y-65)
    rgb = tone([7,33,44],np.zeros_like(r))
    rgb[(Y<6)|(Y>121)] = (47,179,152)
    rgb[(Y>9)&(Y<12)] = (182,248,221)
    rgb[r<46] = (13,84,89)
    rgb[r<41] = (4,17,38)
    rgb[r<33] = (20,173,121)
    rgb[r<27] = (89,249,178)
    rgb[r<20] = (226,255,240)
    rgb[(r<31)&(Y<48)&(u<0)] = (255,255,255)
    return tile('old_start',rgb,24)


# Ripple both the weave and the free edge. Rust blooms along the hem.
def pennant(b):
    wave = 2*TAU*X/128
    v = Y-7-(X/128)*6*np.sin(wave)
    u = X+3*np.cos(wave)
    cells = (np.floor(u*9/128)+np.floor(v*6/114))%2
    cloth = mix([183,177,144],[34,40,53],cells)
    rgb = tone(cloth,15*np.sin(wave+.8)+3*b.n()+b.n(7)*6)
    rgb[X<4] = (145,91,44)
    return tile('ring_flag',rgb,0,(v<0)|(v>113-1.7*b.n(38))|(X>125+b.n(9)))


# The riding lights in the stands and the material flag share one scale.
def paintings():
    yield fans()
    yield neon()
    yield start()
    yield pennant(Brush(310))
