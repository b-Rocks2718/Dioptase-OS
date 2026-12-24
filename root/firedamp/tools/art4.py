#!/usr/bin/env python3
"""Rime Vaults • python3 tools/art4.py writes data/4.look.
Local coordinates, both endpoints included. Hearth 120x100 clears (38,60)–
(81,93), stone y94. Lamp 36x64 clears (9,6)–(26,12), rim y13. Gate 44x84
sockets r4 at (22,20), (22,41), (22,62). Tube 22x40 speaks at (17,9).
Tablet 28x22, cache 26x18 with wood lid y0..5, altar 44x36 salt at (22,9).
Arch 128x104, window 48x64, slit 18x40, breach 90x70. Pillar 28 wide,
post 24 wide, both 16/32/12 high. Clutter a..h oil 20x25, crate 24x22,
powder 18x25, coal bin 32x20, cart 44x26, watch light 22x47, planks
40x14, tallow 20x25. Hang a..d frozen rope 12x72, ice 52x46, lamp 26x59,
bell 34x53. Decor a..l placard 78x18, glasses 38x44, key 28x40, vent
50x35, axes 39x41, print 39x39, cleat 66x24, saw 65x20, runners 61x28,
harp 53x51, hourglass 27x40, hat 41x27. Feature a..c timekeeper 172x148,
sledge 180x98, pantry 158x120. Landmark-a 232x194, bell in the glacier.
Wall3 blocks, wall4 boards, wall5 frost flowers, wall6 blue ice. Other
is drift snow. Lit details on hang-c, decor-f and the timekeeper.
Door 14x60, dark lens at (7,7), glowing rivets. Repeat rows 14..45.
"""
from math import pi, tau, sin
import pack
from doors import door
import numpy as np
from paint import (X, Y, INK, BARK, OAK, SOOT, GOLD, BONE, Relief, Panorama,
                   bedrock, scree, courses, planks, mineral, plating, fleece, flow,
                   noise, clip, blend, stamp, save, spoke, curve, band, lozenge,
                   medal, profile, lock, provisions, cold_bowl, sections, hearth_base,
                   centres, chain, fracture, placard, bracket, sheave)

DUSK, BLUE, IRIS, ICE, FROST = '464462', '566698', '8587b4', '93cfde', 'e3fbff'
PINE, GILT, PEWTER = '77606a', 'c4a15f', '7b7790'
ICE_LIGHT = 8, 0, .3, .8                   # solid cells of a block of 16, and those that glow red, green, blue (pack.Pack.texture)


def flower(a, x, y, r, pigment, z=5, mat=None):
    """Forked frost dendrites, with an open hexagon at the heart."""
    for i in range(6):
        t = i*pi/3-pi/2
        a.line([spoke(x, y, t, .21*r), spoke(x, y, t, r)], pigment, z, mat=mat)
        u, v = spoke(x, y, t, .56*r)
        for s in (-1, 1):
            a.line([(u, v), spoke(u, v, t+s*.96, .31*r)], pigment, z, mat=mat)
        a.line([spoke(x, y, t, .23*r), spoke(x, y, t+pi/3, .23*r)], pigment, z, mat=mat)


