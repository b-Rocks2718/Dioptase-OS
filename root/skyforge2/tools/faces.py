"""The three faces of the interface, drawn from strokes: nothing is taken from any font file.

DISPLAY and HEAD share one skeleton of straight strokes whose corners are cut at 45 degrees, the
same cut the panels of the display have. It is laid out in pixels at each size, so stems stand
on whole pixels, and only the diagonals are smoothed, against the dark edge that every letter of
these two carries: they can stand on snow and on night alike. SMALL is set pixel by pixel.
Figures all have one width, so that numbers can roll without trembling.
"""
from functools import lru_cache
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

FINE = 8                             # subpixels a side
EDGE = '#050914'

# Strokes in a box 8 wide and 12 high (some are wider or narrower), y downwards. A stroke that
# ends where it began is closed. The middle bar lies at 6.
SKELETON = {
    'A': [[(0,12),(0,2.5),(2.5,0),(8,0),(8,12)], [(0,7),(8,7)]],
    'B': [[(0,0),(6,0),(7.4,1.4),(7.4,4.6),(6,6),(0,6)], [(6,6),(8,8),(8,10),(6,12),(0,12),(0,0)]],
    'C': [[(8,0),(2.5,0),(0,2.5),(0,9.5),(2.5,12),(8,12)]],
    'D': [[(0,0),(5.5,0),(8,2.5),(8,9.5),(5.5,12),(0,12),(0,0)]],
    'E': [[(7.6,0),(0,0),(0,12),(7.6,12)], [(0,6),(6.4,6)]],
    'F': [[(7.6,0),(0,0),(0,12)], [(0,6),(6.4,6)]],
    'G': [[(8,0),(2.5,0),(0,2.5),(0,9.5),(2.5,12),(8,12),(8,6),(4.6,6)]],
    'H': [[(0,0),(0,12)], [(8,0),(8,12)], [(0,6),(8,6)]],
    'I': [[(0,0),(0,12)]],
    'J': [[(7,0),(7,9.5),(4.5,12),(0,12),(0,9)]],
    'K': [[(0,0),(0,12)], [(8,0),(8,2.5),(4.5,6),(0,6)], [(4.5,6),(8,9.5),(8,12)]],
    'L': [[(0,0),(0,12),(7.4,12)]],
    'M': [[(0,12),(0,0)], [(0,.7),(5,7),(10,.7)], [(10,0),(10,12)]],
    'N': [[(0,12),(0,0)], [(0,.8),(8,11.2)], [(8,0),(8,12)]],
    'O': [[(2.5,0),(5.5,0),(8,2.5),(8,9.5),(5.5,12),(2.5,12),(0,9.5),(0,2.5),(2.5,0)]],
    'P': [[(0,12),(0,0),(6,0),(8,2),(8,5),(6,7),(0,7)]],
    'Q': [[(2.5,0),(5.5,0),(8,2.5),(8,9.5),(5.5,12),(2.5,12),(0,9.5),(0,2.5),(2.5,0)], [(4.6,8),(8.6,12.6)]],
    'R': [[(0,12),(0,0),(6,0),(8,2),(8,5),(6,7),(0,7)], [(4,7),(8,11),(8,12)]],
    'S': [[(8,0),(2,0),(0,2),(0,4),(2,6),(6,6),(8,8),(8,10),(6,12),(0,12)]],
    'T': [[(0,0),(8,0)], [(4,0),(4,12)]],
    'U': [[(0,0),(0,9.5),(2.5,12),(5.5,12),(8,9.5),(8,0)]],
    'V': [[(0,0),(0,3),(4,12),(8,3),(8,0)]],
    'W': [[(0,0),(0,9.5),(2,12),(5,8),(8,12),(10,9.5),(10,0)]],
    'X': [[(0,0),(0,1),(8,11),(8,12)], [(8,0),(8,1),(0,11),(0,12)]],
    'Y': [[(0,0),(0,2.5),(4,6.5),(8,2.5),(8,0)], [(4,6.5),(4,12)]],
    'Z': [[(0,0),(8,0),(8,1.5),(0,10.5),(0,12),(8,12)]],
    '0': [[(2,0),(6,0),(8,2),(8,10),(6,12),(2,12),(0,10),(0,2),(2,0)]],
    '1': [[(1,2.5),(4,0),(4,12)], [(1,12),(7,12)]],
    '2': [[(0,0),(6,0),(8,2),(8,4),(6,6),(2,6),(0,8),(0,12),(8,12)]],
    '3': [[(0,0),(6,0),(8,2),(8,4),(6,6),(8,8),(8,10),(6,12),(0,12)], [(2,6),(6,6)]],
    '4': [[(0,0),(0,7),(8,7)], [(6.6,0),(6.6,12)]],
    '5': [[(8,0),(0,0),(0,5),(6,5),(8,7),(8,10),(6,12),(0,12)]],
    '6': [[(7,0),(2,0),(0,2),(0,10),(2,12),(6,12),(8,10),(8,7),(6,5),(0,5)]],
    '7': [[(0,0),(8,0),(8,3),(3.4,8),(3.4,12)]],
    '8': [[(2,0),(6,0),(8,2),(8,4),(6,6),(2,6),(0,4),(0,2),(2,0)], [(2,6),(6,6),(8,8),(8,10),(6,12),(2,12),(0,10),(0,8),(2,6)]],
    '9': [[(1,12),(6,12),(8,10),(8,2),(6,0),(2,0),(0,2),(0,5),(2,7),(8,7)]],
    '!': [[(0,0),(0,6)], [(0,11.8),(0,12)]], '.': [[(0,11),(0,12)]], ':': [[(0,3),(0,4)], [(0,9),(0,10)]],
    ',': [[(1,10.6),(1,12),(0,13.4)]], ';': [[(1,3),(1,4)], [(1,10),(1,12),(0,13.4)]],
    '?': [[(0,0),(6,0),(8,2),(8,4),(6,6),(4,6),(4,7)], [(4,11.8),(4,12)]],
    '-': [[(0,6),(5,6)]], '+': [[(0,6),(6,6)], [(3,3),(3,9)]], '=': [[(0,4),(6,4)], [(0,8),(6,8)]],
    "'": [[(0,0),(0,2.4)]], '"': [[(0,0),(0,2.4)], [(3.4,0),(3.4,2.4)]], '/': [[(5,0),(0,12)]], '\\': [[(0,0),(5,12)]],
    '(': [[(2.5,0),(0,2.5),(0,9.5),(2.5,12)]], ')': [[(0,0),(2.5,2.5),(2.5,9.5),(0,12)]],
    '[': [[(2.5,0),(0,0),(0,12),(2.5,12)]], ']': [[(0,0),(2.5,0),(2.5,12),(0,12)]],
    '<': [[(4,1.5),(0,6),(4,10.5)]], '>': [[(0,1.5),(4,6),(0,10.5)]],
    '%': [[(8,0),(0,12)], [(0,0),(2,0),(2,3),(0,3),(0,0)], [(6,9),(8,9),(8,12),(6,12),(6,9)]],
    '&': [[(8,12),(1,4),(1,2),(3,0),(5,2),(0,8),(0,10),(2,12),(5,12),(8,8)]],
    '*': [[(3,2),(3,8)], [(0,3.4),(6,6.6)], [(6,3.4),(0,6.6)]], '#': [[(2,1),(2,11)], [(6,1),(6,11)], [(0,4),(8,4)], [(0,8),(8,8)]],
    '_': [[(0,12),(8,12)]], '|': [[(0,0),(0,13)]], '^': [[(0,3),(3,0),(6,3)]], '~': [[(0,7),(2,5),(5,7),(7,5)]],
    '$': [[(8,1),(2,1),(0,3),(2,6),(6,6),(8,9),(6,11),(0,11)], [(4,-.5),(4,12.5)]],
    '@': [[(6,8),(3,8),(3,4),(6,4),(6,8),(8,8),(8,2),(6,0),(2,0),(0,2),(0,10),(2,12),(8,12)]],
    '`': [[(0,0),(2,2)]], '{': [[(3,0),(1.4,1.4),(1.4,4.6),(0,6),(1.4,7.4),(1.4,10.6),(3,12)]],
    '}': [[(0,0),(1.6,1.4),(1.6,4.6),(3,6),(1.6,7.4),(1.6,10.6),(0,12)]],
}


