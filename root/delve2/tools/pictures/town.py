"""Blue rain and a few warm windows. Paint the three horizon spans on one
cylinder, from low cloud through successive ridges to individual roofs.
Lights are separate palette entries so they survive a dark sky.
"""
import numpy as np
from PIL import Image, ImageDraw
from .paint import Brush, X, Y, TAU, mix, ramp, tile, tone, wrap
from .workings import wood

SUN = 245
SLATE = '1e2635 41465c 5f6b7e 89999f b4bebe'


# A random strip of skyscape in cylindrical coordinates. Cubic resampling
# uses a few extra columns from the other end before cutting the panorama.
def cloud(b,nx,ny):
    a = b.rng.standard_normal((ny,nx)).astype('f')
    im = Image.fromarray(np.pad(a,((0,0),(2,2)),mode='wrap'))
    return np.asarray(im.resize((384,128),Image.Resampling.BICUBIC,box=(2,0,nx+2,ny)))


# Paint independently of the weather stream so no ridge or roof moves.
def daylight(x, y):
    b = Brush(287)
    dx = wrap(x-SUN, 384)
    air = ramp('70b8df 97d2ec c2e4ee f6c0ab ffc780', (y/68)**1.36)
    east = np.exp(-(dx/75)**2 - ((y-62)/23)**2)
    air = mix(air, [255,209,108], east*.83)
    wisps = cloud(b,37,47)*.65 + cloud(b,109,80)*.38
    # Narrow underlit shelves. The last low streak cuts across the halo.
    for cx,cy,w,h in [(9,42,56,3),(138,22,51,3),(165,48,52,4),
                      (297,33,61,5),(281,50,33,2),(217,59,29,1.2)]:
        u = wrap(x-cx,384)/w
        v = (y-cy+2*u+np.sin(4*u)*.7+wisps)/h
        bank = 1-u*u-v*v+.42*wisps
        light = ramp('acb9d3 e0c8c9 ffa279 ffe291 fff6d8', .38+.39*v+.18*east)
        air = mix(air, light, bank*2.7)
    # A column spans a smaller angle at this latitude than at the horizon.
    radius = np.hypot(dx, (y-57)*1.43)
    air = mix(air, [255,242,165], .94*np.exp(-(radius/14)**2))
    return mix(air,[255,255,237], 5.5-radius), east


# Pitched tiles collect a line of gold on their eastern edge. Windows
# become deep recesses while mist separates successive rows of houses.
def rooftops(a, k, x, y, flues, east):
    b = Brush(95)
    haze = cloud(b,10,17)*.08 + cloud(b,30,50)*.035
    for cx,cy in flues:
        rise = cy-y
        trail = wrap(x-cx-.24*rise-.75*np.sin(.58*rise),384)
        smoke = np.exp(-(trail/(1+.15*np.maximum(rise,0)))**2)
        a = mix(a,[255,245,220],smoke*(rise >= 0)*(.8-rise/18+haze))
    for i, colour in enumerate(([166,111,117],[121,86,108],[72,68,98]),1):
        row = k == i
        lip = row & (np.roll(k,1,0)<i)
        sunward = np.where(x < SUN,np.roll(k,-1,1),np.roll(k,1,1)) < i
        wall = mix(np.array(colour),[247,188,152],
                   (y-72-7*i)/24+haze+east*.24)
        wall = mix(wall, [255,201,117], lip*(.45+.5*sunward))
        a = mix(a,wall,row)
    return mix(a,[70,56,82],k > 3)


