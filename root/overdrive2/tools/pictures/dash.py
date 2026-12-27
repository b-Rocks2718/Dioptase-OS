"""Lettering and instruments from a late analogue car. The dash and its
markings have a dark lip which keeps them legible in a snowstorm.
"""
import math
from PIL import Image, ImageDraw
from .typecase import AMBER, CREAM, INK, CLEAR, dots, hand, menu, write, tint, rim

PLACES = ['coast','city','harbour','flats','pass','tide','ring']
REGIONS = ['COAST','CITY','HARBOUR','FLATS','PASS','DROWNED ROAD','OLD RING']
SPEAKERS = ['lou','odette','bram','ines','twins','veit','sal','seven','kit','nell','radio','bell']
LAMPS = [(1,28),(3,23),(5,18),(8,13),(12,9),(17,6),(22,4),(27,3),(32,3),(37,4),(42,6),(47,9)]


# Large angular motorsport lettering. The counter shapes are cut out
# before shearing, allowing a continuous chrome band across the word.
def wordmark(text, height, thick, spacing, slant):
    from .letters import STROKES
    im = Image.new('RGBA',(len(text)*(height+spacing)+20,height+1))
    d = ImageDraw.Draw(im)
    x = 1
    for ch in text:
        w = round((height-thick)*(.24 if ch=='I' else .67))
        if ch==' ':
            x += height//3
            continue
        for stroke in STROKES[ch].split():
            points = [(round(x+thick/2+int(a)*w/4), round(thick/2+int(b)*(height-thick)/6))
                      for a,b in zip(stroke[::2],stroke[1::2])]
            d.line(points,'white',thick,joint='curve')
            for u,v in points:
                r = thick//2
                d.rectangle((u-r,v-r,u+r,v+r),'white')
        x += w+thick+spacing
    out = Image.new('RGBA',(x+slant+2,height+1))
    for y in range(height+1):
        out.paste(im.crop((0,y,x,y+1)),(round(slant*(1-y/height)),y))
    return out.crop(out.getbbox())


