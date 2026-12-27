"""A panorama is painted across eight pages at once. U follows the sky
array, east to north to west to south. The game looks out from inside,
so the silhouettes run right to left on the screen. Leave the sun room
to sink between the islands in the west.
"""
import numpy as np
from PIL import Image, ImageDraw
from .paint import tile

WIDTH, HEIGHT = 1024, 64
# Bright entries are reserved for tiny lamps, including the mast lights.
AIR, INK, SHALE, BLUE, ROSE, PLASTER, AMBER, RED, AQUA, WHITE, SNOW = range(11)
RGB = np.array([[0,0,0],[32,34,61],[68,61,88],[59,75,109],[123,74,85],
                [193,159,134],[255,152,55],[248,50,36],[65,178,230],[255,220,139],[198,219,247]])
LIGHT = np.array([0,0,0,0,0,0,20,24,16,24,0])


# Draw continuous irregular ridges through the indicated heights, including
# the wrap at east. Negative heights open stretches of unobstructed sea.
def ridge(image, heights, ink, seed):
    x = np.arange(WIDTH)
    xs, ys = np.array(heights).T
    level = np.interp(x, xs, ys, period=WIDTH)
    rng = np.random.default_rng(seed)
    for stride, amount in [(16,2.4),(4,1.2),(1,.67)]:
        knots = x[::stride]
        level += np.interp(x, knots, rng.uniform(-amount,amount,len(knots)), period=WIDTH)
    pen = ImageDraw.Draw(image)
    for u, h in enumerate(np.rint(level).astype(int)):
        if h > 0:
            pen.line((u,HEIGHT-h,u,HEIGHT-1), ink)


# A tapering two-band tower above the keeper's cottage. The small dark
# gap between roof and platform keeps the lantern readable in daylight.
def lighthouse(d):
    d.polygon([(289,63),(315,59),(328,51),(340,49),(345,43),(364,45),
               (368,54),(377,56),(387,63)], INK)
    d.polygon([(327,58),(340,49),(352,48),(346,52),(345,59),(335,60)], SHALE)
    d.rectangle((337,43,347,48), PLASTER)
    d.polygon([(335,43),(339,39),(345,39),(348,43)], ROSE)
    d.rectangle((339,45,340,47), AMBER)
    d.polygon([(348,46),(351,21),(356,21),(359,46)], PLASTER)
    d.rectangle((350,27,357,31), ROSE)
    d.rectangle((349,38,358,42), ROSE)
    d.rectangle((353,33,354,35), INK)
    d.rectangle((348,20,359,22), INK)
    d.rectangle((350,15,357,19), INK)
    d.rectangle((351,16,356,19), WHITE)
    d.polygon([(348,15),(353,11),(359,15)], INK)
    d.line((353,9,353,12), INK)
    for x,y in [(322,52),(327,50),(367,52)]:
        d.polygon([(x-1,y+3),(x,y-8),(x+2,y+2)], INK)


# Steamer seen broadside, with a lit promenade, inclined funnel and mast.
def steamer(d):
    d.polygon([(603,58),(615,59),(652,58),(648,63),(609,63)], INK)
    d.rectangle((612,54,644,58), PLASTER)
    d.rectangle((617,51,637,53), SHALE)
    d.polygon([(625,51),(627,46),(632,46),(631,51)], ROSE)
    d.line((626,46,632,46), INK, 2)
    d.line((614,48,614,55), INK)
    d.point((614,47), RED)
    for x in range(613,645,3):
        d.line((x,56,x+1,56), WHITE)
    d.line((611,61,646,61), ROSE)
    d.point((647,57), AQUA)


# Far and near land overlap in the east. Low lamps mark the roads that
# thread the hills and a fishing village just beyond the headland.
def sea():
    far, near = Image.new('L',(WIDTH,HEIGHT)), Image.new('L',(WIDTH,HEIGHT))
    ridge(far, [(0,34),(41,50),(75,33),(127,42),(209,19),(245,7),(299,13),
                (350,3),(384,-4),(428,7),(470,2),(530,-6),(601,-3),(669,10),
                (706,5),(767,18),(817,7),(862,29),(895,23),(963,47)], SHALE, 5)
    ridge(near, [(0,23),(29,16),(62,23),(87,17),(161,29),(202,10),(239,2),
                 (264,7),(297,3),(325,-5),(406,-5),(453,2),(469,6),(492,-5),
                 (652,-6),(694,4),(766,1),(782,10),(857,3),(913,18),(961,12)], BLUE, 4)
    d = ImageDraw.Draw(near)
    lighthouse(d)
    steamer(d)
    rng = np.random.default_rng(559)
    for start, count, y in [(241,13,59),(271,7,60),(725,12,62),(849,11,61),
                            (79,23,53),(902,16,58),(973,10,57)]:
        for i in range(count):
            x = start+i*3
            base = int(y+rng.integers(-2, 2))
            d.rectangle((x,base-2,x+3,63), INK)
            d.line((x,base-3,x+2,base-3), ROSE)
            if i%3 != 1:
                d.point((x+1,base-1), AMBER)
    return far, near


