#!/usr/bin/env python3
"""The Damp • python3 tools/art7.py writes data/7.look.
Local coordinates, both endpoints included. Hearth 120x100 clears (38,60)–
(81,93), stone y94. Lamp 36x64 clears (9,6)–(26,12), rim y13. Gate 44x84
sockets r4 at (22,20), (22,41), (22,62). Tube 22x40 speaks at (17,9).
Tablet 28x22, cache 26x18 with wood lid y0..5, altar 44x36 salt at (22,9).
Arch 128x104, window 48x64, slit 18x40, breach 90x70. Pillar 28 wide,
post 24 wide, both 16/32/12 high. Clutter a..h oil 20x25, crate 24x22,
powder 18x25, coal bin 32x20, cart 44x26, watch light 22x47, planks
40x14, tallow 20x25. Hang a..d strand 14x68, web 54x52, cage 28x55, glass
tear 36x62. Decor a..l one word 78x18, dial 43x43, pick 35x29, fern
58x56, shell 43x29, chimes 46x52, eye 38x23, flues 72x42, rose 46x46,
dropped key 28x40, viol 38x57, lost hats 40x19. Feature a..c drowned
headgear 172x148, fountain 180x123, harp 158x120. Landmark-a 232x198,
the doorway that remembers a face, wall only. Wall3 courses, wall4 boards,
wall5 iron, wall6 deep current. Other is the crust. Low cold glints on
hang-d, decor-g, the face and the socket and bowl rims. No emissive recolouring of the stores.
Door 14x60, dark lens at (7,7), glowing rivets. Repeat rows 14..45.
"""
from math import tau, sin
import pack
from doors import door
import numpy as np
import art1
import art2
import art3
import art4
import art5
import art6
from paint import (X, Y, INK, Relief, Panorama, bedrock, scree, courses, planks,
                   mineral, plating, fleece, flow, noise, clip, blend, stamp, save,
                   curve, band, lozenge, medal, profile, lock, provisions, cold_bowl,
                   sections, hearth_base, centres, fracture, placard, twig, portal)

OIL, LEAD, DUSK, NACRE = '40404d', '575971', '4b4860', 'a7b8c4'
BRUISE, FILM, PEARL, VEIL = '755377', '51838c', 'd2dfeb', '797f9e'


def oil(c, z, s, seed, strength=1.):
    """An interference fringe follows the high side of a moving black film."""
    turn = noise(seed, 4, 6)
    density = clip(.55+.54*turn)
    slope = np.abs(np.roll(z, 1, 1)-z)+np.abs(np.roll(z, 1, 0)-z)
    wave = np.sin((X+2*Y)*tau/256+3.1*turn+z*.41)
    film = clip((slope-.18)*.71)*density
    hue = blend(BRUISE, FILM, .5+.5*wave)
    return blend(c, hue, strength*film), z, s


def materials(p):
    """The last stone has a skin of obsidian over relics of six earlier worlds."""
    p.texture('rock', *oil(*bedrock(725, '48495f', '818493', 10, 14, pitch=-4), 739))
    p.texture('hardrock', *oil(*bedrock(772, OIL, '565775', 8, 9, hard=True, warp=.34), 717))
    p.texture('dirt', *scree(752, '5e5364', '8d8290', VEIL))
    p.texture('brick', *oil(*courses(748, '51455c', '79607a', glazed=True), 710))
    p.texture('wood', *planks(722, '514652', '896860', upright=True))
    p.texture('ore', *mineral(755, OIL, '594862', NACRE))
    p.texture('metal', *oil(*plating(757, DUSK, '827e89', VEIL), 715))
    p.texture('growth', *fleece(711, DUSK, '536273', '879b9f'))
    p.texture('clear', *oil(*mineral(790, LEAD, '8a9bab', PEARL, glass=True), 734))
    c, h, _ = flow(751, OIL, DUSK, 9, -3, depth=2.7)
    p.texture('other', *oil(c, h, .62, 753))
    p.texture('wall', *oil(*flow(721, INK, '514962', 4, 1, depth=2.5), 728, .36))
    p.texture('wall2', *oil(*flow(747, INK, '47586a', 6, -1, cross=True, depth=2.1), 731, .36))
    p.texture('wall3', *courses(744, OIL, '5c5266', wall=True))
    p.texture('wall4', *planks(751, INK, '594f65', upright=True, wall=True))
    p.texture('wall5', *plating(754, INK, '5b5367', '594e60', wall=True))
    p.texture('wall6', *flow(758, OIL, '51465d', 7, 0, wet=.73, depth=2.3))


