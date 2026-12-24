#!/usr/bin/env python3
"""The Cinder Galleries. Paint the parts and pack the timed poses with them."""
from math import pi
from figpaint_a import (Studio, point, INK, CHAR, FLINT, IRON, TIN, BARK, WOOD, WHEAT,
                        RUST, RED, COPPER, GOLD, CREAM, FIRE, COAL, HOT)


def pickman(f):
    """A pit prop given a shift to finish. The headlamp is quite dead."""
    a = f.part('husk-body', 4)
    a.poly([(1, 14), (5, 10), (3, 3), (9, 6), (11, 0), (14, 4), (22, 4),
            (25, 12), (20, 24), (20, 29), (8, 31), (6, 21)], CHAR)
    a.poly([(0, 1), (7, 6), (8, 2), (12, 16), (5, 22)], WOOD, 1)
    a.line([(3, 5), (8, 13)], WHEAT, 1.5)
    a.poly([(13, 6), (23, 8), (25, 15), (19, 17), (15, 14)], FLINT, 2)
    a.poly([(5, 18), (13, 14), (17, 21), (12, 25), (6, 23)], FLINT, 1)
    a.line([(21, 6), (19, 13), (22, 16), (18, 21)], RUST, -1, 4)
    a.line([(21, 7), (19, 12), (22, 15), (19, 19)], COAL, -.5)
    a.dot(21, 15, 1, FIRE)
    a.poly([(5, 27), (9, 30), (15, 30), (21, 27), (20, 31), (6, 31)], FLINT, 1)
    a.line([(7, 6), (9, 16), (15, 25)], BARK, 2.5, 4)
    a.line([(8, 6), (10, 16), (16, 25)], WOOD, 2.8)
    a.box((6, 24, 21, 28), BARK, 1)
    a.box((14, 24, 19, 28), COPPER, 2)
    a.box((16, 25, 18, 27), CHAR, 1)
    a.swell(14, 13, 13, 14, 6)
    a = f.part('husk-head', 3.5, 3)
    a.poly([(2, 9), (14, 5), (19, 10), (17, 14), (20, 16), (16, 19),
            (12, 18), (10, 21), (5, 18)], CHAR)
    a.poly([(3, 10), (9, 12), (10, 17), (6, 18)], FLINT, 1)
    a.poly([(11, 9), (20, 10), (18, 15), (12, 15)], INK, -1)
    a.oval((14, 11, 18, 13), FIRE, 1)
    a.box((17, 11, 18, 12), HOT, 1)
    a.line([(13, 17), (17, 16)], FLINT, 1)
    a.poly([(0, 9), (2, 4), (6, 1), (10, 1), (12, 3), (15, 2), (18, 7),
            (17, 10), (3, 11)], COPPER, 2)
    a.line([(9, 2), (9, 8)], GOLD, 3, 3)
    a.line([(3, 6), (17, 6)], BARK, 3)
    a.line([(1, 10), (7, 8), (20, 9)], WHEAT, 4, 3)
    a.oval((13, 1, 20, 8), IRON, 5)
    a.oval((16, 2, 20, 7), INK, 4)
    a.swell(10, 10, 11, 11, 7)
    a = f.part('husk-arm')
    a.line([(3, 5), (18, 5)], WOOD, 0, 7)
    a.poly([(2, 1), (14, 3), (8, 5), (3, 4)], WHEAT, 1)
    for x in (4, 16):
        a.dot(x, 5, 4, FLINT, 1)
        a.dot(x, 5, 2, CHAR, 1.7)
    a.dot(4, 5, 1, COPPER, 2)
    a.box((18, 3, 21, 7), CHAR, 1)
    a.box((18, 3, 19, 4), COAL, 1.4)
    a.swell(11, 5, 12, 5, 2)
    a = f.part('husk-leg')
    a.line([(4, 2), (3, 17)], WOOD, 0, 6)
    a.dot(4, 3, 3, BARK)
    a.box((2, 5, 3, 11), WHEAT, 1)
    for y in (2, 12):
        a.box((0, y, 6, y+2), IRON, 1)
    a.poly([(0, 14), (6, 14), (6, 17), (8, 18), (8, 21), (0, 21)], CHAR, 1)
    a.box((1, 16, 5, 18), FLINT, 1.7)
    a.swell(4, 8, 5, 12, 2)
    a = f.part('husk-pick', 2.7)
    a.line([(2, 14), (33, 14)], WOOD, 0, 4)
    a.box((1, 12, 9, 16), BARK, 1)
    a.poly([(22, 0), (30, 4), (34, 12), (35, 19), (37, 26),
            (30, 27), (30, 20), (26, 9)], IRON, 1)
    a.poly([(22, 0), (31, 4), (33, 11), (29, 10)], TIN, 1.6)
    a.box((26, 11, 34, 17), RUST, 2)
    a.dot(30, 14, 2, FLINT, 3)
    a.line([(31, 25), (36, 24)], TIN, 2, 3)
    a.swell(30, 13, 5, 14, 2.2)


