#!/usr/bin/env python3
"""Salt Cathedral • python3 tools/art6.py writes data/6.look.
Local coordinates, both endpoints included. Hearth 120x100 clears (38,60)–
(81,93), stone y94. Lamp 36x64 clears (9,6)–(26,12), rim y13. Gate 44x84
sockets r4 at (22,20), (22,41), (22,62). Tube 22x40 speaks at (17,9).
Tablet 28x22, cache 26x18 with wood lid y0..5, altar 44x36 salt at (22,9).
Arch 128x104, window 48x64, slit 18x40, breach 90x70. Pillar 28 wide,
post 24 wide, both 16/32/12 high. Clutter a..h oil 20x25, crate 24x22,
powder 18x25, coal bin 32x20, cart 44x26, watch light 22x47, planks
40x14, tallow 20x25. Hang a..d pendant 16x62, beads 55x53, lamp 36x60,
banner 38x73. Decor a..l placard 78x18, rose 46x46, candles 44x33, score
56x39, crook 27x56, reliquary 35x41, monstrance 41x53, flutes 63x54,
book 51x30, lectern 44x52, hymn board 47x50, viol 38x57. Feature a..c
triptych 172x148, choir 180x106, harp 158x120. Landmark-a 236x200, the
organ. Wall3 salt courses, wall4 screens, wall5 curtains, wall6 brine.
Other is rose glass. Light on hang-c, decor-c and the organ.
Door 14x60, dark lens at (7,7), glowing rivets. Repeat rows 14..45.
"""
from math import pi, tau, sin
import pack
from doors import door
import numpy as np
from paint import (SOOT, BARK, GOLD, BONE, Relief, Panorama, bedrock,
                   scree, courses, planks, mineral, plating, fleece, flow, noise,
                   stamp, save, spoke, curve, band, lozenge, medal, profile, lock,
                   provisions, cold_bowl, sections, hearth_base, centres, fracture,
                   placard, bracket, portal, width)

PLUM, FIG, ROSE, BLUSH, MILK = '594461', '885374', 'cf7782', 'edb2ae', 'fff3dd'
LAPIS, POOL, GRAPE, COPPER = '5f689d', '6bbdc6', 'a881bb', 'b47860'
GLASS = [ROSE, POOL, GRAPE, GOLD]


def materials(p):
    """Thin beds of rose salt grow into raw translucent faces."""
    p.texture('rock', *bedrock(625, '93697c', 'e2bda8', 11, 15, pitch=1))
    p.texture('hardrock', *bedrock(672, '624d68', '9c8099', 8, 11, hard=True, warp=.45))
    p.texture('dirt', *scree(652, 'a87069', 'd99c84', BONE))
    p.texture('brick', *courses(648, 'ae726e', 'e3b49f', glazed=True))
    p.texture('wood', *planks(622, BARK, 'c18b62', upright=True))
    p.texture('ore', *mineral(655, PLUM, FIG, GOLD))
    p.texture('metal', *plating(657, COPPER, 'c7a078', BONE))
    p.texture('growth', *fleece(611, FIG, ROSE, MILK))
    p.texture('clear', *mineral(690, 'c68799', 'eed0c2', MILK, glass=True))
    p.texture('other', *mineral(650, FIG, ROSE, BONE, glass=True))
    p.texture('wall', *flow(621, '584556', '896d73', 5, -1, depth=1.35))
    p.texture('wall2', *flow(647, '4d4760', '866382', 6, 2, cross=True, depth=1.65))
    p.texture('wall3', *courses(644, '634857', '89616d', glazed=True, wall=True))
    p.texture('wall4', *planks(651, SOOT, '825657', upright=True, wall=True))
    p.texture('wall5', *flow(654, PLUM, '8a6173', 13, 0, cross=True, wet=0))
    p.texture('wall6', *flow(658, '514660', '797597', 7, 1, wet=.91))


