#!/usr/bin/env python3
"""Rootwell • python3 tools/art2.py writes data/2.look.

Local pixel coordinates. Wall and wall2 are wet stone and the great roots,
wall3 glazed courses, wall4 vertical panelling, wall5 ferns, wall6 drips.
Other is living bark. Glowing areas are cap rims, spores and the lock's inlay.
Hearth 120x100 clears x38..81 y60..93, stone y94. Lamp 36x64 clears
x9..26 y6..12, floor y13. Gate 44x84 sockets r4 at (22,20), (22,41),
(22,62). Tube 22x40 speaks at (17,9), tablet 28x22, cache 26x18 with
wood lid y0..5, altar 44x36 with the offering at (22,9). Arch 128x104,
window 48x64, slit 18x40, breach 90x70. Pillar 28 wide, post 24 wide,
both top/mid/foot 16/32/12 high.
Clutter a..h = oil 20x25, basket 25x22, powder 18x25, coal bin 32x20,
root tram 44x26, fungus lamp 22x47, cuttings 40x14, tallow 20x25.
Hang a..d = seed chain 16x58, lianas 54x68, basket 28x55, bloom 32x48.
Decor a..l = well sign 78x23, jar 38x40, pruning hook 32x34, fern 58x56,
niche 32x40, survey 54x36, moon dial 43x43, conduit 76x32, seedlings
46x30, rope ladder 18x68, shelves 48x28, spore print 38x34.
Feature a..c = mother tree 176x154, abandoned aqueduct 194x122, glass
nursery 158x136. Decor and features are wholly on the back wall.
Door 14x60, dark lens at (7,7), glowing rivets. Repeat rows 14..45.
"""
from math import cos, sin, pi, tau

import pack
from doors import door
import numpy as np
from paint import (X, Y, INK, SOOT, SLATE, IRON, SILVER, EARTH, BARK, OAK,
                   CLOTH, TIN, BRASS, BONE, Relief, Panorama, noise, clip,
                   blend, tint, flow, bedrock, scree, courses, planks, mineral, plating,
                   fleece, blade, taper, curve, twig, leaf, chain, pipe, spoke,
                   hearth_base, sockets, speaking_tube, coffer, notice,
                   offering, fracture, stores, skips, rim, stamp, save)

# Weathered cedar and blue faience around a sap-green and a rose mycelium.
PEAT, CEDAR, SAP, PITH = '494048', '745352', 'ac7660', 'dfad7a'
SHADE, FIR, JADE, SPRIG, LIME = '404a50', '426559', '529976', '87c763', 'c8e584'
LAKE, TILE, MINT, PEARL = '435963', '508c8e', '75cbbb', 'c9f4d2'
PLUM, MADDER, ROSE, SHELL = '683f5a', 'b64c74', 'fb80a1', 'ffd4c1'


def rind(seed, low, high, *, wall=False):
    """Buttress roots fork and reunite. Bark follows the curved fibres even
    where secondary strands come to the surface and occlude a larger root.
    """
    fold = noise(seed, 5, 4, 3)
    fine = noise(seed+1, 28, 5, 3)
    grain = noise(seed+2, 71, 14, 2)
    def flutes(f, drift):
        """One bank of convex limbs with fine grooves running up each one."""
        u = (X + 14*fold + 1.8*fine) * f/256 + Y*drift/256
        age = clip(1-2*np.abs(u%1-.5))
        groove = np.cos(tau*(5*u+.23*fine))
        scale = .64*np.sqrt(age)+.16*fine+.08*grain+.10*groove
        return scale, 5.5*np.sqrt(age) + .36*groove + .21*grain + .3*fine
    t, z = flutes(6 if wall else 10, 1)
    s, j = flutes(10 if wall else 16, -3)
    rise = noise(seed+3, 4, 3)*3 - 2.6
    front = clip(j+rise-z)
    tone = .13 + t*(1-front) + s*front
    c = blend(low, high, clip(tone))
    # Let a narrow crack survive the shared palette on otherwise quiet bark.
    cleft = clip(1.55-np.maximum(z, j+rise))
    return tint(c, 1-.32*cleft), np.maximum(z, j+rise)-cleft, .34 if wall else .51


def brake():
    """A repeating stand of wall ferns drawn across the seams of the tile."""
    c, h, _ = flow(81, '40454c', '485b5c', 4, -1, cross=True)
    rng = np.random.default_rng(35)
    a = Relief(256, 256)
    for _ in range(32):
        x, y = int(rng.integers(256)), int(rng.integers(256))
        dx = int(rng.integers(-28, 29))
        length = int(rng.integers(24, 72))
        path = curve([(x, y), (x, y-length), (x+dx, y-length+8)], 14)
        for ix in (-256, 0, 256):
            for iy in (0, 256):
                if not (-40 < x+ix < 296 and y+iy < 336):
                    continue
                pts = [(u+ix, v+iy) for u, v in path]
                a.line(pts, '62765f', 2)
                for k in range(2, 14, 2):
                    u, v = pts[k]
                    s = 9-k//2
                    for d in (-1, 1):
                        a.poly(blade(u, v, u+s*d, v-5, 2), '52695a' if k < 9 else '637c61', 2.6)
    leaves, z, mat, _ = a.cast()
    return blend(c, leaves, .76*(mat > 0)), h*.46 + z*.63, .29


def materials(p):
    """Cool rock, waxy green leaves, rose flecks of ore and the well's old glaze."""
    p.texture('rock', *bedrock(14, '506866', 'a0aa8c', 13, 13, warp=1.23, pitch=-2))
    p.texture('hardrock', *bedrock(45, '434862', '687b92', 13, 5, hard=True, warp=.52))
    p.texture('dirt', *scree(87, '764755', 'b57b53', 'd6a575'))
    p.texture('brick', *courses(73, '467568', '9bc398', glazed=True))
    p.texture('wood', *planks(89, CEDAR, PITH))
    p.texture('ore', *mineral(718, '42404d', '774654', ROSE))
    p.texture('metal', *plating(45, '656054', 'c6a55e', PEARL))
    p.texture('growth', *fleece(62, '406446', '7bc355', 'cee877'))
    p.texture('clear', *mineral(84, '429482', '83d5bb', 'edfff9', glass=True))
    p.texture('other', *rind(11, PEAT, SAP))
    p.texture('wall', *flow(19, '404551', '537970', 4, 1, cross=True, depth=1.28, wet=.65))
    p.texture('wall2', *rind(17, '40404f', '607364', wall=True))
    p.texture('wall3', *courses(38, '40454a', '507467', wall=True, glazed=True))
    p.texture('wall4', *planks(92, '4a4049', '785c51', wall=True, upright=True))
    p.texture('wall5', *brake())
    c, z, _ = flow(77, '434655', '52676c', 5, 1, wet=.7)
    rain = noise(501, 36, 3, 2)
    streak = clip((rain-.45)*1.6)
    p.texture('wall6', blend(c, JADE, streak*.29), z+streak*.63, .26)


