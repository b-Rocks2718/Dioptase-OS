"""Loose things in the car. Keep the same inks in the stamps on the cards,
the roller pen on the labels, and the pencil grid on the folded map.
"""
import math
import random
from PIL import Image, ImageDraw
from .dash import PLACES, REGIONS, SPEAKERS, badge
from .typecase import PEN, CREAM, RED, INK, CLEAR, dots, tint, write

GREEN = '#227766'
PAPER = '#ffddaa'
TITLES = ['Coast','Corniche','Port','City Neon','Underpass','Steel','Flats',
          'Rain Glass','Pass','Gallery','Drowned','Old Road','Ring','Sunrise']


# The roads and land move as the sheet is panned or enlarged. Only
# registration crosses, folds and the index frame stay on the paper.
def paper():
    a = Image.new('RGBA',(320,236),'#eeddba')
    d = ImageDraw.Draw(a)
    rng = random.Random(148)
    for y in range(34,211,24):
        for x in range(40,304,24):
            d.line((x-1,y,x+1,y),'#ccbb99')
            d.line((x,y-1,x,y+1),'#ccbb99')
    for x in (0,79,162,241,319):
        d.line((x-1,0,x-1,235),'#ccbb99')
        d.line((x,0,x,235),CREAM)
    for y in (0,114,235):
        d.line((0,y-1,319,y-1),'#ccbb99')
        d.line((0,y,319,y),CREAM)
    for i in range(1200):
        x,y = rng.randrange(320),rng.randrange(236)
        if i%3 == 0:
            x = rng.choice([0,79,162,241,319])+int(rng.gauss(0,2.5))
        if i%3 == 1:
            y = rng.choice([0,114,235])+int(rng.gauss(0,2.5))
        d.point((x,y),rng.choice(['#ddccaa','#ccbb99',CREAM]))
    frame = '#aa8866'
    d.rectangle((14,10,305,211),outline=frame)
    d.rectangle((16,12,303,209),outline='#ccbb99')
    for i in range(8):
        y = 23+25*i
        for x in (5,310):
            a.alpha_composite(dots(str(i+1),frame),(x,y-4))
        if i:
            for x in (12,303):
                d.line((x,y-13,x+4,y-13),frame)
    for i,c in enumerate('ABCDEFGHIJKL'):
        x = 28+i*24
        a.alpha_composite(dots(c,frame),(x-3,1))
        if i:
            d.line((x-12,8,x-12,12),frame)
            d.line((x-12,209,x-12,213),frame)
    return a


