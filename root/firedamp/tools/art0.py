#!/usr/bin/env python3
"""The sinking sun. Run python3 tools/art0.py to make data/0.look.

Centre the opening view on far_x=96, far_y=0. Travel down to far_y=148.
The dead sun is at (256,347) in the vista. Leave the wall open. The 7 by 12
'chain' repeats vertically on the wall so it never stops Wick or the fire.
End a run on the top edge of each letter, centred on the pin given below.

Each stamp is all metal and coal, zero elsewhere. To illuminate the whole
sign replace just the COAL cells of each stamp with COKE, FLAME_COL(i,3).
Do this directly for cryolite too. For a gradual start use the local points
below, lighting the vents first. The first pair is the centre of the open
mouth. M has two vents. HANG gives (screen x, screen y, local chain x),
left to right. Fire colours agree with cell.h, starting at carbon.
The host proof shows 44 steps on a fresh casting. Copper conducts through
the I, magnesium softens the A and coke burns away. Restore the cast and
relight between cycles if the title is left running.
"""
import os
from math import sin, cos, tau
from pathlib import Path

for lib in ('OPENBLAS', 'OMP', 'MKL'):
    os.environ[lib+'_NUM_THREADS'] = '1'

import pack
import numpy as np
from PIL import Image, ImageDraw

from paint import (INK, SOOT, IRON, SILVER, BRASS, GOLD, BONE, Relief, Panorama,
                   bedrock, courses, plating, mineral, planks, scree, fleece,
                   blend, rgb, noise, spoke, curve, stamp)

HANG = [(7, 49, 10), (45, 51, 13), (79, 47, 9), (119, 45, 9),
        (155, 42, 9), (195, 45, 14), (237, 49, 18), (279, 50, 9)]
LIGHT = {
    'f': [(23, 1), (9, 6), (9, 28), (22, 28), (9, 53)],
    'i': [(21, 1), (14, 6), (14, 26), (14, 49)],
    'r': [(18, 1), (9, 6), (28, 17), (9, 29), (9, 52), (27, 51)],
    'e': [(22, 1), (9, 6), (9, 27), (21, 27), (9, 50), (24, 50)],
    'd': [(18, 1), (9, 6), (29, 29), (9, 29), (9, 53), (20, 53)],
    'a': [(19, 1), (12, 23), (25, 23), (18, 39), (7, 54), (30, 54)],
    'm': [(6, 1), (31, 1), (6, 28), (19, 30), (31, 28), (6, 52), (31, 52)],
    'p': [(19, 1), (9, 6), (28, 17), (9, 31), (20, 31), (9, 54)],
}
# Full-size engineering drawings. The feet flare past the stem, the ends of
# the arms turn down, the bowl of P falls lower than that of R. Last in each
# entry are the open counters. All coordinates are inclusive.
LETTERS = {
    'f': (34, 60, [(0, 0), (33, 0), (33, 16), (29, 16), (24, 11), (15, 11),
                   (15, 23), (28, 23), (28, 34), (15, 34), (15, 51), (20, 55),
                   (20, 59), (0, 59), (0, 55), (3, 51), (3, 9), (0, 6)], []),
    'i': (30, 55, [(0, 0), (29, 0), (29, 5), (21, 10), (21, 44), (29, 49),
                   (29, 54), (0, 54), (0, 49), (8, 44), (8, 10), (0, 5)], []),
    'r': (36, 59, [(0, 0), (24, 0), (30, 3), (34, 9), (34, 23), (31, 29),
                   (25, 32), (33, 50), (35, 52), (35, 58), (23, 58), (15, 36),
                   (14, 36), (14, 51), (17, 55), (17, 58), (0, 58), (0, 54),
                   (3, 50), (3, 9), (0, 6)],
          [[(15, 11), (20, 11), (23, 14), (23, 20), (20, 23), (15, 23)]]),
    'e': (32, 57, [(0, 0), (31, 0), (31, 15), (27, 15), (23, 11), (15, 11),
                   (15, 22), (26, 22), (26, 32), (15, 32), (15, 45), (23, 45),
                   (28, 40), (31, 40), (31, 56), (0, 56), (0, 52), (3, 48),
                   (3, 8), (0, 5)], []),
    'd': (36, 60, [(0, 0), (22, 0), (29, 3), (34, 10), (35, 17), (35, 42),
                   (34, 49), (29, 56), (22, 59), (0, 59), (0, 54), (3, 51),
                   (3, 8), (0, 5)],
          [[(15, 11), (19, 11), (23, 15), (23, 44), (19, 48), (15, 48)]]),
    'a': (38, 61, [(12, 0), (25, 0), (35, 52), (37, 55), (37, 60), (22, 60),
                   (22, 56), (25, 52), (24, 45), (13, 45), (12, 52), (15, 56),
                   (15, 60), (0, 60), (0, 55), (2, 52)],
          [[(18, 13), (19, 13), (22, 33), (15, 33)]]),
    'm': (38, 58, [(0, 0), (12, 0), (18, 22), (19, 22), (25, 0), (37, 0),
                   (37, 6), (36, 9), (36, 50), (37, 53), (37, 57), (24, 57),
                   (24, 53), (26, 49), (26, 24), (21, 41), (16, 41), (11, 24),
                   (11, 49), (13, 53), (13, 57), (0, 57), (0, 53), (1, 50),
                   (1, 9), (0, 6)], []),
    'p': (34, 60, [(0, 0), (24, 0), (30, 4), (33, 10), (33, 26), (30, 32),
                   (23, 37), (15, 37), (15, 51), (20, 55), (20, 59), (0, 59),
                   (0, 55), (3, 51), (3, 9), (0, 6)],
          [[(15, 11), (20, 11), (22, 14), (22, 23), (20, 26), (15, 26)]]),
}


