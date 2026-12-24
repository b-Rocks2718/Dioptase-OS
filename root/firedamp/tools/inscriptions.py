"""An alphabet for light. Cut a set of full-size punches with splayed feet,
a low bar and a bowed diagonal. The small caps are struck from the same
outlines. A second die below the words is different for each announcement.
"""
from math import pi

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from paint import blade, curve, rgb, spoke

# Design units at a cap height of 24. A bowl is a string of straight facets
# and quadratic arcs. Negative cuts follow the outline that owns them.
WIDTH = dict(zip('ABCDEFGHIKLMNOPRSTUVWY,',
                 [18, 16, 16, 17, 14, 14, 17, 18, 8, 18, 14, 22, 18, 17, 16,
                  18, 15, 16, 18, 18, 24, 18, 5], strict=True))
POWER = 6                         # samples across one cell
WIDTH_PX, HEIGHT_PX = 300, 56


def capital(d, char, left, top, sx, sy, style):
    """Cut one letter. Shear and the spread of the terminals vary by material."""
    slab = style in ('mine', 'forge')
    lean = {'roots': .083, 'lake': .045, 'forge': -.025}.get(style, 0)

    def path(*nodes, fill=255):
        """A four-coordinate node gives a control point followed by the endpoint."""
        prev = nodes[0]
        pts = [prev]
        for node in nodes[1:]:
            if len(node) == 4:
                for i in range(1, 15):
                    t = i/14
                    pts.append(tuple((1-t)**2 * prev[k]+2*t*(1-t)*node[k]+t*t*node[k+2]
                                     for k in (0, 1)))
            else:
                pts.append(node)
            prev = node[-2:]
        d.polygon([(round(POWER*(left+sx*(x+(12-y)*lean))), round(POWER*(top+sy*y)))
                   for x, y in pts], fill)

    def stem(x, lo=0, hi=24, foot=1, head=1, weight=4):
        """Trumpet serifs share a throat. Cast iron has square terminal blocks."""
        a, b = x-weight/2, x+weight/2
        u, v = a-2*head, b+2*head
        m, n = a-2*foot, b+2*foot
        if slab:
            path((u, lo), (v, lo), (v, lo+2), (b, lo+2), (b, hi-2), (n, hi-2),
                 (n, hi), (m, hi), (m, hi-2), (a, hi-2), (a, lo+2), (u, lo+2))
        else:
            path((u, lo), (v, lo), (v, lo+.65), (b, lo+1, b, lo+4), (b, hi-4),
                 (b, hi-1, n, hi-.65), (n, hi), (m, hi), (m, hi-.65),
                 (a, hi-1, a, hi-4), (a, lo+4), (a, lo+1, u, lo+.65))

    if char in 'BDEFHIKLMNPRU':
        stem(4, hi=17 if char == 'U' else 24, weight=2.3 if char in 'MN' else 4.2,
             foot=0 if char == 'U' else 1)
    if char == 'A':
        path((0, 24), (0, 23), (1.4, 22), (8, 1), (10.6, -.6), (17, 22), (18.8, 23),
             (18.8, 24), (10.3, 24), (10.3, 23), (12.2, 22), (7.9, 6),
             (3.7, 22), (6.1, 23), (6.1, 24))
        path((4.2, 14.6), (13, 14.6), (13, 17), (4, 17))
    if char in 'BPR':
        path((4, 0), (9, 0), (15.3, 0, 15.3, 6), (15.3, 13.4, 6, 13.4), (4, 13.4))
        if char == 'B':
            path((4, 11.5), (16, 10.2, 16, 17.4), (16, 24, 9, 24), (4, 24))
            path((6.1, 13.2), (11.7, 12.8, 11.7, 17.5), (11.7, 22.6, 6.1, 22.1), fill=0)
        if char == 'R':
            path((6.5, 12.5), (11, 11.2), (14, 16.3), (16, 22, 18.7, 23.5),
                 (18.7, 24), (14, 24), (12.1, 24, 11, 21), (8.2, 14.3))
        path((6.1, 1.8), (11.1, 1.4, 11.1, 6.3), (11.1, 11.8, 6.1, 11.5), fill=0)
    if char in 'CGO':
        path((8.4, -.4), (17, -.4, 17, 11.7), (17, 24.5, 8.6, 24.5),
             (0, 24.5, 0, 12.4), (0, -.4, 8.4, -.4))
        path((8, 1.5), (12.6, 1.5, 12.6, 13.8), (12.6, 22.6, 9, 22.6),
             (4.4, 22.6, 4.4, 10.8), (4.4, 1.5, 8, 1.5), fill=0)
        if char != 'O':
            path((7, 4), (16, 6), (19, 6), (19, 18.8), (8, 20), fill=0)
            path((8, -.4), (13, .5), (15.7, 0), (16, 7.6), (14.6, 7.6), (12.5, 1.5, 8, 1.5))
            if char == 'G':
                stem(14, 12, 23, 0, 1)
                path((10, 12), (14, 12), (14, 14), (10, 14))
            else:
                path((16, 16.5), (15.4, 23.3), (9, 24.5), (9, 22.6), (12.7, 22.6, 15, 16.5))
    if char == 'D':
        path((4, 0), (7, 0), (17, 0, 17, 11.6), (17, 24, 7, 24), (4, 24))
        path((6, 1.8), (12.5, 1, 12.5, 12), (12.5, 23, 6, 22.2), fill=0)
    if char in 'EF':
        path((5, 0), (13.7, 0), (14, 6.3), (13, 6.3), (11.8, 2, 9, 2), (5, 2))
        path((5, 10.8), (9, 10.8), (11, 8), (11.8, 8), (11.8, 15.8), (11, 15.8),
             (9, 13), (5, 13))
    if char in 'EL':
        path((5, 22), (9, 22), (12, 22, 13.4, 17.3), (14.5, 17.3), (13.8, 24), (5, 24))
    if char == 'H':
        stem(14)
        path((4, 11), (14, 11), (14, 13.3), (4, 13.3))
    if char == 'K':
        path((4, 13.8), (13, 2), (10, 1), (10, 0), (17.7, 0), (17.7, 1), (15.5, 2), (5, 16))
        path((7, 13), (10, 9), (16.5, 22), (18.5, 23), (18.5, 24), (10.4, 24),
             (10.4, 23), (12.1, 22))
    if char == 'M':
        stem(18)
        path((4, 0), (6.7, 0), (11.9, 16.1), (17, 0), (19, 0), (11.4, 24), (10, 24), (4, 6))
    if char == 'N':
        stem(14, foot=0, weight=2.3)
        path((2, 0), (6.2, 0), (14.7, 18), (15.1, 24), (12, 24), (3.4, 5.9))
    if char == 'S':
        path((13.5, 0), (14, 6.8), (13, 6.8), (11, 1.6, 7.7, 1.6),
             (4.2, 1.6, 4.2, 4.8), (4.2, 7.4, 8.9, 10), (14.7, 13, 14.7, 17.4),
             (14.7, 24.5, 6.7, 24.5), (3, 24.5, .6, 23.4), (0, 16.7), (1.2, 16.7),
             (3.4, 22.5, 7, 22.5), (11, 22.5, 11, 18.8), (11, 16, 6.1, 13.4),
             (.6, 10.2, .6, 6.2), (.6, -.4, 8, -.4), (12, .6))
    if char == 'T':
        stem(8)
        path((.5, 0), (15.5, 0), (16, 7.5), (14.8, 7.5), (13.4, 2.1, 10, 2.1),
             (6, 2.1), (2.6, 2.1, 1.2, 7.5), (0, 7.5))
    if char == 'U':
        stem(14, hi=17, foot=0, weight=2.5)
        path((1.9, 16), (6.1, 16), (6.1, 22.1, 9.5, 22.1), (12.75, 22.1, 12.75, 16),
             (15.25, 16), (15.25, 24.4, 8.9, 24.4), (1.9, 24.4, 1.9, 16))
    if char in 'VW':
        for x in ([0, 9.4] if char == 'W' else [0]):
            r = 14.4 if char == 'W' else 18
            path((x, 0), (x+7.8, 0), (x+7.8, 1), (x+5.9, 2), (x+r/2+1, 17.5),
                 (x+r-3.5, 2), (x+r-5, 1), (x+r-5, 0), (x+r, 0), (x+r, 1),
                 (x+r-1.4, 2), (x+r/2+.5, 24.4), (x+r/2-1.4, 24.4), (x+1.5, 2), (x, 1))
    if char == 'Y':
        stem(9, lo=12, head=0)
        path((0, 0), (8, 0), (8, 1), (6, 2), (10, 11.1), (14.3, 2), (12.2, 1),
             (12.2, 0), (18, 0), (18, 1), (16.8, 2), (10.8, 14.6), (7.2, 14.6), (1.4, 2), (0, 1))
    if char == ',':
        path((0, 22.3), (2.2, 19.4), (4.8, 22.5), (4.8, 25.7, .4, 28), (0, 27), (2, 24))


