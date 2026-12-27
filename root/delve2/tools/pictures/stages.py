"""The mountain and the nursery. One course of slate with glass in the
fractures, old headings above the walk, and a bed made up for a giant.
The taller objects are cut from painted sheets so the sight lines and
hiding places on the floor remain exactly as built.
"""
import math

import numpy as np
from PIL import Image, ImageDraw

from .paint import Brush, X, Y, ramp, tile, tone, mix
from .house import panels, paper


# Break long blue facets across the grain with one narrow line of beryl.
def slate():
    b = Brush(291)
    slope = b.n(5, 5)*3 + b.n(14)*.68
    rock, gap, u, v = b.stone(5, 7, X+slope, Y + 7*np.sin(X*np.pi/64) + slope)
    l = .53 + rock*.30 - v*.19 + u*.11 + b.n(20, 28)*.03 + b.n()*.022
    l += (gap < .095) * np.where(v < 0, .15, -.12) - .24*(gap < .035)
    c = ramp('191a34 354467 647791 95aab2 c1d0c5', l)
    vein = (gap < .067) & (b.n(4, 3) > 1.12)
    c[vein] = [86, 231, 211]
    return tile('blue_slate', c, np.where(vein, 16, 0))


# The gallery is crossed by boards and diagonals, visibly closed to the player.
def heading():
    a = Image.new('RGB', (128, 128))
    d = ImageDraw.Draw(a)
    d.polygon([(13,95),(14,34),(32,13),(90,9),(112,29),(115,97)], '#21192c')
    for x, y, w in ((23,24,8),(32,33,6),(39,39,4)):
        d.line([(x,93),(x,y+10),(x+12,y),(116-x,y),(128-x,y+10),(128-x,93)],
               '#995038', w)
        d.line([(x+2,90),(x+2,y+11),(x+12,y+2),(116-x,y+2)], '#e48a47', 2)
    d.rectangle((40,70,90,90), '#914138')
    for x in (13,105):
        d.rectangle((x,24,x+9,100),'#57323a')
        d.rectangle((x,23,x+2,98),'#bc764d')
    for y in (19,77,93):
        d.rectangle((6,y,121,y+8),'#522d30')
        d.rectangle((6,y,121,y+2),'#ce8453')
    for x in (14,48,80,109):
        d.line((x,68,x,99),'#3e2630',5)
        d.line((x,100,64,120),'#573432',5)
    d.line((4,67,124,67),'#ebae68',3)
    d.line((64,34,64,46),'#100f1d',3)
    d.rectangle((59,47,69,59),'#ffe98b')
    d.line((60,60,68,60),'#cd6a28',2)
    c = np.asarray(a)
    return tile('high_heading', tone(c, 16 + Brush(92).n(20, 50)*6),
                np.where(c[:,:,1] > 200, 24, 0), ~c.any(axis=2))


# A star with a long point at the top, also used in the pieced coverlet.
def star(d, x, y, r, ink):
    d.polygon([(x+math.sin(i*math.pi/5)*r*(.43 if i%2 else 1),
                y-math.cos(i*math.pi/5)*r*(.43 if i%2 else 1))
               for i in range(10)], ink)


# Two incomplete crayon circles and a sleepy face in the lower left pane.
def moon():
    b = Brush(209)
    sky = ramp('262046 3a4986 7495c6 c0cbd4', .25+Y*.004+b.n(8,4)*.042)
    a = Image.fromarray(sky.astype('B'))
    d = ImageDraw.Draw(a)
    for x,y,w in ((82,23,8),(108,44,6),(91,80,5),(34,27,8),(70,103,4),(16,74,4)):
        star(d,x,y,w,'#ffe5a1')
    d.ellipse((22,44,65,88),'#ffe09a')
    d.arc((19,43,66,89),12,253,'#ffffcf',2)
    d.arc((20,46,67,86),209,353,'#ffffcf',2)
    d.arc((29,60,39,66),10,175,'#7e4436',2)
    d.arc((46,59,55,65),10,175,'#7e4436',2)
    d.arc((33,65,51,79),12,158,'#7e4436',2)
    d.line((28,70,34,69),'#e99969',3)
    d.line((52,68,56,67),'#e99969',3)
    for i in range(11):
        x = i*14 - 7
        y = 99+(i*7)%13
        d.ellipse((x-19,y-10,x+19,y+16),'#8894bd')
    return tile('sleepy_moon', tone(np.asarray(a), b.n(27,97)*6))


# Stars alternate with plain squares. Deep parallel folds fall down the side.
def quilt():
    a = Image.new('RGB',(128,128))
    d = ImageDraw.Draw(a)
    for i in range(4):
        for j in range(4):
            x,y = 32*i,32*j
            dark = (i+j)%2
            d.rectangle((x,y,x+31,y+31), '#455679' if dark else '#ba5362')
            if dark:
                star(d,x+16,y+16,13,'#f7c881')
            else:
                d.polygon([(x+1,y+16),(x+16,y+1),(x+31,y+16),(x+16,y+31)], '#df9273')
            for k in range(4,32,6):
                d.line((x+k,y+2,x+k+2,y+2),'#f5c191')
                d.line((x+2,y+k,x+2,y+k+2),'#f5c191')
    b = Brush(53)
    seam = np.sin(X*np.pi/16+.44*b.n(6,3))
    return tile('star_quilt', tone(np.asarray(a), 19*seam + b.n()*6))