def materials(p):
    """Build up translucent blue bands, trapped air and sparse fern ice."""
    p.texture('rock', *bedrock(425, '5e6488', 'acbbcc', 12, 16, pitch=-3))
    p.texture('hardrock', *bedrock(472, DUSK, '686c91', 8, 11, hard=True, warp=.63))
    p.texture('dirt', *scree(452, '70647a', 'a8a1ad', ICE))
    p.texture('brick', *courses(448, BLUE, 'a0bbca', glazed=True))
    p.texture('wood', *planks(422, BARK, 'b88865'))
    p.texture('ore', *mineral(455, INK, BLUE, GILT))
    p.texture('metal', *plating(457, PEWTER, GILT, GOLD))
    p.texture('growth', *fleece(411, BLUE, '7aafc0', FROST))
    c, z, s = mineral(490, '719acd', ICE, FROST, glass=True)
    crack = clip(1-np.abs(np.sin((Y*18-X*5)*pi/256+noise(417, 4, 12)))*11)
    # Whoever comes down here has to see at a glance what is ice, and gives way to fire, and what is rock.
    p.texture('clear', blend(c, FROST, crack*.43), z+.52*crack, s, clear=ICE_LIGHT)
    c, z, s = flow(461, '979ac3', FROST, 8, -1, depth=.86)
    p.texture('other', c, z*.8+.24*noise(450, 90), .48)
    p.texture('wall', *flow(432, '414261', '667e9c', 5, 1, depth=1.54, wet=.43))
    p.texture('wall2', *flow(438, '494260', '657395', 7, -2, cross=True, wet=.77))
    p.texture('wall3', *courses(444, DUSK, '6d7695', glazed=True, wall=True))
    p.texture('wall4', *planks(451, SOOT, PINE, wall=True))
    a = Relief(256, 256)
    rng = np.random.default_rng(470)
    for _ in range(42):
        x, y, r = rng.integers(256), rng.integers(256), rng.integers(4, 20)
        for dx in (-256, 0, 256):
            for dy in (-256, 0, 256):
                if -r <= x+dx < 256+r and -r <= y+dy < 256+r:
                    flower(a, x+dx, y+dy, r, ICE)
    c, z, s = flow(491, DUSK, '6478a0', 4, 0, cross=True)
    frost = (np.asarray(a.ids) > 0).astype(float)
    p.texture('wall5', blend(c, ICE, frost*.21), z+frost*.87, s)
    p.texture('wall6', *flow(458, '434a73', '5e85a3', 10, 0, wet=.65))


