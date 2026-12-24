#!/usr/bin/env python3
"""Salt Cathedral. The singers wear the seven-note motif of the great face."""
from figpaint_b import Cast, polar, reflect

INK, GRAPE, IRIS, LILAC = '44324f', '634675', '8b72b2', 'bea6d6'
FIG, ROSE, PINK, FLESH = '98547a', 'd77c9b', 'f3b3b2', 'edc9be'
CLOUD, IVORY, MILK = 'cdd1e1', 'f7e8d5', 'effbf5'
POOL, LAKE, REED = '81d8dd', '47769a', '598a95'
GOLD, LEAF, OCHRE = 'e5aa59', 'f7d782', 'af734d'
LIGHT, DAWN, NOTE, BLUE, HALO = '*eeeeee', '*ff83a9', '*67dcfa', '*6386e2', '*eeeeee'


def crystal(a, x, y, r, length, colors, z=3, slant=0):
    """Cut a pointed salt crystal with two sloping faces and a cap."""
    p, q, t = colors
    base = (x, y)
    end = (x+slant, y+length)
    step = 1 if length > 0 else -1
    l = (x-r, y+step*r)
    h = (x+r, y+step*r)
    cut = (x+slant//3, y+step*r*2)
    a.poly([base, l, end, h], p, z)
    a.poly([h, end, cut], q, z+1)
    a.poly([l, cut, h, base], t, z+1.6)
    a.dome(x, y+length*.43, r+1, abs(length)*.54, .7*r)


def robe(f, large):
    """The small robes taper to splinters. The elders' robes carry gold organ
    pipes and a stole which forks into two points below the breast.
    """
    a = f.part('choir-robe' if large else 'singer-robe')
    cx, end, neck = a.w//2, a.h-1, 14 if large else 10
    r = cx-2
    a.poly([(cx-r, neck), (cx-4, 1), (cx+4, 1), (cx+r, neck), (cx+r-5, end-20),
            (cx+6, end-9), (cx, end-3), (cx-9, end-11), (cx-r+5, end-18)], GRAPE)
    a.dome(cx, neck+7, r+2, end*.8, r*.65)
    a.oval((1, 1, a.w-2, 2*neck+11), LILAC, 2)
    for s in (-1, 1):
        for i in (2, 1, 0):
            x = cx+s*(i*round(cx*.32)+3)
            length = end-neck-(10 if i == 2 else -2 if i == 0 else 4)
            a.poly([(cx+s*4, neck-4), (x+5*s, neck+8), (x+3*s, neck+length-18),
                    (x, neck+length-10), (x-5*s, neck+length-23)], (IRIS, FLESH, CLOUD)[i], 3)
            a.dome(x, neck+length*.43, 5, length*.51, 4)
            crystal(a, x, neck+length-29, 5 if large else 4, 25,
                    (CLOUD, POOL, MILK) if i != 1 else (PINK, FIG, IVORY), 4, -s*3)
        a.line([(cx+s*(r-2), neck-1), (cx+s*(r-7), end-25)], GOLD, 6, 3)
        a.line([(cx+s*(r-1), neck+4), (cx+s*(r-3), neck+14), (cx+s*3, neck+27)], IVORY, 6, 4)
        if large:
            a.poly([(cx+s*19, 9), (cx+s*23, 15), (cx+s*10, 44),
                    (cx+s*12, 73), (cx+s*6, 68), (cx+s*3, 36)], FIG, 6)
            a.line([(cx+s*22, 14), (cx+s*8, 42), (cx+s*10, 68)], LEAF, 7, 3)
            for y in (48, 56):
                a.line([(cx+s*5, y), (cx+s*11, y)], GOLD, 8, 2)
    a.poly([(1, neck), (cx, neck+7), (a.w-2, neck), (cx, 2*neck+11)], GRAPE, 6)
    a.line([(2, neck+1), (cx, neck*2+11), (a.w-3, neck+1)], GOLD, 7, 3)
    crystal(a, cx, neck+6, 6 if large else 4, 22 if large else 16, (LEAF, GOLD, IVORY), 8)
    a.line([(cx, neck+10), (cx, neck+16)], NOTE, 9, 3)
    if large:
        for x in range(-3, 4):
            a.line([(cx+x*4, 12-abs(x)), (cx+x*4, 24-abs(x)*2)], LEAF, 8, 2)
    a = f.part('choir-hand' if large else 'singer-hand')
    y = a.h//2
    a.oval((0, y-4, a.w-7, y+6), IVORY)
    a.dome(a.w*.43, y+1, a.w*.45, y*.7, y*.6)
    for i in (2, 1, 0):
        a.line([(6, y+2), (a.w-8, y+2+i*2), (a.w-1-i, y-4+i*4)], (MILK, FLESH, PINK)[i], 4, 3)
    a.line([(4, y), (a.w//2, y-5), (a.w//2+2, 1)], IVORY, 5, 3)
    a.line([(3, y-4), (3, y+5)], GOLD, 6, 3)
    a.disc(a.w-3, y-3, 1, NOTE, 6)


def singer(f):
    """The novice wears a pointed veil instead of a halo."""
    robe(f, False)
    for singing in (False, True):
        a = f.part('singer-sings' if singing else 'singer-head', 2.)
        a.poly([(0, 22), (3, 8), (13, 0), (23, 7), (25, 23), (13, 27)], IRIS)
        a.oval((3, 4, 22, 26), IVORY, 3)
        a.dome(13, 14, 11, 14, 8)
        a.line([(2, 13), (4, 7), (13, 2), (21, 7), (23, 13)], GOLD, 4, 3)
        a.poly([(5, 7), (13, 1), (20, 7), (13, 12)], FIG, 4)
        a.poly([(10, 7), (13, 3), (16, 7), (13, 10)], DAWN, 5)
        for x in (8, 17):
            a.arc((x-3, 9, x+3, 15), 2, 178, GRAPE, 3, 2)
            a.disc(x, 17, 1, ROSE, 3)
        a.dome(13, 15, 3, 4, 3)
        if singing:
            a.oval((9, 17, 16, 24), GRAPE, 1)
            a.oval((11, 18, 14, 23), LIGHT, 2)
        else:
            a.line([(10, 21), (15, 21)], FIG, 3, 2)


def prism(f):
    """A many-faced jewel with a large rump and a little separate eye lens."""
    a = f.part('prism-body')
    a.poly([(0, 13), (7, 3), (17, 0), (28, 6), (33, 16), (29, 23),
            (20, 28), (6, 24)], GRAPE)
    a.dome(14, 14, 16, 15, 10)
    for pts, col, height in (
            ([(0, 13), (7, 3), (13, 8), (8, 17)], POOL, 4),
            ([(7, 3), (17, 0), (20, 7), (13, 8)], IVORY, 5),
            ([(17, 0), (28, 6), (21, 13)], LILAC, 3),
            ([(8, 17), (13, 8), (20, 7), (23, 16), (16, 21)], ROSE, 6),
            ([(1, 14), (15, 21), (7, 24)], LAKE, 3),
            ([(16, 21), (22, 16), (23, 25), (19, 28)], IRIS, 4)):
        a.poly(pts, col, height)
    a.line([(3, 14), (12, 8), (19, 7)], NOTE, 5, 2)
    a.oval((19, 9, 33, 24), INK, 5)
    a.dome(26, 16, 8, 9, 7)
    a.poly([(22, 23), (26, 22), (28, 29)], MILK, 6)
    a.poly([(28, 21), (32, 20), (33, 26)], PINK, 6)
    a = f.part('prism-leg')
    a.disc(3, 4, 3, GRAPE)
    a.poly([(0, 4), (8, 0), (25, 2), (29, 4), (24, 5), (11, 7)], LILAC)
    a.poly([(7, 5), (26, 4), (11, 8)], LAKE, 3)
    a.line([(5, 4), (10, 2), (21, 3)], POOL, 4, 2)
    a.dome(12, 4, 18, 5, 4)
    a.line([(2, 3), (4, 3)], BLUE, 3, 2)
    a = f.part('prism-eye', 2.)
    a.disc(6, 6, 5, GOLD)
    a.disc(6, 6, 4, DAWN)
    a.oval((6, 3, 9, 8), LIGHT)
    a.box((7, 4, 8, 7), FIG)


def salter(f):
    """Little crab with a cube of rock salt on its back and pink eye stalks."""
    a = f.part('salter-body', 1.8)
    a.rect((1, 6, 22, 16), 4, FIG)
    a.dome(12, 11, 12, 7, 5)
    a.poly([(2, 7), (7, 2), (16, 0), (21, 5), (18, 13), (7, 14)], PINK, 3)
    a.poly([(7, 3), (16, 0), (20, 5), (11, 7)], IVORY, 4)
    a.poly([(11, 7), (20, 5), (18, 12), (10, 14)], ROSE, 4)
    for x in (3, 20):
        a.line([(x, 10), (x, 4)], FIG, 5, 3)
        a.disc(x, 4, 3, GRAPE, 6)
        a.disc(x+1, 3, 1, LIGHT, 7)
    a.line([(9, 13), (14, 13)], GRAPE, 5, 2)
    a = f.part('salter-leg')
    a.poly([(0, 1), (7, 0), (10, 5), (5, 3), (1, 5)], PINK)
    a.line([(3, 2), (7, 1)], IVORY, 3, 2)
    a.dome(4, 2, 6, 4, 3)
    a = f.part('salter-claw')
    a.poly([(0, 7), (2, 2), (7, 0), (14, 2), (8, 4), (6, 7), (14, 6), (11, 10), (3, 10)], ROSE)
    a.dome(5, 6, 6, 6, 4)
    a.line([(4, 2), (8, 1), (13, 2)], MILK, 3, 2)
    a.line([(8, 8), (12, 7)], DAWN, 3, 2)


def censer(f):
    """The smoke curls back between the bronze suspension wires."""
    a = f.part('censer')
    a.line([(3, 20), (13, 1), (22, 20)], GOLD, 2, 2)
    a.disc(13, 2, 2, OCHRE, 3)
    a.line([(13, 18), (9, 14), (17, 10), (13, 6)], BLUE, 3, 4)
    a.line([(15, 18), (11, 14), (16, 11)], NOTE, 4, 2)
    a.oval((2, 15, 23, 31), OCHRE, 3)
    a.dome(13, 23, 12, 10, 9)
    a.rect((0, 19, 25, 24), 2, GOLD, 5)
    for x in (6, 13, 20):
        a.disc(x, 22, 2, GRAPE, 6)
        a.disc(x, 22, 1, NOTE, 7)
    a.line([(4, 25), (13, 29), (21, 25)], LEAF, 4, 2)
    a.disc(13, 31, 2, NOTE, 6)


def voices(f):
    """The bass wears his beard in salt braids, the crowned singer a long
    fillet of pink gold, the treble a little cap of curls and a pearl.
    """
    robe(f, True)
    a = f.part('choir-halo', .7)
    a.arc((4, 4, 56, 56), 0, 360, HALO, 2, 2)
    for angle in range(0, 360, 20):
        a.poly([polar(30, 30, angle+d, r) for d, r in
                [(0, 20), (-5, 25), (0, 30 if angle%60 == 0 else 28), (5, 25)]], HALO, 3)
    for person in 'abc':
        for high in (False, True):
            a = f.part('choir-'+person+('-sings' if high else ''), 2.4)
            child = person == 'c'
            old = person == 'a'
            y = 24 if child else 22
            a.oval((2, 4, 37, 40), GRAPE)
            a.dome(20, 23, 18, 19, 12)
            if old:
                a.oval((2, 4, 36, 33), CLOUD, 2)
                for x in (5, 34):
                    a.oval((x-4, 12, x+4, 31), MILK, 3)
                    a.dome(x, 19, 6, 11, 4)
                for x, tip in ((8, 37), (13, 40), (26, 41), (31, 37), (20, 43)):
                    crystal(a, x, 24, 5, tip-24, (CLOUD, LILAC, MILK), 4, (20-x)//3)
            elif child:
                for angle in range(140, 407, 23):
                    x, v = polar(20, 22, angle, 15)
                    a.disc(x, v, 5, ROSE, 3)
                    a.dome(x, v, 6, 6, 4)
            else:
                for s in (-1, 1):
                    a.line([(20+s*14, 15), (20+s*16, 32), (20+s*12, 39)], GOLD, 4, 4)
                    crystal(a, 20+s*15, 24, 4, 17, (POOL, IRIS, NOTE), 5)
            a.oval((6, 10 if child else 6, 33, 39 if child else 37), FLESH if child else IVORY, 4)
            a.dome(20, 23, 14, 17, 8)
            if not old:
                if child:
                    for x, v in [(7, 17), (11, 13), (16, 11), (26, 12), (31, 16)]:
                        a.disc(x, v, 5, FIG, 5)
                        a.dome(x, v, 6, 6, 3)
                    for x in (6, 11, 30, 35):
                        a.disc(x, 12, 4, ROSE, 6)
                        a.arc((x-3, 9, x+3, 15), 15, 280, PINK, 6, 2)
                    a.disc(21, 12, 4, GOLD, 5)
                    a.disc(21, 12, 2, LIGHT, 6)
                else:
                    for x, h in ((6, 11), (13, 15), (33, 11), (26, 15), (20, 17)):
                        crystal(a, x, 17, 5, -h, (PINK, ROSE, LEAF), 5, (x-20)//4)
                    a.line([(5, 13), (20, 18), (34, 13)], GOLD, 7, 3)
                    a.disc(20, 17, 2, NOTE, 8)
            else:
                for v in (12, 15):
                    a.line([(14, v), (18, v-1), (25, v)], FLESH, 3.5, 1)
            for x in (13, 26):
                a.dome(x, y, 6, 4, -3)
                a.arc((x-5, y-6, x+5, y+1), 15, 165, GRAPE, 4, 2)
                a.oval((x-3, y+3, x+3, y+5), ROSE if child else PINK, 4)
                a.dome(x, y+5, 5, 4, 3)
                if old:
                    a.line([(x-4, y-2), (x, y-4), (x+4, y-3)], IRIS, 6, 3)
                    a.line([(x-5, y+4), (x, y+7), (x+4, y+6)], CLOUD, 5, 3)
                if person == 'b':
                    a.line([(x-4, 21), (x, 19), (x+4, 20)], FIG, 5, 2)
            a.dome(20, 24, 4, 7, 5)
            a.line([(18, y+5), (20, y+6), (22, y+5)], ROSE if child else OCHRE, 5, 2)
            if high:
                a.oval((14, y+6, 25, y+16), FIG, 4)
                a.oval((16, y+7, 23, y+15), INK, 2)
                a.oval((17, y+8, 22, y+14), LIGHT, 2)
            else:
                a.line([(15, y+10), (19, y+9), (24, y+10)], FIG, 5, 2)
            if old:
                for x in (8, 31):
                    a.line([(x, 26), (x, 31), (x+(3 if x < 20 else -3), 35)], LILAC, 6, 4)
                for x, s in [(18, -1), (21, 1)]:
                    a.line([(x, 29), (x+s*4, 28), (x+s*8, 33), (x+s*11, 32)], MILK, 7, 3)


def fractures(a, paths):
    """Branching breaks cut down through several strata of the relief."""
    for pts in paths:
        a.line(pts, FIG, .6, 2)
        a.line(pts, GRAPE, .3, 1)
        x, y = pts[1]
        a.poly([(x-2, y-1), (x+2, y-2), (x+1, y+4)], IRIS, .7)


def great(f):
    """Seven salt pipes fan from a single monumental brow. The lids follow
    the eye sockets and the jaw travels over the dark well of the mouth.
    """
    a = f.part('great-face', 2.6, .49)
    a.oval((7, 12, 168, 190), GRAPE)
    a.dome(88, 94, 82, 92, 34)
    # Pipe organ and curling volutes at the temples.
    for i in range(-3, 4):
        x = 88+i*20
        crystal(a, x, 77, 14, -77+abs(i)*8,
                ((POOL, LAKE, MILK), (PINK, FIG, IVORY), (LILAC, IRIS, CLOUD))[abs(i)%3], 4, i*5)
        a.line([(x, 65), (x+i*3, 17+abs(i)*8)], GOLD, 6, 3)
    for s in (-1, 1):
        x = 88+s*64
        a.line([(88+s*53, 52), (88+s*75, 71), (88+s*69, 118), (88+s*59, 144)], LILAC, 4, 21)
        for j in (2, 1, 0):
            u, v = x+s*(8-4*j), 79+j*25
            a.disc(u, v, 15, GRAPE, 5)
            a.disc(u, v, 13, IRIS, 6)
            a.arc((u-11, v-11, u+11, v+11), 30, 336, GOLD, 7, 4)
            a.disc(u, v, 4, POOL, 8)
            a.dome(u, v, 16, 16, 8)
        crystal(a, x+s*1, 125, 10, 42, (ROSE, FIG, LEAF), 5, -s*8)
        a.line([(x-s*1, 141), (x-s*5, 153)], NOTE, 7, 3)
    a.poly([(26, 67), (49, 39), (88, 23), (127, 39), (150, 67), (144, 126),
            (131, 161), (108, 184), (68, 184), (45, 161), (32, 126)], IVORY, 6)
    a.dome(88, 106, 62, 77, 22)
    for side in (-1, 1):
        shape = [(27, 72), (48, 43), (61, 52), (42, 73), (36, 106), (58, 137), (53, 164), (33, 128)]
        a.poly(shape if side < 0 else reflect(shape, 88), FLESH, 6)
        a.line([(88+side*60, 84), (88+side*57, 121), (88+side*39, 155)], PINK, 6, 5)
        # Deep orbits have a convex lower plane and a tangential tear channel.
        x = 88+side*32
        a.dome(x, 92, 27, 19, -13)
        a.dome(x+side*2, 115, 23, 21, 11)
        a.dome(x, 75, 29, 11, 7, side*7)
        a.line([(x-22*side, 82), (x-10*side, 72), (x+2*side, 69), (x+18*side, 73)], OCHRE, 7, 6)
        a.line([(x-20*side, 80), (x-7*side, 71), (x+4*side, 70), (x+18*side, 74)], GOLD, 8, 3)
        a.oval((x-21, 84, x+20, 104), FLESH, 5)
        a.poly([(x-21*side, 94), (x-12*side, 86), (x+5*side, 83),
                (x+20*side, 85), (x+14*side, 98), (x+3*side, 102), (x-14*side, 100)], INK, 2)
        a.line([(x+12*side, 99), (x+7*side, 110), (x+11*side, 118), (x+7*side, 138)], GOLD, 6, 3)
        a.line([(x+8*side, 116), (x+10*side, 120), (x+8*side, 128)], NOTE, 6, 3)
        a.poly([(x-15, 112), (x-2, 118), (x+12, 111), (x-1, 126)], PINK, 6)
    # The two halves of the diadem lock at the central rose.
    a.line([(19, 74), (41, 45), (63, 42), (88, 56), (113, 42), (135, 45), (157, 74)], FIG, 8, 14)
    a.line([(17, 71), (41, 43), (63, 40), (88, 54), (113, 40), (135, 43), (159, 71)], LEAF, 9, 5)
    for x, y in ((34, 57), (49, 50), (63, 52), (113, 52), (127, 50), (142, 57)):
        a.studs([(x, y)], 3, MILK, 10)
    crystal(a, 88, 29, 15, 44, (GOLD, OCHRE, LEAF), 10)
    crystal(a, 88, 37, 9, 28, (ROSE, FIG, PINK), 12)
    a.poly([(84, 49), (88, 43), (92, 49), (88, 57)], DAWN, 14)
    # The nose and bridge are in relief, not stripes of colour.
    a.dome(88, 101, 11, 31, 15)
    a.dome(88, 120, 15, 10, 10)
    a.line([(77, 120), (81, 122), (88, 129), (95, 122), (99, 120)], FLESH, 7, 4)
    for x in (79, 97):
        a.oval((x-3, 121, x+3, 124), FIG, 4)
    a.dome(88, 152, 36, 24, -9)
    a.oval((52, 134, 123, 184), FIG, 4)
    a.oval((57, 138, 118, 180), INK, 2)
    a.line([(54, 148), (71, 136), (83, 134), (88, 137), (93, 134), (106, 136), (122, 148)], ROSE, 7, 5)
    fractures(a, [[(35, 52), (46, 63), (42, 72), (58, 85)],
                  [(44, 64), (32, 68), (24, 62)],
                  [(129, 39), (120, 53), (103, 59), (105, 75), (98, 82)],
                  [(120, 53), (129, 60), (132, 70)],
                  [(35, 123), (48, 131), (60, 126), (71, 139)],
                  [(135, 92), (129, 102), (136, 112), (126, 132), (129, 145)]])
    a = f.part('great-lid')
    a.rect((0, 0, 43, 21), 7, FLESH)
    a.dome(22, 10, 23, 12, 8)
    a.arc((0, -10, 43, 16), 11, 169, GRAPE, 4, 4)
    a.arc((3, -8, 40, 12), 21, 159, GOLD, 4, 2)
    a = f.part('great-jaw')
    a.poly([(0, 1), (22, 11), (54, 14), (86, 11), (107, 1), (98, 36),
            (79, 54), (54, 65), (29, 54), (10, 36)], FLESH, 5)
    a.poly([(5, 5), (30, 10), (54, 11), (77, 10), (103, 5), (83, 38),
            (66, 52), (42, 52), (23, 38)], IVORY, 6)
    a.dome(54, 18, 52, 46, 21)
    a.dome(54, 36, 27, 18, 9)
    a.poly([(18, 2), (54, 6), (90, 2), (78, 19), (54, 24), (30, 19)], ROSE, 7)
    a.line([(20, 3), (54, 7), (88, 3)], FIG, 8, 4)
    a.line([(29, 15), (54, 21), (79, 15)], PINK, 9, 4)
    for x in range(-3, 4):
        u, v = 54+x*8, 42-abs(x)*2
        crystal(a, u, v, 4, 21-abs(x)*2, (GOLD, OCHRE, LEAF), 8, -x)
    fractures(a, [[(79, 6), (86, 16), (78, 29), (82, 42)], [(15, 34), (27, 30), (35, 39)]])


def great_hand(f):
    """Palm shown to the audience. Seven chips of gold circle the resonator."""
    a = f.part('great-hand')
    a.rect((0, 24, 57, 62), 14, FLESH)
    a.dome(29, 43, 30, 24, 16)
    for i, (x, y, u, v) in enumerate([(68, 63, 75, 75), (73, 55, 88, 60),
                                         (76, 41, 91, 37), (70, 25, 87, 13), (37, 12, 53, 5)]):
        start = (31, 32) if i == 4 else (45, 60-i*9)
        a.line([start, (x, y), (u, v)], FLESH, 3, 13)
        a.line([start, (x, y), (u, v)], IVORY, 4, 9)
        a.dome(x, y, 9, 8, 5)
        a.disc(x, y, 6, IVORY, 4)
        a.line([(x, y-4), (x+2, y+4)], GOLD, 5, 3)
        a.disc(u, v, 4, IVORY, 4)
        a.line([((x+u)//2, (y+v)//2), (u, v)], PINK, 5, 5)
        a.disc(u, v, 2, PINK, 5)
    a.oval((13, 17, 61, 65), IVORY, 4)
    a.dome(39, 42, 24, 22, 8)
    a.dome(39, 42, 15, 15, -8)
    a.disc(39, 42, 14, GOLD, 5)
    a.disc(39, 42, 11, GRAPE, 3)
    for k in range(7):
        a.disc(*polar(39, 42, k*360/7, 11), 2, LEAF, 6)
    crystal(a, 39, 34, 5, 16, (NOTE, BLUE, LIGHT), 5)
    a.rect((4, 22, 14, 64), 4, GOLD, 7)
    a.line([(7, 26), (7, 60)], FIG, 8, 3)
    fractures(a, [[(49, 52), (54, 59), (62, 56), (71, 63)], [(12, 31), (23, 35), (30, 31)]])


if __name__ == '__main__':
    figures = Cast(6)
    singer(figures)
    prism(figures)
    salter(figures)
    censer(figures)
    voices(figures)
    great(figures)
    great_hand(figures)
    figures.write()