def bat(f):
    """Charcoal velvet with two cinders in a split mask and torn wing fingers."""
    ash, pelt, skin, red = 'afa4aa', '665c78', '635579', 'b07874'
    a = f.part('bat-body', 3, 3)
    a.oval((1, 3, 15, 14), pelt)
    for x, s in ((0, 1), (16, -1)):
        a.poly([(x, 0), (x+5*s, 2), (x+6*s, 7), (x+2*s, 10)], ash, 1)
        a.poly([(x+s, 1), (x+4*s, 4), (x+3*s, 7)], red, 0)
        a.poly([(x+2*s, 5), (x+8*s, 8), (x+7*s, 12), (x+3*s, 11)], CHAR, 1)
        a.oval((min(x+3*s, x+6*s), 7, max(x+3*s, x+6*s), 9), FIRE, 2)
    a.diamond(8, 10, 2, 2, red, 2)
    a.box((7, 12, 9, 13), ash, 2)
    a.swell(8, 8, 8, 8, 5)
    a = f.part('bat-wing', 2)
    a.poly([(0, 4), (8, 2), (15, 1), (22, 4), (27, 12), (22, 10), (18, 11),
            (17, 15), (13, 12), (10, 14), (9, 19), (6, 15), (3, 15), (0, 12)], skin)
    a.poly([(4, 5), (11, 5), (9, 16)], pelt, 1)
    for x, y in ((26, 11), (17, 14), (9, 18), (3, 13)):
        a.bow([(12, 3), (x-2, 8), (x, y)], CHAR, 1.2)
    a.line([(1, 6), (9, 2), (15, 2), (21, 4), (26, 10)], ash, 2, 3)
    a.poly([(10, 4), (14, 0), (14, 4)], WHEAT, 3)
    a.line([(15, 5), (19, 8)], red, 1.4)
    a.dot(12, 2, 1, COAL, 3)
    a.swell(11, 6, 12, 6, 2.5)
    a = f.part('bat-hang', 3)
    a.line([(6, 1), (6, 6), (11, 6), (10, 1)], ash, 0, 3)
    a.oval((1, 4, 15, 21), pelt)
    for x, s in ((0, 1), (16, -1)):
        a.poly([(x+2*s, 10), (x+7*s, 18), (x+s, 25)], red, 1)
        a.line([(x+4*s, 17), (x+6*s, 17)], RUST, 2)
    a.poly([(1, 10), (6, 3), (12, 4), (15, 12), (3, 18)], CHAR, 2)
    a.bow([(4, 18), (12, 10), (12, 4)], ash, 3)
    a.bow([(8, 14), (5, 12), (3, 9)], pelt, 3)
    for x in (4, 10):
        a.line([(x, 18), (x+2, 17)], '!a34933', 2.5, 1)
    a.swell(8, 12, 8, 11, 6)


