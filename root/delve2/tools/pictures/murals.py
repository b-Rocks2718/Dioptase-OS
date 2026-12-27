"""Fresco cartoons drawn directly on the texel grid. A workshop repeats its
compass work, border punches and robe patterns across the cycle. All figures
are flat silhouettes with a second cut of colour inside the first. A final
pass takes pigment off the plaster and fragments the surviving gold leaf.
"""
import numpy as np
from PIL import Image, ImageDraw
from .paint import Brush, TAU, mix, ramp, tile, tone
from .halls import limestone

WALL, NIGHT, BLUE, INK, GOLD, PALE, RED, SEA, OCHRE = range(9)
PIGMENT = np.array([[162,141,112], [61,56,88], [72,72,118], [28,23,42],
                    [223,160,61], [217,199,157], [140,54,48], [55,111,107], [157,95,45]])


# A small set of stamps shared by the painters. Coordinates denote ink centres.
class Fresco:
    # Stretch one ground over the full work before dividing it into wall tiles.
    def __init__(self, w=128, h=128):
        self.w, self.h = w, h
        self.im = Image.new('L', (w,h), WALL)
        self.d = ImageDraw.Draw(self.im)
        self.d.rectangle((3,3,w-4,h-4), NIGHT, INK, 2)
        self.d.rectangle((6,6,w-7,h-7), outline=GOLD)
        for i in range(12,w-8,8):
            self.d.line((i,4,i+3,4), OCHRE)
            self.d.line((i,h-5,i+3,h-5), OCHRE)
        for x in (9,w-10):
            for y in range(12,h-10,13):
                self.d.polygon((x,y-3,x+2,y,x,y+3,x-2,y), GOLD)
        for x in (10,w-11):
            for y in (10,h-11):
                self.star(x,y,5)

    # Join flat areas with a dark lead line by default.
    def shape(self, points, colour=PALE, edge=INK):
        self.d.polygon(points, colour, edge)

    # Compact polylines also serve as narrow inlaid strokes.
    def line(self, points, colour=GOLD, width=1):
        self.d.line(points, colour, width, joint='curve')

    # Roundels and cut stones share the same concentric outline.
    def disc(self, x, y, r, colour, edge=None):
        self.d.ellipse((x-r,y-r,x+r,y+r), colour, edge)

    # A pointed four-leaf punch in the border and the night field.
    def star(self, x, y, r=3, ink=GOLD):
        self.shape((x-r,y,x-1,y-1,x,y-r,x+1,y-1,x+r,y,x+1,y+1,x,y+r,x-1,y+1), ink, None)

    # The central nimbus has a red keyline and an outer ring of punched beads.
    def halo(self, x, y, r):
        self.disc(x,y,r+4,BLUE,GOLD)
        self.disc(x,y,r+1,RED,INK)
        self.disc(x,y,r,GOLD)
        for a in np.arange(32)*TAU/32:
            self.disc(round(x+(r+3)*np.cos(a)),round(y+(r+3)*np.sin(a)),1,PALE)

    # Almond eyes always face out of the picture even on a profile.
    def eye(self, x, y, r):
        h = r//2
        self.shape((x-r,y,x-r//2,y-h,x,y-h-1,x+r//2,y-h,x+r,y,
                    x+r//2,y+h,x,y+h+1,x-r//2,y+h), PALE)
        self.disc(x,y,h,GOLD,INK)
        self.disc(x,y,h//2+1,INK)
        self.disc(x-1,y-2,max(0,r//10),PALE)

    # A stepped plinth grounds the central figure.
    def plinth(self):
        self.shape((13,113,21,106,106,106,114,113), RED,GOLD)
        self.line((16,115,112,115))
        for x in range(24,109,10):
            self.line((x-2,109,x,112,x+2,109), PALE)

    # Chip at pigment boundaries without erasing the small facial marks.
    def finish(self, number):
        p = np.asarray(self.im)
        for y in range(self.h//128):
            for x in range(self.w//128):
                k = p[128*y:128*y+128,128*x:128*x+128]
                b = Brush(701+number*10+y*3+x)
                grain = b.n(38)*.45+b.n()*.22
                damage = b.n(6)*.63+b.n(20)*.24+grain*.47
                old = limestone(7+number+x+3*y,2,3)
                _, gap, _, _ = b.stone(3,4, np.indices(k.shape)[1]+b.n(23)*2,
                                       np.indices(k.shape)[0]+b.n(19)*2)
                plaster = np.clip((damage-.72)*1.65,0,1)
                plaster = np.maximum(plaster, .56*(gap < .029))
                a = tone(PIGMENT[k], 12*grain+7*b.n(8))
                a = mix(a, old, np.where(k == WALL, 1, plaster))
                gilt = (k == GOLD) & (plaster < .3) & (grain > .23)
                suffix = '' if self.w == 128 else f'_{y*3+x+1}'
                yield tile(f'mural_{number:02d}'+suffix, a, np.where(gilt,16,0))


# Make all five feet read against a band of bare ground.
def hound():
    f = Fresco()
    f.halo(41,44,26)
    for i in range(5):
        x = 34+i*15
        far = i%2
        f.shape((x-4,61,x+7,63,x+5,78,x+9,87,x+5,99,x+5,106,
                 x-9,106,x-6,101,x-2,99,x-1,89,x-6,80), BLUE if far else PALE)
        f.line((x-3,95,x+5,95),GOLD,3)
        f.line((x-2,100,x+4,100),RED)
    f.shape((31,44,45,34,61,49,97,45,102,54,98,71,87,79,63,72,
             44,78,28,68),PALE)
    f.shape((49,46,61,51,95,49,91,65,80,72,69,65,59,71,48,62),RED,GOLD)
    for x in (59,72,85):
        f.star(x,58,5)
    f.shape((18,42,30,39,39,21,45,33,56,21,54,44,44,57,33,62,
             19,58,29,55,17,52),NIGHT,GOLD)
    f.line((20,49,32,48,38,52,27,54),PALE,2)
    f.eye(37,41,6)
    f.line((32,66,43,61,55,49),GOLD,4)
    f.disc(45,68,4,RED,GOLD)
    f.star(88,26,8)
    f.plinth()
    return f


# Negative space separates the folded double wings, even in the smallest copy.
def flock():
    f = Fresco()
    f.halo(64,59,32)
    f.disc(64,59,28,NIGHT)
    for x,y,w in ((29,18,13),(98,18,13),(64,34,43),(33,67,19),(95,67,19),(64,77,25)):
        f.shape((x-w,y,x-7,y+w//3,x,y+w//2,x+7,y+w//3,x+w,y,
                 x+w//2,y+w*4//7,x,y+w,x-w//2,y+w*4//7),PALE,INK)
        f.shape((x-w+4,y+4,x,y+w//2+2,x+w-4,y+4,x,y+w-3),BLUE,GOLD)
        f.line((x,y+w//2+2,x,y+w-2),RED,2)
    f.star(64,20,6)
    for x in (24,40,88,104):
        f.star(x,100,4)
    f.plinth()
    return f


# A severe frontal mask partly covered by a scalloped dark crescent.
def judge():
    f = Fresco()
    f.halo(64,60,40)
    f.disc(64,60,36,PALE,INK)
    f.disc(76,55,30,BLUE,INK)
    f.disc(67,58,29,PALE)
    f.shape((34,46,49,36,65,42,78,36,97,48,77,43,64,48,50,43),NIGHT)
    for x in (49,78):
        f.eye(x,52,11)
        f.line((x-6,60,x,72,x+6,60),OCHRE,2)
    f.line((64,49,59,68,68,68),INK,2)
    f.shape((47,74,63,78,80,74,73,83,63,85,54,82),RED)
    f.line((51,77,63,81,76,77),PALE)
    for x in (22,106):
        f.star(x,21,7)
        f.star(x,99,4)
    f.plinth()
    return f


# Tapered gold rays and a five-tined crown surround the single eye.
def crown():
    f = Fresco()
    f.halo(64,68,31)
    for i in range(16):
        a = TAU*i/16
        points = [(64+int(r*np.cos(t)),68+int(r*np.sin(t)))
                  for r,t in ((27,a-.14),(48-i%2*8,a),(27,a+.14))]
        f.shape(points,GOLD if i%2 == 0 else RED,INK)
    f.disc(64,68,27,SEA,GOLD)
    f.disc(64,68,23,NIGHT,INK)
    f.eye(64,68,23)
    f.shape((40,39,34,16,49,28,52,15,61,27,64,10,68,27,77,15,80,28,
             94,16,87,39),GOLD)
    f.line((41,35,87,35),RED,3)
    for x in (46,55,64,73,82):
        f.disc(x,35,1,PALE)
    return f


# The maw encloses a second, much smaller scene at sea.
def fish():
    f = Fresco()
    f.halo(63,62,44)
    f.shape((12,47,34,52,46,32,64,19,81,32,94,52,116,47,108,77,
             91,93,65,106,36,93,19,77),SEA)
    for x in (43,85):
        f.eye(x,49,10)
    f.shape((24,61,48,66,64,62,80,66,104,61,93,84,64,101,35,84),INK,GOLD)
    for x in range(32,98,8):
        y = 65+int(2*np.sin((x-30)*.11))
        f.shape((x-3,y,x+3,y,x,y+9),PALE,None)
    f.shape((47,81,79,81,72,87,56,87),RED,GOLD)
    f.line((62,71,62,81),GOLD)
    f.shape((64,70,74,79,64,79),PALE,None)
    for x in range(18,112,15):
        f.line((x-6,107,x,111,x+7,107),GOLD,2)
    return f


# Each uniform carries a different inlaid three-stroke badge.
def host():
    f = Fresco()
    f.halo(64,36,22)
    for x,y in ((31,43),(97,43),(64,29)):
        f.shape((x-11,y+18,x+11,y+18,x+9,94,x+14,105,x-14,105,x-9,94),PALE)
        f.shape((x-15,y+21,x,y+13,x+15,y+21,x+10,y+46,x-10,y+46),BLUE,GOLD)
        f.disc(x,y+9,10,PALE,INK)
        f.line((x-8,y+8,x+8,y+8),INK,4)
        f.shape((x-9,y+4,x-13,y-13,x+13,y-13,x+9,y+4),RED,GOLD)
        f.star(x,y-5,5)
        f.line((x-10,92,x+10,92),OCHRE,3)
        f.line((x-14,94,x-14,y+8),GOLD,2)
        f.shape((x-17,y+11,x-14,y-5,x-11,y+11),PALE)
        points = {31:(-6,28,-6,39,6,39,6,28),64:(-6,39,-6,28,6,28,6,39),
                  97:(-6,40,-6,34,6,34,6,26)}[x]
        badge = [(x+u,y+v) for u,v in zip(points[::2],points[1::2])]
        f.line(badge,GOLD,2)
        f.disc(*badge[0],2,PALE)
    f.plinth()
    return f


# Fingers curl back around a gold disk like pollarded branches.
def wood():
    f = Fresco()
    f.halo(63,39,21)
    f.shape((21,106,44,94,49,77,32,67,22,53,14,50,15,44,25,44,43,56,
             34,38,29,21,34,16,41,36,50,46,47,25,51,12,57,13,57,33,
             64,44,65,21,74,11,79,14,74,25,75,46,85,32,89,19,96,19,94,39,
             86,61,74,77,79,94,104,106),SEA,GOLD)
    for x in range(49,79,7):
        f.line((x-6,101,x,86,x-2,73),NIGHT,2)
    for y in (76,82,88):
        f.line((47,y,63,y+3,78,y),GOLD,2)
    f.eye(63,58,13)
    for x,y in ((21,30),(104,57),(32,84),(97,82)):
        f.star(x,y,6)
    f.plinth()
    return f


# Doors within doors have no suggestion of a receding floor.
def palace():
    f = Fresco()
    f.halo(64,43,28)
    for x,y,w in ((29,48,16),(99,48,16),(64,30,22)):
        f.shape((x-w,y,x+w,y,x+w,106,x-w,106),PALE)
        f.shape((x-w-3,y,x,y-20,x+w+3,y),RED,GOLD)
        for i in (-1,1):
            u = x+9*i
            f.d.rectangle((u-4,y+6,u+4,y+18),NIGHT,OCHRE)
            f.line((u,y+7,u,y+17),GOLD)
        for i in range(3):
            v = y+23+6*i
            f.shape((x-w+3+i*4,106,x-w+3+i*4,v+6,x,v,
                     x+w-3-i*4,v+6,x+w-3-i*4,106), (BLUE,RED,INK)[i],GOLD)
    f.star(64,79,8)
    f.plinth()
    return f


# Folds run down past two enormous, empty palms.
def queen():
    f = Fresco()
    f.halo(64,44,31)
    f.shape((24,114,37,84,44,39,53,25,75,25,84,39,91,84,104,114),BLUE,GOLD)
    f.shape((39,115,53,55,75,55,89,115),RED,GOLD)
    for x in range(49,84,8):
        f.line((64+(x-64)//2,68,x,112),OCHRE,2)
    f.d.ellipse((49,26,79,62),INK,GOLD,2)
    f.d.ellipse((53,31,75,59),PALE)
    f.shape((46,33,39,14,54,24,64,10,74,24,89,14,82,33),GOLD)
    f.star(64,24,6,RED)
    for side in (-1,1):
        arm = [(64+side*x,y) for x,y in ((19,57),(33,65),(41,78),(45,49),(51,47),
                                           (48,93),(39,102),(25,89),(17,76))]
        f.shape(arm,PALE,INK)
        for i in range(4):
            x = 64+side*(43+i*3)
            f.line((x,52,x+side*(i-2),39+abs(i-1)*2),PALE,2)
        f.line((64+side*45,54,64+side*36,48),PALE,3)
        f.line((64+side*42,62,64+side*51,62),GOLD,4)
        f.star(64+side*15,90,5)
    f.disc(64,68,6,GOLD,INK)
    f.disc(64,68,3,SEA)
    return f


# A kneeling figure either reaches out or lays one finger across the mouth.
def witness(f, x, sign, silent):
    y = 115
    # Reflect the whole pose to face the high central peak.
    def pose(*coords):
        return [(x+sign*a,y+b) for a,b in zip(coords[::2],coords[1::2])]
    f.shape(pose(-19,0,-12,-8,-11,-31,-4,-39,7,-32,5,-16,17,-7,16,0), RED if silent else BLUE,GOLD)
    f.line(pose(-13,-4,4,-4,9,-6),OCHRE,2)
    f.disc(x,y-40,9,GOLD,INK)
    f.shape(pose(-4,-44,6,-44,10,-38,7,-38,6,-32,-2,-32),PALE)
    f.disc(x+sign*4,y-41,1,INK)
    f.shape(pose(-11,-21,-9,-40,-3,-48,6,-48,10,-44,0,-43,-3,-34),BLUE,INK)
    f.line(pose(-5,-27,6,-17,11,-24,7,-35) if silent else
           pose(-5,-27,7,-17,19,-26,24,-37),PALE,4)
    if silent:
        f.line(pose(7,-32,7,-39),PALE,2)
    else:
        f.line(pose(21,-32,20,-39),PALE,2)


# Compose the mountain frieze and the recumbent profile on one six-tile ground.
def great():
    f = Fresco(384,256)
    f.halo(192,55,39)
    for x,y in ((23,39),(55,22),(83,36),(119,21),(264,25),(300,40),(331,19),(357,49)):
        f.star(x,y,6)
    for x,y,w in ((59,45,64),(329,52,71),(111,37,72),(272,39,66),(192,22,94)):
        f.shape((max(x-w,12),120,x-w//3,y+32,x,y,x+w//3,y+39,min(x+w,372),120),BLUE,GOLD)
        f.shape((x-w//3,y+32,x,y,x+w//3,y+39,x+8,y+29,x-1,y+42,x-8,y+22),PALE,INK)
        f.line((x-5,y+44,x-18,90,x-25,113),NIGHT,4)
    for x in (51,97,143,241,287,333):
        witness(f,x,1 if x < 192 else -1,x < 192)
    f.line((12,120,371,120),GOLD,3)
    f.line((12,125,371,125),RED,4)
    f.halo(80,185,50)
    f.shape((50,236,40,212,41,180,62,161,91,163,111,148,115,163,134,164,136,175,
             148,183,157,160,201,144,254,157,290,142,352,167,367,235),SEA)
    f.shape((30,219,47,187,45,171,60,151,82,149,97,158,115,143,112,162,
             124,159,126,167,136,165,142,185,132,193,152,212,166,238,57,238),PALE)
    f.shape((22,229,27,178,51,148,82,144,62,161,72,174,64,195,84,202,102,199,
             121,183,143,179,171,194,204,232,184,240,30,240),NIGHT,GOLD)
    for i in range(5):
        y = 190+i*8
        f.line((36,y+6,47,y-8,68,y+9,96,y+16,136,y-4,158+i*9,y+7),BLUE,3)
    f.line((76,163,84,175,98,180),INK,4)
    f.line((86,161,97,173,104,174),RED,2)
    f.line((123,164,125,175,135,170),INK,2)
    f.shape((154,184,190,143,245,153,282,136,363,161,371,238,193,238),RED,GOLD)
    for i in range(7):
        x = 190+i*25
        f.line((x,158,x+19,202,x+41,236),OCHRE,4)
        f.line((x+7,163,x+26,202,x+48,236),GOLD)
    f.shape((362,194,281,184,254,166,228,160,215,146,204,149,211,163,185,154,
             173,154,164,162,181,174,175,181,196,197,239,198,268,212,366,231),PALE)
    for i in range(3):
        f.line((175+i*3,161+i*9,191+i*3,171+i*9,214+i*3,174+i*9),OCHRE,2)
    f.shape((261,167,278,178,272,216,254,207),GOLD)
    f.disc(266,191,6,SEA,INK)
    for x in range(22,370,16):
        f.star(x,242,4)
    return f


# Keep the sequence fixed, with the six sections in English reading order.
def paintings():
    for i, subject in enumerate((hound, flock, judge, crown, fish, host, wood, palace, queen, great), 1):
        yield from subject().finish(i)
