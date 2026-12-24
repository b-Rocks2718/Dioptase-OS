#!/usr/bin/env python3
"""The Damp. Drifting nacre, oil on water and impressions of borrowed faces."""
from figpaint_b import Cast, polar

OIL, BLACK, LEAD, DUSK = '363049', '303343', '505371', '696589'
FILM, LAKE, MIST, POOL = '547e90', '579da6', '9cbed1', '9ce4e2'
PLUM, IRIS, MAUVE, CLOUD = '6f517b', '978ac2', 'b8a7cd', 'cdd5e2'
PEARL, BONE, IVORY = 'eff7f1', 'e6ddce', 'f8f1dd'
DEW, VEIN, GHOST, FROST = '*97e9ff', '*5678a8', '*b296eb', '*ddeaff'


def watcher(f):
    """A wet eye with a tall vertical pupil. Heavy folded oil seals it up."""
    a = f.part('watch-ball', 2.3)
    a.disc(19, 19, 18, CLOUD)
    a.disc(19, 19, 16, PEARL, 3)
    a.dome(19, 19, 19, 19, 16)
    for pts in [[(3, 15), (9, 19), (14, 15)], [(7, 7), (12, 11), (10, 18)],
                [(12, 32), (14, 28), (12, 24)], [(33, 11), (30, 16), (32, 22)],
                [(32, 29), (25, 27), (24, 31)], [(6, 28), (8, 24), (14, 22)]]:
        a.line(pts, VEIN, 3, 2)
    a.oval((11, 4, 32, 33), LAKE, 4)
    a.oval((13, 6, 30, 31), POOL, 4)
    a.dome(22, 19, 11, 15, 5)
    a.poly([(22, 4), (28, 15), (27, 24), (22, 33), (17, 24), (17, 14)], FILM, 5)
    a.poly([(22, 5), (26, 15), (26, 22), (22, 32), (19, 23), (19, 14)], OIL, 4)
    a.arc((13, 5, 31, 31), 109, 234, DEW, 5, 3)
    a.arc((14, 5, 31, 32), -48, 65, DEW, 5, 2)
    a.line([(23, 12), (23, 23)], BLACK, 3, 2)
    for upper in (True, False):
        a = f.part('watch-upper' if upper else 'watch-lower')
        if upper:
            a.poly([(0, 25), (5, 12), (12, 3), (21, 4), (28, 0), (39, 3),
                    (46, 12), (51, 24), (45, 27), (11, 27)], BLACK)
            a.dome(26, 20, 25, 20, 14)
            a.line([(4, 21), (12, 11), (22, 8), (37, 10), (47, 20)], PLUM, 4, 6)
            a.line([(8, 16), (23, 9), (32, 10)], FILM, 4, 3)
            a.line([(2, 26), (17, 20), (35, 21), (49, 26)], LEAD, 5, 6)
            a.line([(6, 24), (18, 22), (34, 23), (46, 25)], FILM, 6, 2)
            a.line([(14, 22), (21, 22)], VEIN, 6, 2)
        else:
            a.poly([(0, 2), (13, 0), (41, 0), (51, 3), (45, 13), (39, 16),
                    (36, 22), (32, 17), (21, 22), (10, 15)], BLACK)
            a.dome(26, 5, 27, 18, 13)
            a.line([(6, 5), (16, 12), (32, 15), (42, 10)], LEAD, 4, 4)
            a.line([(13, 9), (21, 14), (32, 15)], PLUM, 4, 3)
            a.line([(3, 2), (16, 6), (33, 6), (47, 1)], FILM, 5, 4)
            a.line([(32, 5), (41, 3)], VEIN, 5, 2)