# Styles share the cut of the letters. Tracking, counter width and height
# trade places as the rock, and the pictures above the rock, change.
PLACES = [
    ('mine', 'CINDER GALLERIES', 'OLD HUNDREDWEIGHT', 'ff902f', 'ffe082'),
    ('roots', 'ROOTWELL', 'THE MOTHER OF MOTHS', '60e998', 'def6a6'),
    ('lake', 'DROWNED CISTERN', 'THE WEIR', '37bbdf', '94f8ea'),
    ('ice', 'RIME VAULTS', 'TAM, WHO SAT DOWN', '759fff', 'dffbff'),
    ('forge', 'SLAG FOUNDRY', 'THE FOREMAN', 'ff482e', 'ffad44'),
    ('choir', 'SALT CATHEDRAL', 'THE CHOIR', 'cd76fd', 'ffe5f4'),
    ('dark', 'THE DAMP', 'ITS OWN SHAPE', '575ec3', '93dfff'),
]
EVENTS = [
    ('lamp-lit', 'A LAMP BURNS', 'e87628', 'ffd075'),
    ('hearth-lit', 'THE HEARTH BURNS', 'ff6725', 'ffce67'),
    ('fire-out', 'YOUR FIRE IS OUT', 'ae4353', 'ff9d72'),
    ('deep', 'THE DEEP SHAFT', '477edd', 'a8e6ef'),
    ('crucible', 'THE CRUCIBLE', 'ff7b2b', 'ffdd74'),
    ('good-morning', 'GOOD MORNING', 'ffab61', 'ffe4a8'),
]

