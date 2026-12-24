#!/usr/bin/env python3
"""Drowned Cistern. White eyes, old copper and a pulse under the waterline."""
from figpaint_a import (Studio, INK, CHAR, BARK, RUST, COPPER, RED, WOOD,
                        WHEAT, CREAM, GOLD, TIN)
from paint import curve

TIDE, SLATE, BLUE, WAVE, ICE = '324660', '526681', '578ca8', '8bcfcd', 'd4eeeb'
DEEP, JADE, OXIDE, KELP = '3c5f5a', '508d7c', '75bba2', 'abba58'
BONE, LIME, MUD, CLAY, ORANGE = 'f5efcc', 'b8c3a9', '806651', 'ce7352', 'fa9962'
COLD, MILK, FOAM, BLOOD, AMBER = '!83e3ff', '!fff4e0', '!69ffc1', '!ff5546', '!ffb25b'


def leaper(f):
    """A thin silver blade with short hooked teeth overlapping the lower jaw."""
    a = f.part('leaper-body', 3, 3)
    a.poly([(0, 7), (9, 3), (6, 0), (17, 0), (21, 2), (28, 3), (33, 7),
            (32, 9), (23, 9), (19, 14), (11, 13), (3, 10), (0, 10)], TIDE)
    a.poly([(0, 8), (7, 6), (19, 5), (23, 9), (17, 14), (11, 12)], BLUE, 1)
    a.poly([(1, 9), (12, 9), (22, 7), (20, 12), (14, 15)], ICE, 2)
    a.poly([(9, 10), (4, 15), (15, 12), (16, 9)], SLATE, 2.5)
    for x in (6, 11, 16):
        a.dot(x, 7, 1, WAVE, 1.5)
    a.line([(8, 7), (10, 7)], COLD, 2)
    a.line([(13, 7), (14, 7)], COLD, 2)
    a.bow([(22, 4), (17, 6), (20, 12)], SLATE, 1.5)
    a.oval((22, 3, 28, 9), INK, 2)
    a.dot(26, 6, 2, MILK, 3)
    for x in (22, 26, 30):
        a.poly([(x, 9), (x+2, 8), (x+1, 12)], BONE, 1)
    a.swell(17, 8, 16, 7, 5)
    a.swell(26, 6, 6, 5, 2)
    a = f.part('leaper-jaw', 2)
    a.poly([(0, 1), (8, 3), (15, 2), (13, 6), (4, 7), (0, 5)], ICE)
    a.bow([(1, 2), (8, 5), (14, 3)], RUST, 1)
    for x in (5, 9, 13):
        a.poly([(x, 4), (x-1, 0), (x+2, 4)], BONE, 1.5)
    a = f.part('leaper-tail', 2)
    a.poly([(0, 8), (4, 6), (14, 0), (12, 6), (10, 8), (15, 15), (13, 15), (6, 13), (3, 10), (0, 10)], BLUE)
    a.line([(1, 9), (6, 8), (13, 2)], SLATE, 1)
    a.line([(2, 9), (12, 13)], WAVE, 1)


def jelly(f):
    """A shard of the Damp caught inside a bell like handblown water glass."""
    a = f.part('jelly-bell', 3.5, 2)
    a.poly(curve([(0, 21), (2, -7), (35, -7), (37, 21)])+
           [(31, 24), (24, 23), (18, 25), (11, 23), (5, 24)], BLUE)
    a.oval((4, 4, 33, 22), SLATE, .5)
    a.oval((8, 7, 29, 23), TIDE, .5)
    a.oval((12, 8, 26, 23), INK, .7)
    for side in (-1, 1):
        a.bow([(18, 2), (18+side*14, 6), (18+side*12, 20)], WAVE, 1.2)
        a.bow([(19, 3), (19+side*11, 11), (19+side*6, 21)], BLUE, 1.2)
        a.dot(19+side*12, 15, 1, FOAM, 2)
    a.bow([(2, 21), (19, 14), (35, 21)], OXIDE, 1.5, 4)
    a.bow([(2, 22), (19, 15), (35, 22)], WAVE, 2)
    a.diamond(19, 13, 5, 8, BLUE, 2)
    a.diamond(19, 13, 3, 6, COLD, 2.5)
    a.dot(19, 13, 1, MILK, 3)
    for x, y in ((5, 22), (12, 20), (19, 20), (26, 20), (33, 22)):
        a.line([(x-1, y), (x+1, y)], FOAM, 2)
    a.swell(19, 16, 19, 17, 10)
    a = f.part('jelly-frill', 2.5)
    for x, y, d, c in [(5, 13, -4, BLUE), (23, 14, 4, BLUE), (14, 16, -3, OXIDE),
                       (9, 10, -3, WAVE), (18, 11, 2, WAVE)]:
        a.bow([(x, 1), (x-d, 6), (x+d, y-3), (x+d, y)], c, 1, 4)
        a.dot(x+d, y, 1, COLD if y > 12 else ICE, 2)
    a.oval((4, 0, 24, 6), BLUE, 1)
    a.bow([(8, 3), (18, 6), (9, 12), (17, 16)], WAVE, 1.5, 3)


