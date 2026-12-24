#!/usr/bin/env python3
"""The Rime Vaults. Ice caught on fur, and the last copper of the carters."""
from figpaint_b import Cast, reflect

COAL, SLATE, DUSK, BLUE = '38354d', '535477', '707a9c', '719ed0'
RIME, SNOW, ICE, PEARL = 'bdcedc', 'f3f0e1', '99dfeb', 'd9f8fe'
COPPER, BRASS, RUST, HIDE = 'c26b43', 'f4b967', '914648', '84615a'
LIGHT, COLD, SPARK = '*defaff', '*62cdff', '*7aa2e8'


def owl(f):
    """A snowy owl in a judge's collar. The outmost flights are bars of ice."""
    a = f.part('owl-body')
    for x, y in ((5, 30), (21, 30), (13, 35)):
        a.poly([(8, 9), (19, 10), (x+4, y-2), (x, y), (x-3, y-3)], SLATE)
        a.line([(x-2, y-6), (x, y-3), (x+3, y-6)], ICE, 3, 2)
    a.oval((1, 0, 26, 28), RIME)
    a.dome(14, 14, 14, 15, 8)
    for y, xs in ((23, [10, 17]), (17, [6, 13, 20]), (11, [9, 17])):
        for x in xs:
            a.poly([(x-4, y-4), (x+4, y-4), (x+3, y), (x, y+4), (x-3, y)], SNOW, 2.8)
            a.line([(x-2, y-1), (x, y+1), (x+2, y-1)], DUSK, 3, 2)
    a.poly([(1, 9), (13, 14), (26, 9), (22, 16), (14, 21), (6, 16)], SLATE, 4)
    a.poly([(0, 5), (13, 9), (27, 5), (24, 12), (14, 17), (3, 12)], PEARL, 5)
    a.poly([(11, 16), (14, 14), (16, 16), (14, 21)], COLD, 5)
    for shut in (False, True):
        a = f.part('owl-shut' if shut else 'owl-head', 2.5)
        a.oval((1, 3, 28, 24), DUSK)
        a.dome(14.5, 13, 15, 12, 8)
        for side, x in ((-1, 8), (1, 21)):
            a.oval((x-7, 6, x+7, 22), SNOW, 3)
            a.disc(x, 13, 5, SLATE, 3.2)
            a.dome(x, 13, 6, 6, 2)
            if shut:
                a.disc(x, 13, 4, RIME, 4)
                a.arc((x-4, 9, x+4, 15), 8, 172, COAL, 4, 2)
            else:
                a.disc(x, 13, 4, LIGHT, 4)
                a.oval((x-1, 11, x+1, 15), COAL, 4)
            for pts, c, z in (
                ([(0, 2), (6, 5), (5, 0), (13, 6), (15, 12), (9, 8), (3, 8)], PEARL, 5),
                ([(1, 6), (7, 6), (14, 10), (10, 9), (4, 9)], ICE, 5.5),
                ([(1, 14), (6, 18), (4, 23)], ICE, 4)):
                a.poly(pts if side < 0 else reflect(pts, 14.5), c, z)
        a.poly([(12, 15), (14, 13), (17, 15), (15, 21)], COAL, 5)
        a.line([(14, 14), (15, 17)], BRASS, 6, 2)
    a = f.part('owl-wing')
    a.oval((0, 1, 27, 15), SLATE)
    a.dome(15, 9, 19, 10, 5, -6)
    # Spread fingers of the wing with alternating dark and light transverse bars.
    for k, (x, y) in enumerate(((11, 26), (18, 27), (26, 26), (34, 23), (41, 18), (45, 11), (44, 3))):
        u = 2+k*3
        # A turned feather must still be broad enough to carry its vane.
        a.line([(u+2, 7), (x-3, y-3)], SLATE, 1, 7)
        a.line([(u+2, 7), (x-2, y-2)], RIME, 2, 4)
        a.poly([(u, 7), (u+7, 3), (x-1, y-4), (x, y), (x-5, y-2), (u+1, 13)], SLATE, 1)
        a.poly([(u+1, 6), (u+6, 4), (x-1, y-3), (x, y), (x-4, y-3)], ICE if k%2 else RIME, 2)
        a.line([((u+x)//2, (y+9)//2), ((u+x)//2+5, (y+4)//2)], DUSK, 2, 3)
        if k in (2, 5):
            a.line([(x-3, y-3), (x-1, y-2)], SPARK, 3, 2)
    a.poly([(0, 7), (11, 1), (22, 0), (36, 3), (31, 6), (25, 7), (26, 12),
            (19, 11), (18, 16), (11, 14), (8, 18), (1, 13)], SNOW, 4)
    for x, y in [(7, 10), (14, 9), (21, 6)]:
        a.line([(x-2, y-1), (x+1, y+2), (x+3, y-2)], BLUE, 4, 2)
    a = f.part('owl-claw')
    a.oval((1, 0, 12, 8), RIME)
    a.dome(7, 4, 6, 5, 3)
    for x in (1, 6, 10):
        a.line([(x+1, 5), (x+2, 10), (x, 13)], COAL, 3, 3)
        a.line([(x+1, 6), (x+2, 9)], BRASS, 4, 2)


def drift(f):
    """The heap has borrowed a cook's battered saucepan and a knitted muffler."""
    a = f.part('drift-heap')
    a.poly([(0, 36), (3, 28), (11, 26), (24, 12), (41, 22), (49, 37)], RIME)
    for x, y, r in [(13, 26, 11), (24, 17, 16), (36, 23, 12)]:
        a.disc(x, y, r, SNOW)
        a.dome(x, y, r+1, r+1, r*.46)
    a = f.part('drift-body')
    a.poly([(0, 36), (5, 27), (13, 24), (18, 9), (34, 6), (47, 32), (49, 37)], RIME)
    for x, y, r in [(13, 28, 9), (36, 26, 10), (23, 20, 18), (28, 22, 14)]:
        a.disc(x, y, r, SNOW)
    a.dome(24, 22, 20, 21, 11)
    a.dome(11, 30, 10, 9, 5)
    a.dome(38, 31, 11, 10, 6)
    a.oval((16, 6, 38, 17), COAL, .4)
    a.dome(27, 11, 12, 6, -4)
    for x, y in [(19, 9), (24, 10), (33, 9)]:
        a.poly([(x, y-2), (x+4, y-2), (x+2, y+4)], ICE, 2.5)
    a.line([(11, 12), (20, 17), (32, 19), (42, 15)], RUST, 4, 7)
    a.line([(11, 11), (20, 16), (32, 18), (41, 14)], COPPER, 5, 4)
    for x in (16, 23, 35):
        a.line([(x, 14 if x == 16 else 16), (x-1, 19 if x == 16 else 21)], BRASS, 5, 2)
    a.poly([(15, 15), (20, 18), (14, 30), (7, 27)], RUST, 5)
    for i in (0, 5):
        a.line([(10+i, 27+i//3), (8+i, 31+i//3)], COPPER, 5, 3)
    a.line([(10, 23), (16, 26)], BRASS, 5, 2)
    a.disc(15, 17, 4, COPPER, 6)
    a.studs([(30, 26), (29, 32)], 2, SLATE)
    a = f.part('drift-head', 2)
    a.oval((2, 6, 28, 25), SNOW)
    a.dome(15, 16, 14, 11, 7)
    a.line([(1, 5), (15, 10)], HIDE, 2, 4)
    a.poly([(6, 9), (10, 0), (17, 2), (22, 0), (26, 3), (25, 13)], SLATE, 3)
    a.dome(17, 7, 11, 7, 3)
    a.line([(5, 9), (27, 12)], COPPER, 4, 4)
    a.line([(10, 2), (16, 4), (21, 2)], RIME, 4, 2)
    for x, y in [(10, 16), (23, 17)]:
        a.disc(x, y, 3, COAL, 3)
        a.disc(x+1, y, 1, COLD, 4)
    a.poly([(15, 19), (19, 17), (26, 22), (16, 22)], COPPER, 5)
    a = f.part('drift-arm')
    a.line([(2, 9), (14, 6), (25, 9)], HIDE, 2, 5)
    a.line([(10, 7), (16, 2)], HIDE, 2, 3)
    a.line([(3, 7), (12, 5)], ICE, 3, 2)
    a.disc(3, 8, 3, DUSK)
    a.disc(24, 7, 7, SNOW)
    a.dome(24, 7, 8, 8, 6)
    a.disc(21, 4, 4, RIME, 4)
    a.line([(25, 2), (27, 6)], ICE, 3, 2)


def ram(f):
    """Runner, whiskers and raised flukes point opposite the long ice prow."""
    a = f.part('ram-body')
    a.poly([(0, 2), (8, 4), (11, 10), (13, 6), (18, 7), (15, 15), (6, 16)], SLATE)
    a.line([(1, 5), (9, 11), (15, 10)], ICE, 3, 3)
    a.poly([(2, 13), (13, 10), (29, 4), (43, 8), (45, 21), (11, 22)], DUSK)
    a.oval((11, 5, 42, 22), RIME)
    a.oval((24, 1, 45, 19), SLATE)
    a.dome(22, 14, 18, 9, 6)
    a.dome(35, 10, 12, 10, 7)
    a.poly([(27, 12), (18, 11), (19, 16), (11, 20), (24, 19)], SLATE, 4)
    a.line([(28, 4), (26, 12), (30, 19)], COPPER, 3, 3)
    a.oval((33, 10, 47, 18), SNOW, 4)
    a.disc(45, 12, 2, COAL, 5)
    a.disc(36, 8, 2, LIGHT, 4)
    for y in (14, 17):
        a.line([(39, 13), (48, y)], RIME, 4, 2)
    a.poly([(0, 17), (12, 19), (38, 19), (49, 14), (45, 22), (40, 24), (7, 24)], ICE, 2)
    a.line([(5, 21), (39, 21), (46, 18)], BLUE, 3, 2)
    a.line([(8, 24), (39, 24)], PEARL, 4, 2)
    a.line([(26, 21), (36, 21)], SPARK, 3, 2)
    a = f.part('ram-horn')
    a.disc(6, 10, 6, DUSK)
    a.dome(6, 10, 7, 7, 4)
    a.poly([(2, 10), (3, 0), (8, 5), (12, 2), (11, 9)], ICE, 3)
    a.poly([(6, 8), (23, 1), (19, 10), (14, 14), (6, 14)], PEARL, 3)
    a.poly([(9, 12), (22, 3), (19, 10), (14, 14)], BLUE, 4)
    a.line([(12, 10), (19, 6)], COLD, 4, 2)
    a.studs([(6, 11)], 3, COPPER, 4, SLATE)
    a.disc(6, 11, 1, BRASS, 6)


def hound(f):
    """A deep-breasted racing dog with a swept ice mane and rattling flanks."""
    a = f.part('hound-body')
    a.poly([(0, 12), (4, 6), (18, 7), (30, 3), (45, 7), (38, 22),
            (28, 23), (16, 17), (3, 20)], COAL)
    a.oval((0, 7, 16, 21), SLATE)
    a.oval((20, 5, 43, 23), SLATE)
    a.dome(9, 14, 10, 8, 6)
    a.dome(30, 13, 16, 11, 8)
    for x, y in [(8, 5), (16, 4), (23, 2), (31, 0), (37, 1)]:
        a.poly([(x-4, y), (x+5, y+5), (x+6, 12), (x-2, 9)], BLUE, 2.5)
        a.poly([(x-4, y), (x+5, y+5), (x+2, y+7)], ICE, 3)
    for x in (18, 24, 30):
        a.line([(x, 10), (x+3, 12), (x+4, 18)], RIME, 4, 3)
        a.line([(x+3, 13), (x+4, 16)], SPARK, 4, 2)
    a.line([(35, 5), (39, 12), (38, 20)], COPPER, 4, 4)
    a.studs([(39, 13)], 2, BRASS, 5)
    a = f.part('hound-head', 2.5)
    a.poly([(0, 2), (11, 7), (12, 0), (18, 10), (28, 11), (27, 17), (4, 19),
            (1, 20), (4, 13)], SLATE)
    a.oval((0, 6, 17, 19), SLATE)
    a.dome(9, 12, 10, 9, 7)
    a.dome(20, 13, 10, 5, 4)
    a.poly([(2, 4), (10, 7), (7, 10)], ICE, 3)
    a.poly([(5, 11), (15, 9), (19, 13), (10, 14)], COAL, 3)
    a.line([(10, 10), (15, 12)], LIGHT, 4, 2)
    a.poly([(13, 14), (20, 12), (28, 12), (26, 16), (17, 16), (9, 19)], RIME, 3)
    a.disc(27, 12, 2, COAL, 4)
    a.line([(12, 17), (26, 16)], COLD, 4, 2)
    for x in (16, 23):
        a.poly([(x-1, 15), (x+2, 15), (x, 20)], PEARL, 5)
    a = f.part('hound-jaw')
    a.poly([(0, 0), (18, 1), (16, 6), (1, 8)], SLATE)
    a.dome(9, 4, 11, 5, 3)
    a.line([(3, 2), (17, 2)], ICE, 3, 2)
    a.line([(7, 1), (13, 1)], COLD, 4, 2)
    a = f.part('hound-leg')
    a.oval((0, 0, 8, 12), SLATE)
    a.dome(4, 6, 5, 7, 4)
    a.line([(5, 4), (2, 13), (4, 20)], DUSK, 3, 5)
    a.line([(3, 12), (4, 18)], ICE, 3, 2)
    a.rect((2, 19, 9, 23), 2, SLATE)
    a.box((7, 21, 9, 23), RIME, 3)
    a = f.part('hound-tail')
    a.poly([(0, 3), (6, 1), (15, 4), (23, 0), (20, 7), (11, 10), (0, 8)], SLATE)
    a.dome(10, 6, 13, 5, 4)
    a.poly([(12, 3), (23, 0), (20, 7), (16, 10)], ICE, 3)
    a.line([(14, 6), (19, 4)], PEARL, 4, 2)
    a = f.part('icicle')
    a.poly([(0, 1), (5, 0), (11, 2), (9, 19), (5, 37), (1, 17)], ICE)
    a.poly([(2, 6), (8, 2), (6, 32)], BLUE, 3)
    a.dome(5, 10, 6, 25, 4)
    a.line([(8, 7), (7, 19)], PEARL, 4, 2)
    a.line([(2, 17), (6, 13)], COLD, 4, 2)


WOOL, DENIM, HEM, SUEDE = '7a97af', '476581', '98b7c6', 'a97a56'
ROSE, SKIN, CLAY, HAIR = 'dc886c', 'e5b088', 'b96e56', 'c5ad94'


def tam_face(f, asleep, blink=False):
    """The carter has a long two-pronged beard and a knitted cap. Give him
    the same crow's feet after the thaw, but lift the ends of the moustache.
    """
    skin, cheek, nose, hair, beard = ((SKIN, ROSE, CLAY, HAIR, SNOW) if asleep
                                     else (HEM, BLUE, DUSK, RIME, PEARL))
    a = f.part('tam-sleeps' if asleep else 'tam-blink' if blink else 'tam-head', 2.9)
    a.oval((3, 4, 50, 54), hair)
    a.rect((9, 9, 51, 47), 13, skin)
    a.dome(30, 28, 23, 24, 13)
    a.oval((2, 24, 12, 37), cheek, 3)
    a.arc((4, 27, 10, 34), 105, 320, nose, 3, 2)
    a.dome(7, 31, 6, 8, 4)
    # Three locks fall over the scarf. The mouth is carved into the beard.
    for x, y, r in [(10, 48, 7), (46, 51, 7), (19, 56, 10), (38, 56, 10), (28, 59, 9)]:
        a.poly([(x-r, 32), (x-1, 38), (x+r, 34), (x+r-2, y-5),
                (x, y), (x-r+2, y-6)], hair, 3)
        a.poly([(x-r+2, 35), (x+3, 38), (x-1, y-2), (x-4, y-6)], beard, 4)
        a.dome(x, (y+34)/2, r, (y-30)/2, 3)
    for x in (20, 43):
        a.oval((x-6, 29, x+6, 36), cheek, 2)
        a.dome(x, 32, 7, 6, 3)
        a.arc((x-5, 23, x+5, 31), 28, 150, nose, 1, 2)
        if asleep or blink:
            a.arc((x-5, 21, x+5, 28), 12, 168, HIDE if asleep else SLATE, 2, 2)
        else:
            a.oval((x-5, 23, x+5, 29), SLATE, 1)
            a.oval((x-3, 24, x+4, 28), LIGHT, 2)
            a.box((x, 25, x+2, 28), SLATE, 2)
    a.line([(13, 23), (18, 20), (25, 19)], beard, 5, 4)
    a.line([(38, 19), (44, 20), (49, 23)], beard, 5, 4)
    a.line([(28, 21), (26, 27)], nose, 2, 2)
    a.line([(36, 22), (38, 28)], nose, 2, 2)
    a.oval((23, 29, 40, 37), cheek, 6)
    a.dome(32, 30, 9, 9, 6)
    a.oval((25, 34, 28, 36), nose, 6)
    a.oval((36, 34, 39, 36), nose, 6)
    lip = 40 if asleep else 45
    a.line([(23, lip), (30, 43), (35, 43), (42, lip)], HIDE if asleep else SLATE, 3, 3)
    for x, s in [(32, -1), (33, 1)]:
        a.poly([(x, 37), (x+s*8, 35), (x+s*15, lip-3), (x+s*18, lip-5),
                (x+s*16, lip+1), (x+s*10, lip+2), (x+s*5, 41), (x, 40)], beard, 7)
        a.dome(x+s*8, 39, 9, 4, 3)
    if not asleep:
        for x, y in [(9, 43), (17, 48), (42, 47)]:
            a.poly([(x-3, y-4), (x+2, y-3), (x, y+9)], ICE, 6)
            a.line([(x-1, y), (x, y+4)], SPARK, 6, 2)
    a.poly([(2, 23), (5, 12), (14, 3), (28, 0), (42, 3), (51, 10), (50, 16)], RUST, 4)
    a.dome(28, 11, 25, 11, 6)
    a.line([(4, 18), (16, 12), (36, 10), (50, 14)], COPPER, 6, 8)
    for x, y in [(8, 16), (14, 13), (20, 12), (26, 11), (32, 11), (39, 11), (45, 13)]:
        a.line([(x-1, y-2), (x+1, y+2)], RUST, 7, 2)
    a.poly([(3, 11), (9, 9), (13, 14), (10, 21), (5, 25), (0, 18)], DUSK, 6)
    a.studs([(7, 16)], 3, BRASS, 7)


def tam_coat(f):
    """Deep overlapping lapels, a checked scarf and a carter's shoulder belt.
    The shovel on his belt is the same old trade mark as his tally.
    """
    a = f.part('tam-body', 1.45)
    a.poly([(0, 34), (8, 18), (24, 12), (52, 4), (99, 14), (115, 27), (116, 56),
            (105, 66), (110, 101), (93, 107), (65, 103), (46, 107), (7, 103), (11, 67)], DENIM)
    a.dome(57, 54, 57, 59, 26, power=2.6)
    a.dome(68, 68, 39, 37, 9)
    a.poly([(8, 28), (39, 19), (64, 51), (63, 103), (9, 100), (17, 66)], WOOL, 2.5)
    a.poly([(74, 43), (94, 18), (110, 30), (101, 60), (106, 99), (70, 104)], WOOL, 2.5)
    for x, d in [(10, 1), (106, -1)]:
        a.line([(x, 35), (x+8*d, 52), (x+7*d, 74)], DENIM, 1, 4)
        a.line([(x+12*d, 46), (x+20*d, 56), (x+12*d, 65)], DENIM, 2, 3)
    a.line([(58, 40), (64, 63), (63, 102)], DENIM, 4, 14)
    a.studs([(64, y) for y in (54, 67, 95)], 3, BRASS, 5, SLATE)
    a.poly([(18, 9), (49, 5), (66, 51), (36, 39), (41, 34), (27, 30)], HEM, 5)
    a.poly([(107, 16), (86, 5), (68, 51), (93, 36), (88, 32), (101, 27)], HEM, 5)
    a.line([(27, 16), (38, 24), (61, 46)], RIME, 6, 4)
    a.line([(101, 16), (86, 26), (71, 45)], RIME, 6, 4)
    a.line([(23, 17), (38, 49), (83, 82)], HIDE, 6, 12)
    a.line([(26, 16), (41, 47), (86, 80)], SUEDE, 6, 3)
    a.line([(8, 78), (58, 83), (108, 76)], HIDE, 6, 15)
    a.line([(10, 73), (59, 78), (106, 71)], SUEDE, 7, 2)
    a.rect((53, 74, 78, 91), 4, BRASS, 8)
    a.rect((57, 78, 74, 87), 2, HIDE, 7)
    a.line([(69, 82), (78, 82)], BRASS, 8, 3)
    a.rect((19, 67, 47, 96), 5, SUEDE, 7)
    a.rect((17, 68, 48, 80), 4, HIDE, 8)
    a.dome(33, 83, 17, 15, 6, power=3)
    a.line([(27, 75), (36, 85)], BRASS, 9, 3)
    a.poly([(31, 85), (38, 79), (42, 86), (41, 90), (36, 90)], BRASS, 9)
    a.arc((22, 71, 29, 78), 45, 330, BRASS, 9, 2)
    for x, y in [(26, 45), (47, 55), (83, 57)]:
        a.line([(x-3, y-4), (x, y+7)], HEM, 4, 2)
    # The two ends of the scarf hang unevenly over one side of the coat.
    a.poly([(77, 20), (95, 23), (90, 39), (100, 61), (80, 65), (74, 43)], RUST, 8)
    a.dome(85, 42, 11, 24, 4, -12)
    for x, y in [(81, 64), (87, 63), (93, 62), (98, 60)]:
        a.line([(x, y-4), (x+1, y+5)], COPPER, 8, 3)
    for y in (43, 52):
        a.line([(77, y+3), (94, y)], BRASS, 9, 3)
    a.oval((21, 0, 99, 32), RUST, 7)
    a.line([(26, 12), (48, 23), (71, 25), (97, 13)], COPPER, 9, 12)
    a.dome(61, 17, 40, 17, 8)
    for x, y in [(33, 16), (45, 21), (57, 24), (69, 24), (81, 20), (92, 15)]:
        a.line([(x-2, y-5), (x+2, y+5)], RUST, 10, 4)
    a.line([(30, 21), (53, 31), (72, 31), (97, 19)], BRASS, 9, 2)


def tam_limbs(f):
    """Padded sleeves, split thumb gauntlets and a high snow boot."""
    for fore in (False, True):
        a = f.part('tam-fore' if fore else 'tam-upper')
        a.rect((0, 3, a.w-1, 33), 15, DENIM)
        a.rect((2, 1, 68, 31), 15, WOOL, 3)
        a.dome(37, 17, 39, 18, 15, power=2.7)
        for x in ((15, 26, 37) if fore else (34, 45, 56)):
            a.line([(x+5, 2), (x, 13), (x+4, 30)], DENIM, 1.7, 3)
            a.dome(x+6, 17, 6, 15, 3, -8)
        if fore:
            a.rect((49, 0, 67, 35), 6, RIME, 5)
            a.line([(51, 4), (49, 16), (53, 31)], HEM, 6, 4)
            a.rect((44, 1, 51, 34), 3, HIDE, 6)
            a.studs([(48, 8), (48, 23)], 2, BRASS, 8)
            a.line([(53, 12), (58, 17), (54, 22)], SPARK, 7, 2)
        else:
            a.rect((5, 3, 29, 32), 10, DENIM, 4)
            a.disc(17, 17, 10, SUEDE, 5)
            a.disc(17, 17, 7, HIDE, 6)
            a.line([(11, 17), (22, 17)], BRASS, 7, 2)
            a.line([(17, 11), (17, 23)], BRASS, 7, 2)
    for fist in (False, True):
        a = f.part('tam-fist' if fist else 'tam-hand')
        a.rect((0, 11, 24, 33), 9, HIDE)
        a.rect((9, 6 if fist else 11, a.w-1, 37), 12, SUEDE, 3)
        a.dome(25, 22, 23, 18, 15, power=2.6)
        if fist:
            for i in range(3):
                a.line([(30, 13+i*7), (39, 14+i*7)], HIDE, 2, 2)
            a.line([(15, 13), (25, 8), (33, 14)], HIDE, 6, 13)
            a.line([(15, 12), (25, 7), (33, 13)], SUEDE, 7, 9)
            a.dome(25, 10, 12, 7, 5)
        else:
            a.line([(14, 20), (20, 6)], SUEDE, 5, 11)
            a.disc(20, 6, 5, SUEDE, 5)
            a.dome(18, 12, 7, 12, 6, 20)
            a.line([(22, 32), (36, 32), (41, 28)], HIDE, 3, 2)
        a.rect((3, 8, 12, 35), 3, RUST, 5)
        a.line([(8, 10), (8, 33)], COPPER, 5, 3)
        a.disc(8, 21, 2, BRASS, 6)
    a = f.part('tam-leg')
    a.rect((0, 0, 39, 63), 15, DENIM)
    a.dome(20, 29, 21, 36, 15, power=2.5)
    a.rect((6, 10, 36, 33), 9, WOOL, 3)
    a.dome(22, 20, 17, 14, 6)
    for y in (18, 23):
        a.line([(24, y), (32, y+2)], DENIM, 3, 2)
    a.rect((3, 37, 36, 80), 7, HIDE, 4)
    a.rect((1, 35, 38, 46), 4, RIME, 6)
    a.rect((4, 62, 45, 83), 8, SUEDE, 6)
    a.rect((2, 76, 45, 85), 3, SLATE, 7)
    a.dome(20, 58, 18, 23, 11)
    a.dome(30, 72, 17, 10, 7)
    a.line([(6, 50), (34, 57)], SUEDE, 6, 6)
    a.rect((19, 49, 30, 59), 2, BRASS, 7)
    a.box((22, 52, 27, 56), HIDE, 7)
    for x in range(6, 43, 9):
        a.box((x, 81, x+3, 85), COAL, 6)


def tam_ice(f):
    """Interlocked translucent-looking plates with a few luminous fractures."""
    for slab, tips in [('a', [(1, 16), (16, 0), (31, 10), (48, 2), (68, 19)]),
                       ('b', [(2, 21), (17, 8), (34, 0), (51, 12), (72, 4), (88, 13), (102, 9)]),
                       ('c', [(0, 10), (13, 0), (24, 14), (38, 3), (49, 12), (61, 2)])]:
        a = f.part('tam-ice-'+slab)
        for i, (x, y) in enumerate(tips):
            u, v = int(x*.7+a.w*.15), a.h-1-(i*11)%13
            r = 11 if slab == 'c' else 15
            a.poly([(x, y), (u+r, v-19), (u+6, v-4), (u-4, v), (u-r, v-19)], BLUE)
            a.poly([(x, y), (u-1, v-12), (u-4, v), (u-r, v-19)], ICE, 3)
            a.line([(x, y), (u+2, v-15)], RIME, 4, 2)
            a.dome(u, v-16, r, 17, 5)
            if i%2:
                a.line([(u-8, v-23), (u+5, v-18), (u+1, v-12)], COLD, 4, 2)


if __name__ == '__main__':
    figures = Cast(4)
    owl(figures)
    drift(figures)
    ram(figures)
    hound(figures)
    tam_coat(figures)
    tam_face(figures, False)
    tam_face(figures, True)
    tam_face(figures, False, blink=True)
    tam_limbs(figures)
    tam_ice(figures)
    figures.write()
