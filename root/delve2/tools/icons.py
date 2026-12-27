"""Paint DELVE 2's small screen art on the target pixel grid. The catalogue
order is the interface with the game. Proofs read the serialized colours back
over two frames captured by the host renderer at the native 320 by 240.
"""
import argparse
from pathlib import Path
import struct

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageChops
from pictures.paint import mix, ramp, tone
from pictures import chalk, murals, marks

ROOT = Path(__file__).resolve().parents[1]
MAGIC = 0x4E434944
CLEAR = 0xF000
INK = '#111122'
CHALK = '#ffeecc'
MINT = '#88ffbb'
ICE = '#ddffee'
BRASS = '#dd9944'
GREY = '#887788'
SLATE = '#443344'


# Expand the alpha silhouette one pixel underneath the ink on a transparent tile.
def rim(im):
    mask = im.getchannel('A').filter(ImageFilter.MaxFilter(3))
    under = Image.new('RGBA', im.size, INK)
    under.putalpha(mask)
    return Image.alpha_composite(under, im)


# A hand-placed pixel grid keeps the tiniest lights legible in a crowded row.
def sprite(rows, colours):
    im = Image.new('RGBA', (len(rows[0]),len(rows)))
    for y,row in enumerate(rows):
        for x,c in enumerate(row):
            if c != '.':
                ImageDraw.Draw(im).point((x,y), colours[c])
    return rim(im)


# Amber core for health, green lozenge for breath. Retain a cold shell when spent.
def lights():
    pal = dict(r='#dd4422',o='#ff8822',g='#ffcc44',w='#ffffcc',s=SLATE,d=GREY,
               m=MINT,i=ICE,t='#33aa88',b='#226666')
    for name, rows in (
            ('flame', ['.........','.....g...','....go...','...gor...','...gor...',
                       '.o.ggo...','.ogwgg.o.','.ggwwogo.','.ogwwwgo.','.rowwgor.',
                       '..roogr..','...rrr...','.........']),
            ('flame_low',['.........','.........','...r.....','.........','......o..',
                          '....r....','..r.oo...','..oooo...','.rogwgo..','.rogwgor.',
                          '..rooor..','...rrr...','.........']),
            ('flame_out',['.........','.....d...','....dd...','...dsd...','...dsd...',
                          '.d.dsd...','.ddssd.d.','.dssssdd.','.dsssssd.','.dsssssd.',
                          '..dsssd..','...ddd...','.........']),
            ('breath',['.......','...i...','..iim..','.immmt.','..mtt..','...b...','.......']),
            ('breath_half',['.......','...i...','..imd..','.imtsd.','..tsd..','...d...','.......']),
            ('breath_out',['.......','...d...','..dsd..','.dsssd.','..dsd..','...d...','.......'])):
        yield name,sprite(rows,pal)




# Expand the centre dot into four fragments of a fine compass ring when charged.
def sights():
    for name,size in (('aim',7),('aim_far',5),('aim_sign',13)):
        im = Image.new('RGBA',(size,size))
        d = ImageDraw.Draw(im)
        c = size//2
        if size == 5:
            d.point((c,c), '#bbaaaa')
        else:
            d.line((c-1,c,c+1,c),ICE)
            d.line((c,c-1,c,c+1),ICE)
            if size == 13:
                for a in range(0,360,90):
                    d.arc((1,1,11,11),a+10,a+80,MINT)
        yield name,rim(im)


# The glowing button occupies the whole upper third of the mouse on its side.
def mouse(right):
    im = Image.new('RGBA',(17,23))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((2,1,14,21),6,SLATE,CHALK)
    d.line((2,10,14,10),CHALK)
    d.line((8,2,8,10),CHALK)
    d.polygon((9,2,11,2,13,4,14,6,14,9,9,9),MINT)
    d.line((10,3,12,5),ICE)
    d.line((8,5,8,8),INK,2)
    d.line((8,5,8,7),BRASS)
    return rim(im if right else im.transpose(Image.Transpose.FLIP_LEFT_RIGHT))


# A broad head and a short straight tail: read in a glance, with a creature in the room.
def arrows():
    im = Image.new('RGBA',(13,13))
    d = ImageDraw.Draw(im)
    d.rectangle((5,6,7,11),MINT)
    d.polygon((6,1,1,6,11,6),ICE)
    d.line((2,6,10,6),MINT)
    for direction,angle in zip('udlr',(0,180,90,270)):
        yield 'arrow_'+direction,rim(im.rotate(angle))


