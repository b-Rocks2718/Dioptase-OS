#!/usr/bin/env python3
"""The Slag Foundry. Verdigris enamel, workman's brass and warning red."""
from figpaint_b import Cast, polar, reflect

IRON, GRAPHITE, SMOKE, TIN = '37374a', '53556b', '858897', 'c5c9cc'
PETROL, TILE, MINT, IVORY = '396379', '519c9a', 'abdfcb', 'f1ebd0'
OXIDE, COPPER, GOLD, LEMON = '89494a', 'ca764c', 'efae57', 'f9d680'
WINE, RED = '89383d', 'e94e3f'
HEAT, WHITE, ARC, HOT = '*ff8c33', '*fff5be', '*7adce6', '*ff4c32'


def meter(a, x, y, r, angle):
    """Ceramic pressure gauge with a red danger sector and dark needle."""
    for d, c in ((r+2, IRON), (r+1, GOLD), (r-1, IVORY)):
        a.disc(x, y, d, c, 4+(r-d)*.3)
    a.arc((x-r+2, y-r+2, x+r-2, y+r-2), 278, 344, RED, 5, 2)
    a.line([(x, y), polar(x, y, angle, r-2)], IRON, 6, 2)
    a.disc(x, y, 1, IRON, 6)
    a.dome(x, y, r+1, r+1, r*.42)


