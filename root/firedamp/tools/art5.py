#!/usr/bin/env python3
"""Slag Foundry • python3 tools/art5.py writes data/5.look.
Local coordinates, both endpoints included. Hearth 120x100 clears (38,60)–
(81,93), stone y94. Lamp 36x64 clears (9,6)–(26,12), rim y13. Gate 44x84
sockets r4 at (22,20), (22,41), (22,62). Tube 22x40 speaks at (17,9).
Tablet 28x22, cache 26x18 with wood lid y0..5, altar 44x36 salt at (22,9).
Arch 128x104, window 48x64, slit 18x40, breach 90x70. Pillar 28 wide,
post 24 wide, both 16/32/12 high. Clutter a..h oil 20x25, crate 24x22,
powder 18x25, coal bin 32x20, cart 44x26, watch light 22x47, planks
40x14, tallow 20x25. Hang a..d chain 10x66, hook 38x67, magnet 52x52,
hopper 46x59. Decor a..l placard 78x18, gauge 42x41, tongs 28x54, hatch
52x40, turnwheel 38x38, anvil 50x33, flues 72x42, respirator 35x34, tools
68x48, test casting 38x32, tap 56x29, patent 60x38. Feature a..c press
170x146, blower 182x122, breaker 158x118. Landmark-a 238x198, the last
pour. Wall3 firebrick, wall4 cladding, wall5 plates, wall6 ash. Other is
slag. Lit points on decor-b, decor-k and the ladle's lip.
Door 14x60, dark lens at (7,7), glowing rivets. Repeat rows 14..45.
"""
from math import pi
import pack
from doors import door
import numpy as np
from paint import (X, Y, INK, SOOT, IRON, SILVER, BARK, OAK, GOLD, BONE, RUST,
                   Relief, Panorama, bedrock, scree, courses, planks, mineral,
                   plating, fleece, flow, noise, shards, clip, blend, stamp, save,
                   spoke, band, medal, profile, lock, provisions,
                   cold_bowl, sections, hearth_base, centres, chain, fracture,
                   placard, bracket, sheave, pipe, portal, ladder)

SCALE, RED, OXIDE, PATINA = '5a4144', 'ac493f', 'c46341', '7f604e'
STEEL, YELLOW, TIN, COKE = '656674', 'ffcf51', 'b4a28b', '46424b'


def materials(p):
    """Basalt cuts through beds of old ash and skins of half-set clinker."""
    p.texture('rock', *bedrock(525, '544452', 'ac775e', 10, 18, pitch=4))
    p.texture('hardrock', *bedrock(572, '414051', '75737e', 8, 9, hard=True, warp=.32))
    p.texture('dirt', *scree(552, '6e4b48', 'aa7556', TIN))
    p.texture('brick', *courses(548, RUST, OXIDE))
    p.texture('wood', *planks(522, BARK, 'b67045', rails=True))
    p.texture('ore', *mineral(555, INK, '6e504f', YELLOW))
    p.texture('metal', *plating(557, '524f5a', '948575', OXIDE))
    p.texture('growth', *fleece(511, RUST, 'ae7544', YELLOW))
    p.texture('clear', *mineral(590, '696173', 'cb9a51', BONE, glass=True))
    c, h, s = bedrock(532, INK, '69515a', 21, 20)
    vein = noise(538, 4)
    _, _, _, d = shards(503, 10, 16, X+6*vein, Y+12*noise(599, 7))
    split = clip(1.6-d*2)*clip(vein*1.82+.24)
    p.texture('other', blend(c, OXIDE, split), h*.7-1.3*split, s)
    p.texture('wall', *flow(521, '41404b', '804c46', 5, 2, depth=1.9, coal=True))
    p.texture('wall2', *flow(547, '44404a', '76574f', 4, 0, cross=True, depth=2.1))
    p.texture('wall3', *courses(544, SCALE, '854f45', wall=True))
    p.texture('wall4', *planks(551, SOOT, '7c5a4e', upright=True, wall=True))
    p.texture('wall5', *plating(554, COKE, '70605b', PATINA, wall=True))
    p.texture('wall6', *flow(558, COKE, '755b5c', 8, 0, wet=.08))