def distant(p):
    """Almost no light survives. One frayed annulus dissolves into a black sea."""
    v = Panorama(np.zeros((384, 512, 3))+(12, 14, 20))
    x, y = (v.x-146+256)%512-256, v.y-122
    cloud = noise(777, 5, 12, 4, v.x, v.y, (512, 384))
    radius = np.hypot(x, y)
    limb = radius-35-.38*cloud
    half = .57-.27*x/35-.28*y/35+.33*cloud
    rim = (np.exp(-(limb/1.05)**2)*clip(half*1.55) +
           np.exp(-np.abs(limb/10))*clip(half)*.29)
    corona = (1-clip(-limb*.5))*np.exp(-np.abs(limb/58))
    v.sky += rim[..., None]*(40, 39, 44)
    v.sky += corona[..., None]*(7, 8, 13)
    v.sky += (clip(1-radius/34)*(-5))[..., None]
    v.sky += v.haze(159, 189, 110, 17)[..., None]*(7, 7, 12)
    v.sky += v.haze(406, 148, 117, 47)[..., None]*(4, 4, 8)
    v.sky += cloud[..., None]*(1, 1, 2)
    below = v.y > 197
    reflection = np.exp(-((x+15*np.sin(.32*y))/40)**2-np.abs(y-75)/65)
    v.sky += (reflection*(.55+.45*np.sin(.88*y+.18*cloud))*below)[..., None]*(10, 10, 14)
    p.vista = v.finish(p)


