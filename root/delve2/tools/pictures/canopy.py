"""Cut paper for the Wood. The same neutral stage takes indigo and amber
light. The silver edge on each knuckle is a strip of unpainted paper.
"""
import numpy as np
from PIL import Image, ImageDraw
from .grove import SILVER
from .paint import Brush, X, Y, mix, ramp, tile


# The thumb forks early. Bent knuckles, small shoots and a torn cuff make
# the five branches less regular than the teeth of a comb.
def crown():
    paper = Image.new('L', (128, 128))
    pen = ImageDraw.Draw(paper)
    pen.polygon([(52,127),(48,107),(28,75),(39,66),(64,61),(94,67),
                 (88,88),(74,109),(73,127)], fill=148)
    for path, width in (
        ([(43,90),(22,79),(15,58),(4,47)], 11),
        ([(42,77),(32,55),(33,32),(24,18)], 10),
        ([(55,76),(51,47),(59,27),(55,3)], 11),
        ([(70,75),(79,49),(80,27),(91,12)], 10),
        ([(85,77),(102,62),(106,43),(120,33)], 8),
    ):
        for j,(a,b) in enumerate(zip(path,path[1:])):
            pen.line([a,b], fill=147-j*13, width=width-3*j)
    for twig in ([(15,59),(18,44),(14,37)], [(32,48),(21,39),(19,29)],
                 [(33,40),(42,30),(43,19)], [(57,28),(68,17),(68,8)],
                 [(80,35),(95,27),(99,18)], [(101,63),(116,60),(123,51)],
                 [(60,78),(59,53),(66,42)], [(76,102),(88,94),(100,83)]):
        pen.line(twig, fill=123, width=3)
    for x,y in ((24,21),(66,15),(93,28),(14,45),(106,52),(112,60),(56,10)):
        pen.polygon([(x,y),(x-6,y-4),(x-7,y-9),(x-1,y-6)],fill=184)
    ink = np.asarray(paper)
    edge = (np.roll(ink, 3, axis=1) == 0) | (np.roll(ink, 2, axis=0) == 0)
    b = Brush(61)
    grain = b.n(20,3)*.13 + b.n(55,9)*.05
    colour = ramp('241e37 5c4550 937467 b7b2a6 f1edce', ink/327+grain+.46*edge)
    return tile('tree_crown', colour, holes=ink == 0)


# Draw a receding band of bare trees. Duplicate trunks crossing the seam
# on both sides so a whole grove can run around a corner.
def grove(seed, count, base, height):
    rng = np.random.default_rng(seed)
    mask = Image.new('L', (128,128))
    pen = ImageDraw.Draw(mask)
    for i in range(count):
        x = int((i+rng.uniform(.1,.9))*128/count)
        h = int(height*rng.uniform(.58,1.12))
        y = base-h
        lean = int(rng.integers(-6,7))
        for root in (x-128, x, x+128):
            w = root+lean
            pen.polygon([(root-3,base),(w-1,y+9),(w+1,y+9),(root+3,base)],fill=255)
            for sign in (-1,1):
                pen.line([(w,y+18),(w+6*sign,y+13),(w+9*sign,y+4)],fill=255,width=2)
                pen.line([(w,y+11),(w+3*sign,y+3),(w+3*sign,y)],fill=255,width=1)
                pen.line([(w+6*sign,y+13),(w+11*sign,y+10)],fill=255,width=1)
            pen.line([(w,y+13),(w-1,y-4)],fill=255,width=2)
    return np.asarray(mask)/255


# A low disc and two banks of trees on a 34 by 13 metre cloth.
# Its upper corners are cropped by the sloping roof of the Clearing.
def forest(moon):
    b = Brush(65 if moon else 66)
    veil = b.n(4,16)*.055 + b.n(9,42)*.025
    d = np.hypot((X-63)*34/13, Y-66)
    value = .12 + .73*np.exp(-((Y-82)/54)**2) + veil
    if moon:
        value += .22*np.exp(-(d/59)**2)
    else:
        value += .12*np.sin(X*.098+1.2)*np.sin(Y*.027)
    c = ramp('1b1c34 353349 696282 9ca5ba bbc9c6', value)
    if moon:
        pits = b.n(13, 6) + .42*b.n(26, 10)
        disc = ramp('778aa7 bbd6d8 fbf7d7',.68 + veil*1.3 + .11*pits - .24*(pits < -.78))
        disc_mask = d < 47
        c = mix(c, disc, disc_mask.astype(float))
    for i,(n,h) in enumerate(((13,57),(8,72))):
        cover = grove(224+i,n,124,h)
        haze = np.clip((Y-63)/58+veil,0,1)
        pigment = ramp('17172a 4f465e 9793a3',.40-.38*i+.50*haze)
        c = mix(c,pigment,cover)
        if moon:
            disc_mask &= cover == 0
    mist = np.clip((Y-85)/32+veil*1.8,0,1)
    c = mix(c,ramp('67738c bcc8c2',.45+veil*2),mist)
    # At sixty metres the distance shading consumes almost all the light.
    # Keep a pearl disc, with the branches in front lit normally.
    if moon:
        return tile('wood_moon', c, np.where(disc_mask, 16, 0))
    return tile('wood_distance', c)


