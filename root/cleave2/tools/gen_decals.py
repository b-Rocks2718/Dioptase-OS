"""Draws the marks painted on walls and writes data/decals.dat: int count, then
count 32x32 pictures of 16 bit words, bottom row first. A word is a display
colour (0x0BGR) as paint; with 0x8000 added it shines by itself; 0xF000 is
unpainted. Numbers 33..95 and 124 are letters at their ASCII codes.

    python3 tools/gen_decals.py [preview.png]

Picture    Mark
 24..29    straight and curved strands in three lanes on the gallery stair
 30,31     the brass edge of a door and one light over the workshop
 96..103   right, down-right, down, down-left, left, up-left, up, up-right
104        weight on a plate
105        small only
106        large only
107        you shrink
108        you grow
109        down is this way
110        still light
111        two of you
112        wait here
113        no boxes
114        danger beam
115,116    teal hexagon, dark then shining
117,118    amber-rose quatrefoil, dark then shining
119,120    green leaves, dark then shining
121,122    ice crystal, dark then shining
123        eye
124        the letter |
125        place to sit
126        hands off
127        hourglass
128..175   hotel      0-9 A-Z and punctuation in font.CAPS order
176..223   station    0-9 A-Z and punctuation
224..303   kernel     0-9 A-Z and punctuation, then a-z and ()=<>_
304        quarter note
305        lit window
306        footprints
307        the yellow note, turned over for a new message
308        one span of the lantern string in the hall
309        a star cut from the same paper
310        paired yellow chevrons on the drop in AGAIN
311        reserved for things
312..315   four quarters of the Hotel queue, bottom row first
316,317    the same picture in miniature, straight and crooked
318,319    low walnut panelling and the last amber lamp
320..327   writing too far away to be read, for the board in the hall: four pieces
           that glimmer, and the same shining
328..333   a strand, turn, loop, coil, tangle and icicles, dyed by kits.yarn
334,335    the two parts of the knitted scarf
"""
import math
import os
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import font

COUNT = 336  # fills DECAL_MAX in surf.c
CLEAR = 0xF000
BRIGHT = 0x8000
S = 16  # shapes are drawn this much larger, then sampled

INK = 0x222
TEAL = BRIGHT | 0xBE2
AMBER = BRIGHT | 0x29F
RED = BRIGHT | 0x33E