def feeler(f):
    """Seven tips curl in on a well of dark water between the fingers."""
    a = f.part('reach-hand')
    a.oval((0, 8, 21, 22), BLACK)
    a.dome(11, 15, 12, 9, 7)
    for i, (x, y, u, v) in enumerate([(8, 4, 14, 1), (16, 3, 22, 1), (21, 6, 28, 4),
                                       (24, 11, 31, 10), (23, 16, 30, 17),
                                       (20, 21, 27, 25), (13, 23, 17, 27)]):
        a.line([(8, 12+i), (x, y), (u, v)], IRIS if i%2 else FILM, 3, 4)
        a.line([(11, 13+i), (x, y), (u, v)], BLACK, 4, 2)
        a.line([((u+x)//2, (v+y)//2), (u, v)], VEIN if i%2 else MIST, 5, 3)
    a.oval((4, 8, 19, 22), OIL, 4)
    a.arc((6, 10, 17, 20), 135, 360, FILM, 5, 2)
    a.disc(13, 15, 2, DEW, 4)
    a = f.part('reach-fist')
    a.rect((0, 4, 23, 20), 6, BLACK)
    a.dome(12, 12, 13, 12, 9)
    for y in (4, 9, 14, 19):
        a.rect((10, y-3, 25, y+3), 3, PLUM, 3)
        a.line([(12, y), (23, y+1)], FILM, 4, 3)
        a.disc(21, y, 1, VEIN, 5)
    a.line([(5, 9), (13, 4), (18, 8), (16, 13)], OIL, 5, 6)
    a.line([(8, 6), (13, 4), (17, 7)], IRIS, 6, 3)
    a.disc(16, 12, 1, DEW, 6)


def masks(f):
    """The smile moves in the wrong direction on one side. The fracture in
    the third mask starts where the corner of that smile went too high.
    """
    for mood in ('calm', 'glad', 'lost'):
        a = f.part('mask-'+mood, 2)
        a.poly([(0, 10), (7, 2), (16, 0), (27, 2), (33, 12), (31, 26),
                (24, 36), (17, 39), (10, 36), (2, 25)], CLOUD)
        a.oval((3, 2, 30, 35), BONE)
        a.dome(17, 18, 17, 20, 11)
        a.dome(17, 21, 4, 8, 5)
        a.poly([(16, 3), (21, 8), (17, 13), (13, 8)], MIST, 3)
        a.line([(16, 4), (17, 9)], VEIN, 4, 2)
        for x in (10, 23):
            a.dome(x, 16, 7, 6, -4)
            a.dome(x, 23, 5, 4, 2)
            if mood == 'lost':
                a.oval((x-4, 12, x+4, 21), OIL, 1)
                a.line([(x-1, 17), (x+1, 17)], GHOST, 2, 2)
            elif mood == 'glad':
                a.arc((x-5, 13, x+5, 23), 190, 350, OIL, 2, 3)
                a.line([(x-2, 15), (x+1, 14)], DEW, 3, 2)
            else:
                a.arc((x-5, 9, x+5, 18), 10, 170, OIL, 2, 3)
                a.line([(x-2, 18), (x+1, 18)], VEIN, 3, 2)
        a.line([(15, 23), (18, 24), (20, 23)], DUSK, 2, 2)
        if mood == 'lost':
            a.oval((12, 26, 22, 36), OIL, 1)
            a.line([(26, 2), (22, 8), (28, 14), (25, 23), (29, 27)], LEAD, .5, 2)
            a.line([(9, 21), (8, 26), (13, 32), (12, 37)], DUSK, 1, 2)
            a.line([(24, 20), (24, 26)], DEW, 3, 2)
        elif mood == 'glad':
            a.poly([(7, 23), (14, 28), (20, 29), (28, 26), (23, 32), (16, 33), (11, 30)], OIL, 1)
            a.line([(10, 26), (15, 30), (22, 30)], GHOST, 2, 2)
        else:
            a.line([(11, 29), (17, 30), (22, 29)], DUSK, 2, 2)


def borrowed(f):
    """The Damp cannot settle on a face. The owl's brow grows from a broken
    pipe crown, one lamp sits in a machine's socket and the other side weeps
    like a singer. The grille is trying to make the small masks' smile.
    """
    a = f.part('shape-mask', 3.)
    a.poly([(2, 23), (13, 15), (23, 12), (47, 11), (65, 19), (70, 33),
            (66, 60), (49, 78), (35, 85), (19, 76), (7, 59)], OIL)
    a.dome(36, 44, 34, 41, 19)
    a.dome(36, 58, 24, 25, 9)
    for x, h in ((13, 10), (24, 5), (34, 0), (45, 4), (57, 8)):
        dx = (x-35)//3
        a.poly([(x-7, 26), (x+dx-3, h), (x+dx+4, h+6), (x+6, 24)], LEAD, 3)
        a.line([(x+dx, h+5), (x, 24)], FILM, 4, 3)
        if x != 24:
            a.line([(x+dx, h+5), (x+dx+1, h+10)], VEIN, 5, 2)
    a.poly([(6, 30), (17, 17), (39, 13), (50, 22), (65, 18), (69, 42),
            (63, 52), (64, 60), (44, 79), (32, 81), (10, 62)], MIST, 4)
    a.poly([(32, 18), (45, 19), (50, 24), (65, 19), (67, 41), (58, 54),
            (62, 61), (46, 73), (37, 79), (29, 68), (37, 56), (32, 41), (41, 32)], BONE, 5)
    # A quarter of a moth's wing, the old owl's feather and a hard-hat bolt.
    a.poly([(0, 7), (18, 13), (18, 4), (31, 17), (36, 32), (27, 26), (8, 29)], CLOUD, 6)
    a.poly([(2, 15), (18, 18), (34, 30), (8, 29)], POOL, 7)
    a.line([(7, 24), (18, 23), (28, 20)], LAKE, 7, 3)
    a.poly([(48, 23), (64, 8), (71, 12), (67, 23), (56, 27)], MAUVE, 6)
    a.disc(61, 20, 5, LEAD, 7)
    a.disc(61, 20, 2, PEARL, 8)
    a.dome(61, 20, 6, 6, 4)
    a.disc(19, 39, 15, LEAD, 6)
    a.disc(19, 39, 12, FILM, 7)
    a.disc(19, 39, 10, BLACK, 4)
    for t in range(0, 360, 60):
        a.disc(*polar(19, 39, t, 13), 1, CLOUD, 8)
    a.dome(19, 39, 13, 13, -5)
    a.disc(21, 40, 7, FROST, 6)
    a.oval((20, 35, 24, 44), BLACK, 7)
    a.dome(51, 38, 14, 12, -7)
    a.dome(51, 49, 11, 9, 5)
    a.line([(42, 29), (49, 26), (56, 29), (62, 34)], PLUM, 6, 3)
    a.poly([(40, 39), (49, 33), (60, 37), (57, 43), (49, 45), (43, 44)], OIL, 2)
    a.line([(43, 41), (49, 42), (57, 39)], GHOST, 3, 3)
    a.line([(54, 42), (53, 51), (48, 57), (50, 66)], DUSK, 4, 4)
    a.line([(54, 44), (53, 50), (49, 56)], VEIN, 5, 2)
    a.dome(35, 47, 6, 12, 7)
    a.line([(35, 14), (40, 26), (33, 37), (38, 48), (34, 55), (24, 56), (18, 63)], LEAD, 2, 2)
    a.line([(33, 37), (39, 34), (44, 36)], LEAD, 3, 2)
    a.line([(17, 62), (25, 59), (37, 61), (44, 61), (51, 58)], DUSK, 5, 3)
    a.poly([(19, 63), (26, 60), (40, 62), (48, 60), (45, 67),
            (36, 69), (25, 67)], OIL, 5)
    for i, x in enumerate((24, 29, 34, 39, 44)):
        y = (62, 62, 63, 63, 62)[i]
        a.line([(x, y), (x-1, y+4)], FILM if i%2 else VEIN, 6, 2)
    a.poly([(21, 69), (29, 71), (35, 78), (43, 74), (48, 78),
            (35, 85), (25, 79)], BLACK, 6)
    a.line([(35, 72), (31, 77), (34, 81)], FILM, 7, 2)


def reaching(f):
    """An echo of the seven-fingered feeler. The open palm remembers
    the hole in the great hand, but now a second, smaller eye looks out.
    """
    a = f.part('shape-hand')
    a.rect((0, 19, 52, 55), 15, BLACK)
    a.dome(25, 38, 29, 19, 15)
    for i, (u, v, x, y) in enumerate([(26, 11, 41, 4), (48, 11, 62, 3), (61, 16, 81, 11),
                                       (67, 26, 88, 24), (68, 38, 85, 42), (58, 51, 78, 60),
                                       (42, 56, 53, 68)]):
        m = (22+abs(3-abs(3-i))*5, 23+i*5)
        a.line([m, (u, v), (x, y)], PLUM if i%2 else FILM, 3, 11)
        a.line([m, (u, v), (x, y)], OIL, 4, 7)
        a.disc(x, y, 3, LEAD, 4)
        a.dome(u, v, 8, 7, 6)
        a.line([(u-1, v-4), (u+2, v+4)], MAUVE if i%2 else MIST, 5, 3)
        a.line([((2*u+3*x)//5, (2*v+3*y)//5), (x, y)], VEIN if i%2 else IRIS, 5, 3)
        if i in (0, 3, 5):
            a.disc(x, y, 2, DEW, 6)
    a.oval((8, 14, 57, 59), OIL, 4)
    a.dome(34, 36, 25, 23, 9)
    a.dome(36, 36, 15, 12, -8)
    a.line([(8, 31), (26, 20), (41, 20), (53, 27)], LEAD, 5, 5)
    a.line([(14, 44), (27, 52), (46, 48)], PLUM, 5, 4)
    a.poly([(16, 38), (31, 25), (45, 28), (54, 34), (45, 44), (30, 47)], FILM, 4)
    a.poly([(20, 38), (32, 29), (44, 31), (51, 34), (41, 41), (32, 44)], BLACK, 3)
    a.oval((30, 30, 41, 42), GHOST, 3)
    a.oval((34, 30, 37, 41), OIL, 4)
    for x, y in ((8, 24), (15, 22), (7, 49), (19, 52)):
        a.disc(x, y, 2, LAKE, 4)


def core(f):
    """Pale, nearly neutral glass for the game's coloured light. The curl
    caught in it is an unborn salamander, the first shape the fire knew.
    """
    a = f.part('shape-heart', 2.3, .48)
    a.disc(36, 36, 35, DUSK)
    a.dome(36, 36, 36, 36, 30)
    for k in range(8):
        t = 45*k
        a.poly([polar(36, 36, t+i, r) for i, r in
                [(0, 35), (22, 32), (48, 35), (25, 22), (2, 24)]], (MIST, MAUVE, CLOUD, IRIS)[k%4], 3)
    a.oval((8, 7, 63, 65), CLOUD, 4)
    a.oval((12, 12, 59, 59), PEARL, 5)
    a.arc((13, 11, 62, 61), 56, 146, MIST, 6, 3)
    a.arc((10, 7, 62, 63), 205, 281, MIST, 6, 3)
    a.dome(36, 36, 25, 25, 6)
    a.arc((17, 17, 54, 55), 303, 177, DUSK, 5, 7)
    a.arc((17, 17, 49, 47), 121, 277, DUSK, 5, 4)
    a.poly([(30, 18), (40, 17), (35, 20), (32, 22)], DUSK, 5)
    a.oval((32, 19, 53, 35), LEAD, 6)
    a.line([(47, 31), (51, 38), (43, 45)], LEAD, 6, 6)
    a.line([(48, 36), (38, 42), (32, 38)], LEAD, 6, 3)
    a.line([(28, 50), (25, 41), (22, 39)], DUSK, 6, 3)
    a.arc((35, 22, 43, 29), 20, 170, PEARL, 6, 2)
    for x, y in [(51, 17), (54, 20), (56, 24)]:
        a.line([(47, 26), (x, y)], FILM, 7, 3)
    a.arc((13, 12, 57, 59), -15, 38, FROST, 7, 2)
    a.disc(43, 44, 2, CLOUD, 7)
    a = f.part('shape-shell')
    a.poly([(1, 6), (9, 1), (24, 0), (38, 6), (32, 15), (29, 21),
            (23, 20), (18, 23), (11, 19), (9, 13)], BLACK)
    a.dome(20, 12, 19, 13, 10)
    a.poly([(4, 7), (11, 2), (28, 2), (34, 6), (20, 8)], LEAD, 3)
    a.line([(7, 11), (14, 6), (28, 6), (33, 12)], PLUM, 4, 3)
    a.line([(12, 15), (20, 18), (31, 12)], FILM, 5, 3)
    a.poly([(15, 4), (21, 4), (25, 9), (20, 16)], DUSK, 5)
    a.line([(17, 9), (21, 12), (24, 8)], VEIN, 6, 2)
    a.disc(20, 10, 1, DEW, 7)
    a = f.part('tooth')
    a.poly([(0, 0), (12, 1), (13, 10), (9, 20), (3, 25), (5, 14)], BONE)
    a.poly([(1, 1), (8, 2), (6, 11), (4, 8)], MIST, 3)
    a.dome(7, 7, 7, 15, 7)
    a.line([(12, 10), (9, 16)], VEIN, 4, 2)


if __name__ == '__main__':
    figures = Cast(7)
    watcher(figures)
    feeler(figures)
    masks(figures)
    borrowed(figures)
    reaching(figures)
    core(figures)
    figures.write()
