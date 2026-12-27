"""A second set of cartoons on the rough stone. Draw with uneven pressure,
sometimes going back over the line or missing the join. Small crumbs remain
outside the mark, and the high points of the rock take more of the chalk.
"""
import numpy as np
from PIL import Image, ImageDraw
from .paint import Brush, TAU, X, Y, mix, tile
from .workings import rock

WHITE, RED, YELLOW, SKY, BLACK = range(1,6)
STICKS = np.array([[0,0,0], [246,233,198], [247,112,85], [255,204,69],
                   [113,215,208], [56,50,68]])


# All the drawings can be set flush with a matching field of bare wall.
def rough():
    return rock(89,'34333f 574f5a 6c656c 877671 aa9280')


# Draw paths in short pushes of the chalk. Pressure varies along the whole
# stroke, with an extra bit of dust where the end of the stick came down.
class Chalk:
    # Numbering also seeds a repeatable hand tremor.
    def __init__(self, number):
        self.b = Brush(489+number)
        self.im = Image.new('L', (128,128))
        self.d = ImageDraw.Draw(self.im)

    # Break long strokes into uncertain segments without making them saw-toothed.
    def path(self, coords, ink=WHITE, width=3):
        rng = self.b.rng
        knots = np.reshape(coords, (-1,2))
        last = tuple(knots[0])
        for a,b in zip(knots, knots[1:]):
            count = max(1,int(np.linalg.norm(a-b)/5))
            for i in range(1,count+1):
                pt = tuple(np.rint(a+(b-a)*i/count+rng.normal(0,.56,2)).astype(int))
                self.d.line((last,pt),ink,max(1,width-int(rng.random() < .17)))
                last = pt

    # An imperfect ellipse traversed a little past the starting point.
    def ring(self,x,y,w,h,ink=WHITE,width=3):
        a = np.linspace(.35,TAU+.6,25)
        self.path(np.column_stack((x+w*np.cos(a)+.13*h*np.sin(a),
                                   y+h*np.sin(a)+.06*w*np.cos(2*a))),ink,width)

    # Small faces always have the same wide smile.
    def face(self,x,y,w):
        self.ring(x,y,w,w)
        self.path((x-w//2,y-3,x-w//2,y-1))
        self.path((x+w//2,y-4,x+w//2,y-2))
        self.path((x-w//2,y+3,x,y+w//2,x+w//2,y+2),RED,2)

    # Teeth of the surface break up the pigment but leave the gesture intact.
    def finish(self, n):
        k = np.asarray(self.im)
        base = rough()
        pigment = STICKS[k]
        dust = self.b.n()
        for axis in (0,1):
            for step in (-1,1):
                neighbour = np.roll(k,step,axis)
                base = mix(base, STICKS[neighbour], .21*((neighbour > 0) & (dust > .4)))
        amount = .9 + dust*.18 + self.b.n(30)*.084
        if n == 9:
            rubbed = ((X-65)/14)**2+((Y-33)/13)**2 < 1
            amount[rubbed] *= .25
            base = mix(base, STICKS[WHITE], rubbed*(.22+dust*.05))
        return tile(f'chalk_{n:02d}', mix(base, pigment, amount*(k > 0)))


# Five almost parallel strokes deliberately run all the way down to the ground.
def dog(c):
    c.path((16,45,17,23,28,35,45,28,48,51,40,64,21,65,10,54,9,47,18,45))
    c.path((32,34,34,18,43,29),RED)
    c.path((16,55,29,58,34,52),RED)
    c.path((23,42,24,44),WHITE,5)
    c.path((38,58,57,53,83,51,90,65,85,77,61,80,37,73,37,63))
    for x,y in ((40,75),(53,78),(72,79),(84,76),(91,60)):
        c.path((x,y,x+(10 if x==91 else 0),97,x-5+(11 if x==91 else 0),100))
    c.ring(19,95,10,10,YELLOW)
    c.path((12,90,25,98),RED)
    c.path((105,43,112,35,114,28),SKY,2)
    c.path((94,37,99,25),SKY,2)


# Each fold is a single gesture with an orange light down below.
def birds(c):
    for x,y,w in ((12,29,15),(54,16,25),(72,56,19),(17,58,21),(48,43,9),(94,88,10)):
        c.path((x,y,x+w,y+w-2,x+2*w,y-3))
    c.ring(58,97,9,8,YELLOW)
    for a in np.arange(8)*TAU/8:
        c.path((58+12*np.cos(a),97+12*np.sin(a),58+18*np.cos(a),97+18*np.sin(a)),YELLOW,2)


# The smile follows the broad curve of the white outline.
def moon(c):
    c.ring(64,62,39,42)
    c.ring(51,51,4,6,SKY)
    c.ring(79,49,5,6,SKY)
    c.path((62,53,58,65,67,65))
    c.path((44,72,54,81,68,84,80,79,89,69),RED)
    for x,y in ((14,19),(103,22),(19,96),(107,89)):
        c.path((x,y-7,x+3,y+7,x-7,y-2,x+8,y-1,x-4,y+7,x,y-7),YELLOW,2)


# A broken end stops short of the second side of the face.
def sun(c):
    c.ring(64,63,32,31,YELLOW,4)
    for i in range(14):
        a = i*TAU/14
        r = 54-i%2*10
        c.path((64+36*np.cos(a),63+35*np.sin(a),64+r*np.cos(a),63+r*np.sin(a)),YELLOW)
    c.ring(60,57,11,10)
    c.path((61,52,60,61),SKY,5)
    c.path((45,71,58,78,72,77,81,71),RED)
    c.path((79,48,82,47),WHITE,2)


# The same toothy curve seen on the panel floats above three hesitant waves.
def fish(c):
    c.path((11,52,23,33,45,24,64,30,87,50,107,31,114,65,85,55,
            65,68,40,78,20,68,10,51))
    c.ring(31,43,4,5,YELLOW)
    c.path((16,55,30,63,41,60,49,51),RED)
    for x in (53,65,75):
        c.path((x,42,x+4,48,x,55),SKY,2)
    for y in (85,94,104):
        c.path([(i,y+4*np.sin(i/5)) for i in range(8,121,4)],SKY,2)


# Planted legs and tiny helmets leave plenty of room for the three badges.
def host(c):
    for x,y in ((24,42),(64,29),(103,38)):
        c.face(x,y,12)
        c.path((x-13,y-8,x-9,y-23,x+8,y-24,x+11,y-9,x-15,y-8),RED)
        c.path((x-11,y+13,x+13,y+12,x+13,y+41,x-13,y+40,x-11,y+13))
        for s in (-1,1):
            c.path((x+8*s,y+41,x+9*s,102,x+14*s,104))
            c.path((x+13*s,y+18,x+18*s,y+28))
        badge = {24:(-6,21,-6,33,6,33,6,21),64:(-6,32,-6,20,6,20,6,32),
                 103:(-6,33,-6,27,6,27,6,19)}[x]
        pts = [(x+a,y+b) for a,b in zip(badge[::2],badge[1::2])]
        c.path(pts,YELLOW)
        c.ring(*pts[0],2,2,YELLOW,2)


# Five spread fingers, with a swing hanging from the last one.
def tree(c):
    c.path((35,112,36,68,20,57,10,42,13,38,29,48,20,23,24,19,37,39,
            36,13,42,10,46,38,55,14,60,18,56,41,73,25,79,28,67,49,50,67,54,113))
    c.path((67,48,96,48,108,43))
    c.path((71,50,69,97,104,98,98,49),YELLOW)
    c.face(85,72,9)
    c.path((83,82,84,95,76,105,79,111),RED)
    c.path((84,95,95,108,101,108),RED)
    c.path((70,79,84,87,103,76),RED)
    c.path((13,113,44,112,60,114),SKY)


# A chimney, two uneven panes, a single door and an extravagant curl of smoke.
def house(c):
    c.path((24,107,25,54,104,51,106,105,24,108))
    c.path((14,54,65,17,115,53,11,55),RED,4)
    c.path((85,30,84,15,98,16,97,39),RED)
    c.path((95,12,107,10,115,16,108,20,104,16),WHITE,2)
    c.path((53,107,52,76,72,74,74,106),YELLOW)
    c.path((65,92,67,92),YELLOW,4)
    for x in (32,80):
        c.path((x,64,x+15,62,x+16,80,x,80,x,62),SKY)
        c.path((x,72,x+17,71),SKY,2)
        c.path((x+8,64,x+8,80),SKY,2)


# Scuff away an earlier face, leaving a pale oval in the hair.
def arms(c):
    c.face(65,32,17)
    c.path((47,46,44,25,49,15,66,10,81,17,88,32,88,53),YELLOW,4)
    c.path((63,51,42,99,86,98,65,48),RED,4)
    c.path((57,66,35,76,13,53,13,24))
    c.path((74,66,90,75,113,59,115,26))
    for x in (13,115):
        for i in range(-2,3):
            c.path((x,26,x+i*4,15+abs(i)*2),WHITE,2)
    c.path((55,100,54,114,44,113))
    c.path((74,99,75,114,83,113))
    for y in range(23,44):
        c.d.line((53,y,77,y-3),0,3)
    for i in range(10):
        c.path((53,25+i*2,76,21+i*2),WHITE,2)


# Overlapping loops of black crayon stop at a very small outstretched hand.
def pair(c):
    rng = c.b.rng
    for i in range(32):
        x,y = rng.integers(75,94),rng.integers(49,72)
        c.ring(x,y,rng.integers(6,26),rng.integers(30,46),BLACK,3)
    c.face(26,71,10)
    c.path((26,81,16,100,35,102,26,80),RED)
    c.path((20,100,17,111,12,111))
    c.path((31,100,31,112,37,112))
    c.path((10,79,22,88,32,88,48,75,61,78))
    c.path((45,72,51,78),YELLOW,4)


# Bowed rockers echo the upturned muzzle.
def horse(c):
    c.path((12,96,25,108,55,114,87,112,108,104,117,94),YELLOW,4)
    c.path((30,63,78,55,85,27,99,18,99,31,116,45,111,53,95,49,
            90,79,30,82,27,63))
    c.path((77,54,79,30,88,23),RED,4)
    c.path((100,38,101,39),WHITE,4)
    for x in (35,46,76,86):
        c.path((x,82,x-4,108))
    c.path((29,62,15,59,11,73,14,85),RED)
    c.face(54,28,12)
    c.path((53,40,55,59,68,68,66,82),SKY,4)
    c.path((38,38,53,47,80,41),SKY)


# Tall necks rise behind a row of mismatched bowls.
def guests(c):
    c.path((10,76,117,73,116,84,9,85,10,76))
    for x in (17,108):
        c.path((x,83,x-2,113))
    for x,y in ((24,36),(63,22),(101,33)):
        c.face(x,y,13)
        c.path((x,y+13,x,60,x-11,66),YELLOW)
        c.path((x,57,x+11,62),YELLOW)
        c.path((x-12,65,x-8,74,x+9,74,x+12,64,x-12,65),SKY)
        c.path((x,59,x+3,53,x,48),WHITE,2)


# The first nine numbers align with the corresponding wall paintings.
def paintings():
    for i, subject in enumerate((dog,birds,moon,sun,fish,host,tree,house,arms,pair,horse,guests),1):
        c = Chalk(i)
        subject(c)
        yield c.finish(i)