# Small cap legends use upright five by seven punches with narrow spacing.
KEYS = {
    'A':'0e11111f111111','B':'1e11111e11111e','C':'0f10101010100f','D':'1e11111111111e',
    'E':'1f10101e10101f','F':'1f10101e101010','H':'1111111f111111','I':'0e04040404040e',
    'M':'111b1515111111','Z':'1f01020408101f','P':'1e11111e101010','Q':'0e11111115120d','S':'0f10100e01011e','T':'1f040404040404',
    'W':'1111111515150a'
}


# Bevel the key with a single worn band, leaving a full pixel below the legend.
def key(word):
    w = max(15,6*len(word)+7)
    im = Image.new('RGBA',(w,15))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((1,1,w-2,13),2,SLATE,BRASS)
    d.rounded_rectangle((1,1,w-2,11),2,'#333344','#ddccaa')
    for i,ch in enumerate(word):
        for y,row in enumerate(bytes.fromhex(KEYS[ch])):
            for x in range(5):
                if row & (16 >> x):
                    d.point(((w-6*len(word)+1)//2+6*i+x,y+3),CHALK)
    return rim(im)


# Show the same green spark in flight, at the heart and fixed to a floor.
def actions():
    for name in ('send','self','set'):
        im = Image.new('RGBA',(19,19))
        d = ImageDraw.Draw(im)
        if name == 'send':
            d.line((2,16,9,9),MINT,2)
            d.line((2,12,7,7),CHALK)
            d.line((6,16,10,12),BRASS)
            x,y = 12,6
        elif name == 'self':
            d.ellipse((6,1,12,7),SLATE,CHALK)
            d.line((2,16,2,11,6,9,12,9,16,11,16,16),CHALK,2)
            x,y = 9,13
        else:
            d.line((2,12,9,15,16,12),CHALK,2)
            d.line((4,16,14,16),BRASS)
            d.line((9,1,9,4),MINT)
            x,y = 9,8
        d.polygon((x,y-4,x+1,y-1,x+4,y,x+1,y+1,x,y+4,x-1,y+1,x-4,y,x-1,y-1),MINT)
        d.line((x,y-1,x,y+1),ICE)
        yield 'say_'+name,rim(im)


# Miniatures use the colours of the things the player has just picked up or seen.
def counters():
    for name in ('crystal','bed','ring'):
        im = Image.new('RGBA',(13,13))
        d = ImageDraw.Draw(im)
        if name == 'crystal':
            d.polygon((6,1,10,5,8,10,5,11,2,7,3,4),'#228866',MINT)
            d.polygon((6,2,8,5,6,10,4,6),MINT)
            d.line((6,2,4,6),ICE)
        elif name == 'bed':
            d.rectangle((1,6,11,9),'#aa5544',BRASS)
            d.rectangle((2,4,5,6),CHALK)
            d.line((1,2,1,11),BRASS)
            d.line((11,5,11,11),BRASS)
        else:
            d.ellipse((1,3,11,11),outline=BRASS,width=2)
            d.line((2,6,5,3,8,3),CHALK)
            d.polygon((6,1,9,3,6,5,3,3),MINT)
        yield name,rim(im)


# Centre all freestanding icons at their integer hot point.
def hud():
    yield from lights()
    yield from sights()
    yield 'mouse_right',mouse(True)
    yield 'mouse_left',mouse(False)
    yield from arrows()
    for word in 'SHIFT SPACE C Q E F TAB W A S D'.split():
        yield 'key_'+word.lower(),key(word)
    yield from actions()
    yield from counters()


# A chisel alphabet on a ten-line grid. Pairs are xy knots, with a,b,c
# descending below baseline 9. A space lifts the chisel between cuts.
LETTERS = {
    'A':'093069 1656', 'B':'09004051534404 4455684909',
    'C':'5140100108194958', 'D':'09003052573909', 'E':'50000959 0444',
    'F':'500009 0444', 'G':'5110010819595535', 'H':'0009 5059 0454',
    'I':'0020 1019 0929', 'J':'2050 40481908', 'K':'0009 500459',
    'L':'000959', 'M':'0900356069', 'N':'09005950', 'O':'104051584919080110',
    'P':'09004051534404', 'Q':'104051584919080110 375a',
    'R':'09004051534404 2459', 'S':'514010010314455658491908',
    'T':'0060 3039', 'U':'000819495850', 'V':'003960', 'W':'0029446980',
    'X':'0059 5009', 'Y':'003560 3539', 'Z':'00500959',
    'a':'041333444549 451506081938', 'b':'0009 04133344483919',
    'c':'44331304081939', 'd':'4049 4433130408193948', 'e':'064644331304081939',
    'f':'30110219 0333', 'g':'434a3c1c0b 4433130407193847',
    'h':'0009 0513334449', 'i':'1011 031319 0929', 'j':'2021 13232b1c0c',
    'k':'0009 430649', 'l':'00101929', 'm':'0903 0413233439 3443536469',
    'n':'0309 0413334449', 'o':'133344483919080413', 'p':'030c 04133344483919',
    'q':'434c 4433130408193948', 'r':'0309 051433', 's':'431304051636473909',
    't':'11182939 0333', 'u':'030819394843 4749', 'v':'032943',
    'w':'0319365963', 'x':'0349 4309', 'y':'032943 291b0c', 'z':'03430949',
    '0':'104051584919080110 1742', '1':'02102029 0949', '2':'0110405153080959',
    '3':'005024445558491908', '4':'49400656', '5':'5000044455584909',
    '6':'4020020819495856441425', '7':'005019', '8':'104051534414030110 1405081949585544',
    '9':'45040301104051572919',
    '.':'1819', ',':'28291b', '-':'0545', "'":'1012', '!':'1015 1819',
    '?':'01104051522526 2829', ':':'1314 1819', '/':'0950', '(':'201102071829',
    ')':'001122271809', '+':'0545 2327', '=':'0444 0747', '"':'0002 2022'
}


# Main uprights have a cut lip at their ends. On tall inscriptions they
# thicken on one side while cross strokes remain just a hairline.
def glyph(ch,big=False):
    if ch == ' ':
        return Image.new('RGBA',(8,20)),(0,18)
    if ch not in LETTERS:
        return Image.new('RGBA',(0,0)),(0,0)
    strokes = []
    for line in LETTERS[ch].split():
        strokes.append([(int(x),int(y,16)) for x,y in zip(line[::2],line[1::2])])
    width = max(x for path in strokes for x,y in path)
    sx,sy = (1.65,17/9) if big else (1,1)
    pad = 2 if big else 1
    im = Image.new('RGBA',(round(width*sx)+(8 if big else 4),22 if big else 15))
    d = ImageDraw.Draw(im)
    for path in strokes:
        pts = [(pad+round(x*sx),1+round(y*sy)) for x,y in path]
        d.line(pts,CHALK)
        for (x,y),(u,v) in zip(pts,pts[1:]):
            if x == u and abs(y-v) >= 6 and big:
                d.line((x+1,y,x+1,v),'#cc9966')
                for j in (y,v):
                    if j in (1,18):
                        d.line((x-1,j,x+2,j),CHALK)
            elif big and abs(y-v) >= 10:
                d.line((x+1,y,u+1,v),'#ddbb88')
        if big:
            d.point(pts[0],ICE)
    return rim(im),(0,18 if big else 10)


# Reserve every ASCII slot, including the unpainted symbols. Place-name
# spaces have their own advance in the slot following Z.
def alphabet():
    for i in range(33,127):
        yield 'font_'+str(i),*glyph(chr(i))
    for ch in 'ABCDEFGHIJKLMNOPQRSTUVWXYZ ':
        yield 'big_'+(ch.lower() if ch != ' ' else 'space'),*glyph(ch,True)


# Advance by the actual bitmap width, with the same space widths as icons.h.
def lettering(page,icons,word,x,base,big=False):
    for ch in word:
        if big:
            name = 'big_'+('space' if ch == ' ' else ch.lower())
        elif ch == ' ':
            x += 4
            continue
        else:
            name = 'font_'+str(ord(ch))
        im = icons[name]
        page.alpha_composite(im,(x,base-(18 if big else 10)))
        x += im.width


# Look at all glyphs and a mixed-case line with descenders in context.
def typeproof(icons,bg):
    page = bg.copy()
    for j,word in enumerate(('ABCDEFGHIJKLMNOPQRSTUVWXYZ','abcdefghijklmnopqrstuvwxyz',
                             "0123456789 .,-\'!?:/()+="+chr(34),'Away with the old lamps!')):
        lettering(page,icons,word,18,25+j*23)
    for j,word in enumerate(('ABCDEFGHIJKLM','NOPQRSTUVWXYZ','THE WORKINGS')):
        lettering(page,icons,word,18,134+j*40,True)
    return page


# Full-size cartoons. The outer cuts have clipped serifs, the smaller paths
# are the actual grooves, independent of the silhouette and the stone bevel.
CARTOONS = {
    'D': ([(0,0,29,0,43,13,43,43,29,56,0,56,5,49,5,7),
           (18,10,24,10,30,16,30,40,24,46,18,46)],
          [(11,5,26,5,36,15,36,41,26,51,11,51,11,5)]),
    'E': ([(0,0,39,0,39,16,31,10,18,10,18,22,28,22,34,18,
            34,38,28,33,18,33,18,46,31,46,40,39,39,56,0,56,5,49,5,7)],
          [(34,5,11,5,11,51,34,51),(11,27,29,27)]),
    'L': ([(0,0,24,0,18,7,18,46,31,46,41,34,39,56,0,56,5,49,5,7)],
          [(11,5,11,51,34,51)]),
    'V': ([(0,0,23,0,18,7,25,36,33,7,28,0,49,0,44,8,30,54,
            24,61,18,54,5,8)],[(10,5,24,52,39,5)]),
    '2': ([(0,25,0,16,6,10,31,10,37,16,37,32,31,38,12,38,12,45,
            30,45,38,39,37,56,0,56,0,33,6,27,25,27,25,21,7,21)],
          [(6,16,31,16,31,32,6,32,6,50,32,50)])
}


# Retain a distinct cut at the inside corners and chip a few pixels from
# the outside edges. Facets follow the slope of the chisel at each distance.
def title():
    size = (280,74)
    mask = Image.new('L',size)
    seam = Image.new('L',size)
    for ch,left in zip('DELVE2',(3,50,95,135,186,237)):
        shapes,lines = CARTOONS[ch]
        for i,coords in enumerate(shapes):
            pts = [(left+x,7+y) for x,y in zip(coords[::2],coords[1::2])]
            ImageDraw.Draw(mask).polygon(pts,255 if not i else 0)
        for coords in lines:
            pts = [(left+x,7+y) for x,y in zip(coords[::2],coords[1::2])]
            ImageDraw.Draw(seam).line(pts,255,2)
    ImageDraw.Draw(seam).ellipse((240,20,246,26),255)
    rng = np.random.default_rng(713)
    y,x = np.indices(size[::-1])
    # Low ridges and hairline fractures stay continuous across separate letters.
    def grain(w,h):
        a = Image.fromarray(rng.normal(size=(h,w)).astype('f'))
        return np.asarray(a.resize(size,Image.Resampling.BICUBIC))
    dust = grain(*size)
    faults = grain(29,9)+.21*grain(80,35)
    chips = (faults > 1.44) & (dust > 0)
    inside = np.asarray(mask) > 0
    edge = np.asarray(mask.filter(ImageFilter.MinFilter(3))) == 0
    inside &= ~(edge & chips)
    # The step field is the height of the stone, then the depth of the groove.
    h = inside.astype(float)
    for width in (3,5,7):
        h += np.asarray(mask.filter(ImageFilter.MinFilter(width)))/255
    for width in (7,5,3,1):
        h -= 1.33*np.asarray(seam if width == 1 else seam.filter(ImageFilter.MaxFilter(width)))/255
    dy,dx = np.gradient(h)
    f = .58 + .24*dy + .12*dx + .043*dust + .068*grain(21,14)
    f -= .3*(abs(faults) < .065)+.15*chips
    under = np.roll(inside,(3,1),axis=(0,1))
    stone = ramp('151322 30323b 5f6663 abaa8a e8ddad fff1cb',f)
    stone = mix(ramp('171322 423837 62534a',.47+.13*dust),stone,inside)
    crystal = np.asarray(seam) > 0
    mouth = np.asarray(seam.filter(ImageFilter.MaxFilter(5))) > 0
    lip = np.asarray(seam.filter(ImageFilter.MaxFilter(3))) > 0
    stone = mix(stone,np.array([10,29,31]),mouth & inside)
    facet = .47 + .16*grain(57,26)+.09*dust+.22*np.sin(.19*x+.42*y)
    stone = mix(stone,ramp('123035 12634f 21b077 8fefb6',facet),lip & inside)
    stone = mix(stone,ramp('0b423d 198562 49bc86 9cefc2',facet),crystal)
    # The light layer includes a soft falloff outside the carved seam and
    # a handful of hard four-point glints, without a dark outline.
    halo = np.asarray(seam.filter(ImageFilter.GaussianBlur(3)))/255
    light = (halo*1.7 + crystal*.33 + lip*.12)*(.89+.16*np.cos(x*.22))
    for sx,sy in ((14,12),(86,58),(146,14),(197,34),(268,23)):
        u,v = abs(x-sx),abs(y-sy)
        light += 2*np.maximum(0,1-np.minimum(u+v*5,v+u*5)/8)
    glow = np.clip(light[...,None]*[87,228,151],0,255).astype('B')
    a = Image.fromarray(stone.astype('B'))
    a.putalpha(Image.fromarray((inside | under).astype('B')*255))
    return rim(a),Image.fromarray(glow).convert('RGBA')


# Dry chalk leaves an uneven, broken colour along each stroke.
def subtitle():
    im = Image.new('RGBA',(170,14))
    d = ImageDraw.Draw(im)
    rng = np.random.default_rng(805)
    x = 5
    for ch in 'SAY IT BACK':
        if ch == ' ':
            x += 10
            continue
        for path in LETTERS[ch].split():
            pts = [(x+round(int(u)*1.4),2+int(v)) for u,v in zip(path[::2],path[1::2])]
            d.line(pts,CHALK,2)
        x += 17 if ch != 'I' else 11
    a = np.array(im)
    a[:,:,:3] = np.clip(a[:,:,:3]*rng.uniform(.6,1.1,(*a.shape[:2],1)),0,255)
    return rim(Image.fromarray(a))


# Compare the dormant stone and the fully lit inlay using saturating RGB addition.
def titleproof(icons,bg):
    page = bg.copy()
    for y in (9,129):
        page.alpha_composite(icons['title'],(20,y))
        if y == 129:
            crop = page.crop((20,y,300,y+74))
            page.paste(ImageChops.add(crop,icons['title_light']),(20,y))
        page.alpha_composite(icons['subtitle'],(75,y+79))
    return page


# Two rubbed slates meet at a leather hinge. Keep the scoring shallow
# across the writing areas and the deeper fractures near the outer edges. The map
# has a slate to itself that is as large as both together.
def book(leaves=2):
    y,x = np.indices((240,320))
    rng = np.random.default_rng(179)
    grain = rng.normal(size=x.shape)
    striae = np.asarray(Image.fromarray(rng.normal(size=(94,10)).astype('f')).resize((320,240)))
    u = np.minimum(x,319-x)
    v = np.minimum(y,239-y)
    dist = np.minimum(np.minimum(u,157-u),v) if leaves == 2 else np.minimum(u,v)
    d = np.hypot(np.where(x < 160,x-204,x-397) if leaves == 2 else x-245,y+101)
    wipe = (np.exp(-((d-266)/24)**2)+.55*np.exp(-((d-182)/17)**2))
    smear = wipe*(.16+.037*np.sin(d*.9)+.021*np.cos(d*1.6))
    f = .44+striae*.033+grain*.031+smear
    f += .048*np.cos(.022*x+.01*y)
    f -= .13*np.exp(-np.maximum(dist,0)/10)
    slate = ramp('141523 25252f 343540 41464b 787974',f)
    slate = mix(slate,np.array([139,137,119]),(dist==5)*.42)
    slate = mix(slate,np.array([20,17,28]),(dist==4)*.86)
    slate = mix(slate,ramp('1e1723 52332a 91694b',.39+grain*.095),dist<4)
    slate = mix(slate,np.array([13,10,19]),(dist<=0) | (u+v<10))
    im = Image.fromarray(slate.astype('B')).convert('RGBA')
    pen = ImageDraw.Draw(im)
    for path in ([(4,45),(13,36),(15,29),(28,18),(30,11),(36,4)],
                 [(15,29),(14,21),(9,17)],[(315,183),(304,198),(307,206),(294,218),(289,235)],
                 [(304,198),(296,202),(287,200)],[(59,235),(68,223),(84,219)]):
        pen.line([(x+1,y) for x,y in path],'#555555')
        pen.line(path,'#221f2a')
    for cy in (25,35,115,125,205,215) if leaves == 2 else ():
        for cx in (150,169):
            pen.ellipse((cx-3,cy-3,cx+3,cy+3),INK,'#776655')
        pen.line((150,cy,169,cy),'#241a20',4)
        pen.line((150,cy,169,cy),'#99704b',2)
        pen.line((151,cy-1,167,cy-1),'#cc9966')
        pen.line((157,cy-1,161,cy-1),'#ffcc88')
    for x in (8,311):
        for y in (9,230):
            pen.polygon((x-3,y,x,y-3,x+3,y,x,y+3),BRASS)
            pen.point((x,y),INK)
    return im


# Recover chalk from the unquantized wall and its bare ground. Reduce the
# pigment and its coverage separately so thin marks survive the small grid.
def drawings():
    ground = chalk.rough().round().astype(int)
    for i,(_,rgb,_,_) in enumerate(chalk.paintings(),1):
        strength = np.abs(rgb.astype(int)-ground).max(axis=2)
        mask = strength > 23
        rgba = np.dstack((rgb,mask.astype('B')*255))
        if i == 10:
            # The charcoal needs a little reflected chalk to read against slate.
            charcoal = mask & (rgb.max(axis=2)<86)
            rgba[charcoal,:3] = [21,17,24]
        reduced = Image.fromarray(rgba).resize((48,48),Image.Resampling.LANCZOS)
        a = np.array(reduced)
        a[:,:,3] = (a[:,:,3] > 82)*255
        im = Image.new('RGBA',(56,56))
        im.paste(Image.fromarray(a),(4,4))
        yield f'found_{i:02d}',im,(28,28)


# Rejoin the six sections before downsampling the last work, retaining its
# aspect ratio on a transparent forty-pixel square.
def miniatures():
    panels = [Image.fromarray(rgb) for _,rgb,_,_ in murals.paintings()]
    wide = Image.new('RGB',(384,256))
    for i,panel in enumerate(panels[9:]):
        wide.paste(panel,(128*(i%3),128*(i//3)))
    for i,painting in enumerate(panels[:9]+[wide],1):
        painting.thumbnail((40,40),Image.Resampling.LANCZOS)
        im = Image.new('RGBA',(40,40))
        im.paste(painting,(0,(40-painting.height)//2))
        yield f'myth_{i:02d}',im,(20,20)


# The first spread demonstrates the reserved cells. The second studies
# the miniatures by themselves on the right-hand slate.
def spreads(icons,bg):
    page = bg.copy()
    page.alpha_composite(icons['book_page'])
    for i,path in enumerate(marks.PATHS.values()):
        x,y = 49+60*(i%2),54+44*(i//2)
        points = [(x+(u-32)//2,y+(v-32)//2) for u,v in path]
        d = ImageDraw.Draw(page)
        d.line(points,MINT,width=2)
        x,y = points[0]
        d.ellipse((x-2,y-2,x+2,y+2),ICE)
    for i in range(12):
        page.alpha_composite(icons[f'found_{i+1:02d}'],(192+48*(i%3)-28,42+52*(i//3)-28))
    mini = bg.copy()
    mini.alpha_composite(icons['book_page'])
    for i in range(10):
        mini.alpha_composite(icons[f'myth_{i+1:02d}'],(192+48*(i%3)-20,42+52*(i//3)-20))
    return [page,mini]


# A broken compass circle behind the tracing, and crystal marks in groups
# of ten. A complete group takes just one of the frame's flat commands.
def leaves():
    ring = Image.new('RGBA',(93,93))
    d = ImageDraw.Draw(ring)
    for a in range(0,360,45):
        d.arc((4,4,88,88),a+4,a+41,'#666666')
        d.arc((6,6,86,86),a+8,a+27,'#444455')
    for x,y in ((46,4),(88,46),(46,88),(4,46)):
        d.polygon((x-2,y,x,y-2,x+2,y,x,y+2),BRASS)
        d.point((x,y),CHALK)
    yield 'orbit',ring,(46,46)
    for n in (1,10):
        im = Image.new('RGBA',(5 if n==1 else 9,5 if n==1 else 25))
        d = ImageDraw.Draw(im)
        for i in range(n):
            x,y = 2+4*(i//5),2+5*(i%5)
            d.polygon((x-1,y,x,y-1,x+1,y,x,y+1),'#55bb88')
            d.point((x,y-1),ICE)
        yield 'bead' if n==1 else 'ten',im,(2,2)
    star = Image.new('RGBA',(13,13))
    d = ImageDraw.Draw(star)
    d.polygon((6,0,7,5,12,6,7,7,6,12,5,7,0,6,5,5),MINT)
    d.line((5,6,7,6),ICE)
    yield 'spark',star,(6,6)


# A still pool far below the lettering. Twice the same landing, once
# directly and once in the water. Keep a well of black behind the type.
def depths():
    rng = np.random.default_rng(218)
    y,x = np.indices((240,320))
    bank = np.minimum(x,319-x)
    fog = np.exp(-((bank-79)/49)**2-((y-169)/69)**2)
    base = ramp('02020b 101626 203349 305462',fog)
    im = Image.fromarray(base.astype('B'))
    d = ImageDraw.Draw(im)
    for side in (0,1):
        # Fluted columns and broken walls in a much larger room beyond.
        for j in range(14):
            a = int(rng.integers(5,125))
            b = a+int(rng.integers(3,11))
            top = int(rng.integers(116,170))
            d.rectangle((a,top,b,199),'#182535')
            d.line((b,top,b,196),'#365467')
            if j%3 == 0:
                d.rectangle((a-2,top,a+1,top+4),'#182535')
                d.line((b-2,top+4,b,top+4),'#365467')
        # The nearer mass has a cold rim, catching the light from the pool.
        d.polygon((0,0,64,0,71,53,71,107,67,110,67,122,63,126,63,153,
                   67,157,67,176,70,178,70,200,0,200),'#070817')
        d.line((71,56,71,107,67,110,67,122,63,126,63,153,67,157,67,176,70,178,70,200),'#294757')
        d.line((60,91,60,153,63,156),'#182535')
        for cx in (12,24,46,54):
            d.line((cx,101,cx,188),'#121827',2)
        for h in (108,114,155,161):
            d.line((0,h,65,h),'#172033')
        # A parapet follows each flight down into the dark.
        for j in range(16):
            a = 63+4*j
            h = 165+2*j
            d.rectangle((a,h,a+3,201),'#0a1020')
            d.line((a,h,a+3,h),'#486978')
            d.line((a,h+1,a+2,h+1),'#1d3746')
            if j%5 == 0:
                d.rectangle((a-1,h-7,a+2,h+1),'#111a28')
                d.line((a-1,h-7,a+2,h-7),'#526676')
        d.polygon((0,153,17,153,17,157,31,157,31,164,49,164,49,173,
                   58,173,58,177,69,177,69,187,77,187,77,201,0,201),'#040713')
        for cx,cy in ((17,153),(31,157),(49,164),(58,173),(69,177),(77,187)):
            d.line((cx,cy,cx,cy+4),'#183142')
        im = im.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
        d = ImageDraw.Draw(im)
    stone = np.asarray(im).astype(float)
    # A single horizon, with longer, more widely separated ripples close by.
    wave = np.asarray(Image.fromarray(rng.normal(size=(240,19)).astype('f')).resize((320,240)))
    across = np.clip(x+np.rint(wave*(1+np.maximum(0,y-199)*.17)).astype(int),0,319)
    below = stone[np.clip(398-y,0,239),across]
    pool = below*.79 + np.maximum(wave-.8,0)[...,None]*fog[...,None]*[9,27,26]
    stone = mix(stone,pool,y >= 199)
    mask = np.clip((y-74)/91,0,1)*np.clip((145-bank)/44,0,1)
    mask *= np.clip((241-y)/29,0,1)
    mask *= 1-np.clip((y-200)/19,0,1)*np.clip((138-x)/26,0,1)
    grain = rng.normal(size=x.shape)*1.65
    return Image.fromarray(np.clip(tone(stone,grain)*mask[...,None],0,255).astype('B')).convert('RGBA')


# Append new groups only after the existing ranges, preserving the public IDs.
def catalogue():
    for name,im in hud():
        yield name,im,(im.width//2,im.height//2)
    yield from alphabet()
    stone,glow = title()
    yield 'title',stone,(140,37)
    yield 'title_light',glow,(140,37)
    yield 'subtitle',subtitle(),(85,7)
    yield 'book_page',book(),(160,120)
    yield from drawings()
    yield from miniatures()
    yield from leaves()
    yield 'depths',depths(),(160,120)
    yield 'book_sheet',book(1),(160,120)
    for word in ('M','Z','P'):
        im = key(word)
        yield 'key_'+word.lower(),im,(im.width//2,im.height//2)


# Quantize once, directly to the half words copied by the flat renderer.
def encode(im):
    r,g,b,a = np.asarray(im.convert('RGBA'),dtype='H').transpose(2,0,1)
    rgb = (r+8)//17 | ((g+8)//17 << 4) | ((b+8)//17 << 8)
    return np.where(a >= 128, rgb, CLEAR).astype('<u2').tobytes()


# Do not trigger a C rebuild when proofing an unchanged catalogue.
def publish(path, data):
    if not path.exists() or path.read_bytes() != data:
        scratch = path.with_suffix(path.suffix+'.new')
        scratch.write_bytes(data)
        scratch.replace(path)


# Each entry describes its own extent and origin. Empty glyphs have no payload.
def build():
    entries = list(catalogue())
    head = bytearray(struct.pack('<2I', MAGIC,len(entries)))
    pixels = bytearray()
    lines = ['/* Generated by tools/icons.py. Centre hot points unless specified.',
             ' * Opaque icons use FLAT_ICON, with 0xf000 transparent. */',
             '#ifndef ICONS_H','#define ICONS_H']
    for i,(name,im,hot) in enumerate(entries):
        offset = 8+12*len(entries)+len(pixels)
        head += struct.pack('<HHIHH',*im.size,offset,*hot)
        pixels += encode(im)
        if name == 'font_33':
            lines += ['/* ASCII 33..126 at ICON_FONT + c - 33. Missing glyphs are empty.',
                      ' * Hot point (0,10) on baseline. Advance by width, 4 for a space. */',
                      f'#define ICON_FONT {i}']
        if name == 'big_a':
            lines += ['/* Capitals at ICON_BIG + c - 65. Hot point (0,18) on baseline.',
                      ' * Advance by width. The space follows Z. */',f'#define ICON_BIG {i}']
        if name == 'title_light':
            lines.append('/* FLAT_ADD only, centred over ICON_TITLE. Black contributes nothing. */')
        if name == 'book_page':
            lines += ['/* Centre book_page at (160,120). Positions below are screen coordinates.',
                      ' * Signs 2 x 4 cells of 60 x 44, centres (49+60*col, 54+44*row).',
                      ' * Art 3 x 4 cells of 48 x 52, centres (192+48*col, 42+52*row).',
                      ' * Paintings opposite at x-160. Rows and columns start at zero. */']
        if name in ('found_01','myth_01'):
            lines.append(f'#define ICON_{name[:-3].upper()} {i}')
        lines.append(f'#define ICON_{name.upper()} {i}')
    lines += [f'#define ICON_COUNT {len(entries)}','#endif','']
    blob = head+pixels
    publish(ROOT/'data/icons.dat',blob)
    publish(ROOT/'icons.h','\n'.join(lines).encode())
    return readback(blob,entries)


# Render proofs from the stored bytes while checking offset and hot point continuity.
def readback(blob,entries):
    magic,count = struct.unpack_from('<2I',blob)
    assert (magic,count) == (MAGIC,len(entries)), 'Bad DICN header'
    icons = {}
    pos = 8+12*count
    for i,(name,im,hot) in enumerate(entries):
        w,h,at,x,y = struct.unpack_from('<HHIHH',blob,8+12*i)
        assert (w,h,at,x,y) == (*im.size,pos,*hot), f'{name} has a stale DICN directory entry'
        p = np.frombuffer(blob,'<u2',w*h,at).reshape(h,w)
        assert ((p < 4096) | (p == CLEAR)).all(), f'{name} uses reserved high bits'
        rgba = np.stack([*((p >> n & 15)*17 for n in (0,4,8)), (p != CLEAR)*255],axis=2)
        icons[name] = Image.fromarray(rgba.astype('B')) if w*h else im
        pos += w*h*2
    assert pos == len(blob) and len(icons) == count, 'Duplicate icon or trailing DICN bytes'
    return icons


# Arrange the HUD over unmodified game captures so pale strokes must carry their own rim.
def proof(icons,bg):
    page = bg.copy()
    rows = ['flame flame flame_low flame_out   breath breath_half breath_out   aim aim_far aim_sign',
            'mouse_left mouse_right   arrow_u arrow_d arrow_l arrow_r   say_send say_self say_set',
            'key_shift key_space key_c key_q key_e key_f key_tab',
            'key_w key_a key_s key_d   crystal bed ring']
    for j,row in enumerate(rows):
        x = 24
        for name in row.split(' '):
            if name:
                im = icons[name]
                page.alpha_composite(im,(x,50+j*46-im.height//2))
                x += im.width
            x += 7
    return [page,typeproof(icons,bg),titleproof(icons,bg),*spreads(icons,bg)]


# Pair each study with both game frames. Zoom only after compositing.
def sheet(path,dark,bright,icons):
    rows = []
    for file in (dark,bright):
        bg = Image.open(file).convert('RGBA').resize((320,240),Image.Resampling.NEAREST)
        rows.append(proof(icons,bg))
    out = Image.new('RGB',(640,240*len(rows[0])))
    for x,pages in enumerate(rows):
        for y,page in enumerate(pages):
            out.paste(page,(x*320,y*240))
    out.resize((out.width*2,out.height*2),Image.Resampling.NEAREST).save(path)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sheet',nargs=3,type=Path,metavar=('OUTPUT','DARK','BRIGHT'))
    args = parser.parse_args()
    icons = build()
    if args.sheet:
        sheet(*args.sheet,icons)