def pot_crab(f):
    """A hermit wears a split votive pot with a rather grand painted face."""
    a = f.part('crab-pot', 3.5, 2)
    for x in (6, 31):
        a.ring(x, 16, 6, COPPER, .5, 3)
    a.poly([(6, 28), (3, 17), (6, 10), (13, 5), (25, 5), (31, 10),
            (34, 17), (31, 27), (22, 30), (11, 30)], CLAY)
    a.oval((6, 8, 31, 27), WHEAT, .7)
    a.bow([(7, 15), (19, 7), (30, 15)], TIDE, 1.5, 3)
    for x in (13, 24):
        a.bow([(x-3, 15), (x, 17), (x+3, 15)], TIDE, 1.2)
        a.line([(x, 17), (x-1, 20)], JADE, 1)
    a.line([(19, 13), (18, 20), (20, 19)], COPPER, 2)
    a.line([(15, 22), (21, 22), (23, 21)], RUST, 1.5)
    a.box((11, 1, 26, 6), RUST)
    a.box((10, 1, 27, 3), OXIDE, 2)
    a.line([(7, 25), (8, 17), (12, 12), (10, 9), (15, 5)], BARK, -.5)
    a.box((2, 26, 35, 30), COPPER, 2)
    a.box((2, 27, 35, 28), BONE, 2.5)
    a.poly([(5, 31), (9, 25), (12, 28), (14, 31)], None)
    a.swell(19, 18, 16, 15, 8)
    a = f.part('crab-eyes', 2.5, 3)
    for x in (3, 10):
        a.line([(7, 13), (x, 7), (x, 4)], RED, 1, 4)
        a.dot(x, 4 if x==3 else 3, 3, INK, 2)
        a.dot(x+1, 4 if x==3 else 3, 2, AMBER, 3)
    a = f.part('crab-claw', 3.5)
    a.oval((0, 5, 14, 16), RUST)
    a.poly([(4, 9), (7, 3), (13, 0), (21, 0), (23, 4), (15, 5),
            (14, 8), (9, 10)], ORANGE, 1)
    a.poly([(3, 8), (11, 7), (12, 10), (19, 10), (23, 7), (21, 14),
            (13, 16), (5, 15)], RED, 1)
    a.line([(18, 2), (22, 3)], CREAM, 2, 3)
    a.line([(19, 12), (22, 9)], CREAM, 2, 3)
    a.dot(21, 10, 1, AMBER, 3)
    a.dot(7, 9, 2, CLAY, 2)
    a.swell(10, 8, 11, 9, 5)
    a = f.part('crab-leg', 2)
    a.line([(2, 4), (11, 2), (15, 7)], RUST, .5, 4)
    a.line([(5, 3), (10, 2)], ORANGE, 1.5, 3)
    a.line([(14, 5), (17, 8)], CREAM, 1.5)