# Each drawing is optically centred on the route point. The last five
# stand for different obstructions, even with the same red pen.
def marks():
    for name,c in [('station',GREEN),('station_off',PEN)]:
        a = Image.new('RGBA',(15,15))
        d = ImageDraw.Draw(a)
        d.rectangle((2,1,9,12),c)
        d.rectangle((3,3,8,6),CREAM)
        d.line((1,13,10,13),c,2)
        d.line([(8,9),(11,9),(11,11),(13,10),(13,5),(11,3)],c,2)
        if c == PEN:
            d.line((1,13,13,1),RED,2)
        yield name,a
    for name in ['film','cassette','paint','lamp','valve','postcard',
                 'gate_mesh','gate_steel','gate_water','gate_gap','gate_lamp','done']:
        a = Image.new('RGBA',(15,15))
        d = ImageDraw.Draw(a)
        if name == 'film':
            d.ellipse((1,1,12,12),PEN)
            for x,y in [(4,4),(4,8),(8,4),(8,8)]:
                d.ellipse((x-1,y-1,x+1,y+1),CREAM)
            d.line((6,12,14,12),PEN,2)
        elif name == 'cassette':
            d.rectangle((0,2,14,12),PEN)
            d.rectangle((2,4,12,9),CREAM)
            for x in [4,10]:
                d.ellipse((x-1,5,x+1,7),PEN)
            d.line((4,11,10,11),CREAM)
        elif name == 'paint':
            d.arc((3,0,11,11),170,360,PEN,2)
            d.rectangle((2,5,12,13),CREAM,PEN,2)
            d.line([(3,6),(11,6),(11,9),(9,8),(6,11),(5,7)],RED,2)
        elif name.endswith('lamp'):
            c = GREEN if name == 'lamp' else RED
            d.ellipse((3,1,11,10),CREAM,c,2)
            d.line((5,11,9,11),c,2)
            d.line((6,14,8,14),c)
            d.line((7,5,7,9),c)
        elif name == 'valve':
            d.ellipse((1,1,13,13),None,PEN,2)
            for x,y in [(1,7),(7,1),(3,3),(3,11)]:
                d.line((x,y,14-x,14-y),PEN,2)
        elif name == 'postcard':
            d.rectangle((0,2,14,12),CREAM,PEN)
            d.rectangle((2,4,12,10),'#77bbcc')
            d.polygon([(2,10),(5,6),(8,9),(11,7),(12,8),(12,10)],GREEN)
            d.rectangle((9,4,10,5),RED)
        elif name == 'gate_water':
            for y in [4,8,12]:
                d.line([(1,y),(4,y-2),(8,y),(11,y-2),(14,y)],RED,2)
        elif name == 'gate_gap':
            d.line([(1,12),(1,7),(5,5),(5,9)],RED,2)
            d.line([(9,9),(9,5),(13,7),(13,12)],RED,2)
        elif name == 'done':
            d.line([(2,7),(6,12),(13,2)],GREEN,3)
        else:
            d.rectangle((1,3,13,11),None,RED,2)
            if name == 'gate_mesh':
                for x in range(2,11,4):
                    d.line([(x,4),(x+4,10),(x+4,4),(x,10)],RED)
            else:
                d.line((2,7,12,7),RED,2)
        yield name,a
    for i in range(1,8):
        a = Image.new('RGBA',(15,15))
        ImageDraw.Draw(a).ellipse((0,0,14,14),None,RED,2)
        a.alpha_composite(tint(badge(i),PEN),(3,3))
        yield 'rival_'+SPEAKERS[i],a
    for i in range(16):
        a = Image.new('RGBA',(19,19))
        s,c = math.sin(i*math.pi/8),math.cos(i*math.pi/8)
        pts = [(9+round(x*c-y*s),9+round(x*s+y*c))
               for x,y in [(0,-9),(6,6),(0,3),(-6,6)]]
        ImageDraw.Draw(a).polygon(pts,RED,INK)
        yield 'arrow_'+str(i),a


# The rust and coffee marks have transparent centres to keep roads legible.
def stationery():
    yield 'map_paper',paper()
    a = Image.new('RGBA',(54,51))
    rng = random.Random(66)
    for i in range(400):
        t = rng.uniform(-2.6,3.2)
        r = 23+rng.gauss(0,.8)
        ImageDraw.Draw(a).point((26+1.05*r*math.cos(t),25+r*math.sin(t)),
                                rng.choice(['#cc9966','#bb8866','#ddaa77']))
    yield 'map_coffee',a
    a = Image.new('RGBA',(12,27))
    d = ImageDraw.Draw(a)
    for dx,c in [(1,PEN),(0,'#99aaaa')]:
        d.line([(2+dx,20),(5+dx,2),(7+dx,1),(10+dx,2),(6+dx,24),(3+dx,25),
                (dx,23),(3+dx,7),(6+dx,6),(7+dx,8),(5+dx,19)],c)
    yield 'map_clip',a
    for name,title in zip(PLACES,REGIONS):
        yield 'map_name_'+name,tint(write(title,dots,1),'#775544')


