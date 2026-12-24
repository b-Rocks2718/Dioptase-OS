#!/usr/bin/env python3
"""Rootwell. Velvet, sap, silk and the luminous spores on the old bark."""
from paint import curve
import numpy as np
from figpaint_a import (Studio, INK, BARK, WOOD, WHEAT, CREAM,
                        COPPER, GOLD, RUST)

FIR, JADE, PEAT, SAP, MOSS = '35605a', '458579', '798046', 'a3bd52', '749c52'
POOL, ICE, LACE, SILK = '60c3ae', 'b5e6c8', 'ffedca', 'dbc8ae'
PLUM, RUSSET, ROSE, PEACH = '663d57', 'a74956', 'ed7792', 'ffb497'
TEAL, PINK, POLLEN, PEARL = '!62ffd6', '!ff6992', '!ffa961', '!ffefae'


def ocellus(a, x, y, r, c, z=2):
    """A crescent against a blind dark centre, circled by a line of spores."""
    a.dot(x, y, r, PLUM, z)
    a.dot(x, y, r-2, WHEAT, z+.5)
    a.dot(x, y, r-3, INK, z+.7)
    a.arc((x-r+1, y-r+1, x+r-1, y+r-1), 198, 515, c, z+1, max(2, r//7))
    if r > 8:
        a.arc((x-r+5, y-r+5, x+r-5, y+r-5), 208, 315, POOL, z+1, 2)
        a.dot(x+2, y-3, 2, c, z+2)
        a.dot(x-3, y+4, 1, ICE, z+2)


def moth(f):
    """Powdery owlet moth, with a hindwing streamer beneath the eye spot."""
    a = f.part('moth-wing', 2.5, 2)
    a.poly([(1, 9), (11, 14), (19, 19), (16, 29), (12, 24), (6, 22), (1, 17)], PLUM)
    a.poly([(4, 13), (17, 19), (15, 26), (9, 20)], ROSE, 1)
    a.poly([(0, 9), (12, 2), (23, 0), (25, 11), (21, 19), (17, 17),
            (14, 20), (6, 16), (0, 13)], 'a18a88', 1)
    a.bow([(2, 11), (14, 3), (22, 3)], WHEAT, 2, 4)
    a.line([(3, 12), (11, 13), (16, 16), (20, 14)], WOOD, 2, 3)
    ocellus(a, 17, 9, 6, POLLEN)
    a.dot(8, 10, 1, LACE, 3)
    a.swell(12, 11, 15, 9, 3, -.15)
    a = f.part('moth-body', 3, 2)
    a.oval((3, 6, 9, 19), BARK)
    for y in (11, 15):
        a.box((4, y, 8, y+1), WHEAT, 1)
    a.oval((1, 3, 10, 12), SILK, 2)
    a.diamond(6, 8, 3, 5, WOOD, 3)
    for x, s in ((0, 1), (11, -1)):
        a.line([(x+4*s, 5), (x, 0)], WHEAT, 2)
        a.dot(x+2*s, 5, 1, INK, 3)
        a.dot(x+2*s, 4, 0, TEAL, 4)
    a.swell(6, 8, 6, 7, 3)


def silk(f):
    """The grub's amber mouth and pale rings survive inside the veiled cocoon."""
    a = f.part('grub-head', 3.5, 3)
    a.oval((0, 1, 14, 14), COPPER)
    a.poly([(1, 7), (4, 2), (10, 1), (14, 6), (13, 11), (3, 11)], GOLD, 1)
    a.oval((6, 3, 10, 7), INK, 2)
    a.dot(9, 4, 1, POLLEN, 2)
    a.oval((10, 8, 15, 13), PLUM, 2)
    a.line([(11, 11), (14, 10)], TEAL, 3)
    a.swell(7, 7, 8, 8, 5)
    a = f.part('grub-link', 3)
    for x in (3, 10):
        a.line([(x, 9), (x+2, 13)], WOOD, 0, 4)
    a.oval((0, 0, 15, 12), SILK)
    a.oval((4, 0, 12, 12), LACE, 1.2)
    a.bow([(5, 1), (2, 7), (5, 11)], WHEAT, .4)
    a.dot(8, 8, 1, BARK, 2)
    a.swell(7, 6, 9, 8, 4)
    a = f.part('grub-tail')
    a.poly([(0, 0), (5, 4), (11, 1), (13, 3), (13, 11), (6, 12), (1, 9)], SILK)
    a.bow([(10, 3), (5, 6), (10, 11)], LACE, 1, 3)
    a.dot(2, 3, 1, POLLEN, 1)
    a.swell(8, 7, 7, 6, 4)
    a = f.part('cocoon', 4)
    a.poly([(8, 0), (16, 0), (15, 8), (22, 17), (23, 26), (17, 35),
            (11, 37), (3, 32), (0, 23), (3, 14), (10, 7)], SILK)
    outline = a.mask()
    a.oval((4, 12, 20, 33), WHEAT, 1)
    a.oval((6, 17, 18, 30), WOOD, 1)
    for y in range(5, 45, 6):
        a.bow([(0, y), (12, y+1), (24, y-10)], LACE, 2)
    for y in (5, 10, 20, 24, 28):
        a.bow([(2, y-4), (12, y+4), (24, y+4)], SILK, 2.4)
    a.oval((10, 17, 15, 19), POLLEN, 3)
    a.trim(outline)
    a.swell(12, 22, 13, 16, 8)


def snap(f):
    """A pair of red lips inside a green pitcher with hooked ivory thorns."""
    a = f.part('snap-upper', 3.5, 2)
    a.poly([(0, 18), (1, 9), (7, 3), (16, 1), (26, 5), (33, 15), (19, 11), (4, 20)], FIR)
    a.bow([(3, 12), (13, -4), (25, 6), (30, 12)], MOSS, 1, 6)
    a.bow([(2, 17), (13, 5), (24, 8), (32, 14)], RUSSET, 2, 4)
    for x, y in ((7, 13), (14, 10), (21, 10), (28, 13)):
        a.poly([(x-2, y), (x+2, y), (x+1, y+5), (x-2, y+7)], LACE, 2)
    a.line([(1, 17), (7, 11), (13, 9), (21, 9), (31, 14)], ROSE, 3)
    a.oval((9, 3, 14, 6), PINK, 3)
    a.dot(21, 4, 1, SAP, 2)
    a.swell(16, 10, 17, 10, 6)
    a = f.part('snap-lower', 3)
    a.poly([(0, 0), (10, 4), (31, 4), (26, 13), (16, 16), (7, 14), (1, 9)], JADE)
    a.bow([(3, 4), (17, 11), (29, 6)], RUSSET, 1, 5)
    for x in (10, 17, 24):
        a.poly([(x-2, 8), (x-1, 1), (x+2, 5), (x+2, 8)], CREAM, 2)
    a.bow([(2, 5), (16, 14), (30, 6)], ROSE, 2)
    a.line([(21, 12), (25, 10)], PINK, 2, 3)
    a.swell(15, 9, 16, 8, 5)
    a = f.part('snap-stalk')
    a.oval((2, 0, 9, 11), FIR)
    a.poly([(0, 0), (8, 4), (4, 9)], MOSS, 1)
    a.line([(6, 0), (8, 10)], JADE, 1.5)
    a.swell(5, 5, 5, 7, 3)
    a = f.part('snap-root', 4)
    for x, s in ((0, 1), (37, -1)):
        a.poly([(x, 4), (x+10*s, 7), (x+19*s, 14), (x+8*s, 16)], JADE)
        a.line([(x+s*3, 7), (17, 14)], SAP, 1)
        a.poly([(x+11*s, 0), (19, 6), (19, 16), (x+11*s, 12)], MOSS, 2)
    a.oval((11, 6, 26, 17), FIR, 2)
    a.diamond(19, 11, 5, 6, MOSS, 3)
    a.dot(19, 11, 2, PINK, 3)
    a.swell(19, 12, 12, 8, 5)


def weevil(f):
    """Twin wing cases carry a little hanging garden over an unarmoured belly."""
    a = f.part('weevil-shell', 5)
    a.poly([(0, 25), (3, 12), (11, 4), (24, 0), (34, 4), (43, 14),
            (45, 25), (38, 28), (13, 29)], FIR)
    a.bow([(4, 24), (5, 5), (30, -5), (36, 23)], JADE, 1, 7)
    a.bow([(11, 26), (16, 0), (33, 6), (28, 25)], POOL, 1.3, 3)
    a.bow([(39, 26), (36, 3), (20, 3)], INK, .1, 3)
    a.bow([(1, 23), (17, 29), (43, 22)], '83bc88', 2, 3)
    for i, x in enumerate((9, 16, 23, 30)):
        a.dot(x, 19-i%2*2, 2, SAP, 2.4)
        a.dot(x, 19-i%2*2, 1, TEAL if i%2 else MOSS, 2.8)
    for x, y, r in ((8, 8, 3), (13, 6, 4), (19, 4, 3), (24, 3, 2), (12, 11, 2), (5, 13, 2)):
        a.dot(x, y, r, MOSS, 2)
        a.dot(x-1, y-1, r-2, SAP, 3)
    a.swell(21, 21, 23, 21, 10)
    a.swell(36, 18, 9, 15, 4)
    a = f.part('weevil-head', 3, 3)
    a.oval((0, 1, 13, 14), JADE)
    a.bow([(8, 7), (22, 4), (21, 15)], FIR, 1, 5)
    a.line([(16, 9), (19, 2), (22, 1)], MOSS, 2)
    a.line([(20, 13), (20, 16)], WHEAT, 2, 3)
    a.dot(8, 6, 4, INK, 2)
    a.dot(9, 6, 2, TEAL, 3)
    a.swell(7, 7, 8, 8, 5)
    a = f.part('weevil-leg', 2)
    a.line([(2, 3), (9, 2), (15, 7)], FIR, 0, 4)
    a.dot(9, 2, 2, MOSS, 1)
    a.line([(13, 6), (17, 7)], WOOD, 1)
    a = f.part('weevil-belly', 3)
    a.oval((0, 0, 39, 13), SILK)
    for i in range(6, 38, 6):
        a.line([(i, 3), (i-1, 10)], WHEAT, 1)
    a.oval((15, 5, 25, 12), ROSE, 2)
    a.oval((18, 7, 22, 10), PINK, 2)
    a.swell(20, 5, 20, 10, 5)


def puff(f):
    """Fungal night porter. The luminous underside reveals a sleepy face."""
    a = f.part('puff-cap', 4.5)
    a.poly([(0, 17), (3, 11), (11, 4), (20, 0), (31, 5), (37, 14), (39, 18),
            (33, 22), (17, 23), (3, 21)], PLUM)
    a.oval((1, 12, 39, 23), RUSSET, .5)
    for i in range(-4, 5):
        a.line([(19+4*i, 15+abs(i)//2), (20+3*i, 22-abs(i)//2)], PINK, 1)
    a.poly([(0, 17), (4, 10), (10, 5), (19, 0), (29, 3), (34, 9), (39, 17),
            (26, 15), (17, 17), (11, 15)], ROSE, 2)
    a.bow([(1, 17), (21, 13), (38, 17)], PEACH, 2.5, 3)
    for x, y, r in ((7, 12, 2), (14, 8, 3), (22, 4, 2), (26, 11, 3), (33, 12, 1)):
        a.dot(x, y, r, LACE, 2.4)
    a.swell(19, 15, 20, 15, 8)
    a = f.part('puff-stem', 4, 2)
    a.poly([(3, 0), (15, 0), (13, 6), (17, 15), (15, 22), (2, 23), (0, 17), (5, 8)], SILK)
    a.oval((5, 7, 17, 16), LACE, 1)
    a.line([(7, 10), (10, 11)], PLUM, 2)
    a.line([(14, 10), (16, 9)], PLUM, 2)
    a.dot(12, 14, 1, RUSSET, 1)
    a.bow([(1, 15), (6, 22), (15, 18)], PEACH, 1.7, 3)
    a.swell(9, 14, 10, 14, 5)
    a = f.part('puff-foot')
    a.oval((0, 0, 11, 7), PLUM)
    a.oval((3, 0, 11, 5), RUSSET, 1)
    a.swell(6, 4, 7, 5, 2)


def mantle(f, burnt):
    """A folded velvet fan. Fire eats the soft spaces between its stiff veins."""
    a = f.part('mother-burnt' if burnt else 'mother-wing', 3.5, .7, .36)
    leading = [(3, 49), (28, 38), (76, -1), (126, 1)]
    outline = curve(leading)+curve([(126, 1), (136, 0), (120, 17), (130, 38)])
    for p, q, t in [((130, 38), (119, 45), (125, 61)),
                    ((125, 61), (109, 62), (113, 79)),
                    ((113, 79), (97, 78), (96, 95)),
                    ((96, 95), (80, 92), (75, 104)),
                    ((75, 104), (58, 99), (53, 122)),
                    ((53, 122), (31, 83), (2, 60))]:
        outline += curve([p, q, t])
    a.poly(outline, PLUM)
    mask = a.mask()
    a.poly(curve([(1, 52), (50, 20), (93, 1), (137, 3)]) +
           curve([(137, 3), (113, 73), (64, 76), (47, 106)])+[(0, 61)], WOOD)
    fringe = [(43, 105), (65, 82), (104, 86), (121, 12)]
    a.bow(fringe, RUSSET, .6, 21)
    a.bow(fringe, PEACH, 1, 5)
    for x, y, t in [(55, 112, 5), (73, 98, 4), (91, 89, 5), (107, 74, 5),
                    (119, 55, 4), (125, 34, 4)]:
        a.bow([(8, 53), (x-16, y-27), (x, y+4)], PLUM, 1.6, 3)
        a.dot(x, y, t, WOOD, 1)
        a.dot(x, y, t-2, LACE, 1.5)
    a.bow([(3, 52), (35, 23), (82, 4), (131, 4)], BARK, 2, 14)
    a.bow(leading, WHEAT, 3, 6)
    a.bow([(11, 56), (29, 39), (49, 28), (111, 12)], CREAM, 1, 4)
    a.poly([(1, 48), (49, 26), (37, 45), (64, 56), (29, 67), (47, 90), (3, 71)], RUSSET, .6)
    a.bow([(13, 51), (45, 45), (53, 66), (62, 76)], PLUM, 1.4, 9)
    a.bow([(15, 48), (38, 42), (40, 51)], ROSE, 2, 3)
    # A moon crossing a pool. Break the ring where the rose band passes.
    x, y = 78, 45
    a.dot(x, y, 31, BARK, .2)
    a.dot(x, y, 28, WHEAT, .65)
    a.dot(x, y, 26, PLUM, 1)
    a.dot(x, y, 22, FIR, 1.5)
    a.dot(x-3, y-1, 18, INK, 1.8)
    a.arc((54, 21, 102, 69), 195, 496, TEAL, 2, 3)
    a.arc((60, 27, 96, 63), 345, 470, POOL, 2.1, 4)
    a.dot(69, 37, 6, ICE, 2.5)
    a.dot(68, 37, 3, PEARL, 3)
    a.dot(79, 32, 2, PINK, 3)
    a.bow([(35, 61), (48, 55), (58, 67), (70, 54)], ROSE, 2.7, 5)
    a.bow([(44, 62), (56, 67), (66, 60)], PINK, 3, 2)
    for u, v, t in [(28, 52, 3), (36, 38, 2), (43, 35, 2), (42, 74, 2),
                    (50, 80, 3), (54, 88, 2), (108, 24, 5), (117, 14, 3), (105, 34, 2)]:
        a.diamond(u, v, t+1, t, LACE, 2)
    a.trim(mask)
    # Continuous folds radiate from the shoulder. Soften around the ocellus.
    a.height += 1.3*np.cos(23*np.arctan2(a.y-52, a.x+11)) * np.minimum(
        1, ((a.x-x)**2+(a.y-y)**2)/1300)
    a.swell(63, 52, 72, 40, 6, -.24)
    a.swell(x, y, 27, 27, 3.2)
    if burnt:
        holes = [(122, 7, 10), (113, 19, 6), (127, 44, 12), (106, 60, 8),
                 (127, 79, 21), (91, 79, 6), (70, 106, 18), (54, 116, 6),
                 (45, 82, 10), (30, 88, 11), (33, 59, 6), (24, 64, 4),
                 (39, 34, 8), (63, 14, 6), (92, 6, 5), (71, 65, 8),
                 (78, 51, 4), (90, 31, 6), (114, 35, 3), (82, 85, 3)]
        for u, v, r in holes:
            a.dot(u, v, r+3, INK, .4)
            a.dot(u, v, r+2, RUST, .2)
        for u, v, r in holes:
            a.arc((u-r-2, v-r-2, u+r+2, v+r+2), u*11, u*11+160, POLLEN, .4, 2)
        for u, v, r in holes:
            a.dot(u, v, r, None)
            a.dot(u-r+1, v+1, max(1, r//3), None)
            a.dot(u+1, v-r+1, max(2, r//4), None)
        a.trim(mask)


def train_of_silk(f):
    """Long swallowtail streamers and a second, much smaller, pink eye."""
    a = f.part('mother-hind', 3, .8, .38)
    a.poly(curve([(6, 8), (46, -8), (92, 6), (99, 37)])+
           curve([(99, 37), (79, 39), (81, 57)])+
           curve([(81, 57), (59, 50), (48, 86), (62, 101)])+
           curve([(62, 101), (37, 97), (35, 71), (30, 68)])+
           [(21, 72), (12, 56), (4, 53), (0, 25)], PLUM)
    mask = a.mask()
    a.bow([(10, 11), (40, 39), (36, 87), (56, 99)], RUSSET, 1, 17)
    a.bow([(9, 16), (28, 46), (32, 85), (56, 99)], ROSE, 1.4, 5)
    a.bow([(10, 57), (41, 28), (74, 53), (95, 21)], WOOD, 1, 26)
    a.bow([(12, 66), (51, 41), (72, 63), (102, 29)], WHEAT, 2, 5)
    for x, y in ((17, 63), (44, 75), (72, 57), (90, 43)):
        a.bow([(8, 16), (x-13, y-26), (x, y)], BARK, 1.6, 3)
    ocellus(a, 46, 43, 16, PINK)
    for x, y, r in ((20, 48, 3), (28, 55, 2), (43, 65, 3), (71, 43, 4), (82, 36, 2), (48, 91, 2)):
        a.diamond(x, y, r, r+1, PEARL if y > 60 else LACE, 2)
    a.trim(mask)
    a.swell(39, 37, 45, 29, 6, .32)
    a.swell(46, 43, 18, 18, 3)


def mother(f):
    """A mantle of pale hair, dark glass eyes and a curled drinking tongue."""
    mantle(f, False)
    mantle(f, True)
    train_of_silk(f)
    a = f.part('mother-body', 4, 1.1, .37)
    a.oval((9, 34, 43, 91), BARK)
    for j in range(5):
        y, d = 46+j*9, 16-j*2
        a.oval((26-d, y-7, 26+d, y+8), PLUM, 1)
        a.bow([(27-d, y), (26, y+10), (25+d, y)], WHEAT if j%2 else ROSE, 2, 5)
        a.diamond(26, y+4, 2, 3, PINK if j in (2, 4) else CREAM, 2.7)
    for i in (-1, 1):
        a.bow([(26+i*7, 78), (26+i*3, 91), (26+i*18, 91), (26+i*16, 102)], SILK, 1)
        a.bow([(26+i*6, 89), (26+i*13, 96), (26+i*8, 101)], PEACH, 1)
    a.swell(26, 61, 18, 33, 9)
    a.oval((2, 3, 49, 55), SILK, 1)
    for j in range(3):
        for i in (-1, 1):
            x, y = 26+i*(17+j*3), 34-j*12
            a.poly([(26, y-16), (x, y-12), (x+3*i, y+7), (x-i*6, y+5),
                    (x-i*3, y+14), (26, y+22)], CREAM if j%2 else WHEAT, 1.5)
            a.bow([(26, y-2), (x-i*9, y-6), (x-i*2, y+5)], LACE, 2.5, 3)
            a.bow([(26, y-2), (x-i*9, y+6), (x-i*6, y+11)], WOOD, 1)
    a.diamond(26, 31, 10, 19, RUSSET, 2)
    a.diamond(26, 31, 6, 12, ROSE, 3)
    a.diamond(26, 29, 3, 6, PEARL, 4)
    a.swell(26, 29, 26, 30, 13)
    a = f.part('mother-feel', 2.5)
    for j in range(10):
        v = 4+j*5
        y = round(43-1.25*v+.014*v*v)
        a.bow([(v, y), (v+2, max(0, y-7)), (v+1, max(1, y-7-min(j, 6)))], WHEAT, 1, 3)
        a.line([(v, y), (v+6, min(43, y+7))], WOOD, .5, 3)
    a.bow([(3, 41), (21, 15), (36, 6), (55, 17)], CREAM, 1.5, 5)
    a.dot(54, 16, 3, PLUM, 2)
    a.dot(54, 16, 2, TEAL, 3)
    a = f.part('mother-head', 4, 2, .39)
    a.oval((4, 2, 41, 36), WOOD, .5)
    for i in (-1, 1):
        x = 23+i*13
        a.poly([(23, 7), (x+i*4, 0), (x+i*2, 10), (x+i*8, 13),
                (x+i*5, 28), (23, 34)], WHEAT, 1)
        a.oval((x-9, 8, x+9, 28), PLUM, 2)
        a.oval((x-7, 10, x+7, 26), INK, 3)
        a.arc((x-7, 11, x+7, 25), 48, 158, FIR, 3, 3)
        a.dot(x+i*2, 15, 3, TEAL, 3)
        a.dot(x-i*2, 20, 1, PEARL, 3)
        a.swell(x, 18, 10, 11, 6)
    a.diamond(23, 9, 6, 9, LACE, 2)
    a.diamond(23, 11, 3, 5, ROSE, 3)
    a.dot(23, 30, 9, INK, 2)
    a.bow([(22, 19), (12, 22), (10, 38), (23, 38)], CREAM, 3, 3)
    a.arc((14, 22, 32, 39), 246, 454, PEACH, 3, 3)
    a.bow([(21, 24), (16, 26), (18, 34), (24, 33)], ROSE, 3, 3)
    a.line([(24, 33), (26, 30), (24, 28)], PINK, 3, 2)
    a.swell(23, 18, 22, 20, 7)
    a = f.part('mother-leg', 2.5)
    a.line([(3, 5), (15, 3), (22, 9), (31, 7)], PLUM, .5, 4)
    a.line([(3, 4), (13, 3)], WOOD, 1, 6)
    a.dot(14, 3, 3, WHEAT, 2)
    a.line([(27, 8), (33, 5)], CREAM, 1)


def paint(f):
    """Small forms among the roots and the matriarch that tends them."""
    moth(f)
    silk(f)
    snap(f)
    weevil(f)
    puff(f)
    mother(f)


if __name__ == '__main__':
    kit = Studio(2)
    paint(kit)
    kit.write()
