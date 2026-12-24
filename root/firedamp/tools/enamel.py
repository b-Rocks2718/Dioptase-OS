"""Hand-set 12-bit sprite enamels. All cuts fall on pixel centres. Work at
sprite resolution throughout so a highlight can be exactly one dot wide.
"""
from math import pi, tau

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

from paint import curve, spoke

NIGHT, RUST, MID, BRASS, HONEY, IVORY = '#112', '#632', '#a54', '#e94', '#fd7', '#ffe'
COLD, STEEL, GLASS = '#335', '#658', '#add'
# Deepest fractures, shadow, body, hot plane, light, white core.
FIRES = [
    ('#412', '#922', '#f42', '#f82', '#fd5', '#ffb'),
    ('#132', '#165', '#1b7', '#3f9', '#bf8', '#ffa'),
    ('#401', '#911', '#d13', '#f35', '#f96', '#fec'),
    ('#431', '#a61', '#fa0', '#fd0', '#ff6', '#ffb'),
    ('#314', '#638', '#a4e', '#d6f', '#fbf', '#fef'),
    ('#335', '#769', '#baa', '#eee', '#ffc', '#fff'),
    ('#125', '#258', '#59c', '#6ef', '#aff', '#fff'),
    ('#114', '#328', '#34d', '#36f', '#7bf', '#bff'),
]


def edged(im):
    """Put a keyline outside a silhouette, leaving the intended cutouts open."""
    key = Image.new('RGBA', im.size, '#112')
    key.putalpha(im.getchannel('A').filter(ImageFilter.MaxFilter(3)))
    key.paste(im, (0, 0), im)
    return key


def plume(d, x, base, w, h, colours, lean=0):
    """A tall lick and two shorter tongues drawn around a shared white seed."""
    def bit(layer, path):
        """Skew only the high points to keep the root seated on its support."""
        pts = [(round(x+u*w/20-lean*v/20), base+round(v*h/20)) for u, v in path]
        d.polygon(pts, colours[layer])
    bit(2, [(-6, 0), (-10, -6), (-9, -14), (-6, -10), (-3, -14), (-2, -20),
            (4, -15), (6, -8), (10, -13), (10, -6), (6, 0)])
    bit(3, [(-6, 0), (-8, -8), (-5, -6), (0, -17), (3, -12), (3, -5), (9, -9), (5, 0)])
    bit(4, [(-4, 0), (-5, -6), (-2, -4), (1, -12), (5, -3), (4, 0)])
    bit(5, [(-2, 0), (0, -6), (3, -1), (2, 0)])


def life():
    """Two stacked sprites. The clear centre lets the gauge underneath show."""
    im = Image.new('RGBA', (32, 64))
    d = ImageDraw.Draw(im)
    d.ellipse((10, 1, 21, 11), outline=MID, width=3)
    d.arc((10, 1, 21, 11), 165, 325, HONEY, 2)
    d.line([(12, 3), (14, 2), (17, 2)], IVORY)
    d.rounded_rectangle((4, 11, 27, 56), 4, NIGHT)
    # Front reflections are confined to two narrow strips outside the gauge.
    for x, s in [(4, 1), (27, -1)]:
        d.line([(x, 13), (x, 52)], BRASS, 2)
        d.line([(x, 15), (x, 50)], HONEY if s > 0 else MID)
        d.line([(x+s*2, 15), (x+s*2, 53)], '#346')
        d.line([(x+s*2, 18), (x+s*2, 30)], '#7ad')
        d.line([(x+s*3, 19), (x+s*3, 23)], '#bee')
        d.line([(x+s*3, 46), (x+s*3, 49)], '#d65')
        for j in (20, 28, 36, 44):
            d.rectangle((x-2, j-1, x+1, j+1), RUST)
            d.line([(x-2, j-1), (x+1, j-1)], BRASS)
            d.point((x-1, j-1), IVORY)
    # Vent slots under the crown and the rolled lips of the oil reservoir.
    d.polygon([(2, 13), (9, 8), (22, 8), (29, 13)], MID)
    d.line([(3, 12), (10, 8), (21, 8)], HONEY, 2)
    d.line([(8, 9), (14, 9)], IVORY)
    for i in range(8, 24, 3):
        d.rectangle((i, 11, i+1, 12), NIGHT)
    d.polygon([(3, 53), (28, 53), (25, 60), (21, 62), (9, 62), (5, 59)], RUST)
    d.rectangle((6, 55, 25, 59), MID)
    d.rectangle((8, 55, 16, 59), BRASS)
    for j in (13, 52, 60):
        d.rounded_rectangle((2, j, 29, j+2), 1, RUST)
        d.line([(3, j), (28, j)], BRASS)
        d.line([(6, j), (18, j)], HONEY)
        d.line([(7, j), (10, j)], IVORY)
        d.point((25, j), HONEY)
    d.ellipse((11, 53, 20, 62), RUST, HONEY)
    d.ellipse((13, 54, 18, 60), NIGHT)
    d.polygon([(13, 58), (16, 55), (18, 58), (16, 60)], '#fa4')
    d.point((16, 59), IVORY)
    im = edged(im)
    im.paste((0, 0, 0, 0), (8, 16, 24, 52))
    return im