def chimney(v, x, y, r, bottom):
    """Rings reinforce the chimney at its crown and where it enters the stack."""
    v.poly([(x-r, y), (x+r, y), (x+2*r, bottom), (x-2*r, bottom)])
    for j in (y, y+2*r):
        v.box(x-r-2, j, x+r+2, j+max(1, r//3))
    v.box(x-3*r, bottom-3*r, x+3*r, bottom)


def distant(p):
    """Twilight from below. Smoke catches the light above the white-hot spill."""
    v = Panorama(np.zeros((384, 512, 3))+(39, 25, 44))
    rng = np.random.default_rng(591)
    air = noise(505, 6, 8, 5, v.x+.38*v.y, v.y, (512, 384))
    v.sky += v.haze(143, 157, 140, 122)[..., None]*(185, 87, 33)
    v.sky += v.haze(402, 189, 88, 125)[..., None]*(99, 44, 19)
    v.sky += air[..., None]*(20, 12, 10)
    for j, (n, y, tone) in enumerate([(31, 173, (100, 46, 53)),
                                       (16, 192, (63, 32, 44)), (6, 231, (37, 24, 37))]):
        for i in range(n):
            x = int((i+rng.uniform(-.21, .21))*512/n)
            r = int(rng.integers(2+j*2, 5+4*j))
            h = int(rng.integers(35, 143))
            if j == 2:
                x, h, r = [(2, 44, 18), (76, 19, 10), (218, 59, 15), (270, 104, 9),
                           (370, 82, 11), (456, 113, 8)][i]
            chimney(v, x, h, r, y)
            v.box(x-3*r, y-int(rng.integers(19, 60)), x+4*r, y)
        v.box(0, y, 511, 384)
        v.wash(tone, [.43, .78, 1][j])
        for _ in range(18+5*j):
            x, h = int(rng.integers(512)), int(rng.integers(y-28, y-4))
            v.box(x, h, x+int(rng.integers(1, 3+j)), h+1)
        v.wash((245, 133, 46), .45+.12*j)
        v.sky += v.haze(141, 176, 82, 61)[..., None]*(29, 17, 3)
    # The transfer bridge and the door of the central furnace.
    for x, u, y in [(0, 241, 112), (260, 512, 136)]:
        for h in (y-7, y, y+2, y+13):
            v.line([(x, h), (u, h)])
        for i in range(x, u, 14):
            v.line([(i, y-7), (i, y+13), (i+14, y)])
    v.box(106, 143, 181, 227)
    v.poly([(105, 144), (120, 122), (167, 122), (182, 144)])
    v.wash((39, 26, 38))
    for x, y, bottom in ((144, 146, 201), (341, 177, 209), (469, 183, 211)):
        v.oval(x-9, y-6, x+9, y+15)
        v.box(x-9, y, x+9, bottom)
        v.wash((251, 110, 28))
        v.line([(x-1, y+1), (x-1, bottom)], 5)
        v.wash((255, 215, 99))
        v.spark(x, y+8, (157, 74, 15), 53, 6)
        v.spark(x, bottom, (167, 76, 19), 45, 6)
    for j in range(3):
        y = 201+j*55
        x = (143, 332, 95)[j]
        path = [(x-256, y+8), (x-167, y+10), (x-17, y-1), (x+70, y),
                (x+192, y+7), (x+256, y+8)]
        for w, c in [(21, (77, 32, 38)), (12, (156, 52, 31)), (6, (238, 97, 27)),
                     (2, (255, 176, 53))]:
            v.line(path, w+j*2)
            v.wash(c, 1-j*.12)
        if j == 0:
            for u, k in ((144, 200), (341, 208), (469, 210)):
                v.line([(u-1, k-14), (u-1, k)], 5)
            v.wash((255, 202, 90))
        for _ in range(26):
            u = int(rng.integers(512))
            k = y+int(rng.integers(2, 27))
            v.box(u, k, u+int(rng.integers(3, 15)), k+int(rng.integers(1, 4)))
        v.wash((42, 25, 39), .85)
        # Rail carts cross the gutters above the stream.
        for u in (x-147, x+99):
            v.poly([(u-19, y+24), (u-16, y-23), (u-11, y-23), (u-8, y+24)])
            v.box(u-19, y-19, u+29, y-15)
            v.line([(u-13, y), (u+11, y-15)], 3)
            v.box(u+17, y-15, u+21, y+23)
            v.box(u-14, y-23, u+22, y-23)
        v.wash((32, 22, 34), .95)
    for x in (27, 245, 405):
        v.line([(x, 0), (x, 384)], 9)
        v.line([(x+7, 0), (x+7, 384)], 2)
        v.line([(x, 265), (x+84, 352)], 8)
        v.box(x-10, 243, x+11, 252)
    v.box(0, 348, 511, 364)
    v.wash((22, 20, 31))
    for _ in range(137):
        x = int(rng.integers(512))
        y = int(rng.integers(15, 344))
        v.spark(x, y, (86, 41, 12), 3, .56)
    p.vista = v.finish(p)


def bolts(a, pts, r=1, z=6, mat=None):
    """Alternate the value of rivets to set them off from the oxide."""
    for i, (x, y) in enumerate(pts):
        a.boss(x, y, r, TIN if i%3 else OXIDE, z, mat)


def plate(a, x, y, w, h, c=RUST, z=3, mat=None):
    """Reinforced plate sheared at all four corners."""
    u, v = x+w-1, y+h-1
    d = min(5, w//4, h//4)
    for j, col in enumerate([INK, STEEL, c]):
        a.poly([(x+d, y+j), (u-d, y+j), (u-j, y+d), (u-j, v-d),
                (u-d, v-j), (x+d, v-j), (x+j, v-d), (x+j, y+d)], col, z+j, mat)
    bolts(a, [(i, k) for i in (x+d, u-d) for k in (y+d, v-d)], 1, z+3, mat)


def vents(a, x, y, n, h, c, z=6):
    """Recess vertical fins into the hot side of a machine."""
    a.box((x-2, y-2, x+4*n-1, y+h+1), INK, z)
    for j in range(x, x+4*n, 4):
        a.line([(j, y), (j, y+h-1)], c, z+1, 2)


def hearth(p):
    """A squat, three-flue blast furnace, with jaws held open by pistons."""
    a = Relief(120, 100)
    for x, y in ((30, 10), (89, 10), (60, 0)):
        a.box((x-8, y, x+8, 40), STEEL)
        a.box((x-2, y, x+3, 40), IRON, 3)
        for k in (y, y+10):
            band(a, k, x-10, x+10, [OXIDE, RUST, INK])
    plate(a, 14, 27, 92, 65, STEEL)
    for x, s in centres(120):
        u = x+12*s
        pipe(a, [(u, 83), (u, 42), (x+s*35, 42)], 6, RUST, 4)
        plate(a, u-11, 47, 23, 47, RED, 5)
        vents(a, u-5, 66, 3, 15, OXIDE, 8)
        medal(a, u, 43, 11, [INK, IRON, SCALE, TIN, RUST], 5)
        a.boss(u, 43, 3, GOLD, 11)
    a.box((32, 49, 87, 93), INK, 6)
    plate(a, 25, 25, 70, 30, RED, 6)
    vents(a, 40, 32, 11, 14, OXIDE, 9)
    for x in (34, 85):
        a.box((x-3, 55, x+3, 93), IRON, 6)
        a.line([(x, 55), (x, 93)], TIN, 7, 2)
        for y in (57, 82):
            a.box((x-5, y, x+5, y+6), STEEL, 8)
            a.boss(x, y+3, 1, OXIDE, 9)
    for j in range(6):
        a.line([(38+8*j, 55), (35+8*j, 58)], YELLOW, 7, 3)
    hearth_base(p, a, RED, SCALE, TIN)


def fittings(p):
    """Floor burner and interlocking blast shutter built around the three seals."""
    a = Relief(36, 64, 'metal')
    profile(a, 18, [(13, 15), (22, 10), (26, 5), (54, 5), (63, 16)], RUST, OXIDE)
    for x in (7, 29):
        pipe(a, [(x, 2), (x, 25), (18, 35)], 2, STEEL)
    plate(a, 4, 53, 28, 11, RED)
    medal(a, 18, 36, 8, [INK, IRON, SCALE, YELLOW], 4)
    a.disc(18, 36, 3, STEEL, 8)
    cold_bowl(p, a, STEEL, OXIDE, YELLOW)
    a = Relief(44, 84, 'hardrock')
    a.box((7, 0, 36, 83), COKE)
    for x in (8, 35):
        a.line([(x, 0), (x, 83)], IRON, 3, 6, 'metal')
        a.line([(x, 0), (x, 83)], STEEL, 4, 2, 'metal')
    for y in (20, 41, 62):
        plate(a, 0, y-9, 44, 19, RED, 4, 'metal')
        for x in (8, 36):
            a.line([(x-2, y+3), (x+1, y-3)], GOLD, 7, 2, 'metal')
    for y in (3, 77):
        band(a, y, 2, 41, [RUST, RED, TIN, INK], 3, 'metal')
    lock(p, a, IRON, (1, .67, .23), (.23, .105, .026))
    provisions(p, STEEL, RED, YELLOW, BARK, 'eeeeef', 5)


def openings(p):
    """Match the outline to cut steel corners and interrupt it with bolted lugs."""
    for name, w, h, r, b in [('arch', 128, 104, 30, 12), ('window', 48, 64, 13, 7),
                              ('slit', 18, 40, 6, 4)]:
        a = Relief(w, h)

        def cut(i):
            """Vertices of a pressed frame in clockwise order."""
            d = r+i//2
            return [(d, i), (w-1-d, i), (w-1-i, d), (w-1-i, h-1-d), (w-1-d, h-1-i),
                    (d, h-1-i), (i, h-1-d), (i, d)]
        portal(a, name, cut(b), [(cut(i), c) for i, c in
                                 [(0, INK), (1, IRON), (2, RUST), (b-2, OXIDE), (b-1, INK)]])
        if w >= 48:
            bolts(a, cut(b//2), 2 if w > 48 else 1, 7)
            for x in (0, w-b-1):
                plate(a, x, h//2-9, b+1, 18, STEEL, 7)
            for y in (0, h-b):
                plate(a, w//2-b, y, 2*b, b, RED, 7)
        stamp(p, name, a)
    a = fracture(572, INK, RUST, STEEL)
    for x, y, u, v in [(21, 13, 36, 24), (66, 11, 60, 29), (16, 43, 28, 39),
                       (74, 51, 60, 48)]:
        a.line([(x, y), (u, v)], IRON, 5, 3)
        a.boss(x, y, 1, RED, 6)
    stamp(p, 'breach', a)


def columns(a, f, part, h):
    """An open lattice girder behind a solid piston in a steel sleeve."""
    f.mat = 'metal'
    for x in (5, 22):
        a.line([(x, 0), (x, h-1)], IRON, 3, 4)
        a.line([(x+1, 0), (x+1, h-1)], RUST, 4, 2)
    f.box((6, 0, 17, h-1), STEEL, 3)
    f.box((8, 0, 11, h-1), TIN, 4)
    if part == 'mid':
        a.line([(5, -1), (22, 16), (5, 32)], RED, 5, 4)
        bolts(a, [(6, 1), (22, 16)])
        plate(f, 3, 10, 18, 12, RED)
    else:
        for b in (a, f):
            y = 0 if part == 'top' else 2
            plate(b, 0, y, b.w, 10, RED)
            band(b, y+1, 2, b.w-3, [OXIDE, RUST], 5)


def hangs(p):
    """A stoppable signal post, lifting gear and a coal chute."""
    a = Relief(22, 47, 'metal')
    a.box((8, 10, 13, 46), IRON, 3)
    plate(a, 0, 37, 22, 10, STEEL)
    plate(a, 2, 0, 18, 26, RED)
    medal(a, 11, 12, 6, [INK, GOLD, OXIDE], 7, 'glass')
    stamp(p, 'clutter-f', front=a)
    a = Relief(10, 66, 'metal')
    chain(a, 5, 0, 64, IRON)
    stamp(p, 'hang-a', front=a)
    a = Relief(38, 67, 'metal')
    chain(a, 19, 0, 34, IRON)
    medal(a, 19, 32, 9, [INK, RED, STEEL, TIN])
    a.line([(19, 37), (19, 43), (8, 51)], IRON, 5, 6)
    a.arc((4, 40, 33, 65), 350, 194, IRON, 6, 6)
    a.poly([(27, 54), (32, 41), (34, 54)], TIN, 6)
    stamp(p, 'hang-b', front=a)
    a = Relief(52, 52)
    for x in (10, 41):
        chain(a, x, 0, 28, TIN)
        plate(a, x-8, 21, 17, 30, STEEL)
    plate(a, 0, 20, 52, 17, RED, 6)
    for i in range(4):
        a.line([(13+8*i, 32), (17+8*i, 24)], YELLOW, 9, 3)
    stamp(p, 'hang-c', a)
    a = Relief(46, 59)
    profile(a, 23, [(0, 21), (31, 21), (48, 8), (58, 8)], RUST, RED)
    for y in (3, 29):
        plate(a, 0, y, 46, 9, STEEL)
    vents(a, 14, 15, 5, 11, IRON)
    band(a, 54, 11, 35, [OXIDE, TIN, STEEL, INK])
    stamp(p, 'hang-d', a)


def gauge(a, x, y, r, needle, z=4):
    """Black dial with an overrun sector and a pointed needle."""
    medal(a, x, y, r, [INK, TIN, STEEL, SOOT], z)
    for i in range(11):
        t = (i-1)*pi/8+pi
        a.line([spoke(x, y, t, r-7), spoke(x, y, t, r-4)], RED if i > 7 else BONE, z+4)
    a.line([(x, y), spoke(x, y, -.81, r-6)], needle, z+6, 2)
    a.boss(x, y, 2, OXIDE, z+7)


def traces(p, g):
    """The line from master pattern to casting, and the tools left on shift."""
    placard(p, 'decor-a', 'FOUNDRY', SCALE, RED, YELLOW)
    a = Relief(42, 41)
    gauge(a, 21, 20, 20, g)
    stamp(p, 'decor-b', a)
    a = Relief(28, 54)
    for x, s in centres(28):
        a.line([(x+3*s, 1), (x+21*s, 41), (x+15*s, 50)], IRON, 3, 3)
        a.line([(x+3*s, 1), (x+8*s, 12)], RED, 4, 4)
    a.boss(13, 24, 2, TIN, 5)
    stamp(p, 'decor-c', a)
    a = Relief(52, 40)
    plate(a, 0, 0, 52, 40, RED)
    vents(a, 10, 9, 9, 22, IRON)
    stamp(p, 'decor-d', a)
    a = Relief(38, 38)
    sheave(a, 19, 19, 16, metal=RED, trim=OXIDE)
    stamp(p, 'decor-e', a)
    a = Relief(50, 33)
    a.poly([(0, 2), (49, 0), (49, 8), (37, 12), (33, 22), (42, 28),
            (42, 32), (8, 32), (8, 28), (20, 21), (16, 12), (7, 9)], STEEL)
    a.line([(1, 3), (49, 2)], SILVER, 3, 3)
    band(a, 29, 7, 43, [IRON, RED, INK])
    stamp(p, 'decor-f', a)
    a = Relief(72, 42)
    for j, x in enumerate((14, 32, 50)):
        pipe(a, [(x, 37), (x, 6+j*8), (66, 6+j*8)], 3, RUST)
        plate(a, x-7, 29, 15, 11, STEEL, 5)
    stamp(p, 'decor-g', a)
    a = Relief(35, 34)
    a.oval((3, 0, 31, 32), PATINA)
    bracket(a, 3, 5, 29, 10, [STEEL, TIN, INK])
    for x in (6, 28):
        medal(a, x, 23, 6, [INK, RED, STEEL])
    vents(a, 14, 20, 2, 7, IRON)
    stamp(p, 'decor-h', a)
    a = Relief(68, 48)
    plate(a, 0, 4, 68, 11, RUST)
    for x in (13, 34, 55):
        a.line([(x, 5), (x, 44)], OAK if x != 34 else IRON, 6, 4)
        if x == 34:
            a.arc((27, 0, 41, 15), -40, 222, TIN, 7, 4)
        else:
            a.box((x-9, 3, x+9, 12), STEEL, 7)
            a.box((x-8, 4, x+8, 5), TIN, 8)
    stamp(p, 'decor-i', a)
    a = Relief(38, 32)
    sheave(a, 19, 16, 13, 12, RED, TIN)
    stamp(p, 'decor-j', a)
    a = Relief(56, 29)
    pipe(a, [(5, 6), (41, 6), (41, 17)], 5, RUST)
    plate(a, 6, 0, 13, 19, STEEL, 5)
    a.disc(41, 18, 3, OXIDE, 6)
    a.disc(41, 20, 1, g, 7)
    a.disc(41, 26, 1, g, 7)
    stamp(p, 'decor-k', a)
    a = Relief(60, 38)
    bracket(a, 0, 0, 60, 38, [STEEL, TIN, SOOT])
    a.text(6, 6, 'CAST 04', BONE, 5)
    a.line([(6, 16), (52, 16)], TIN, 5)
    for x in (14, 29, 44):
        a.arc((x-5, 20, x+5, 30), 0, 360, OXIDE, 5, 2)
        a.line([(x-7, 25), (x+7, 25)], TIN, 6)
    stamp(p, 'decor-l', a)


def features(p):
    """Open die press, belt-driven blast fan and worm crusher."""
    a = Relief(170, 146)
    for x in (24, 146):
        pipe(a, [(x, 15), (x, 132)], 8, STEEL)
        plate(a, x-17, 83, 34, 52, RED, 5)
        vents(a, x-8, 94, 5, 28, OXIDE, 8)
    for x in (65, 105):
        pipe(a, [(x, 24), (x, 73)], 9, STEEL)
    plate(a, 2, 4, 166, 43, RED, 6)
    for x in (20, 116):
        vents(a, x, 15, 9, 20, OXIDE, 9)
    gauge(a, 85, 25, 20, YELLOW, 10)
    plate(a, 38, 62, 94, 21, STEEL)
    plate(a, 48, 108, 74, 23, STEEL)
    plate(a, 0, 128, 170, 18, RED, 7)
    for i in range(8):
        a.line([(53+i*8, 78), (58+i*8, 67)], YELLOW, 8, 3)
    stamp(p, 'feature-a', a)
    a = Relief(182, 122)
    pipe(a, [(90, 31), (124, 12), (169, 12)], 10, RED)
    plate(a, 59, 63, 116, 54, RUST)
    for y in (29, 87):
        a.line([(60, y), (142, 61+(y-58)//2)], TIN, 4, 3)
    medal(a, 58, 58, 55, [INK, IRON, RED, RUST, SCALE], 5)
    for i in range(10):
        t = i*pi/5
        a.poly([spoke(58, 58, t, 10), spoke(58, 58, t+.26, 48),
                spoke(58, 58, t+.59, 42), spoke(58, 58, t+.32, 14)], IRON, 10)
    medal(a, 58, 58, 14, [INK, TIN, STEEL, RED], 11)
    bolts(a, [spoke(58, 58, i*pi/6, 51) for i in range(12)], 1, 11)
    sheave(a, 145, 62, 21, 22, RED, OXIDE, 6)
    vents(a, 121, 91, 10, 15, RED)
    stamp(p, 'feature-b', a)
    a = Relief(158, 118)
    plate(a, 3, 0, 152, 27, STEEL)
    for x in (37, 120):
        a.box((x-9, 23, x+9, 93), RUST)
        chain(a, x, 22, 98, TIN)
    for x, y, r in [(45, 51, 34), (104, 70, 22), (134, 42, 14)]:
        sheave(a, x, y, r, r, IRON, OXIDE, 5)
    plate(a, 1, 89, 156, 28, RED, 7)
    vents(a, 21, 96, 30, 14, STEEL, 10)
    stamp(p, 'feature-c', a)


def pour(p, g):
    """The last ladle hangs askew. A single hot tear is left at the spout."""
    a = Relief(238, 198)
    for x in (20, 217):
        a.box((x-6, 0, x+6, 178), STEEL)
        a.line([(x, 86), (119, 9)], PATINA, 3, 6)
    ladder(a, 202, 21, 150, 25, IRON, RUST)
    for x in (63, 141):
        chain(a, x, 0, 75, TIN)
        chain(a, x+6, 0, 69, IRON)
    plate(a, 1, 3, 236, 19, RED)
    for x in (66, 144):
        medal(a, x, 13, 12, [INK, IRON, TIN, STEEL, RUST], 7)
        a.boss(x, 13, 2, YELLOW, 13)
    a.line([(65, 71), (65, 105), (96, 119), (144, 89), (144, 65)], STEEL, 3, 8)

    def tilt(x, y):
        """Project local casting coordinates down towards the spout."""
        return round(101+.904*x-.428*y), round(88+.428*x+.904*y)
    for w, c, z in [(53, INK, 5), (51, RED, 6), (42, RUST, 7)]:
        a.poly([tilt(-w, -36), tilt(w, -36), tilt(w-13, 37), tilt(0, 46),
                tilt(-w+13, 37)], c, z)
    a.poly([tilt(40, -36), tilt(78, -36), tilt(52, -13), tilt(39, -18)], RED, 8)
    for y, w in ((-35, 55), (-23, 51), (19, 44), (32, 41)):
        a.line([tilt(-w, y), tilt(w+3, y)], STEEL, 9, 7)
        a.line([tilt(-w, y-2), tilt(w+3, y-2)], TIN, 10)
        bolts(a, [tilt(x, y) for x in range(-w+4, w, 10)], 1, 11)
    a.line([tilt(45, -36), tilt(78, -36)], OXIDE, 10, 4)
    x, y = tilt(77, -36)
    a.line([(x-6, y-2), (x, y), (x, y+4)], g, 12, 2)
    a.disc(x, y+15, 1, g, 10)
    medal(a, 101, 88, 25, [INK, TIN, SCALE, IRON, STEEL], 12)
    sheave(a, 101, 88, 17, 12, RED, TIN, 16)
    plate(a, 0, 171, 238, 26, STEEL, 4)
    for x in (28, 61, 94, 127, 160, 193):
        medal(a, x, 184, 8, [INK, IRON, RUST, TIN], 8)
    plate(a, 132, 140, 98, 34, RUST, 8)
    a.oval((138, 132, 224, 151), IRON, 12)
    a.oval((142, 135, 220, 148), INK, 13)
    for u in (146, 208):
        plate(a, u, 147, 10, 25, STEEL, 14)
    stamp(p, 'landmark-a', a)


def main():
    """Give black iron violet ambient light and keep molten yellow in reserve."""
    p = pack.Pack(ambient=(.069, .043, .078), exposure=2.34, grade=(1.08, .97, .95))
    g = p.glow((1, .67, .13), (.62, .24, .035))
    materials(p)
    distant(p)
    hearth(p)
    fittings(p)
    openings(p)
    sections(p, columns)
    hangs(p)
    traces(p, g)
    features(p)
    pour(p, g)
    door(p, 5)
    save(p, 5)


if __name__ == '__main__':
    main()