def materials(p):
    """Blue slate, weathered voussoirs and iron cladding for the shaft walls."""
    p.texture('rock', *bedrock(34, '4e4b5e', '998379', 10, 18, pitch=-3))
    p.texture('hardrock', *bedrock(7, '464961', '839097', 11, 8, hard=True))
    p.texture('dirt', *scree(73, '724741', 'b16b4a', 'cd9572'))
    p.texture('brick', *courses(2, '675556', 'b17b62'))
    p.texture('wood', *planks(53, '83523b', 'd08950'))
    p.texture('ore', *mineral(50, INK, '665b65', 'a48871'))
    p.texture('metal', *plating(131, '514751', '99969b', 'daa55f'))
    p.texture('growth', *fleece(755, '46415a', '6b6750', 'd99e58'))
    p.texture('clear', *mineral(102, '64839f', 'a8c1c7', 'ffebb4', glass=True))
    p.texture('other', *planks(29, '655055', 'bb7958', rails=True))
    p.texture('wall', *bedrock(514, '404255', '656173', 7, 8, wall=True, pitch=2))
    p.texture('wall2', *bedrock(63, INK, '685c64', 7, 16, wall=True, pitch=-2))
    p.texture('wall3', *courses(434, '473f49', '85655a', wall=True))
    p.texture('wall4', *planks(27, '544049', '795547', upright=True, wall=True))
    p.texture('wall5', *plating(50, INK, '76666a', BRASS, wall=True))
    p.texture('wall6', *courses(49, '4a4c62', '797a8b', wall=True, glazed=True))


def chain(p):
    """Forge the wide link facing us and a narrow link through it edge on."""
    a = Relief(7, 12)
    for j in (-12, 0):
        a.oval((2, j+7, 4, j+14), IRON, 3)
        a.line([(2, j+9), (2, j+12)], SILVER, 4)
        a.line([(4, j+9), (4, j+12)], INK, 2)
    a.arc((0, 1, 6, 10), 0, 360, '756364', 4, 2)
    a.arc((0, 1, 6, 10), 148, 290, 'cd9462', 5)
    a.arc((1, 2, 5, 9), 6, 113, SILVER, 5)
    a.line([(3, 0), (3, 3)], 'b6957e', 5)
    a.line([(3, 9), (3, 11)], SOOT, 3)
    stamp(p, 'chain', back=a)