def toad(f):
    """A heavy, bad-tempered bellows with sulphur vents and split gold iris."""
    bog, moss, lime, ivory = '627466', '8c995e', 'd2bd59', 'e6d9ae'
    pore = '!c8d946'
    a = f.part('toad-body', 5)
    a.oval((0, 5, 41, 28), bog)
    a.oval((7, 2, 33, 23), bog)
    a.poly([(4, 20), (16, 22), (24, 20), (40, 16), (39, 25), (31, 29), (14, 28)], ivory, 1)
    a.bow([(3, 16), (21, -2), (38, 13)], moss, 1, 6)
    for x, y, r in ((5, 12, 3), (12, 7, 4), (20, 4, 4), (28, 6, 3), (35, 10, 3)):
        a.dot(x, y, r, moss, 2.5)
        a.dot(x, y, r-2, lime if x%2 else pore, 1)
    for x, y in ((12, 15), (22, 12), (28, 16), (17, 17)):
        a.dot(x, y, 2, moss, 1.7)
    a.swell(21, 17, 22, 15, 8)
    a = f.part('toad-head', 4, 3)
    a.oval((0, 5, 27, 20), moss)
    a.oval((1, 12, 26, 21), ivory)
    a.poly([(0, 9), (12, 7), (25, 10), (27, 14), (13, 14), (5, 17), (0, 14)], bog, 1)
    a.bow([(4, 18), (9, 12), (19, 15), (26, 14)], INK, 0)
    a.dot(23, 10, 1, CHAR)
    a.oval((6, 0, 20, 13), bog, 2)
    a.oval((9, 2, 19, 11), lime, 2.5)
    a.oval((10, 4, 19, 10), '!ffdf48', 3)
    a.box((14, 6, 18, 8), INK, 3)
    a.bow([(7, 2), (12, 1), (20, 6)], moss, 4, 3)
    a.swell(11, 13, 17, 10, 5)
    a.swell(13, 6, 8, 7, 4)
    a = f.part('toad-sac', 4)
    a.oval((0, 0, 23, 19), ivory)
    for s in (-1, 1):
        a.bow([(12, 1), (12+s*10, 9), (12+s*4, 17)], 'd3aa83', .6)
        a.line([(12+s*5, 9), (12+s*9, 11)], 'd3aa83', .6)
    a.oval((9, 4, 14, 10), lime, 1)
    a.swell(12, 9, 13, 11, 7)
    a = f.part('toad-thigh', 3)
    a.oval((0, 0, 21, 16), bog)
    a.bow([(3, 8), (13, 0), (18, 9)], moss, 1, 4)
    a.dot(6, 6, 2, lime, 1.5)
    a.dot(13, 9, 2, moss, 1.5)
    a.swell(10, 8, 12, 9, 5)
    a = f.part('toad-foot')
    a.line([(3, 4), (15, 5)], moss, 0, 6)
    a.poly([(11, 5), (21, 0), (19, 3), (23, 5), (19, 6), (21, 9), (11, 7)], WHEAT, 1)
    a.line([(14, 5), (22, 5)], lime, 2)
    a = f.part('toad-arm')
    a.line([(5, 3), (3, 10), (6, 17)], bog, 0, 7)
    a.line([(6, 4), (5, 12)], moss, 1, 3)
    a.oval((2, 15, 10, 19), WHEAT, 1)
    a.swell(4, 8, 6, 10, 3)


def worm(f):
    """Cabled flax unravels at one end and catches at the other."""
    a = f.part('worm-head', 3, 2)
    a.oval((0, 1, 10, 10), WOOD)
    a.line([(6, 3), (10, 0), (12, 0)], WHEAT, 1)
    a.line([(7, 8), (12, 10)], WHEAT, 1)
    a.dot(7, 4, 2, CHAR, 1)
    a.dot(10, 6, 2, COAL, 2)
    a.dot(11, 6, 1, HOT, 2)
    a.swell(4, 5, 6, 6, 3)
    a = f.part('worm-link', 2.5)
    a.oval((0, 0, 10, 7), BARK)
    for x in (3, 8):
        a.line([(x, 6), (x-2, 9)], CHAR)
        a.line([(x-2, 2), (x+1, 6)], WOOD, 1, 3)
        a.line([(x+1, 1), (x-1, 5)], WHEAT, 1.5)
    a.swell(5, 4, 6, 5, 2)
    a = f.part('worm-tail', 2)
    a.oval((6, 0, 13, 7), WOOD)
    for i in (0, 3, 6):
        a.line([(0, i), (4, i+1), (10, 4)], WHEAT if i else BARK, 1)
    a.line([(9, 1), (9, 6)], '!a34933', 2, 2)