# Bulging pillow, gathered sheet and turned posts, in a single silhouette
# seen over the three steps of the bed. The highest post is on the right.
def bed():
    a = Image.new('RGB',(128,128))
    d = ImageDraw.Draw(a)
    d.polygon([(9,120),(10,65),(18,66),(45,59),(79,56),(103,44),
               (118,38),(118,122)],'#753a39')
    d.line([(10,65),(18,66),(45,59),(79,56),(103,44),(118,38)], '#e9a461',3)
    for x in range(16,118,9):
        y = int(68-27*(x/126)**3)
        d.rectangle((x,y,x+4,116),'#522a39')
        d.line((x+5,y,x+5,116),'#bd7956',1)
    d.polygon([(64,95),(75,61),(85,54),(105,51),(118,43),(113,65),(117,83),(112,94)],
              '#ffe4b6')
    d.polygon([(74,69),(83,71),(113,59),(109,74),(114,84),(68,96)],'#cc897b')
    d.polygon([(9,98),(23,87),(77,76),(91,82),(115,78),(116,127),(9,127)],'#cf706c')
    d.line([(9,98),(23,87),(77,76),(91,82),(115,78)], '#ffe2a4',4)
    for x in range(20,115,13):
        star(d,x,102-(x//13),5,'#ffe097')
    for x,y in ((8,52),(119,22)):
        d.rectangle((x-4,y,x+4,127),'#73383a')
        d.line((x-2,y,x-2,127),'#d89359',2)
        d.ellipse((x-7,y-20,x+7,y),'#ecb468')
        d.ellipse((x-6,y-16,x+4,y-1),'#b96244')
        d.ellipse((x-4,y-17,x-1,y-12),'#ffe6a4')
        for h in (y+2,y+9,80,84):
            d.rectangle((x-5,h,x+5,h+2),'#e49056')
    c = np.asarray(a)
    return tile('high_bed',tone(c,Brush(15).n(42,16)*6),holes=~c.any(axis=2))


# A whole wall in one drop, from the gilded cornice to the skirting.
# Drag the shadow of a turned spindle up through the print, widening
# toward its pommel. Let the light escape above the horizontal rail.
def spindle():
    block = paper(23)
    oak = panels()
    base = mix(block, oak, Y >= 101)
    base = mix(base, oak, Y < 7)
    base = mix(base, np.array([218, 149, 76]), (Y == 6) | (Y == 102))
    x = abs((X + 6*np.sin(Y/59) + 16)%32 - 16)
    width = 3 + 4*np.exp(-((Y-45)/7)**2) + 1.5*np.sin(Y/9)
    cap = np.hypot(x, Y-22)
    shade = np.minimum(np.maximum(x-width, 22-Y), cap-7)
    shade = np.minimum(shade, abs(Y-34)-2.7)
    shadow = np.clip(.5-shade/5, 0, 1) * np.clip((117-Y)/37, 0, 1)
    return tile('rose_shadow', mix(base, base*[.42,.49,.74], shadow))


# Silver specks remain visible when the transparent parts of the panel
# have been discarded at distance. Keep them away from the outer edges.
def dust():
    b = Brush(620)
    particles = Image.new('L', (128,128))
    d = ImageDraw.Draw(particles)
    for _ in range(48):
        x = int(b.rng.uniform(11,116))
        y = int(b.rng.uniform(4,124))
        d.rectangle((x,y,x+1,y+2),fill=255)
    return tile('ore_dust', ramp('526b79 eac799', .32+b.n(10)*.17),
                holes=np.asarray(particles)==0)


# A brass cage bright along its edges, blue-green panes in the centre.
# Leave the glass dark enough to respond when the lamp comes on.
def cage():
    b = Brush(414)
    u = abs(X%64-32)
    d = np.maximum((u-18)*2, abs(Y-64)-44)
    glass = ramp('203043 528386 c1dacf', .37 + .22*np.sin((X*2+Y)*.07))
    brass = ramp('4a2834 b26739 ffdb87', .63+.23*np.sin(X*.71))
    c = mix(glass, brass, d >= 0)
    bolts = np.hypot(u-22, abs(Y-64)-53) < 4
    edges = (abs(d) < 2) | bolts | (abs(Y-64)>60)
    c[edges] = [243,190,107]
    return tile('load_band', tone(c, b.n(19,44)*6), np.where(edges,16,0))


# Register these pages last so old regions keep their permanent indices.
def paintings():
    yield slate()
    yield heading()
    yield moon()
    yield quilt()
    yield bed()
    yield spindle()
    yield dust()
    yield cage()