def vessel(p, c, pin, piping):
    """Excavate the channel in from the outside and also from the counters.
    The outward edges are bevelled iron. Only the mouths break through that
    lip. Rising flames can leave there without cutting through a walking edge.
    """
    w, h, perimeter, eyes = LETTERS[c]
    pad = 5
    mask = Image.new('L', (w+2*pad, h+2*pad))
    d = ImageDraw.Draw(mask)
    for i, pts in enumerate([perimeter]+eyes):
        d.polygon([(x+pad, y+pad) for x, y in pts], 255 if i == 0 else 0)
    y, x = np.mgrid[:h, :w]
    # A square chisel pinches off the diagonal corners of the bowls of D
    # and P. Measure Euclidean clearance from the punched edges instead.
    punched = np.asarray(mask) > 0
    depth = np.full((h, w), pad*pad)
    for j in range(-pad, pad+1):
        for i in range(-pad, pad+1):
            outside = ~punched[pad+j:pad+j+h, pad+i:pad+i+w]
            depth[outside] = np.minimum(depth[outside], i*i+j*j)
    solid, lip, web = depth > 0, depth > 2, depth > 6
    bed = depth > 16
    if c in 'amr':
        bed |= (depth > 10) & (y > 6) & (y < h-6)
    if c in 'dp':
        bed |= (depth > 13) & (x > 15)
    mouths = [u for u, v in LIGHT[c] if v == 1]
    for u in mouths:
        bed = bed | ((abs(x-u) <= 4) & (y < 6) & solid)
    for u, v in LIGHT[c]:
        if not bed[v, u]:
            raise ValueError(f'letter-{c} has no coal at ignition point {(u, v)}')
    mat = np.where(solid, np.where(bed, pack.MATERIALS['coal'], pack.MATERIALS['metal']), -1)
    rng = np.random.default_rng(ord(c))
    scale = rng.random((h, w))
    # Keep hammered facets broad. The raised brass line and the contrasting
    # inner keyline must do the work of reading when the iron is cold.
    bright = (np.diff(depth, axis=0, prepend=0) > 0) | (np.diff(depth, axis=1, prepend=0) > 0)
    face = blend('403d49', 'b6bbcb', scale*.23+.64*bright)
    face = blend(face, 'eac7a0', lip)
    face = blend(face, blend('403c50', '65536a', scale), web)
    face = blend(face, blend('424052', '6f5961', scale**4), bed)
    height = np.where(solid, 3.1+lip*1.8-web*.9, 0)
    height = np.where(bed, 1.7+.9*scale, height)
    # A few joints in the rolled edge, and one pin for the chain. On M
    # the chain runs to a short yoke between its two shoulders.
    for j in (10, h//2-2, h-10):
        seam = (y == j) & ~bed & solid
        face[seam] = rgb('78534a')
        height[seam] -= .65
        face[(y == j+1) & lip & ~bed] = rgb('ffcb7f')
    back = Relief(w, h)
    if c == 'm':
        back.line([(8, 0), (29, 0)], SILVER, 3, 3)
        back.line([(10, 1), (18, 8), (27, 1)], BRASS, 3, 2)
        back.boss(pin, 2, 1, GOLD)
    else:
        # A shallow dark rivet socket, restricted to the uncut metal.
        for dist, tone in [(2.4, INK), (1.6, BRASS), (.6, BONE)]:
            nail = (np.hypot(x-pin, y-1) < dist) & solid & ~bed
            face[nail] = rgb(tone)
            height[nail] = 6-dist
    # The outer brass piping holds the faintest trace of yesterday's heat.
    brass, silver, tarnished, rivet = piping
    line = lip & ~web & ~bed
    studs = np.where(line, np.where(bright, brass, tarnished), 0)
    studs[line & (np.sin((x+y)/4) > .78)] = silver
    # Interrupted expansion joints and bright round rivet heads.
    for j in (10, h//2-2, h-10):
        studs[j, :] = 0
        for u in range(1, w-1):
            if line[j, u] and not line[j, u-1]:
                studs[j, u] = rivet
                studs[j+1, u] = 0
    studs[(y == 1) & (x == pin) & ~bed & solid] = rivet
    # Pairs of large square-headed fasteners hold the flares to the ribs.
    for j, u in [(2, 3), (2, w-4), (h-3, 3), (h-3, w-4)]:
        if not solid[j, u] or bed[j, u]:
            continue
        boss = (abs(x-u)+abs(y-j) <= 2) & solid & ~bed
        studs[boss] = 0
        face[boss] = rgb(INK)
        height[boss] = 2
        studs[j, u] = rivet
        studs[j-1, u] = brass
    metal, z, m, _ = back.cast()
    p.stamp('letter-'+c, face, height, mat, wall=metal if c == 'm' else None,
            wall_height=z, wall_mask=m > 0, glows=studs, strength=.38)


EXPOSURE, GRADE = 1.38, (1.035, .99, .98)

# x, sill, apparent radius of each abandoned firebox. Perspective closes
# about the shaft. Each hearth is a little further away than the one above.
HEARTHS = [(174, 157, 14), (339, 197, 12), (197, 231, 10), (315, 261, 9),
           (210, 288, 8), (300, 310, 7), (221, 329, 6)]


def furnace(v, i, j, r, lit):
    """Build up a corbelled firebox, a little sun struck over the arch."""
    left, right = i-2*r, i+2*r
    v.box(left, j-r, right, j)
    v.poly([(left-2, j-r), (i-r, j-2*r), (i+r, j-2*r), (right+2, j-r)])
    v.box(i-r+2, j-2*r-4, i+r-2, j-r)
    v.box(i-r, j-2*r-5, i+r, j-2*r-4)
    v.wash((33, 26, 39))
    v.box(left, j-r, left+3, j-1)
    v.box(right-3, j-r, right, j-1)
    v.line([(left-2, j-r), (i-r, j-2*r), (i+r, j-2*r), (right+2, j-r)])
    v.line([(left-3, j-r), (i-r, j-r)])
    v.line([(i+r, j-r), (right+3, j-r)])
    v.ring(i, j-r//2, r, 2)
    v.ring(i, j-2*r, r//3)
    v.wash((162, 91, 53) if lit else (80, 72, 89))
    v.oval(i-r+2, j-int(1.5*r)+2, i+r-2, j+r//2-2)
    v.box(i-r+2, j-r//2, i+r-2, j)
    v.box(left, j, right, j+r)
    v.wash((19, 19, 30))
    for u in (i-r-1, i+r+1):
        v.box(u-1, j-r//2, u+1, j-1)
    v.box(left-2, j, right+2, j+1)
    v.wash((165, 87, 47) if lit else (57, 54, 72))
    if lit:
        far = r/HEARTHS[0][2]
        v.sky += v.haze(i, j-2, 41*far, 19*far)[..., None]*(104, 41, 5)
        v.sky += v.haze(i, j-4, 12*far, 9*far)[..., None]*(87, 62, 17)
        for u in range(i-r+4, i+r-3, 3):
            v.spark(u, j-2-round(1.1*sin(u*3)), (143, 110, 41), 6, 1.3)
        v.spark(i, j-2*r, (163, 94, 21), 5)


def winding(v, x, y, r, depth):
    """Headgear in silhouette over a gallery, shrinking towards the centre."""
    for k in range(8):
        v.line([(x, y), spoke(x, y, k*tau/8, r)])
    v.ring(x, y, r, max(1, r//6))
    v.ring(x, y, r-3)
    for s in (-1, 1):
        v.line([(x, y), (x+s*(r+6), y+depth)], 3)
        v.line([(x+s*r, y), (x+s*r, y+depth+38)])
    for j in (6, 16, 26):
        if j < depth:
            v.line([(x-j//2, y+j), (x+j//2, y+j), (x-j//2-5, y+j+10)])


def rimrock(v, side, width, height, seed, colour):
    """A fractured wall, drawn up both banks of the vertical seam."""
    profile = []
    rng = np.random.default_rng(seed)
    for j in range(0, 385, 6):
        u = width+int(13*sin(j/29)+5*sin(j/8)+rng.uniform(-6, 6))
        u += round(height*j/384)
        profile.append((side*u, j))
    v.poly([(0, 0)]+profile+[(0, 384)])
    v.wash(colour)


def colonnade(v, level, quarries, lit):
    """Lay each narrowing gallery on a broken shelf of rock. A second range
    of much finer trestles crosses the haze on the other side of the well.
    """
    x, y, r = HEARTHS[level]
    s = 1 if x < 256 else -1
    reach = x+s*(2*r+5)
    outer = x-s*5*r
    pts = [(outer, y), (reach, y), (reach-3*s, y+5)]
    for k in range(4, 7*r, 3):
        pts.append((reach-k*s, y+int(6+.32*k+quarries.uniform(-3, 4))))
    v.poly(pts+[(outer, y+2*r)])
    v.box(min(outer, reach), y, max(outer, reach), y+3)
    v.wash((23, 22, 34))
    for j in range(8):
        u = reach-(5+4*j)*s
        v.line([(u, y+4), (u, y+quarries.integers(6, 13+j))])
    v.wash((22, 21, 32))
    # Seven different silhouettes in the areas outside the fireboxes.
    if level == 0:
        winding(v, x-43, y-28, 11, 28)
        v.line(curve([(x-43, y-39), (x-12, y-18), (x+38, y-42)]))
        v.line([(x+37, y-42), (x+37, y+5)], 2)
        for k in (8, 14):
            v.line([(x+2*r, y-k), (x+38, y-k), (x+38, y-k-7)])
    elif level == 1:
        for k in range(14):
            u = x+18+int(quarries.integers(32))
            start = y-int(quarries.integers(38, 74))
            v.line(curve([(u, start), (u-21, start+36), (u+24, y-13), (u-5, y)]), 2+k%4)
            v.oval(u-6, start-2, u+5, start+5)
        for k in range(7):
            u = x-2*r-2-5*k
            depth = y+int(quarries.integers(10, 29))
            v.line(curve([(u, y+2), (u+5, y+14), (u-6, depth)]))
    elif level == 2:
        for k in range(7):
            u = x-24-14*k
            v.ring(u, y-14, 7, 2)
            v.box(u-8, y-14, u-6, y)
        v.box(x-128, y-26, x-21, y-22)
    elif level == 3:
        for k in range(16):
            u = x+14+int(quarries.integers(37))
            v.poly([(u-5, y), (u, y-quarries.integers(11, 43)), (u+2, y)])
    elif level == 4:
        for k in range(6):
            u = x-17-k*6
            v.box(u-2, y-int(quarries.integers(14, 33)), u+1, y)
        winding(v, x-26, y-9, 9, 9)
    elif level == 5:
        for k in range(15):
            u = x-21+3*k
            h = round(22+9*cos(k*.84))
            v.line([(u, y-h), (u, y)], 2)
            v.poly([(u-1, y-h), (u, y-h-6), (u+1, y-h)])
    else:
        for k in range(12):
            u = x-16-int(quarries.integers(34))
            v.line(curve([(u, y), (u+7, y-5), (u-4, y-13)]), 2)
    v.wash((29, 24, 36))
    furnace(v, x, y, r, lit)


def shaft(p, lit=(0,)):
    """A vertical cross section, seen past the ropes. Blue light falls through
    a breach in the roof, the last fire colours the dust under the first rail,
    then colder, closer bands of masonry close in on the extinguished sun.
    """
    rng = np.random.default_rng(879)
    y, x = np.mgrid[:384, :512]
    fume = noise(62, 7, 9, 5, x, y, (512, 384))
    v = Panorama(np.zeros((384, 512, 3))+(23, 23, 37))
    v.sky += (v.haze(265, 11, 130, 88)*(1+.14*fume))[..., None]*(47, 70, 84)
    v.sky += v.haze(260, -4, 44, 34)[..., None]*(79, 78, 72)
    for j, k in [(215, 3), (219, 6), (248, 18), (272, 7), (301, 2)]:
        ray = np.exp(-((x+y*.24-j)/k)**2-y/60)
        v.sky += ray[..., None]*(31, 39, 40)
    for i, j, w, h, light in [(174, 140, 88, 43, (153, 74, 29)), (335, 157, 84, 32, (48, 57, 57)),
                               (266, 203, 105, 35, (33, 73, 71)), (296, 248, 73, 27, (44, 56, 92)),
                               (190, 270, 55, 24, (65, 31, 31)), (293, 298, 59, 22, (63, 44, 69))]:
        v.sky += (v.haze(i, j, w, h)*(1+.23*fume))[..., None]*light
    # The sun is a hole in a thin alloy of light. Do not fill the centre.
    radius = np.hypot(x-256, y-347)
    angle = np.arctan2(y-347, x-256)
    light = .9+.13*np.cos(angle*42)+.16*fume
    v.sky += (light*np.exp(-np.maximum(0, radius-22)/22))[..., None]*(80, 61, 57)
    v.sky += (np.exp(-((radius-22.4)/1.4)**2)*light)[..., None]*(136, 101, 55)
    v.oval(235, 326, 277, 368)
    v.wash((21, 20, 34))
    # Far bank. Old viaducts cross the shaft through successively denser smoke.
    for _, j, r in HEARTHS:
        y0 = j-2*r+7
        u0 = 256-7*r
        for u in range(u0, 256+7*r, r+4):
            v.box(u, y0, u+1, y0+22)
            v.line([(u, y0), (u+r+4, y0+12), (u+r+4, y0), (u, y0+12)])
            if rng.random() < .5:
                v.box(u, y0-4, u+r, y0)
        v.box(u0, y0, 256+7*r, y0+1)
        v.line(curve([(u0, y0-11), (256, y0+9), (256+7*r, y0-11)]))
        v.wash((32, 28, 43), .42)
        for n in range(5):
            u = 256+int(rng.integers(-5*r, 5*r))
            v.box(u, y0-int(rng.integers(9, 18)), u+1, y0+12)
        v.wash((40, 31, 46), .35)
    for s in (1, -1):
        rimrock(v, s, 97, 105, 849+s, (43, 37, 53))
    # Pairs of lift ropes reaching into the distance.
    for i, j in [(164, 151), (222, 230), (279, 314), (316, 258), (379, 198)]:
        for dx in (0, 3):
            v.line([(i+dx, -1), (i+dx, j)])
        v.wash((31, 25, 43), .49)
    for k in range(7):
        colonnade(v, k, rng, k in lit)
    # Rows of descending steps, railings, hanging roots and backlit droplets.
    for k in range(6):
        i, j, r = HEARTHS[k]
        u, w, _ = HEARTHS[k+1]
        s = 1 if u > i else -1
        a, b = i+s*(2*r+3), u-s*(2*r+2)
        for n in range(0, abs(b-a), 3):
            t = n/abs(b-a)
            h = round(j+(w-j)*t)
            q = a+n*s
            v.line([(q, h), (q+3*s, h)], 2)
            if n%12 == 0:
                v.line([(q, h-6), (q, h+4)])
        v.line([(a, j-6), (b, w-6)])
        v.wash((24, 22, 34), .83)
    for s in (-1, 1):
        rimrock(v, s, 67, 119, 456+s, (21, 20, 32))
        rimrock(v, s, 45, 113, 659+s, (26, 23, 34))
    # Scarred masonry and iron straps on the near piers. Their inner edges
    # are just picked out in the light from the centre of the well.
    for s in (-1, 1):
        for i, j, length in [(59, 59, 160), (102, 195, 109), (146, 292, 93)]:
            u = s*i
            v.line([(u, j), (u, j+length)], 12)
            v.line([(u+s*8, j+5), (u+s*8, j+length)], 3)
            v.wash((20, 19, 30))
            v.line([(u+s*5, j), (u+s*5, j+length)])
            v.line([(u+s*9, j+7), (u+s*9, j+length)])
            for k in range(j+6, j+length, 17):
                v.line([(u-s*7, k), (u+s*7, k)])
                v.line([(u-s*7, k+3), (u+s*7, k+3)])
            v.wash((41, 36, 48))
        for i, j, end in [(111, 172, 215), (148, 246, 295), (181, 321, 383)]:
            u = s*i
            v.line([(u, j), (u, end)], 2)
            v.line([(u-s*9, j), (u-s*9, end+3)])
            for k in range(j+1, end-2, 5):
                v.line([(u, k), (u-s*9, k+1)])
        v.wash((18, 19, 29))
    # Upper works. Leave clear air behind each hanging letter.
    for k in range(0, 512, 5):
        aperture = np.exp(-((k-264)/83)**2)
        h = round((1-aperture)*(24+fume[0, k]*17)-9)
        if h > 0:
            v.poly([(k-3, 0), (k+7, 0), (k+1, h+int(rng.integers(8))), (k-3, h)])
    for i in (121, 387):
        winding(v, i, 7, 16, 40)
    for i, u, h in [(48, 222, 60), (292, 438, 49), (370, 574, 20)]:
        v.line(curve([(i, 0), ((i+u)//2, h), (u, -5)]), 2)
        v.line(curve([(i, 3), ((i+u)//2, h+6), (u, -2)]))
    v.wash((20, 19, 32))
    # Shattered posts at the mouth of the lowest gallery cut into the corona.
    for i in range(0, 512, 4):
        h = round(370+12*np.cos((i-256)*tau/170)+fume[-1, i]*8)
        v.box(i, h, i+4, 384)
    for i, j in [(204, 356), (226, 337), (285, 350), (308, 328)]:
        v.line([(i, j), (i+3, 383)], 3)
    v.line(curve([(227, 338), (258, 391), (309, 328)]))
    v.wash((17, 18, 29))
    for _ in range(126):
        i = int(rng.normal(179, 62)) % 512
        j = int(rng.uniform(60, 181))
        v.spark(i, j, (86, 37, 9), 2, .44)
    for _ in range(112):
        i = int(rng.normal(262, 53)) % 512
        j = int(rng.uniform(202, 372))
        if radius[j, i] > 24:
            v.spark(i, j, (47, 47, 64), 2, .31)
    p.vista = v.finish(p)
    return v.sky


def glows(p):
    """What each hearth but the first adds to the picture once it burns again, and
    at last the sun and the morning over the shaft: (name, light) for plates that
    are added on top. The first six are centred four cells above their sill."""
    def light(shown):
        """The game adds up colours of the screen: undo its curve on what is added."""
        shown = np.clip(shown/255, 0, .997)
        return -np.log1p(-shown**2)/(p.exposure*np.asarray(p.grade))

    cold = shaft(p)
    for k, (i, j, r) in enumerate(HEARTHS):
        w, h = round(6.6*r), round(3*r)
        if k:
            box = np.s_[j-4-h:j-4+h, i-w:i+w]
            yield f'glow-{k+1}', light((shaft(p, (0, k))-cold)[box])
    y, x = np.mgrid[-60:60, -90:90]
    far, angle = np.hypot(x, y), np.arctan2(y, x)
    beams = .8+.2*np.cos(angle*18)
    sun = np.exp(-(far/19)**6)[..., None]*(230, 190, 120)+(beams*np.exp(-np.maximum(0, far-20)/21))[..., None]*(120, 74, 28)
    yield 'glow-sun', light(sun*np.clip(1.5-far/60, 0, 1)[..., None])
    y, x = np.mgrid[:128, :320]
    sky = np.exp(-((x-169)/120)**2-(y/62)**2)[..., None]*(120, 84, 22)
    for i, w in [(119, 4), (147, 9), (172, 22), (203, 8), (231, 3)]:
        sky += np.exp(-((x+y*.24-i)/w)**2-y/52)[..., None]*(90, 66, 24)
    yield 'glow-sky', light(sky*np.clip((127-y)/40, 0, 1)[..., None])


def main():
    """Fit all eight casts, rough stone and the iron links into one relief palette."""
    p = pack.Pack(ambient=(.31, .34, .45), exposure=EXPOSURE, grade=GRADE)
    materials(p)
    shaft(p)
    piping = [p.glow(rgb(c), shine, solid=True) for c, shine in [
        ('ffc580', (.51, .33, .21)), ('ffe2aa', (.43, .33, .22)),
        ('ad744f', (.26, .16, .12)), ('fff1c0', (.84, .57, .30))]]
    for c, (_, _, pin) in zip('firedamp', HANG, strict=True):
        vessel(p, c, pin, piping)
    chain(p)
    target = Path(__file__).resolve().parents[1] / 'data' / '0.look'
    print(target, p.write(target), 'bytes,', len(p.stamps), 'stamps')


if __name__ == '__main__':
    main()