def festoon(v, x, y, length, bend, rng, scale=1):
    """A hanging thread with a few paired leaves, seen against the shaft."""
    path = curve([(x, y), (x-bend, y+length//3),
                  (x+bend, y+2*length//3), (x+bend//2, y+length)], 25)
    v.line(path, scale)
    for i in range(3, 23, 3):
        if rng.random() < .32:
            continue
        u, j = path[i]
        sign = 1 if rng.random() < .5 else -1
        k = int(rng.integers(2, 5))*scale
        v.poly(blade(u, j, u+sign*k, j+k+1, scale))


def distant(p):
    """A coin of sky, seen from the floor of the well. Dark arches of root
    frame the pale water falling from the lip. The lower galleries see the
    shadow of an abandoned cradle and lights among the bracts.
    """
    rng = np.random.default_rng(658)
    y, x = np.mgrid[:384, :512]
    mist = noise(7, 6, 5, 4, x, y, (512, 384))
    v = Panorama(np.zeros((384, 512, 3)) + (23, 37, 60))
    cx, cy = 144, 115
    glow = v.haze(cx, cy, 165, 131)
    v.sky += glow[..., None]*(36, 115, 103)
    v.sky += v.haze(397, 171, 91, 183)[..., None]*(8, 60, 49)
    v.sky += mist[..., None]*(4, 12, 10)
    # Foreshortened rings of rock with interruptions and a beaded rim.
    for r, depth in [(154, .34), (103, .30), (71, .23), (45, .12)]:
        n = 70
        for i in range(n):
            if rng.random() < .15:
                continue
            a, b = tau*i/n, tau*(i+1.04)/n
            k = r+int(rng.integers(2, 8))
            v.poly([(cx+round(cos(t)*s), cy+round(sin(t)*s*.59))
                    for t, s in [(a, r), (a, k), (b, k), (b, r)]])
        v.wash((25, 56, 73), depth)
    v.sky += v.haze(cx, cy, 68, 45)[..., None]*(56, 48, 43)
    v.sky += v.haze(cx, cy, 32, 21)[..., None]*(70, 52, 56)
    v.oval(cx-19, cy-11, cx+19, cy+11)
    v.wash((243, 255, 226))
    # First roots slide down the walls behind the shaft of falling water.
    for i in range(26):
        u = int(rng.integers(-62, 445))
        j = u+int(rng.integers(-50, 50))
        if 74 < u < 217:
            continue
        v.poly(taper([(u, -6), (u+60, 93), (j-32, 184), (j, 323)], 3, 11))
        festoon(v, u, 9, int(rng.integers(130, 235)), 5, rng)
    v.wash((17, 50, 68), .38)
    water = np.maximum(0, y-cy)
    d = (x-cx+256)%512-256
    far = np.maximum(0, 1-water/322)
    for slope, size, opacity in [(-.28, 3, .22), (-.16, 13, .27), (-.03, 8, .51),
                                 (.04, 4, .42), (.23, 19, .31), (.42, 5, .25)]:
        curtain = np.exp(-((d-slope*water)/(size+water*.065))**2) * (y > cy)
        v.sky += (curtain*opacity*far)[..., None]*(64, 90, 89)
    for i in (125, 132, 161):
        v.line([(i, cy+11), (i+3, 239)])
    v.wash((181, 245, 226), .28)
    # Lower stone gallery. Long staggered pillars echo the curve of the well.
    for i in range(-2, 14):
        u = 144+i*32
        j = 229+round(27*cos(i*pi/8))
        v.box(u-4, j, u+4, 388)
        v.box(u-6, j, u+6, j+5)
        k = 229+round(27*cos((i+1)*pi/8))
        pts = curve([(u, j+23), (u, j-3), (u+32, k-3), (u+32, k+23)])
        v.line(pts, 6)
        v.line([(u, j), (u+32, k)], 4)
        if i%2:
            festoon(v, u+6, j+3, 33, 4, rng)
    v.wash((27, 55, 69), .61)
    v.sky += v.haze(129, 281, 135, 70)[..., None]*(11, 45, 31)
    # Two vast, asymmetric forks. The air between them is as important as
    # their silhouettes, especially in the small windows.
    for path, start, end in [
        ([(17, -9), (128, 67), (21, 179), (4, 389)], 34, 9),
        ([(67, 100), (95, 44), (173, 61), (198, -8)], 11, 3),
        ([(257, -17), (152, 109), (347, 208), (213, 387)], 25, 13),
        ([(223, 107), (212, 216), (120, 158), (91, 313)], 10, 2),
        ([(445, -30), (381, 106), (470, 147), (387, 389)], 18, 8),
        ([(428, 122), (385, 89), (324, 225), (258, 191)], 9, 2)]:
        v.poly(taper(path, start, end))
    for i in range(32):
        u = int(rng.integers(0, 512))
        length = int(rng.integers(23, 84 if 75 < u < 215 else 185))
        festoon(v, u, -3, length, int(rng.integers(-13, 14)), rng)
    v.wash((21, 47, 55), .85)
    # A slung ropeway, the cradle still halfway up.
    for half in (-1, 1):
        v.line([(350+half*7, 26), (350+half*7, 169)])
    v.line(curve([(205, 58), (290, 119), (417, 56)]), 2)
    v.poly([(335, 169), (350, 157), (365, 169)])
    for i in (337, 342, 350, 358, 363):
        v.line([(i, 167), (i, 190)], 2)
    v.box(336, 188, 364, 191)
    v.wash((18, 35, 48))
    v.spark(350, 181, (213, 108, 90), 13, 2)
    # A last screen of roots, little fern silhouettes and shelf mushrooms.
    for path, start, end in [
        ([(-57, 396), (17, 222), (-64, 154), (81, -33)], 43, 12),
        ([(301, 417), (363, 244), (212, 150), (357, -39)], 47, 21),
        ([(282, 100), (242, 33), (150, 62), (125, -17)], 15, 4),
        ([(489, 399), (417, 357), (422, 220), (538, 157)], 26, 5),
        ([(29, 388), (43, 239), (119, 305), (151, 186)], 46, 2),
        ([(296, 257), (180, 231), (230, 315), (89, 350)], 23, 5)]:
        v.poly(taper(path, start, end, 80))
    for i in range(0, 512, 5):
        j = int(337+27*sin(i*tau/256)+28*mist[-1, i])
        v.box(i, j, i+5, 384)
        v.poly(blade(i, j+4, i+int(rng.integers(-18, 18)), j-int(rng.integers(6, 35)), 5))
        h = int(18+9*mist[0, i]+8*sin(i*tau/128))
        v.box(i, -1, i+5, max(h, 1))
        if rng.random() > .58:
            festoon(v, i, h-3, int(rng.integers(8, 58)), 6, rng, 2 if i%3 else 1)
    for path in [[(145, 202), (124, 169), (114, 192), (85, 166)],
                 [(275, 76), (210, 95), (232, 52), (191, 50)],
                 [(19, 167), (58, 141), (32, 113), (63, 115)],
                 [(286, 223), (232, 207), (218, 255), (192, 248)],
                 [(455, 291), (407, 262), (393, 286), (380, 259)]]:
        v.poly(taper(path, 4, .25))
        for i, (u, j) in enumerate(curve(path, 9)[2:8]):
            dx = 7 if i%2 else -6
            v.poly(blade(u, j, u+dx, j-8+i, 2))
    for u, j, k in [(206, 43, 22), (278, 75, 74), (284, 75, 59), (121, 232, 51),
                    (265, 240, 42), (14, 155, 53), (38, 74, 31), (451, 240, 32)]:
        festoon(v, u, j, k, 4, rng)
    v.wash((20, 26, 41))
    for x0, y0, size in [(38, 173, 8), (46, 164, 5), (96, 285, 6), (221, 288, 12),
                         (239, 296, 6), (268, 174, 10), (260, 154, 5), (436, 245, 6),
                         (426, 233, 11), (359, 336, 9), (160, 343, 5)]:
        v.poly(taper([(x0+size//2, y0+size+3), (x0, y0+size), (x0, y0)], 1, max(1, size//4)))
        v.wash((79, 64, 94))
        v.oval(x0-size, y0-size//2, x0+size, y0+2)
        v.wash((117, 46, 88))
        v.line([(x0-size, y0), (x0+size, y0)])
        v.wash((242, 126, 147))
        v.spark(x0, y0, (101, 41, 68), 2*size, 1)
    for i in range(205):
        u, j = int(rng.integers(512)), int(rng.integers(28, 368))
        k = int(rng.choice((2, 2, 2, 3, 6, 8)))
        v.spark(u, j, (33, 97, 78) if i%5 else (131, 65, 78), k, k*.13)
    p.vista = v.finish(p)


class Gills:
    """Two species of cap. Only their spore-bearing undersides emit light."""

    def __init__(self, p):
        """Reserve separate body and wall emitters so wall art never occludes light."""
        self.glow = {}
        for solid in (False, True):
            self.glow[solid, False] = p.glow((.5, 1., .84), (.05, .54, .43), solid)
            self.glow[solid, True] = p.glow((1., .48, .59), (.68, .09, .24), solid)

    def cap(self, a, x, y, r, stem, rose=False, bend=0, solid=False, z=5):
        """Grow a fluted fan above a tapering stipe. The stalk runs down to
        (x+bend, y+stem), allowing several mushrooms to share one roothold.
        """
        mat = 'fungus' if solid else None
        dark, body, edge = (PLUM, MADDER, ROSE) if rose else (LAKE, JADE, MINT)
        light = self.glow[solid, rose]
        twig(a, [(x+bend, y+stem), (x-2, y+stem//2), (x, y)], max(1, r//4),
             (dark, edge), z-2, 1, mat)
        top = y-max(3, round(.72*r))
        outline = [(x-r, y), (x-r+2, y-3), (x-r//3, top), (x+r//4, top),
                   (x+r-2, y-3), (x+r, y), (x+r//2, y+2), (x-r//2, y+2)]
        a.poly(outline, body, z, mat)
        a.line(outline[:6], edge, z+1, mat=mat)
        for i in range(-r+3, r-2, 3):
            a.line([(x+i//2, top+2), (x+i, y)], dark, z-.5, mat=mat)
        a.oval((x-r, y-1, x+r, y+2), dark, z+1, mat)
        a.line([(x-r+1, y), (x+r-1, y)], light, z+2, mat=mat)
        if r >= 7:
            a.line([(x-r+3, y+1), (x+r-3, y+1)], light, z+2, mat=mat)
            for i in (-3, 1, 4):
                a.disc(x+i, top+2+abs(i)//2, 0, PEARL, z+2, mat)


def frond(a, root, tip, spread, z=4, mat=None):
    """Fiddlehead leaflets shrink and lean inwards toward the end of the stalk."""
    x, y = root
    u, v = tip
    path = curve([root, (x, v), tip], 24)
    for k in range(3, 23, 3):
        i, j = path[k]
        size = round(spread*(1-k/30))
        for d in (-1, 1):
            leaf(a, i, j, i+size*d+(u-x)//8, j-size//2-2, max(1, size//4),
                 JADE if k < 12 else SPRIG, FIR if k < 12 else LIME, z, mat)
    a.line(path, JADE, z+1, mat=mat)


def moss(a, x, u, y, depth, seed, z=5, mat=None):
    """Drooping veils of moss along a beam, root or roof."""
    rng = np.random.default_rng(seed)
    for i in range(x, u, 2):
        n = int(rng.integers(1, depth+1))
        tone = (JADE, FIR, SPRIG)[int(rng.integers(3))]
        a.line([(i, y), (i, y+n//2), (i+1, y+n)], tone, z, 2, mat)
        a.disc(i, y+1, 1, SPRIG if i%3 else LIME, z+1, mat)


def seed(a, x, y, r, core, z=6):
    """The keepers' mark, a seed with two cotyledons under a crescent."""
    for s in (-1, 1):
        pts = [(x, y+r), (x+s*r, y+r//3), (x+s*r, y-r//2), (x, y-r)]
        twig(a, pts, max(1, r*.18), (TILE, MINT), z, 1)
    leaf(a, x, y+r-2, x, y-r//3, max(2, r//3), core, SHELL, z+1)
    a.disc(x, y-r//2, 1, PEARL, z+2)


def hearth(p):
    """An empty kiln in the trunk of a pollarded tree. The lintel springs from
    two glazed leaves and the seed above them is inlaid, still cold.
    """
    a = Relief(120, 100)
    a.poly([(6, 93), (12, 53), (23, 44), (51, 25), (68, 25), (96, 44),
            (107, 53), (113, 93)], SHADE, 1)
    for y in range(55, 92, 9):
        for x in (13, 24, 84, 95):
            a.box((x, y, x+9, y+7), LAKE if x%2 else FIR, 2)
    # Receding flues under a pointed hood. Keep the whole rectangular mouth
    # empty of matter, even where the wall has these ceramic mouldings.
    for s in (-1, 1):
        x = 60+s*24
        twig(a, [(x, 94), (x+s*3, 56), (x-s*2, 50), (60, 36)], 6, (LAKE, TILE, MINT), 3, 2)
        for j in (62, 79, 88):
            a.box((x-5, j, x+4, j+2), TILE, 4)
            a.box((x-4, j, x+3, j), PEARL, 5)
        a.line([(x-s*4, 89), (60+s*8, 91), (60, 86)], LAKE, 3, 2)
        # A ragged root descends either side of the mouth. Narrow intertwined
        # shoots make the silhouette asymmetric without shifting the fire.
        i = 60+s*43
        twig(a, [(i+4*s, 96), (i-25*s, 70), (i+23*s, 50), (60, 20)], 11,
             (PEAT, CEDAR, SAP), 3, 4)
        twig(a, [(i, 86), (i+s*16, 66), (i-11*s, 60), (i+11*s, 27)],
             4, (CEDAR, SAP, PITH), 5, 1)
        twig(a, [(i, 88), (i-s*2, 92), (i-s*15, 93)], 5, (PEAT, SAP), 5, 1)
        twig(a, [(60+s*8, 36), (i+11*s, 32), (i-21*s, 20), (i+3*s, 5+(s+1)*4)],
             6, (PEAT, CEDAR, SAP), 4)
        for j in (0, 1, 2):
            leaf(a, i-s*8, 34-j*4, i+(13-9*j)*s, 30-j*10, 5-j,
                 (FIR, JADE, SPRIG)[j], LIME, 6)
        leaf(a, 60+s*5, 43, 60+s*28, 9, 9, TILE, MINT, 5)
        leaf(a, 60+s*5, 43, 60+s*39, 38, 7, JADE, LIME, 6)
        a.boss(i, 51, 5, TILE, 6)
        a.disc(i, 51, 3, MINT, 7)
        a.disc(i, 51, 1, PEARL, 8)
        leaf(a, i, 79, i+s*10, 61, 4, FIR, JADE, 6)
    a.oval((44, 8, 76, 43), SHADE, 6)
    a.arc((44, 8, 76, 43), 320, 218, MINT, 7, 2)
    a.arc((48, 5, 72, 26), 15, 165, PEARL, 7, 3)
    seed(a, 60, 26, 13, ROSE, 8)
    a.line([(60, 6), (60, 13)], MINT, 6, 2)
    a.disc(60, 5, 4, LAKE, 7)
    a.disc(60, 5, 2, PEARL, 8)
    frond(a, (15, 93), (8, 69), 8, 7)
    frond(a, (109, 93), (112, 72), 7, 7)
    moss(a, 16, 27, 39, 11, 18)
    moss(a, 83, 92, 39, 7, 28)
    hearth_base(p, a, MINT, LAKE, PITH)


def fittings(p):
    """The lamp is a dried calyx. The gate's petals shut around a row of seeds."""
    f = Relief(36, 64, 'metal')
    for s in (-1, 1):
        twig(f, [(17+s*13, 63), (17-s*7, 42), (17+s*7, 38), (17, 17)], 3,
             (TILE, MINT), 3, 2)
        leaf(f, 17, 30, 17+s*15, 13, 6, JADE, LIME, 4)
        leaf(f, 17+s*12, 17, 17+s*15, 0, 4, TILE, PEARL, 5)
        leaf(f, 17, 51, 17+s*10, 34, 4, FIR, MINT, 4)
    f.box((9, 6, 26, 12), None)
    f.box((4, 13, 31, 15), PITH, 5)
    f.box((4, 13, 31, 13), BONE, 6)
    f.poly([(6, 15), (29, 15), (18, 25)], TILE, 5)
    for x in (4, 30):
        f.box((x-3, 61, x+3, 63), MINT, 4)
    f.boss(17, 21, 3, MINT)
    f.disc(17, 21, 1, PEARL, 6)
    stamp(p, 'lamp', front=f)
    f = Relief(44, 84, 'hardrock')
    f.box((0, 0, 43, 83), LAKE, 2)
    for i in range(0, 84, 7):
        f.box((1, i, 42, i+5), TILE if i%2 else JADE, 3)
    f.mat = 'metal'
    f.box((19, 0, 25, 83), SHADE, 3)
    for s in (-1, 1):
        x = 22+s*18
        twig(f, [(x, 83), (x-s*8, 50), (x+s*7, 33), (x, 0)], 3, (TIN, PITH), 3, 2)
        for j in (20, 41, 62):
            leaf(f, 22, j+11, x, j-8, 6, LAKE, MINT)
            leaf(f, 22, j+8, x, j, 4, JADE, PEARL)
            f.boss(x, j, 1, PEARL, 6)
    sockets(f, TILE, p.glow((.31, 1, .78), (.02, .12, .10), True))
    stamp(p, 'gate', front=f)
    speaking_tube(p, BRASS, PITH, TILE)
    coffer(p, CEDAR, MINT, FIR)
    notice(p, PEARL, TILE, 2)
    offering(p, TILE, ROSE, SHELL, MINT, leaf=True)


def openings(p, g):
    """Growing window jambs meet above each opening like a pair of clasped hands."""
    for name, w, h, b in [('arch', 128, 104, 12), ('window', 48, 64, 7), ('slit', 18, 40, 4)]:
        a = Relief(w, h)
        cx = w//2
        low = h-b//2-1
        for s in (-1, 1):
            x = cx+s*(cx-b//2-1)
            inside = x-s*(b//2)
            edge = curve([(cx, b), (inside, h//4), (inside, h//3), (inside, low)], 50)
            a.poly(edge+[(cx, low)], None)
            path = [(x, h-1), (x-s*b//2, h//2), (x+s*b, h//4), (cx, 4)]
            twig(a, path, b*.66, (SHADE, CEDAR, SAP), 2, max(2, b*.45))
            twig(a, [(x-s*b//3, h-1), (inside, h//3), (inside, h//4), (cx, 6)],
                 max(1, b//3), (FIR, JADE, MINT), 4, 1)
            if w >= 40:
                leaf(a, cx, b, cx+s*w//3, 6, 5, JADE, MINT, 5)
                leaf(a, cx+s*w//4, h//5, cx+s*(cx-3), 7, 4, FIR, SPRIG, 5)
                frond(a, (x-s*4, h-2), (x-s*8, h-h//4), b, 6)
            if w > 80:
                leaf(a, x, h-34, x-16*s, h-62, 6, FIR, SPRIG, 5)
                moss(a, min(x, x-s*12), max(x, x-s*12), 32, 22, 18+s)
        a.box((0, low, w-1, h-1), LAKE, 3)
        a.line([(0, low), (w-1, low)], MINT, 4, 2)
        if w >= 40:
            seed(a, cx, 10, 8, PITH)
        if name == 'window':
            for s in (-1, 1):
                a.line(curve([(cx, low), (cx+s*22, 32), (cx, 14)]), TILE, 4, 2)
            a.boss(cx, 34, 2, MINT)
        if name == 'arch':
            g.cap(a, 15, 79, 8, 18, True, 3)
            g.cap(a, 107, 85, 6, 12, False, 6)
            g.cap(a, 115, 80, 4, 15)
        stamp(p, name, a)
    a = fracture(25, SHADE, LAKE, TILE)
    twig(a, [(5, 38), (5, 17), (39, 24), (50, 6)], 4, (CEDAR, SAP), 4)
    moss(a, 20, 41, 15, 17, 25)
    frond(a, (71, 55), (74, 31), 10)
    g.cap(a, 66, 49, 5, 10, True)
    stamp(p, 'breach', a)


def posts(p):
    """Reeds bound to a greenstone column, and a forked living support. Match
    the vertical tangent at both ends of the repeating lengths. The column is
    dull: it stands behind Wick, and nothing that he can climb looks like it.
    """
    dark, reed, edge = '37474f', '416468', '56827c'
    stem, green, tip = '35504b', '5a7f51', '7f9660'
    for name, h in (('top', 16), ('mid', 32), ('foot', 12)):
        a = Relief(28, h)
        f = Relief(24, h, 'wood')
        a.box((5, 0, 22, h-1), dark, 2)
        for x in (6, 12, 18):
            a.box((x, 0, x+3, h-1), reed, 3)
            a.box((x+1, 0, x+1, h-1), edge, 4)
        f.box((6, 0, 17, h-1), CEDAR, 2)
        for x in (8, 14):
            f.box((x, 0, x+2, h-1), SAP, 3)
        if name == 'mid':
            twig(a, [(6, 23), (3, 9), (24, 27), (21, 7)], 1.8, (stem, green), 5, 1)
            leaf(a, 14, 17, 19, 7, 3, green, tip, 6)
            twig(f, [(7, 4), (9, 18), (19, 11), (16, 27)], 2, (FIR, JADE), 4, 1, 'vine')
            leaf(f, 13, 16, 22, 8, 3, SPRIG, LIME, 6, 'moss')
        else:
            y = 0 if name == 'top' else h-5
            j = h-1 if name == 'top' else 0
            for x, k in ((0, 8), (27, 19)):
                leaf(a, k, j, x, y+1, 5, stem, edge)
            for x in (2, 21):
                f.line([(x, y+2), (12, j)], SAP, 4, 5)
            a.box((0, y, 27, y+4), reed, 5)
            a.box((0, y+2, 27, y+3), edge, 6)
            f.box((0, y, 23, y+4), CEDAR, 5)
            f.box((1, y+1, 22, y+2), PITH, 6, 'rope')
            if name == 'top':
                moss(a, 2, 27, 4, 8, 53)
        stamp(p, 'pillar-'+name, a)
        stamp(p, 'post-'+name, front=f)


def freight(p, g):
    """Wicker vessels and a tub on rails among the roots. A spray of living
    mushrooms on a split branch has replaced the miners' safety lantern.
    """
    stores(p, CEDAR, JADE, PITH, garden=True)
    skips(p, SAP, TILE, MINT, garden=True)
    f = Relief(25, 22, 'vine')
    f.arc((5, 0, 19, 12), 170, 370, SAP, 3, 2)
    f.poly([(0, 7), (24, 7), (21, 21), (3, 21)], CEDAR, 2, 'wood')
    for j in range(8, 20, 3):
        k = (j-8)//4
        f.box((k, j, 24-k, j+1), SAP, 3)
        for x in range(3+j%2*3, 22, 6):
            f.box((x, j, x+2, j+2), PITH, 4)
    f.box((0, 6, 24, 7), JADE, 5)
    f.box((4, 20, 20, 21), TILE, 4, 'wood')
    leaf(f, 3, 7, 0, 1, 2, SPRIG, LIME, 5, 'moss')
    leaf(f, 4, 7, 10, 1, 2, JADE, LIME, 5, 'moss')
    stamp(p, 'clutter-b', front=f)
    f = Relief(22, 47, 'wood')
    twig(f, [(7, 46), (20, 31), (1, 27), (9, 14)], 5, (CEDAR, SAP, PITH), 3, 2)
    f.box((1, 44, 18, 46), CEDAR, 2)
    g.cap(f, 9, 7, 9, 13, False, -2, True)
    g.cap(f, 16, 21, 5, 11, True, -6, True)
    leaf(f, 10, 38, 0, 25, 4, SPRIG, LIME, 5, 'moss')
    stamp(p, 'clutter-f', front=f)
    f = Relief(40, 14, 'wood')
    for j in (3, 7, 11):
        twig(f, [(j%4, j), (19, j-3+j%3), (39-j//3, j)], 2, (CEDAR, SAP), 2, 2)
        f.disc(4, j, 1, PITH, 4)
    for i in (13, 28):
        f.line([(i-1, 0), (i+2, 13)], JADE, 5, 3, 'vine')
        f.line([(i+2, 0), (i-1, 13)], SPRIG, 6, 2, 'vine')
    stamp(p, 'clutter-g', front=f)


def hangs(p, g):
    """Hanging seed vessels, two curtains of moss and a flower-shaped bell."""
    f = Relief(16, 58, 'metal')
    chain(f, 7, 0, 44, TILE)
    for j, s in ((7, 1), (19, -1), (28, 1), (36, -1)):
        leaf(f, 7, j, 7+7*s, j+9, 3, JADE, LIME, 5, 'vine')
    f.oval((2, 41, 12, 57), PLUM, 3, 'wood')
    seed(f, 7, 48, 7, ROSE)
    stamp(p, 'hang-a', front=f)
    a = Relief(54, 68)
    for i, length in [(4, 25), (14, 47), (20, 29), (32, 61), (42, 37), (49, 27)]:
        path = [(i, 0), (i-12, 12), (i+11, length-12), (i, length)]
        twig(a, path, 3, (FIR, JADE), 3, 1)
        for k, (x, y) in enumerate(curve(path, 8)[1:]):
            s = 1 if k%2 else -1
            leaf(a, x, y, x+s*(8-k//2), y+6, 2, SPRIG if k%3 else JADE, LIME, 6)
        if i in (14, 32, 42):
            a.oval((i-1, length, i+1, length+4), g.glow[False, i == 14], 6)
    moss(a, 1, 53, 0, 18, 8, 7)
    stamp(p, 'hang-b', a)
    a = Relief(28, 55)
    a.line([(13, 0), (13, 18)], SAP, 3, 2)
    for x in (1, 26):
        a.line([(13, 14), (x, 36)], PITH, 4)
    g.cap(a, 11, 23, 8, 15, True, 3)
    g.cap(a, 19, 31, 5, 9)
    a.poly([(0, 36), (27, 36), (21, 47), (6, 47)], CEDAR, 5)
    for y in (36, 42):
        a.line([(y-36, y), (63-y, y)], PITH, 6, 2)
    moss(a, 4, 21, 41, 11, 85, 7)
    stamp(p, 'hang-c', a)
    f = Relief(32, 48, 'metal')
    f.line([(16, 0), (16, 24)], SAP, 4, 3, 'rope')
    f.line([(16, 27), (16, 44)], MINT, 3, 2)
    f.disc(16, 44, 3, PEARL, 4)
    for i in range(5):
        dx = (i-2)*7
        leaf(f, 16, 16, 16+dx, 37-abs(dx)//5, 6, MADDER if i%2 else ROSE, SHELL)
    for x in (6, 26):
        leaf(f, 16, 14, x, 22, 4, JADE, LIME, 5)
    f.arc((1, 30, 30, 40), 7, 172, PITH, 6, 2)
    stamp(p, 'hang-d', front=f)


def jar(a, x, y, r, pigment, z=3):
    """Blown bottle with a shaped shoulder and one band of liquid."""
    a.disc(x, y, r, LAKE, z)
    a.disc(x, y, r-2, pigment, z+1)
    a.arc((x-r, y-r, x+r, y+r), 108, 288, MINT, z+2)
    a.box((x-3, y-r-4, x+3, y-r+1), TILE, z+2)
    a.box((x-4, y-r-6, x+4, y-r-4), SAP, z+3)
    a.line([(x-r+3, y-1), (x+r-3, y-1)], SHELL, z+3)
    a.disc(x-r//2, y-r//2, 1, PEARL, z+4)


def sprout(a, x, y, height, tone):
    """A young cutting in the nursery's little faceted pots."""
    a.line([(x, y-8), (x, y-height)], JADE, 3, 2)
    leaf(a, x, y-height+4, x+6, y-height-2, 2, SPRIG, LIME)
    leaf(a, x, y-height+6, x-5, y-height+1, 2, tone, MINT)
    a.poly([(x-5, y-8), (x+5, y-8), (x+3, y), (x-3, y)], CEDAR, 4)
    a.box((x-6, y-9, x+6, y-7), SAP, 5)
    a.line([(x-3, y-4), (x+3, y-4)], PITH, 6)


def moons(a, x, y, r):
    """Lunar calendar. A little rose pointer tracks the next harvest."""
    for radius, c in ((r, SHADE), (r-1, TILE), (r-3, LAKE)):
        a.disc(x, y, radius, c, 3)
    if r > 24:
        # The little crescents alone leave a large unarticulated centre on
        # the trunk clock. A ring of small punctures counts the nights.
        for i in range(28):
            angle = tau*i/28
            a.line([spoke(x, y, angle, r-15), spoke(x, y, angle, r-13)], MINT, 4)
        a.arc((x-r+10, y-r+10, x+r-10, y+r-10), 0, 360, TILE, 4)
    for i in range(8):
        u, v = spoke(x, y, tau*i/8, r-7)
        a.disc(u, v, r//10, PEARL if i else SHADE, 4)
        if i not in (0, 4):
            a.disc(u+(r//10 if i < 4 else -(r//10)), v, r//10, LAKE, 5)
    a.disc(x, y, r//3, MINT, 4)
    a.disc(x+r//8, y-r//6, r//3, LAKE, 5)
    leaf(a, x, y, x-r//2, y+r//2, 2, ROSE, SHELL, 6)


def traces(p, g):
    """An herbalist's wall, showing the cycle from spores to bottled sap."""
    a = Relief(78, 23)
    a.poly([(0, 8), (8, 2), (69, 2), (77, 8), (68, 16), (9, 16)], TILE, 3)
    a.box((10, 4, 67, 14), LAKE, 4)
    a.text(19, 7, 'ROOTWELL', PEARL, 5)
    for x in (7, 70):
        a.boss(x, 9, 1, PITH)
    moss(a, 9, 24, 16, 5, 9)
    moss(a, 57, 67, 16, 6, 20)
    stamp(p, 'decor-a', a)
    a = Relief(38, 40)
    a.box((0, 36, 37, 39), SAP, 2)
    jar(a, 19, 21, 14, PLUM)
    g.cap(a, 19, 24, 6, 7, True, 1, z=7)
    stamp(p, 'decor-b', a)
    a = Relief(32, 34)
    a.box((1, 7, 30, 10), SAP, 2)
    a.line([(5, 31), (19, 15)], CEDAR, 4, 4)
    a.arc((6, 0, 30, 23), 172, 452, SILVER, 4, 3)
    a.boss(15, 19, 2, PITH)
    a.line([(3, 30), (8, 33)], PITH, 5, 2)
    stamp(p, 'decor-c', a)
    a = Relief(58, 56)
    for x, j, r in ((9, 20, 9), (48, 8, 10), (24, 4, 12)):
        frond(a, (26, 54), (x, j), r)
    g.cap(a, 36, 44, 6, 10)
    stamp(p, 'decor-d', a)
    a = Relief(32, 40)
    a.oval((1, 1, 30, 37), CEDAR, 2)
    a.oval((4, 3, 27, 34), LAKE, 3)
    seed(a, 16, 18, 12, ROSE)
    a.box((0, 34, 31, 39), TILE, 4)
    a.box((1, 34, 30, 35), MINT, 5)
    stamp(p, 'decor-e', a)
    a = Relief(54, 36)
    a.box((1, 2, 52, 34), PITH, 2)
    a.box((3, 4, 50, 32), CLOTH, 3)
    for x in (5, 48):
        a.boss(x, 5, 1, TILE)
    for i in (10, 21, 31, 46):
        twig(a, [(27, 4), (24, 15), (i, 15), (i, 28)], 2, (CEDAR,), 4, .5)
        a.arc((i-3, 23, i+3, 30), 0, 360, MADDER, 5)
    a.text(33, 6, 'III', CEDAR, 4)
    stamp(p, 'decor-f', a)
    a = Relief(43, 43)
    moons(a, 21, 21, 21)
    stamp(p, 'decor-g', a)
    a = Relief(76, 32)
    pipe(a, [(4, 27), (4, 7), (58, 7), (58, 20), (71, 20)], 3, TILE)
    for x in (12, 43):
        a.box((x, 1, x+4, 12), PITH, 4)
    twig(a, [(1, 12), (23, 24), (32, -3), (61, 18)], 3, (FIR, SPRIG), 6)
    moss(a, 22, 35, 11, 18, 37, 7)
    stamp(p, 'decor-h', a)
    a = Relief(46, 30)
    for x, j in [(8, 19), (22, 23), (37, 16)]:
        sprout(a, x, 26, j, JADE)
    a.box((0, 27, 45, 29), CEDAR, 4)
    stamp(p, 'decor-i', a)
    a = Relief(18, 68)
    for i in (2, 15):
        a.line([(i, 0), (i, 67)], SAP, 3, 2)
    for j in range(5, 68, 8):
        a.line([(0, j), (17, j+(j//8)%2)], PITH, 4, 2)
    moss(a, 2, 15, 13, 9, 83)
    stamp(p, 'decor-j', a)
    a = Relief(48, 28)
    twig(a, [(1, 27), (13, 17), (39, 31), (47, 18)], 4, (CEDAR, SAP), 3, 2)
    for x, j, r in ((8, 15, 5), (18, 8, 8), (28, 14, 6), (41, 9, 5)):
        g.cap(a, x, j, r, 23-j, x < 20)
    stamp(p, 'decor-k', a)
    a = Relief(38, 34)
    a.box((0, 0, 37, 33), PITH, 3)
    a.box((3, 2, 34, 31), PLUM, 4)
    for i in range(23):
        t = tau*i/23
        a.line([spoke(19, 17, t, 3), spoke(19, 17, t, 11+i%3)], SHELL if i%4 else ROSE, 5)
    stamp(p, 'decor-l', a)


def mother(p, g):
    """A hollow tree has grown around the well's great lunar calendar. The
    aerial roots follow its rim and split, supporting colonies at several levels.
    """
    a = Relief(176, 154)
    for x, j in [(7, 113), (18, 55), (45, 89), (120, 76), (135, 121), (154, 50)]:
        frond(a, (x+4, 151), (x, j), 12, 2)
    for s in (-1, 1):
        x = 86+s*49
        twig(a, [(86+19*s, 146), (86+85*s, 77), (86-4*s, 62), (x+23*s, 2)],
             28, (PEAT, CEDAR, SAP), 2, 5)
        twig(a, [(86+15*s, 117), (86+44*s, 28), (86+s*18, 23), (86+s*10, -5)],
             19, (PEAT, CEDAR, SAP), 3, 9)
        twig(a, [(x, 92), (x+37*s, 64), (x+8*s, 43), (x+23*s, 12)], 8,
             (PEAT, CEDAR, SAP), 4, 1)
        for j in (18, 31, 48):
            leaf(a, x+9*s, j+9, x+s*(30-j//4), j-13, 7, FIR, SPRIG, 5)
        for j in range(3):
            twig(a, [(86+s*14, 81+j*6), (86+s*(25+j*7), 105),
                     (86+s*(9+j*16), 128), (86+s*(30+j*22), 153)],
                 13-j*2, (PEAT, CEDAR, SAP), 4+j, 2)
    a.oval((42, 27, 131, 122), PEAT, 4)
    a.oval((47, 32, 126, 116), SHADE, 5)
    moons(a, 86, 72, 33)
    for s in (-1, 1):
        twig(a, [(86, 114), (86+57*s, 102), (86+60*s, 44), (86, 30)],
             6, (CEDAR, SAP, PITH), 6, 2)
        leaf(a, 86, 108, 86+s*45, 84, 10, FIR, MINT, 7)
        leaf(a, 86, 106, 86+s*34, 97, 7, JADE, LIME, 8)
    seed(a, 86, 120, 13, ROSE, 8)
    for x, j, k in [(25, 40, 26), (103, 9, 33), (49, 27, 21), (132, 66, 17)]:
        moss(a, x, x+17, j, k, x, 7)
    for x, y, r, bend, rose in [(33, 83, 15, 3, True), (13, 95, 8, 14, True),
                               (45, 103, 9, -6, False), (56, 117, 6, 5, False),
                               (149, 65, 16, -6, False), (161, 81, 9, -9, False),
                               (129, 108, 12, -6, True), (139, 116, 6, -2, True)]:
        g.cap(a, x, y, r, r+6, rose, bend, z=10)
    for x, j in ((45, 132), (123, 127), (149, 115), (15, 119)):
        frond(a, (x, 153), (x+6, j), 11, 10)
    stamp(p, 'feature-a', a)


def aqueduct(p, g):
    """An old conduit diverted through a ceramic spillway, overgrown and dry."""
    a = Relief(194, 122)
    for x in (34, 96, 158):
        a.arc((x-32, 27, x+32, 100), 180, 360, LAKE, 2, 12)
        a.arc((x-31, 28, x+31, 99), 180, 360, TILE, 3, 7)
        a.arc((x-23, 37, x+23, 92), 180, 360, MINT, 4, 2)
        for j in range(1, 10):
            angle = pi+j*pi/10
            a.line([spoke(x, 63, angle, 24), spoke(x, 63, angle, 34)], SHADE, 2)
    for x in (6, 65, 127, 187):
        a.box((x-6, 57, x+6, 121), SHADE, 1)
        for j in range(59, 116, 9):
            a.box((x-5, j, x+5, j+7), TILE if j%3 else FIR, 3)
        for j in (54, 113):
            a.box((x-10, j, x+10, j+6), LAKE, 4)
            a.box((x-10, j+1, x+10, j+2), MINT, 5)
    a.box((0, 18, 193, 33), LAKE, 3)
    a.box((0, 29, 193, 31), MINT, 4)
    for x in range(2, 194, 12):
        a.box((x, 19, x+10, 27), TILE, 3)
    pipe(a, [(6, 14), (6, 8), (121, 8), (127, 16), (127, 78)], 4, BRASS, 5)
    for x in (18, 72, 102):
        a.box((x, 1, x+5, 16), TIN, 6)
        a.box((x+2, 2, x+3, 15), PITH, 7)
    for j in (39, 59, 76):
        a.box((119, j, 135, j+3), TIN, 7)
    a.oval((118, 72, 136, 90), BRASS, 6)
    a.oval((121, 76, 133, 88), SHADE, 5)
    a.oval((124, 91, 128, 98), g.glow[False, False], 6)
    twig(a, [(0, 37), (38, 46), (84, 4), (112, 28)], 6, (CEDAR, SAP), 6)
    for x, k in [(4, 28), (48, 39), (86, 19), (163, 24)]:
        moss(a, x, x+26, 26, k, x, 7)
    frond(a, (70, 121), (60, 79), 14, 8)
    g.cap(a, 53, 102, 9, 19, True, 6, z=9)
    stamp(p, 'feature-b', a)


def nursery(p, g):
    """A glass growing case, half broken, tied together with willow shoots."""
    a = Relief(158, 136)
    for x in (7, 54, 101, 148):
        a.box((x-3, 40, x+3, 135), CEDAR, 2)
        a.box((x-1, 40, x+1, 135), SAP, 3)
        for j in (40, 78, 120):
            a.box((x-5, j, x+5, j+5), TILE, 4)
            a.boss(x, j+2, 1, MINT, 5)
    for x in (7, 54, 101):
        a.arc((x, 10, x+47, 73), 180, 360, TILE, 3, 4)
        a.arc((x+4, 16, x+43, 67), 180, 360, MINT, 4, 2)
        if x != 54:
            a.line([(x+4, 42), (x+22, 17), (x+43, 42)], TILE, 4, 2)
            a.box((x+22, 16, x+23, 42), MINT, 4)
        else:
            a.line([(x+4, 41), (x+13, 29), (x+13, 39), (x+19, 33)], SILVER, 4)
        for j in (42, 80, 122):
            a.box((x+4, j, x+43, j+5), SAP, 4)
            a.box((x+4, j, x+43, j+1), PITH, 5)
    for x, y, form in [(30, 80, 0), (77, 80, 1), (124, 80, 2), (30, 122, 2), (77, 122, 2), (124, 122, 1)]:
        if form == 0:
            jar(a, x, y-13, 12, PLUM, 5)
        elif form == 1:
            g.cap(a, x-6, y-22, 10, 21, True, 3)
            g.cap(a, x+7, y-14, 7, 13, False, -4)
        else:
            sprout(a, x-8, y-1, 23, JADE)
            sprout(a, x+7, y-1, 15, ROSE)
    twig(a, [(55, 0), (40, 27), (93, 5), (106, 60)], 6, (CEDAR, SAP), 6)
    moss(a, 27, 53, 13, 18, 32, 7)
    moss(a, 100, 133, 15, 24, 76, 7)
    frond(a, (143, 134), (138, 93), 11, 8)
    stamp(p, 'feature-c', a)


def main():
    """Pack both the cool mineral glazes and warm living parts of the well."""
    p = pack.Pack(ambient=(.032, .087, .099), exposure=2.41, grade=(.94, 1.025, 1.03))
    materials(p)
    distant(p)
    g = Gills(p)
    hearth(p)
    fittings(p)
    openings(p, g)
    posts(p)
    freight(p, g)
    hangs(p, g)
    traces(p, g)
    mother(p, g)
    aqueduct(p, g)
    nursery(p, g)
    door(p, 2)
    save(p, 2)


if __name__ == '__main__':
    main()