class Mark:
    """One picture; every shape is one flat colour with hard edges."""

    def __init__(self):
        """Leave every texel unpainted until a stroke covers it."""
        self.px = np.full((32, 32), CLEAR, int)

    def shape(self, color, draw):
        """Resolve coverage to solid paint, keeping narrow strokes continuous."""
        im = Image.new("L", (32 * S, 32 * S), 0)
        draw(ImageDraw.Draw(im))
        cover = np.asarray(im, float).reshape(32, S, 32, S).mean((1, 3))[::-1]
        self.px[cover > 110] = color
        return self

    @staticmethod
    def at(*pts):
        """Convert from the reader's bottom-left origin to the sampling canvas."""
        return [(x * S, (32 - y) * S) for x, y in pts]

    def poly(self, color, *pts):
        """Fill a closed outline over any earlier strokes."""
        return self.shape(color, lambda d: d.polygon(self.at(*pts), fill=255))

    def line(self, color, width, *pts):
        """Stroke a polyline with soft joins before thresholding its silhouette."""
        def draw(d):
            """Cap both ends so adjoining strokes meet without a pinhole."""
            p = self.at(*pts)
            d.line(p, fill=255, width=int(width * S), joint="curve")
            r = width * S / 2
            for x, y in (p[0], p[-1]):
                d.ellipse((x - r, y - r, x + r, y + r), fill=255)
        return self.shape(color, draw)

    def disc(self, color, x, y, r):
        """Stamp a filled circle, for small dots and round heads."""
        (a, b), = self.at((x, y))
        return self.shape(color, lambda d: d.ellipse((a - r * S, b - r * S, a + r * S, b + r * S), fill=255))

    def ring(self, color, x, y, r, w):
        """Stroke the inside of a circle, preserving any picture at its centre."""
        (a, b), = self.at((x, y))
        return self.shape(color, lambda d: d.ellipse((a - r * S, b - r * S, a + r * S, b + r * S), outline=255, width=int(w * S)))

    def rect(self, color, x0, y0, x1, y1):
        """Fill a rectangle aligned with the texel grid."""
        return self.poly(color, (x0, y0), (x1, y0), (x1, y1), (x0, y1))

    def gem(self, color, x, y, w, h, cut, width=0):
        """Cut four equal corners from a tablet, optionally drawing only its frame."""
        pts = [(x - w + cut, y - h), (x + w - cut, y - h), (x + w, y - h + cut), (x + w, y + h - cut),
               (x + w - cut, y + h), (x - w + cut, y + h), (x - w, y + h - cut), (x - w, y - h + cut)]
        if width:
            return self.line(color, width, *pts, pts[0])
        return self.poly(color, *pts)

    def man(self, x, y, lean=0, arms=0, color=INK):
        """A figure whose feet are at (x, y), 14 texels tall."""
        self.disc(color, x + lean * 1.3, y + 12.6, 1.9)
        self.line(color, 2.6, (x + lean, y + 9), (x + lean * 0.4, y + 5.4))
        self.line(color, 1.5, (x + lean * 0.4, y + 5), (x - 1.8, y + 0.6))
        self.line(color, 1.5, (x + lean * 0.4, y + 5), (x + 1.8 + lean * 0.3, y + 0.6))
        self.line(color, 1.2, (x + lean, y + 9.2), (x + 3 + arms, y + 7 + arms))
        self.line(color, 1.2, (x + lean, y + 9.2), (x - 2.6, y + 6.4 - arms))
        return self


marks = [Mark() for _ in range(COUNT)]


def arrow(mark, x, y, radius, direction, color):
    """One chunky arrow, rotated in clockwise eighth-turns from the right."""
    a = -direction*math.pi/4
    c, s = math.cos(a)*radius/12, math.sin(a)*radius/12
    outline = ((-12, -3), (1, -3), (1, -9), (12, 0), (1, 9), (1, 3), (-12, 3))
    mark.poly(color, *((x+c*u-s*v, y+s*u+c*v) for u, v in outline))


def visitor(mark, x, y, height, color):
    """Round head over a broad body with splayed legs, grounded at y."""
    k = height/20
    mark.disc(color, x, y+17*k, 3*k)
    mark.rect(color, x-3*k, y+7*k, x+3*k, y+13*k)
    mark.line(color, 2.6*k, (x-5*k, y+8*k), (x-3*k, y+12*k), (x+3*k, y+12*k), (x+5*k, y+8*k))
    mark.line(color, 2.8*k, (x-3*k, y+k), (x, y+8*k), (x+3*k, y+k))