# Slivers of colour in layers like smoke. Leave the ends ragged so the
# outlines never describe the rectangles that carry them.
def mist():
    b = Brush(82)
    sinuous = Y + 11*np.sin(X/25) + 6*b.n(4, 3)
    f = np.sin(np.pi*X/128)**2*np.exp(-((sinuous-64)/29)**2)
    strands = b.n(4, 26)*.175 + b.n(12, 64)*.12
    return tile('wood_mist', ramp('263249 475a75 94b1c4',f*.66 + strands),
                holes=(f + strands < .55) | (f < .15))


# Fire behind a broken jade lantern. A few high seams remain incandescent
# after all the greens have faded into distance shading.
def lantern():
    b = Brush(228)
    chip, seam, u, v = b.stone(6, 5, X+b.n(6), Y+b.n(6))
    f = .47 + chip*.17 + u*.26 + v*.21 + b.n(14)*.029
    cracks = seam < .062
    pigment = ramp('173344 245548 3a9261 7ac868 e4de83',f)
    pigment[cracks] = [234, 211, 93]
    return tile('shell_lit', pigment, np.where(cracks,24,np.where(f > .57,16,0)))


# Vary the direction and the colour of every fallen leaf. Keep a bare
# curve through the middle where the swing has brushed the ground.
def leaves():
    b = Brush(386)
    petals = Image.new('L',(128,128))
    pen = ImageDraw.Draw(petals)
    for _ in range(95):
        a = b.rng.uniform(0, np.pi*2)
        r = b.rng.uniform(23,54)
        pos = np.array([64+np.cos(a)*r,64+np.sin(a)*r])
        a += b.rng.uniform(-2,2)
        u = np.array([np.sin(a),np.cos(a)]) * b.rng.uniform(4,9)
        v = np.array([u[1],-u[0]])*.45
        colour = int(b.rng.integers(40,189))
        pen.polygon([tuple(pos-u),tuple(pos+v),tuple(pos+u)],fill=colour)
        pen.polygon([tuple(pos-u),tuple(pos-v),tuple(pos+u)],fill=colour+43)
    ink = np.asarray(petals)
    return tile('wood_leaves',ramp('39243a 753942 b47342 e1b757 f1e099',ink/255),
                holes=ink == 0)


# A handful of small lily pads, each with its own missing wedge.
def lilies():
    b = Brush(519)
    pigment = np.zeros((128,128,3))
    shine = np.zeros((128,128))
    for i in range(24):
        x,y = b.rng.uniform(22,106,2)
        if np.hypot(x-64,y-64) > 44:
            continue
        d = np.hypot(X-x,Y-y)/b.rng.uniform(8,19)
        a = np.arctan2(Y-y,X-x)+b.rng.uniform(0,6)
        pad = (d < 1) & (np.cos(a) < .96)
        f = b.rng.uniform(.25,.65)+.21*(d > .88)+.09*np.cos(a*10)
        pigment[pad] = ramp('1d3449 326269 6e9c72 a6bc86 dbdab4',f)[pad]
        shine[pad] = 0
        if i % 4 == 0:
            flower = d < .37+.11*np.cos(a*7)
            pigment[flower] = [248,211,186]
            shine[flower] = 20
    return tile('pond_lilies',pigment,shine,pigment[...,0] == 0)


# The valley vault takes one full woodland frieze from top to bottom.
# Use a much finer litter of leaves on the ground at that same map scale.
def litter():
    b = Brush(761)
    c, gap, u, _ = b.stone(26, 39, X+b.n(17)*.5, Y-X*.63+b.n(22)*.5)
    field = .44 + .29*c - .12*(gap < .13) + .16*(abs(u) < .09) + .065*b.n(16)
    return tile('silver_litter', ramp(SILVER, field))


# Keep these additions at the end of the permanent picture catalogue.
def paintings():
    yield crown()
    yield forest(True)
    yield forest(False)
    yield mist()
    yield lantern()
    yield leaves()
    yield lilies()
    yield litter()