def wheel(a, x, y, r, spokes, rim, face):
    """Solid rim, visible spokes and balancing pin for rolling or turning."""
    a.disc(x, y, r, rim, 3)
    a.disc(x, y, round(.73*r), IRON, 2)
    a.disc(x, y, round(.65*r), GRAPHITE, 1)
    for i in range(spokes):
        a.line([(x, y), polar(x, y, 360*i/spokes, r*.76)], face, 4, r//6+1)
    a.disc(x, y, r//3, rim, 4)
    a.disc(x, y, r//5, GOLD, 6)
    a.dome(x, y, r, r, 5)
    a.dome(x, y, r*.36, r*.36, r*.27)
    a.disc(x, y-round(r*.82), max(1, r//11), LEMON, 5)


def kettle(f):
    """A loop handle, high pouring lip and two anxious flecks in the copper."""
    a = f.part('kettle-body', 2.5)
    a.arc((0, 1, 22, 22), 89, 300, IRON, 2, 4)
    a.arc((0, 1, 22, 22), 105, 238, GOLD, 3, 2)
    a.poly([(16, 23), (22, 14), (26, 13), (29, 5), (33, 5), (32, 14), (22, 24)], COPPER)
    a.line([(28, 5), (33, 5)], IRON, 4, 3)
    a.line([(28, 8), (32, 8)], GOLD, 4, 2)
    a.oval((4, 4, 27, 28), COPPER, 3)
    a.dome(16, 16, 13, 13, 10)
    a.dome(8, 14, 4, 4, -3)
    a.rect((6, 3, 25, 7), 2, OXIDE, 5)
    a.rect((7, 23, 25, 28), 2, OXIDE, 4)
    a.line([(7, 23), (25, 23)], GOLD, 5, 2)
    a.line([(10, 26), (22, 26)], HEAT, 4, 2)
    a.oval((11, 9, 24, 21), GOLD, 3)
    for x, sign in ((14, 1), (21, -1)):
        a.line([(x-2*sign, 12), (x+sign, 10)], OXIDE, 4, 2)
        a.oval((x-1, 13, x+1, 16), IRON, 2)
        a.box((x, 13, x+1, 15), WHITE, 3)
    a.line([(15, 20), (17, 18), (20, 19)], IRON, 3, 2)
    a = f.part('kettle-lid')
    a.oval((1, 3, 18, 8), COPPER)
    a.dome(10, 6, 10, 4, 4)
    a.box((0, 6, 19, 8), GOLD, 3)
    a.rect((7, 0, 13, 4), 2, IRON, 4)
    a = f.part('kettle-leg')
    a.line([(4, 1), (3, 10)], SMOKE, 2, 4)
    a.disc(4, 3, 3, GRAPHITE)
    a.poly([(0, 10), (7, 10), (6, 15), (1, 15)], GOLD, 3)
    a.box((0, 9, 7, 11), OXIDE, 4)
    a.dome(4, 11, 5, 5, 3)


def warden(f):
    """The one-wheeled usher has oiled his moustache for his shift."""
    a = f.part('warden-body')
    a.rect((2, 1, 35, 46), 12, PETROL)
    a.dome(19, 24, 18, 26, 13, power=2.35)
    a.poly([(6, 8), (20, 2), (31, 6), (36, 26), (33, 42), (23, 46), (19, 39), (9, 46), (2, 33)], TILE, 2)
    a.poly([(10, 3), (31, 3), (21, 24)], IVORY, 3)
    a.poly([(5, 9), (15, 4), (21, 27), (9, 17), (13, 15)], PETROL, 4)
    a.poly([(33, 17), (22, 25), (30, 6), (34, 11), (30, 14)], PETROL, 4)
    a.line([(21, 24), (20, 39)], PETROL, 3, 2)
    a.studs([(21, y) for y in (24, 31, 38)], 2, GOLD, 5, IRON)
    a.poly([(15, 6), (23, 10), (29, 6), (29, 14), (22, 11), (15, 14)], RED, 5)
    a.line([(6, 27), (13, 29)], LEMON, 4, 2)
    a.line([(6, 31), (13, 33)], ARC, 4, 2)
    a = f.part('warden-wheel')
    wheel(a, 13, 13, 12, 5, IRON, SMOKE)
    a = f.part('warden-head', 2)
    a.rect((4, 4, 24, 24), 7, COPPER)
    a.dome(14, 14, 12, 12, 8)
    a.oval((3, 0, 24, 18), GRAPHITE, 3)
    a.line([(4, 6), (23, 6)], TILE, 4, 3)
    a.rect((0, 7, 27, 10), 2, IRON, 5)
    a.disc(17, 13, 7, GOLD, 4)
    a.disc(17, 13, 6, IRON, 5)
    a.disc(17, 13, 4, WHITE, 5)
    a.disc(19, 13, 2, HEAT, 6)
    a.dome(17, 13, 8, 8, 4)
    a.poly([(3, 16), (8, 19), (16, 17), (24, 19), (27, 16), (26, 22),
            (20, 24), (16, 22), (10, 24), (4, 22)], IRON, 6)
    for x in (7, 11, 19, 23):
        a.line([(x, 20), (x, 22)], TIN, 7, 2)
    a = f.part('warden-arm')
    a.rect((0, 3, 37, 10), 3, TIN)
    a.rect((2, 1, 21, 11), 4, OXIDE, 3)
    a.dome(13, 6, 14, 6, 6)
    for x in (5, 17, 31):
        a.rect((x-2, 1, x+2, 11), 1, GOLD, 5)
    a.disc(4, 6, 5, PETROL, 6)
    a.disc(4, 6, 2, LEMON, 7)
    a = f.part('warden-hand')
    a.disc(6, 11, 6, PETROL)
    a.dome(7, 11, 8, 8, 5)
    for y in (4, 18):
        a.line([(7, 11), (11, y), (20, y)], GOLD, 3, 6)
        a.rect((14, y-3, 23, y+3), 3, OXIDE, 4)
        a.line([(15, y), (21, y)], RED, 5, 3)
        a.line([(17, y), (20, y)], HOT, 5, 2)
    a.disc(5, 11, 3, COPPER, 4)


def press(f):
    """An impatient pile driver. Its old warning sign is a raised palm."""
    a = f.part('press-body')
    a.rect((4, 5, 54, 36), 7, PETROL)
    a.dome(29, 21, 28, 18, 10, power=3)
    for x in (2, 43):
        a.rect((x, 14, x+12, 46), 4, GRAPHITE, 3)
        a.dome(x+6, 30, 7, 18, 6)
        a.rect((x-1, 32, x+13, 40), 2, GOLD, 5)
        a.studs([(x+6, 36)], 2, IRON, 6)
    a.rect((0, 9, 57, 31), 5, TILE, 4)
    a.rect((8, 0, 49, 9), 3, GRAPHITE, 3)
    for x in range(13, 48, 7):
        a.box((x, 1, x+2, 5), TIN, 4)
    a.rect((30, 10, 50, 29), 3, IVORY, 5)
    a.rect((35, 17, 46, 26), 3, RED, 6)
    for x, y in [(35, 14), (38, 12), (41, 13), (44, 15)]:
        a.box((x, y, x+1, 20), RED, 6)
    a.line([(32, 19), (37, 24)], RED, 6, 3)
    meter(a, 18, 18, 10, -68)
    a.line([(16, 32), (41, 32)], IRON, 5, 5)
    a.line([(19, 32), (38, 32)], HEAT, 5, 2)
    a = f.part('press-ram')
    a.rect((10, 0, 31, 27), 3, GRAPHITE)
    a.dome(21, 12, 12, 24, 8)
    for x in (13, 26):
        a.box((x, 1, x+2, 23), TIN, 3)
    a.rect((0, 18, 41, 39), 4, SMOKE, 4)
    a.dome(21, 29, 22, 12, 7, power=4)
    a.box((1, 22, 40, 30), IRON, 5)
    for x in range(4, 35, 10):
        a.line([(x, 30), (x+6, 22)], LEMON, 5, 4)
    a.rect((1, 33, 40, 39), 2, TIN, 6)
    a = f.part('press-leg')
    a.rect((3, 0, 12, 26), 3, SMOKE)
    a.rect((0, 1, 15, 12), 4, PETROL, 3)
    a.studs([(8, 6)], 3, GOLD, 5, GRAPHITE)
    a.dome(8, 13, 9, 17, 7)
    a.rect((0, 18, 15, 27), 2, GRAPHITE, 5)
    a.line([(2, 21), (14, 21)], TIN, 6, 3)
    a = f.part('press-vent')
    a.rect((0, 0, 17, 17), 5, GOLD)
    a.rect((2, 2, 15, 15), 4, IRON, 3)
    a.dome(9, 9, 10, 10, 6)
    for y in (5, 9, 13):
        a.line([(4, y), (13, y)], HOT, 4, 2)
        a.line([(6, y), (11, y)], WHITE, 4, 2)


def vessels(f):
    """A damascened brass bell and a short, heavily insulated pouring ladle."""
    a = f.part('snuffer')
    a.disc(25, 5, 5, GRAPHITE)
    a.disc(25, 5, 2, None)
    a.poly([(1, 38), (8, 30), (13, 12), (21, 7), (29, 7), (36, 12),
            (41, 30), (48, 38), (47, 44), (3, 44)], GOLD)
    a.dome(25, 34, 23, 33, 18)
    a.line([(14, 12), (36, 12)], COPPER, 4, 4)
    a.line([(11, 21), (25, 24), (38, 21)], OXIDE, 3, 2)
    for x, y in ((13, 25), (25, 22), (37, 25)):
        a.poly([(x-5, y+6), (x, y-6), (x+5, y+6), (x, y+9)], PETROL, 2)
        a.poly([(x-2, y+5), (x, y), (x+2, y+5), (x, y+7)], ARC, 3)
    a.rect((0, 36, 49, 44), 4, COPPER, 4)
    a.oval((1, 39, 48, 45), IRON, 1)
    a.arc((1, 37, 48, 45), 180, 360, LEMON, 5, 2)
    a = f.part('ladle')
    a.line([(5, 16), (16, 2), (24, 2), (35, 16)], SMOKE, 2, 4)
    a.rect((16, 0, 25, 6), 2, GOLD, 3)
    a.poly([(1, 12), (41, 11), (32, 26), (26, 29), (11, 29), (6, 24)], GRAPHITE)
    a.dome(20, 18, 19, 14, 12)
    a.oval((1, 10, 40, 17), HEAT, 5)
    a.line([(6, 13), (34, 13)], WHITE, 5, 2)
    a.line([(5, 17), (35, 17)], OXIDE, 5, 3)
    a.studs([(10, 20), (28, 20)], 2, GOLD, 5)
    a.line([(12, 26), (27, 26)], COPPER, 4, 3)


def furnace(f):
    """Two ranks of cast ribs around an actual open firebox. The enamel
    indicator is just above the door where the open leaf cannot cover it.
    """
    a = f.part('fore-torso', 1.35)
    a.rect((10, 4, 145, 129), 27, IRON)
    a.dome(78, 66, 71, 70, 27, power=3)
    a.poly([(2, 24), (23, 4), (132, 4), (153, 24), (148, 55), (136, 68),
            (19, 68), (6, 55)], PETROL, 3)
    a.rect((21, 8, 134, 60), 18, TILE, 4)
    a.rect((14, 108, 141, 135), 10, PETROL, 4)
    for s in (-1, 1):
        x = 78+s*53
        for j, y in enumerate((48, 66, 84, 102)):
            u = x-s*j*2
            a.line([(u+12*s, y-6), (u+5*s, y+2), (u-15*s, y+2)], GRAPHITE, 5, 13)
            a.line([(u+12*s, y-7), (u+4*s, y), (u-15*s, y)], SMOKE, 7, 7)
            a.line([(u+4*s, y+9), (u-8*s, y+9)], HEAT, 3, 3)
            a.studs([(u+4*s, y)], 2, TIN, 8, GRAPHITE)
        a.line([(x+s*4, 31), (x-s*11, 31), (x-s*19, 22), (78+s*24, 22)], GOLD, 5, 5)
        a.line([(x-s*10, 34), (x-s*13, 50)], PETROL, 5, 7)
        meter(a, x-s*10, 30, 13, -42 if s < 0 else -115)
        a.studs([(x-s*4, 119), (x-s*16, 119)], 3, TIN, 7, IRON)
    a.rect((37, 48, 118, 118), 10, IRON, 7)
    a.rect((40, 50, 115, 116), 8, COPPER, 8)
    a.rect((43, 53, 112, 114), 5, GRAPHITE, 9)
    a.box((48, 58, 107, 109), None)
    a.poly([(68, 2), (87, 2), (84, 15), (89, 21), (78, 25), (66, 21), (71, 14)], RED, 5)
    a.line([(70, 12), (85, 12)], WINE, 6, 3)
    a.rect((55, 26, 100, 49), 4, IVORY, 7)
    a.rect((58, 28, 97, 47), 3, WINE, 8)
    for line in [[(63, 32), (73, 32)], [(68, 32), (68, 43)], [(63, 43), (73, 43)],
                 [(79, 44), (79, 32), (82, 32), (90, 43), (92, 43), (92, 31)]]:
        a.line(line, IVORY, 9, 3)
    a.rect((40, 118, 115, 132), 4, IRON, 7)
    for x in range(47, 113, 9):
        a.rect((x, 121, x+4, 129), 2, HOT, 6)
    # The other side of that sign: it covers IN when the shift is over.
    a = f.part('fore-out')
    a.rect((1, 1, 48, 26), 4, IVORY, 7)
    a.rect((4, 3, 45, 24), 3, PETROL, 8)
    for line in [[(8, 7), (15, 7), (15, 20), (8, 20), (8, 7)],
                 [(20, 7), (20, 20), (28, 20), (28, 7)],
                 [(33, 7), (42, 7)], [(37, 7), (37, 20)]]:
        a.line(line, IVORY, 9, 3)
    a = f.part('fore-door')
    a.rect((1, 0, 63, 57), 4, IRON)
    a.rect((6, 5, 58, 52), 2, None)
    for x in range(9, 60, 11):
        a.box((x, 3, x+5, 54), GRAPHITE, 4)
        a.dome(x+2, 29, 3, 38, 4)
    for y in (9, 44):
        a.rect((0, y-3, 63, y+3), 2, SMOKE, 6)
        a.studs([(x, y) for x in (4, 20, 42, 59)], 2, GRAPHITE, 7)
    a.rect((51, 20, 63, 38), 3, GOLD, 7)
    a.line([(57, 24), (57, 34)], IRON, 8, 4)
    a.line([(54, 29), (61, 29)], HEAT, 8, 2)


def hardhat(f):
    """Supervisor's hard hat with a central comb, lowered visor, boiler
    respirator, and a scarlet clip-on tie caught under the grate.
    """
    a = f.part('fore-head', 2.5)
    a.rect((6, 12, 71, 58), 12, GRAPHITE)
    a.dome(39, 32, 35, 32, 19, power=2.5)
    a.rect((8, 20, 69, 51), 9, IRON, 3)
    for x in (22, 55):
        a.disc(x, 37, 13, OXIDE, 5)
        a.disc(x, 37, 11, GOLD, 6)
        a.disc(x, 37, 9, IRON, 6)
        a.disc(x, 37, 6, GRAPHITE, 7)
        a.dome(x, 37, 14, 14, 6)
    for x in (4, 73):
        a.rect((x-3, 25, x+3, 48), 3, GOLD, 5)
        a.studs([(x, 39)], 2, GRAPHITE, 6)
    a.poly([(6, 24), (10, 11), (23, 3), (53, 3), (67, 11), (71, 24)], TILE, 6)
    a.dome(39, 23, 32, 23, 12)
    a.rect((30, 0, 47, 23), 4, PETROL, 7)
    a.rect((36, 0, 41, 23), 2, GOLD, 8)
    a.line([(3, 23), (17, 22), (38, 29), (61, 22), (74, 23)], PETROL, 9, 10)
    a.line([(2, 25), (16, 25), (38, 32), (61, 25), (75, 25)], MINT, 10, 3)
    a.studs([(x, 17) for x in (16, 25, 52, 61)], 2, GOLD, 8, PETROL)
    a.poly([(38, 31), (46, 46), (40, 50), (31, 46)], SMOKE, 8)
    a.dome(39, 44, 7, 9, 7)
    a.poly([(32, 52), (45, 52), (49, 63), (39, 69), (28, 63)], RED, 5)
    a.line([(30, 58), (48, 58)], WINE, 6, 3)
    a = f.part('fore-lamp', 1.8)
    a.disc(9, 9, 8, HEAT)
    a.disc(9, 9, 7, '*ffffff', 3)
    a.rect((9, 5, 11, 12), 1, HEAT, 3)
    for hot in (False, True):
        a = f.part('fore-hot' if hot else 'fore-jaw')
        a.rect((0, 0, 55, 21), 8, IRON)
        a.rect((2, 0, 53, 18), 6, PETROL, 3)
        a.dome(28, 9, 29, 12, 8, power=3)
        a.rect((8, 1, 47, 14), 4, HOT if hot else GRAPHITE, 4)
        for x in range(12, 47, 7):
            a.rect((x, 2, x+3, 12), 1, IRON, 1)
            if hot:
                a.box((x, 2, x+3, 12), '*ffffff', 4)
            else:
                a.line([(x+1, 5), (x+1, 10)], HEAT, 2, 2)
        a.studs([(4, 8), (51, 8)], 2, TIN, 5)


def machinery(f):
    """The two hands use the same piston and flywheel assembly. Split the
    gripping hand at one pin to let the two halves describe a real bite.
    """
    a = f.part('fore-joint')
    a.rect((0, 0, 59, 59), 15, PETROL)
    a.studs([(x, y) for x in (8, 51) for y in (8, 51)], 3, TIN, 5, IRON)
    wheel(a, 30, 30, 26, 7, COPPER, GOLD)
    a.arc((9, 9, 51, 51), 185, 251, HEAT, 6, 3)
    for short in (True, False):
        a = f.part('fore-upper' if short else 'fore-lower')
        w, y = a.w-1, a.h//2
        a.rect((1, y-12, w, y+12), 11, SMOKE)
        a.dome(w/2, y, w*.55, 15, 14, power=3)
        for v in (y-6, y+6):
            a.line([(13, v), (w-13, v)], TIN, 3, 6)
        a.rect((7, y-16, 53, y+16), 8, PETROL, 4)
        a.rect((15, y-14, 47, y+14), 4, TILE, 5)
        for x in (19, 28, 37):
            a.line([(x+4, y-10), (x, y+9)], PETROL, 4, 4)
        for x in (11, 51):
            a.rect((x-3, y-16, x+3, y+16), 2, COPPER, 6)
            a.studs([(x, y-9), (x, y+9)], 2, LEMON, 7)
        a.disc(w-15, y, 15, GRAPHITE, 5)
        a.disc(w-15, y, 10, IRON, 6)
        a.disc(w-15, y, 7, GOLD, 7)
        a.dome(w-15, y, 14, 14, 7)
        a.line([(w-18, y), (w-12, y)], GRAPHITE, 7, 3)
    a = f.part('fore-hammer')
    a.rect((0, 14, 70, 47), 13, GRAPHITE)
    a.dome(23, 31, 24, 17, 13)
    a.rect((25, 3, 73, 58), 5, SMOKE, 3)
    a.dome(51, 31, 27, 31, 16, power=4)
    a.rect((53, 0, 77, 61), 5, TIN, 6)
    a.box((36, 5, 54, 56), IRON, 5)
    for y in range(8, 55, 12):
        a.line([(38, y+6), (52, y)], GOLD, 5, 5)
    a.rect((55, 1, 60, 60), 2, OXIDE, 7)
    a.line([(62, 6), (62, 56)], HEAT, 7, 3)
    a.studs([(17, 31)], 9, COPPER, 6, IRON)
    a.studs([(17, 31)], 4, GOLD, 7)
    for upper in (True, False):
        a = f.part('fore-claw-a' if upper else 'fore-claw-b')
        y = 24 if upper else 6
        for pts, c, z in [
                ([(0, 24), (4, 11), (22, 0), (47, 0), (61, 17), (54, 23), (40, 15), (27, 15), (9, 29)], GOLD, 3),
                ([(13, 19), (27, 7), (44, 5), (39, 12), (25, 13)], COPPER, 4),
                ([(41, 14), (51, 5), (61, 17), (53, 24)], TIN, 6)]:
            a.poly(pts if upper else [(x, 29-v) for x, v in pts], c, z)
        a.dome(31, 10 if upper else 19, 25, 10, 9)
        a.disc(8, y, 6, GRAPHITE, 6)
        a.studs([(8, y)], 3, GOLD, 7)
        a.line([(51, y), (58, y+(-6 if upper else 6))], HOT, 6, 3)


if __name__ == '__main__':
    figures = Cast(5)
    kettle(figures)
    warden(figures)
    press(figures)
    vessels(figures)
    furnace(figures)
    hardhat(figures)
    machinery(figures)
    figures.write()