def machines():
    """Wayfinding arrows and machine instructions printed on clipped enamel tiles."""
    enamel, petrol, rust = 0xDDE, 0x663, 0x23C
    for i in range(96, 115):
        m = marks[i]
        m.gem(INK, 16, 16, 16, 16, 5)
        m.gem(enamel, 16, 16, 14, 14, 4)
        if i < 104:
            arrow(m, 16, 16, 11, i-96, petrol)
        elif i == 104:
            m.ring(INK, 16, 23, 4.5, 2)
            m.poly(INK, (8, 13), (11, 22), (21, 22), (24, 13))
            m.rect(petrol, 5, 5, 27, 8).rect(petrol, 8, 8, 24, 10)
            m.poly(enamel, (13, 19), (19, 19), (16, 15))
        elif i in (105, 106):
            h = 9 if i == 105 else 16
            # A fitted opening and an exact-size block, with stops above and below.
            m.rect(petrol, 5, 5, 27, 8).rect(petrol, 5, 10+h, 27, 13+h)
            m.rect(INK, 16-h/2, 9, 16+h/2, 9+h)
            m.rect(enamel, 16-h/4, 9+h/4, 16+h/4, 9+3*h/4)
            if i == 105:
                m.poly(petrol, (12, 26), (20, 26), (16, 22))
        elif i in (107, 108):
            before, after = (18, 11) if i == 107 else (11, 18)
            visitor(m, 10, 6, before, INK)
            visitor(m, 23, 6, after, petrol)
            arrow(m, 21 if i == 107 else 11, 22, 5, 1 if i == 107 else 7, petrol)
        elif i == 109:
            arrow(m, 16, 18, 10, 2, INK)
            m.rect(petrol, 6, 4, 26, 7)
        elif i == 110:
            m.rect(INK, 9, 24, 23, 27).rect(INK, 11, 21, 21, 24)
            m.poly(0xDA7, (11, 20), (21, 20), (27, 5), (5, 5))
            for x in (11, 18):
                m.rect(INK, x, 8, x+3, 18)
        elif i == 111:
            for x, c in ((10, INK), (22, petrol)):
                visitor(m, x, 6, 17, c)
            m.rect(INK, 6, 25, 26, 27)
        elif i == 112:
            visitor(m, 12, 8, 17, INK)
            m.rect(petrol, 6, 5, 25, 7)
            m.disc(petrol, 22, 20, 6).line(enamel, 1.8, (22, 24), (22, 20), (25, 18))
        elif i == 113:
            m.rect(INK, 8, 8, 24, 24).rect(enamel, 11, 11, 21, 21).rect(INK, 13, 13, 19, 19)
            m.ring(rust, 16, 16, 14, 3).line(rust, 3.5, (7, 25), (25, 7))
        elif i == 114:
            m.rect(INK, 4, 11, 9, 21).rect(rust, 8, 15, 28, 17)
            for direction in range(8):
                a = direction*math.pi/4
                c, s = math.cos(a), math.sin(a)
                m.line(rust, 2.2, (20+3*c, 16+3*s), (20+8*c, 16+8*s))
            m.disc(INK, 20, 16, 4).disc(enamel, 20, 16, 2)


def keyline(m, color):
    """Leave a one-texel edge wherever the mark meets the wall."""
    mask = m.px != CLEAR
    pad = np.pad(mask, 1)
    for x, y in ((0, 1), (2, 1), (1, 0), (1, 2)):
        m.px[pad[y:y+32, x:x+32] & ~mask] = color


def hall_marks():
    """Use the actual inlay stencils. A signal advances from dark to lit."""
    from textures.hub import device, GEMS
    y, x = np.mgrid[:32, :32] - 15.5
    for i, gem in enumerate(GEMS):
        shape = device(x, y, i)
        for on in (0, 1):
            m = marks[115 + 2*i + on]
            level = 16 if on else 5
            r, g, b = (min(15, round(level*c)) for c in gem)
            m.px[shape] = (BRIGHT if on else 0) | (b << 8) | (g << 4) | r
            keyline(m, 0x211 if on else 0x666)