# The song of the last morning (sung_text in script.c), a plate to each line.
SONG = [
    ('KEEP THE HEARTH', 'AND KEEP IT LOW,'),
    ('THE DARK IS SLEEPING', 'DOWN BELOW'),
    ('NOBODY UP THERE', 'KNOWS OUR NAME,'),
    ('BUT EVERY MORNING', 'IS OUR FLAME'),
    ('TAKE THE EMBER,', 'TAKE IT DOWN,'),
    ('BENEATH THE FIELD,', 'BENEATH THE TOWN'),
    ("SOMEBODY SMALL", "I'LL NEVER KNOW"),
    ('WILL KEEP THE HEARTH', 'AND KEEP IT LOW'),
]


def words(phrase, style):
    """Fit and optically centre a line, allowing the first capital to rise."""
    d = Image.new('L', (WIDTH_PX*POWER, HEIGHT_PX*POWER))
    pen = ImageDraw.Draw(d)
    aspect, gap = {'mine': (.94, 2.5), 'roots': (1.02, 4), 'lake': (1.02, 3),
                   'ice': (.87, 4), 'forge': (1.02, 3.3), 'choir': (.77, 3.8),
                   'dark': (.89, 6)}.get(style, (.92, 3.2))
    x, run = 0, []
    for part in phrase.split():
        for i, char in enumerate(part):
            h = 16 if part in ('THE', 'OF', 'A', 'IS') else 27 if i == 0 else 22
            s = h/24
            if i and part[i-1:i+1] in ('TA', 'VA', 'WA', 'OW', 'LA', 'AT', 'SA', 'TO', 'YO'):
                x -= .65 if style in ('mine', 'forge') else 1.5
            run.append((char, x, s))
            x += WIDTH[char]*s*aspect+gap
        x += 8
    factor = min(1.1, 277/(x-8-gap))
    for char, x, s in run:
        capital(pen, char, 9+x*factor, 34-24*s, aspect*s*factor, s, style)
    if style == 'forge':
        d = d.filter(ImageFilter.MaxFilter(5))
    elif style == 'mine':
        d = d.filter(ImageFilter.MaxFilter(3))
    # A strong threshold preserves hairlines on the real palette, whose
    # transfer to screen brightness is roughly the square root of light.
    crop = d.crop(d.getbbox())
    d.paste(0, (0, 0, *d.size))
    d.paste(crop, ((d.width-crop.width)//2, round(6.8*POWER)))
    alpha = np.asarray(d.resize((WIDTH_PX, HEIGHT_PX), Image.BOX))/255
    return alpha**1.5


def device(name, wing):
    """Engrave the tailpiece in single cells, preserving open spaces in the lace."""
    im = Image.new('L', (WIDTH_PX, HEIGHT_PX))
    d = ImageDraw.Draw(im)
    x, y = 150, 45
    for side in (-1, 1):
        def loc(i, j):
            """Mirror around the centre of the rule."""
            return x+i*side, y+j

        def line(points, light=216, w=1):
            """Leave a thin chased stroke in the metal."""
            d.line([loc(*p) for p in points], light, w)

        def bow(points, light=216, w=1):
            """Round a stroke into a coil or a wire."""
            d.line(curve([loc(*p) for p in points]), light, w)

        def poly(points, light=225):
            """Cut out a leaf, wing, shard or other broad facet."""
            d.polygon([loc(*p) for p in points], light)

        def jewel(i, j, r=2, h=2):
            """Set a brilliant chip on a fine line."""
            poly([(i-r, j), (i, j-h), (i+r, j), (i, j+h)], 255)

        n = min(wing, 112)
        # No generic filigree below Marl's last words. Let it be dawn.
        if name != 'good-morning':
            line([(29, 0), (n-5, 0)], 100)
            line([(31, 0), (n//2+4, 0)], 150)
            jewel(n, 0, 2, 1)
        if name == 'place-1':
            for j in [-2, 2]:
                bow([(5, j-1), (14, 4), (25, j), (36, 0)], 180)
            for i in [12, 17, 22]:
                line([(i, 1), (i, 4)], 135)
            if side == 1:
                d.ellipse((143, 38, 157, 52), outline=255, width=2)
                for i in range(8):
                    d.line([(x, y), spoke(x, y, i*pi/4, 6)], 198)
                jewel(0, 0)
        elif name == 'boss-1':
            for i, r in [(12, 4), (21, 3)]:
                u, v = loc(i, 4-r)
                d.ellipse((u-r, v-r, u+r, v+r), outline=230)
                jewel(i, 4-r, 1, 1)
            line([(10, 0), (22, 1)], 247)
            line([(0, 6), (35, 6), (43, 4)], 144)
            line([(7, -3), (10, -5), (35, -5), (42, -3)], 149)
            if side == 1:
                d.ellipse((144, 37, 156, 49), outline=254, width=2)
                jewel(0, -2)
                poly([(-5, 2), (5, 2), (9, 6), (-9, 6)])
                for i in (-4, -2, 0, 2, 4):
                    line([(i, 4), (i+i//2, 6)], 0)
        elif name == 'place-2':
            bow([(0, 2), (17, -7), (23, 5), (43, -1)])
            bow([(0, 2), (18, 11), (17, -5), (10, 3)], 160)
            for i, j, u, v, b in [(3, 0, 13, -7, 3), (17, 0, 26, -5, 2),
                                    (23, 1, 33, 6, 2), (32, 0, 37, -4, 1)]:
                d.polygon(blade(*loc(i, j), *loc(u, v), b), 235)
                line([(i, j), ((2*u+i)//3, (2*v+j)//3)], 60)
            jewel(0, 2, 2, 5)
        elif name == 'boss-2':
            poly([(1, 1), (9, -5), (20, -7), (16, -1), (11, 1), (12, 5),
                  (15, 7), (7, 6), (2, 2)])
            line([(1, 1), (9, 0), (15, -2)], 20)
            poly([(7, -2), (10, -4), (14, -4), (10, -1)], 25)
            jewel(10, -3, 1, 1)
            bow([(1, -2), (1, -6), (7, -7)])
            jewel(0, 2, 2, 5)
            bow([(17, 1), (24, -4), (32, 1), (47, -1)], 153)
            jewel(24, 4, 1, 1)
        elif name == 'place-3':
            bow([(2, 2), (12, -1), (27, 2), (16, 3)], 146)
            bow([(0, 6), (31, 4), (32, 0)], 209)
            line([(25, -2), (39, -2)], 163)
            poly([(0, -7), (4, 0), (2, 3), (0, 4)])
            jewel(10, -3, 1, 2)
            if side == 1:
                d.arc((148, 43, 152, 47), 10, 140, 40)
        elif name == 'boss-3':
            for j in (-1, 2):
                bow([(27, j), (39, -j), (51, j)], 96)
            if side == 1:
                tail = curve([(118, 45), (139, 31), (148, 59), (170, 44)])
                d.line(tail, 231, 3)
                d.line([(i, j+2) for i, j in tail[::2]], 94)
                for i, j in tail[7:25:2]:
                    d.line([(i, j-1), (i+1, j-3)], 176)
                poly([(11, 4), (16, -4), (21, -6), (26, -4), (20, -1), (16, 3)])
                d.point((171, 41), 0)
                line([(13, 1), (14, -5), (16, -2)], 156)
        elif name == 'place-4':
            for i in (11, 17, 23, 29):
                jewel(i, 1, 1, 7-i//6)
            line([(8, 0), (33, 0)], 170)
            if side == 1:
                for i in range(6):
                    t = i*pi/3+pi/6
                    d.line([(x, y), spoke(x, y, t, 8)], 255)
                    for s in (-1, 1):
                        d.line([spoke(x, y, t, 4), spoke(x, y, t+s*.44, 6)], 190)
        elif name == 'boss-4':
            # Tam left a spade leaning in the snow.
            bow([(0, 4), (12, 1), (30, 0)], 130)
            jewel(22, -4, 1, 1)
            jewel(12, -2, 1, 2)
            if side == 1:
                line([(-3, 2), (2, -5)], 240, 2)
                poly([(-7, 0), (0, 3), (-5, 7), (-8, 6)])
                line([(0, -6), (3, -8), (6, -6), (3, -4), (0, -6)], 236)
        elif name == 'place-5':
            poly([(0, -3), (7, -3), (16, -5), (10, 0), (4, 1), (4, 4), (8, 6), (0, 6)])
            line([(0, -1), (10, -1)], 35)
            line([(15, 2), (29, 2), (38, 0)])
            for i in (18, 23, 28, 33):
                line([(i, -1), (i+5, -5)], 200)
        elif name == 'boss-5':
            for i in (13, 20, 27):
                line([(i-2, -4), (i+2, -4), (i+2, 2), (i+5, 2)], 185, 2)
            poly([(0, -7), (5, -7), (10, -2), (6, 5), (0, 7)])
            poly([(1, 0), (7, -3), (5, 0), (2, 2)], 0)
            line([(0, 4), (4, 4)], 75)
        elif name in ('place-6', 'boss-6'):
            if name == 'place-6':
                poly([(0, -8), (7, 0), (0, 8)])
                poly([(0, -5), (4, 0), (0, 5)], 0)
                jewel(0, 0, 1, 2)
                line([(6, 4), (15, -5), (20, 0), (34, 0)])
                line([(6, -4), (15, 5), (20, 0)])
                jewel(24, 0, 1, 3)
            else:
                for i, h in enumerate((4, 6, 8, 6, 2, 3, 5)):
                    k = 4*i
                    poly([(k-1, 4), (k-1, -h+1), (k+1, -h), (k+1, 4)])
                    line([(k-1, 2), (k+1, 2)], 0)
                bow([(0, 6), (23, 9), (35, -1)], 175)
        elif name == 'place-7':
            for i, j in [(0, 2), (13, 4), (24, -2)]:
                jewel(i, j, 1, 1)
            bow([(1, -4), (6, 10), (9, -5), (34, 0)], 155)
            bow([(2, -3), (11, 1), (20, -3)], 111)
            jewel(0, -1, 2, 6)
        elif name == 'boss-7':
            # Two silhouettes, head to head across a pin of fire.
            bow([(7, -1), (24, -7), (21, 7), (36, 0)], 158, 2)
            poly([(2, 1), (6, -3), (16, -2), (20, 0), (8, 2)])
            line([(7, -2), (9, -6), (9, -3), (13, -6), (12, -2)])
            line([(14, 1), (14, 4), (9, 5)])
            d.point(loc(5, 0), 0)
            jewel(0, -1, 1, 3)
        elif name in ('hearth-lit', 'lamp-lit', 'crucible'):
            poly([(0, -7), (3, -3), (3, -1), (6, -4), (5, 1), (2, 3), (0, 3)])
            line([(0, 4), (6, 4), (10, 1)], 230, 2)
            jewel(0, 1, 1, 2)
            if name == 'hearth-lit':
                for i in range(4):
                    t = -i*pi/8 if side == 1 else -pi+i*pi/8
                    d.line([spoke(x, y+4, t, 9), spoke(x, y+4, t, 13+i%2*3)], 214)
                line([(13, 5), (24, 5), (31, 0)])
                line([(17, 1), (23, 1), (32, -4)])
            if name == 'lamp-lit':
                for i in (17, 24):
                    jewel(i, 0, 2, 3)
                line([(11, 0), (37, 0)], 163)
                bow([(8, 5), (15, 9), (27, 1)], 122)
            if name == 'crucible':
                for i in (16, 22, 28):
                    d.ellipse((*loc(i-side*2, -2), *loc(i+side*2, 2)), outline=217)
                line([(12, 4), (32, 4)], 150)
        elif name == 'fire-out':
            line([(0, 3), (7, 3), (11, 0)])
            line([(17, 0), (37, 0)], 129)
            line([(22, 4), (25, 4)], 90)
            if side == 1:
                bow([(-1, 1), (9, -3), (-10, -3), (1, -8)], 137)
                d.point((152, 45), 224)
        elif name == 'deep':
            for i in (0, 7, 14):
                line([(0, 6-i//2), (10, -i//2), (19+i, -i//2)], 254-i*9)
            line([(20, 0), (32, 0)], 192)
        elif name == 'good-morning':
            d.arc((139, 39, 161, 61), 180, 360, 245, 2)
            line([(0, 6), (41, 6)], 200)
            line([(17, 4), (55, 4)], 130)
            line([(47, 6), (71, 6)], 100)
            for i in range(1, 7):
                a = -i*pi/14 if side == 1 else -pi+i*pi/14
                d.line([spoke(x, y+5, a, 13), spoke(x, y+5, a, 16+i%2*2)], 224)
            d.line([(x, y-8), (x, y-6)], 245)
    return np.asarray(im)/255


def bloom(a, radius):
    """Blur energy, before the display curve, to give bright cuts a penumbra."""
    src = Image.fromarray(np.uint8(np.rint(np.clip(a, 0, 1)*255)))
    return np.asarray(src.filter(ImageFilter.GaussianBlur(radius)))/255


def announcement(name, text, style, fire, rim):
    """Gild the face of each letter and let some colours escape below the line."""
    letters = words(text, style)
    y, x = np.mgrid[:HEIGHT_PX, :WIDTH_PX]
    a = rgb(fire)
    b = rgb(rim)
    if name.startswith('boss-'):
        a = a**1.6
    mask = letters.copy()
    if style == 'ice':
        for i in np.nonzero(letters[32] > .8)[0][::3]:
            mask[34:35+i%4, i] = np.linspace(.46, .08, i%4+1)
    elif style == 'dark':
        # Ghost drops break the reflection at the waterline.
        mask[35:42] += letters[32:25:-1] * np.exp(-np.arange(7)[:, None]/2.1)*.24
    elif style == 'lake':
        mask[36:40] = np.roll(letters[33:29:-1], 1, axis=1)*np.array([.26, .04, .12, .05])[:, None]
    elif style == 'choir':
        mask += .095*np.roll(letters, (-2, 1), (0, 1))
    elif style == 'forge':
        mask += .17*np.roll(letters, 2, 0)
    if name == 'fire-out':
        mask *= np.clip((38-y)/21, .19, 1)
    extent = np.flatnonzero(letters.max(0) > .6)
    etch = device(name, max(60, (extent[-1]-extent[0])//2-8))
    # Strongest on the upper arris and in a narrow band at the x-height.
    gold = np.clip((37-y)/36 + .22*np.exp(-((y-23)/3)**2), .04, .95)
    face = a+(b-a)*gold[..., None]
    lip = np.maximum(0, letters-np.roll(letters, 1, 0))
    light = mask[..., None]*face*1.32 + lip[..., None]*b*.38
    if style == 'mine':
        # A second, darker band follows the lower edge of the rolled brass.
        bevel = np.maximum(0, letters-np.roll(letters, -1, 0))
        light *= 1-.30*bevel[..., None]
        light += np.roll(bevel, 1, 0)[..., None]*a*.21
    light += etch[..., None]*(a*.61+b*.39)
    source = np.maximum(mask, etch)
    halo = .16*bloom(source, 1.35) + .087*bloom(source, 4.2)
    return light+halo[..., None]*a


def verse(rows, fire, rim):
    """Two quiet rows of small capitals to be read while somebody sings: no
    tailpiece, wide gaps, and only as much glow as lifts them off a picture."""
    d = Image.new('L', (WIDTH_PX*POWER, HEIGHT_PX*POWER))
    pen = ImageDraw.Draw(d)
    for row, phrase in enumerate(rows):
        x, run = 0, []
        for word in phrase.split():
            for i, char in enumerate(word):
                s = (17.5 if row == 0 and not run else 14.5)/24
                if i and word[i-1:i+1] in ('TA', 'WA', 'OW', 'LA', 'AT', 'SA', 'TO', 'AK', 'KE'):
                    x -= .8
                run.append((char, x, s))
                x += (5 if char == "'" else WIDTH[char])*s+2.2
            x += 7
        left = (WIDTH_PX-(x-9.2))/2
        for char, x, s in run:
            # An apostrophe is a comma that has gone up.
            raised = 19 if char == "'" else 0
            capital(pen, ',' if raised else char, left+x, 21+24*row-(24+raised)*s, s, s, 'song')
    letters = (np.asarray(d.resize((WIDTH_PX, HEIGHT_PX), Image.BOX))/255)**1.3
    y = np.mgrid[:HEIGHT_PX, :WIDTH_PX][0]
    a, b = rgb(fire), rgb(rim)
    # Each row is lit from above.
    gold = np.clip(1-((y-6) % 24)/20, .1, .95)
    halo = .15*bloom(letters, 1.6)+.10*bloom(letters, 5)
    return letters[..., None]*(a+(b-a)*gold[..., None])*1.15+halo[..., None]*a


def verses():
    """The lines of the song in their order, named as screens.c asks for them."""
    for i, rows in enumerate(SONG):
        yield f'sung-{i}', verse(rows, 'ffab61', 'ffe9c0')


def messages():
    """Keep the string and its unique finishing die paired through packing."""
    for n, (style, place, boss, fire, rim) in enumerate(PLACES, 1):
        for family, text in [('place', place), ('boss', boss)]:
            name = f'{family}-{n}'
            yield name, announcement(name, text, style, fire, rim)
    for name, text, fire, rim in EVENTS:
        yield name, announcement(name, text, name, fire, rim)