# Cut the badge from wide strokes with clipped corners. Letter counters
# are transparent and the V has a flat foot like a racing numeral.
def badge_type(text):
    shapes = {
        'O':('4,0 14,0 18,4 18,26 14,30 4,30 0,26 0,4',
             '7,6 11,6 12,7 12,23 11,24 7,24 6,23 6,7'),
        'V':('0,0 6,0 6,15 9,24 12,15 12,0 18,0 18,16 13,30 5,30 0,16',),
        'E':('0,0 16,0 16,5 6,5 6,12 14,12 14,17 6,17 6,24 16,24 16,30 0,30',),
        'R':('0,0 14,0 18,4 18,14 14,18 19,30 12,30 7,19 6,19 6,30 0,30',
             '6,6 11,6 12,7 12,12 6,12'),
        'D':('0,0 12,0 18,6 18,24 12,30 0,30','6,6 9,6 12,9 12,21 9,24 6,24'),
        'I':('0,0 6,0 6,30 0,30',),
        '2':('0,4 4,0 15,0 19,4 19,12 6,24 19,24 19,30 0,30 0,22 13,10 13,6 6,6 6,10 0,10',),
    }
    a = Image.new('RGBA',(220,31))
    d = ImageDraw.Draw(a)
    u = 0
    for ch in text:
        end = u
        for i,shape in enumerate(shapes[ch]):
            pts = [(u+int(x),int(y)) for x,y in (v.split(',') for v in shape.split())]
            d.polygon(pts,CLEAR if i else 'white')
            end = max(end,max(x for x,y in pts))
        u = end+3
    b = Image.new('RGBA',(u+11,31))
    for y in range(31):
        b.paste(a.crop((0,y,u,y+1)),((30-y)//3,y))
    return b.crop(b.getbbox())


# Combine two outline passes and a dropped violet extrusion. Red and
# vermilion stripes join the large 2 into the underline of the logotype.
def title():
    im = Image.new('RGBA',(240,78))
    word = badge_type('OVERDRIVE')
    word = word.resize((190,35),Image.Resampling.NEAREST)
    number = badge_type('2').resize((46,59),Image.Resampling.NEAREST)
    d = ImageDraw.Draw(im)
    for i,c in enumerate(('#aa2244','#ff5533','#ffbb44')):
        y = 65-i*5
        d.polygon([(7+i*11,y),(213,y),(212,y+3),(2+i*11,y+3)],c)
    for a,x,y,colours in [(word,5,15,['#ffffff','#ddeeff','#99ccff','#775588','#ff9977','#ffddaa']),
                           (number,190,10,['#ffffbb','#ffcc55','#ff9933','#ff7733','#ff5533','#ee3344'])]:
        layer = Image.new('RGBA',a.size)
        brush = ImageDraw.Draw(layer)
        for j in range(a.height):
            brush.line((0,j,a.width,j),colours[j*len(colours)//a.height])
        layer.putalpha(a.getchannel('A'))
        for step in range(5,0,-1):
            im.alpha_composite(tint(a,'#442244' if step>1 else '#773355'),(x-step//2,y+step))
        im.alpha_composite(layer,(x,y))
    d.line((55,10,194,10),'#ff6633',2)
    d.line((84,7,196,7),'#ffbb55')
    d.line((127,4,198,4),CREAM)
    for x,y in [(35,15),(139,16),(211,10)]:
        d.line((x-4,y,x+4,y),'white')
        d.line((x,y-4,x,y+4),'white')
    return rim(rim(im))


# Give each place an underline in the colours of its own hour.
def place(i):
    a = wordmark('THE '+REGIONS[i],20,3,3,6)
    if a.width > 212:
        a = a.resize((212,a.height),Image.Resampling.NEAREST)
    im = Image.new('RGBA',(a.width+8,35))
    c = ['#ff9955','#ff4488','#ff8822','#aaddff','#99eeff','#66ddcc','#ffcc66'][i]
    d = ImageDraw.Draw(im)
    w = im.width
    im.alpha_composite(tint(a,c),(3,5))
    im.alpha_composite(tint(a,'#77eeff' if i==1 else CREAM),(4,3))
    if i==0:
        d.line([(3,30),(w//2,30),(w//2+9,26),(w-4,26)],c,2)
    elif i==1:
        d.rounded_rectangle((3,26,w-3,31),2,outline=c,width=2)
    elif i==2:
        for x in range(4,w-8,9):
            d.line((x,31,x+5,26),c,3)
    elif i==3:
        d.line((4,27,w-4,27),c)
        for x in range(8,w-5,12):
            d.point((x,31),CREAM)
    elif i==4:
        d.line([(3,30),(w//2-13,30),(w//2-6,24),(w//2,30),(w//2+5,26),(w//2+9,30),(w-4,30)],c,2)
    elif i==5:
        for y in (23,26,29,32):
            for x in range(3+y%5,w-9,13):
                d.line((x,y,x+9,y),c)
    else:
        for x in range(3,w-7,6):
            d.rectangle((x,26+(x//6%2)*3,x+5,28+(x//6%2)*3),c)
    return rim(im)


# Eight-by-eight amber marks for the speakers. The same symbols reappear
# in ink on the paper map.
def badge(i):
    rows = ['3c428181e7e76600','007e9e181c0e0700','183cff7e3c666600','00e7a5bd81bda5e7',
            '000066ffff660000','02061e7e667e0602','000266ff3f660200','7e060c1818303000',
            '102a6a6aeb7e3c18','3c42a5999981423c','00427e427e427e00','183c3c3c7eff0018'][i]
    a = Image.new('RGBA',(8,8))
    d = ImageDraw.Draw(a)
    for y,b in enumerate(bytes.fromhex(rows)):
        for x in range(8):
            if b & (128>>x):
                d.point((x,y),AMBER)
    return a


# The glass is 12 pixels high. Its square middle repeats without
# doubling the border. A complete strip saves flat commands in long lines.
def radio():
    a = Image.new('RGBA',(300,14))
    d = ImageDraw.Draw(a)
    d.rounded_rectangle((0,0,299,13),3,INK,'#665555')
    d.rounded_rectangle((2,2,297,11),2,'#221111','#443322')
    for x in (3,294):
        d.line((x,5,x,8),'#996633')
    yield 'radio',a
    yield 'radio_left',a.crop((0,0,6,14))
    yield 'radio_middle',a.crop((6,0,12,14))
    yield 'radio_right',a.crop((294,0,300,14))
    for i,name in enumerate(SPEAKERS):
        yield 'voice_'+name,badge(i)


# A diagonal arc of separately addressable lamps above seven-segment
# numerals. The gaps make the segments visible at native resolution.
def dial():
    for name,c in zip(['off','on','run','blue','gold','violet'],
                      ['#554455',AMBER,'#eeffff','#44bbff','#ffcc33','#dd55ff']):
        a = Image.new('RGBA',(5,5))
        d = ImageDraw.Draw(a)
        d.rectangle((0,0,4,4),INK)
        d.rectangle((1,1,3,3),c)
        if name!='off':
            d.point((2,1),CREAM)
        yield 'lamp_'+name,a
    segments = [(2,0,6,1),(6,2,7,5),(6,7,7,10),(2,11,6,12),(1,7,2,10),(1,2,2,5),(2,5,6,6)]
    for i,on in enumerate(('abcdef','bc','abdeg','abcdg','bcfg','acdfg','acdefg','abc','abcdefg','abcdfg')):
        a = Image.new('RGBA',(9,13))
        d = ImageDraw.Draw(a)
        for ch in on:
            d.rectangle(segments[ord(ch)-97],CREAM)
        yield 'digit_'+str(i),rim(a)


# Rally arrows sweep through smaller angles at higher pace numbers.
# Numbers remain upright on both hands of a bend.
def notes():
    for side in ('left','right'):
        for i in range(1,7):
            a = Image.new('RGBA',(24,18))
            d = ImageDraw.Draw(a)
            end = [(4,13),(3,9),(3,5),(5,3),(8,3),(11,2)][i-1]
            x,y = end
            pts = [(14,15),(14,8),(11,5),(7,5),end] if i<=2 else [(14,15),(14,10),end]
            d.line(pts,AMBER,3,joint='curve')
            angle = math.atan2(y-pts[-2][1],x-pts[-2][0])
            d.polygon([end]+[(round(x-5*math.cos(angle+t)),round(y-5*math.sin(angle+t))) for t in (-.75,.75)],AMBER)
            if side=='right':
                a = a.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
            a.alpha_composite(dots(str(i)),(17 if side=='left' else 1,7))
            yield 'pace_'+side+'_'+str(i),rim(a)
    for name,strokes in {
        'tightens':['2,14 9,8 2,2','21,14 14,8 21,2'],
        'opens':['9,14 2,8 9,2','14,14 21,8 14,2'],
        'long':['2,9 21,9','16,4 21,9 16,14','7,4 2,9 7,14'],
        'crest':['2,14 8,7 15,7 21,14','11,4 11,2'],
        'jump':['2,14 10,8','12,6 16,4 21,4','17,2 21,4 19,8','17,14 22,14'],
        'dont_cut':['5,15 5,4 19,4','3,2 20,15','19,2 3,15'],
        'caution':['2,15 11,2 21,15 2,15','11,7 11,10','11,12 11,13'],
        'bridge':['2,14 2,5 21,5 21,14','6,14 6,10 10,7 13,7 17,10 17,14'],
        'tunnel':['3,15 3,8 7,3 16,3 20,8 20,15','8,15 10,10','15,15 13,10'],
        'ice':['11,2 11,15','4,5 18,12','4,12 18,5','8,2 11,5 14,2','8,15 11,12 14,15'],
    }.items():
        a = Image.new('RGBA',(24,18))
        for s in strokes:
            ImageDraw.Draw(a).line([tuple(map(int,p.split(','))) for p in s.split()],AMBER,2)
        yield 'pace_'+name,rim(a)


# The key top sinks two pixels when pressed. Arrow caps keep the same
# advance as W, A, S and D.
def keys():
    for pressed in (False,True):
        for key in [*'WASD','UP','LEFT','DOWN','RIGHT','SPACE','SHIFT',*'QEFRMZCP']:
            c = INK if pressed else CREAM
            if key in ('UP','LEFT','DOWN','RIGHT'):
                letter = Image.new('RGBA',(7,7))
                d = ImageDraw.Draw(letter)
                d.line((3,0,3,6),c)
                d.line([(0,3),(3,0),(6,3)],c)
                letter = letter.rotate(90*['UP','LEFT','DOWN','RIGHT'].index(key))
            else:
                letter = tint(write(key,dots),c)
            w = max(13,letter.width+6)
            a = Image.new('RGBA',(w,12))
            d = ImageDraw.Draw(a)
            d.rounded_rectangle((0,0,w-1,11),2,INK)
            y = 2 if pressed else 0
            d.rounded_rectangle((1,y,w-2,9+y),2,AMBER if pressed else '#333344','#998877')
            a.alpha_composite(letter,((w-letter.width)//2,y+1))
            yield 'key_'+key.lower()+('_down' if pressed else ''),a


# Keep printable ASCII continuous in each of the three faces.
def instruments():
    yield 'title',title()
    yield 'made_by',rim(tint(write('a demo by Claude Opus 5.6',dots),CREAM))
    yield 'words_end',rim(tint(write('KEEP DRIVING',hand,1),CREAM))
    for i,name in enumerate(PLACES):
        yield 'place_'+name,place(i)
    for name,font in [('led',dots),('hand',hand),('menu',menu)]:
        for code in range(32,127):
            yield name+'_'+str(code),font(chr(code))
    yield from radio()
    yield from dial()
    yield from notes()
    yield from keys()
    for suffix,colour in [('on',AMBER),('off','#665544')]:
        a = Image.new('RGBA',(14,11))
        ImageDraw.Draw(a).polygon([(1,3),(7,3),(7,1),(12,5),(7,9),(7,7),(1,7)],colour)
        yield 'menu_mark_'+suffix,rim(a)
    a = Image.new('RGBA',(112,30))
    d = ImageDraw.Draw(a)
    d.rounded_rectangle((0,0,111,29),4,INK,'#665566')
    d.rectangle((3,3,108,26),'#443344')
    d.rectangle((4,4,107,25),CLEAR)
    yield 'mirror',a