def distant(p):
    """A narrow sunshaft piercing an ice curtain into a deep violet crevasse."""
    rng = np.random.default_rng(478)
    v = Panorama(np.zeros((384, 512, 3))+(38, 38, 80))
    x, y = v.x, v.y
    air = noise(489, 17, 3, 4, x, y, (512, 384))
    v.sky += v.haze(143, 103, 131, 138)[..., None]*(74, 143, 144)
    v.sky += v.haze(356, 198, 148, 114)[..., None]*(50, 54, 84)
    v.sky += air[..., None]*(5, 9, 20)
    # The icicles of each curtain thicken away from the split.
    for j in range(3):
        for _ in range((110, 52, 26)[j]):
            u = int(rng.integers(512))
            d = min(140, abs(u-148))
            w = int(rng.integers(2+j*3, 12+j*17))
            h = int((160-j*68)*rng.uniform(.2, 1.05)+.76*d)
            v.poly([(u-w, -2), (u+w, -1), (u+6, h*2//3), (u, h),
                    (u-w//2, h//2)])
        v.wash([(117, 151, 201), (58, 73, 132), (28, 35, 74)][j], (.35, .57, .8)[j])
    for j in range(4):
        ridge = [(i, int(167+j*43+35*sin(i*tau/256+j*1.42)+rng.normal()*5))
                 for i in range(0, 513, 16)]
        ridge[-1] = (512, ridge[0][1])
        v.poly([(0, 384)]+ridge+[(512, 384)])
        for u, h in ridge[:-1]:
            if rng.random() < .52:
                v.poly([(u-22, h+36), (u, h-10), (u+18, h+17)])
        v.wash([(70, 111, 167), (62, 69, 120), (33, 45, 86), (23, 27, 57)][j], .9)
        for u, h in ridge[:-1]:
            v.poly([(u-7, h+13), (u, h+1), (u+7, h+22), (u-12, h+66)])
        v.wash((111, 179, 208), .095)
        v.line(ridge, 2 if j == 3 else 1)
        v.wash((114, 185, 218), .33)
        v.sky += v.haze(126+j*19, 172+43*j, 127, 19)[..., None]*(13, 19, 36)
    for i in range(21):
        u = int(rng.normal(156, 31))
        w, h = rng.uniform(.7, 8), int(rng.integers(80, 260))
        beam = np.exp(-(((x+y*.13-u)/w)**2+(y/h)**2))
        v.sky += beam[..., None]*(11, 17, 19)
    v.sky += v.haze(143, 116, 54, 16)[..., None]*(50, 56, 47)
    v.sky += v.haze(143, 109, 5, 85)[..., None]*(51, 49, 53)
    for _ in range(148):
        u, h = int(rng.integers(512)), int(rng.integers(10, 338))
        v.spark(u, h, (49, 60, 65), 2, .66)
    for u, h in ((143, 116), (115, 152), (212, 85), (366, 165), (35, 204), (405, 267)):
        v.line([(u-6, h), (u+6, h)])
        v.line([(u, h-12), (u, h+12)])
        v.wash((200, 248, 255), .56)
        v.spark(u, h, (147, 175, 208), 16, 2)
    p.vista = v.finish(p)


def fringe(a, x, end, y, drop, seed=0, z=6, mat=None):
    """Thin ice teeth below the leading lip of a drift."""
    rng = np.random.default_rng(seed)
    for u in range(x+1, end, 4):
        h = int(rng.uniform(.15, 1)*drop)
        a.poly([(u-2, y), (u+2, y), (u-1, y+h)], ICE, z, mat)
        a.line([(u, y), (u-1, y+2*h//3)], FROST, z+1, mat=mat)
    band(a, y-2, x, end, [FROST, ICE, IRIS], z, mat)


def bell(a, x, y, r, z=3, mat=None):
    """Cast a bell from its neck down to a broad, flared sound bow."""
    a.arc((x-r//4, y-r//2, x+r//4, y+r//8), 0, 360, GILT, z, max(2, r//10), mat)
    a.disc(x, y+int(1.41*r), max(2, r//5), GILT, z, mat)
    outline = [(y+round(v*r), round(u*r)) for v, u in
               [(0, .26), (.12, .52), (.32, .59), (.93, .68), (1.16, .84),
                (1.31, 1.), (1.42, 1.), (1.46, .96)]]
    profile(a, x, outline, '816052', 'ae8258', z+1, mat)
    for d in (-1, 1):
        a.line([(x+d*w*3//4, h) for h, w in outline], GILT, z+2, max(1, r//15), mat)
    for j in (1, 2, 8, 11):
        h, w = y+round(j*r/8), round((.56 if j < 3 else .7 if j < 9 else 1)*r)
        band(a, h, x-w, x+w, [GOLD, GILT, PINE] if r > 20 else [GILT], z+3, mat)
    if r >= 15:
        flower(a, x, y+round(.63*r), round(.29*r), BONE, z+4, mat)


def hearth(p):
    """A hanging chimney held by two braces. The mantel is a bell yoke."""
    a = Relief(120, 100)
    for x, s in centres(120):
        chain(a, x+s*14, 0, 26, GILT)
        a.box((x+10 if s > 0 else x-20, 22, x+20 if s > 0 else x-10, 93), PINE)
        a.line([(x+15*s, 23), (x+34*s, 59), (x+14*s, 93)], BLUE, 4, 8)
        a.line([(x+15*s, 23), (x+34*s, 59), (x+14*s, 93)], ICE, 5, 2)
        for y in (24, 61, 87):
            a.boss(x+15*s, y, 3, GILT, 6)
        fringe(a, min(x+6*s, x+24*s), max(x+6*s, x+24*s), 60, 19, x)
    profile(a, 60, [(0, 11), (18, 16), (36, 31), (48, 44), (54, 45)], BLUE, IRIS)
    for i in (-1, 1):
        a.line([(60+i*9, 0), (60+i*12, 24), (60+i*32, 46)], ICE, 5, 3)
    a.box((32, 51, 87, 93), DUSK)
    for x in (33, 86):
        a.line([(x, 51), (x, 92)], IRIS, 4, 6)
        a.line([(x, 52), (x, 91)], GILT, 5, 2)
    for y, x in ((19, 2), (48, 9)):
        bracket(a, x, y, 120-2*x, 8, [DUSK, GILT, PINE], 3)
        fringe(a, x, 119-x, y+1, 14 if y == 19 else 10, y)
    medal(a, 60, 29, 20, [DUSK, GILT, IRIS, DUSK], 7)
    flower(a, 60, 29, 15, ICE, 11)
    a.boss(60, 29, 2, BONE, 12)
    hearth_base(p, a, IRIS, DUSK, GILT)


def fittings(p):
    """A bell-shaped foot, and an insulated shutter gripped by four steel bands."""
    f = Relief(36, 64, 'metal')
    bell(f, 18, 40, 14)
    f.line([(18, 15), (18, 40)], GILT, 3, 4)
    for x, s in centres(36):
        f.line([(x+3*s, 3), (x+4*s, 17), (18, 32)], IRIS, 4, 4)
        f.line([(x+3*s, 3), (x+4*s, 17), (18, 32)], ICE, 5, 2)
    flower(f, 18, 30, 8, FROST, 6)
    band(f, 61, 3, 32, [GILT, PEWTER, IRIS])
    cold_bowl(p, f, BLUE, GILT, FROST)
    a = Relief(44, 84, 'hardrock')
    a.box((9, 0, 34, 83), DUSK)
    for x, s in centres(44):
        a.poly([(x+4*s, 6), (x+14*s, 6), (x+14*s, 73), (x+6*s, 81)], BLUE, 3)
        a.line([(x+8*s, 6), (x+9*s, 77)], IRIS, 5, 3)
        chain(a, x+7*s, 0, 21, GILT, 'metal')
    for y in (5, 29, 50, 73):
        a.box((0, y, 43, y+5), PEWTER, 4, 'metal')
        for x in (4, 39):
            a.boss(x, y+2, 1, GOLD, 6, 'metal')
        fringe(a, 1, 42, y+1, 12, y, 6, 'metal')
    lock(p, a, GILT, (.66, .87, 1), (.09, .12, .19))
    provisions(p, BLUE, GILT, FROST, PINE, 'c4a0f9', 4)


def openings(p):
    """Wide, suspended, splayed lintels with ice hanging into the opening."""
    for name, w, h, b in [('arch', 128, 104, 12), ('window', 48, 64, 7), ('slit', 18, 40, 4)]:
        a = Relief(w, h)
        y = b+3
        a.box((b, y+5, w-b-1, h-b), None)
        for x, s in centres(w):
            u = x+s*(b-3)
            a.line([(u, y), (u, h-b//2)], BLUE, 3, b-2)
            a.line([(u, y), (u, h-b//2)], ICE, 4, max(1, b//3))
            a.line([(u, y+b*2), (u+s*(b*2), y)], PINE, 4, b-1)
            a.line([(u, y+b*2), (u+s*(b*2), y)], GILT, 5)
            if w > 20:
                chain(a, x+b*s, 0, y, GILT)
                medal(a, u, y+2*b, b//2, [DUSK, GILT, IRIS], 5)
        bracket(a, 0, y-3, w, 9, [DUSK, PEWTER, GILT, PINE], 4)
        fringe(a, 0, w-1, y, 2*b+4, w)
        band(a, h-6, 0, w-1, [ICE, FROST, IRIS, BLUE, PINE, GILT])
        if name == 'arch':
            flower(a, 64, y, 13, FROST, 8)
        stamp(p, name, a)
    a = fracture(444, DUSK, BLUE, ICE)
    for x, y in [(16, 13), (39, 9), (53, 10), (67, 15)]:
        fringe(a, x-5, x+7, y, 17, x)
    stamp(p, 'breach', a)


def columns(a, f, part, h):
    """Paired bell stays and a single iron-strapped post under a snow cap."""
    for b, x, d, mat in [(a, 14, 6, None), (f, 12, 3, 'metal')]:
        for i in (-1, 1):
            u = x+i*d
            b.box((u-2, 0, u+2, h-1), PINE, 3)
            b.line([(u+i, 0), (u+i, h-1)], IRIS, 4)
        if part == 'mid':
            b.line([(x-d, -1), (x+d, 16), (x-d, 32)], GILT, 4, 2, mat)
            if b is a:
                chain(a, x, 0, 31, PEWTER)
        else:
            y = 2 if part == 'top' else h-6
            b.box((0, y, b.w-1, y+5), BLUE, 4, mat)
            for u in (x-d, x+d):
                b.boss(u, y+3, 1, GILT, 6, mat)
            fringe(b, 0, b.w-1, y, 9 if part == 'top' else 5, x, 6, 'ice' if b is f else None)


def lamps(p, g):
    """Small travelling lanterns share the cut of the frozen chimes."""
    a = Relief(22, 47, 'metal')
    profile(a, 11, [(9, 1), (38, 2), (44, 9), (46, 9)], PEWTER, GILT)
    lozenge(a, 11, 13, 10, 13, GILT, 4)
    lozenge(a, 11, 13, 8, 10, BLUE, 5, 'glass')
    flower(a, 11, 13, 7, ICE, 6, 'glass')
    stamp(p, 'clutter-f', front=a)
    a = Relief(12, 72, 'rope')
    a.line([(5, 0), (5, 59)], PINE, 3, 4)
    for y in range(2, 58, 6):
        a.line([(3, y), (7, y+2)], GILT, 4)
    fringe(a, 0, 11, 55, 18, 17, mat='ice')
    stamp(p, 'hang-a', front=a)
    a = Relief(52, 46, 'ice')
    a.poly([(0, 0), (51, 0), (44, 12), (28, 8), (21, 22), (15, 11), (4, 8)], BLUE, 3)
    fringe(a, 0, 51, 3, 43, 452)
    stamp(p, 'hang-b', front=a)
    a = Relief(26, 59)
    chain(a, 13, 0, 33, GILT)
    lozenge(a, 13, 42, 12, 16, PEWTER)
    lozenge(a, 13, 42, 10, 13, BLUE, 3)
    flower(a, 13, 42, 9, ICE)
    lozenge(a, 13, 42, 2, 4, g, 7)
    stamp(p, 'hang-c', a)
    a = Relief(34, 53, 'metal')
    chain(a, 17, 0, 21, GILT)
    bell(a, 17, 26, 16)
    fringe(a, 4, 17, 44, 8, 4, 7, 'ice')
    stamp(p, 'hang-d', front=a)


def blade(a, x, y, w):
    """A runner curled at the leading end and shod with a brass strip."""
    a.line([(x, y), (x+w-9, y), (x+w-1, y-7), (x+w-3, y-11)], PINE, 4, 4)
    a.line([(x, y+2), (x+w-8, y+2), (x+w, y-6)], GILT, 5)


def traces(p, g):
    """The watchman's tools, warming clothes, tuning harp and navigational star."""
    placard(p, 'decor-a', 'RIME', DUSK, GILT, FROST)
    a = Relief(38, 44)
    a.arc((3, 0, 34, 39), 177, 364, PINE, 3, 4)
    a.box((1, 22, 36, 27), GILT)
    for x in (10, 28):
        medal(a, x, 25, 9, [DUSK, GILT, PEWTER, BLUE])
        a.line([(x-4, 25), (x, 21)], ICE, 6)
    stamp(p, 'decor-b', a)
    a = Relief(28, 40)
    a.arc((5, 0, 22, 17), 0, 360, GILT, 3, 4)
    a.box((12, 14, 15, 39), GILT, 3)
    for y in (30, 36):
        a.box((14, y, 22, y+2), GOLD, 4)
    stamp(p, 'decor-c', a)
    a = Relief(50, 35)
    bracket(a, 0, 0, 50, 35, [PINE, GILT, DUSK])
    for x in range(7, 48, 6):
        a.line([(x, 4), (x, 30)], PEWTER, 4, 2)
    fringe(a, 0, 49, 3, 13)
    stamp(p, 'decor-d', a)
    a = Relief(39, 41)
    for x, s in centres(39):
        a.line([(x+3*s, 38), (x+32*s, 4)], OAK, 3, 4)
        a.line([(x+18*s, 0), (x+36*s, 10)], PEWTER, 4, 6)
        a.line([(x+34*s, 6), (x+29*s, 15)], ICE, 5, 2)
    stamp(p, 'decor-e', a)
    a = Relief(39, 39)
    flower(a, 19, 19, 19, ICE)
    lozenge(a, 19, 19, 3, 5, g, 6)
    stamp(p, 'decor-f', a)
    a = Relief(66, 24)
    bracket(a, 2, 4, 62, 17, [DUSK, PINE, PEWTER])
    for x in (12, 53):
        a.boss(x, 12, 7, GILT)
    for i in range(4):
        a.line(curve([(12, 10+i), (22, 29-i), (48, 0), (54, 14+i)]), OAK, 6)
    stamp(p, 'decor-g', a)
    a = Relief(65, 20)
    a.poly([(0, 5), (49, 2), (49, 14), (0, 14)], PEWTER)
    for x in range(1, 48, 4):
        a.poly([(x, 14), (x+3, 14), (x, 18)], ICE)
    a.arc((46, 0, 64, 19), 0, 360, OAK, 4, 4)
    stamp(p, 'decor-h', a)
    a = Relief(61, 28)
    for y in (12, 25):
        blade(a, 1, y, 57)
    stamp(p, 'decor-i', a)
    a = Relief(53, 51)
    for x in range(9, 45, 5):
        a.line([(x, x//2), (x, 45)], GILT, 3)
    a.line([(3, 3), (48, 22), (48, 47), (3, 47), (3, 3)], PINE, 4, 5)
    fringe(a, 0, 17, 4, 10)
    stamp(p, 'decor-j', a)
    a = Relief(27, 40)
    profile(a, 13, [(2, 10), (9, 10), (20, 1), (31, 10), (37, 10)], BLUE, ICE)
    for y in (0, 37):
        band(a, y, 0, 26, [GILT, PINE, GILT])
    a.poly([(4, 36), (13, 30), (22, 36)], BONE, 5)
    stamp(p, 'decor-k', a)
    a = Relief(41, 27)
    a.oval((6, 0, 34, 28), PINE)
    a.box((3, 15, 37, 22), PEWTER, 4)
    flower(a, 20, 11, 7, ICE)
    stamp(p, 'decor-l', a)


def features(p, g):
    """A clock with stopped weights, a rescue sledge and a sealed pantry."""
    a = Relief(172, 148)
    for x in (35, 136):
        a.box((x-5, 6, x+5, 147), PINE)
        for y in (23, 119, 138):
            a.boss(x, y, 3, GILT)
    for x, y in ((54, 119), (119, 99), (86, 132)):
        chain(a, x, 25, y, GILT)
        lozenge(a, x, y, 6, 13, PEWTER, 4)
        lozenge(a, x, y, 3, 8, GILT, 5)
    for x, y in ((45, 72), (125, 62)):
        sheave(a, x, y, 20, 16, PEWTER, GILT)
    bracket(a, 7, 5, 158, 14, [DUSK, PINE, OAK, PINE])
    fringe(a, 4, 167, 5, 36, 410)
    medal(a, 86, 55, 43, [DUSK, GILT, PEWTER, IRIS, DUSK], 5)
    for i in range(12):
        t = i*pi/6
        a.line([spoke(86, 55, t, 29), spoke(86, 55, t, 36)], GILT, 10, 3)
    flower(a, 86, 55, 26, IRIS, 10)
    # A quarter to four, as Marl tells it: the long hand on the 9, the short one just before the 4.
    a.line([(108, 64), (86, 55), (53, 55)], FROST, 11, 3)
    a.disc(86, 55, 3, g, 12)
    stamp(p, 'feature-a', a)
    a = Relief(180, 98)
    for x in (21, 89, 138):
        a.line([(x, 83), (x+14, 55)], OAK, 3, 6)
    blade(a, 2, 86, 174)
    a.line([(5, 8), (22, 56), (153, 56)], PINE, 3, 8)
    for x in (32, 71, 110):
        bracket(a, x, 23 if x != 71 else 12, 36, 34 if x != 71 else 45, [PINE, GILT, DUSK, OAK])
        y = 12 if x == 71 else 23
        a.line([(x+4, y+4), (x+31, 53)], PINE, 6, 4)
        for u in (x+6, x+29):
            a.line([(u, y), (u, 58)], GILT, 7, 2)
            a.boss(u, 48, 1, PINE, 8)
    a.line([(13, 24), (34, 22), (73, 10), (105, 10), (144, 22), (150, 58)], BONE, 8, 2)
    fringe(a, 24, 152, 59, 13, 491)
    stamp(p, 'feature-b', a)
    a = Relief(158, 120)
    for x in range(0, 155, 39):
        for y in (13, 46, 79):
            bracket(a, x, y, 39, 34, [DUSK, PINE, GILT, BLUE])
            a.boss(x+19, y+16, 3, GILT, 6)
            a.box((x+17, y+16, x+21, y+22), PINE, 7)
    for y in (13, 77):
        fringe(a, 0, 157, y, 24, y)
    flower(a, 114, 44, 20, ICE, 8)
    stamp(p, 'feature-c', a)


def great_bell(p):
    """The bronze disappears into a tilted blue shelf, the clapper just visible."""
    a = Relief(232, 194)
    for x, s in centres(232):
        u = x+s*24
        a.line([(u, 11), (u, 146)], PINE, 2, 13)
        a.line([(u, 110), (x+s*85, 12)], PINE, 3, 10)
        a.line([(u, 110), (x+s*85, 12)], GILT, 4, 2)
        chain(a, x+s*46, 0, 114, PEWTER)
        for y in (10, 110):
            medal(a, u, y, 7, [DUSK, GILT, PEWTER])
    a.line([(3, 15), (227, 15)], PINE, 4, 15)
    band(a, 20, 4, 227, [GILT, DUSK, PEWTER], 5)
    bell(a, 116, 46, 72, 6)
    for x in range(84, 155, 11):
        lozenge(a, x, 68, 3, 4, GOLD, 12)
    for x in range(60, 178, 10):
        lozenge(a, x, 131, 4, 6, GILT, 12)
        a.disc(x, 131, 1, PINE, 13)
    fringe(a, 4, 227, 8, 56, 410, 10)
    a.oval((46, 141, 186, 154), GILT, 11)
    a.oval((49, 143, 183, 153), DUSK, 12)
    a.line([(116, 144), (116, 158)], GILT, 13, 6)
    medal(a, 116, 156, 10, [PINE, GILT, OAK], 13)
    fringe(a, 50, 101, 144, 26, 406, 12)
    rng = np.random.default_rng(433)

    def under(x):
        """The lower side of the shelf. It hangs in the open chasm: it is thin at both ends, and ragged."""
        return int(174-26*((x-116)/104)**2+3*sin(x*.19)+2*sin(x*.53))

    for x in range(20, 214, 5):                             # what has run down there hangs from it, behind its edge
        h = int(rng.uniform(.2, 1)*(9+10*(1-abs(x-116)/104)))
        a.poly([(x-3, under(x)-4), (x+3, under(x)-4), (x-1, under(x)+h)], ICE, 11)
        a.line([(x, under(x)-2), (x-1, under(x)+2*h//3)], FROST, 12)
    for i in range(3):
        path = [(x, min(under(x)-1, 145+i*13+max(0, 37-abs(x-117))//(i+1)+int(9*sin(x*.041+i*.6)+rng.normal()*4)))
                for x in range(16, 213, 8)]
        a.poly(path+[(x, under(x)) for x in range(208, 15, -4)], [BLUE, IRIS, DUSK][i], 12+i)
        a.line(path, ICE, 13+i, 2)
    for x, y, w in [(28, 91, 12), (44, 125, 10), (187, 111, 11), (203, 72, 13)]:
        foot = under(x)-3
        a.poly([(x-w, foot), (x, y), (x+w, 127), (x+w-3, foot)], BLUE, 14)
        a.poly([(x, y), (x+2, foot-9), (x+w, 127)], ICE, 15)
        a.line([(x-w, foot), (x, y)], IRIS, 15, 2)
    for x, y, r in [(161, 151, 19), (54, 143, 13), (84, 163, 10), (199, 133, 8)]:
        flower(a, x, y, r, FROST, 16)
    stamp(p, 'landmark-a', a)


def main():
    """Cold ambient and clear upper values keep frost distinct from stone."""
    p = pack.Pack(ambient=(.054, .064, .14), exposure=2.24, grade=(1., .99, 1.07))
    g = p.glow((.58, .82, 1), (.19, .34, .54))
    materials(p)
    distant(p)
    hearth(p)
    fittings(p)
    openings(p)
    sections(p, columns)
    lamps(p, g)
    traces(p, g)
    features(p, g)
    great_bell(p)
    door(p, 4)
    save(p, 4)


if __name__ == '__main__':
    main()