def stone(d, x, y, tip, half, colours):
    """One long prism split lengthwise, bevels meeting off-centre at the crown."""
    u, v = tip
    a, b, c, e, f, g = colours
    d.polygon([(x-half, y-2), (u-half, v+5), (u, v), (u+half, v+4),
               (x+half, y-3), (x, y)], b)
    d.polygon([(u-half, v+5), (u, v), (u+1, v+7)], g)
    d.polygon([(u, v), (u+half, v+4), (u+1, v+7)], e)
    d.polygon([(u-half, v+5), (u+1, v+7), (x, y-1), (x-half, y-2)], c)
    d.line([(u-half, v+5), (x-half, y-2)], f)
    d.line([(u+1, v+7), (x, y-1)], e)
    d.line([(x-half, y-2), (x, y), (x+half, y-3)], a)


def coal(d, ember=False):
    """Light in the seams of a broken black lump, coals nearer white as currency."""
    a, b, c, e, f, g = FIRES[0]
    d.polygon([(3, 22), (6, 16), (12, 13), (16, 16), (24, 13),
               (28, 18), (26, 25), (18, 29), (7, 27)], c)
    d.polygon([(4, 20), (9, 15), (15, 16), (11, 21), (7, 21)], '#864' if ember else '#757')
    d.polygon([(5, 20), (10, 18), (13, 17), (11, 21), (9, 24), (4, 23)], b if ember else '#323')
    d.polygon([(13, 22), (17, 17), (24, 14), (27, 19), (21, 21)], b if ember else '#535')
    d.polygon([(17, 20), (25, 16), (28, 19), (25, 24), (20, 26)], a)
    d.polygon([(8, 26), (12, 22), (17, 22), (19, 28)], '#712' if ember else NIGHT)
    d.line([(7, 24), (12, 21), (14, 17), (19, 15)], f, 2 if ember else 1)
    d.line([(13, 21), (18, 22), (20, 27)], e)
    d.line([(7, 17), (12, 14), (15, 16)], e)
    d.line([(22, 25), (25, 24), (27, 20)], b)
    d.line([(18, 22), (21, 19), (24, 19)], c)
    d.line([(11, 21), (14, 20), (16, 22)], g)
    d.line([(25, 15), (27, 18)], f)
    if ember:
        d.polygon([(10, 21), (14, 16), (21, 16), (18, 21), (18, 24)], f)
        d.polygon([(12, 20), (16, 17), (19, 17), (16, 22)], IVORY)