# Distant rain softens the hill. Near silhouettes have sharp chimneys and
# occasional watch towers with steep hipped roofs and a point of weather vane.
def sky(morning=False):
    b = Brush(172)
    y,x = np.indices((128,384))
    storm = .11*cloud(b,8,11)+.053*cloud(b,27,28)+.024*cloud(b,86,71)
    shaft = np.exp(-(wrap(x-199+y*.37,384)/55)**2)
    skyfield = .17+y/142+storm+.19*shaft
    a = ramp('171a32 282e4c 435677 748ba0 9caeb5',skyfield)
    glow = np.zeros_like(x)
    flues = []
    if morning:
        a, east = daylight(x,y)
    for i,(level,colour) in enumerate(((70,[58,73,96]),(79,[43,55,79]),(95,[27,37,57]))):
        ridge = level+np.sin(TAU*(x/384+i*.25))*6
        ridge -= (32-i*3)*np.exp(-(wrap(x-85-i*14,384)/46)**2)
        ridge += np.broadcast_to(cloud(b,16,2)[0]*3+cloud(b,103,2)[0]*1.3,x.shape)
        if morning:
            base = ([172,131,160],[131,110,147],[86,90,128])[i]
            slope = mix(np.array(base),[255,192,139],east*.59+(y-ridge)/34)
            a = mix(a,tone(slope,storm*19),y >= ridge)
        else:
            a = mix(a,tone(np.array(colour),storm*26+(y-level)*.51),y >= ridge)
    village = Image.new('L',(384,128))
    d = ImageDraw.Draw(village)
    for j in range(3):
        for cx in range(137+j*4,333-j*18,7+j):
            if b.rng.random() < .18:
                continue
            w = int(b.rng.integers(3,7))
            top = int(92+j*7-16*np.sin((cx-133)*np.pi/202)+b.rng.integers(-4,5))
            colour = j+1
            high = 4+w//2
            if cx in (193,253,291):
                top -= 10
                high = 13
                d.line((cx,top-17,cx,top),colour)
            if j == 0 and cx in (179,214):
                flues.append((cx-w+2,top-6))
            d.rectangle((cx-w,top,cx+w,124),colour)
            d.rectangle((cx-w+2,top-6,cx-w+3,top),colour)
            d.polygon((cx-w-2,top,cx,top-high,cx+w+2,top),colour)
            for u in range(cx-w+2,cx+w,3):
                for v in range(top+2,top+9,4):
                    if b.rng.random() < .35:
                        d.line((u,v,u,v+int(j > 0)),int(b.rng.choice([4,4,4,5])))
    k = np.asarray(village)
    houses = np.array([[0,0,0],[45,60,79],[29,41,65],[21,30,47],[197,135,67],[60,192,131]])
    a = rooftops(a,k,x,y,flues,east) if morning else mix(a,houses[k],k > 0)
    glow[k == 4] = 16
    glow[k == 5] = 20
    # Chimneys and stone spires on the dark ridge across the town.
    near = 108+10*np.cos(TAU*(x-240)/384)+cloud(b,22,2)[0]*3
    near -= 11*np.maximum(0,1-abs(wrap(x-7,14))/4)*np.clip(cloud(b,28,2)[0],0,1)
    a = mix(a,[51,55,79] if morning else [17,22,37],y > near)
    glow[y > near] = 0
    if morning:
        for i,suffix in enumerate(('', '_2', '_3')):
            yield tile('sky_dawn'+suffix,a[:,128*i:128*(i+1)])
        return
    rain = cloud(b,300,13)
    streak = rain[y,(x+y//3)%384] > 1.93
    a = tone(a,streak*15)
    for i,suffix in enumerate(('', '_2', '_3')):
        sl = slice(128*i,128*(i+1))
        yield tile('sky_rain'+suffix,a[:,sl],glow[:,sl])


# Individually bedded slates have rounded tails and a single square nail.
def roof():
    b = Brush(96)
    v = Y+b.n(14)*.4
    u = X+8*(np.floor(v/16)%2)
    d = abs(wrap(u,16))
    edge = v%16
    f = b.rng.uniform(.34,.64,(8,8))[np.floor(v/16).astype(int)%8,(u//16).astype(int)%8]
    seam = (d < 1) | (edge < 1) | (d+edge < 4)
    return ramp(SLATE,f+b.n(33,13)*.05+b.n()*.03-.24*seam-.18*((d > 7) & (edge < 4)))


# Paint little bunches of grass over the boundaries as well as in the middle.
def grass():
    b = Brush(17)
    a = Image.new('L',(128,128),65)
    d = ImageDraw.Draw(a)
    for i in range(1180):
        x,y = b.rng.integers(0,128,2)
        shade = int(b.rng.integers(40,207))
        for j in (-1,0,1):
            h = int(b.rng.integers(4,13))
            for u in (x,x+128 if x < 6 else x-128):
                for v in (y,y+128):
                    d.line((u,v,u+j*3+1,v-h),shade+j*19)
    return ramp('223642 374b51 556c63 758364 af9c74',np.asarray(a)/255+b.n(7)*.068)


# Warm glass in a heavy timber sash with diamond leading.
def window():
    b = Brush(82)
    u,v = abs(wrap(X,64)),abs(wrap(Y,64))
    glass = np.minimum(u,v) > 4
    lead = (abs(wrap(X+Y,32)) < 1.5) | (abs(wrap(X-Y,32)) < 1.5)
    f = .5+.11*b.n(5)+.045*b.n(22)+.085*((X//64+Y//64)%2)
    panes = ramp('a4522b e39845 ffda81',f)
    a = mix(wood(2)*.58,panes,glass & ~lead)
    return tile('window_warm',a,np.where(glass & ~lead,20,0))


# Use cold green in the wet mortar to tie the near materials to the horizon.
def paintings():
    b = Brush(24)
    base = ramp('716365 a99b89 c7bda4',.57+.064*b.n(8)+.04*b.n())
    c,gap,u,v = b.stone(5,4,X+b.n(20),Y+b.n(16)*2)
    yield tile('wall_town',tone(base,-53*(gap < .034)-32*(b.n(10) > 1.33)))
    yield tile('roof_slate',roof())
    c,edge = b.blocks(7,9,1.7)
    yield tile('cobble',ramp(SLATE,.53+c*.15+b.n(17)*.067+b.n()*.04-.28*(edge < 1.4)))
    yield tile('grass_night',grass())
    yield window()
    yield from sky()