def jewel(v, x, y, r):
    """Set two wheels of coloured glass around a sunlit eight-petalled heart."""
    lead = (112, 68, 102)
    colours = [(255, 127, 125), (255, 200, 120), (121, 203, 222), (210, 145, 221)]
    v.oval(x-r-6, y-r-6, x+r+6, y+r+6)
    v.wash(lead)
    for i in range(16):
        t = tau*i/16
        pts = [spoke(x, y, t, r-1), spoke(x, y, t-.163, r*.81),
               spoke(x, y, t-.1, r*.54), spoke(x, y, t, r*.46),
               spoke(x, y, t+.1, r*.54), spoke(x, y, t+.163, r*.81)]
        v.poly(pts)
        v.wash(colours[(i*3)%4])
        u, j = spoke(x, y, t, r*.78)
        v.oval(u-2, j-2, u+2, j+2)
        v.wash((255, 236, 172))
        v.line([spoke(x, y, t+pi/16, r*.55), spoke(x, y, t+pi/16, r-.5)])
        v.wash((255, 207, 162))
    for w in (r+5, r+1, round(.57*r)):
        v.ring(x, y, w, 2)
        v.wash((255, 211, 161))
    for i in range(8):
        t = tau*i/8
        v.poly([spoke(x, y, t, r*.57), spoke(x, y, t+.3, r*.34),
                (x, y), spoke(x, y, t-.3, r*.34)])
        v.wash(colours[(i*2+2)%4])
        v.line([(x, y), spoke(x, y, t, r*.47)], 2)
        v.wash((255, 246, 194))
    v.ring(x, y, r//6, 3)
    v.wash((255, 235, 176))
    v.spark(x, y, (184, 178, 116), 24, 6)


def distant(p):
    """View down the nave into a rose ablaze above the haze of the salt floor."""
    v = Panorama(np.zeros((384, 512, 3))+(99, 66, 110))
    rng = np.random.default_rng(610)
    dust = noise(644, 6, 8, 4, v.x, v.y, (512, 384))
    v.sky += v.haze(148, 174, 170, 183)[..., None]*(108, 92, 65)
    v.sky += v.haze(400, 172, 93, 184)[..., None]*(107, 92, 89)
    v.sky += dust[..., None]*(7, 8, 14)
    for x in range(0, 512, 16):
        v.poly([(x, 318), (x, 172), (x+6, 139-rng.integers(0, 34)), (x+12, 172), (x+12, 318)])
    v.wash((255, 215, 163), .38)
    for x in (146, 402):
        for s in (-1, 1):
            for r in (69, 79, 85):
                v.line(curve([(x, 11), (x+s*r, 52), (x+s*r, 119)])+[(x+s*r, 319)], 3)
        v.wash((142, 81, 113), .69)
        for j in range(-2, 3):
            u = x+20*j
            y = 185+abs(j)*12
            v.poly([(u-7, 283), (u-7, y), (u, y-19), (u+7, y), (u+7, 283)])
            v.wash((235, 189, 149), .67)
        if x == 146:
            jewel(v, x, 114, 46)
        else:
            for i, colour in enumerate(((222, 127, 147), (255, 193, 123), (141, 196, 222))):
                u = x+31*(i-1)
                v.poly(lancet(u, 48+abs(i-1)*26, 13, 157))
                v.wash((109, 72, 112))
                v.poly(lancet(u, 56+abs(i-1)*26, 10, 153))
                v.wash(colour)
                for j in range(104, 153, 18):
                    v.poly([(u, j-8), (u+6, j), (u, j+8), (u-6, j)])
                v.wash((255, 226, 165))
        v.sky += v.haze(x, 112, 72, 98)[..., None]*(35, 23, 12)
    for i in range(3):
        for x in (146, 402):
            for s in (-1, 1):
                r = (61, 84, 117)[i]
                u, h, d = x+s*r, (144, 100, 57)[i], (5, 9, 14)[i]
                v.box(u-d, 0, u+d, 340)
                v.box(u-d-5, h-4, u+d+5, h)
                v.poly([(u-d-4, h), (u+d+4, h), (u, h+29)])
                v.line(curve([(u, h), (u, h-65), (x+19*s, h-123)]), d)
                v.box(u-d-7, 292+i*22, u+d+7, 371)
        v.wash([(136, 76, 108), (92, 57, 95), (52, 38, 72)][i], [.58, .85, 1][i])
        for x in (146, 402):
            for s in (-1, 1):
                u = x+s*(61, 84, 117)[i]
                v.line([(u-s*3, 0), (u-s*3, 337)], 2)
                for y in (165, 231, 284):
                    v.box(u-6, y, u+5, y+1)
        v.wash((255, 200, 149), .28)
        v.sky += v.haze(149, 281+i*18, 180, 75)[..., None]*(13, 11, 10)
    for j in range(5):
        y = 290+j*16
        for x in (146, 402):
            v.box(x-34-j*16, y, x+34+j*16, y+16)
        v.wash((91, 50, 79), .34+.11*j)
        for x in (146, 402):
            v.line([(x-34-j*16, y), (x+34+j*16, y)], 2)
        v.wash((243, 185, 136), .66)
    for x in (146, 402):
        for j in range(-4, 5):
            k = v.x-x-j*.087*(v.y-55)
            ray = np.exp(-((k/(2.5+abs(j)))**2+((v.y-208)/101)**2))
            v.sky += ray[..., None]*(22, 22, 18)
        v.sky += v.haze(x, 282, 49, 68)[..., None]*(24, 32, 26)
    for x in (146, 402):
        v.box(x-27, 280, x+27, 284)
        v.box(x-22, 284, x+22, 289)
        for i in (-21, -13, 0, 13, 21):
            h = 259+abs(i)//2
            v.line([(x+i, h), (x+i, 279)], 2)
            v.spark(x+i, h-2, (109, 106, 74), 7, 2)
        v.wash((131, 78, 102), .89)
    for _ in range(206):
        v.spark(int(rng.integers(512)), int(rng.integers(10, 356)), (57, 44, 32), 2, .72)
    p.vista = v.finish(p)


def spire(a, x, y, u, v, r, c=ROSE, edge=MILK, z=4, mat=None):
    """Grow a split salt prism from a foot to a shoulder and pyramidal tip."""
    j = min(y-1, v+2*r)
    a.poly([(x-r, y), (u-r, j), (u, v), (u+r, j), (x+r, y)], c, z, mat)
    a.poly([(x-r, y), (u-r, j), (u, v), (u, j+2), (x, y)], BLUSH, z+1, mat)
    a.line([(x-1, y), (u, j+1), (u+r, j)], edge, z+2, mat=mat)
    a.line([(u-r, j), (u, v)], edge, z+2, mat=mat)


def rose(a, x, y, r, heart, z=4):
    """Rose tracery also appears on the glasswork and carved songbooks."""
    medal(a, x, y, r, [PLUM, GOLD, FIG], z)
    for i in range(12):
        t = i*pi/6
        a.poly([spoke(x, y, t, r-3), spoke(x, y, t+.216, .68*r),
                spoke(x, y, t, .22*r), spoke(x, y, t-.216, .68*r)], GLASS[i%4], z+3)
        a.line([spoke(x, y, t, .46*r), spoke(x, y, t, .74*r)], MILK, z+4)
    medal(a, x, y, max(3, r//4), [GOLD, PLUM, heart], z+4)


def hearth(p):
    """Inward leaning pink blades cup a salt rose above the pointed firebox."""
    a = Relief(120, 100)
    a.poly([(11, 94), (13, 47), (60, 6), (107, 47), (108, 94)], PLUM)
    for x, s in centres(120):
        for j, h in enumerate((23, 4, 11, 39)):
            u = x+s*(14+j*8)
            spire(a, u, 66, x+s*(6+j*10), h, 6, [FIG, ROSE, LAPIS, ROSE][j])
        for i in range(3):
            path = [(60, 28+i*5), (x+s*(25+i*4), 45), (x+s*(26+i*4), 64),
                    (x+s*(26+i*4), 93)]
            a.line(curve(path), [FIG, GOLD, BLUSH][i], 7, 4)
        for j in range(3):
            spire(a, x+s*(8+j*6), 93, x+s*(4+j*7), 68-j*3, 4, GRAPE, z=6)
        lozenge(a, x+s*17, 52, 7, 13, FIG, 8)
        lozenge(a, x+s*17, 52, 4, 10, POOL, 9)
    spire(a, 60, 47, 60, 0, 7, GRAPE, z=7)
    rose(a, 60, 30, 22, MILK, 9)
    hearth_base(p, a, BLUSH, PLUM, GOLD)


def fittings(p):
    """The gate grows in several uneven blades. Stone lips enclose a dark bowl."""
    a = Relief(36, 64, 'metal')
    profile(a, 18, [(13, 14), (21, 11), (28, 4), (51, 3), (60, 12), (63, 15)], FIG, GOLD)
    for x, s in centres(36):
        spire(a, x+5*s, 21, x+2*s, 0, 2, ROSE, mat='crystal')
        spire(a, x+10*s, 61, x+7*s, 42, 4, GRAPE, mat='crystal')
    lozenge(a, 18, 36, 7, 12, PLUM, 6)
    lozenge(a, 18, 36, 4, 8, POOL, 7)
    band(a, 60, 2, 33, [MILK, GOLD, FIG])
    cold_bowl(p, a, FIG, BLUSH, MILK)
    a = Relief(44, 84, 'hardrock')
    a.box((15, 0, 28, 83), PLUM)
    for x, s in centres(44):
        spire(a, x+9*s, 83, x+11*s, 3, 5, ROSE)
        spire(a, x+4*s, 83, x+3*s, 21, 3, GRAPE)
        for y in (30, 51, 72):
            lozenge(a, x+8*s, y, 4, 8, FIG, 6, 'metal')
            lozenge(a, x+8*s, y, 2, 5, GOLD, 7, 'metal')
    for y in (5, 77):
        lozenge(a, 22, y, 7, 5, ROSE, 6, 'metal')
    lock(p, a, COPPER, (1, .86, .68), (.24, .15, .12))
    provisions(p, FIG, COPPER, MILK, BARK, '95cafb', 6)


def lancet(x, y, r, end):
    """The two curved shoulders converge at a single cut point."""
    return ([(x-r, end)]+curve([(x-r, y+r), (x-r, y+r//2), (x, y)])+
            curve([(x, y), (x+r, y+r//2), (x+r, y+r)])+[(x+r, end)])


def openings(p):
    """Crown each lancet with branching prismatic pinnacles."""
    for name, w, h, b in [('arch', 128, 104, 15), ('window', 48, 64, 8), ('slit', 18, 40, 4)]:
        a = Relief(w, h)
        r, x = w//2-2, w//2
        portal(a, name, lancet(x, b, r-b, h-b), [(lancet(x, i, r-i, h-1-i), c)
               for i, c in [(0, FIG), (1, BLUSH), (2, ROSE), (b-3, GOLD), (b-2, PLUM)]])
        for u, s in centres(w):
            if w >= 48:
                for j in range(3):
                    spire(a, u+s*(j*b//4+b//3), h-5, u+s*(j*b//3+b//4),
                          2*b-j*b//2+5, b//4, GLASS[j], z=4+j)
                lozenge(a, u+s*(w//4), w//5, b//3, b//2, GOLD, 9)
        band(a, h-5, 0, w-1, [MILK, ROSE, COPPER, FIG, GOLD], 7)
        stamp(p, name, a)
    a = fracture(672, PLUM, ROSE, BLUSH)
    for x, y, r in ((15, 51, 4), (25, 58, 5), (66, 59, 3), (73, 53, 5)):
        spire(a, x, y, x-5, y-4*r, r, GRAPE)
    stamp(p, 'breach', a)


def columns(a, f, part, h):
    """Slender crystal bundles branch outwards at the top and root at the foot."""
    f.mat = 'crystal'
    for b, x, r in [(a, 14, 8), (f, 12, 5)]:
        for j in range(-1, 2):
            u = x+j*(r-2)
            b.box((u-2, 0, u+2, h-1), ROSE if j else FIG)
            b.line([(u-1, 0), (u-1, h-1)], BLUSH, 4, 2)
        if part == 'mid':
            lozenge(b, x, 15, r, 13, FIG, 5)
            lozenge(b, x, 15, r-2, 10, GRAPE, 6)
            lozenge(b, x, 15, 1, 8, MILK, 7)
        else:
            for i in (-1, 1):
                u = x+i*(x-4)
                if part == 'top':
                    spire(b, x+i*3, h-1, u, 0, 3, GRAPE)
                else:
                    spire(b, u, h-1, x+i*r, 0, 3, ROSE)
            if part == 'foot':
                band(b, h-3, 0, b.w-1, [GOLD, FIG, ROSE], 6)


def hangs(p, g):
    """Suspended glass and processional banners repeat the lancet cut."""
    a = Relief(22, 47, 'metal')
    profile(a, 11, [(12, 2), (41, 3), (46, 10)], FIG, GOLD)
    for i, c in enumerate((GRAPE, POOL, ROSE)):
        spire(a, 6+5*i, 23, 5+6*i, (6, 0, 6)[i], 3, c, mat='crystal')
    band(a, 22, 3, 19, [GOLD, PLUM, ROSE], 6)
    stamp(p, 'clutter-f', front=a)
    a = Relief(16, 62, 'metal')
    a.line([(8, 0), (8, 45)], GOLD, 3, 2)
    lozenge(a, 8, 44, 7, 17, FIG, 4, 'glass')
    lozenge(a, 8, 44, 5, 13, POOL, 5, 'glass')
    lozenge(a, 8, 43, 1, 8, MILK, 6, 'glass')
    stamp(p, 'hang-a', front=a)
    a = Relief(55, 53)
    for i, x in enumerate((3, 15, 27, 39, 51)):
        y = 49-12*abs(2-i)
        a.line([(x, 0), (x, y)], GOLD, 2)
        for j in range(3, y, 6):
            a.disc(x, j, 1, BLUSH)
        lozenge(a, x, y-2, 3, 5, GLASS[i%4], 4)
    stamp(p, 'hang-b', a)
    a = Relief(36, 60)
    for x in (5, 30):
        a.line([(x, 0), (x, 36), (18, 56)], COPPER, 3, 2)
    rose(a, 18, 37, 16, g)
    stamp(p, 'hang-c', a)
    a = Relief(38, 73)
    a.poly([(3, 0), (34, 0), (34, 55), (19, 72), (3, 55)], FIG)
    a.line([(5, 0), (5, 54), (19, 69), (32, 54), (32, 0)], BLUSH, 3)
    band(a, 0, 0, 37, [GOLD, COPPER, ROSE])
    rose(a, 19, 28, 13, MILK)
    lozenge(a, 19, 52, 4, 9, GOLD, 6)
    stamp(p, 'hang-d', a)


def flue(a, x, top, base, r, c, z=3):
    """A speaking pipe with a bevelled mouth above the wind chest."""
    a.box((x-r, top, x+r, base), FIG, z)
    a.box((x-r+1, top+1, x+r-1, base-1), c, z+1)
    a.line([(x-r//2, top), (x-r//2, base)], MILK, z+2, max(1, r//3))
    a.poly([(x-r+1, base-11), (x+r-1, base-11), (x, base-5)], PLUM, z+3)
    band(a, top, x-r, x+r, [GOLD, COPPER], z+4)


def score(a, x, y, w):
    """Fragments of the stoker's hymn in a four-line hand."""
    for j in range(4):
        a.line([(x, y+j*3), (x+w, y+j*3)], COPPER, 5)
    for i in range(2, w-1, 6):
        j = y+((i*i//9)%4)*3
        a.disc(x+i, j, 1, PLUM, 6)
        a.line([(x+i+1, j), (x+i+1, j-5)], PLUM, 6)


def traces(p, g):
    """Music, candles and the tools of a choir without voices."""
    placard(p, 'decor-a', 'CANTICLE', FIG, COPPER, MILK)
    a = Relief(46, 46)
    rose(a, 23, 23, 22, GOLD)
    stamp(p, 'decor-b', a)
    a = Relief(44, 33)
    for i, x in enumerate((6, 14, 22, 30, 38)):
        y = (13, 9, 5, 11, 16)[i]
        a.box((x-2, y, x+2, 28), BLUSH)
        a.line([(x-1, y), (x-1, 27)], MILK, 3)
        lozenge(a, x, y-3, 1, 2, g if i in (0, 2, 3) else GOLD, 4)
    band(a, 28, 0, 43, [GOLD, COPPER, FIG, GOLD])
    stamp(p, 'decor-c', a)
    a = Relief(56, 39)
    bracket(a, 0, 0, 56, 39, [COPPER, FIG, BLUSH, BONE])
    for y in (8, 23):
        score(a, 5, y, 45)
    stamp(p, 'decor-d', a)
    a = Relief(27, 56)
    a.arc((2, 0, 24, 22), 112, 396, GOLD, 4, 3)
    a.line([(3, 10), (3, 55)], COPPER, 4, 4)
    lozenge(a, 14, 13, 4, 7, POOL, 5)
    stamp(p, 'decor-e', a)
    a = Relief(35, 41)
    for i, c in enumerate([GOLD, FIG, COPPER, PLUM]):
        a.poly(lancet(17, i*2, 16-i*2, 39-i), c, 3+i)
    spire(a, 17, 34, 17, 15, 4, POOL, z=7)
    stamp(p, 'decor-f', a)
    a = Relief(41, 53)
    profile(a, 20, [(15, 2), (44, 3), (51, 17)], COPPER, GOLD)
    rose(a, 20, 19, 18, MILK)
    stamp(p, 'decor-g', a)
    a = Relief(63, 54)
    for i in range(7):
        flue(a, 4+9*i, (6-i)*5, 52, 4, COPPER)
    stamp(p, 'decor-h', a)
    a = Relief(51, 30)
    for x in (0, 25):
        bracket(a, x, 0, 26, 30, [FIG, COPPER, BONE])
        score(a, x+4, 10, 17)
    stamp(p, 'decor-i', a)
    a = Relief(44, 52)
    profile(a, 22, [(10, 16), (19, 4), (43, 4), (51, 18)], FIG, COPPER)
    a.line([(1, 3), (41, 12)], GOLD, 5, 5)
    lozenge(a, 22, 30, 7, 12, GRAPE, 5)
    stamp(p, 'decor-j', a)
    a = Relief(47, 50)
    bracket(a, 0, 0, 47, 50, [COPPER, GOLD, FIG, PLUM])
    for i, s in enumerate(['PSALM', '17', '26', '103']):
        a.text((47-width(s))//2, 7+10*i, s, MILK, 6)
    stamp(p, 'decor-k', a)
    a = Relief(38, 57)
    for y, r in ((29, 10), (42, 13)):
        medal(a, 18, y, r, [FIG, GOLD, COPPER])
    a.line([(18, 0), (18, 45)], PLUM, 6, 4)
    a.line([(18, 4), (18, 46)], BLUSH, 7)
    band(a, 45, 12, 24, [GOLD, FIG], 8)
    for x in (11, 25):
        a.line([(x, 32), (x+1, 39)], FIG, 6, 2)
    stamp(p, 'decor-l', a)


def features(p):
    """A folded glass altar, choir seats and an unstrung corner of the great harp."""
    a = Relief(172, 148)
    for x, y, r in ((27, 35, 26), (144, 35, 26), (86, 1, 32)):
        for j, c in enumerate([FIG, GOLD, ROSE, PLUM]):
            a.poly(lancet(x, y+2*j, r-2*j, 139-j), c, 2+j)
        rose(a, x, y+r+5, r-6, BONE, 7)
        for i in (-1, 0, 1):
            u = x+i*(r//2)
            spire(a, u, 134, u, y+2*r+7+abs(i)*7, 5, GLASS[i+1], z=6)
    for x in (51, 120):
        spire(a, x, 143, x, 20, 6, GRAPE, z=9)
    band(a, 139, 0, 171, [GOLD, COPPER, FIG, ROSE, FIG, BLUSH, GOLD])
    stamp(p, 'feature-a', a)
    a = Relief(180, 106)
    for j in range(5):
        x = 18+36*j
        a.poly(lancet(x, j%2*8, 16, 96), COPPER)
        a.poly(lancet(x, 8+j%2*8, 12, 72), FIG, 3)
        lozenge(a, x, 41, 8, 18, ROSE, 5)
        lozenge(a, x, 41, 4, 12, BLUSH, 6)
        bracket(a, x-17, 76, 35, 11, [FIG, GOLD, COPPER])
        a.box((x-13, 87, x+13, 104), FIG)
    band(a, 101, 0, 179, [COPPER, GOLD, ROSE, FIG])
    stamp(p, 'feature-b', a)
    a = Relief(158, 120)
    path = curve([(18, 16), (67, -9), (73, 53), (134, 19)], 24)
    for i, (x, y) in enumerate(path[1:-1]):
        if i not in (9, 15, 16):
            a.line([(x, y), (x, 105-(x-16)//3)], GOLD, 4)
    a.line(path, COPPER, 6, 10)
    a.line(path, GOLD, 7, 2)
    a.line([(18, 17), (18, 109), (131, 72), (134, 19)], FIG, 6, 13)
    a.line([(18, 17), (18, 109), (131, 72), (134, 19)], BLUSH, 7, 3)
    for x, y in ((18, 17), (18, 106), (133, 22)):
        rose(a, x, y, 13, MILK, 8)
    stamp(p, 'feature-c', a)


def organ(g, towers):
    """A full fan of flues growing from the salt, with a single surviving stop."""
    a = Relief(236, 200)
    if towers:
        # The crossing's pillars end eight pixels inside the organ stamp.
        # Carry their feet on paired pipe towers behind the fan of shorter flues.
        for x in (44, 191):
            for offset in (-8, 0, 8):
                flue(a, x+offset, 11, 144, 4, ROSE if offset else BLUSH, 1)
            band(a, 8, x-14, x+14, [PLUM, GOLD, COPPER, FIG], 6)
            band(a, 14, x-12, x+12, [COPPER, GOLD, FIG], 6)
    for x, s in centres(236):
        for j in range(5):
            u = x+s*(15+j*17)
            spire(a, u, 164, x+s*(7+j*17), 37+int(25*sin(j*1.2)), 7, GRAPE, z=2)
        for j in range(8):
            u = x+s*(23+j*12)
            t = 17+int(57*sin((j+1)*pi/10)**2)
            flue(a, u, t, 139, 6, BLUSH if j%2 else COPPER, 5)
        for j in range(6):
            u = x+s*(28+j*10)
            flue(a, u, 63+j*9, 153, 5, COPPER if j%2 else ROSE, 9)
        a.line(curve([(x+8*s, 65), (x+42*s, 141), (x+94*s, 121)]), FIG, 14, 6)
        a.line(curve([(x+8*s, 65), (x+42*s, 141), (x+94*s, 121)]), GOLD, 15, 2)
    for j in range(-2, 3):
        flue(a, 118+j*14, 2+j*j*6, 128, 7, BLUSH, 10)
    rose(a, 118, 105, 35, g, 15)
    bracket(a, 11, 150, 214, 44, [FIG, ROSE, GOLD, COPPER, PLUM], 13)
    for x in (34, 201):
        rose(a, x, 172, 19, POOL, 18)
    for y in (155, 170):
        for j in range(29):
            x = 60+4*j
            a.box((x, y, x+2, y+11), MILK, 19)
            if j%7 in (1, 2, 4, 5, 6):
                a.box((x-1, y, x, y+6), FIG, 20)
    for x in (51, 184):
        for y in range(156, 189, 8):
            a.boss(x, y, 2, GOLD, 21)
    for y in (144, 193):
        band(a, y, 3, 232, [MILK, ROSE, FIG, GOLD, COPPER, FIG], 19)
    for x, s in centres(236):
        spire(a, x+s*8, 192, x+s*6, 98, 6, POOL, z=20)
        rose(a, x+s*17, 141, 11, MILK, 22)
    return a


def main():
    """Allow pearlescent white faces to reflect a softer lilac ambient."""
    p = pack.Pack(ambient=(.117, .087, .155), exposure=2.35, grade=(1.06, .98, 1.02))
    g = p.glow((1, .72, .47), (.52, .26, .14))
    materials(p)
    distant(p)
    hearth(p)
    fittings(p)
    openings(p)
    sections(p, columns)
    hangs(p, g)
    traces(p, g)
    features(p)
    # Fit the original colours first. Re-clustering the whole cathedral
    # with the extra pipes changes the recorded walk in the crypt.
    stamp(p, 'landmark-a', organ(g, False))
    c, z, m, glow = organ(g, True).cast()
    p.repaint_wall('landmark-a', c, z, m > 0, glow)
    door(p, 6)
    save(p, 6)


if __name__ == '__main__':
    main()