def salt(hue):
    """Identify the eight fires by cleavage and silhouette as well as hue."""
    im = Image.new('RGBA', (32, 32))
    d = ImageDraw.Draw(im)
    p = FIRES[hue]
    a, b, c, e, f, g = p
    if hue == 0:
        plume(d, 15, 18, 19, 16, p, 3)
        coal(d)
        d.line([(8, 8), (8, 6)], f)
        d.point((24, 8), e)
    elif hue == 1:
        # Two different habits of green ore grow on opposite sides of the fire.
        plume(d, 18, 21, 16, 19, p, 3)
        stone(d, 18, 27, (26, 10), 4, p)
        stone(d, 12, 29, (7, 3), 5, p)
        d.line([(9, 13), (11, 18), (8, 22)], f)
        d.line([(17, 26), (20, 19)], a)
        d.line([(18, 12), (20, 6)], g)
    elif hue == 2:
        # A red mineral rose with dark clefts between the scales.
        plume(d, 15, 21, 15, 19, p, -3)
        for x, y, u, v in [(2, 11, 9, 12), (29, 9, 21, 12), (1, 20, 8, 18),
                            (30, 18, 23, 18), (6, 28, 8, 23), (26, 28, 22, 22)]:
            d.polygon([(x, y), (u, v), (16, 22), (x//2+8, 25)], b, a)
            d.polygon([(x, y), (u, v), (16, 22)], e)
            d.line([(x, y), (u, v)], f)
        stone(d, 16, 29, (16, 11), 6, p)
        d.line([(23, 8), (24, 6)], c)
        d.line([(13, 19), (14, 25), (16, 27)], f)
        d.polygon([(18, 22), (20, 18), (20, 24), (17, 27)], c)
        d.line([(6, 15), (9, 17)], f)
    elif hue == 3:
        plume(d, 15, 18, 21, 16, p, 2)
        d.polygon([(5, 13), (14, 9), (26, 12), (26, 24), (17, 29), (5, 26)], b)
        d.polygon([(5, 13), (14, 9), (26, 12), (17, 17)], f)
        d.polygon([(5, 13), (17, 17), (17, 29), (5, 26)], e)
        d.line([(6, 13), (17, 16), (25, 12)], g, 2)
        d.line([(17, 17), (17, 28)], f)
        d.line([(10, 24), (14, 25), (14, 22)], c)
        d.line([(6, 15), (6, 26), (14, 28)], c)
        d.line([(20, 24), (24, 22), (24, 18)], c)
        d.line([(8, 20), (8, 17), (12, 18)], g)
    elif hue == 4:
        plume(d, 15, 24, 25, 19, p, 0)
        plume(d, 8, 20, 11, 17, p, -2)
        stone(d, 16, 30, (16, 1), 6, p)
        d.polygon([(10, 16), (17, 10), (22, 17), (16, 27)], c)
        d.polygon([(10, 16), (17, 10), (16, 21)], f)
        d.line([(16, 21), (22, 17)], e)
        d.polygon([(4, 21), (6, 25), (4, 28), (2, 25)], e)
        d.polygon([(26, 5), (28, 8), (26, 11), (24, 8)], f)
    elif hue == 5:
        plume(d, 17, 19, 15, 18, p, 2)
        for tip, half in [((27, 8), 3), ((5, 10), 3), ((25, 17), 4),
                          ((10, 5), 3), ((6, 17), 4), ((19, 12), 4)]:
            stone(d, 16, 28, tip, half, p)
        for x, y in [(4, 6), (25, 4), (28, 24)]:
            d.line([(x-1, y), (x+1, y)], f)
            d.line([(x, y-2), (x, y+2)], g)
    elif hue == 6:
        plume(d, 15, 18, 20, 15, p, -1)
        d.polygon([(1, 12), (11, 9), (14, 13), (28, 10), (22, 22),
                   (19, 18), (16, 30), (10, 21), (7, 24)], b)
        for x, y, r in [(7, 24, 6), (23, 21, 6), (16, 30, 7)]:
            d.polygon([(x-r, 13), (x, 10), (x+r, 14), (x, y)], c)
            d.polygon([(x-r, 13), (x, 15), (x, y)], f)
            d.polygon([(x-r, 13), (x, 10), (x+r, 14), (x, 15)], g)
            d.line([(x, 15), (x+r, 14)], e)
        d.line([(24, 24), (24, 26)], f)
    else:
        # Small blue fires creep across a low bank of sulphurous nodules.
        for x, h in [(7, 13), (15, 18), (23, 11)]:
            plume(d, x, 17, 12, h-2, p, 3)
        for x, y, r in [(7, 20, 5), (20, 17, 5), (25, 22, 4), (13, 21, 7), (20, 25, 4)]:
            d.ellipse((x-r, y-r, x+r, y+r), b, a)
            d.ellipse((x-r+1, y-r, x+r-1, y+1), e)
            d.arc((x-r+1, y-r, x+r-1, y+r-1), 200, 306, f, 2)
            d.line([(x-2, y-r+1), (x, y-r+1)], g)
            d.point((x+1, y+2), HONEY)
    return edged(im)


def form(kind):
    """Give each gesture its own direction, with white fire at the point of force."""
    im = Image.new('RGBA', (32, 32))
    d = ImageDraw.Draw(im)
    p = FIRES[0]
    if kind == 'jet':
        d.polygon([(2, 28), (6, 17), (7, 21), (12, 9), (11, 16), (19, 5),
                   (18, 10), (28, 2), (25, 11), (29, 9), (23, 19), (17, 21),
                   (22, 22), (8, 25), (10, 28)], p[2])
        d.polygon([(3, 27), (12, 15), (11, 20), (24, 8), (20, 15),
                   (26, 13), (14, 22), (16, 22)], p[3])
        d.polygon([(3, 27), (15, 15), (12, 21), (22, 14), (17, 20)], p[4])
        d.polygon([(3, 27), (9, 21), (13, 21)], IVORY)
        for x, y in [(5, 13), (11, 7), (23, 24), (28, 17)]:
            d.line([(x, y), (x+2, y-2)], HONEY)
    elif kind == 'bomb':
        d.line(curve([(2, 22), (2, 7), (9, 3), (17, 10)]), p[2], 3)
        d.line(curve([(2, 22), (2, 7), (9, 3), (17, 10)]), HONEY)
        d.rectangle((14, 9, 21, 14), BRASS)
        d.ellipse((7, 11, 27, 30), RUST)
        d.ellipse((7, 11, 26, 28), '#424', HONEY, 2)
        d.arc((10, 14, 22, 26), 166, 256, IVORY, 2)
        d.arc((13, 15, 24, 26), 10, 87, MID, 2)
        d.polygon([(18, 25), (15, 22), (16, 18), (17, 20), (20, 16),
                   (19, 21), (22, 20), (21, 24)], p[2])
        d.line([(19, 22), (18, 24)], p[4], 2)
        for i in range(7):
            d.line([spoke(23, 7, tau*i/7, 3), spoke(23, 7, tau*i/7, 6)], p[3])
        d.ellipse((21, 5, 25, 9), HONEY)
        d.point((23, 7), IVORY)
    elif kind == 'nova':
        for i in range(8):
            t = i*pi/4
            tip = spoke(15, 15, t, 14 if i%2 == 0 else 17)
            d.polygon([spoke(15, 15, t-.5, 10), tip, spoke(15, 15, t+.25, 10)], p[2])
            d.line([spoke(15, 15, t, 10), tip], HONEY)
        for r, w, col in [(12, 4, p[2]), (11, 3, p[3]), (9, 2, p[4]), (8, 1, IVORY)]:
            d.ellipse((15-r, 15-r, 15+r, 15+r), outline=col, width=w)
        d.polygon([(11, 15), (15, 10), (16, 14), (20, 15), (16, 16),
                   (15, 20), (14, 16)], HONEY)
        d.rectangle((14, 14, 16, 16), IVORY)
    elif kind == 'lance':
        for x, y in [(11, 20), (21, 10)]:
            d.ellipse((x-5, y-8, x+5, y+8), outline=MID, width=2)
            d.arc((x-5, y-8, x+5, y+8), 280, 58, HONEY, 2)
        d.line([(4, 27), (26, 5)], p[2], 6)
        d.polygon([(2, 29), (21, 6), (20, 3), (30, 1), (28, 11), (26, 10)], p[4])
        d.line([(2, 29), (28, 3)], IVORY, 2)
        d.line([(12, 7), (15, 4)], HONEY)
        d.line([(18, 25), (23, 20)], p[3])
    elif kind == 'brazier':
        plume(d, 15, 18, 20, 16, p, 2)
        d.polygon([(3, 15), (28, 15), (24, 21), (18, 23), (18, 26), (23, 27),
                   (24, 29), (7, 29), (8, 27), (13, 26), (13, 23), (7, 21)], MID)
        d.line([(4, 16), (27, 16)], HONEY, 2)
        d.line([(6, 17), (25, 17)], RUST)
        d.line([(9, 28), (22, 28)], BRASS)
        for i in (10, 15, 20):
            d.line([(i, 19), (i, 20)], IVORY, 2)
        d.line([(15, 22), (15, 26)], HONEY)
        d.line([(9, 9), (8, 6)], HONEY)
    else:
        for i in range(3):
            t = tau*i/3-pi/2
            x, y = spoke(15.5, 16, t, 10)
            tail = [spoke(15.5, 16, t-j*.1, 10+j*.18) for j in range(15)]
            d.line(tail, p[2], 3)
            d.line(tail[:11], HONEY)
            d.ellipse((x-5, y-5, x+5, y+5), p[2])
            d.ellipse((x-4, y-4, x+4, y+4), p[3])
            d.ellipse((x-3, y-3, x+3, y+3), p[4])
            d.ellipse((x-1, y-2, x+2, y+1), IVORY)
        d.polygon([(13, 16), (16, 12), (18, 16), (16, 19)], HONEY)
    return edged(im)


# The mark at Wick's place on the map, a letter for every pixel.
HERE = '''
..........r.........
.........rr..r......
.......r.ror.r......
.......rroorrr......
.......rooyoor......
........oywyo.......
........swwsb.......
..s....sssssb....s..
.ss....ssssssb...ss.
..ss...sssssbb..sb..
...sss.sssssb.ssb...
.....ssssssssbb.....
.......ssssbb.......
.......ssssb........
.......ssssb........
.....ssssssbbb......
...sss.ssssb.bbb....
..ss...sssb....bb...
.ss....sssb.....bb..
..s....ssb......b...
.......ssb..........
........ssb.....s...
.........ssb...ss...
..........sssssb....
............bbb.....
'''.strip().splitlines()


def sundry(name):
    """Echo the tripod lamps and three-socket portcullis in the Cinder Galleries."""
    im = Image.new('RGBA', (32, 32))
    d = ImageDraw.Draw(im)
    if name == 'ember':
        coal(d, True)
        d.point((8, 8), BRASS)
        d.line([(19, 6), (17, 10)], '#f62', 2)
        d.line([(12, 10), (12, 12)], HONEY)
        d.line([(22, 8), (23, 6)], '#fe7')
        im = im.crop((0, 3, 32, 35))
    elif name.startswith('lamp'):
        on = name == 'lamp-on'
        a, b, c = (RUST, BRASS, HONEY) if on else (COLD, STEEL, GLASS)
        d.line([(9, 28), (15, 19), (22, 28)], a, 4)
        d.line([(9, 28), (15, 19), (22, 28)], b)
        d.rectangle((14, 18, 17, 28), b)
        d.rectangle((7, 27, 24, 29), a)
        d.line([(8, 27), (23, 27)], c)
        d.line([(15, 20), (15, 26)], c)
        if on:
            plume(d, 15, 16, 14, 15, FIRES[0], 2)
            for x, s in ((6, 1), (25, -1)):
                d.line([(x, 5), (x+s, 8)], HONEY)
                d.line([(x-3*s, 10), (x-s, 11)], BRASS)
        else:
            # The fire that is missing: its outline, with the dark in it.
            ghost = Image.new('RGBA', im.size)
            plume(ImageDraw.Draw(ghost), 15, 16, 14, 15, ['#fff']*6, 2)
            shape = ghost.getchannel('A')
            im.paste(NIGHT, (0, 0), shape)
            im.paste(STEEL, (0, 0), ImageChops.subtract(shape, shape.filter(ImageFilter.MinFilter(3))))
        d.polygon([(5, 14), (26, 14), (21, 19), (17, 20), (14, 20), (10, 19)], a)
        d.line([(5, 14), (26, 14)], c, 2)
        d.line([(9, 17), (22, 17)], b)
        d.ellipse((13, 16, 18, 21), NIGHT, b)
        d.rectangle((15, 18, 16, 19), IVORY if on else STEEL)
    elif name.startswith('hearth'):
        # The hearth of a stratum in small: rays over an arch, and under it the fire, or the dark.
        on = name == 'hearth-on'
        a, b, c = (RUST, BRASS, HONEY) if on else (COLD, STEEL, GLASS)
        for i in range(-3, 4):
            t = -pi/2 + i*.38
            d.line([spoke(15.5, 15, t, 10), spoke(15.5, 15, t, 14 if i % 2 else 12)], b, 2)
        d.rounded_rectangle((5, 5, 26, 34), 10, a, b, 2)
        d.rounded_rectangle((9, 9, 22, 34), 6, NIGHT, c)
        d.rectangle((0, 27, 31, 31), (0, 0, 0, 0))
        d.rectangle((2, 26, 29, 29), a)
        d.line([(2, 26), (29, 26)], c)
        for x in (5, 26):
            d.line([(x, 18), (x, 25)], c)
        if on:
            plume(d, 15, 25, 11, 13, FIRES[0], 1)
    elif name == 'gate':
        d.rounded_rectangle((3, 2, 28, 32), 11, COLD, BRASS, 2)
        d.rounded_rectangle((6, 5, 25, 32), 9, NIGHT, HONEY)
        for x in (9, 15, 21):
            d.line([(x, 8 if x != 15 else 6), (x, 26)], STEEL, 2)
            d.polygon([(x-2, 23), (x, 28), (x+2, 23)], MID)
        for y in (10, 17, 24):
            d.line([(4, y), (27, y)], MID, 2)
            d.ellipse((12, y-3, 18, y+3), RUST, HONEY)
            d.ellipse((14, y-1, 16, y+1), '#f93')
            d.point((15, y), IVORY)
        d.rectangle((0, 29, 31, 31), (0, 0, 0, 0))
    elif name == 'key':
        # What opens a door, on the map: a key on a glowing plate.
        d.ellipse((2, 2, 28, 28), '#a30', HONEY, 2)
        d.ellipse((6, 6, 24, 24), '#c50')
        d.ellipse((10, 5, 20, 15), IVORY)
        d.ellipse((13, 8, 17, 12), RUST)
        d.rectangle((14, 14, 16, 25), IVORY)
        d.rectangle((17, 18, 20, 19), IVORY)
        d.rectangle((17, 22, 19, 23), IVORY)
    elif name == 'pointer':
        for i in range(4):
            t = pi*i/2
            d.polygon([spoke(15, 15, t, 5), spoke(15, 15, t+.23, 9),
                       spoke(15, 15, t, 12), spoke(15, 15, t-.23, 9)], BRASS)
            d.line([spoke(15, 15, t, 5), spoke(15, 15, t, 11)], IVORY)
            d.arc((8, 8, 22, 22), i*90+28, i*90+61, HONEY)
        d.point((15, 15), IVORY)
    elif name == 'here':
        # Wick from above, for the map: he runs up a wall, his flame before him.
        inks = {'r': '#e42', 'o': '#f93', 'y': '#fd6', 'w': IVORY, 's': HONEY, 'b': BRASS}
        for y, row in enumerate(HERE):
            for x, c in enumerate(row):
                if c in inks:
                    d.point((x+5, y+3), inks[c])
    elif name == 'arrow':
        d.polygon([(2, 12), (7, 12), (11, 14), (19, 14), (14, 6), (29, 15),
                   (14, 24), (19, 17), (11, 17), (7, 19), (2, 19), (6, 15)], BRASS)
        d.line([(5, 13), (10, 15), (28, 15), (16, 8)], IVORY)
        d.line([(11, 16), (25, 16), (16, 22)], HONEY)
        d.polygon([(20, 15), (23, 13), (26, 15), (23, 17)], NIGHT)
        d.point((23, 15), IVORY)
    else:
        raise ValueError(f'No sprite drawing for {name!r}')
    return edged(im)


def equipment():
    """Cut the life gauge last so that the join is free of outlines."""
    lamp = life()
    for j in (0, 1):
        yield f'lantern-{j}', lamp.crop((0, 32*j, 32, 32*j+32))
    for j in range(len(FIRES)):
        yield f'salt-{j}', salt(j)
    for kind in ('jet', 'bomb', 'nova', 'lance', 'brazier', 'wisps'):
        yield 'form-'+kind, form(kind)
    for name in ('ember', 'lamp-off', 'lamp-on', 'gate', 'hearth-off', 'hearth-on', 'pointer', 'arrow', 'key', 'here'):
        yield name, sundry(name)


def dash(d):
    """A coal streaks to the right, leaving two torn tails of fire."""
    _, red, flame, hot, gold, core = FIRES[0]
    d.polygon([(1, 7), (14, 9), (10, 5), (23, 9), (29, 14), (30, 17),
               (26, 22), (13, 26), (17, 22), (3, 24), (10, 19), (4, 18),
               (8, 15), (1, 13), (13, 13)], red)
    d.polygon([(2, 8), (18, 11), (14, 7), (24, 10), (30, 16), (25, 21),
               (16, 24), (19, 20), (6, 23), (14, 18), (5, 17), (12, 15),
               (3, 13), (14, 13)], flame)
    d.polygon([(6, 10), (21, 12), (17, 9), (26, 12), (29, 16), (25, 20),
               (12, 21), (20, 18), (8, 17), (18, 15)], hot)
    d.polygon([(9, 12), (23, 13), (20, 10), (27, 14), (28, 17),
               (23, 20), (16, 20), (21, 17), (11, 16), (20, 15)], gold)
    d.polygon([(18, 13), (24, 14), (27, 16), (24, 18), (19, 19), (23, 16)], core)
    d.line([(13, 16), (25, 16)], IVORY)
    d.line([(1, 20), (5, 20)], hot)
    d.line([(19, 5), (22, 6)], gold)
    d.line([(7, 27), (10, 26)], hot)
    d.point((3, 16), core)


def puff(d):
    """A warm upstroke cutting through two rolls of pale, expanding steam."""
    # Two banks of vapour unroll in opposite directions from the hot jet.
    for x, s in [(7, 1), (24, -1)]:
        d.ellipse((x-6, 17, x+6, 28), '#468')
        d.ellipse((x-5, 16, x+5, 26), '#7ce')
        d.arc((x-5, 16, x+5, 26), 185, 356, '#dff', 2)
        d.line([(x-2*s, 21), (x, 20), (x+2*s, 22), (x, 24),
                (x-4*s, 24)], '#479', 2)
        d.line([(x-3*s, 23), (x-3*s, 20), (x-s, 19), (x+2*s, 20)], IVORY)
        u = x-2*s
        d.ellipse((u-1, 11, u+1, 14), '#8ce')
        d.point((u, 11), IVORY)
        d.line([(x+s, 26), (x+5*s, 28), (x+7*s, 27)], '#7ce', 2)
    d.polygon([(7, 15), (16, 1), (24, 15), (19, 13), (18, 18), (23, 25),
               (16, 22), (9, 26), (13, 17), (12, 13)], NIGHT)
    d.polygon([(8, 14), (16, 2), (23, 14), (18, 11), (17, 17), (20, 23),
               (16, 21), (11, 24), (14, 17), (13, 11)], '#6ce')
    d.polygon([(9, 13), (16, 2), (22, 13), (17, 10), (16, 20), (14, 10)], '#ffd')
    d.polygon([(13, 11), (16, 5), (19, 11), (17, 10), (16, 16), (15, 10)], '#fa4')
    d.polygon([(14, 28), (16, 23), (18, 28), (16, 30)], IVORY)


def burrow(d):
    """Three pale talons cut diagonally through earth and throw off clods."""
    d.polygon([(2, 20), (6, 13), (14, 11), (18, 14), (26, 13), (30, 20),
               (25, 26), (16, 29), (10, 27), (5, 28)], RUST)
    d.polygon([(2, 20), (7, 13), (13, 12), (10, 18), (6, 22)], MID)
    d.polygon([(12, 19), (18, 15), (25, 15), (24, 23), (18, 26)], '#d74')
    d.polygon([(23, 23), (28, 19), (27, 24), (23, 26)], BRASS)
    for x, y, r in [(6, 8, 2), (11, 5, 1), (2, 14, 1), (28, 27, 2), (23, 29, 1)]:
        d.polygon([(x-r, y), (x, y-r), (x+r, y-1), (x+r, y+r), (x-r, y+r)], MID)
        d.line([(x-r, y), (x, y-r), (x+r, y-1)], HONEY)
    # Dark roots of the claws form a diagonal knuckle, with gold caps.
    d.polygon([(10, 12), (19, 3), (25, 2), (30, 9), (27, 15), (19, 19)], COLD, NIGHT)
    d.line([(20, 4), (23, 3), (25, 4)], STEEL)
    d.ellipse((22, 5, 24, 7), '#fa4')
    d.point((23, 5), HONEY)
    d.point((27, 8), BRASS)
    for x, y in [(16, 9), (21, 12), (26, 15)]:
        d.polygon([(x-12, y+14), (x-9, y+6), (x-3, y), (x+2, y-1),
                   (x+2, y+4), (x-5, y+9)], NIGHT)
        d.polygon([(x-11, y+13), (x-8, y+6), (x-3, y+1), (x+1, y),
                   (x, y+4), (x-6, y+9)], '#ea6')
        d.polygon([(x-10, y+11), (x-7, y+5), (x-3, y+1), (x, y+1),
                   (x-4, y+4)], IVORY)
        d.line([(x-1, y-2), (x+1, y-3), (x+2, y-2)], '#fa4')


def sail(d):
    """A ribbed gliding wing rides thermals rising from below its two tips."""
    for x, s in ((6, 1), (25, -1)):
        roll = [(x+s*i, y) for i, y in ((4, 24), (1, 27), (-2, 27), (-4, 25),
                                        (-4, 21), (-2, 19), (0, 19), (2, 21), (1, 23), (-1, 23))]
        d.line(roll, '#e53', 2)
        d.line(roll[2:8], HONEY)
        d.line(roll[4:7], IVORY)
    d.polygon([(1, 15), (6, 9), (14, 6), (22, 5), (30, 7), (25, 12),
               (21, 18), (20, 23), (12, 18), (7, 16)], '#842')
    d.polygon([(1, 15), (6, 9), (14, 6), (22, 5), (30, 7), (13, 11)], IVORY)
    d.polygon([(2, 15), (11, 10), (29, 7), (17, 14), (9, 14)], '#fd7')
    d.polygon([(9, 14), (29, 7), (19, 18), (19, 21), (15, 17)], '#fa4')
    d.polygon([(19, 21), (19, 17), (28, 8), (23, 13)], '#f54')
    d.line([(4, 15), (12, 13), (19, 10), (29, 7)], MID)
    d.line([(11, 15), (19, 12), (27, 8)], '#ffd')
    d.line([(12, 16), (17, 14), (24, 10)], '#d54')
    d.line([(18, 19), (19, 15), (28, 8)], HONEY)
    d.line([(12, 27), (15, 23), (18, 27)], '#f84', 2)
    d.point((15, 29), HONEY)


def heat(d):
    """A narrow white flame so hot its outer edge burns blue."""
    for path, c in [
        ([(16, 1), (22, 12), (21, 15), (25, 12), (24, 21), (20, 26), (15, 27),
          (10, 24), (7, 17), (8, 11), (11, 15), (13, 9), (16, 6)], '#36d'),
        ([(16, 2), (21, 12), (19, 18), (24, 14), (22, 21), (16, 26),
          (10, 22), (8, 14), (12, 17), (14, 11), (17, 8)], '#6ef'),
        ([(16, 6), (20, 13), (18, 19), (23, 17), (19, 23), (15, 25),
          (10, 20), (10, 16), (13, 18), (14, 13)], '#ffc'),
        ([(16, 9), (18, 15), (17, 18), (21, 18), (16, 24),
          (12, 19), (14, 19)], '#fff')]:
        d.polygon(path, c)
    for x, s in ((3, 1), (28, -1)):
        for y, k in ((8, 3), (17, 0), (26, -3)):
            d.line([(x, y), (x+2*s, y+k//2)], BRASS, 2)
            d.line([(x+s, y), (x+3*s, y+k)], IVORY)
        d.line([(x+5*s, 3), (x+6*s, 6)], HONEY)
    d.line([(16, 28), (16, 30)], HONEY)


def flame(d):
    """A broad three-tongued fire with a curled red lip and a white heart."""
    _, red, c, e, f, g = FIRES[0]
    d.polygon([(14, 1), (20, 6), (22, 13), (27, 8), (26, 14), (29, 18),
               (26, 25), (19, 30), (12, 30), (6, 27), (3, 21), (6, 14),
               (5, 8), (11, 14), (14, 9)], red)
    d.polygon([(15, 2), (19, 6), (21, 15), (26, 10), (25, 14), (28, 19),
               (25, 25), (17, 29), (10, 28), (5, 23), (5, 18), (8, 16),
               (7, 11), (11, 16), (16, 9)], c)
    d.polygon([(8, 25), (6, 19), (10, 21), (10, 17), (15, 13), (18, 7),
               (20, 18), (25, 14), (22, 22), (26, 20), (23, 26), (16, 29)], e)
    d.polygon([(11, 27), (8, 22), (13, 24), (13, 19), (16, 15), (17, 12),
               (20, 22), (23, 18), (21, 26), (17, 29)], f)
    d.polygon([(14, 28), (12, 25), (15, 25), (17, 19), (20, 25), (18, 28)], g)
    d.polygon([(9, 7), (10, 3), (12, 6), (11, 9)], e)
    d.line([(23, 7), (24, 4)], f)
    d.point((2, 13), f)


def cursed(im):
    """The same fire gone wrong: what was blue or yellow in it is the red of wine, up to a pale heart."""
    a = np.asarray(im).astype(float)
    light = a[..., :3].max(-1, keepdims=True)/255
    grey = a[..., :3].min(-1, keepdims=True)/255
    out = np.concatenate([.86*light+.1*grey, .74*grey+.06*light, .62*grey+.27*light], -1)
    out = np.uint8(np.rint(np.clip(out, 0, 1)*15)*17)
    return Image.fromarray(np.dstack([out, a[..., 3].astype(np.uint8)]), 'RGBA')


def prices():
    """What has to be paid for: thirst, glass and a debt, in the order of the game."""
    for name, draw in (('price-0', heat), ('price-1', flame), ('price-2', None)):
        im = sundry('ember') if draw is None else Image.new('RGBA', (32, 32))
        d = ImageDraw.Draw(im)
        if draw:
            draw(d)
            im = edged(im)
        im = cursed(im)
        d = ImageDraw.Draw(im)
        if name == 'price-0':
            # The last drops run out of it.
            for x, y in ((8, 27), (24, 28), (16, 30)):
                d.line([(x, y-2), (x, y)], '#fbd')
                d.point((x, y+1), '#a26')
        elif name == 'price-1':
            # A crack from top to bottom, dark with a bright lip.
            path = [(15, 3), (18, 9), (13, 14), (19, 19), (15, 24), (17, 30)]
            d.line([(x+1, y) for x, y in path], '#fff')
            d.line(path, '#101')
            d.line([(18, 9), (23, 11), (25, 9)], '#101')
            d.line([(13, 14), (8, 16)], '#101')
        else:
            # A chain across it, link by link.
            for i in range(5):
                x, y = 1+6*i, 25-3*i
                d.ellipse((x, y, x+7, y+5), None, '#112', 3)
                d.ellipse((x+1, y+1, x+6, y+4), None, '#9ac' if i % 2 else '#cde')
        yield name, im


def landing_gifts():
    """The four movement gifts in game order, then the two upgrades."""
    for name, draw in zip(('gift-0', 'gift-1', 'gift-2', 'gift-3', 'heat', 'flame'),
                          (dash, puff, burrow, sail, heat, flame), strict=True):
        im = Image.new('RGBA', (32, 32))
        draw(ImageDraw.Draw(im))
        yield name, edged(im)