def outline(path, half):
    """The four corners of every piece of a stroke: mitred where it bends, square at open ends."""
    p = [np.array(q, float) for q in path]
    ring = len(p) > 2 and np.allclose(p[0], p[-1])
    if ring:
        p = p[:-1]
    n = len(p)
    if n == 2 and np.allclose(p[0], p[1]):
        p[1] = p[1]+(0, 1e-6)
    way = lambda a, b: (b-a)/np.hypot(*(b-a))
    sides = []
    for i in range(n):
        into = way(p[i-1], p[i]) if ring or i else None
        out = way(p[i], p[(i+1) % n]) if ring or i < n-1 else None
        a, b = (into if into is not None else out), (out if out is not None else into)
        na, nb = np.array([-a[1], a[0]]), np.array([-b[1], b[0]])
        m = na+nb
        m = m/max(np.dot(m, na), .35)*half
        at = p[i]
        if into is None:
            at = at-out*half
        if out is None:
            at = at+into*half
        sides.append((at+m, at-m))
    ends = [(i, (i+1) % n) for i in range(n if ring else n-1)]
    return [(sides[i][0], sides[j][0], sides[j][1], sides[i][1]) for i, j in ends]


def fine_ink(paths, w, h, half, lean, squeeze):
    """Strokes on a w by h pixel field, FINE times as fine. `squeeze` widens upright strokes."""
    big = Image.new('L', (w*FINE, h*FINE))
    d = ImageDraw.Draw(big)
    for path in paths:
        for piece in outline(path, half):
            d.polygon([((x*squeeze+lean*(h-y))*FINE-.5, y*FINE-.5) for x, y in piece], fill=255)
    return np.asarray(big, float)/255


