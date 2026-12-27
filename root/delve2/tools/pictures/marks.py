"""Two hands write the same eight paths. A cutter works from a compass point,
a soft stick from a rough dab. The notices use a third, blunt brush alphabet.
"""
import numpy as np
from PIL import Image, ImageDraw
from .paint import Brush, ramp, tile, mix, tone
from .workings import wood

# Stroke order follows game.md. The last leg of the spiral stops short of the dot.
PATHS = {
    'light': [(15,49),(15,15),(50,15)],
    'push': [(15,49),(49,49),(49,14)],
    'open': [(15,49),(15,15),(49,15),(49,49)],
    'fire': [(15,52),(15,32),(49,32),(49,12)],
    'wake': [(15,15),(15,49),(49,49),(49,15)],
    'rise': [(15,49),(49,49),(49,15),(15,15)],
    'after': [(12,12),(51,12),(51,51),(24,51),(24,30)],
    'hello': [(32,51),(32,12)]
}


# Distance to the stroke centre gives the two sloping facets of a V cut.
# The circular beginning has a separate lip so it survives at a distance.
def sign(name, points, chalk):
    b = Brush(123)
    y,x = np.indices((64,64))
    grain = b.n()[:64,:64]
    if chalk:
        x = x+b.n(12)[:64,:64]*.85
        y = y+b.n(10)[:64,:64]*.85
    d = np.full_like(x, 99, dtype=float)
    for (x0,y0),(x1,y1) in zip(points,points[1:]):
        dx = x-np.clip(x,min(x0,x1),max(x0,x1))
        dy = y-np.clip(y,min(y0,y1),max(y0,y1))
        d = np.minimum(d,np.hypot(dx,dy))
    r = np.hypot(x-points[0][0],y-points[0][1])
    if chalk:
        field = ramp('655049 9d917f fbf4d0', .47+.24*grain)
        return tile('chalk_sign_'+name, field, holes=np.minimum(d-2.4,r-6) > grain*.42)
    f = np.where(r < 7, np.where(r < 4.7,.22,.86), .11+d*.181)
    f -= .67*((d > 4) & (r > 6))
    field = ramp('201d28 543e38 9d7855 d9b478 f0dfb3', f+.035*grain)
    return tile('sign_'+name, field, holes=np.minimum(d-4.6,r-7) > grain*.18)


# Brush outlines on a four by six grid. Separate strokes leave gaps at the joints.
LETTERS = {
    'A': ('062046','1535'), 'D': ('06003041453606',), 'E': ('40000646','0333'),
    'F': ('400006','0333'), 'H': ('0006','4046','0343'), 'I': ('0040','2026','0646'),
    'L': ('000646',), 'N': ('06004640',), 'O': ('103041453616050110',),
    'P': ('06003041423303',), 'R': ('06003041423303','2346'),
    'S': ('40100102133344453606',), 'T': ('0040','2026'),
    'W': ('0006254640',), 'Y': ('002340','2326'), '3': ('003041423344453606','1333')
}


# Broad strokes on planks, with registration by eye and a little chipped paint.
def notice(index, lines):
    b = Brush(134+index)
    a = wood(58+index, 4).transpose(1,0,2)*.84
    im = Image.new('L',(128,128))
    d = ImageDraw.Draw(im)
    for x in (7,120):
        for y in (7,120):
            d.ellipse((x-2,y-2,x+2,y+2),fill=3)
    if lines:
        for j,line in enumerate(lines):
            scale = min(5, 110//(len(line)*6-2))
            y = 64+(2*j+1-len(lines))*16-3*scale
            for i,ch in enumerate(line):
                x = 64-((len(line)*6-2)*scale)//2+i*6*scale
                off = b.rng.integers(-1,2)
                for stroke in LETTERS.get(ch,()):
                    pts = [(x+int(u)*scale,y+int(v)*scale+off)
                           for u,v in zip(stroke[::2],stroke[1::2])]
                    d.line(pts,1,width=scale+1,joint='curve')
        if index == 2:
            d.line((6,24,49,53,73,72,117,105),2,width=6)
            d.line((12,111,57,61,118,18),2,width=5)
    else:
        for i in range(11):
            x,y = 13+i%3*36,12+i//3*29
            for j in range(4 if i != 10 else 2):
                u = int(x+j*6+b.rng.integers(-1,2))
                d.line((u,y,u+2,y+19),1,2)
            if i != 10:
                d.line((x-4,y+17,x+25,y+3),2,3)
    k = np.asarray(im)
    ink = np.array([[0,0,0],[246,218,157],[173,39,26],[40,35,35]])
    return tile(f'board_{index}',mix(a,tone(ink[k],b.n()*7), (k > 0)*(.96+.11*b.n())))


# Keep both runs in the same order for overlays that switch between hands.
def paintings():
    for chalk in (False, True):
        for name, points in PATHS.items():
            yield sign(name, points, chalk)
    for i,lines in enumerate((('DO NOT','ANSWER'),('IT ONLY','WANTS','TO PLAY'),('SHIFT','3'),()),1):
        yield notice(i,lines)