# The car from the side, to try a tin on. The body is grey, for the game gives
# it the colour; glass, wheels and the door from another car keep their own.
def coupe():
    a = Image.new('RGBA',(88,30))
    d = ImageDraw.Draw(a)
    d.polygon([(2,20),(3,16),(17,13),(31,12),(41,5),(58,4),(70,9),(84,11),
               (86,14),(86,21),(80,23),(6,23)],'#dddddd')
    d.polygon([(2,19),(86,18),(86,21),(80,23),(6,23)],'#888888')
    d.line([(4,16),(17,14),(84,13)],'#ffffff')
    d.line([(41,5),(58,4),(70,9)],'#ffffff')
    yield 'coupe_paint',a
    a = Image.new('RGBA',(88,30))
    d = ImageDraw.Draw(a)
    d.polygon([(34,11),(42,6),(48,6),(48,11)],'#223344')
    d.polygon([(51,6),(57,6),(65,10),(65,11),(51,11)],'#223344')
    d.line([(37,10),(42,7)],'#667788')
    d.polygon([(32,14),(47,13),(47,20),(32,21)],'#889999')
    d.line([(32,14),(47,13)],'#aabbbb')
    d.line([(38,15),(42,15),(40,19)],'#eeeeee')
    d.rectangle((2,16,4,18),'#ffdd88')
    d.rectangle((84,13,86,15),'#ee3322')
    d.line((6,23,80,23),'#222222')
    for x in (19,68):
        d.pieslice((x-8,15,x+8,31),180,360,'#111122')
        d.ellipse((x-6,17,x+6,29),'#111111')
        d.ellipse((x-3,20,x+3,26),'#99aaaa')
        d.ellipse((x-1,22,x+1,24),'#333344')
    yield 'coupe_rest',a


