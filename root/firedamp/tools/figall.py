#!/usr/bin/env python3
"""A stoker's travelling kit. Keep luminous glass neutral for the game's salts."""
from math import cos, sin, tau
from figpaint_a import (Studio, INK, CHAR, FLINT, IRON, TIN, BARK, WOOD, WHEAT,
                        RUST, RED, COPPER, GOLD, CREAM, FIRE, COAL)

WHITE, GREEN, SUGAR = '!ffffff', '!62ff9c', 'e7e7e7'


def seed(a, x, y, c, z):
    """A flame shaped like a split grain, repeated on the tag and the gift."""
    a.poly([(x-3, y-2), (x-1, y-1), (x, y-5), (x+3, y-1), (x+3, y+2),
            (x, y+4), (x-3, y+2)], c, z)


def lantern(f):
    """A teardrop of glass protected by two bent cage wires."""
    a = f.part('lantern', 2.8)
    a.ring(8, 4, 4, COPPER, 1)
    a.oval((2, 7, 14, 21), CHAR)
    a.oval((4, 9, 12, 19), RUST, 1)
    seed(a, 8, 15, FIRE, 2)
    a.dot(8, 16, 1, WHITE, 3)
    for x, s in ((1, 1), (15, -1)):
        a.line([(x+3*s, 8), (x, 15), (x+3*s, 21)], COPPER, 3)
    a.poly([(0, 9), (5, 5), (11, 5), (16, 9)], GOLD, 4)
    a.box((1, 9, 15, 10), COPPER, 4)
    a.box((2, 20, 14, 23), COPPER, 3)
    a.box((3, 20, 13, 21), GOLD, 4)
    a.swell(8, 14, 8, 9, 4)
    a = f.part('link', 2)
    a.arc((0, 0, 4, 8), 0, 360, IRON, 1)
    a.line([(1, 1), (1, 4)], TIN, 2)


