"""The warm places along the road. A cream lamp on red vitreous enamel
marks a forecourt. Blue signs carry the through routes, brown the visits.
All the ordinary signs are opaque so that a builder can use plain boxes.
"""
import numpy as np
from PIL import Image, ImageDraw
from .letters import lettering
from .paint import Brush, X, Y, mix, ramp, tile, tone, wrap

RED = (203,38,27)
NAVY = (24,29,47)
MILK = (252,224,151)


# Always make the dark and awake faces from one drawing. Switch off the
# floor of the light, keeping the tube itself visible in headlights.
def lit(name,rgb,light):
    yield tile('station_'+name,rgb,light)
    yield tile('station_'+name+'_off',rgb)


# Big simple shapes for the mast. The lamp, the name and a pair of
# horizontal ribbons must all read at different distances.
def station(b):
    a = Image.new('RGB',(128,128),RED)
    d = ImageDraw.Draw(a)
    d.rectangle((0,76,127,113),NAVY)
    d.rectangle((0,119,127,124),MILK)
    d.ellipse((27,6,99,50),MILK)
    d.polygon([(34,40),(92,40),(77,57),(49,57)],MILK)
    for y in (60,67):
        d.rectangle((47,y,79,y+3),MILK)
    d.line([(53,54),(46,30),(63,38),(80,30),(73,54)],RED,5)
    rgb = np.array(a)
    rgb[lettering('VYLO',(7,80,119,110),6,6)] = MILK
    yield from lit('sign',rgb,np.where(rgb[:,:,1]>100,24,16))
    seam = (X%32 < 2)|(Y<2)
    tube = (abs(wrap(X-16,32))<5)&(abs(Y-63.5)<47)
    case = (abs(wrap(X-16,32))<8)&(abs(Y-63.5)<52)
    rgb = tone([158,149,133],b.n(11)*4-44*seam)
    rgb[case] = NAVY
    rgb[tube] = [255,245,201]
    yield from lit('roof',rgb,tube*24)
    rgb = mix(RED,NAVY,Y>91)
    stripe = (Y>48)&(Y<86)|(Y>99)&(Y<111)
    rgb[stripe] = MILK
    yield from lit('edge',rgb,np.where(stripe,20,12))
    wall = tone([191,177,139],b.n(44)*5-26*((Y%12<1)|(X%32<1)))
    wall[Y>93] = NAVY
    wall[(Y>83)&(Y<91)] = RED
    yield tile('station_wall',wall)
    pane = (abs(wrap(X,42))>2)&(Y>7)&(Y<101)&(abs(Y-32)>2)
    wall[pane] = MILK
    wall[pane&(Y>32)] = (214,130,52)
    for y in (56,72,88):
        bottles = (X%7<5)&(Y<y)&(Y>=y-4-X//7%4)
        wall[pane&bottles] = RED if y==72 else (44,93,95)
        wall[pane&(abs(Y-y)<=1)] = NAVY
    yield from lit('window',wall,pane*16)
    rgb = tone([75,70,83],b.n(10)*4+b.n(18,5)*4+b.n()*3-24*((X<2)|(Y<2)))
    rgb[b.n(5,20)>.7] *= [.61,.69,.76]
    line = ((abs(X-64)<4)|(abs(Y-126)<2))&(b.n(48)<1.65)
    rgb[line] = [231,151,53]
    yield tile('station_floor',rgb)


# At a fork the whole panel carries just one direction. The arrow sits
# on the exit side so the lettering stays upright in both directions.
def turn(name, side, local=False):
    a = Image.new('L',(128,128))
    d = ImageDraw.Draw(a)
    d.rounded_rectangle((2,4,125,123),6,outline=1,width=3)
    d.polygon([(6,64),(21,21),(21,51),(33,51),(33,77),(21,77),(21,107)],1)
    if side == 'right':
        a = a.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
    x = 39 if side == 'left' else 8
    ink = np.array(a,dtype=bool)
    word = lettering(name.upper(),(x,27,x+81,104),max(2,min(5,23//len(name))))
    # Wide panels compress the vertical axis. Thicken the crossbars
    # before mip generation so an L still has a foot at 150 metres.
    for dy in range(-3,4):
        ink |= np.roll(word,dy,axis=0)
    base = (119,58,32) if local else (14,56,148)
    return mix(base,[249,255,242],ink),ink*16


# Keep additions at the end of the directory for old region builds.
def turns():
    for name,side in [('coast','left'),('city','left'),('pass','left'),('pass','right'),
                      ('flats','right'),('harbour','right'),('tide','left'),
                      ('ring','right'),('tanker','right'),('mill','left')]:
        yield tile('board_'+name+'_'+side,*turn(name,side,name in ('mill','tanker')))


# Use the full width for each name above a broad arrow. A white
# light floor keeps the ink reflective after the panel falls dark.
def boards():
    names = ['coast','city','harbour','flats','pass','tide','ring',
             'lighthouse','port','viaduct','village','left','right']
    for i,name in enumerate(names):
        colour = (119,58,32) if 7<=i<11 else (14,56,148)
        a = Image.new('L',(128,128))
        d = ImageDraw.Draw(a)
        d.rounded_rectangle((3,4,124,123),7,outline=1,width=3)
        if name in ('village','port'):
            yield tile('board_'+name,*turn(name,'left',True))
            continue
        if i>=11:
            d.polygon([(16,64),(63,19),(63,48),(110,48),(110,80),(63,80),(63,109)],1)
            if name == 'right':
                a = a.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
            ink = np.array(a,dtype=bool)
        else:
            d.polygon([(64,72),(90,98),(72,98),(72,116),
                       (56,116),(56,98),(38,98)],1)
            ink = np.array(a,dtype=bool)
            label = name.upper()
            x = max(9,64-len(label)*12)
            word = lettering(label,(x,15,128-x,62),max(2,min(6,30//len(label))))
            ink |= word | np.roll(word,1,axis=0) | np.roll(word,-1,axis=0)
        yield tile('board_'+name,mix(colour,[239,249,234],ink),ink*12)


# Draw the numeral independently so it stays upright on either side of the arrow.
def seven(left):
    x = 127-X if left else X
    edge = 80 if left else 10
    stroke = lettering('7',(edge,17,edge+38,106),9,5,True)
    stroke |= (abs(Y-62)<7)&(x>=48)&(x<110)
    return stroke | ((abs(x-115+abs(Y-62)*1.15)<8)&(x>78))


# A separate brush keeps the grain of every earlier plank unchanged.
def left_board():
    b = Brush(714)
    rgb = tone((211,187,141),b.n(4,124)*9+b.n()*4+b.n(10)*6)
    rgb[seven(True)&(b.n()<2.2)] = RED
    rgb[Y%43==0] *= .54
    yield tile('paint_seven_arrow_left',rgb)


# A mixture of scrap planks, old paint and an occasional emphatic second stroke.
def notices(b):
    for i,(name,lines,base,ink) in enumerate([
            ('gate',['GATE'],(197,158,96),NAVY),
            ('closed_2',['CLOSED','TILL IT','GETS LIGHT'],(91,45,38),MILK),
            ('closed_3',['CLOSED TILL','IT GETS','LIGHT'],(212,189,146),RED),
            ('closed_4',['CLOSED','TILL IT GETS','LIGHT'],(27,67,72),MILK),
            ('seven_arrow',['7'],(211,187,141),RED),
            ('hello',['GOOD','EVENING','SEVEN'],(229,204,161),(35,72,78))]):
        rgb = tone(base,b.n(4,124)*9+b.n()*4+b.n(10)*6)
        stroke = np.zeros_like(X,dtype=bool)
        for row,text in enumerate(lines):
            y = row*42
            if name == 'seven_arrow':
                stroke = seven(False)
            elif name == 'gate':
                stroke = lettering(text,(9,28,119,101),6,2,True)
            else:
                w = 2 if len(text)>8 else 4+i%2
                stroke |= lettering(text,(6+i%3,y+4,120,y+38),w,[2,5,-3,2,4,6][i],True)
        rgb[stroke&(b.n()<2.2)] = ink
        if name == 'hello':
            rgb[((X-117)**2+(Y-79)**2<11)|((X-116)**2+(Y-83)**2<4)] = ink
        rgb[Y%43==0] *= .54
        yield tile('paint_'+name,rgb)


# The speaker sits at window height. Only the post below the case is
# narrow enough to see through to the next row.
def cinema(b):
    stains = np.maximum(0,b.n(19,5)+abs(Y-57)/44-1.65)
    rgb = tone([228,222,198],b.n(7)*3-22*stains-35*(Y%8==0))
    yield tile('screen_white',rgb)
    case = (abs(X-63.5)<51)&(Y>4)&(Y<70)
    rgb = tone([128,124,113],b.n(11)*8+b.n()*5)
    rgb[case] = (162,57,33)
    rgb[((X-63.5)/41)**2+((Y-34)/23)**2<1] = NAVY
    rgb[(abs(X-64)<44)&(abs(Y-34)<23)&(Y%5<2)] = (159,145,125)
    yield tile('speaker_post',rgb,0,~case&(abs(X-64)>12))


# A calendar, two racks of spanners and a coiled hose over the workbench.
def workshop(b):
    rgb = tone([61,111,111],b.n(12)*5+b.n(4,48)*4-39*(Y%8<2))
    rgb[abs(X-63.5)>60] = NAVY
    rgb[(abs(X-64)<12)&(abs(Y-106)<3)] = NAVY
    rgb[(abs(X-64)<10)&(Y==106)] = MILK
    yield tile('garage_door',rgb)
    a = Image.new('RGB',(128,128),(162,130,101))
    d = ImageDraw.Draw(a)
    for y in (0,60,105):
        d.rectangle((0,y,127,y+3),NAVY)
    for y in [15,39]:
        d.rectangle((5,y,64,y+3),(96,52,33))
        for x in range(10,65,10):
            d.line((x,y,x,y+10+x//10),NAVY,3)
            d.arc((x-4,y-3,x+4,y+5),-36,216,NAVY,3)
            d.line((x,y+7,x,y+12+x//10),RED if y==39 else NAVY,3)
    for r in (12,16,20):
        d.ellipse((31-r,84-r,31+r,84+r),outline=NAVY,width=3)
    d.line([(47,75),(58,90),(58,103)],NAVY,3)
    d.rectangle((79,12,117,55),MILK)
    d.rectangle((79,12,117,23),RED)
    for x in range(82,116,5):
        for y in range(27,52,6):
            d.rectangle((x,y,x+1,y+2),RED if x==112 else NAVY)
    for x in [70,95]:
        d.rectangle((x,76,x+19,104),RED if x==70 else NAVY)
        d.rectangle((x+2,83,x+17,91),MILK)
        d.rectangle((x+3,73,x+8,75),NAVY)
    yield tile('garage_wall',tone(np.array(a),b.n()*4+b.n(14)*3))
    bush = b.n(9)*.17+b.n(3)*.13+b.n(38)*.18+.45
    yield tile('hedge',ramp('101d26 264832 637535 a69744',bush),0,Y<6+4*b.n(16,1))
    brace = (abs(Y-18)<6)|(abs(Y-110)<6)|(abs(Y-X)<7)
    rgb = tone([145,79,43],b.n(106,4)*10+b.n(18,3)*7)
    rgb[brace] = tone([182,115,61],b.n(6,92)*7)[brace]
    yield tile('gate_wood',rgb,0,(X%16<3)&~brace)


# Preserve order across reruns as the catalogue indices are public.
def paintings():
    b = Brush(7325)
    yield from station(b)
    yield from boards()
    yield from notices(b)
    yield from cinema(b)
    yield from workshop(b)
