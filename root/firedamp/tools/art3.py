#!/usr/bin/env python3
"""Drowned Cistern • python3 tools/art3.py writes data/3.look.
Local coordinates, both endpoints included. Hearth 120x100 clears (38,60)–
(81,93), stone y94. Lamp 36x64 clears (9,6)–(26,12), rim y13. Gate 44x84
sockets r4 at (22,20), (22,41), (22,62). Tube 22x40 speaks at (17,9).
Tablet 28x22, cache 26x18 with wood lid y0..5, altar 44x36 salt at (22,9).
Arch 128x104, window 48x64, slit 18x40, breach 90x70. Pillar 28 wide,
post 24 wide, both 16/32/12 high. Wall3 tiles, wall4 shutters, wall5 grout
at the high water line, wall6 lime. Other is a copper sluice.
Clutter a..h oil 20x25, crate 24x22, powder 18x25, coal bin 32x20, cart
44x26, watch light 22x47, planks 40x14, tallow 20x25. Hang a..d plumb
12x62, chimes 46x52, bucket 26x58, censer 32x54. Decor a..l plaque
78x18, urn 38x40, flood gauge 18x66, stopcock 58x36, shell 43x29,
tile 34x34, spring 52x53, oar 55x20, pipes 74x28, ladder 18x68, votive
32x38, ewers 57x28. Feature a..c lock 172x146, fountain 180x123, bath
158x114. Landmark-a 222x194, the lamp bearer. All four are wall reliefs.
Door 14x60, dark lens at (7,7), glowing rivets. Repeat rows 14..45.
"""
from math import pi, tau, cos, sin
import pack
from doors import door
import numpy as np
from paint import (Y, INK, SOOT, BARK, OAK, GOLD, BONE,
                   Relief, Panorama, bedrock, scree, courses, planks, mineral,
                   plating, fleece, flow, noise, blend, clip, curve, pipe, sheave,
                   spoke, chain, stamp, save, band, lozenge, profile, medal,
                   placard, cold_bowl, lock, provisions, sections, centres,
                   bracket, ladder, hearth_base, fracture)

DEEP, SEA, BLUE, TILE, LIME = '404553', '40565e', '466782', '508c91', 'bed1af'
MALACHITE, JADE, FOAM, CLAY, BRONZE = '457466', '5aaf95', 'a5e4c5', 'a17254', 'c49957'


def materials(p):
    """Lime leaches from turquoise glaze into basalt and rotten piles."""
    p.texture('rock', *bedrock(325, '56636d', 'a5a18c', 11, 19, pitch=3))
    p.texture('hardrock', *bedrock(399, '424963', '688394', 8, 12, hard=True, warp=.49))
    p.texture('dirt', *scree(321, '6d5149', 'b59059', LIME))
    p.texture('brick', *courses(348, BLUE, JADE, glazed=True))
    p.texture('wood', *planks(349, BARK, 'c29968', upright=True))
    p.texture('ore', *mineral(304, DEEP, SEA, BRONZE))
    p.texture('metal', *plating(355, MALACHITE, 'a7aa77', GOLD))
    p.texture('growth', *fleece(363, SEA, '6ea649', 'b1cb77'))
    p.texture('clear', *mineral(320, '5880af', '98d8ce', BONE, glass=True))
    p.texture('other', *plating(345, CLAY, BRONZE, LIME))
    p.texture('wall', *flow(345, DEEP, '4a7274', 4, -1, wet=.86))
    p.texture('wall2', *flow(361, '404155', '556675', 6, 0, depth=.74, wet=.85))
    # Reserve horizontal bonds for solid brick. On the far wall, water
    # streaks down tall glazed tiles whose joints break at different heights.
    c, z, strength = courses(355, '475570', '538897', glazed=True, wall=True)
    streak = clip(.48 + .46*noise(357, 32, 3))
    glaze = blend('425676', '589397', streak)
    p.texture('wall3', blend(c.transpose(1, 0, 2), glaze, .34), z.T, strength*.68)
    p.texture('wall4', *planks(376, SOOT, '786755', upright=True, wall=True))
    c, z, strength = courses(349, SEA, '4d7371', wall=True)
    deposit = clip(3-np.abs(Y-138-2*noise(323, 10))*.46+noise(352, 26, 4))
    p.texture('wall5', blend(c, LIME, .22*deposit), z+deposit, strength)
    p.texture('wall6', *flow(358, '414959', '657676', 9, 0, cross=True, wet=.93))


