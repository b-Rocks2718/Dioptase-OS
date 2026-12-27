"""The last sun falls on bands of rose limestone, ochre hills and a petrol
sea. The trees are cut paper silhouettes with a few masses of foliage inside
them. Texture coordinates run along V in the tunnel, across U on the houses.
"""
import numpy as np
from PIL import Image, ImageDraw
from .paint import Brush, TAU, X, Y, mix, ramp, tile, tone, wrap


# Offset blocks in bedding planes. Split the faces again at a steeper
# angle for the thin plates that flake off where the cliff is exposed.
def cliff(wet):
    b = Brush(786)
    u = X + b.n(9)*1.7 + b.n(38)*.5
    v = Y + np.sin(X*TAU/128)*4 + b.n(4)*2 + b.n(35)*.49
    mass, joint, dx, dy = b.stone(4, 9, u, v)
    cut, seam, a, c = b.stone(7, 18, u+v, v)
    tint = .53 + .56*mass + .25*cut + .04*b.n(9, 45)
    tint += ((dx+dy*.6 > .27)*.13 - (a-c < -.3)*.07)
    tint -= (joint < .08)*.21 + ((seam < .05) & (mass < .05))*.13
    colours = '383244 574754 775852 996c61 bb8468' if wet else '633c48 985252 b96b51 d58f65 e3b581'
    return tile('rock_wet' if wet else 'rock', tone(ramp(colours, tint), b.n()*4))


# Wedges of grass lean together in the wind, in clumps much wider than
# the individual blades. A few bare areas show the sandy ground.
def field(dry):
    b = Brush(39 if dry else 91)
    x = X + Y + b.n(7)*2
    patch, gap, a, c = b.stone(16, 24, x, Y)
    tuft = (abs(a+c*.3) < (.25+c*.23)) & (gap > .09)
    pigment = .43 + .19*b.n(5) + .11*b.n(11) + .22*patch + .12*tuft
    colors = '745039 986633 b9954f d2b56a' if dry else '374235 586039 878143 b89852'
    return tile('grass_dry' if dry else 'grass', tone(ramp(colors, pigment), b.n()*6))


# Lines of shells collect between wide ripples in the dry sand.
def beach():
    b = Brush(923)
    drift = b.n(6, 20)
    shells = (b.n() > 1.8) & (drift < -.1)
    sand = tone([188,151,103], drift*7 + b.n()*6 + shells*b.n()*36)
    return tile('sand', sand)


# Long broken contours repeat across the water. Only small parts of a
# crest catch light, so there is room for the path of the sun.
def sea():
    b = Brush(506)
    y = Y + b.n(4)*1.7 + b.n(10, 20)*.55
    wave = np.sin(y*TAU/16) + .69*b.n(6, 32)
    field = np.floor((wave+2)*1.4)/5 + b.n(3, 17)*.12
    col = ramp('1c304a 204959 24616b 46848a', field)
    glint = (wave > 1.15) & (b.n(13, 98) > 1.03)
    col[glint] = [173,190,171]
    yield tile('sea', col, glint*12)
    churn = b.n(9, 27)*.44 + b.n(19, 78)*.28 + b.n()*.14
    froth = churn + np.cos(y*TAU/128)*.64
    yield tile('foam', ramp('588e99 b2cebe f3eed4', froth), 0, froth < .18)


# A branch forks below the crown so daylight passes between the boughs.
def pine(pen, b):
    pen.polygon([(54,127),(60,79),(48,53),(52,50),(64,68),(88,38),
                 (94,40),(67,79),(64,127)], 1)
    pen.line([(61,85),(36,61),(22,56)], 1, 4)
    pen.line([(66,75),(76,60),(103,56)], 1, 3)
    pen.line([(61,68),(60,39)], 1, 4)
    for x, y, w, h in [(29,49,24,11),(92,48,32,11),(61,30,42,21),
                        (24,36,20,9),(100,34,21,10),(64,19,24,13)]:
        for i in range(38):
            u, v = b.rng.uniform(-1, 1, 2)
            v *= np.sqrt(1-u*u)
            a, c = x+u*(w-5), y+v*(h-3)
            pen.ellipse((a-6, c-4, a+6, c+4), int(b.rng.choice([2,2,3,4])))


# A slender tree is painted at full width. The region sets the aspect
# of the billboard, leaving enough coverage even at the last mip.
def cypress(pen, b):
    pen.ellipse((28,25,97,108), 2)
    pen.polygon([(55,127),(60,34),(66,34),(69,127)], 1)
    for y in range(110, 4, -1):
        w = np.interp(y, [4,30,61,97,110], [1,27,43,50,26])
        x = 65 + 4*np.sin(y*.11)
        for i in range(4):
            u = x + b.rng.uniform(-w, w)
            d = b.rng.uniform(3, 11)
            pen.polygon([(u-d,y+4),(u+d,y+1),(u+np.sign(u-x)*d,y-6)], int(b.rng.integers(2,5)))


