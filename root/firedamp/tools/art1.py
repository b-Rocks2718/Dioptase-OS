#!/usr/bin/env python3
"""Cinder Galleries • run python3 tools/art1.py to build data/1.look.

All points are local pixels from the top left. The built courses are wall3,
timber wall4, cast plates wall5, ash beds wall6. Other is the tramway.
Hearth 120x100 clears x38..81 y60..93, the hearthstone starts at 94. Lamp
36x64 has a clear bowl x9..26 y6..12, floor at 13. Gate 44x84 has sockets
r4 at (22,20), (22,41), (22,62). Tube 22x40 speaks at (17,9). Tablet
28x22, cache 26x18 (wood lid y0..5), altar 44x36 (offering at 22,9).
Arch 128x104, window 48x64, slit 18x40 and breach 90x70 cut the wall only.
Pillar and post are 28 and 24 wide. Top/mid/foot heights are 16/32/12.
Clutter a..h = oil 20x25, crate 24x22, powder 18x25, coal bin 32x20,
tram 44x26, lantern 22x47, sleepers 40x14, tallow 20x25.
Hang a..d = chain 9x58, roots 42x47, cage 28x55, bell 30x42. Tackle 62x44
and links 9x16 carry a hanging stage.
Decor a..l = shift plate 78x16, gauge 38x40, pick 35x29, rota 52x36,
shrine 28x38, survey 58x37, clock 33x41, valves 74x31, lamp hooks 44x26,
ladder 18x68, lost caps 40x19, bell code 40x31. Decor m..o = coats
58x43, drills and rope 50x44, painted sun 46x46.
Feature a..c = headgear 172x148, winding engine 188x100, tally house
146x116. All three are wall art. Nothing here starts a fire.
Door 14x60, dark lens at (7,7), glowing rivets. Repeat rows 14..45.
"""
from math import pi, tau, cos, sin

import pack
from doors import door
import numpy as np
from paint import (INK, SOOT, SLATE, IRON, SILVER, EARTH, BARK, OAK, PINE, CLOTH,
                   RUST, TIN, BRASS, HONEY, GOLD, BONE, STONE, ASH, CHALK,
                   Relief, Panorama, flow, bedrock, scree, courses, planks, mineral,
                   plating, fleece, noise, curve, pipe, sheave, spoke, chain,
                   width, rim, stamp, save)


def materials(p):
    """Separate friable brown beds from blue-grey quartz faults and vitreous coal."""
    p.texture('rock', *bedrock(76, '896a57', 'cba37c', 10, 21, pitch=4))
    p.texture('hardrock', *bedrock(7, '566070', '97989b', 7, 9, hard=True, warp=.48))
    p.texture('dirt', *scree(613, '84533e', 'd59053', 'ebc587'))
    p.texture('brick', *courses(63, '834335', 'cd7953'))
    p.texture('wood', *planks(87, '885133', 'e8a05a'))
    p.texture('ore', *mineral(8, INK, '635d67', 'b0a193'))
    p.texture('metal', *plating(25, '52505c', 'a9adb1', 'dfc491'))
    p.texture('growth', *fleece(902, '534b40', '999045', 'edbc56'))
    p.texture('clear', *mineral(4, '71818a', 'c4cfd0', 'f6edcd', glass=True))
    p.texture('other', *planks(78, BARK, PINE, rails=True))
    p.texture('wall', *flow(51, '41404a', '786458', 6, -2, wet=.52, coal=True))
    p.texture('wall2', *flow(31, '40414a', '6a6059', 4, -1, depth=1.45, wet=.7, coal=True))
    p.texture('wall3', *courses(33, '433f4c', '675a62', wall=True))
    p.texture('wall4', *planks(35, '463f45', '6d5b56', wall=True))
    p.texture('wall5', *plating(71, INK, '68626a', ASH, wall=True))
    p.texture('wall6', *flow(13, '524744', '7c6556', 9, 2, depth=.72))