def arcade(v, x, spring, r, drop, w):
    """Joined vaults carry their weight through a succession of flared capitals."""
    v.line([(x, spring+drop), (x, spring)], w)
    v.box(x-w, spring-4, x+w, spring+2)
    v.poly([(x-w, spring), (x+w, spring), (x+w//3, spring+w), (x-w//3, spring+w)])
    arc = [(x+r+round(r*cos(t)), spring+round(1.17*r*sin(t)))
           for t in np.linspace(pi, tau, 48)]
    v.poly([(x, 0), (x+2*r, 0)]+arc[::-1])
    v.line(arc, max(1, w//2))


def distant(p):
    """A single flooded hall. Repeat the lower half of each pier in still water
    with a few broken horizontal glints where the hanging lamps are reflected.
    """
    rng = np.random.default_rng(302)
    v = Panorama(np.zeros((384, 512, 3))+(19, 38, 61))
    mist = noise(367, 8, 5, 4, v.x, v.y, (512, 384))
    v.sky += v.haze(145, 144, 130, 88)[..., None]*(80, 137, 118)
    v.sky += v.haze(410, 162, 96, 110)[..., None]*(35, 85, 82)
    v.sky += mist[..., None]*(3, 7, 9)
    for row, (base, r, width, start, c, alpha) in enumerate([
            (152, 16, 4, 4, (29, 75, 86), .36), (143, 32, 8, 16, (18, 57, 76), .53),
            (118, 64, 13, 77, (22, 50, 65), .83), (116, 128, 26, 18, (21, 30, 46), .98)]):
        for x in range(start, 512+start, 2*r):
            arcade(v, x, base, r, 205-base, width)
            if row > 0:
                v.box(x-width, 193-row*3, x+width, 204)
        v.wash(c, alpha)
        for i in range(start, 512+start, 2*r):
            if row < 2:
                v.spark(i+r, 175, (74, 64, 12), 5)
                continue
            j = base-6+int(rng.integers(-21, 8))
            x = i+r+(19 if row == 2 else 0)
            v.line([(x, 0), (x, j)])
            v.poly([(x-3, j), (x, j-5), (x+3, j), (x, j+5)])
            v.wash((35, 48, 52))
            v.spark(x, j, (239, 132, 43) if row == 3 else (133, 82, 35), 14, 2)
            v.line([(i-width//3, base+width), (i-width//3, 192-row*3)], 2)
            v.box(i-width, base-3, i+width, base-3)
            v.box(i-width, 193-row*3, i+width, 193-row*3)
        v.wash((101, 152, 142), .45)
        v.sky += v.haze(149, 191, 175, 19)[..., None]*(3, 12, 10)
    # Moss and chains break the near silhouette above the lamp.
    for x in (18, 274):
        for i in range(-18, 19, 3):
            j = int(rng.integers(83, 130))
            v.line([(x+i, 0), (x+i, j)], 2)
        for s in (-1, 1):
            v.poly(twig_shape(x+s*10, 117, s))
        v.line(curve([(x-128, 20), (x-52, 106), (x, 49)]), 2)
        v.line(curve([(x, 49), (x+42, 90), (x+128, 20)]), 2)
    v.wash((20, 27, 40))
    water = 203
    ly, lx = np.mgrid[water:384, :512]
    dist = ly-water
    ripple = np.sin(.91*dist+np.sin(lx*tau/128))*1.7 + rng.normal(size=(len(ly), 1))
    sy = np.clip(water-1-dist+(ripple*dist/58).astype(int), 0, water-1)
    mirror = v.sky[sy, (lx+np.rint(ripple).astype(int))%512]
    v.sky[water:] = (mirror*(.73-.002*dist)[..., None]+(2, 10, 15))
    for _ in range(315):
        x, y = int(rng.integers(512)), int(rng.integers(200, 375))
        v.line([(x, y), (x+int(rng.integers(2, 24)), y)])
    v.wash((110, 202, 190), .17)
    for x in (146, 402):
        for _ in range(21):
            y = int(rng.integers(215, 353))
            x0 = x+int(rng.integers(-10, 10))
            v.line([(x0, y), (x0+int(rng.integers(1, 8)), y)])
    v.wash((225, 174, 82), .52)
    p.vista = v.finish(p)


def twig_shape(x, y, s):
    """Stepped broken corbel attached to the nearest pier."""
    return [(x, y), (x+15*s, y), (x+15*s, y+4), (x+7*s, y+6), (x, y+22)]


def scallop(a, x, y, r, z=3):
    """Spread nine overlapping enamel ribs from one shell hinge."""
    for i in range(9):
        t = (i-4)*.325-pi/2
        u, v = spoke(x, y, t, round(r*(1-.017*(i-4)**2)))
        s = round(.19*r)
        a.disc(u, v, s, MALACHITE, z)
        a.line([(x, y), (u, v)], TILE if i%2 else JADE, z+1, max(2, s*2-1))
        a.line([(x, y), (u, v)], LIME if i%2 else SEA, z+2)
    medal(a, x, y, max(3, r//4), [SEA, BRONZE, LIME], z+2)


def pier(a, x, y, end, r=7):
    """Glazed shaft with a broad ram's-horn capital and matching foot."""
    profile(a, x, [(y, r+4), (y+4, r+3), (y+10, r-1), (end-6, r-1),
                   (end-3, r+2), (end, r+2)], SEA, TILE)
    for i in (-1, 1):
        a.line([(x+i*(r-2), y+9), (x+i*(r-2), end-5)], JADE, 5)
        medal(a, x+i*r, y+4, 3, [DEEP, BRONZE, LIME])
    band(a, y, x-r-4, x+r+4, [LIME, MALACHITE, BRONZE])
    band(a, end-4, x-r-3, x+r+3, [BRONZE, SEA, JADE, TILE, DEEP])


def hearth(p):
    """A domed kiln beneath a shell-shaped canopy. Twin spillways flank it."""
    a = Relief(120, 100)
    a.box((12, 46, 107, 94), SEA)
    for x in (19, 100):
        a.disc(x, 43, 16, TILE)
        pier(a, x, 44, 93, 9)
        scallop(a, x, 46, 13)
        lozenge(a, x, 76, 5, 13, BRONZE)
        lozenge(a, x, 76, 3, 9, BLUE, 5)
    medal(a, 60, 48, 38, [DEEP, BRONZE, SEA, JADE, TILE, SEA])
    scallop(a, 60, 49, 32)
    for i in range(17):
        u, v = spoke(60, 48, pi+i*pi/16, 40)
        lozenge(a, u, v, 2, 4, BRONZE, 5)
    lozenge(a, 60, 9, 6, 9, BRONZE, 6)
    lozenge(a, 60, 9, 3, 5, FOAM, 7)
    for r, c in [(32, DEEP), (31, JADE), (28, SEA), (25, LIME), (23, DEEP)]:
        a.arc((60-r, 66-r, 60+r, 66+r), 180, 360, c, 6, 3)
        for x in (60-r, 60+r):
            a.box((x-1, 66, x+1, 94), c, 5)
    a.box((38, 60, 81, 94), DEEP, 1)
    a.oval((38, 46, 81, 77), DEEP, 1)
    for j in range(4):
        band(a, 62+j*9, 39, 80, [SEA, INK], 1)
    for i in range(13):
        x, y = spoke(60, 66, pi+i*pi/12, 28)
        a.disc(x, y, 1, BRONZE, 7)
    lozenge(a, 60, 39, 6, 9, BRONZE, 7)
    a.disc(60, 39, 3, FOAM, 8)
    hearth_base(p, a, TILE, SEA, BRONZE)


def fittings(p):
    """Turned copper torch stand and a sluice gate with swelling counterweights."""
    a = Relief(36, 64, 'metal')
    profile(a, 18, [(13, 15), (17, 12), (22, 4), (29, 3), (35, 6), (42, 3),
                    (54, 4), (58, 11), (63, 14)], MALACHITE, JADE)
    for x, s in centres(36):
        a.line([(x+2*s, 3), (x+2*s, 17), (x+15*s, 28)], BRONZE, 4, 3)
        lozenge(a, x+2*s, 4, 2, 4, LIME, 5)
    medal(a, 18, 35, 6, [SEA, BRONZE, JADE, LIME])
    band(a, 59, 5, 30, [BRONZE, FOAM, SEA])
    cold_bowl(p, a, SEA, BRONZE, FOAM)
    a = Relief(44, 84, 'hardrock')
    profile(a, 22, [(0, 7), (5, 15), (19, 21), (30, 16), (42, 19),
                    (51, 15), (64, 18), (78, 21), (83, 21)], BLUE, SEA)
    for x, s in centres(44):
        a.line([(x+14*s, 0), (x+3*s, 17), (x+9*s, 31), (x+5*s, 42),
                (x+10*s, 51), (x+3*s, 79)], BRONZE, 4, 3, 'metal')
        for y, d in ((18, 5), (42, 7), (67, 6)):
            lozenge(a, x+d*s, y, 4, 9, JADE)
            lozenge(a, x+d*s, y, 2, 5, LIME, 5)
    for y in (4, 77):
        band(a, y, 11, 32, [DEEP, JADE, BRONZE], 4, 'metal')
    lock(p, a, BRONZE, (.66, .95, .78), (.045, .14, .09))
    provisions(p, SEA, BRONZE, FOAM, CLAY, 'f5ce62', 3)


def openings(p):
    """Three intersecting pours form each trefoil. The moulding follows the lobes."""
    for name, w, h, b in [('arch', 128, 104, 13), ('window', 48, 64, 7), ('slit', 18, 40, 4)]:
        a = Relief(w, h)
        y = w*2//5
        for j, c in [(0, DEEP), (1, BRONZE), (2, TILE), (b-3, JADE), (b-2, SEA), (b, None)]:
            a.oval((w//5+j, j, w-1-w//5-j, y*2-j), c, 4)
            for x in (w//4, w-1-w//4):
                r = w//4-j
                if r > 0:
                    a.disc(x, y, r, c, 4)
            a.box((j+1, y, w-2-j, h-1-j), c, 3)
        if w > 20:
            for x in (b//2, w-1-b//2):
                pier(a, x, y, h-2, b//2)
            for i in range(-3, 4):
                x = w//2+i*w//16
                v = round(y-(y-b//2)*np.sqrt(1-(i*.233)**2))
                lozenge(a, x, v, max(1, b//5), b//3, LIME, 6)
        band(a, h-b//2-1, 0, w-1, [LIME, SEA, TILE])
        stamp(p, name, a)
    a = fracture(322, DEEP, SEA, TILE)
    for x, y in [(17, 12), (70, 9), (78, 39), (11, 50)]:
        lozenge(a, x, y, 2, 3, BRONZE, 4)
    stamp(p, 'breach', a)


def columns(a, f, part, h):
    """Twined faience and narrow copper-bound piles."""
    for b, x, r, body, trim in [(a, 14, 8, MALACHITE, TILE), (f, 12, 5, CLAY, BARK)]:
        b.box((x-r, 0, x+r, h-1), body, 2)
        b.box((x-r//2, 0, x+r//2, h-1), trim, 3)
        if part == 'mid':
            for k in (-16, 0, 16, 32):
                b.line([(x-r, k-8), (x+r, k), (x-r, k+8)], JADE if b is a else OAK, 4, 2)
                b.disc(x, k+4, 1, BRONZE, 5)
        else:
            y = 0 if part == 'top' else h-5
            profile(b, x, [(0, x-2), (4, x-3), (13, r)] if y == 0 else
                    [(0, r), (h-5, x-3), (h-1, x-2)], body, trim)
            band(b, y, 0, b.w-1, [BRONZE, SEA, JADE, TILE, LIME], 5,
                 'metal' if b is f else None)
            if y == 0 and b is a:
                scallop(b, x, 14, 10, 5)


def light(a, x, y, g):
    """Pear-shaped wick glass suspended from a rolled hook."""
    a.arc((x-3, y-13, x+3, y-6), 0, 360, BRONZE, 4, 2)
    profile(a, x, [(y-9, 3), (y-6, 6), (y, 8), (y+6, 5), (y+10, 1)], SEA, TILE, 4)
    lozenge(a, x, y, 4, 7, BRONZE, 6)
    lozenge(a, x, y, 2, 4, g, 7)


def hangs(p, g):
    """A gauge weight, staggered chimes, bail bucket and pier lanterns."""
    a = Relief(22, 47, 'metal')
    profile(a, 11, [(13, 2), (40, 2), (44, 10), (46, 10)], SEA, BRONZE)
    light(a, 11, 13, JADE)
    stamp(p, 'clutter-f', front=a)
    a = Relief(12, 62, 'metal')
    chain(a, 6, 0, 48, BRONZE)
    lozenge(a, 6, 52, 5, 9, TILE)
    lozenge(a, 6, 52, 2, 7, LIME, 5)
    stamp(p, 'hang-a', front=a)
    a = Relief(46, 52)
    for j, x in enumerate(range(3, 45, 9)):
        y = 29+int(13*sin(j*1.7))
        chain(a, x, 0, y-9, MALACHITE)
        profile(a, x, [(y-9, 2), (y+3, 2), (y+6, 4)], BRONZE, LIME)
        a.disc(x, y+8, 1, TILE)
    stamp(p, 'hang-b', a)
    a = Relief(26, 58)
    chain(a, 13, 0, 29, BRONZE)
    a.arc((1, 26, 24, 50), 180, 360, BRONZE, 3, 2)
    profile(a, 13, [(38, 12), (55, 9), (57, 7)], TILE, JADE)
    band(a, 38, 0, 25, [LIME, BRONZE, SEA])
    stamp(p, 'hang-c', a)
    a = Relief(32, 54)
    chain(a, 16, 0, 34, BRONZE)
    light(a, 16, 43, g)
    stamp(p, 'hang-d', a)


def ewer(a, x, y, r):
    """A loop handle and a narrow foot steady a water jar. Its glaze has gone dull, or it would be taken for a thing of use."""
    a.arc((x, y-r, x+3*r//2, y+r//2), 225, 90, SEA, 3, 2)
    profile(a, x, [(y-3*r//2, r//2), (y-r, r//3), (y-r//2, r-1), (y, r),
                   (y+r-2, r//2), (y+r, r*2//3)], DEEP, SEA, 4)
    band(a, y-3*r//2, x-r//2-1, x+r//2+1, [MALACHITE, SEA], 5)
    for s in (-1, 1):
        a.line([(x+s*r, y-1), (x, y+r//2), (x-s*r, y-1)], MALACHITE, 6, 1)


def traces(p, g):
    """Record the work of monitoring, lifting and sharing the last clean water."""
    placard(p, 'decor-a', 'CISTERN', SEA, BRONZE, FOAM)
    a = Relief(38, 40)
    ewer(a, 15, 24, 14)
    stamp(p, 'decor-b', a)
    a = Relief(18, 66)
    bracket(a, 1, 0, 16, 66, [BRONZE, DEEP, SEA])
    for y in range(4, 64, 3):
        a.line([(4, y), (13 if (y-4)%12 == 0 else 8, y)], LIME)
    lozenge(a, 12, 28, 4, 3, JADE)
    stamp(p, 'decor-c', a)
    a = Relief(58, 36)
    pipe(a, [(5, 28), (29, 28), (29, 17), (52, 17)], 4, MALACHITE)
    sheave(a, 29, 16, 13, metal=BRONZE, trim=LIME, z=6)
    stamp(p, 'decor-d', a)
    a = Relief(43, 29)
    scallop(a, 21, 23, 18)
    stamp(p, 'decor-e', a)
    a = Relief(34, 34)
    bracket(a, 0, 0, 34, 34, [BRONZE, SEA, JADE, BLUE])
    for i in range(8):
        x, y = spoke(16, 16, i*pi/4, 9)
        lozenge(a, x, y, 3, 3, LIME if i%2 else TILE, 6)
    medal(a, 16, 16, 5, [DEEP, BRONZE, FOAM], 6)
    stamp(p, 'decor-f', a)
    a = Relief(52, 53)
    medal(a, 26, 17, 16, [SEA, TILE, BRONZE, MALACHITE])
    scallop(a, 26, 20, 14)
    a.disc(26, 20, 4, DEEP, 8)
    band(a, 39, 2, 49, [BRONZE, JADE, SEA])
    profile(a, 26, [(42, 22), (47, 17), (52, 7)], SEA, TILE)
    for j in (27, 31, 37):
        a.disc(26, j, 1, g, 6)
    stamp(p, 'decor-g', a)
    a = Relief(55, 20)
    a.line([(2, 18), (52, 2)], CLAY, 3, 3)
    a.poly([(0, 15), (14, 10), (21, 12), (14, 17), (1, 19)], BRONZE, 4)
    stamp(p, 'decor-h', a)
    a = Relief(74, 28)
    for j in (5, 18):
        pipe(a, [(5, j+3), (21, j+3), (28, j), (68, j)], 3, MALACHITE)
        for i in (14, 51):
            a.box((i, j-4, i+2, j+7), BRONZE, 5)
    stamp(p, 'decor-i', a)
    a = Relief(18, 68)
    ladder(a, 1, 0, 68, 15, CLAY, JADE)
    stamp(p, 'decor-j', a)
    a = Relief(32, 38)
    a.disc(16, 19, 15, SEA)
    light(a, 16, 19, FOAM)
    stamp(p, 'decor-k', a)
    a = Relief(57, 28)
    for x, r in ((9, 7), (26, 10), (46, 8)):
        ewer(a, x, 26-r, r)
    stamp(p, 'decor-l', a)


def waterline(a, y, seed):
    """Bleached horizontals catch on the relief where the water once stood."""
    rng = np.random.default_rng(seed)
    for _ in range(a.w//2):
        j = y+int(rng.normal(0, 3))
        i = int(rng.integers(a.w-9))
        a.line([(i, j), (i+int(rng.integers(2, 21)), j)], JADE if j > y else SEA, 5)


def features(p):
    """The lock's counterweights, a wall of drinking spouts and a stair bath."""
    a = Relief(172, 146)
    a.oval((24, 6, 147, 115), SEA, 2)
    scallop(a, 86, 63, 48)
    for x in (18, 153):
        pier(a, x, 28, 145, 12)
    for x in range(34, 141, 9):
        a.box((x, 58, x+8, 136), DEEP, 2)
        a.box((x+1, 61, x+8, 136), CLAY if x%2 else BARK, 3)
    for y in (54, 73, 122, 136):
        band(a, y, 29, 143, [BRONZE, TILE, SEA, DEEP], 5)
        for x in range(38, 140, 13):
            a.boss(x, y+1, 0, LIME, 7)
    for x in (46, 126):
        chain(a, x, 0, 92, BRONZE)
        medal(a, x, 90, 8, [SEA, LIME, BRONZE], 5)
    medal(a, 86, 92, 26, [DEEP, BRONZE, SEA], 5)
    sheave(a, 86, 92, 19, 0, JADE, LIME, 6)
    waterline(a, 113, 388)
    stamp(p, 'feature-a', a)
    a = Relief(180, 123)
    for x in (35, 145, 90):
        y = 40 if x != 90 else 26
        a.box((x-23, y, x+23, 102), SEA)
        medal(a, x, y, 23, [DEEP, BRONZE, TILE, SEA])
        scallop(a, x, y+4, 21)
        medal(a, x, y+8, 7, [BRONZE, JADE, DEEP], 7)
        for j in range(-2, 3):
            a.line([(x+j*4, y+25), (x+j*4, 96)], TILE, 3)
    for x in (7, 62, 118, 172):
        pier(a, x, 39, 100, 5)
    profile(a, 90, [(93, 89), (102, 81), (115, 68), (122, 72)], MALACHITE, TILE)
    band(a, 93, 0, 179, [LIME, BRONZE, SEA, JADE])
    for x in range(26, 156, 13):
        lozenge(a, x, 106, 5, 7, BLUE, 5)
        lozenge(a, x, 106, 2, 4, LIME, 6)
    stamp(p, 'feature-b', a)
    a = Relief(158, 114)
    for x in (61, 94, 126):
        pier(a, x, 6, 113)
    a.arc((58, 0, 130, 51), 0, 180, BRONZE, 5, 2)
    for i in range(11):
        x, y = 11*i, 22+i*8
        a.box((x, y, x+11, 113), SEA, 3)
        band(a, y, x, x+11, [LIME, BRONZE, TILE, MALACHITE], 4)
        lozenge(a, x+5, y+11, 4, 6, JADE, 4)
    ewer(a, 37, 33, 11)
    waterline(a, 85, 389)
    stamp(p, 'feature-c', a)


def bearer(p, g):
    """A broken processional icon, in profile, holding a still-burning lamp.
    The cloak's hems continue underwater in long washes of dissolved glaze.
    """
    a = Relief(222, 194)
    medal(a, 89, 57, 54, [DEEP, BRONZE, MALACHITE, TILE, SEA, BLUE, DEEP])
    for i in range(36):
        t = i*tau/36
        a.line([spoke(89, 57, t, 36 if i%3 == 0 else 41),
                spoke(89, 57, t, 49)], JADE if i%3 else BRONZE, 4, 2)
    a.arc((48, 16, 130, 98), 0, 360, BRONZE, 4)
    # Veil, a bowed forehead, the nose and the closed eyelid.
    a.poly([(13, 184), (30, 127), (49, 89), (62, 42), (83, 25), (105, 30),
            (116, 45), (92, 76), (97, 100), (126, 128), (146, 189)], SEA, 4)
    a.poly([(80, 53), (108, 37), (118, 47), (116, 57), (120, 68),
            (113, 68), (111, 72), (108, 73), (105, 79), (90, 76),
            (88, 90), (67, 77)], '86ad93', 5)
    a.poly([(87, 52), (110, 40), (117, 47), (111, 50), (104, 66),
            (97, 70), (89, 63)], LIME, 6)
    a.line([(102, 53), (110, 57), (114, 56)], SEA, 7, 2)
    a.line([(105, 71), (110, 72)], MALACHITE, 7)
    a.line([(116, 51), (76, 49), (49, 94), (33, 128)], MALACHITE, 6, 9)
    for j in range(5):
        pts = [(110-j*2, 36-j*2), (76-j*2, 39-j*3), (68-j*2, 93),
               (52-j*7, 117+j*15)]
        a.line(curve(pts), JADE if j%2 else TILE, 7, 4)
        a.line(curve(pts), BRONZE if j == 0 else SEA, 8)
    medal(a, 78, 55, 9, [SEA, BRONZE, LIME, TILE, BRONZE], 8)
    for j in (69, 76, 83):
        lozenge(a, 75, j, 3, 5, LIME, 7)
    # One hand raised, thumb and fingers close on a hooked handle.
    chain(a, 182, 63, 113, BRONZE)
    a.arc((163, 48, 188, 70), 155, 386, BRONZE, 5, 3)
    a.poly([(120, 119), (137, 96), (150, 74), (149, 60), (156, 47),
            (159, 51), (157, 62), (168, 54), (174, 55), (174, 67),
            (159, 81), (151, 112), (137, 126)], '86ad93', 6)
    for j in range(3):
        a.line([(164, 56+j*4), (172, 57+j*4)], LIME, 7, 2)
    a.line([(143, 86), (159, 94)], BRONZE, 7, 5)
    a.line([(143, 85), (159, 93)], LIME, 8)
    a.poly([(25, 183), (35, 132), (62, 88), (80, 91), (111, 114),
            (142, 92), (157, 104), (137, 157), (130, 186)], TILE, 6)
    for j in range(8):
        path = [(39+j*4, 167-j*10), (83, 54+j*21), (107+j*4, 196-j*5),
                (151-j*2, 110+j*6)]
        a.line(curve(path), SEA, 7, 4)
        a.line(curve(path), JADE if j%3 else BRONZE, 8, 2)
    medal(a, 64, 110, 14, [SEA, BRONZE, TILE, SEA], 8)
    scallop(a, 64, 115, 11, 9)
    for i in (-1, 1):
        a.line([(182, 102), (182+i*17, 123), (182, 145)], BRONZE, 5, 2)
    light(a, 182, 124, g)
    waterline(a, 153, 391)
    waterline(a, 181, 392)
    for x in range(23, 143, 14):
        a.line(curve([(x, 159), (x+int(11*sin(x)), 168), (x-10, 192-x%11)]), SEA, 6, 3)
    for y in range(160, 192, 3):
        for j in range(3):
            x = 15+j*39+(7*y)%23
            a.line([(x, y), (x+12+(y*j)%30, y)], BLUE if j == 1 else DEEP, 4)
    stamp(p, 'landmark-a', a)


def main():
    """Keep the surviving light confined to the censer, spring and icon."""
    p = pack.Pack(ambient=(.032, .075, .104), exposure=2.35, grade=(.96, 1., 1.04))
    g = p.glow((.42, .96, .72), (.17, .52, .39))
    materials(p)
    distant(p)
    hearth(p)
    fittings(p)
    openings(p)
    sections(p, columns)
    hangs(p, g)
    traces(p, g)
    features(p)
    bearer(p, g)
    door(p, 3)
    save(p, 3)


if __name__ == '__main__':
    main()