# Blue-green rosette of stiff sword leaves with distinct folded halves.
def agave(pen, b):
    for tier in range(3):
        for x in np.linspace(6, 121, 8-tier):
            u = x + b.rng.uniform(-5, 5)
            y = 6 + tier*24 + (abs(u-64)/60)**2*31 + b.rng.uniform(-5, 5)
            m = (u+64)/2
            v = (y+127)/2 - 12
            pen.polygon([(60,127),(m-10,v),(u,y),(m+8,v+2),(69,127)], 2+tier)
            pen.polygon([(64,127),(m,v),(u,y),(m+8,v+2),(69,127)], 3+tier)


# Dark stems, irregular lobes and scattered hot pink sea thrift.
def bush(pen, b):
    for i in range(32):
        x = b.rng.uniform(13, 115)
        y = b.rng.uniform(23, 104) + abs(x-64)*.27
        pen.line([(64,127),(x,y)], 1, 3)
        for j in range(12):
            u, v = b.rng.uniform(-9,9,2)
            pen.ellipse((x+u-5,y+v-6,x+u+5,y+v+6), int(b.rng.integers(2,5)))
        if i%3 == 0:
            pen.ellipse((x-3,y-6,x+3,y), 5)


# Introduce small gaps at the silhouette without fraying the stems.
def plant(draw, seed):
    b = Brush(seed)
    mask = Image.new('L', (128, 128))
    draw(ImageDraw.Draw(mask), b)
    inks = np.asarray(mask)
    palette = ['000000','493038','1e3031','273f39','43543a','cb535e']
    if draw is agave:
        palette[2:] = ['254045','386360','71917b','aabb82']
    elif draw is bush:
        palette[2:5] = ['303b2c','505a2e','828139']
    colour = np.array([list(bytes.fromhex(c)) for c in palette])[inks]
    if draw is not agave:
        edge = np.roll(inks, 2, axis=0) == 0
        holes = (inks == 0) | (edge & (inks > 1) & (b.n() > 1))
        colour = tone(colour, b.n(24)*7 + b.n()*5)
    else:
        holes = inks == 0
    return tile(draw.__name__, colour, 0, holes)


# Paired painted shutters and thick jambs frame a cool window and its
# lit neighbour. The game can suppress the light on the whole house.
def village():
    b = Brush(181)
    plaster = tone([193,177,151], b.n(6)*5 + b.n(46)*4 + b.n()*3)
    yield tile('wall_white', plaster)
    clay = b.rng.uniform(-11,11,(12,10))[(Y*12//128),(X*10//128)]
    ridge = abs(wrap(X*10,128))/64
    lip = (Y*12 + np.rint(26*ridge))%128 < 15
    roof = ramp('7b3b36 b55039 c97145', np.floor(ridge*3)/3)
    yield tile('roof_tile', tone(roof, clay-29*lip+b.n()*4))
    x = abs(X%64-31.5)
    col = plaster.copy()
    col[(x < 19) & (Y >= 21) & (Y < 100)] = [125,98,88]
    col[(x < 16) & (Y >= 24) & (Y < 96)] = [47,42,54]
    shutters = (x >= 17) & (x < 29) & (Y >= 25) & (Y < 96)
    col[shutters] = [34,78,82]
    col[shutters & (Y%5 < 2) & (x < 27)] = [57,109,105]
    panes = (x > 1) & (x < 13) & (Y >= 29) & (Y < 91) & (abs(Y-50) > 2)
    col[panes] = [50,64,90]
    lit = panes & (X >= 64)
    col[lit] = [247,168,77]
    col[lit & (x > 8)] = [200,88,42]
    col[(x < 21) & (Y >= 96) & (Y < 101)] = [222,204,176]
    yield tile('windows', col, lit*16)
    steel = ramp('3e565d 627477 899594', (Y%8)/7)
    steel[(X < 7) | (X > 120)] = [57,55,63]
    steel[abs(Y-104) < 3] = [145,65,44]
    yield tile('shutter_shop', tone(steel, b.n(43, 5)*5))
    awning = mix([206,195,154], [175,54,43], X%32 < 16)
    yield tile('awning', tone(awning, b.n()*4))


# The paired bands meet across the arch on either side of the road.
# Tarred joints, bolt holes and dirt collect in the concrete panels.
def tunnel():
    b = Brush(614)
    grit = b.n()*5 + b.n(8)*5 + b.n(3, 34)*4
    seam = (Y < 2) | (X < 2)
    bolt = wrap(X-10, 36)**2 + wrap(Y-12, 52)**2 <= 3
    base = tone([139,130,126], grit - seam*38 - bolt*46)
    yield tile('concrete', base)
    wall = base.copy()
    wall[(X%8 == 0) | (Y%16 == 0)] -= 13
    line = abs(X-63.5)
    wall[(line > 23) & (line < 31)] = [178,72,36]
    wall[(line > 32) & (line < 35)] = [211,160,68]
    lamp = (line > 24) & (line < 30) & (Y < 18)
    wall[lamp] = [247,166,65]
    yield tile('tunnel_wall', wall, lamp*16)
    roof = tone(base, -46 - (X%32 < 4)*21 - (Y < 6)*15)
    yield tile('tunnel_roof', roof)


# Scenery in order from the shore to the tunnel mouth.
def paintings():
    yield cliff(False)
    yield cliff(True)
    yield field(False)
    yield field(True)
    yield beach()
    yield from sea()
    for i, draw in enumerate((cypress, pine, agave, bush)):
        yield plant(draw, 412+i)
    yield from village()
    yield from tunnel()