def ink(paths, w, h, half, lean, squeeze):
    """The same as coverage 0..1 of the pixels."""
    return fine_ink(paths, w, h, half, lean, squeeze).reshape(h, FINE, w, FINE).mean(axis=(1, 3))


def dressed(cover, light, reach=1):
    """Letters as levels of grey that the game tints, on a dark edge `reach` pixels wide."""
    h, w = cover.shape
    solid = Image.fromarray((cover*255).astype('B'))
    alpha = np.asarray(solid.filter(ImageFilter.MaxFilter(2*reach+1)), float)/255
    grey = 17+(light*255-17)*cover
    out = np.zeros((h, w, 4), 'B')
    out[..., :3] = np.clip(np.where(cover > .06, grey, 17), 17, 255)[..., None]
    out[..., 3] = np.where(alpha > .4, 255, 0)
    return Image.fromarray(out)


class Face:
    """One size of the skeleton: cap height, stem widths and the light that falls on it."""

    def __init__(self, high, wide, across, upright, lean, gap, blank, light, half_grid):
        self.high, self.wide, self.across, self.upright = high, wide, across, upright
        self.lean, self.gap, self.blank, self.light, self.grid = lean, gap, blank, light, half_grid

    def path(self, stroke):
        """A stroke of the skeleton in pixels, ends of the box exactly on the letter's edge."""
        fx = (self.wide-self.upright)/8
        fy = (self.high-self.across)/12
        step = self.grid
        # x is kept in units in which an upright stem is as wide as a level one is high.
        s = self.upright/self.across
        return [((round(x*fx/step)*step+self.upright/2)/s, round(y*fy/step)*step+self.across/2) for x, y in stroke]

    @lru_cache(None)
    def glyph(self, ch):
        c = ch.upper() if ch.upper() in SKELETON else ch
        if ch == ' ':
            return Image.new('RGBA', (self.blank, self.high+4))
        strokes = SKELETON[c]
        s = self.upright/self.across
        edge = 1
        paths = [[(x+edge/s, y+edge) for x, y in self.path(p)] for p in strokes]
        right = max(x for p in paths for x, _ in p)*s+self.upright/2
        h = self.high+4
        w = int(np.ceil(right+self.lean*h))+edge+self.gap
        if ch.isdigit():
            full = (8*(self.wide-self.upright)/8+self.upright)+edge
            w = int(np.ceil(full+self.lean*h))+edge+self.gap
        cover = ink(paths, w, h, self.across/2, self.lean, s)
        rows = np.array([self.light((y-.5)/self.high) for y in range(h)])[:, None]
        return dressed(cover, np.broadcast_to(rows, cover.shape))