def small_signs():
    """Seven standalone signs with a dark rim for light walls and floors."""
    chalk, brass = 0xDEC, 0x6CF
    m = marks[123]
    m.poly(chalk, (2, 16), (8, 22), (13, 25), (19, 25), (24, 22), (30, 16),
           (24, 10), (19, 7), (13, 7), (8, 10))
    m.disc(INK, 16, 16, 8).disc(TEAL, 16, 16, 6.5)
    m.disc(INK, 16, 16, 4).disc(0xFFF, 18, 19, 1.6)

    # The shallow gap in each print is the arch between the sole and heel.
    m = marks[306]
    for s in (-1, 1):
        x, y = 16+6*s, 6-4*s
        m.poly(chalk, (x-3, y), (x+3, y), (x+3.5, y+4), (x-3.5, y+4))
        sole = ((-3, 7), (-4, 14), (-3, 17), (0, 19), (4, 18),
                (5, 15), (4, 10), (3, 7))
        m.poly(chalk, *((x+s*(a+(b-7)*.13), y+b) for a, b in sole))

    m = marks[125]
    m.disc(chalk, 12, 26, 3.5)
    m.line(chalk, 5, (12, 20), (12, 12), (22, 12), (24, 5))
    m.line(chalk, 2.5, (13, 20), (17, 16), (22, 16))
    m.line(brass, 3, (5, 19), (5, 6), (17, 6))
    m.rect(brass, 5, 2, 8, 6)

    m = marks[126]
    m.disc(chalk, 17, 13, 7.5)
    for x, y in ((11.8, 22), (15.6, 25.5), (19.4, 24), (23.2, 21)):
        m.line(chalk, 2.7, (x, 14), (x, y))
    m.line(chalk, 3.6, (13, 10), (7, 16))
    m.ring(RED, 16, 16, 15, 3).line(INK, 5, (6, 26), (26, 6))
    m.line(RED, 3, (6, 26), (26, 6))

    m = marks[127]
    m.rect(brass, 5, 26, 27, 29).rect(brass, 5, 3, 27, 6)
    for s in (-1, 1):
        m.line(chalk, 2, (16+8*s, 25), (16+7*s, 21), (16+s, 16),
               (16+7*s, 11), (16+8*s, 7))
    m.poly(AMBER, (11, 22), (21, 22), (16, 17))
    m.line(AMBER, 1.6, (16, 18), (16, 12))
    m.poly(AMBER, (10, 7), (16, 11), (22, 7))

    m = marks[304]
    m.line(chalk, 9, (10, 8), (16, 10))
    m.rect(chalk, 17, 10, 21, 29)

    m = marks[305]
    m.rect(0x234, 6, 6, 26, 27).rect(brass, 4, 4, 28, 7)
    for x in (8, 17):
        m.rect(BRIGHT | 0x9EF, x, 17, x+7, 25)
        m.rect(BRIGHT | 0x6BF, x, 8, x+7, 15)
    # Two strokes of safety paint over a dark keyline.
    for y in (11, 21):
        for width, ink in ((8, 0x211), (4, BRIGHT | 0x5bf)):
            marks[310].line(ink, width, (6, y+3), (16, y-3), (26, y+3))
    # The back of the yellow slip from the desk. The room writes on it.
    m = marks[307]
    m.rect(0x5df, 0, 0, 32, 32).rect(0x4bd, 0, 29, 32, 32)
    m.poly(0x49c, (0, 0), (8, 0), (0, 8)).poly(0x9ef, (0, 8), (8, 8), (8, 0))
    m.disc(0x236, 16, 29, 2.2).disc(0x34e, 16, 30, 2)
    for i in (123, 125, 126, 127, 304, 305, 306):
        keyline(marks[i], 0x211)


def homecoming():
    """A string of paper lanterns on the stone, a high star and its gold sparks."""
    gold, white = BRIGHT | 0x49e, BRIGHT | 0xaff
    # Ends of the brass wire meet at the top of each span.
    m = marks[308]
    m.line(gold, 1, (0, 24.5), (7, 19.5), (12, 17.5), (20, 17.5), (25, 19.5), (32, 24.5))
    for x, y, dye in ((4, 21, 0xbd2), (12, 17, 0x67f), (20, 17, 0x5e8), (28, 21, 0xfd9)):
        m.rect(0x235, x-2, y-7, x+2, y)
        m.rect(BRIGHT | dye, x-2, y-6, x+2, y-1)
        m.rect(white, x-1, y-5, x+1, y-2)
    m = marks[309]
    for x, y, r, col in ((16, 16, 13, gold), (16, 16, 8, white), (7, 26, 4, white),
                         (24, 8, 3, gold), (6, 6, 2.5, BRIGHT | 0x9fd), (28, 22, 2, white)):
        m.poly(col, (x, y+r), (x+.21*r, y+.21*r), (x+r, y), (x+.21*r, y-.21*r),
               (x, y-r), (x-.21*r, y-.21*r), (x-r, y), (x-.21*r, y+.21*r))