# One office tower. Windows in adjacent rooms form short runs, interrupted
# by unlit floors. No two crowns have quite the same aerials.
def tower(d, rng, x, w, y, front):
    body = int(rng.choice([INK,INK,SHALE,BLUE])) if front else SHALE
    d.rectangle((x,y,x+w-1,63), body)
    d.line((x,y,x,63), BLUE if body == INK else INK)
    if w >= 8:
        d.rectangle((x+2,y-2,x+w-3,y), body)
    if y < 36 and rng.random() < .46:
        d.line((x+3,y-7,x+3,y), INK)
        d.point((x+3,y-7), RED)
    colour = int(rng.choice([AMBER,AMBER,AQUA,WHITE]))
    for row in range(y+2,64,3):
        if rng.random() < .4:
            continue
        for u in range(x+2,x+w-1,3):
            if rng.random() < (.46 if front else .23):
                d.line((u,row,u+1,row), colour)


# Cables hang between the two pylons above a necklace of road lamps.
def bridge(d, a, b):
    d.rectangle((a-36,52,b+36,54), INK)
    for x in [a,b]:
        d.rectangle((x-1,28,x+1,63), INK)
        d.point((x,27), RED)
    for x in range(a-36,b+37):
        t = min(abs(x-a),abs(x-b))/((b-a)/2)
        y = round(28+18*t*(2-t))
        d.point((x,y), INK)
        if x%6 == 0:
            d.line((x,y,x,52), INK)
            d.point((x,51), AMBER)


# Leave a gap for the river. An observation tower and a stepped hotel
# make recognisable bearings when the driver turns on an elevated ramp.
def city():
    rng = np.random.default_rng(873)
    far, near = Image.new('L',(WIDTH,HEIGHT)), Image.new('L',(WIDTH,HEIGHT))
    for front, image in enumerate((far,near)):
        d = ImageDraw.Draw(image)
        x = 0
        while x < WIDTH:
            w = int(rng.integers(6,17) if front else rng.integers(3,11))
            y = int(rng.integers(32,59) if front else rng.integers(17,45))
            if 410 < x < 590:
                y = max(y, int(60-abs(x-502)*.24))
            if not front or not 420 < x < 586:
                tower(d,rng,x,w,y,front)
            x += w + int(rng.integers(0,3))
    d = ImageDraw.Draw(near)
    bridge(d,466,538)
    # The north-east observation deck and southern transmitter have
    # different silhouettes, so a turn changes the driver's bearings.
    d.polygon([(137,63),(142,21),(144,21),(149,63)], INK)
    d.line((143,3,143,24), INK)
    d.point((143,2), RED)
    d.ellipse((131,14,155,22), INK)
    d.line((132,17,154,17), AQUA)
    d.line((134,20,152,20), AMBER)
    for u in (781,821):
        d.line((801,10,u,62), SHALE)
    d.line((801,5,801,63), INK, 3)
    for y in (5,12,19,26):
        d.line((800,y,802,y), RED)
    for i in range(3):
        r = 4+i*4
        y = 10+i*7
        tower(d,rng,305-r,2*r+1,y,True)
        d.line((305-r,y,305+r,y), RED if i == 0 else AMBER)
    for x in (910,932):
        tower(d,rng,x,12,14,True)
        d.line((x+1,15,x+1,50), AQUA)
    d.rectangle((921,21,932,25), INK)
    d.line((922,23,931,23), AMBER)
    return far, near


# The two halves of a page align at the horizon. Keep all eight pages
# contiguous in the catalogue, even across the eastward seam.
def paintings():
    for draw in (sea, city):
        yield from panorama(draw.__name__, *draw())


# Regional painters draw both distances before the cut, so girders and
# ridges cross page edges exactly as they do in the first two landscapes.
def panorama(name,far,near):
    panels = np.vstack([np.asarray(far), np.asarray(near)])
    for k, indices in enumerate(np.hsplit(panels,8)):
        yield tile(f'ring_{name}_{k}', RGB[indices], LIGHT[indices], indices == AIR)


# The first pass of a landscape is two independent rows of transparent air.
def layers():
    return Image.new('L',(WIDTH,HEIGHT)), Image.new('L',(WIDTH,HEIGHT))