def wheel(a, r):
    """Open spokes with a cast counterweight opposite the eccentric pin."""
    for i in range(8):
        a.line([(r, r), point(r, r, r-1, i*pi/4)], IRON, 1, 3 if r > 10 else 2)
    a.ring(r, r, r, FLINT, 1, 4)
    a.ring(r, r, r-1, TIN, 2, 2)
    a.arc((4, 4, 2*r-4, 2*r-4), 127, 233, RUST, 2.5, 5)
    a.dot(r, r, r//3+1, RUST, 2)
    a.dot(r, r, r//3, RED, 3)
    a.dot(r, r, r//5, COPPER, 4)
    a.swell(r, r, r*.55, r*.55, 3)


def chassis(a):
    """An axle box under each wagon corner and hooks at both ends."""
    a.box((1, 28, 56, 34), CHAR, 1)
    a.box((0, 29, 57, 31), IRON, 2)
    for x in (11, 46):
        a.box((x-5, 31, x+5, 37), FLINT, 2)
        a.dot(x, 34, 3, IRON, 3)
    a.box((4, 32, 53, 33), RUST, 2)


def wagons(f):
    """Exposed fuses on one load, the other already starting to leak."""
    a = f.part('train-powder')
    chassis(a)
    for x, y in ((11, 5), (43, 6), (27, 2)):
        a.line([(x+3, y+6), (x+3, y), (x+8, y-1)], WHEAT, 1)
        a.oval((x-9, y+3, x+9, y+25), BARK, 1)
        a.box((x-7, y+3, x+7, y+6), IRON, 2)
        a.box((x-1, y+7, x+3, y+14), WOOD, 1.2)
        a.dot(x+8, y-1, 1, COAL)
        a.swell(x, y+11, 10, 13, 5)
    a.poly([(0, 13), (57, 13), (52, 29), (5, 29)], WOOD, 1)
    a.box((0, 13, 57, 16), FLINT, 2)
    for x in (8, 45):
        a.box((x, 13, x+4, 31), IRON, 3)
        a.dot(x+2, 16, 1, COPPER, 4)
    a.diamond(29, 21, 11, 11, RED, 4)
    a.box((28, 15, 30, 22), FIRE, 5)
    a.dot(29, 26, 1, HOT, 6)
    a = f.part('train-oil', 4)
    chassis(a)
    a.oval((2, 4, 55, 30), IRON)
    a.box((13, 4, 44, 30), IRON)
    a.box((21, 0, 36, 6), FLINT, 2)
    a.box((19, 0, 38, 2), COPPER, 3)
    for x in (10, 42):
        a.box((x, 5, x+5, 29), COPPER, 1.6)
        for y in (11, 23):
            a.dot(x+2, y, 1, WHEAT, 2.3)
    a.line([(14, 14), (14, 22), (18, 25)], INK, 2, 3)
    a.line([(41, 7), (42, 18), (39, 23), (39, 33)], INK, 2, 3)
    a.dot(39, 36, 2, INK, 3)
    a.box((19, 1, 22, 3), COAL, 3)
    a.poly([(28, 8), (35, 19), (33, 25), (26, 26), (22, 20)], INK, 2)
    a.swell(28, 17, 43, 14, 10)


def engine(f):
    """Old Hundredweight. A window with no driver, a firebox and a grinning grate."""
    a = f.part('train-body', 4.5, 1.45)
    # Heavy main beam and two steps beneath the empty cab.
    a.box((0, 45, 122, 55), FLINT)
    a.box((2, 46, 125, 49), RUST, 1)
    a.box((7, 53, 108, 59), CHAR)
    for x in (4, 51, 92, 119):
        a.dot(x, 51, 2, IRON, 2)
    for y in (57, 62):
        a.box((1, y, 13, y+2), COPPER, 2)
        a.box((2, 54, 4, 62), IRON, 2)
    # The crown, whistle and giant flared spark arrester.
    a.line([(47, 26), (47, 10)], COPPER, 2, 6)
    a.box((42, 9, 50, 11), GOLD, 3)
    a.oval((56, 8, 76, 28), COPPER, 1)
    a.box((54, 18, 77, 21), GOLD, 2)
    a.dot(66, 8, 3, WHEAT, 2)
    a.swell(66, 17, 11, 11, 6)
    a.poly([(78, 1), (106, 1), (104, 10), (99, 16), (101, 25),
            (82, 25), (85, 16), (80, 10)], CHAR)
    a.poly([(83, 4), (90, 4), (89, 19), (86, 16)], FLINT, 1)
    for y, x, w in ((0, 77, 30), (7, 79, 26), (16, 83, 18)):
        a.box((x, y, x+w-1, y+2), COPPER if y else GOLD, 2)
    a.swell(92, 9, 16, 17, 7)
    for x in (83, 89, 95, 101):
        a.box((x, 4, x+1, 6), COPPER, 2.5)
    # Raised bands on a barrel of black iron. The hot pipe doubles back.
    a.box((32, 21, 111, 46), CHAR)
    a.swell(72, 33, 69, 15, 10)
    for x in (41, 59, 76, 93):
        a.box((x-2, 20, x+3, 46), COPPER, 2)
        a.box((x, 20, x+1, 45), GOLD, 2.6)
        for y in (23, 41):
            a.dot(x, y, 1, WHEAT, 3.2)
    a.line([(32, 34), (47, 34), (52, 39), (84, 39), (95, 31)], INK, 2, 6)
    a.line([(32, 34), (47, 34), (52, 39), (84, 39), (95, 31)], IRON, 3, 3)
    for x in (50, 69, 85):
        a.box((x-3, 25, x+3, 30), INK, -.4)
        a.box((x-2, 26, x+2, 28), COAL, .5)
    # The raised roof and two arched windows lean forward as a single mass.
    a.poly([(4, 12), (36, 9), (40, 46), (7, 46)], RUST, 1)
    a.poly([(9, 17), (34, 15), (35, 36), (10, 36)], COPPER, 2)
    for x in (11, 24):
        a.oval((x, 17, x+9, 26), INK, .5)
        a.box((x, 22, x+9, 31), INK, .5)
        a.poly([(x, 31), (x, 28), (x+3, 30), (x+7, 24), (x+9, 29), (x+9, 31)], COAL, 1)
        a.box((x+2, 29, x+7, 31), FIRE, 1.3)
    a.box((7, 33, 37, 35), WHEAT, 3)
    a.poly([(0, 13), (4, 7), (17, 3), (34, 4), (43, 9), (44, 13), (36, 12), (2, 16)], RED, 3)
    a.line([(2, 15), (36, 11), (43, 12)], COPPER, 4, 3)
    for x in (11, 33):
        a.dot(x, 41, 2, COPPER, 3)
    for x in (17, 22, 27):
        a.box((x, 37, x+1, 43), WHEAT, 2.5)
    a.swell(21, 23, 25, 25, 5)
    # Cheek wheel, heavy brow and five bars of exposed fire.
    a.oval((88, 17, 125, 55), FLINT, 2)
    a.swell(106, 36, 21, 22, 9)
    a.dot(102, 36, 13, IRON, 3)
    a.dot(102, 36, 10, CHAR, 4)
    a.dot(102, 36, 7, COPPER, 4.5)
    a.dot(102, 36, 4, RUST, 5)
    a.dot(102, 36, 2, FIRE, 6)
    a.poly([(105, 29), (126, 28), (127, 48), (120, 52), (107, 48)], INK, 4)
    a.line([(100, 22), (111, 21), (124, 25)], COPPER, 5, 6)
    a.line([(104, 19), (115, 21), (126, 25)], GOLD, 6, 3)
    for i in range(5):
        x = 107+4*i
        a.line([(x, 38+i//2), (x+1, 46+i//2)], COAL, 5, 3)
        a.line([(x, 40+i//2), (x+1, 44+i//2)], FIRE, 5.3)
    a.line([(103, 46), (110, 50), (125, 51)], IRON, 6, 3)
    wheel(f.part('train-wheel', 3), 16)
    wheel(f.part('train-bogie', 2), 10)
    a = f.part('train-rod', 2)
    a.box((4, 2, 49, 6), IRON)
    a.line([(6, 4), (47, 4)], TIN, 1)
    for x in (5, 49):
        a.dot(x, 4, 4, COPPER, 1)
        a.dot(x, 4, 2, GOLD, 2)
    a = f.part('train-jaw', 3)
    a.dot(5, 5, 5, IRON, 1)
    a.line([(5, 5), (12, 16), (30, 19)], RUST, 2, 5)
    for j in range(5):
        x = 9+j*5
        a.poly([(x, j//2+15), (x+3, 3+j), (x+5, j//2+15)], TIN, 2.3)
    a.dot(5, 5, 3, COPPER, 3)
    a.line([(9, 14), (31, 18)], FLINT, 3, 4)
    a.line([(13, 15), (26, 17)], '!b34930', 4)
    a = f.part('train-lamp', 3, 3)
    for r, c in [(9, FLINT), (8, GOLD), (6, RUST), (5, FIRE), (3, HOT)]:
        a.dot(9, 9, r, c, 10-r)
    a.swell(9, 9, 9, 9, 5)
    wagons(f)


def wreck(f):
    """What the last blow leaves of it: the frame and the walls of the cab, a barrel
    that has opened like a flower, and what came off, each by itself."""
    a = f.part('train-wreck', 4.5, 1.2)
    a.box((0, 45, 122, 55), FLINT)
    a.box((2, 46, 125, 49), RUST, 1)
    a.box((7, 53, 108, 59), CHAR)
    for x in (4, 51, 92, 119):
        a.dot(x, 51, 2, IRON, 2)
    for y in (57, 62):
        a.box((1, y, 13, y+2), COPPER, 2)
        a.box((2, 54, 4, 62), IRON, 2)
    # Inside: soot, fire tubes that the steam has combed apart, and what still glows on
    # the grate.
    a.poly([(36, 26), (44, 30), (52, 24), (66, 28), (80, 24), (90, 30), (110, 24), (110, 46), (36, 46)], INK, -2)
    for spine, c in (([(62, 45), (58, 30), (44, 22), (33, 26)], RUST), ([(66, 45), (62, 24), (56, 12), (45, 10)], IRON),
                     ([(70, 45), (69, 26), (64, 10), (70, 3)], RUST), ([(74, 45), (76, 24), (80, 12), (77, 5)], IRON),
                     ([(78, 45), (82, 28), (90, 14), (99, 17)], RUST), ([(82, 45), (86, 34), (92, 26), (94, 34)], IRON)):
        a.bow(spine, INK, -.5, 5)
        a.bow(spine, c, 0, 3)
        a.bow([(x-1, y-1) for x, y in spine], TIN if c == IRON else COPPER, 1, 1)
        a.dot(*spine[-1], 1, INK, 1.5)
    for x, y, r in ((57, 44, 2), (64, 45, 1), (71, 43, 2), (77, 45, 2), (84, 44, 1)):
        a.dot(x, y, r, COAL, 2)
    for x, y in ((57, 44), (71, 43), (78, 45)):
        a.dot(x, y, 0, HOT, 3)
    # The barrel to both sides of the hole, and its iron bent outwards.
    a.poly([(32, 21), (47, 21), (51, 27), (46, 33), (52, 39), (48, 46), (32, 46)], CHAR, 2)
    a.poly([(111, 21), (95, 21), (92, 28), (97, 33), (90, 38), (94, 46), (111, 46)], CHAR, 2)
    a.poly([(44, 25), (39, 11), (43, 3), (47, 12), (51, 27)], FLINT, 3)
    a.line([(43, 5), (46, 15), (49, 26)], IRON, 4, 1)
    a.poly([(93, 27), (99, 13), (107, 7), (104, 17), (99, 27)], FLINT, 3)
    a.line([(105, 9), (99, 17), (95, 27)], IRON, 4, 1)
    a.poly([(48, 46), (56, 38), (61, 40), (66, 46)], FLINT, 2)
    a.poly([(76, 46), (82, 39), (88, 41), (94, 46)], CHAR, 2)
    for x in (38, 104):
        a.box((x-2, 20, x+3, 46), COPPER, 3)
        a.box((x, 20, x+1, 45), GOLD, 3.6)
        for y in (24, 41):
            a.dot(x, y, 1, WHEAT, 4)
    a.swell(37, 33, 18, 15, 8)
    a.swell(106, 33, 16, 15, 8)
    # The cab has lost its roof and leans back.
    a.poly([(1, 19), (6, 11), (9, 17), (16, 14), (20, 18), (27, 9), (31, 17), (37, 15), (39, 46), (7, 46)], BARK, 1)
    a.poly([(6, 21), (34, 20), (35, 36), (10, 36)], RUST, 2)
    a.poly([(4, 30), (13, 21), (20, 25), (14, 35), (8, 37)], CHAR, 2.2)
    for x in (10, 23):
        a.box((x, 20, x+9, 31), INK, .5)
        a.line([(x+1, 30), (x+3, 25), (x+2, 21)], TIN, 1, 1)
    a.box((7, 33, 37, 35), COPPER, 3)
    for x in (11, 33):
        a.dot(x, 41, 2, COPPER, 3)
    a.swell(21, 28, 22, 20, 4)
    # Its face, and nobody behind it any more.
    a.oval((88, 17, 125, 55), FLINT, 2)
    a.swell(106, 36, 21, 22, 9)
    a.dot(102, 36, 13, IRON, 3)
    a.dot(102, 36, 10, CHAR, 4)
    a.dot(102, 36, 5, RUST, 4.5)
    a.poly([(105, 29), (126, 28), (127, 48), (120, 52), (107, 48)], INK, 4)
    a.line([(100, 26), (111, 23), (124, 27)], COPPER, 5, 5)
    for i in range(5):
        x = 107+4*i
        a.line([(x, 38+i//2), (x+1, 46+i//2)], CHAR, 5, 2)
    a.dot(112, 45, 1, COAL, 5)
    a.dot(119, 46, 0, COAL, 5)
    a.line([(103, 46), (110, 50), (125, 51)], IRON, 6, 3)
    a = f.part('train-funnel', 4, 1)
    a.poly([(2, 2), (30, 2), (28, 11), (23, 17), (25, 26), (6, 26), (9, 17), (4, 11)], CHAR)
    a.poly([(7, 5), (14, 5), (13, 20), (10, 17)], FLINT, 1)
    for y, x, w in ((1, 1, 30), (8, 3, 26), (17, 7, 18)):
        a.box((x, y, x+w-1, y+2), COPPER if y > 1 else GOLD, 2)
    for x in (7, 13, 19, 25):
        a.box((x, 5, x+1, 7), COPPER, 2.5)
    a.swell(16, 10, 16, 17, 7)
    a = f.part('train-dome', 4, 1)
    a.oval((2, 5, 22, 25), COPPER, 1)
    a.box((0, 15, 23, 18), GOLD, 2)
    a.box((2, 19, 22, 24), RUST, 1)
    a.dot(12, 5, 3, WHEAT, 2)
    a.line([(12, 4), (12, 0)], GOLD, 3)
    a.swell(12, 14, 11, 11, 6)
    a = f.part('train-roof', 3, 1)
    a.poly([(1, 13), (5, 6), (18, 2), (35, 3), (45, 9), (46, 14), (37, 13), (3, 16)], RED, 3)
    a.line([(3, 15), (37, 12), (45, 13)], COPPER, 4, 3)
    a.line([(12, 5), (13, 13)], RUST, 4, 1)
    a.line([(29, 3), (29, 12)], RUST, 4, 1)
    a.swell(24, 9, 24, 9, 4)
    a = f.part('train-plate', 3, 1)
    a.poly([(1, 12), (5, 5), (14, 2), (23, 4), (29, 11), (25, 9), (19, 12), (13, 9), (7, 13)], CHAR, 1)
    a.poly([(5, 8), (14, 4), (22, 6), (14, 7)], FLINT, 2)
    a.poly([(13, 2), (18, 2), (19, 11), (15, 10)], COPPER, 3)
    for x, y in ((5, 7), (10, 5), (23, 7)):
        a.dot(x, y, 1, WHEAT, 3)
    a.swell(15, 9, 15, 9, 4)
    # A block out of the roof: three courses, broken all around. It is much paler than the wall, for
    # it has to be seen in time.
    a = f.part('train-stone', 5, 1)
    a.poly([(4, 7), (8, 2), (23, 3), (26, 10), (24, 17), (19, 21), (6, 21), (2, 14)], BARK)
    for corners, c in (([(6, 6), (9, 1), (14, 1), (14, 6)], CREAM), ([(16, 1), (23, 2), (24, 6), (16, 6)], TIN),
                       ([(1, 13), (2, 8), (9, 8), (9, 13)], WHEAT), ([(11, 8), (19, 8), (19, 13), (11, 13)], TIN),
                       ([(21, 8), (26, 9), (27, 13), (21, 13)], WHEAT), ([(3, 15), (13, 15), (13, 20), (7, 21)], TIN),
                       ([(15, 15), (24, 15), (21, 20), (15, 21)], WHEAT)):
        a.poly(corners, c, 1.5)
    a.swell(14, 11, 15, 12, 5)


def paint(f):
    """Draw the Cinder fauna and machinery."""
    pickman(f)
    bat(f)
    toad(f)
    worm(f)
    engine(f)
    wreck(f)


if __name__ == '__main__':
    kit = Studio(1)
    paint(kit)
    kit.write()