def display_light(t):
    """Sky above, a dark horizon a little under the middle, ground below: polished metal."""
    t = min(max(t, 0), 1)
    return 1. if t < .30 else 1-.10*(t-.30)/.24 if t < .54 else .60+.36*(t-.54)/.46


def head_light(t):
    return 1. if t < .5 else .86


DISPLAY = Face(18, 14, 3, 4, .19, 0, 11, display_light, .5)
HEAD = Face(10, 8, 2, 2, 0, 0, 5, head_light, 1)

# SMALL: capitals 7 high on rows 0..6, two rows below the line. '#' is ink.
PIXELS = """
A .###. #...# #...# ##### #...# #...# #...#
B ####. #...# #...# ####. #...# #...# ####.
C .#### #.... #.... #.... #.... #.... .####
D ####. #...# #...# #...# #...# #...# ####.
E ##### #.... #.... ####. #.... #.... #####
F ##### #.... #.... ####. #.... #.... #....
G .#### #.... #.... #.### #...# #...# .####
H #...# #...# #...# ##### #...# #...# #...#
I ### .#. .#. .#. .#. .#. ###
J ...## ....# ....# ....# #...# #...# .###.
K #...# #..#. #.#.. ##... #.#.. #..#. #...#
L #.... #.... #.... #.... #.... #.... #####
M #...# ##.## #.#.# #.#.# #...# #...# #...#
N #...# ##..# ##..# #.#.# #..## #..## #...#
O .###. #...# #...# #...# #...# #...# .###.
P ####. #...# #...# ####. #.... #.... #....
Q .###. #...# #...# #...# #.#.# #..#. .##.#
R ####. #...# #...# ####. #.#.. #..#. #...#
S .#### #.... #.... .###. ....# ....# ####.
T ##### ..#.. ..#.. ..#.. ..#.. ..#.. ..#..
U #...# #...# #...# #...# #...# #...# .###.
V #...# #...# #...# #...# .#.#. .#.#. ..#..
W #...# #...# #...# #.#.# #.#.# ##.## #...#
X #...# #...# .#.#. ..#.. .#.#. #...# #...#
Y #...# #...# .#.#. ..#.. ..#.. ..#.. ..#..
Z ##### ....# ...#. ..#.. .#... #.... #####
0 .###. #...# #..## #.#.# ##..# #...# .###.
1 ..#.. .##.. ..#.. ..#.. ..#.. ..#.. .###.
2 .###. #...# ....# ..##. .#... #.... #####
3 ####. ....# ....# .###. ....# ....# ####.
4 #..#. #..#. #..#. ##### ...#. ...#. ...#.
5 ##### #.... ####. ....# ....# #...# .###.
6 .###. #.... #.... ####. #...# #...# .###.
7 ##### ....# ...#. ...#. ..#.. ..#.. ..#..
8 .###. #...# #...# .###. #...# #...# .###.
9 .###. #...# #...# .#### ....# ....# .###.
a .... .... .##. ...# .### #..# .###
b #... #... ###. #..# #..# #..# ###.
c ... ... .## #.. #.. #.. .##
d ...# ...# .### #..# #..# #..# .###
e .... .... .##. #..# #### #... .###
f .## #.. ### #.. #.. #.. #..
g .... .... .### #..# #..# #..# .### ...# .##.
h #... #... ###. #..# #..# #..# #..#
i # . # # # # #
j .# .. .# .# .# .# .# .# #.
k #... #... #..# #.#. ##.. #.#. #..#
l #. #. #. #. #. #. .#
m ..... ..... ##.#. #.#.# #.#.# #.#.# #.#.#
n .... .... ###. #..# #..# #..# #..#
o .... .... .##. #..# #..# #..# .##.
p .... .... ###. #..# #..# #..# ###. #... #...
q .... .... .### #..# #..# #..# .### ...# ...#
r ... ... #.# ##. #.. #.. #..
s .... .... .### #... .##. ...# ###.
t .#. .#. ### .#. .#. .#. ..#
u .... .... #..# #..# #..# #..# .###
v ..... ..... #...# #...# .#.#. .#.#. ..#..
w ..... ..... #.#.# #.#.# #.#.# #.#.# .#.#.
x ..... ..... #...# .#.#. ..#.. .#.#. #...#
y .... .... #..# #..# #..# #..# .### ...# .##.
z .... .... #### ...# .##. #... ####
! # # # # # . #
" #.# #.# ... ... ... ... ...
# .#.#. .#.#. ##### .#.#. ##### .#.#. .#.#.
$ ..#.. .#### #.#.. .###. ..#.# ####. ..#..
% ##..# ##..# ...#. ..#.. .#... #..## #..##
& .##.. #..#. #..#. .##.. #.#.# #..#. .##.#
' # # . . . . .
( .# #. #. #. #. #. .#
) #. .# .# .# .# .# #.
* ..... #.#.# .###. ##### .###. #.#.# .....
+ ..... ..#.. ..#.. ##### ..#.. ..#.. .....
, .. .. .. .. .. .# .# #.
- .... .... .... #### .... .... ....
. . . . . . . #
/ ....# ....# ...#. ..#.. .#... #.... #....
: . . # . . # .
; .. .. .# .. .. .# .# #.
< ...# ..#. .#.. #... .#.. ..#. ...#
= .... .... #### .... #### .... ....
> #... .#.. ..#. ...# ..#. .#.. #...
? .###. #...# ....# ..##. ..#.. ..... ..#..
@ .###. #...# #.### #.#.# #.### #.... .####
[ ## #. #. #. #. #. ##
\\ #.... #.... .#... ..#.. ...#. ....# ....#
] ## .# .# .# .# .# ##
^ ..#.. .#.#. #...# ..... ..... ..... .....
_ ..... ..... ..... ..... ..... ..... #####
` #. .# .. .. .. .. ..
{ ..# .#. .#. #.. .#. .#. ..#
| # # # # # # # #
} #.. .#. .#. ..# .#. .#. #..
~ ..... ..... .#..# #.#.# #..#. ..... .....
"""
SMALL = {}
for row in PIXELS.strip('\n').split('\n'):
    name, *lines = row.split(' ')
    SMALL['\\' if name == '\\' or name == '\\\\' else name] = lines


def small(ch):
    """A letter of SMALL with a dark edge all round. Its ink begins at (1, 1); the next letter's
    edge covers this one's last column, so letters advance by one less than their width."""
    if ch == ' ':
        return Image.new('RGBA', (5, 11))
    lines = SMALL[ch]
    w = max(map(len, lines))
    on = np.zeros((11, w+2), bool)
    for y, line in enumerate(lines):
        for x, c in enumerate(line):
            on[y+1, x+1] = c == '#'
    alpha = np.asarray(Image.fromarray((on*255).astype('B')).filter(ImageFilter.MaxFilter(3)))
    out = np.full((11, w+2, 4), 17, 'B')
    out[..., 3] = alpha
    for y in range(11):
        out[y][on[y]] = (255, 255, 255, 255) if y < 5 else (232, 232, 232, 255)
    return Image.fromarray(out)


def label(text, letter, gap=0):
    """A word set from one of the faces, as the game sets it."""
    parts = [letter(c) for c in text]
    im = Image.new('RGBA', (sum(p.width+gap for p in parts)-gap, max(p.height for p in parts)))
    x = 0
    for p in parts:
        im.alpha_composite(p, (x, 0))
        x += p.width+gap
    return im