def runnel(a, x, y, u, v, r, z=4, mat=None):
    """A taper of glass draws into a rounded pendant at the free end."""
    twig(a, [(x, y), (x, y+(v-y)//2), (u, (y+2*v)//3), (u, v)],
         r, (DUSK, LEAD, BRUISE if x%2 else FILM), z, 1, mat)
    a.disc(u, v, max(1, r//3), LEAD, z+2, mat)
    a.disc(u, v-1, 0, NACRE, z+3, mat)


def eyelid(a, x, y, r, g, z=5):
    """A single silvered arc and a hairline underneath suggest a closed eye."""
    cap = curve([(x-r, y-2), (x-3, y-r//2), (x+r, y-2)])
    lid = curve([(x-r, y-2), (x+4, y+r//2), (x+r, y-2)])
    a.poly(cap+lid[::-1], OIL, z)
    a.line(cap, BRUISE, z+1, 2)
    a.line(lid, FILM, z+1, 2)
    a.line(curve([(x-r, y-2), (x, y+3), (x+r, y-2)]), VEIL, z+2)
    a.line([(x-2, y), (x+2, y)], g, z+3, 2)


def hearth(p):
    """The old arch sags into its own reflection. Only the sill stayed level."""
    a = Relief(120, 100)
    a.poly([(7, 63), (13, 24), (41, 15), (62, 24), (98, 13), (109, 46),
            (105, 89), (87, 94), (35, 94), (14, 84)], OIL, 2)
    for x, s in centres(120):
        for i in range(4):
            pts = [(x+s*(7+i*6), 93), (x+s*(32-i*7), 62), (x+s*(2+i*5), 12),
                   (60, 41+i*5)]
            twig(a, pts, 6, (DUSK, LEAD, (FILM if i%2 else BRUISE)), 3+i, 2)
        twig(a, [(x+s*13, 59), (x+s*7, 14), (47+s*18, 31), (x+s*20, 1)],
             8, (DUSK, BRUISE, LEAD), 5)
        runnel(a, x+14*s, 56, x+10*s, 82, 5, 9)
        runnel(a, x+23*s, 52, x+26*s, 73, 4, 9)
        a.line(curve([(x+s*34, 93), (x+s*29, 58), (x+s*48, 44), (60, 44)]), VEIL, 10, 2)
    a.oval((39, 9, 81, 48), LEAD, 7)
    medal(a, 60, 28, 18, [BRUISE, FILM, INK], 8)
    a.arc((46, 13, 74, 42), 174, 308, NACRE, 11, 2)
    a.box((38, 60, 81, 93), INK, 1)
    for x in (39, 51, 72, 78):
        runnel(a, x, 50, x+2, 58+x%8, 3, 8)
    hearth_base(p, a, LEAD, OIL, VEIL)


def fittings(p):
    """A levelling rim arrests the melt. The gate splits into fin-like gills."""
    a = Relief(36, 64, 'metal')
    profile(a, 18, [(13, 14), (22, 8), (27, 3), (44, 3), (58, 14), (63, 16)], LEAD, FILM)
    for x, s in centres(36):
        twig(a, [(x+s*3, 2), (x+s*4, 22), (x+s*25, 32), (x+s*10, 58)],
             3, (LEAD, VEIL, NACRE), 4, 1)
        runnel(a, x+s*7, 16, x+s*6, 34, 4, 6)
    lozenge(a, 18, 39, 6, 11, DUSK, 6)
    lozenge(a, 18, 39, 3, 7, VEIL, 7)
    band(a, 59, 4, 31, [BRUISE, FILM, LEAD], 6)
    lip = p.glow((.78, .86, .97), (.13, .16, .21), True)
    cold_bowl(p, a, LEAD, NACRE, lip)
    a = Relief(44, 84, 'hardrock')
    a.box((15, 0, 28, 83), DUSK, 3)
    for x, s in centres(44):
        for i, y in enumerate((0, 19, 40, 61)):
            u = x+s*(1 if i%2 else 4)
            twig(a, [(x+19*s, y+2), (x+s*6, y+3), (x+s*4, y+15), (u, y+22)],
                 6, (LEAD, BRUISE, FILM), 4, 1)
            runnel(a, x+s*12, y+8, x+s*10, y+22, 3, 7, 'metal')
        a.line([(x+s*15, 0), (x+s*15, 83)], LEAD, 3, 3)
    lock(p, a, VEIL, (.71, .79, .86), (.18, .21, .24))


def aperture(w, h, j):
    """An oval pulled sideways at the corners, like a film about to tear."""
    t = np.linspace(0, tau, 120, endpoint=False)
    r = 1-.067*np.cos(4*t)+.028*np.sin(7*t)
    return [(round((w-1)*.5+(w*.47-j)*np.cos(u)*d),
             round((h-1)*.51+(h*.47-j)*np.sin(u)*d)) for u, d in zip(t, r)]


def openings(p):
    """Ragged curtains cling to a series of false irises."""
    for name, w, h, b in [('arch', 128, 104, 13), ('window', 48, 64, 7), ('slit', 18, 40, 3)]:
        a = Relief(w, h)
        portal(a, name, aperture(w, h, b), [(aperture(w, h, i), c) for i, c in
               [(0, LEAD), (1, BRUISE), (2, DUSK), (b-3, FILM), (b-2, LEAD), (b-1, VEIL)]])
        if w > 20:
            for x, s in centres(w):
                twig(a, [(x+s*b, h//2), (x+s*3, h//4), (x+s*12, h//6), (x+s*(w//3), 1)],
                     b//2, (DUSK, LEAD, BRUISE), 4)
                for i in range(3):
                    u = x+s*(b+i*5)
                    y = h//2+4*i
                    runnel(a, u, y, u+s, min(h-1, y+h//4-i*2), 3, 6)
            for i in range(4):
                u = round((.32+i*.085)*w)
                runnel(a, u, b, u+1, b+5+(i*9)%17, 3 if w > 48 else 2, 5)
        stamp(p, name, a)
    a = fracture(772, OIL, LEAD, BRUISE)
    for x in (19, 30, 55, 64):
        runnel(a, x, 13, x-3, 27+x%9, 4)
    stamp(p, 'breach', a)


def columns(a, f, part, h):
    """Three drifting strands meet at the repeat. The front one sets into glass."""
    f.mat = 'obsidian'
    for b, x in [(a, 14), (f, 12)]:
        for j in (-1, 0, 1):
            u = x+5*j
            pts = [(u+round(3*sin(tau*y/32)), y) for y in range(-2, h+2)]
            if part != 'mid':
                pts = [(u, 0), (u+4*j, h-1)] if part == 'foot' else [(u+4*j, 0), (u, h-1)]
            b.line(pts, LEAD if j else DUSK, 3, 6)
            b.line(pts, FILM if j == -1 else BRUISE, 4, 2)
        if part == 'mid':
            runnel(b, x+2, 7, x-3, 19, 5, 5)
        else:
            y = h-1 if part == 'foot' else 0
            b.line([(1, y), (b.w-2, y)], VEIL, 6, 3)


def hangs(p, g):
    """Lace, oil tears and a lantern gone opaque."""
    a = Relief(22, 47, 'metal')
    profile(a, 11, [(16, 3), (39, 2), (45, 10), (46, 10)], LEAD, VEIL)
    medal(a, 11, 12, 10, [DUSK, FILM, LEAD, OIL], 4, 'glass')
    a.arc((6, 5, 16, 17), 170, 300, NACRE, 8)
    runnel(a, 14, 20, 16, 28, 3, 7, 'obsidian')
    stamp(p, 'clutter-f', front=a)
    a = Relief(14, 68, 'obsidian')
    runnel(a, 6, 0, 9, 65, 6)
    stamp(p, 'hang-a', front=a)
    a = Relief(54, 52)
    for i in range(5):
        runnel(a, 5+10*i, 0, 4+10*i, 19+(i*17)%31, 4)
    for y in (0, 8):
        a.line(curve([(4, y), (30, y+29), (45, y)]), LEAD, 3, 2)
    stamp(p, 'hang-b', a)
    a = Relief(36, 62)
    runnel(a, 12, 0, 18, 29, 5)
    runnel(a, 24, 0, 18, 29, 5)
    medal(a, 18, 41, 14, [DUSK, FILM, BRUISE, OIL], 4)
    a.arc((9, 32, 27, 51), 185, 273, g, 8)
    runnel(a, 19, 52, 18, 60, 4, 7)
    stamp(p, 'hang-d', a)


class Impressions(pack.Pack):
    """Take moulds straight from the earlier drawings, before palette fitting.
    Old emitters leave depressions. Only the new stratum can light them again.
    """

    def __init__(self):
        """Keep each earlier work's material fields and masks until the dip."""
        super().__init__()
        self.moulds = {}

    def stamp(self, name, **layers):
        """Catch the uncompressed height so the melting distorts the normals too."""
        self.moulds[name] = layers

    def dip(self, p, old, name, seed):
        """Pull the lower part of a wall picture out into rivulets."""
        m = self.moulds[old]
        h, w = m['wall_mask'].shape
        y, x = np.mgrid[:h, :w]
        t = y/h
        rng = np.random.default_rng(seed)
        phase = rng.uniform(0, tau)
        i = np.rint(x+np.sin(y*.17+phase)*1.8*t+np.sin(y*.067)*t*4).astype(int)
        u = np.interp(np.arange(w), np.arange(0, w, 5), rng.random((w+4)//5))
        j = np.rint(y-t**1.6*(u**3*h*.21+4*np.sin(.178*x+phase)) + 2*t).astype(int)
        valid = (i >= 0) & (i < w) & (j < h) & (j >= 0)
        ij = (np.clip(j, 0, h-1), np.clip(i, 0, w-1))
        mask = m['wall_mask'][ij] & valid
        z = m['wall_height'][ij]
        tone = clip((m['wall'][ij].mean(axis=-1)**.83-.068)*1.78)
        crest = clip((np.abs(z-np.roll(z, 1, axis=0))-1)*.7)
        glint = blend(BRUISE, FILM, .5+.5*np.sin(.08*x+.13*y+phase))
        c = blend(blend(OIL, VEIL, tone), glint, .50*crest)
        c = blend(c, NACRE, .36*crest*tone)
        p.stamp(name, wall=c, wall_height=z*.79, wall_mask=mask)


def remnants(p, g):
    """Salvage useful stores without altering their material, fuse or fill."""
    b = Impressions()
    provisions(b, DUSK, VEIL, PEARL, LEAD, FILM, 7)
    for name, layers in b.moulds.items():
        for key in ('wall', 'albedo'):
            if name != 'tablet' and key in layers:
                tone = layers[key].mean(axis=-1)
                layers[key] = blend(OIL, NACRE, clip(tone*1.31))
        p.stamp(name, **layers)
    placard(p, 'decor-a', 'HUSH', INK, LEAD, NACRE)
    a = Relief(38, 23)
    eyelid(a, 19, 11, 18, g)
    runnel(a, 25, 15, 23, 22, 2, 7)
    stamp(p, 'decor-g', a)
    # Use the same drawing routines that made each earlier stratum.
    art1.overhead(b)
    art1.on_the_wall(b)
    art1.machinery(b)
    b.dip(p, 'hang-c', 'hang-c', 735)
    b.dip(p, 'decor-c', 'decor-c', 766)
    b.dip(p, 'decor-k', 'decor-l', 734)
    b.dip(p, 'feature-a', 'feature-a', 729)
    art2.traces(b, art2.Gills(b))
    b.dip(p, 'decor-g', 'decor-b', 722)
    b.dip(p, 'decor-d', 'decor-d', 767)
    art3.traces(b, LEAD)
    art3.hangs(b, LEAD)
    art3.features(b)
    b.dip(p, 'decor-e', 'decor-e', 725)
    b.dip(p, 'hang-b', 'decor-f', 744)
    b.dip(p, 'feature-b', 'feature-b', 707)
    art4.traces(b, LEAD)
    b.dip(p, 'decor-c', 'decor-j', 761)
    art5.traces(b, LEAD)
    b.dip(p, 'decor-g', 'decor-h', 732)
    art6.traces(b, LEAD)
    art6.features(b)
    b.dip(p, 'decor-b', 'decor-i', 713)
    b.dip(p, 'decor-l', 'decor-k', 726)
    b.dip(p, 'feature-c', 'feature-c', 765)


def threshold(p, g):
    """Eyelids in a lintel. Its mouth opens into the unlit field beyond."""
    a = Relief(232, 198)
    a.poly([(27, 192), (42, 114), (25, 67), (54, 32), (104, 9), (148, 20),
            (194, 44), (206, 105), (184, 137), (207, 196)], OIL, 2)
    for x, s in centres(232):
        for i in range(5):
            path = [(x+s*(7+12*i), 196), (x+s*(101-14*i), 103),
                    (x-s*(51-29*i), 41-i*4), (116, 3+7*i)]
            twig(a, path, 11, (DUSK, LEAD, [BRUISE, FILM, DUSK][i%3]), 3, 2)
        for j in range(7):
            u = x+s*(30+j*7)
            v = 135+round(28*sin(j+.4*s))
            runnel(a, u, 76+j*4, u+s*5, v, 6, 5)
        # Cheeks and eyebrows share the same flowing mineral fold.
        twig(a, [(x+s*19, 61), (x+s*66, 48), (x+s*82, 126), (116, 128)],
             13, (LEAD, DUSK, BRUISE), 6, 1)
        twig(a, [(116, 98), (x+s*98, 45), (x+s*51, 62), (x+s*25, 20)],
             8, (LEAD, FILM, VEIL), 7)
        eyelid(a, x+74*s, 77, 27, g, 9)
        runnel(a, x+68*s, 84, x+75*s, 114+(s+1)*8, 4, 11)
        for j in range(3):
            path = [(x+s*(65+j*7), 197), (x+s*(68+j*8), 149),
                    (x+s*(80+j*6), 124), (116, 118+4*j)]
            a.line(curve(path), (LEAD, BRUISE, VEIL)[j], 12, 3)
    for j in range(4):
        a.arc((93+j*4, 18+j*3, 139-j*4, 69-j*3), 183, 345, [LEAD, FILM, BRUISE, VEIL][j], 8, 2)
    a.line([(116, 37), (116, 102)], LEAD, 8, 3)
    lozenge(a, 116, 105, 8, 13, DUSK, 10)
    lozenge(a, 116, 105, 2, 8, VEIL, 11)
    opening = curve([(88, 197), (87, 136), (116, 128)])
    opening += curve([(116, 128), (142, 141), (143, 197)])
    a.poly(opening, None)
    a.line(opening, FILM, 13, 2)
    for x in (95, 106, 124, 130):
        runnel(a, x, 135-abs(114-x)//3, x-2, 146+x%17, 3, 14)
    stamp(p, 'landmark-a', a)


def main():
    """Minimum diffuse colour is fixed, so darkness comes from light and exposure."""
    p = pack.Pack(ambient=(.025, .032, .057), exposure=1.60, grade=(.97, .98, 1.03))
    g = p.glow((.55, .69, .83), (.14, .2, .23))
    materials(p)
    distant(p)
    hearth(p)
    fittings(p)
    openings(p)
    sections(p, columns)
    hangs(p, g)
    remnants(p, g)
    threshold(p, g)
    door(p, 7)
    save(p, 7)


if __name__ == '__main__':
    main()