def vessels(f):
    """Dark powder carries a warning diamond. A bung weeps onto the honey staves."""
    for powder in (True, False):
        a = f.part('keg' if powder else 'barrel', 3.5)
        a.poly([(0, 12), (3, 4), (18, 4), (21, 11), (20, 19), (18, 23),
                (3, 23), (1, 20)], BARK if powder else WOOD)
        for x in (5, 11, 17):
            d = x-11
            a.bow([(x, 5), (x+d//2, 13), (x, 22)], WOOD if powder else WHEAT, 1, 3)
        for y in (5, 19):
            a.box((2, y, 19, y+3), FLINT, 2)
            a.box((3, y, 18, y+1), IRON, 2.7)
            for x in (5, 16):
                a.dot(x, y+1, 1, TIN, 3)
        if powder:
            a.bow([(9, 6), (7, 0), (16, 1)], WHEAT, 3)
            a.diamond(11, 13, 7, 7, RED, 3)
            a.line([(10, 9), (10, 13)], CREAM, 4, 3)
            a.dot(10, 16, 1, CREAM, 4)
        else:
            a.box((5, 1, 11, 5), BARK, 3)
            a.line([(6, 4), (12, 6), (13, 11)], INK, 4, 3)
            a.line([(7, 4), (6, 14)], INK, 4)
            a.dot(6, 15, 1, INK, 4)
        a.swell(10, 14, 12, 19, 7)
    a = f.part('bowl', 3)
    a.poly([(0, 5), (31, 5), (27, 12), (20, 14), (20, 16), (26, 17), (28, 19),
            (4, 19), (6, 17), (12, 16), (12, 13), (4, 11)], FLINT)
    a.oval((0, 0, 31, 9), IRON, 1)
    a.oval((2, 1, 29, 6), INK, -1)
    a.line([(6, 10), (14, 12), (24, 10)], COPPER, 2)
    a.box((7, 17, 25, 18), IRON, 1.5)
    a.swell(16, 8, 17, 9, 5)


def instruments(f):
    """Keep the housings identical across both states of each mechanism."""
    a = f.part('lever-base')
    a.poly([(0, 11), (0, 8), (4, 3), (17, 3), (21, 8), (21, 11)], FLINT)
    a.dot(11, 6, 6, IRON, 2)
    a.dot(11, 6, 4, INK, 0)
    for x in (3, 18):
        a.dot(x, 9, 2, COPPER, 2)
    a.swell(11, 6, 10, 8, 4)
    a = f.part('lever-arm')
    a.box((2, 4, 5, 19), TIN)
    a.dot(4, 17, 2, COPPER, 2)
    a.oval((0, 0, 7, 7), RED, 1)
    a.swell(4, 4, 4, 5, 4)
    for on in (False, True):
        a = f.part('coil-on' if on else 'coil', 3)
        for x in (5, 18):
            a.box((x-2, 0, x+2, 9), COPPER, 1)
            a.dot(x, 2, 2, GOLD, 2)
        a.box((5, 6, 18, 27), SUGAR)
        a.box((2, 5, 21, 8), SUGAR, 1)
        a.box((0, 26, 23, 31), FLINT, 1)
        a.box((2, 26, 21, 28), TIN, 2)
        for y in range(11, 26, 4):
            a.line([(3, y+1), (20, y-2)], GREEN if on else COPPER, 2, 3)
        a.swell(12, 17, 11, 20, 6)
        a = f.part('eye-open' if on else 'eye-shut', 3.5)
        a.oval((0, 0, 23, 23), COPPER)
        a.ring(12, 12, 11, GOLD, 1)
        a.dot(12, 12, 9, CHAR, 2)
        a.dot(12, 12, 7, SUGAR, 3)
        if on:
            a.oval((6, 8, 18, 16), WHITE, 4)
        for y, v in ((11, -1), (12, 1)):
            k = y+v*(5 if on else 0)
            a.poly([(3, y), (6, y+6*v), (12, y+8*v), (18, y+6*v), (21, y),
                    (17, k), (8, k)], IRON, 4)
            a.bow([(3, y), (12, k+v*3), (21, y)], FLINT, 5)
        for x in (2, 21):
            a.dot(x, 12, 2, COPPER, 5)
            a.dot(x, 12, 1, GOLD, 6)
        a.swell(12, 12, 13, 13, 7)


def keepsakes(f):
    """One mark for each reward, legible without the light of the room."""
    a = f.part('tally', 2)
    a.ring(6, 3, 3, COPPER, 1)
    a.poly([(0, 8), (3, 5), (9, 5), (12, 8), (12, 14), (9, 16), (2, 16), (0, 13)], GOLD, 2)
    seed(a, 6, 11, BARK, 1)
    a.dot(6, 13, 1, WHEAT, 2)
    a = f.part('heart', 4)
    a.poly([(0, 10), (1, 6), (6, 1), (12, 0), (16, 4), (17, 11), (12, 16), (5, 16)], FLINT)
    a.poly([(1, 7), (6, 1), (10, 2), (8, 8), (4, 11)], IRON, 1)
    a.line([(4, 3), (10, 7), (6, 11), (9, 15)], COAL, -.5, 2)
    a.line([(10, 7), (14, 5)], COAL, -.5)
    a.dot(9, 8, 1, FIRE, 0)
    a.swell(9, 8, 10, 10, 6)
    a = f.part('salt', 3, 2)
    for x, y, u in ((6, 6, 1), (14, 8, 19), (10, 0, 11)):
        a.poly([(x, 26), (u-4, y+6), (u, y), (u+4, y+6), (x+3, 22)], 'ababab', 1)
        a.poly([(x, 24), (u-4, y+6), (u, y), (u, y+8)], SUGAR, 2)
        a.line([(u, y+6), (x+1, 22)], WHITE, 3, 2)
        a.swell(x, 16, 5, 11, 3)
    a = f.part('gift', 2.5)
    for s in (-1, 1):
        ring = [(round(11+8.75*cos(t*tau/48)-4*sin(t*tau/48)),
                 round(11+s*(8.75*cos(t*tau/48)+4*sin(t*tau/48)))) for t in range(49)]
        a.line(ring, GOLD if s > 0 else COPPER, 2)
    a.dot(11, 11, 5, RUST, 2)
    seed(a, 11, 11, FIRE, 3)
    a.dot(11, 12, 1, WHITE, 4)
    a.swell(11, 11, 7, 7, 5)


def bell(f):
    """The clapper is a separate pendulum whose root stays inside the bell."""
    a = f.part('bell', 3.7)
    a.ring(15, 4, 4, IRON, 1)
    a.poly([(0, 27), (4, 22), (6, 12), (9, 7), (20, 7), (24, 12), (26, 22),
            (29, 27), (28, 30), (2, 30)], COPPER)
    a.oval((0, 24, 29, 31), GOLD, 2)
    a.oval((3, 27, 26, 30), BARK)
    for y, x in ((8, 8), (12, 5), (22, 3)):
        a.box((x, y, 29-x, y+1), GOLD, 2)
    a.diamond(15, 17, 5, 4, RUST, 1)
    a.diamond(15, 17, 2, 3, GOLD, 2)
    a.swell(15, 18, 12, 14, 8)
    a = f.part('clapper')
    a.line([(3, 1), (3, 12)], BARK, 0, 3)
    a.dot(3, 11, 3, COPPER, 1)
    a.swell(3, 11, 4, 4, 3)


def lift(f):
    """A ribbed dome on riveted channels. The diamond net stops above Wick."""
    a = f.part('cage', 2.1, strength=.42)
    # The back is laced only at the head and jambs. The two short pieces
    # of front accordion gate fold towards the sides when the cage lands.
    for x in range(-1, 40, 8):
        for s in (-1, 1):
            a.line([(x, 13), (x+8*s, 22), (x, 31), (x+8*s, 40)], INK, 0, 1)
    a.trim((a.x >= 3) & (a.x <= 32) & ((a.y < 23) | (a.x < 8) | (a.x > 27)))
    a.line([(4, 22), (31, 22)], INK, 0, 1)
    for x, s in ((2, 1), (33, -1)):
        a.box((x-1, 13, x+1, 42), FLINT, 1)
        a.line([(x-s, 13), (x-s, 42)], IRON, 2, 1)
        a.line([(x+s, 13), (x+s, 42)], INK, 0, 1)
        a.line([(x, 24), (x+8*s, 15)], IRON, 2, 2)
        for y in (17, 26, 36):
            a.box((x-2, y-1, x+2, y+1), CHAR, 2)
            a.dot(x, y, 1, COPPER, 3)
            a.dot(x, y, 0, WHEAT, 4)
    # The top of the eye touches the chain at local (18,0).
    a.ring(18, 3, 3, IRON, 2)
    a.poly([(0, 13), (5, 8), (13, 5), (22, 5), (30, 8), (35, 13)], CHAR, 1)
    for x in (3, 10, 25, 32):
        a.bow([(x, 12), ((x+18)//2, 5), (18, 5)], IRON, 2)
    a.box((14, 5, 21, 6), COPPER, 3)
    a.box((0, 12, 35, 15), CHAR, 2)
    a.box((0, 12, 35, 12), TIN, 3)
    a.box((1, 15, 34, 15), INK, 1)
    a.diamond(18, 13, 6, 5, COPPER, 3)
    a.diamond(18, 13, 4, 4, INK, 3)
    a.diamond(18, 13, 2, 3, GOLD, 4)
    a.dot(18, 13, 0, CREAM, 5)
    a.swell(18, 11, 18, 6, 2)
    a.box((0, 40, 35, 43), INK, 2)
    a.box((0, 40, 35, 40), IRON, 3)
    for x in (2, 8, 27, 33):
        for y in (14, 42):
            a.dot(x, y, 0, TIN, 4)
    for x in range(11, 26, 4):
        a.line([(x, 42), (x+1, 41)], COPPER, 3, 1)

    a = f.part('cage-front', 1.7)
    for x, s in ((2, 1), (33, -1)):
        for y in (28, 34):
            a.line([(x, y), (x+6*s, y+6)], FLINT, 1, 1)
            a.line([(x, y+6), (x+6*s, y)], IRON, 2, 1)
            a.dot(x+3*s, y+3, 0, WHEAT, 3)
        a.line([(x+6*s, 28), (x+6*s, 40)], IRON, 2)
        a.line([(x, 28), (x+6*s, 28)], COPPER, 3)
        a.dot(x+6*s, 28, 1, GOLD, 4)
        a.dot(x+6*s, 39, 1, COPPER, 3)


def hooks(f):
    """A cast trestle with a pair of volutes and a taller middle hook."""
    a = f.part('rack', 2)
    a.poly([(14, 4), (20, 4), (18, 13), (18, 22), (21, 29), (13, 29),
            (16, 22), (16, 13)], CHAR)
    a.line([(17, 8), (17, 28)], TIN, 1, 1)
    for s in (-1, 1):
        x = 17+s*12
        a.bow([(17, 15), (17+6*s, 3), (x-3*s, 1), (x+3*s, 7)], FLINT, 1)
        a.bow([(x+3*s, 7), (x+4*s, 11), (x+2*s, 11)], COPPER, 2, 1)
        a.bow([(17, 19), (17+s*5, 29), (x, 23), (x, 30)], IRON, 2, 2)
        a.bow([(17, 24), (17+s*5, 28), (x-s, 26)], INK, 1, 1)
        a.line([(17+4*s, 30), (x+3*s, 30)], CHAR, 1, 3)
        a.line([(17+4*s, 29), (x+2*s, 29)], COPPER, 2, 1)
    a.line([(1, 6), (6, 3), (17, 1), (28, 3), (32, 6)], INK, 1, 3)
    a.line([(1, 6), (6, 3), (17, 1), (28, 3), (32, 6)], TIN, 2, 1)
    for y in (11, 19, 28):
        a.box((15, y, 19, y+1), COPPER, 3)
        a.dot(17, y, 0, GOLD, 4)
    for x, y in ((7, 5), (17, 2), (27, 5)):
        a.dot(x, y, 2, BARK, 3)
        a.ring(x, y, 2, GOLD, 4, 1)
        a.dot(x, y, 0, INK, 5)
    a = f.part('brass', 1.8)
    a.poly([(0, 3), (2, 0), (4, 0), (6, 3), (6, 7), (5, 8), (1, 8), (0, 7)], BARK)
    a.poly([(0, 3), (2, 0), (4, 0), (5, 3), (5, 6), (1, 7)], WHEAT, 1)
    a.poly([(1, 3), (5, 3), (2, 6), (1, 6)], SUGAR, 1.5)
    a.line([(1, 7), (5, 7)], COPPER, 1, 1)
    a.dot(3, 1, 0, None)


def spring(f):
    """Banked coals shining through gaps between courses of broken basalt."""
    a = f.part('spring', 2.6)
    a.oval((0, 1, 39, 11), CHAR)
    a.oval((4, 2, 35, 10), COAL, 1)
    for x, y, w in ((5, 4, 5), (14, 2, 6), (24, 3, 5), (33, 4, 5)):
        a.poly([(x-w, y+1), (x-w+3, y-2), (x+w-2, y-2), (x+w, y+1)], FLINT, 1)
        a.line([(x-w+2, y-1), (x, y-2)], IRON, 2, 1)
    for x, y, w in ((9, 5, 3), (17, 4, 4), (26, 5, 5), (33, 6, 2),
                    (13, 7, 4), (23, 7, 3), (29, 8, 3)):
        a.diamond(x, y, w, 2, FIRE, 2)
        a.diamond(x-1, y, w-1, 1, BARK, 2.5)
        a.dot(x, y-1, 0, COAL, 3)
    for x, y, w in ((6, 10, 9), (16, 10, 9), (26, 10, 8),
                    (0, 5, 7), (7, 7, 8), (15, 8, 11), (26, 7, 7), (33, 5, 7)):
        a.poly([(x, y+1), (x+2, y-1), (x+w-2, y), (x+w-1, y+3),
                (x+w-3, y+5), (x+1, y+4)], INK, 2)
        a.poly([(x, y+1), (x+2, y-1), (x+w-2, y), (x+w-4, y+3),
                (x+1, y+3)], CHAR, 3)
        a.line([(x, y+1), (x+2, y-1), (x+w-3, y)], FLINT, 3.5, 1)
    a.line([(18, 8), (21, 9), (19, 11)], COAL, 2, 1)
    a.swell(20, 9, 20, 6, 3)


# Cut through a one-pixel dark seat to reveal a small glowing inlay.
# The seat also holds the negative spaces open against a bright wall.
# Use CHAR here. The darker INK has channels below the tint allowance of 124.
INLAYS = (
    ('..###..', '#######', '####..#', '####..#', '.###.#.', '..###..', '...#...'),
    ('#..#...', '##.##..', '.##.##.', '..##.##', '.##.##.', '##.##..', '#..#...'),
    ('...#...', '.#.#.#.', '..###..', '###.###', '..###..', '.#.#.#.', '...#...'),
    ('..###..', '.#...#.', '#..#..#', '#..#..#', '#..#..#', '.#...#.', '..###..'),
)


def marks(f):
    """Each device has a distinct silhouette even when all are tinted alike."""
    for i, rows in enumerate(INLAYS, 1):
        a = f.part(f'mark-{i}', 1)
        points = [(x+1, y+1) for y, row in enumerate(rows) for x, c in enumerate(row) if c == '#']
        for x, y in points:
            a.box((x-1, y-1, x+1, y+1), CHAR)
        for x, y in points:
            a.dot(x, y, 0, WHITE, 1)


# Eleven cells of cream between the enamel margins. Keep counters wide
# enough to show even under side light, especially the key and cup handle.
SIGNS = (
    # Key           Fish           Bell           Moon           Star           Anchor
    ('.####......', '...........', '....###....', '....####...', '.....#.....', '....###....'),
    ('######.....', '...........', '....###....', '..#####....', '....###....', '...##.##...'),
    ('##..##.....', '....#####..', '...#####...', '.#####.....', '....###....', '...##.##...'),
    ('##..##.....', '##.########', '..#######..', '.####......', '....###....', '....###....'),
    ('######.....', '.#######..#', '..#######..', '####.......', '###########', '...#####...'),
    ('.######....', '..######..#', '..#######..', '####.......', '.#########.', '....###....'),
    ('....####...', '.##########', '..#######..', '####.......', '..#######..', '##..###..##'),
    ('.....####.#', '##..######.', '.#########.', '.####.....#', '...#####...', '##..###..##'),
    ('......#####', '....#####..', '###########', '.######..##', '..#######..', '###.###.###'),
    ('.......##..', '...........', '....###....', '..########.', '..###.###..', '.#########.'),
    ('.......##..', '...........', '.....#.....', '....####...', '..##...##..', '...#####...'),
    # Cup           Leaf           Bird           Hand           Wheel          Spoon
    ('...........', '........###', '....#......', '....##.....', '...#####...', '....###....'),
    ('########...', '.....######', '#...##.....', '.##.##.##..', '.#########.', '...#####...'),
    ('##########.', '...########', '##..###....', '.##.##.##.#', '.##..#..##.', '...#####...'),
    ('##....#####', '..######.##', '###.###.##.', '.##.##.##.#', '##...#...##', '...#####...'),
    ('########.##', '..#####..##', '.##########', '.##########', '##..###..##', '...#####...'),
    ('########.##', '.#####..###', '...#######.', '..#########', '###########', '....###....'),
    ('.#########.', '.####..###.', '....#####..', '#.#########', '##..###..##', '....###....'),
    ('.######....', '.###..####.', '..######...', '###########', '##...#...##', '.....##....'),
    ('..####.....', '.##..####..', '.######....', '.#########.', '.##..#..##.', '.....##....'),
    ('...........', '.####......', '####.......', '..#######..', '.#########.', '.....##....'),
    ('#########..', '##.........', '##.........', '...#####...', '...#####...', '.....##....'),
)


def signs(f):
    """Match a switch to a door by silhouette. Each pair has the same chip."""
    for i, rows in enumerate(zip(*SIGNS[:11], strict=True), 1):
        badge(f, i, rows)
    for i, rows in enumerate(zip(*SIGNS[11:], strict=True), 7):
        badge(f, i, rows)


def badge(f, number, rows):
    """Fire a slightly domed cobalt tile in a narrow brass bezel."""
    a = f.part(f'sign-{number}', depth=1.4, strength=.32)
    a.poly([(2, 0), (12, 0), (14, 2), (14, 12), (12, 14), (2, 14),
            (0, 12), (0, 2)], 'cf9c51', .8)
    a.poly([(2, 1), (12, 1), (13, 2), (13, 12), (12, 13), (2, 13),
            (1, 12), (1, 2)], '30396b', .4)
    x = 3+number*5%9
    y = 0 if number%2 else 14
    a.dot(x, y, 0, None)
    a.dot(x+1, y, 0, BARK, .2)
    for v, row in enumerate(rows, 2):
        if len(row) != 11:
            raise ValueError(f'sign-{number} needs 11 pixels on row {v}, got {len(row)}')
        for u, pixel in enumerate(row, 2):
            if pixel == '#':
                a.dot(u, v, 0, 'fff3cd', .8)
    a.swell(7, 7, 10, 10, 1.4)


def paint(f):
    """Keep all luminaires within the common palette's glow allocation."""
    lantern(f)
    vessels(f)
    instruments(f)
    keepsakes(f)
    bell(f)
    lift(f)
    hooks(f)
    spring(f)
    marks(f)
    signs(f)


if __name__ == '__main__':
    kit = Studio('all')
    paint(kit)
    kit.write()