def lettering():
    """Paint each letter as one mask, preserving its native colours unless ink is set."""
    for face, (first, letters) in font.FACES.items():
        for i, ch in enumerate(letters):
            m = marks[first+i]
            if face == "station":
                m.rect(0x432, 8, 4, 24, 28)
                m.rect(0x211, 8, 15, 24, 16)
            paths = list(font.pen_paths(ch, face))

            def draw(d):
                """Round the stroke joints, even for the single-point punctuation."""
                for path, width in paths:
                    pts = m.at(*path)
                    d.line(pts, fill=255, width=round(width*S), joint="curve")
                    r = width*S/2
                    for x, y in (pts[0], pts[-1]):
                        d.ellipse((x-r, y-r, x+r, y+r), fill=255)

            if face == "hotel":
                m.shape(0x6CF, draw)
                # A fine dark keyline keeps the gold legible on the lit number panel.
                gold = m.px != CLEAR
                rim = np.pad(gold, 1)
                for dx, dy in ((1, 0), (0, 1), (1, 2), (2, 1)):
                    m.px[rim[dy:dy+32, dx:dx+32] & ~gold] = 0x123
            else:
                m.shape(0xEEE if face == "station" else 0xCEF, draw)


def queue():
    """The four lobbies hang the same oil at fractional metre positions.
    Keep the gilding of the large copies sharp with four adjoining marks.
    """
    with Image.open(os.path.join(HERE, "art", "hotel_queue.png")) as src:
        oil = src.convert("RGBA")
    for code, side, tilt in ((312, 64, 0), (316, 32, 0), (317, 32, -8)):
        image = oil
        if tilt:
            image = image.rotate(tilt, resample=Image.Resampling.BICUBIC, expand=True)
        rgba = np.asarray(image.resize((side, side), Image.Resampling.LANCZOS), dtype=np.uint16)[::-1]
        r, g, b = ((rgba[..., :3] + 8) // 17).transpose(2, 0, 1)
        paint = np.where(rgba[..., 3] >= 128, r | (g << 4) | (b << 8), CLEAR)
        for y in range(0, side, 32):
            for x in range(0, side, 32):
                marks[code].px[:] = paint[y:y+32, x:x+32]
                code += 1


def miniature_joinery():
    """The last two chair rails sit below a whole cell. Use the bottom row
    of the real panelling and leave the paper above the brass rail visible.
    """
    from textures.hotel import walnut
    wood = walnut(0)[:32].reshape(16, 2, 32, 2, 3).mean(axis=(1, 3))
    r, g, b = np.rint(wood*15).astype(int).transpose(2, 0, 1)
    marks[318].px[:16] = r | (g << 4) | (b << 8)

    # Leave the middle open for the quarter-size gate. An opal fanlight
    # catches the eye even at the far end of the largest room.
    m = marks[319]
    m.rect(0x123, 0, 0, 32, 32).rect(0x247, 1, 0, 31, 31)
    m.rect(0x49D, 5, 0, 27, 29).rect(0x123, 6, 0, 26, 28)
    for x in (1, 27):
        for y in (1, 12):
            m.rect(0x124, x, y, x+4, y+10).rect(0x247, x+1, y+1, x+3, y+9)
    m.rect(CLEAR, 8, 0, 24, 24)
    m.gem(0x123, 16, 28, 10, 4, 3).gem(0x59C, 16, 28, 9, 3, 2)
    m.gem(AMBER, 16, 28, 7, 2, 1).rect(BRIGHT | 0x8DF, 13, 27, 19, 29)


def gallery():
    """Keep each strand within its metre square, even around a bend. The wall
    changes surfaces at the stair treads and clips any overhanging picture.
    """
    for lane, offset in enumerate((6, 16, 26)):
        marks[24+lane].line(INK, 3.4, (0, offset), (6, offset), (12, offset-1),
                            (18, offset), (22, offset+1), (27, offset), (32, offset))
        # Enter from the left and leave at the top.
        radius = 32-offset
        marks[27+lane].line(INK, 3.4, *((radius*math.sin(a), 32-radius*math.cos(a))
                                         for a in np.linspace(0, math.pi/2, 17)))
    marks[30].rect(INK, 12, 0, 18, 32).rect(INK, 20, 0, 22, 32)
    # Light behind the old reeded glass over the concrete door. Leave room
    # for the yarn to disappear under the brass at the upper edge.
    glass = marks[31]
    glass.rect(BRIGHT | 0x246, 0, 0, 32, 31).rect(BRIGHT | 0x49D, 0, 28, 32, 30)
    glass.rect(BRIGHT | 0x37B, 2, 3, 30, 26).rect(BRIGHT | 0x7CF, 3, 4, 29, 24)
    for x in range(4, 28, 6):
        glass.rect(BRIGHT | 0x9EF, x, 4, x+4, 24).rect(BRIGHT | 0xCFF, x, 9, x+4, 20)
    glass.rect(BRIGHT | 0x368, 0, 5, 32, 7).rect(BRIGHT | 0xFFF, 3, 21, 29, 23)


def yarn():
    """Masks take the owner's dye in kits.yarn. All six meet at the middle
    of an edge. The last pair are the scarf, twelve texels to a course.
    """
    thread = 0xEEE
    marks[328].line(thread, 2, (0, 16), (4, 16), (10, 14.8), (17, 14.5),
                    (25, 16.8), (29, 16), (32, 16))
    marks[329].line(thread, 2, (0, 16), (5, 16), (11, 17), (14, 19),
                    (16, 23), (16.5, 26), (16, 32))
    marks[330].line(thread, 2, (0, 16), (6, 16), (13, 14), (19, 18),
                    (21, 23), (18, 26), (13, 25), (12, 21), (15, 16),
                    (21, 13.5), (27, 16), (32, 16))
    # A single tail winds neatly into the middle, like a coil on a saucer.
    m = marks[331]
    m.line(thread, 2, (0, 16), (4, 16), (7, 21), (10, 24), (16, 26))
    m.line(thread, 2, *((16 + (10-i*.096)*math.sin(i*.18),
                         16 + (10-i*.096)*math.cos(i*.18)) for i in range(91)))
    marks[332].line(thread, 2, (0, 16), (7, 16), (19, 22), (21, 27), (17, 29),
                    (10, 23), (12, 14), (18, 6), (23, 7), (22, 14), (9, 23),
                    (5, 22), (6, 17), (17, 13), (25, 18), (24, 22), (19, 22),
                    (8, 11), (8, 7), (13, 6), (19, 13), (26, 16), (32, 16))
    m = marks[333]
    m.line(thread, 2, (0, 16), (6, 16), (18, 14), (29, 16), (32, 16))
    for x, y, h in ((6, 16, 6), (13, 15, 11), (17, 14, 5), (24, 15, 8)):
        m.poly(thread, (x-1.8, y), (x+1.6, y), (x+.25, y-h))
    # A deep teal stocking stitch with a pearl selvedge. A mitred turn
    # swaps the run of the ribs at the fold.
    v, u = np.indices((32, 32))
    for bend in (False, True):
        along, cross = (np.maximum(31-u, v), np.minimum(31-u, v)) if bend else (u, v)
        edge = np.minimum(cross-10, 21-cross)
        paint = marks[334 + bend].px
        paint[edge == 0] = 0x542
        paint[edge == 1] = 0xBFA
        paint[edge >= 2] = 0x994
        paint[(edge >= 2) & ((along + abs(cross % 4 - 2)) % 4 < 2)] = 0xCB2
        paint[(edge > 0) & (along == 6)] = 0xEED
        paint[(edge > 0) & (along == 8)] = 0x882


def make():
    """Keep the original picture numbers, then add the new signs and faces."""
    machines()
    hall_marks()
    small_signs()
    homecoming()
    lettering()
    queue()
    miniature_joinery()
    gallery()
    yarn()
    m = marks
    # 0, 1: one dot of the line between a switch and what it moves
    m[0].rect(0x433, 14, 14, 18, 18)
    m[1].rect(TEAL, 14, 14, 18, 18)
    # 2: a box;  3: a box goes on a button
    m[2].rect(INK, 7, 7, 25, 25).rect(CLEAR, 9, 9, 23, 23).rect(INK, 12, 12, 20, 20)
    m[3].rect(INK, 10, 15, 22, 27).rect(CLEAR, 12, 17, 20, 25).rect(INK, 14, 19, 18, 23)
    m[3].poly(INK, (13, 12), (19, 12), (16, 8.6)).rect(INK, 6, 3, 26, 5).rect(INK, 9, 5, 23, 7)
    # 4: walk through a cleft
    m[4].gem(INK, 21, 16, 5, 12, 2.4, 1.8).man(9, 7, 0.8, 0.6)
    m[4].line(INK, 1.6, (2, 4), (13, 4)).poly(INK, (13, 1.6), (13, 6.4), (16.6, 4))
    # 5: fast in, fast out
    m[5].line(INK, 1.4, (3, 29), (3, 13)).line(INK, 1.4, (3, 13), (6, 6), (14, 3))
    m[5].man(7, 17, 0, 1.6).line(INK, 1.4, (15, 9), (23, 14), (29, 15)).poly(INK, (27, 12), (27, 18), (31.6, 15.2))
    m[5].gem(INK, 11, 4.6, 6, 2.6, 1.2, 1.4)
    # 6: beam and receiver
    m[6].rect(INK, 3, 11, 7, 21).line(0x33C, 1.6, (8, 16), (23, 16)).ring(INK, 26, 16, 4.6, 1.8).disc(0x33C, 26, 16, 1.6)
    # 7: do not fall
    m[7].man(15, 13, -1.4, 3).line(INK, 1.4, (3, 9), (8, 9)).line(INK, 1.4, (24, 9), (29, 9))
    for x in (9, 13, 17, 21):
        m[7].rect(INK, x, 2, x + 2, 5)
    # 8: the bus
    m[8].rect(INK, 2, 12, 5, 21).line(INK, 1.6, (6, 14), (30, 14)).man(18, 15, 0.8, 0.6)
    for x in (9, 14, 19, 24):
        m[8].rect(INK, x, 10, x + 2, 12)
    # 9, 10: the way out, to the right and to the left
    for k in (9, 10):
        f = (lambda x: x) if k == 9 else (lambda x: 32 - x)
        m[k].poly(INK, *[(f(x), y) for x, y in ((3, 13), (17, 13), (17, 7), (29, 16), (17, 25), (17, 19), (3, 19))])
    # 11: the pad;  12: hurry
    m[11].rect(INK, 3, 5, 15, 7).man(9, 11, 0.6, 2).line(INK, 1.4, (14, 14), (19, 22), (25, 22), (28, 15))
    m[11].poly(INK, (25, 16.4), (31, 16), (28.6, 11.6))
    m[12].ring(INK, 16, 16, 11, 2).line(INK, 1.8, (16, 16), (16, 23)).line(INK, 1.8, (16, 16), (21, 13)).rect(INK, 14, 27, 18, 30)
    # 13: somebody watches
    m[13].line(INK, 1.8, (3, 16), (9, 22), (16, 24), (23, 22), (29, 16), (23, 10), (16, 8), (9, 10), (3, 16))
    m[13].disc(INK, 16, 16, 4.6).disc(CLEAR, 17.6, 17.6, 1.4)
    # 14, 15: a lock that is shut (amber) and open (teal)
    m[14].gem(0x222, 16, 16, 9, 9, 3).line(AMBER, 2.4, (12, 12), (20, 20)).line(AMBER, 2.4, (12, 20), (20, 12))
    m[15].gem(0x222, 16, 16, 9, 9, 3).line(TEAL, 2.4, (11, 16), (14.6, 12), (21, 20.6))
    # 16: the stone;  17: it, cleft in two
    for k, split in ((16, 0), (17, 2.4)):
        for side in (-1, 1):
            x = 16 + side * split
            m[k].poly(0x9B2, (x, 4), (x + side * 4, 4), (x + side * 8, 9), (x + side * 8, 23), (x + side * 4, 28), (x, 28))
            m[k].poly(0xCE6, (x, 9), (x + side * 2.6, 9), (x + side * 4.4, 11), (x + side * 4.4, 21), (x + side * 2.6, 23), (x, 23))
            m[k].poly(0x561, (x, 4), (x + side * 4, 4), (x + side * 8, 9), (x + side * 4.4, 11), (x + side * 2.6, 9), (x, 9))
    # 18..: scratched by somebody who had a lot of time
    for i in range(5):
        x = 4 + i * 5.4
        m[18].line(0x112, 1.0, (x, 9 + i % 2), (x + 0.8, 22 - i % 3))
    m[18].line(0x112, 1.0, (2, 11), (27, 20))
    # a loop with nothing in it
    for k in range(11):
        a0, a1 = math.radians(60 + k * 28), math.radians(60 + k * 28 + 28)
        m[19].line(0x112, 1.4, (16 + 10 * math.cos(a0), 16 + 10 * math.sin(a0)), (16 + 10 * math.cos(a1), 16 + 10 * math.sin(a1)))
    m[19].poly(0x112, (18, 21.6), (18.6, 29.6), (25.6, 25))
    # a sleeping face
    m[20].ring(0x112, 14, 14, 10, 1.4).line(0x112, 1.2, (8, 16), (10, 15), (12, 16)).line(0x112, 1.2, (16, 16), (18, 15), (20, 16))
    m[20].line(0x112, 1.2, (11, 9), (14, 8), (17, 9))
    m[20].line(0x112, 1.2, (23, 30), (28, 30), (23, 25), (28, 25))
    # an arrow that means up;  a hand
    m[21].poly(INK, (13, 3), (19, 3), (19, 17), (25, 17), (16, 29), (7, 17), (13, 17))
    m[22].disc(0x33A, 16, 12, 6)
    for i, a in enumerate((150, 112, 90, 68, 30)):
        r = (9, 14, 16, 14, 10)[i]
        t = math.radians(a)
        m[22].line(0x33A, 2.6, (16 + 5 * math.cos(t), 12 + 5 * math.sin(t)), (16 + r * math.cos(t), 12 + r * math.sin(t)))
    # stripes, a corner of a frame, a bar of it
    for i in range(-1, 5):
        m[23].poly(0x2AD, (i * 8, 12), (i * 8 + 4, 12), (i * 8 + 12, 20), (i * 8 + 8, 20))
    for code in (*range(33, 96), ord("|")):
        for x, y in font.pixels(chr(code)):
            m[code].px[y + 11, x + 13] = INK


def far_writing():
    """Words of two texels' height across the whole width; the third piece ends
    early, the fourth is a time in brackets."""
    words = ((5, 3, 6, 2, 7, 4), (3, 6, 4, 5, 2, 6), (4, 2, 5), ())
    for k, row in enumerate(words):
        for shine in (0, 1):
            ink = BRIGHT | (0xAE9 if shine else 0x232)
            px = marks[320 + k + 4 * shine].px
            x = 0
            for n in row:
                px[15:17, x:min(x + n, 32)] = ink
                x += n + 1
            if not row:
                px[14:18, 4] = px[14:18, 26] = ink
                px[15:17, 14:24] = ink


def main():
    """Write the decal atlas, optionally showing every picture on grey."""
    make()
    far_writing()
    data = struct.pack("<i", COUNT) + b"".join(m.px.astype("<u2").tobytes() for m in marks)
    with open(os.path.join(HERE, "..", "data", "decals.dat"), "wb") as f:
        f.write(data)
    if len(sys.argv) > 1:
        sheet = Image.new("RGB", (16 * 34, ((COUNT + 15) // 16) * 34), (150, 152, 156))
        for i, m in enumerate(marks):
            for y in range(32):
                for x in range(32):
                    c = int(m.px[y, x])
                    if c != CLEAR:
                        sheet.putpixel((i % 16 * 34 + x, i // 16 * 34 + 31 - y), ((c & 15) * 17, (c >> 4 & 15) * 17, (c >> 8 & 15) * 17))
        sheet.resize((sheet.width * 3, sheet.height * 3), Image.NEAREST).save(sys.argv[1])


if __name__ == "__main__":
    main()