# The label area is clear of the spools, so the same shell takes every tape.
def tapes():
    a = Image.new('RGBA',(64,40))
    d = ImageDraw.Draw(a)
    d.rounded_rectangle((0,0,63,39),3,'#443344',INK,2)
    d.rectangle((3,2,60,28),INK)
    d.rectangle((4,3,59,16),CREAM)
    d.rectangle((17,18,46,26),'#665566')
    d.rectangle((26,19,37,25),INK)
    d.rectangle((29,19,33,25),'#bb8877')
    for x in (16,47):
        d.ellipse((x-5,17,x+5,27),CREAM)
        d.ellipse((x-3,19,x+3,25),INK)
        d.line((x,18,x,26),CREAM)
        d.line((x-4,22,x+4,22),CREAM)
    d.polygon([(8,39),(11,30),(52,30),(55,39)],'#665566',INK)
    for x in (15,23,40,48):
        d.ellipse((x-2,34,x+2,38),INK)
    for x in (3,60,31):
        d.point((x,32),'#ddccbb')
    yield 'cassette',a
    for i,title in enumerate(TITLES):
        a = Image.new('RGBA',(56,14),CREAM if i%2 else PAPER)
        d = ImageDraw.Draw(a)
        c = [RED,GREEN,'#cc7755',PEN,'#887799'][i%5]
        d.line((0,0,55,0),c)
        d.line((0,12,55,12),c,2)
        text = write(title)
        if text.width > 56:
            text = write(title,gap=-1)
        assert text.width <= 56, f'Cassette title {title} extends beyond the label'
        a.alpha_composite(text,((57-text.width)//2,2))
        yield 'label_'+title.lower().replace(' ','_'),a


# Eight small, flat travel prints. The same navy ink serves for cool
# shadows, deep water and the dark side of distant firs.
def postcard(i):
    navy,blue,sea,red,sun,white = '#223355','#335588','#229999','#dd4433','#ffbb44',CREAM
    a = Image.new('RGBA',(128,84),['#77ccdd','#ffbb77','#88ccee','#5599cc',
                                  '#4488bb','#ffaa88','#77ccdd','#5599cc'][i])
    d = ImageDraw.Draw(a)
    p,b,l = d.polygon,d.rectangle,d.line
    rng = random.Random(i)
    x = [89,40,98,28,23,72,85,78][i]
    d.ellipse((x-12,11,x+12,35),white if i in [1,5] else sun)
    for k in range(6):
        x,y = rng.randrange(-16,118),rng.randrange(15,40)
        l((x,y,x+rng.randrange(9,39),y),white)
    p([(0,45),(12,33),(27,38),(46,28),(68,44),(93,40),(116,29),(128,38),(128,60),(0,60)],blue)
    b((0,47,127,83),sea)
    for k in range(37):
        x,y = rng.randrange(128),rng.randrange(49,84)
        l((x,y,x+rng.randrange(3,18),y),rng.choice([white,navy,'#77ddcc']))
    if i == 0:
        p([(0,35),(13,42),(38,39),(66,56),(54,57),(58,64),(42,73),(27,76),(31,84),(0,84)],navy)
        p([(0,35),(43,40),(63,54),(25,48),(8,55)],GREEN)
        p([(26,43),(30,17),(37,17),(41,45)],white)
        b((29,23,38,28),red)
        b((28,34,39,39),red)
        b((27,16,40,19),navy)
        b((30,11,37,16),sun,navy)
        p([(27,11),(33,7),(40,11)],red)
        p([(79,62),(89,44),(89,61)],white)
        p([(78,64),(100,62),(94,67),(82,67)],red)
    elif i == 1:
        for x in range(2,128,9):
            y = rng.randint(23,44)
            b((x,y,x+8,50),blue)
            l((x,y,x,y+24),red,2)
        for x,y in [(6,34),(27,40),(54,20),(70,29),(84,12),(103,25)]:
            b((x,y,x+13,56),navy)
            b((x+2,y-2,x+8,y),navy)
            for v in range(y+2,55,4):
                l((x+2,v,x+10,v),sun if v%3 else sea)
            l((x,57,x,75),blue,3)
        for x in [22,105]:
            l((x,33,x,79),navy,4)
        for x in range(22,106):
            y = 54-round((x-64)**2/84)
            d.point((x,y),navy)
            if x%5 == 0:
                l((x,y,x,63),navy)
        b((0,61,127,65),navy)
        l((0,61,127,61),red)
    elif i == 2:
        for x,y in [(13,28),(45,18)]:
            l([(x,y-9),(x+7,y+4),(x+5,57)],navy,3)
            l([(x-8,y),(x+39,y-6),(x+38,y-3),(x-8,y+3)],red,3)
            l([(x-7,y),(x,y-9),(x+27,y-5)],navy)
            l((x+32,y-4,x+32,y+19),navy)
            l((x+8,y+12,x+21,56),navy,3)
        b((13,45,105,57),red)
        for x in range(25,98,14):
            b((x,45,x+11,51),sun if x%4 == 1 else sea)
        b((19,31,26,44),red)
        b((14,37,36,49),white)
        l((15,40,34,40),navy,2)
        p([(10,52),(78,52),(118,45),(103,66),(20,66)],navy)
        l((19,65,104,65),red,3)
    elif i == 3:
        b((0,47,127,83),white)
        p([(0,57),(118,50),(45,62),(0,63)],'#bbccbb')
        p([(0,78),(127,57),(127,63),(43,84),(0,84)],'#ddaa77')
        p([(13,29),(22,28),(34,37),(93,26),(110,30),(100,35),(30,45),(16,41)],navy)
        p([(37,38),(63,12),(75,10),(61,35),(89,48),(78,50)],white)
        l((32,39,104,28),red,3)
        p([(22,68),(111,52),(58,68),(118,68),(67,73),(50,71)],blue)
    elif i == 4:
        p([(0,61),(36,29),(46,33),(65,8),(87,32),(99,24),(128,50),(128,83),(0,83)],white)
        p([(24,50),(64,9),(55,28),(68,24),(26,65),(54,53),(16,79),(0,80),(0,67)],blue)
        p([(69,65),(100,24),(92,50),(122,37),(128,83),(28,83)],navy)
        l((0,47,127,10),navy,2)
        b((86,22,89,33),navy)
        d.rounded_rectangle((75,31,101,50),5,red,navy,2)
        for x in (78,86,94):
            b((x,35,x+5,41),white)
        for x in range(0,128,7):
            y = rng.randrange(51,74)
            p([(x-8,84),(x,y),(x+8,84)],navy)
    elif i == 5:
        p([(0,28),(60,49),(59,54),(0,48)],navy)
        p([(76,49),(128,33),(128,45),(77,53)],navy)
        for x in (10,32,48,83,104):
            w = 2+abs(x-65)//15
            y = 49-abs(x-65)//4
            b((x,y,x+w,y+16+w*3),navy)
            l((x,y,x,y+16+w*3),red)
        p([(0,77),(54,69),(27,78),(83,76),(113,67),(128,70),(128,84),(0,84)],navy)
    elif i == 6:
        b((0,45,127,83),GREEN)
        p([(0,84),(83,46),(110,46),(55,84)],navy)
        p([(40,84),(106,46),(114,46),(65,84)],white)
        for j in range(5):
            x,y = 42+j*13,82-j*7
            l((x,y,x+21,y),red,3)
        l((24,59,24,12),navy,3)
        for u in range(8):
            for v in range(5):
                y = 12+v*5+int(3*math.sin(u*.8))
                b((25+u*5,y,29+u*5,y+4),white if (u+v)%2 else navy)
    else:
        for x,y in [(104,38),(78,44),(51,53),(26,57),(4,69)]:
            b((x,y,x+24,y+19),white)
            p([(x-3,y),(x+7,y-7),(x+18,y-7),(x+25,y)],red)
            b((x,y,x+7,y+19),'#dd9966')
            for u in (x+10,x+18):
                b((u,y+4,u+3,y+11),blue)
        for x,y in [(113,14),(98,27),(85,20),(44,35),(14,43)]:
            d.ellipse((x-3,y,x+4,y+24),navy)
        p([(0,83),(80,61),(128,52),(128,84)],GREEN)
        p([(15,84),(116,54),(71,72),(84,84)],sun)
    d.rectangle((0,0,127,83),outline=CREAM,width=4)
    return a


# Leave sixty pixels at the left and the lower right of the back free for ink.
def cards():
    for i,title in enumerate(PLACES+['village']):
        yield 'postcard_'+title,postcard(i)
    a = Image.new('RGBA',(128,84),CREAM)
    d = ImageDraw.Draw(a)
    d.rectangle((0,0,127,83),outline='#ddbb99')
    d.line((65,6,65,78),'#cc9977')
    for y in range(39,78,11):
        d.line((72,y,119,y),'#ddbb99')
    d.rectangle((101,6,120,25),GREEN)
    for n in range(1,20,2):
        for x,y in [(101+n,6),(101+n,25),(101,6+n),(120,6+n)]:
            d.point((x,y),CREAM)
    d.polygon([(104,22),(111,9),(117,22)],CREAM)
    d.ellipse((88,9,105,26),outline=PEN)
    for y in (15,18,21):
        d.line((95,y,110,y-3),PEN)
    yield 'postcard_back',a


# Thick white borders with a raised lip along the emulsion and a thumb
# crease in the bottom corner. Keep every pixel in the aperture clear.
def prints():
    a = Image.new('RGBA',(88,71),'#ffffee')
    d = ImageDraw.Draw(a)
    d.line((0,0,86,0),'#ffffff')
    d.line((87,0,87,70,0,70),'#ccbb99')
    d.line((86,1,86,69,1,69),'#eeeedd')
    d.rectangle((3,3,84,63),'#bbbbbb')
    d.line((3,63,84,63,84,3),'#eeeedc')
    d.rectangle((4,4,83,62),CLEAR)
    d.polygon([(80,70),(87,63),(87,70)],CLEAR)
    d.polygon([(79,69),(86,62),(86,67),(84,69)],'#ddccaa')
    d.line((79,69,86,62),'#bbaa99')
    d.line((81,68,86,63),'#ffffff')
    yield 'photo_frame',a
    yield 'photo_large',a.resize((176,142),Image.Resampling.NEAREST)

    # Lead pencil skips on the lightly ruled reverse of a missing print.
    a = a.copy()
    d = ImageDraw.Draw(a)
    d.rectangle((4,4,83,62),'#ddccaa')
    for y in range(11,60,9):
        d.line((6,y,81,y),'#ccbb99')
    curve = [(34,25),(35,20),(39,17),(45,16),(50,18),(53,21),
             (52,26),(48,30),(42,34),(41,38),(41,41)]
    d.line([(x+1,y+1) for x,y in curve],'#bbaa88',4)
    d.line(curve,'#777777',3)
    d.line([(x-1,y) for x,y in curve],'#555566')
    d.ellipse((38,46,42,50),'#555566')
    d.line((38,50,40,51),'#888877')
    d.point((40,47),'#999988')
    yield 'photo_empty',a

    a = Image.new('RGBA',(18,13))
    d = ImageDraw.Draw(a)
    d.rounded_rectangle((0,2,17,12),2,INK)
    d.rectangle((2,1,5,2),INK)
    d.rectangle((6,0,12,3),INK)
    d.rectangle((7,1,11,3),'#ccddee')
    d.rectangle((1,3,16,10),'#ddddee')
    d.rectangle((1,6,16,10),PEN)
    d.rectangle((14,4,15,5),'#ff6633')
    d.line((2,4,4,4),'#ffffff')
    d.ellipse((4,3,13,12),INK)
    d.ellipse((5,4,12,11),'#aabbcc')
    d.ellipse((6,5,11,10),'#223355')
    d.line((7,7,8,6),'#ffffff')
    d.point((10,9),'#55ccdd')
    yield 'camera',a


# A hand-cut piece of slate in a wooden frame. Leave two ruled spaces for
# the times, with the older row bleached and streaked by the weather.
def slate():
    a = Image.new('RGBA',(80,44))
    d = ImageDraw.Draw(a)
    d.polygon([(0,1),(77,0),(79,42),(2,43)],'#331122')
    d.polygon([(1,2),(76,1),(78,40),(3,42)],'#995544')
    d.line((1,2,75,1),'#ffbb77')
    d.line((2,3,3,40),'#ff9966')
    d.line((5,40,76,39),'#cc8855')
    d.polygon([(4,4),(73,3),(75,37),(5,38)],'#112233')
    d.line((4,4,73,3),'#111122')
    rng = random.Random(751)
    for _ in range(55):
        x,y = rng.randrange(6,70),rng.randrange(5,35)
        d.line((x,y,x+2,y),'#223344')
    for x in (24,31,47,48,62,69):
        d.line((x,5,x-1,rng.randrange(10,19)),'#334455')
    for x,y in ((3,3),(75,2),(4,40),(76,39)):
        d.point((x,y),'#ffffbb')
        d.point((x,y+1),'#442233')
    d.line((8,21,71,20),'#889999')
    d.line((34,22,50,22),'#445566')
    d.line((21,6,22,35),'#556677')
    d.line([(10,17),(10,9),(14,9),(16,11),(15,13),(11,13),(15,17)],'#bbccbb',2)
    d.point((18,17),'#ccddcc')
    d.line([(10,27),(17,27),(13,34)],'#ffdd88',2)
    d.line((11,31,16,31),'#ffdd88')
    d.line((58,38,66,38),CREAM,2)
    return a


# Two states of the same flag, and chunky digits doubled from the radio
# matrix. The smaller decimal point leaves a little air before hundredths.
def daylight():
    for state in (0,1):
        a = Image.new('RGBA',(15,15))
        d = ImageDraw.Draw(a)
        d.line((3,1,3,13),INK,2)
        d.line((1,13,6,13),INK)
        d.polygon([(4,1),(13,4),(13,5),(4,9)],RED if state else PAPER,INK)
        if state:
            d.line((5,3,8,4),CREAM)
            d.point((5,4),CREAM)
        yield 'map_day_'+str(state),a
    yield 'slate',slate()
    for i,ch in enumerate('0123456789:.'):
        a = dots(ch,'#ffee99')
        if i >= 10:
            a = a.crop((1,0,5,9))
        yield 'watch_'+str(i),a.resize((a.width*2,18),Image.Resampling.NEAREST)
    a = Image.new('RGBA',(92,24))
    d = ImageDraw.Draw(a)
    d.rounded_rectangle((0,0,91,23),4,'#111122','#442233')
    d.line((4,1,87,1),'#996655')
    d.line((4,22,87,22),'#553344')
    for x in (2,89):
        d.line((x,10,x,12),'#cc9977')
    yield 'stopwatch',a