def headframe(v, x, y, r, floor):
    """Trestles splay beneath the axle. Leave the air between spokes visible."""
    for a in range(10):
        v.line([(x, y), spoke(x, y, a*tau/10, r)], max(1, r//13))
    v.ring(x, y, r, max(1, r//10))
    v.ring(x, y, r-4)
    v.oval(x-r//5, y-r//5, x+r//5, y+r//5)
    half = r+8
    for s in (-1, 1):
        v.line([(x, y), (x+s*half, floor)], max(2, r//6))
        v.line([(x+s*r, y), (x+s*r, floor+46)])
    for h in range(y+6, floor, 23):
        w = round(half*(h-y)/(floor-y))
        w2 = round(half*(min(h+23, floor)-y)/(floor-y))
        v.line([(x-w, h), (x+w, h), (x-w2, min(h+23, floor))], 2)
        v.line([(x-w, h), (x+w2, min(h+23, floor))], 2)
    v.box(x-r-4, y+4, x+r+4, y+6)
    v.line([(x-r-4, y-1), (x-r-4, y+7), (x-r+5, y+17)], 2)
    v.line([(x+r+4, y-1), (x+r+4, y+7), (x+r-5, y+17)], 2)


def trestle(v, x, end, y, depth, bay, scale=1):
    """Deck, guard wire and an open run of cross-braced bays."""
    v.box(x, y, end, y+2*scale)
    v.box(end-scale+1, y-5*scale, end, y+depth)
    v.line([(x, y-4*scale), (end, y-4*scale)])
    for i in range(x, end, bay):
        j = min(end, i+bay)
        v.box(i, y-5*scale, i+scale-1, y+depth)
        v.line([(i, y), (j, y+bay), (j, y), (i, y+bay)], scale)


def distant(p):
    """The first cage is still out over the cut. A single molten seam far below
    lights the smoke from underneath. Successively cooler shafts occlude it.
    """
    rng = np.random.default_rng(223)
    y, x = np.mgrid[:384, :512]
    fume = noise(56, 7, 5, 5, x, y, (512, 384))
    v = Panorama(np.zeros((384, 512, 3)) + (32, 36, 53))
    v.sky += v.haze(62, 74, 158, 97)[..., None]*(49, 60, 69)
    v.sky += v.haze(311, 156, 202, 117)[..., None]*(48, 35, 37)
    blaze = v.haze(191, 207, 142, 124) + .6*v.haze(452, 269, 110, 132)
    v.sky += (blaze*(1+.13*fume))[..., None]*(140, 73, 23)
    v.sky += fume[..., None]*(7, 6, 6)
    # High clefts in the rock. Sparse diagonal shafts pick out the dust.
    for i in (31, 65, 87, 361, 379):
        light = np.exp(-(((x+y*.35-i+256)%512-256)/rng.uniform(3, 15))**2-y/142)
        v.sky += light[..., None]*(18, 23, 22)
    for i in range(0, 512, 10):
        h = int(30+23*sin(i*tau/256)+rng.uniform(-9, 30))
        v.poly([(i-10, 0), (i+14, 0), (i+9, h-11), (i+6, h), (i-3, h-4)])
    for i in (12, 81, 232, 260, 336, 429):
        w = int(rng.integers(6, 28))
        v.poly([(i-w, 0), (i+w, 0), (i+5, 107), (i+w, 311), (i-w, 311), (i-6, 174)])
    v.wash((35, 33, 44), .46)
    for i, j in ((34, 152), (69, 207), (183, 176), (286, 147), (375, 123), (483, 213)):
        headframe(v, i, j, 9, j+35)
        trestle(v, i-42, i+47, j+34, 160, 11)
        v.line(curve([(i-96, j-42), (i-43, j-2), (i, j-9)]))
    trestle(v, -2, 514, 260, 100, 17)
    v.wash((53, 40, 49), .44)
    v.sky += (blaze**2)[..., None]*(31, 14, 1)
    # Main winding tower, pulley and two taut runs down to the cage.
    trestle(v, 42, 270, 199, 195, 29, 2)
    headframe(v, 144, 117, 29, 200)
    headframe(v, 409, 155, 20, 226)
    trestle(v, 343, 514, 225, 150, 27, 2)
    for off in (0, 4):
        v.line(curve([(142, 88+off), (256, 134+off), (409, 135+off)], 75))
        v.line(curve([(-103, 135+off), (-9, 147+off), (124, 96+off)], 75))
        v.line([(172+off, 116), (172+off, 169)])
    v.poly([(163, 174), (174, 163), (185, 174)])
    v.box(164, 187, 184, 191)
    for i in range(164, 185, 5):
        v.line([(i, 173), (i, 188)], 2)
    for j in (53, 204, 368, 450):
        h = 199 if j < 300 else 225
        v.box(j, h-17, j+20, h)
        v.poly([(j-2, h-17), (j+9, h-24), (j+23, h-17)])
        v.box(j+14, h-28, j+17, h-10)
    # Air lies before all of it: nothing far away is as dark as an unlit beam that he can stand on.
    v.wash((60, 50, 60), .93)
    for i, j in [(53, 189), (89, 193), (132, 117), (174, 179), (215, 185), (380, 215),
                 (395, 154), (453, 217), (461, 217), (259, 197), (38, 261)]:
        v.spark(i, j, (216, 113, 32), 7)
    # A dark gallery crosses the foreground and gives way to the next shaft.
    for k in range(512):
        top = int(22+19*sin(k*tau/256+.9)+fume[0, k]*17)
        foot = int(320+29*sin(k*tau/256+.3)+fume[-1, k]*22)
        v.box(k, 0, k, max(0, top))
        v.box(k, foot, k, 384)
    for i in (15, 301, 325, 489):
        v.line([(i, 0), (i-13, 175), (i-2, 383)], 9 if i != 325 else 4)
        v.poly([(i-22, 0), (i+23, 0), (i+3, 75), (i-6, 97)])
    trestle(v, 249, 359, 105, 288, 31, 2)
    trestle(v, -113, 50, 141, 254, 29, 2)
    for i in (34, 254, 326, 435):
        v.line([(i, 0), (i-2, 383)], 2)
    v.line(curve([(-20, 49), (112, 137), (254, 34)], 80), 2)
    v.line(curve([(253, 34), (387, 133), (492, 49)], 80), 2)
    v.line([(251, 102), (184, 269), (62, 364)], 3)
    v.wash((42, 37, 49))
    v.sky += v.haze(220, 295, 175, 54)[..., None]*(46, 14, 0)
    for i in range(70):
        x0, y0 = int(rng.integers(512)), int(rng.normal(264, 42))
        v.spark(x0, y0, (114, 47, 10), 3, .65)
    for i, j in [(32, 135), (255, 100), (317, 96), (433, 138), (484, 133)]:
        v.spark(i, j, (248, 151, 38), 11, 1.25)
    p.vista = v.finish(p)


def blaze(a, x, y, z=6):
    """Stokers' mark. A split tongue curling over a white-hot coal."""
    pts = [(0, 8), (-5, 6), (-7, 2), (-6, -4), (-3, 0), (-1, -4), (-2, -10),
           (3, -6), (4, -1), (7, -4), (7, 2), (5, 6)]
    a.poly([(x+i, y+j) for i, j in pts], HONEY, z)
    a.poly([(x-3, y+4), (x, y-2), (x+3, y+4), (x, y+7)], BONE, z+1)


def mantel(p):
    """The winding wheel becomes a sun above the cold, sooted firebox."""
    from paint import archivolt, hearth_base
    a = Relief(120, 100)
    # Raking shoulders gather the smoke into a riveted stack.
    a.poly([(6, 93), (6, 47), (37, 27), (41, 3), (78, 3), (82, 27),
            (113, 47), (113, 93)], EARTH, 1)
    for j in range(6, 48, 7):
        d = 18 if j < 26 else 19+(j-26)*3//2
        for i in range(60-d, 60+d, 14):
            a.box((i, j, min(i+12, 59+d), j+5), RUST if i%3 else BARK, 2)
    for s in (-1, 1):
        x = 60+18*s
        pipe(a, [(x, 3), (x, 24), (60+42*s, 44)], 3, IRON)
        a.line([(x, 4), (x, 23), (60+43*s, 44)], BRASS, 5, 2)
    for j in (1, 7):
        a.box((35, j, 84, j+3), SLATE, 4)
        a.box((36, j, 83, j), ASH, 5)
    # Recess, iron fireback and shallow brick vault all sit behind Wick.
    a.box((25, 58, 94, 93), INK, 1)
    a.oval((32, 43, 87, 81), INK, 1)
    for i in range(40, 82, 6):
        a.line([(i, 86), (i, 91)], STONE, 2, 2)
    for j in (83, 90):
        a.box((37, j, 82, j+1), SLATE, 3)
    for x in (6, 84):
        a.box((x, 46, x+29, 93), SOOT, 2)
        for j in range(61, 92, 8):
            a.box((x, j, x+27, j+6), STONE if j%3 else ASH, 3)
            a.line([(x+1, j+1), (x+26, j+1)], ASH, 4)
        a.box((x-3, 87, x+30, 93), ASH, 4)
        a.box((x, 90, x+29, 91), TIN, 5)
        a.box((x+6, 54, x+17, 86), SOOT, 4)
        for i in (x+7, x+15):
            a.box((i, 56, i+1, 85), BRASS, 5)
        a.boss(x+11, 70, 5, BRASS)
        a.disc(x+11, 70, 3, INK, 4)
        a.disc(x+11, 70, 1, GOLD, 6)
    for x in (30, 82):
        a.box((x, 59, x+7, 93), SLATE, 4)
        a.box((x+2, 61, x+4, 93), BRASS, 5)
    archivolt(a, 59.5, 60, 22, 32, 15, (RUST, ASH, BARK, STONE, CHALK), 4, .69)
    a.arc((37, 45, 82, 75), 180, 360, BRASS, 5, 2)
    for x in (0, 83):
        a.box((x, 45, x+36, 51), INK, 3)
        a.box((x, 45, x+36, 47), CHALK, 5)
        a.box((x+2, 50, x+32, 51), BRASS, 4)
        for i in (7, 15, 23):
            a.box((x+i, 52, x+i+4, 55), STONE, 4)
    for i in range(17):
        u = pi+i*pi/16
        a.line([spoke(60, 29, u, 15), spoke(60, 29, u, 21 if i%2 else 25)], BRASS, 5, 2)
    for r, swatch, z in [(17, INK, 3), (16, TIN, 5), (14, GOLD, 6), (13, INK, 4)]:
        a.disc(60, 29, r, swatch, z)
    blaze(a, 60, 29)
    for s in (-1, 1):
        for j in range(3):
            a.line([(60+16*s, 31+j*4), (60+(25+j*4)*s, 31+j*4),
                    (60+(36+j*4)*s, 22+j*6)], HONEY, 6, 2)
    hearth_base(p, a, CHALK, STONE, BRASS)


def fittings(p):
    """The lamp is a cast tripod, the gate a counterweighted stone shutter."""
    from paint import sockets, speaking_tube, coffer, notice
    f = Relief(36, 64, 'metal')
    for x in (4, 31):
        pipe(f, [(x, 62), (17, 37), (17, 23)], 1, HONEY)
        f.box((x-3, 61, x+3, 63), IRON, 5)
    f.line([(5, 54), (28, 54)], IRON, 3, 3)
    f.box((16, 24, 19, 63), SILVER, 3)
    f.box((17, 25, 18, 60), HONEY, 5)
    f.poly([(1, 7), (6, 8), (9, 14), (26, 14), (29, 8), (34, 7),
            (31, 17), (23, 25), (12, 25), (4, 17)], SLATE, 3)
    f.box((9, 6, 26, 12), None)
    f.box((3, 13, 32, 15), GOLD, 5)
    f.box((10, 23, 25, 25), BRASS, 5)
    for x in (5, 30):
        f.line([(x, 13), (x, 1)], BRASS, 5, 2)
        f.boss(x, 3, 2, GOLD)
    for j in (19, 39, 54):
        f.boss(17, j, 3, BRASS)
        f.disc(17, j, 1, GOLD, 6)
    stamp(p, 'lamp', front=f)
    f = Relief(44, 84, 'hardrock')
    f.box((0, 0, 43, 83), SLATE, 2)
    for j in range(0, 84, 12):
        f.box((2, j, 41, j+10), STONE, 3)
        f.box((4, j+1, 39, j+2), ASH, 4)
    f.mat = 'metal'
    for x in (2, 37):
        f.box((x, 0, x+4, 83), IRON, 4)
        f.box((x+2, 0, x+2, 83), BRASS, 5)
        for j in (5, 31, 52, 78):
            f.boss(x+2, j, 1)
    f.box((18, 0, 26, 83), INK, 4)
    for j in (20, 41, 62):
        for s in (-1, 1):
            f.line([(22+15*s, j-9), (22+9*s, j), (22+15*s, j+9)], TIN, 5, 3)
        f.box((0, j-2, 43, j+2), IRON, 4)
        f.box((0, j, 43, j), GOLD, 5)
    # A thin amber tracer picks out the lock even in the iron's own shadow.
    tracer = p.glow((1, .62, .21), (.135, .061, .012), True)
    sockets(f, BRASS, tracer)
    stamp(p, 'gate', front=f)
    speaking_tube(p, BRASS, GOLD, IRON)
    coffer(p, OAK, BRASS, BARK)
    notice(p, CLOTH, ASH, 1)


def windows(p):
    """Lime-trimmed arch, barred fanlight, vent, and torn horizontal tie rods."""
    from paint import archivolt, fracture
    for name, w, h, border in [('arch', 128, 104, 13), ('window', 48, 64, 7), ('slit', 18, 40, 4)]:
        a = Relief(w, h)
        cx = (w-1)/2
        r, y = w//2-border, w//2+1
        a.oval((0, 2, w-1, y*2), EARTH, 1)
        a.box((1, y, w-2, h-1), EARTH, 1)
        a.oval((border, y-r, w-border-1, y+r-1), None)
        a.box((border, y, w-border-1, h-border//2-2), None)
        archivolt(a, cx, y, r, w//2-2, (w//6)|1, (RUST, BARK, STONE, OAK, ASH), 3)
        a.arc((border-2, y-r-2, w-border+1, y+r+1), 180, 360, TIN, 4, 2)
        for x in (1, w-border):
            for j in range(y, h, 8):
                a.box((x, j, x+border-2, j+6), STONE if j%3 else BARK, 3)
            a.box((x-1, y-1, x+border-1, y+2), ASH, 4)
        a.box((0, h-border//2-2, w-1, h-1), STONE, 4)
        a.box((0, h-border//2-2, w-1, h-border//2-2), CHALK, 5)
        if w > 20:
            a.poly([(w//2-4, 1), (w//2+3, 1), (w//2+2, border+4), (w//2-3, border+4)], ASH, 5)
            a.boss(w//2, 6, 1, GOLD)
        if name == 'window':
            for i in range(3):
                a.line([(24, y), spoke(24, y, 5*pi/4+i*pi/4, r)], SOOT, 3, 2)
            a.box((6, y, w-7, y+1), INK, 4)
            for x in (16, 31):
                a.box((x, y, x+1, h-5), SLATE, 3)
            a.boss(24, y, 2, BRASS)
        if name == 'arch':
            for x in (6, 121):
                a.box((x-2, y+3, x+2, h-9), SLATE, 4)
                a.line([(x, y+3), (x, h-9)], TIN, 5)
            a.box((8, 90, w-9, 91), SOOT, 4)
            for x in range(15, 115, 14):
                a.box((x, 89, x+1, 96), INK, 4)
        stamp(p, name, a)
    a = fracture(204, EARTH, STONE, ASH)
    for pts in [[(3, 33), (14, 33), (21, 40)], [(70, 26), (77, 33), (87, 33)],
                [(17, 10), (33, 18), (43, 15)]]:
        a.line(pts, SLATE, 5, 3)
        a.line(pts, TIN, 6)
    stamp(p, 'breach', a)


def supports(p):
    """Coursed piers of stone, and the timber pit props."""
    for part, h in [('top', 16), ('mid', 32), ('foot', 12)]:
        a, f = Relief(28, h), Relief(24, h, 'wood')
        # Long blocks and pairs of short ones by turns, up to the very edge: with a fillet of iron down either side the
        # courses were rungs, and it was taken for a ladder.
        a.box((3, 0, 24, h-1), EARTH)
        for j in range(0, h, 8):
            for x0, x1, c in ((3, 11, STONE), (13, 24, ASH)) if j%16 else ((3, 24, STONE),):
                a.box((x0, j, x1, j+6), c, 3)
                a.box((x0, j, x1, j), CHALK, 4)
        f.box((6, 0, 17, h-1), BARK, 2)
        for x, c in ((7, OAK), (10, PINE), (12, OAK), (15, OAK)):
            f.box((x, 0, x+1, h-1), c, 3)
        if part == 'top':
            for x, j in ((0, 9), (23, 14)):
                f.line([(x, 3), (j, 13)], OAK, 3, 5)
        if part != 'mid':
            y = 0 if part == 'top' else h-6
            a.box((0, y, 27, y+5), STONE, 4)
            a.box((0, y, 27, y+1), CHALK, 5)
            f.box((0, y, 23, y+5), OAK, 4)
            f.box((0, y+1, 23, y+2), PINE, 5)
            j = 6 if part == 'top' else 2
            a.box((2, j, 25, j+3), SLATE, 4)
            a.box((2, j+1, 25, j+1), BRASS, 5)
            f.box((4, j, 19, j+3), IRON, 4, 'metal')
            for x in (6, 17):
                f.boss(x, j+1, 0, GOLD, 5, 'metal')
        else:
            f.line([(9, 6), (10, 13), (9, 18), (9, 23)], BARK, 2)
            f.oval((12, 17, 15, 21), BARK, 2)
        stamp(p, 'pillar-'+part, a)
        stamp(p, 'post-'+part, front=f)


def lantern(a, x, y, glass):
    """A braced safety cage with a narrow slit of light."""
    a.arc((x-3, y, x+3, y+6), 0, 360, IRON, 3)
    a.poly([(x-6, y+8), (x-2, y+4), (x+2, y+4), (x+6, y+8)], TIN, 4)
    a.box((x-4, y+8, x+4, y+17), SOOT, 3)
    a.box((x-2, y+9, x+2, y+15), glass, 4, 'glass')
    a.line([(x-4, y+8), (x+4, y+16)], BRASS, 5)
    a.box((x-5, y+16, x+5, y+18), BRASS, 5)


def freight(p):
    """Tools and fuel left behind at the head of the tramway."""
    from paint import stores, skips
    stores(p, OAK, IRON, PINE)
    skips(p, OAK, IRON, GOLD)
    f = Relief(24, 22, 'wood')
    f.box((0, 0, 23, 21), BARK, 2)
    for i in range(3, 20, 5):
        f.box((i, 2, i+3, 19), OAK, 3)
    rim(f, (0, 0, 23, 21), PINE, 4, 3)
    f.line([(2, 19), (21, 2)], PINE, 4, 3)
    for i in (2, 21):
        for j in (2, 19):
            f.boss(i, j, 0, SILVER, 5, 'metal')
    stamp(p, 'clutter-b', front=f)
    f = Relief(22, 47, 'wood')
    f.box((1, 0, 5, 46), OAK, 3)
    f.box((0, 2, 21, 4), PINE, 4)
    f.line([(3, 14), (12, 4)], BRASS, 3, 2, 'metal')
    f.box((0, 41, 9, 46), IRON, 4, 'metal')
    f.mat = 'metal'
    lantern(f, 15, 3, p.glow((1., .72, .28), (.48, .23, .04), True))
    stamp(p, 'clutter-f', front=f)
    f = Relief(40, 14, 'wood')
    for x, y, n in [(4, 0, 34), (0, 5, 36), (3, 10, 37)]:
        f.box((x, y, x+n-1, y+3), OAK, 3)
        f.box((x, y, x+n-2, y), PINE, 4)
        f.box((x+2, y+1, x+4, y+2), BARK, 2)
    for x in (10, 28):
        f.box((x, 0, x+1, 13), CLOTH, 5, 'rope')
    stamp(p, 'clutter-g', front=f)


def overhead(p):
    """Hanging ironwork, a broken tangle of roots and the shift bell."""
    f = Relief(9, 58, 'metal')
    chain(f, 4, 0, 49)
    f.arc((1, 47, 8, 57), 280, 197, BRASS, 4, 2)
    stamp(p, 'hang-a', front=f)
    a = Relief(42, 47)
    for i, pts in enumerate([[(4, 0), (20, 8), (5, 25), (0, 30)], [(18, 0), (3, 18), (36, 15), (18, 46)],
                             [(37, 0), (35, 14), (19, 22), (39, 36)], [(25, 0), (26, 22), (13, 15), (6, 39)]]):
        path = curve(pts)
        for j in range(3):
            a.line(path[j*10:j*10+11], (BARK, OAK, EARTH, TIN)[i], 3, 5-2*j)
        a.line([path[12], (path[12][0]+5, path[12][1]+9)], OAK)
    stamp(p, 'hang-b', a)
    a = Relief(28, 55)
    chain(a, 13, 0, 14)
    a.line([(2, 26), (13, 15), (25, 26)], IRON, 3, 2)
    for x in range(3, 27, 7):
        a.box((x, 26, x+1, 52), IRON, 4)
    for y in (25, 48):
        a.box((0, y, 27, y+4), SOOT, 4)
        a.box((0, y, 27, y+1), BRASS, 5)
        for x in (3, 24):
            a.boss(x, y+2, 0)
    a.box((3, 53, 24, 54), OAK, 4)
    stamp(p, 'hang-c', a)
    f = Relief(30, 42, 'metal')
    chain(f, 14, 0, 13)
    f.disc(14, 37, 4, TIN, 3)
    f.poly([(1, 34), (5, 29), (7, 17), (12, 13), (17, 13), (22, 17), (24, 29), (28, 34)],
           BRASS, 4)
    f.box((0, 33, 29, 36), TIN, 5)
    f.box((1, 33, 28, 33), GOLD, 6)
    f.box((6, 20, 23, 21), HONEY, 5)
    f.boss(14, 27, 2, GOLD)
    stamp(p, 'hang-d', front=f)


def tackle(p):
    """What a stage hangs from in the shaft: two chains from a ring down to its ends, and the chain above that,
    in pieces that go on one below the other."""
    a = Relief(62, 44)
    for s in (-1, 1):
        for k in range(14):
            x, y = 31+s*(3+k*27//13), 7+k*34//13
            a.line([(x, y), (x+s*2, y+3)], INK, 2, 3)
            a.line([(x, y), (x+s*2, y+3)], TIN if k%2 else IRON, 4 if k%2 else 3, 1 if k%2 else 2)
        a.box((31+s*29-1, 39, 31+s*29+1, 43), BRASS, 5)
    a.disc(31, 5, 4, INK, 2)
    a.arc((28, 1, 34, 9), 0, 360, BRASS, 5, 2)
    stamp(p, 'tackle', a)
    a = Relief(9, 16)
    chain(a, 4, 0, 16)
    stamp(p, 'links', a)


def plaque(a, x, y, w, s):
    """A bolted vitreous enamel sign with a narrow ochre border."""
    a.box((x, y, x+w-1, y+15), INK, 3)
    rim(a, (x+1, y+1, x+w-2, y+14), BRASS, 5)
    a.text(x+(w-width(s))//2, y+5, s, GOLD, 4)
    for i in (x+4, x+w-5):
        a.boss(i, y+7, 0, SILVER)


def dial(a, x, y, r, hand):
    """A broken sweep needle over a scale punched into ivory."""
    for d, c in [(r, INK), (r-1, BRASS), (r-3, CLOTH)]:
        a.disc(x, y, d, c, 4)
    for i in range(12):
        t = tau*i/12
        a.line([spoke(x, y, t, r-4), spoke(x, y, t, r-5)], SOOT, 5)
    a.line([(x, y), spoke(x, y, hand, r-5)], INK, 5, 2)
    a.boss(x, y, 1, RUST, 6)


def on_the_wall(p):
    """One shift unaccounted for. The board, empty hooks and bell code belong
    together at the winding station. The shrine echoes the great fireplace.
    """
    from paint import ladder
    a = Relief(78, 16)
    plaque(a, 0, 0, 78, 'CINDER / 01')
    stamp(p, 'decor-a', a)
    a = Relief(38, 40)
    pipe(a, [(3, 35), (18, 35), (18, 18)], 3, BRASS)
    dial(a, 18, 15, 15, 3.94)
    stamp(p, 'decor-b', a)
    a = Relief(35, 29)
    a.box((0, 7, 34, 12), BARK, 2)
    for x in (5, 28):
        a.boss(x, 10, 1)
    a.line([(5, 26), (27, 5)], OAK, 4, 3)
    a.poly([(12, 0), (20, 2), (28, 7), (32, 18), (25, 12), (18, 5)], IRON, 5)
    a.line([(12, 0), (20, 2), (28, 7)], SILVER, 6)
    a.boss(23, 8, 1, BRASS)
    stamp(p, 'decor-c', a)
    a = Relief(52, 36)
    a.box((0, 0, 51, 35), SOOT, 3)
    rim(a, (0, 0, 51, 35), OAK, 4, 3)
    a.text(8, 5, 'NIGHT  7', CLOTH, 4)
    for i in range(6):
        for j in (16, 26):
            x = 8+7*i
            a.boss(x, j, 0, SILVER)
            if i != 4 or j != 26:
                a.box((x-1, j+1, x+2, j+5), BRASS if i%3 else ASH, 4)
    stamp(p, 'decor-d', a)
    a = Relief(28, 38)
    a.oval((2, 3, 25, 28), BRASS, 3)
    a.box((2, 14, 25, 34), BRASS, 3)
    a.oval((4, 5, 23, 25), SOOT, 4)
    a.box((4, 14, 23, 32), SOOT, 4)
    # Its fire is not painted: thing.c lets it burn there, and it can be taken.
    a.oval((8, 26, 19, 32), BRASS, 5)
    a.oval((9, 26, 18, 28), BARK, 6)
    a.box((0, 33, 27, 37), ASH, 4)
    for x in (3, 7, 20):
        a.box((x, 28+x%3, x+1, 32), BONE, 5)
    stamp(p, 'decor-e', a)
    a = Relief(58, 37)
    a.poly([(1, 0), (56, 2), (57, 36), (28, 33), (21, 36), (1, 35)], CLOTH, 2)
    for x in (5, 52):
        a.boss(x, 4, 1, IRON)
    for j in (9, 15, 22, 26):
        a.line([(5+j%3, j), (18, j), (23, j+3), (39, j+3), (47-j%4, j+1)], BARK, 3)
    a.box((16, 7, 17, 29), SOOT, 3)
    a.box((35, 12, 36, 25), SOOT, 3)
    a.arc((28, 17, 43, 31), 0, 360, RUST, 4, 2)
    stamp(p, 'decor-f', a)
    a = Relief(33, 41)
    a.box((9, 10, 23, 40), BARK, 3)
    a.box((12, 19, 20, 38), SOOT, 4)
    a.line([(16, 22), (16, 36)], BRASS, 5)
    a.boss(16, 35, 2, GOLD)
    dial(a, 16, 15, 15, 5.1)
    a.line([(16, 15), (11, 17)], INK, 6, 2)
    stamp(p, 'decor-g', a)
    a = Relief(74, 31)
    pipe(a, [(4, 26), (21, 26), (21, 10), (69, 10)], 3, IRON)
    pipe(a, [(4, 5), (12, 5), (12, 18), (54, 18), (54, 27)], 2, BRASS, 5)
    sheave(a, 41, 15, 12, metal=RUST, trim=HONEY, z=7)
    stamp(p, 'decor-h', a)
    a = Relief(44, 26)
    a.box((0, 0, 43, 4), OAK, 2)
    for x in (7, 21, 36):
        a.arc((x-3, 3, x+3, 10), 264, 170, BRASS, 4, 2)
    lantern(a, 7, 7, ASH)
    lantern(a, 36, 7, SLATE)
    stamp(p, 'decor-i', a)
    a = Relief(18, 68)
    ladder(a, 0, 0, 68, 18, BARK, OAK)
    stamp(p, 'decor-j', a)
    a = Relief(40, 19)
    a.box((0, 0, 39, 5), BARK, 2)
    for x, y in ((9, 12), (29, 14)):
        a.oval((x-7, y-9, x+7, y+2), OAK, 3)
        a.box((x-8, y, x+9, y+2), BRASS, 4)
        a.boss(x+3, y-3, 2, CLOTH)
    stamp(p, 'decor-k', a)
    a = Relief(40, 31)
    a.box((0, 0, 39, 30), INK, 2)
    rim(a, (1, 1, 38, 29), ASH, 3)
    for j, text in enumerate(('STOP', 'UP', 'DOWN')):
        a.text(16, 4+j*9, text, CLOTH, 3)
        for i in range(j+1):
            a.disc(5+4*i, 7+j*9, 1, HONEY, 4)
    stamp(p, 'decor-l', a)


def girder(a, u, v, w=7, c=IRON):
    """Rolled edge with a dark web and a fastener at either end."""
    a.line([u, v], INK, 2, w+2)
    a.line([u, v], c, 3, w)
    a.line([u, v], SLATE if c == IRON else BARK, 2, max(1, w-4))
    for x, y in (u, v):
        a.boss(x, y, 1, ASH, 4)


def machinery(p):
    """Three wall-scale landmarks, all at the same rung and brick pitch."""
    from paint import ladder
    a = Relief(172, 148)
    for j in range(2):
        a.line([(0, 22+j*5), (64, 4+j*5), (150, 24+j*5), (171, 36+j*5)], INK, 2, 2)
        a.line([(24+j*4, 46), (24+j*4, 146)], SLATE, 2, 2)
    ladder(a, 115, 48, 98, 14, STONE, TIN)
    for j in (68, 102, 136):
        girder(a, (27, j), (108, j), 5)
        if j > 68:
            girder(a, (30, j-33), (106, j), 4, OAK)
            girder(a, (30, j), (106, j-33), 4, OAK)
    for x in (30, 105):
        girder(a, (x, 38), (x, 143), 9, OAK)
    for x in (144, 154):
        a.line([(x, 46), (x, 111)], IRON, 4, 2)
    a.box((139, 96, 159, 138), SOOT, 3)
    for y in range(97, 138, 6):
        a.box((140, y, 158, y+4), STONE, 4)
    for x in (140, 157):
        a.box((x, 94, x+2, 139), IRON, 5)
    sheave(a, 150, 42, 17, metal=IRON, trim=TIN, z=5)
    sheave(a, 68, 46, 41, metal=SLATE, trim=BRASS, z=5)
    for i in range(16):
        x, y = spoke(68, 46, i*pi/8, 40)
        a.boss(x, y, 1, CLOTH, 7)
    for x in (6, 115):
        girder(a, (68, 46), (x, 140), 9)
    a.boss(68, 46, 8, BRASS, 7)
    a.boss(68, 46, 4, SILVER, 8)
    girder(a, (4, 143), (167, 143), 8, OAK)
    plaque(a, 41, 112, 54, 'PIT 07')
    stamp(p, 'feature-a', a)

    a = Relief(188, 100)
    pipe(a, [(49, 59), (49, 8), (123, 8), (123, 38)], 5, IRON)
    pipe(a, [(19, 79), (19, 22), (87, 22), (87, 63)], 3, BRASS)
    for x in (5, 42, 81):
        a.box((x, 44, x+30, 89), SOOT, 2)
        a.oval((x+1, 32, x+29, 58), STONE, 3)
        a.box((x+1, 45, x+29, 85), STONE, 3)
        for j in (46, 75):
            a.box((x-1, j, x+31, j+5), IRON, 4)
            for i in (3, 27):
                a.boss(x+i, j+2, 1, TIN)
        for i in range(5, 26, 5):
            a.box((x+i, 53, x+i+1, 72), SOOT, 2)
    sheave(a, 146, 52, 37, 26, SLATE, TIN)
    sheave(a, 97, 69, 17, 14, IRON, BRASS, 5)
    girder(a, (60, 64), (156, 38), 6)
    a.boss(156, 38, 5, BRASS)
    dial(a, 27, 28, 13, 5.3)
    a.box((0, 88, 187, 99), SLATE, 3)
    a.box((0, 88, 187, 89), ASH, 4)
    for x in range(5, 188, 13):
        a.boss(x, 94, 1, BRASS)
    stamp(p, 'feature-b', a)

    a = Relief(146, 116)
    for x in range(7, 137, 9):
        a.box((x, 28, x+8, 115), EARTH, 2)
        a.box((x, 28, x+7, 115), BARK if x%2 else OAK, 3)
    a.poly([(0, 26), (41, 3), (105, 3), (145, 26)], SOOT, 2)
    for pts in [((3, 26), (41, 4)), ((41, 4), (105, 4)), ((105, 4), (142, 26)),
                ((4, 27), (141, 27)), ((11, 29), (11, 111)), ((134, 29), (134, 111))]:
        girder(a, *pts, c=OAK)
    plaque(a, 41, 9, 64, 'TALLIES')
    a.box((24, 39, 122, 83), INK, 2)
    for x in (28, 87):
        for i in range(4):
            for j in range(4):
                xx, yy = x+8*i, 44+9*j
                a.disc(xx, yy, 1, ASH, 4)
                if (i*7+j*3+x)%5:
                    a.box((xx-2, yy+1, xx+2, yy+6), TIN, 4)
                    a.line([(xx, yy+2), (xx, yy+4)], SOOT, 3)
    for i in range(3):
        a.box((63+8*i, 40, 65+8*i, 82), IRON, 4)
    girder(a, (17, 86), (128, 86), c=OAK)
    a.box((5, 109, 141, 115), STONE, 3)
    stamp(p, 'feature-c', a)


def drying_rail(p):
    """Two sizes of coat on the pegs. A pair of boots dries between them."""
    a = Relief(58, 43)
    a.box((0, 2, 57, 8), BARK, 2)
    a.box((0, 2, 57, 3), OAK, 3)
    for x in (2, 28, 55):
        a.boss(x, 5, 0, ASH, 4)
    for x in (12, 28, 45):
        a.arc((x-3, 2, x+3, 11), 270, 174, BRASS, 4, 2)
    for x, bottom, dye, piping in [(12, 42, 'b2653e', HONEY), (45, 36, SLATE, CHALK)]:
        a.poly([(x-4, 7), (x+4, 7), (x+9, 11), (x+11, 26), (x+7, 27),
                (x+6, 20), (x+8, bottom-2), (x+1, bottom), (x-1, bottom-3),
                (x-7, bottom-1), (x-6, 20), (x-8, 28), (x-11, 26), (x-8, 11)], dye, 3)
        a.line([(x-5, 14), (x-6, bottom-5)], SOOT, 2)
        a.line([(x+5, 15), (x+6, bottom-5)], SOOT, 2)
        a.line([(x-1, 14), (x, bottom-2)], BARK, 3)
        a.poly([(x-5, 8), (x, 17), (x+5, 8)], INK, 4)
        for s in (-1, 1):
            a.line([(x+s*3, 7), (x+s*5, 12), (x+s, 16)], piping, 5, 2)
            a.line([(x+s*2, bottom-10), (x+s*5, bottom-11)], piping, 4, 2)
            a.line([(x+s*7, 24), (x+s*10, 23)], SOOT, 4, 2)
        for y in range(18, bottom-3, 5):
            a.disc(x+1, y, 0, GOLD, 5)
    for x, y, d in ((27, 29, -1), (32, 23, 1)):
        a.line([(28, 8), (x, y)], CLOTH, 5)
        a.poly([(x-2, y), (x+2, y), (x+d*2, y+5), (x+d*6, y+7),
                (x+d*6, y+10), (x-d*2, y+10)], SOOT, 4)
        a.line([(x-2, y), (x+2, y)], PINE, 5, 2)
        a.line([(x-d*2, y+10), (x+d*6, y+10)], OAK, 5, 2)
    # Someone left a helmet balanced on the last peg.
    a.oval((39, 0, 52, 9), OAK, 6)
    a.line([(37, 8), (54, 6)], HONEY, 8, 2)
    a.boss(49, 4, 2, SILVER, 9)
    stamp(p, 'decor-m', a)


def drill_rack(p):
    """Steel bits wrapped against one another. The last coil trails a knot."""
    a = Relief(50, 44)
    a.box((0, 7, 49, 12), BARK, 2)
    a.line([(1, 7), (48, 7)], OAK, 3)
    for x in (2, 24, 47):
        a.boss(x, 10, 0, TIN, 4)
    for x, y, length, slant in ((3, 3, 35, 4), (8, 1, 41, 2), (14, 5, 34, 0), (20, 2, 38, -3)):
        end = x+slant
        a.line([(x, y+3), (end, length-5)], IRON, 4, 3)
        a.line([(x-1, y+4), (end-1, length-4)], SILVER, 5)
        a.box((x-2, y, x+2, y+3), STONE, 4)
        a.line([(x-2, y), (x+2, y)], CHALK, 5)
        a.poly([(end-1, length-6), (end+2, length-6), (end, length)], SILVER, 5)
        a.line([(end-1, length-8), (end+1, length-8)], RUST, 5, 2)
    for y in (13, 26):
        a.line([(3, y), (18, y+2)], BARK, 6, 4)
        a.line([(4, y), (19, y+2)], PINE, 7)
        a.line([(5, y+2), (18, y+3)], CLOTH, 7)
    a.line([(35, 8), (35, 22)], IRON, 4, 3)
    for i in range(3):
        box = (22+i*3, 11+i*3, 48-i*3, 37-i*3)
        a.arc(box, 0, 360, OAK, 5, 3)
        a.arc(box, 0, 360, CLOTH, 6, 1)
    a.box((32, 9, 38, 20), BARK, 6)
    for j in (10, 13, 16):
        a.line([(32, j), (38, j+1)], HONEY, 7, 2)
    a.line(curve([(44, 23), (46, 35), (30, 33), (34, 41)]), PINE, 7, 3)
    a.line([(30, 39), (36, 38)], CLOTH, 8, 2)
    a.line([(33, 41), (31, 43)], PINE, 7, 2)
    stamp(p, 'decor-n', a)


def day_shift(p):
    """A winking sun cut from a sheet of copper and hung underground."""
    a = Relief(46, 46)
    for j in range(16):
        t = tau*j/16
        a.poly([spoke(23, 23, t-.23, 13), spoke(23, 23, t+.07, 22-j%2*3),
                spoke(23, 23, t+.23, 13)], HONEY if j%2==0 else RUST, 3)
        if j%2==0:
            a.line([spoke(23, 23, t, 15), spoke(23, 23, t+.06, 21)], BRASS, 4, 2)
    a.disc(23, 23, 16, BARK, 4)
    a.disc(23, 23, 14, HONEY, 5)
    a.disc(23, 23, 12, 'f4bf67', 6)
    a.oval((15, 17, 20, 23), BONE, 7)
    a.oval((17, 18, 20, 22), INK, 8)
    a.line([(14, 16), (16, 15), (19, 15)], BARK, 8, 2)
    a.line([(26, 21), (29, 19), (32, 20)], BARK, 7, 2)
    a.line([(22, 18), (21, 25), (24, 24)], OAK, 8, 2)
    for x in (14, 31):
        a.oval((x-2, 24, x+2, 26), 'c76042', 7)
    a.line(curve([(16, 27), (22, 33), (29, 27)]), BARK, 7, 2)
    a.line([(27, 27), (30, 27)], BARK, 7, 2)
    stamp(p, 'decor-o', a)


def main():
    """Pack this working's pigments and carved surfaces into one palette."""
    from paint import offering
    p = pack.Pack(ambient=(.038, .055, .106), exposure=2.32, grade=(1.04, .98, .96))
    materials(p)
    distant(p)
    mantel(p)
    fittings(p)
    offering(p, STONE, '73c7a2', 'dbffd5', BRASS)
    windows(p)
    supports(p)
    freight(p)
    overhead(p)
    tackle(p)
    on_the_wall(p)
    machinery(p)
    drying_rail(p)
    drill_rack(p)
    day_shift(p)
    door(p, 1)
    save(p, 1)


if __name__ == '__main__':
    main()