def barnacles(a, x, y, r):
    """A calcareous shell with a small open throat."""
    a.dot(x, y, r, LIME, 2)
    a.dot(x, y-1, max(1, r-1), BONE, 2.5)
    a.dot(x, y-1, r//2, DEEP, 2.7)


def pump(f):
    """Almost the colour of a new raincoat under the growth and the mud."""
    a = f.part('pump-body', 4)
    a.poly([(4, 5), (10, 1), (21, 1), (26, 8), (23, 17), (27, 32), (18, 30),
            (11, 35), (9, 31), (1, 34), (4, 19), (1, 12)], WOOD)
    a.poly([(6, 8), (16, 4), (24, 11), (21, 19), (25, 29), (15, 31),
            (8, 27), (4, 30), (6, 20)], GOLD, 1)
    a.line([(14, 7), (17, 14), (16, 24), (18, 29)], BARK, .5, 3)
    for y in (12, 17, 27):
        a.dot(16, y, 1, TIN, 2)
    a.line([(3, 21), (12, 23), (23, 21)], MUD, 1.5, 4)
    a.box((14, 21, 20, 24), COPPER, 2)
    a.box((16, 22, 18, 23), OXIDE, 2.5)
    a.poly([(7, 12), (13, 16), (9, 21), (5, 17)], None)
    a.poly([(19, 13), (22, 10), (22, 16), (19, 17)], None)
    a.poly([(8, 36), (10, 26), (11, 29), (16, 28), (14, 35)], None)
    a.line([(5, 6), (14, 7), (24, 5)], JADE, 2, 6)
    for x, y in ((6, 8), (3, 6), (9, 6), (19, 27)):
        barnacles(a, x, y, 2)
    a.bow([(5, 5), (0, 10), (4, 18), (1, 21)], DEEP, 2, 3)
    a.bow([(6, 7), (5, 16), (2, 14)], KELP, 2, 2)
    a.swell(14, 16, 14, 20, 7)
    a = f.part('pump-head', 3.5, 3)
    a.oval((1, 0, 24, 23), JADE)
    a.bow([(7, 20), (0, 3), (14, 0), (18, 2)], OXIDE, 1, 4)
    a.dot(6, 11, 5, DEEP, 1.2)
    a.dot(5, 11, 3, COPPER, 2)
    a.dot(6, 10, 1, WHEAT, 2.5)
    a.dot(16, 12, 9, COPPER, 1)
    a.dot(16, 12, 7, INK, 1.5)
    a.oval((12, 7, 21, 17), DEEP, 2)
    a.oval((15, 8, 21, 16), FOAM, 2)
    a.line([(17, 6), (18, 17)], DEEP, 3, 2)
    a.line([(10, 11), (22, 12)], JADE, 3, 2)
    for x, y in ((16, 4), (24, 12), (9, 15), (22, 18)):
        a.dot(x, y, 1, WHEAT, 2.5)
    a.line([(6, 22), (12, 23), (22, 21)], JADE, 2, 5)
    a.line([(7, 22), (13, 23), (23, 21)], COPPER, 2.4)
    barnacles(a, 6, 4, 3)
    barnacles(a, 11, 2, 2)
    a.swell(13, 12, 13, 13, 8)
    a.swell(17, 12, 9, 10, 3)
    a = f.part('pump-arm', 2.5)
    a.line([(3, 5), (10, 4), (15, 5)], GOLD, 0, 8)
    a.line([(8, 2), (10, 6)], WOOD, 1, 3)
    a.line([(13, 2), (13, 8)], DEEP, 1.4, 3)
    a.oval((14, 2, 21, 9), CHAR, 1)
    a.line([(18, 3), (20, 5)], OXIDE, 2)
    a.swell(6, 4, 7, 5, 3)
    a = f.part('pump-leg', 3)
    a.oval((0, 0, 9, 13), WOOD)
    a.box((0, 7, 8, 19), DEEP)
    a.box((0, 8, 8, 10), JADE, 1.5)
    a.box((0, 13, 7, 19), TIDE, 1)
    a.oval((1, 16, 9, 21), CHAR, 1.5)
    a.box((0, 20, 9, 21), MUD, 2)
    a.swell(4, 10, 6, 12, 3)
    a = f.part('pump-bucket', 3)
    a.bow([(2, 12), (3, -2), (19, -2), (20, 12)], TIN, 1)
    a.poly([(0, 8), (21, 8), (18, 21), (4, 21)], OXIDE, 1)
    a.box((3, 10, 18, 18), JADE, 1.2)
    a.line([(1, 9), (20, 9)], COPPER, 2, 3)
    a.line([(5, 20), (18, 20)], MUD, 2, 3)
    a.line([(4, 11), (6, 17)], LIME, 2)
    a.diamond(12, 14, 4, 5, DEEP, 2)
    a.diamond(12, 14, 2, 3, FOAM, 2.5)
    a.swell(11, 14, 12, 10, 5)


def face(f):
    """The same blind face that was painted on the pots, older by centuries."""
    a = f.part('face-stone', 5, 2, .39)
    for x in (9, 46):
        a.oval((x-9, 13, x+9, 48), JADE)
        a.oval((x-7, 16, x+7, 41), LIME, 1)
        a.oval((x-4, 20, x+4, 36), DEEP, .3)
        a.bow([(x, 33), (x-4, 20), (x+4, 20), (x, 29)], OXIDE, 2, 3)
        a.ring(x, 46, 5, COPPER, 2, 3)
        a.dot(x, 46, 2, GOLD, 2.3)
        a.swell(x, 31, 10, 21, 4)
    a.poly([(9, 13), (16, 3), (27, 0), (42, 4), (47, 13), (45, 36),
            (42, 57), (35, 62), (21, 63), (12, 54)], LIME, 1)
    a.bow([(11, 17), (28, 4), (45, 17)], JADE, 1.6, 6)
    a.bow([(11, 12), (28, 0), (44, 12)], OXIDE, 2.2, 3)
    a.diamond(28, 10, 6, 8, DEEP, 2.5)
    a.diamond(28, 10, 3, 5, COPPER, 3)
    a.dot(28, 10, 1, FOAM, 3.3)
    for sign in (-1, 1):
        x = 28+sign*10
        a.oval((x-7, 18, x+6, 31), JADE, .2)
        a.line([(x-6*sign, 24), (x-4*sign, 22), (x+5*sign, 21)], DEEP, .5, 5)
        a.oval((x-4, 21, x+4, 27), BONE, 2)
        a.line([(x+4*sign, 25), (x, 27), (x-4*sign, 26)], TIDE, 1.4)
        a.bow([(x+2*sign, 28), (x+5*sign, 37), (x, 42)], JADE, 2, 4)
        a.line([(x+2*sign, 28), (x+3*sign, 33)], FOAM, 2.6, 2)
        a.bow([(x-7*sign, 21), (x-5*sign, 14), (x+6*sign, 17)], LIME, 2.7, 4)
        a.swell(x, 34, 9, 9, 4)
    a.poly([(25, 19), (30, 17), (33, 32), (35, 35), (31, 39), (22, 37), (21, 34)], TIN, 2.4)
    a.line([(27, 23), (26, 34), (31, 35)], BONE, 3, 3)
    a.line([(40, 6), (37, 11), (40, 12), (37, 15)], MUD, .1)
    a.line([(13, 10), (17, 12), (12, 16)], DEEP, .2)
    a.line([(42, 36), (38, 40), (41, 46), (38, 49)], MUD, -.2)
    a.line([(23, 36), (26, 36)], MUD, 2)
    a.line([(30, 36), (33, 35)], MUD, 2)
    a.poly([(41, 0), (45, 9), (39, 6), (37, 0)], None)
    a.line([(13, 34), (19, 39), (17, 44)], DEEP, .1)
    a.oval((14, 39, 42, 62), OXIDE, 1)
    a.oval((17, 40, 39, 61), DEEP, .5)
    a.oval((19, 42, 37, 61), INK)
    a.arc((19, 42, 37, 60), 200, 336, FOAM, .7, 2)
    a.swell(28, 29, 20, 32, 8)
    a.swell(27, 30, 7, 11, 6)
    a.swell(28, 52, 11, 13, -6)
    a = f.part('face-jaw', 4)
    a.poly([(0, 1), (8, 6), (23, 6), (31, 1), (29, 12), (21, 17), (10, 17), (2, 11)], LIME, .5)
    a.bow([(3, 3), (16, 13), (29, 3)], OXIDE, 1, 6)
    a.bow([(6, 4), (16, 11), (26, 4)], DEEP, 1.6)
    a.diamond(16, 12, 4, 4, COPPER, 2)
    a.swell(16, 9, 16, 9, 5)


def eel_links(f, thin):
    """Two ribs in each half-link. The next link covers one pair on straight runs."""
    a = f.part('weir-thin' if thin else 'weir-link', 3.5, 1, .32)
    w, h = a.w, a.h
    d = w//4
    a.poly(curve([(0, h//2), (1, 0), (6, 1), (w//2, 1)])+
           curve([(w//2, 1), (w-6, 1), (w-1, 0), (w-1, h//2)])+
           curve([(w-1, h//2), (w-2, h-1), (w-8, h-2), (w//2, h-2)])+
           curve([(w//2, h-2), (5, h-2), (1, h-1), (0, h//2)]), TIDE)
    mask = a.mask()
    rim, belly = round(.37*h), round(.67*h)
    a.bow([(0, rim), (w//2, rim-5), (w, rim)], SLATE, .5, 12)
    a.box((0, belly-2, w, h), JADE, 1)
    a.box((0, belly+4, w, h), LIME, 1.2)
    for u in range(0, w+1, d):
        a.bow([(u+2, rim), (u-6, belly), (u+1, h)], TIDE, .8, 5)
        a.bow([(u+4, rim+2), (u-3, belly+2), (u+5, h)], OXIDE, 1.5, 3)
        a.bow([(u, belly), (u+1, belly+6), (u+5, h)], ICE, 2, 4)
        a.bow([(u-1, rim+4), (u-4, belly), (u, belly+3)], RUST, 1.2, 3)
        a.line([(u-2, belly-4), (u-1, belly+1)], BLOOD, 1.2)
        a.dot(u+6, rim-1, 1, BLUE, 1.5)
        a.bow([(u+4, 2), (u-2, 6), (u, rim-5)], SLATE, 1.2, 3)
    a.trim(mask)
    a.height += (8 if thin else 11)*(1-((a.y-h*.48)/(h*.5))**2)
    a.swell(w//2, rim, w*.55, h*.26, 3)


def eel_tail(f):
    """The last sweep of the backbone runs into a torn, forked membrane."""
    a = f.part('weir-tail', 3, 1, .37)
    a.poly(curve([(0, 20), (1, 2), (13, 4), (28, 9)])+
           curve([(28, 9), (46, 14), (45, 0), (73, 0)])+
           [(61, 8), (63, 10), (57, 15), (66, 15), (56, 20), (68, 23),
            (64, 26), (75, 36), (50, 30), (50, 36), (32, 28)]+
           curve([(32, 28), (15, 37), (0, 39), (0, 20)]), BLUE)
    mask = a.mask()
    for x, y in ((72, 0), (59, 11), (61, 16), (65, 24), (75, 36), (51, 36)):
        a.bow([(10, 21), (39, 13), (x, y)], TIDE, 1, 3)
    a.bow([(3, 20), (19, 14), (27, 29), (54, 15)], TIDE, 1.2, 11)
    a.bow([(1, 29), (26, 33), (36, 18), (59, 23)], JADE, 1.5, 6)
    a.bow([(2, 31), (19, 34), (43, 23)], LIME, 1.5, 4)
    a.bow([(6, 22), (29, 30), (40, 18)], RUST, 1.7, 4)
    for x, y in ((11, 24), (18, 25), (25, 24), (32, 23)):
        a.dot(x, y, 1, BLOOD, 2)
    a.trim(mask)
    a.swell(13, 20, 31, 16, 7)
    a = f.part('weir-fin', 2.5)
    a.poly([(0, 26), (4, 15), (6, 8), (9, 14), (13, 2), (16, 11),
            (25, 0), (23, 12), (29, 7), (29, 13), (35, 10), (26, 24),
            (19, 28), (4, 29)], BLUE)
    for x, y in ((6, 8), (13, 2), (25, 1), (34, 11)):
        a.bow([(x, y), (x-3, 19), (x//2, 26)], SLATE, 1, 3)
    a.bow([(3, 24), (19, 22), (31, 14)], OXIDE, 1.4, 3)
    a.line([(11, 24), (17, 22)], RUST, 1.8, 3)


def eel_head(f):
    """Heavy gill covers, a scar through the brow and a cold pinprick eye."""
    a = f.part('weir-head', 4, 2, .36)
    a.poly(curve([(0, 36), (1, 15), (19, 1), (37, 4)])+
           curve([(37, 4), (57, 3), (64, 15), (79, 16)])+
           curve([(79, 16), (89, 15), (95, 25), (88, 32)])+
           [(82, 35), (72, 32), (55, 34), (39, 39), (31, 46), (27, 54),
            (15, 58), (4, 52)], TIDE)
    mask = a.mask()
    a.poly(curve([(0, 33), (26, 3), (46, 12), (67, 20)])+
           [(93, 16), (90, 39), (55, 41), (25, 52), (0, 49)], SLATE, .5)
    a.bow([(3, 39), (27, 3), (46, 10)], BLUE, .9, 5)
    a.bow([(12, 53), (37, 28), (72, 29), (89, 27)], JADE, 1, 11)
    a.bow([(16, 56), (53, 27), (66, 32), (88, 31)], LIME, 1.3, 8)
    a.bow([(36, 39), (50, 30), (83, 33)], RUST, 1.5, 5)
    a.poly([(77, 28), (90, 25), (88, 37), (82, 32)], ICE, 2)
    # Slits widen towards the chin. The first echoes the pulse under the ribs.
    for i in range(3):
        x = i*9+8
        y = 20-i*4
        a.bow([(x, y), (x+15, 27), (x+15, 39), (x+4, 53-i*2)], INK, .1, 6)
        a.bow([(x-1, y+2), (x+12, 28), (x+11, 40), (x+2, 52-i*2)], BLUE, 2, 4)
        a.bow([(x+10, 31), (x+12, 39), (x+6, 48-i*2)], RUST, .4, 3)
        a.line([(x+10, 36), (x+8, 42-i)], BLOOD, .5)
    a.bow([(38, 29), (43, 16), (56, 16), (62, 25)], TIDE, 1, 11)
    a.oval((43, 15, 59, 29), INK, 1.4)
    a.arc((43, 14, 59, 29), 12, 152, OXIDE, 2, 3)
    a.dot(52, 22, 4, BLUE, 2.5)
    a.dot(53, 22, 3, COLD, 3)
    a.line([(54, 21), (54, 23)], MILK, 3, 2)
    a.bow([(38, 16), (49, 9), (60, 21)], SLATE, 3, 5)
    a.line([(65, 9), (60, 15), (57, 16), (55, 19)], LIME, 2.5)
    a.line([(48, 25), (45, 30), (33, 36)], LIME, 2.5)
    a.line([(41, 29), (46, 33)], LIME, 2.6)
    a.line([(61, 16), (63, 19)], LIME, 2.6)
    for x, y, r in ((18, 10, 2), (26, 7, 1), (33, 10, 1), (66, 22, 1),
                    (71, 24, 2), (76, 22, 1), (74, 29, 1)):
        a.dot(x, y, r, OXIDE, 2)
    a.oval((79, 18, 86, 24), TIDE, 1)
    a.line([(80, 22), (85, 20)], INK, .5)
    a.dot(84, 25, 1, COLD, 1.5)
    a.trim(mask)
    # Smell tubes curl back from the snout. Teeth grow from an uneven gum.
    a.bow([(80, 19), (71, 10), (78, 7)], SLATE, 2, 4)
    a.bow([(86, 19), (87, 13), (90, 12)], OXIDE, 2, 3)
    for x, y, length in ((38, 38, 6), (45, 36, 9), (53, 33, 7), (60, 32, 11),
                         (68, 31, 7), (75, 31, 9), (84, 31, 13)):
        a.poly([(x-3, y), (x+2, y), (x+1, y+length-3), (x-2, y+length),
                (x-2, y+5)], BONE, 1.5)
    a.swell(24, 31, 27, 29, 11)
    a.swell(59, 27, 24, 8, 3, -.07)
    a.swell(47, 18, 29, 16, 8, .17)
    a.swell(53, 21, 9, 9, 3)
    a.swell(75, 25, 19, 10, 6)
    a = f.part('weir-jaw', 4, 1.3, .4)
    a.poly([(1, 8), (4, 4), (16, 6), (34, 11), (53, 9), (69, 6), (71, 15)]+
           curve([(71, 15), (47, 29), (23, 30), (7, 21)])+[(0, 15)], LIME)
    a.bow([(4, 9), (29, 19), (59, 16), (69, 9)], JADE, 1, 9)
    a.bow([(11, 8), (35, 14), (55, 11), (69, 8)], RUST, 1, 5)
    for x, y, base in ((17, 4, 11), (24, 0, 12), (32, 4, 13), (39, 0, 13),
                       (47, 5, 12), (54, 2, 11), (62, 0, 10), (69, 1, 10)):
        a.poly([(x-2, base), (x-2, y+3), (x-3, y), (x, y+1), (x+2, base)], ICE, 2)
    for x in (17, 25, 33, 41, 49, 57):
        a.line([(x, 17), (x-3, 21 if x<45 else 19)], BONE, 2, 3)
    # Three pale pores give the moving jaw a direction in very dark water.
    for x, y in ((46, 21), (56, 19), (65, 16)):
        a.dot(x, y, 1, COLD, 2.3)
    a.dot(10, 11, 6, SLATE, 2)
    a.dot(10, 11, 3, TIDE, 2)
    a.dot(10, 11, 1, BLOOD, 2.5)
    a.swell(34, 15, 36, 13, 6)
    a.swell(10, 10, 10, 11, 4)


def weir(f):
    """The water channel's oldest inhabitant."""
    eel_links(f, False)
    eel_links(f, True)
    eel_tail(f)
    eel_head(f)


def paint(f):
    """Creatures of the flooded courts and the deep channel below them."""
    leaper(f)
    jelly(f)
    pot_crab(f)
    pump(f)
    face(f)
    weir(f)


if __name__ == '__main__':
    kit = Studio(3)
    paint(kit)
    kit.write()
