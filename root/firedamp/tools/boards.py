"""The instruments at the hearth. Paint the actual materials of the frames
first, then light the whole still life. Coordinates are in cells, including
the places reserved for sprites. See artui.py for the fitting dimensions.
"""
from math import sin, pi, tau

import numpy as np
from PIL import Image, ImageDraw

from paint import noise, spoke, curve

HOOKS = [(34+36*i, 24+28*j) for j in range(3) for i in range(8)]
RING = [(76, 128), (110, 148), (110, 188), (76, 208), (42, 188), (42, 148)]

BONE, LEMON, GOLD, HIDE = '#ffe6a4', '#ffca6f', '#cc8644', '#824c30'
IRON, BLACK, SOOT, SEA, TILE = '#514051', '#14101d', '#2d2029', '#264350', '#457582'


def disc(d, x, y, r, c):
    """Fill even a single dot on the pin of an instrument."""
    if r == 0:
        d.point((x, y), c)
    else:
        d.ellipse((x-r, y-r, x+r, y+r), c)


def nail(d, x, y, big=False):
    """Round the lit shoulder of each nail over its shadow."""
    r = 2 if big else 1
    disc(d, x, y+1, r+1, BLACK)
    disc(d, x, y, r, HIDE)
    disc(d, x, y-1, r-1, GOLD)
    d.point((x-int(big), y-1), BONE)


def cutbox(d, box, r, c, outline=None):
    """Clip four equal mitres in a panel or sheet."""
    x, y, u, v = box
    pts = [(x+r, y), (u-r, y), (u, y+r), (u, v-r), (u-r, v),
           (x+r, v), (x, v-r), (x, y+r)]
    d.polygon(pts, c, outline)


def border(d, box, r=6):
    """A brass bead, high on the left, over a darker grooved inside edge."""
    x, y, u, v = box
    for i, c in enumerate((BLACK, HIDE, GOLD, SOOT, BLACK)):
        cutbox(d, (x+i, y+i, u-i, v-i), max(0, r-i), None, c)
    d.line([(x+2, v-r-2), (x+2, y+r), (x+r, y+2), (u-r, y+2)], LEMON)
    d.line([(x+r, v-1), (u-r, v-1), (u-1, v-r), (u-1, y+r)], IRON)


def stock(w, h, seed, board=False):
    """Old walnut or blued metal, with long grain bending around a few knots."""
    y, x = np.mgrid[:h, :w]
    cloud = noise(seed, 5, 4, 4, x, y, (w, h))
    if board:
        fibres = noise(seed+6, 5, 40, 3, x, y, (w, h))
        wave = .7*cloud+.55*fibres
        for i, j in [(86, 71), (260, 26), (42, 12), (177, 83)]:
            wave += 4*np.exp(-((y-j)/5)**2-((x-i)/14)**2)
        ring = np.cos(1.86*y+wave*3)
        a = (1+.25*cloud+.14*fibres+.1*ring+.2*np.maximum(0, ring-.7))
        a += .16*np.sin(x*.06+y*.03)
        wood = a[..., None]*(87, 47, 38)
        return Image.fromarray(np.uint8(wood+(0, 1, 10)))
    a = .4*cloud + .8*np.exp(-((x-.56*w)/(.69*w))**2-((y-.4*h)/(.65*h))**2)
    return Image.fromarray(np.uint8((21, 17, 29)+a[..., None]*(16, 21, 26)))


def field(im, x, y, w, h):
    """Elliptical pool of light in display space."""
    j, i = np.ogrid[:im.height, :im.width]
    return np.exp(-((i-x)/w)**2-((j-y)/h)**2)[..., None]


def lit(im, strength=1., spill=0):
    """Undo the shoulder of the display curve. Return coverage separately."""
    light = (np.asarray(im.convert('RGB'), float)*strength+spill)/255
    linear = -np.log1p(-np.minimum(.996, np.clip(light, 0, 1)**2))/2.33
    return linear, np.asarray(im.convert('RGBA'))[:, :, 3] != 0


def blaze(d, x, y, size=1):
    """Trace the forked coal mark into the fluted brass surround."""
    for mask, c in [([(0, 7), (-5, 5), (-6, -3), (-3, 0), (-1, -7), (3, -3),
                      (4, 0), (6, -3), (5, 4)], GOLD),
                    ([(0, 6), (-3, 3), (0, -3), (3, 3)], BONE)]:
        d.polygon([(x+round(i*size), y+round(j*size)) for i, j in mask], c)


def cartouche(d, x, y):
    """A pair of short chased wings, recalling the first hearth's wheel."""
    for side in (-1, 1):
        for i in range(3):
            h = i*2
            d.line([(x+7*side, y+h-2), (x+side*(12+h), y+h-2),
                    (x+side*(16+h), y+h-6), (x+side*(28+2*h), y+h-6)], HIDE if i != 1 else GOLD)
        disc(d, x+36*side, y-2, 1, GOLD)
    disc(d, x, y, 9, BLACK)
    disc(d, x, y, 8, GOLD)
    disc(d, x, y, 7, SOOT)
    blaze(d, x, y, .74)


def panel(tablet=False):
    """Mount a short tablet in stone or suspend an enamelled options plaque."""
    w, h = (280, 72) if tablet else (200, 150)
    im = stock(w, h, 92 if tablet else 93).convert('RGBA')
    d = ImageDraw.Draw(im)
    r = 8
    mask = Image.new('L', im.size)
    cutbox(ImageDraw.Draw(mask), (0, 0, w-1, h-1), r, 255)
    im.putalpha(mask)
    border(d, (0, 0, w-1, h-1), r)
    cutbox(d, (6, 6, w-7, h-7), 6, None, '#624236')
    for x, s in [(0, 1), (w-1, -1)]:
        for y, t in [(0, 1), (h-1, -1)]:
            d.polygon([(x+s*i, y+t*j) for i, j in [(2, 22), (2, 8), (8, 2), (30, 2),
                                                       (22, 5), (12, 5), (6, 11), (6, 16)]], HIDE)
            d.line([(x+3*s, y+17*t), (x+3*s, y+9*t), (x+9*s, y+3*t), (x+24*s, y+3*t)], GOLD)
            nail(d, x+7*s, y+7*t)
            d.line([(x+8*s, y+20*t), (x+8*s, y+14*t), (x+14*s, y+8*t), (x+32*s, y+8*t)], GOLD)
            d.point((x+11*s, y+11*t), LEMON)
        if tablet:
            for i in range(3):
                j = h//2+(i-1)*8
                d.polygon([(x+6*s, j), (x+10*s, j-4), (x+14*s, j), (x+10*s, j+4)], GOLD)
                disc(d, x+10*s, j, 1, SEA if i != 1 else BONE)
        else:
            d.line([(x+6*s, 59), (x+10*s, 65), (x+10*s, 84), (x+6*s, 91)], HIDE)
            for j in (60, 75, 90):
                nail(d, x+6*s, j, j == 75)
    if tablet:
        # A seam in the backing, stopped short of the writing surface.
        for x, y, k in [(45, 0, 1), (249, h-1, -1), (207, 0, 1)]:
            d.line([(x, y), (x+3, y+4*k), (x-1, y+6*k), (x+2, y+10*k)], BLACK)
    else:
        cartouche(d, 100, 10)
        for s in (-1, 1):
            d.line([(100+35*s, h-9), (100+10*s, h-9), (100+6*s, h-12)], GOLD)
        d.polygon([(95, h-10), (100, h-14), (105, h-10), (100, h-6)], GOLD)
        disc(d, 100, h-10, 1, BONE)
    light = .8+field(im, 5, 6, w*.7, h*.8)*.44
    return lit(im, light, field(im, w/2, 1, 48, 23)*(23, 9, 2))


def compass(d, x, y):
    """A brass transit rose with a red north needle and a split tail."""
    for r, c in [(13, BLACK), (12, HIDE), (11, LEMON), (10, SEA)]:
        disc(d, x, y, r, c)
    for i in range(24):
        t = i*tau/24
        d.line([spoke(x, y, t, 8 if i%3 else 6), spoke(x, y, t, 10)], GOLD)
    for i in range(4):
        t = -pi*.42+i*pi/2
        tip = spoke(x, y, t, 13 if i%2 == 0 else 7)
        d.polygon([(x, y), spoke(x, y, t-pi/2, 3), tip], '#ff7540' if i == 0 else BONE)
        d.polygon([(x, y), spoke(x, y, t+pi/2, 3), tip], '#a32f24' if i == 0 else HIDE)
    nail(d, x, y)


def chart():
    """A surveyor's blueprint held by four folding clips. Keep the 256 by
    192 field continuous. Even the scale ticks are outside its margins.
    """
    im = stock(320, 236, 8, True)
    d = ImageDraw.Draw(im)
    border(d, (1, 1, 318, 234))
    cutbox(d, (7, 6, 313, 233), 6, BLACK)
    cutbox(d, (7, 5, 311, 231), 5, '#676046', '#bc9457')
    cutbox(d, (9, 6, 310, 229), 4, '#223a45', '#658587')
    cutbox(d, (10, 7, 309, 228), 3, None, '#47707a')
    # Faint contours traverse the margins only. Rule a scale along two axes.
    for k in range(4):
        for s in (1, -1):
            for j in range(15, 228, 54):
                pts = [(18+round(4*sin(y*.12+k/3))+k*2, y) for y in range(j, min(j+37, 225))]
                d.line([(x if s > 0 else 319-x, y) for x, y in pts], '#32505b')
    d.rectangle((31, 19, 288, 212), '#203440', '#809d94')
    d.rectangle((30, 18, 289, 213), outline='#181e2d')
    for x in range(32, 289, 4):
        n = 1+(x%16 == 0)
        d.line([(x, 17), (x, 18-n)], '#81a6a1' if x%32 else GOLD)
    for x, s in ((30, -1), (289, 1)):
        for y in range(20, 213, 4):
            n = 2 if (y-20)%16 else 5
            d.line([(x+s, y), (x+s*n, y)], GOLD if n > 2 else '#568087')
        for j in (12, 218):
            i = x+11*s
            d.rounded_rectangle((i-7, j-6, i+7, j+6), 2, BLACK)
            d.rectangle((i-6, j-6, i+6, j+4), HIDE)
            d.rectangle((i-6, j-5, i+6, j+2), GOLD)
            d.rectangle((i-5, j-4, i+5, j), HIDE)
            d.line([(i-5, j+1), (i+5, j+1)], LEMON)
            nail(d, i, j-3)
    compass(d, 16, 117)
    # The right rail carries a folding plumb bob in its shallow slot.
    d.line([(303, 59), (303, 151)], HIDE, 2)
    d.line([(303, 63), (303, 149)], GOLD)
    nail(d, 303, 60, True)
    d.polygon([(297, 150), (303, 144), (309, 150), (303, 169)], HIDE)
    d.polygon([(297, 150), (303, 146), (303, 166)], GOLD)
    d.line([(298, 150), (307, 150)], LEMON)
    d.line([(303, 151), (303, 164)], BONE)
    light = .82+.44*field(im, 70, 64, 204, 144)
    return lit(im, light, field(im, 302, 224, 180, 53)*(18, 6, 0))


def checkboard(im):
    """Three horizontal planks. Every empty place shows the bright upturned
    toe of a hook and the shadow of its shank, clear even beside a full row.
    """
    wood = stock(304, 90, 13, True)
    im.paste(wood, (8, 4))
    d = ImageDraw.Draw(im)
    border(d, (7, 3, 312, 95))
    for y in (36, 64):
        for j, c in [(-1, '#371d1d'), (0, BLACK), (1, '#986042')]:
            d.line([(11, y+j), (308, y+j)], c)
    for x in (11, 303):
        d.rectangle((x, 7, x+5, 91), SOOT, IRON)
        d.line([(x+1, 7), (x+1, 90)], HIDE)
        for y in range(11, 90, 14):
            nail(d, x+2, y)
    for i, (x, y) in enumerate(HOOKS):
        # A paler trace, the ghost of the check when it is taken to work.
        d.ellipse((x-9, y-9, x+8, y+9), '#42232a', '#5d3530')
        d.arc((x-9, y-9, x+8, y+9), 125, 243, '#8d4b30')
        d.line([(x, y-6), (x+4, y-2), (x+6, y+3)], '#271524', 2)
        disc(d, x, y-7, 3, BLACK)
        disc(d, x, y-7, 2, HIDE)
        d.line([(x, y-7), (x, y-4), (x-2, y-4), (x-2, y-6)], BLACK, 2)
        d.line([(x, y-7), (x, y-5), (x-2, y-5), (x-2, y-6)], GOLD)
        d.point((x-2, y-6), BONE)
        if i%8 != 7:
            disc(d, x+18, y-1, 1, '#a6683f')
            d.point((x+18, y-2), GOLD)
    cutbox(d, (9, 94, 310, 109), 4, BLACK, HIDE)
    cutbox(d, (11, 95, 308, 107), 2, '#2b1922', '#663329')
    for x in (15, 304):
        nail(d, x, 101)


def grate(d):
    """Inset a little fire basket in the centre of the six copper loops."""
    x, y = 76, 168
    for r, c in [(53, BLACK), (52, IRON), (49, '#462934'), (47, '#301b27'), (46, BLACK)]:
        disc(d, x, y, r, c)
    for i in range(48):
        t = tau*i/48
        d.line([spoke(x, y, t, 47), spoke(x, y, t, 52)], SOOT)
        d.line([spoke(x, y, t, 26), spoke(x, y, t, 29 if i%3 else 35)], HIDE)
    for r, c, w in [(42, HIDE, 5), (41, GOLD, 2), (38, GOLD, 1), (24, HIDE, 1), (22, GOLD, 1)]:
        d.ellipse((x-r, y-r, x+r, y+r), outline=c, width=w)
    for i in range(6):
        u, v = spoke(x, y, tau*i/6, 40)
        nail(d, u, v, True)
    for u, v in RING:
        for r, c in [(11, BLACK), (10, HIDE), (9, GOLD), (8, '#241022')]:
            disc(d, u, v, r, c)
        d.arc((u-9, v-9, u+9, v+9), 210, 335, LEMON)
        d.arc((u-8, v-8, u+8, v+8), 35, 140, '#9f4b29')
        d.ellipse((u-3, v-3, u+3, v+3), outline=HIDE)
        d.point((u, v), GOLD)
    d.polygon([(60, 171), (65, 179), (73, 182), (67, 186), (85, 186),
               (79, 182), (87, 179), (92, 171)], HIDE)
    d.rectangle((62, 174, 90, 176), '#381822')
    d.line([(61, 172), (91, 172)], LEMON)
    for i in range(66, 90, 5):
        disc(d, i, 175, 1, GOLD)
    d.line([(70, 180), (82, 180)], GOLD)
    d.line([(71, 185), (81, 185)], LEMON)
    # One long flame, a hook of smoke and a hot white centre. Dark nicks
    # between the tongues keep the tips separate even in the glare.
    d.line(curve([(76, 160), (83, 151), (68, 147), (73, 144)]), '#69272a')
    d.polygon([(63, 171), (63, 161), (69, 166), (69, 155), (72, 159), (80, 148),
               (79, 157), (83, 164), (87, 158), (85, 168), (91, 166), (88, 171)], '#f64219')
    d.polygon([(65, 171), (66, 166), (70, 168), (73, 161), (74, 164), (78, 154),
               (81, 167), (85, 164), (84, 171)], '#ffa322')
    d.polygon([(70, 171), (74, 166), (75, 168), (78, 161), (80, 171)], BONE)
    for i, j in [(65, 163), (85, 156), (73, 154), (69, 152), (81, 151), (90, 162)]:
        d.point((i, j), LEMON)


def hearth():
    """Hang the hooks above the casting and prop up the Stokers' slate beside it."""
    im = stock(320, 236, 59)
    d = ImageDraw.Draw(im)
    rng = np.random.default_rng(518)
    masonry = stock(320, 236, 99, True)
    for j in range(0, 236, 12):
        for i in range(-18*(j//12%2), 320, 36):
            d.rounded_rectangle((i, j, i+34, j+10), 2, ['#342133', '#462934', '#34222a'][rng.integers(3)])
            d.line([(i+2, j), (i+32, j)], IRON)
            d.line([(i+33, j+3), (i+33, j+9), (i+2, j+9)], '#231926')
    im = Image.blend(im, masonry, .16)
    d = ImageDraw.Draw(im)
    checkboard(im)
    grate(d)
    slate = stock(172, 118, 67)
    im.paste(slate, (138, 113))
    border(d, (138, 113, 309, 230))
    cutbox(d, (144, 119, 303, 224), 6, None, '#654033')
    for i in (144, 303):
        for j in (119, 224):
            nail(d, i, j, True)
    for i in range(48):
        x, y = int(rng.uniform(0, 134)), int(rng.uniform(111, 235))
        if (x-76)**2+(y-168)**2 > 54**2:
            d.line([(x, y), (x+1, y-1)], ['#9a3820', '#e86829', '#802e23'][i%3])
    light = .63+.53*field(im, 96, 100, 192, 138)+.28*field(im, 300, 29, 38, 100)
    # The board stands proud of the brickwork. The hoop throws a long,
    # soft shadow on the cold side of the firebox.
    light[109:116, 12:315] *= np.linspace(.43, 1, 7)[:, None, None]
    light[116:, 310:] *= .53
    light[114:, :135] *= 1.19
    light[:95] *= np.linspace(.82, 1.13, 95)[:, None, None]
    spill = field(im, 76, 168, 24, 19)*(148, 62, 5)+field(im, 61, 184, 78, 88)*(49, 9, 0)
    return lit(im, light, spill)


def pulley(d, x, side):
    """A loose counterweight hangs from each end of the landing beam."""
    y, r = 49, 11
    # The rope returns behind the beam. Its front run goes through the guide
    # at name height to the alternating brass and iron leaves of the weight.
    for off, end in [(-r, 97), (r, 71)]:
        i = x+side*off
        d.line([(i, y), (i, end)], BLACK, 3)
        d.line([(i, y), (i, end)], '#97573c')
        for j in range(y+4, end-1, 5):
            d.line([(i, j), (i+1, j-1)], '#c18b50')
    for radius, c in [(13, BLACK), (12, '#9d623f'), (10, '#502f30'), (9, BLACK)]:
        disc(d, x, y, radius, c)
    for i in range(6):
        end = spoke(x, y, i*tau/6, 10)
        d.line([(x, y), end], '#825139', 2)
        d.line([(x, y), end], '#b77945')
    d.arc((x-r, y-r, x+r, y+r), 191, 312, LEMON)
    d.line([(x-6, 26), (x-6, 39), (x, y), (x+6, 39), (x+6, 26)], IRON, 3)
    d.line([(x-5, 29), (x-5, 38), (x, y), (x+5, 38)], '#996347')
    disc(d, x, y, 5, BLACK)
    disc(d, x, y, 4, GOLD)
    nail(d, x, y, True)
    i = x-r*side
    d.rectangle((x-r-2, 70, x+r+2, 75), SOOT, HIDE)
    nail(d, i, 72)
    # The smaller bottom sheave steps the load away from the writing.
    d.line([(i, 99), (x, 111), (x, 118)], HIDE, 2)
    disc(d, i, 97, 3, IRON)
    nail(d, i, 97)
    cutbox(d, (x-6, 112, x+6, 137), 4, BLACK, '#794434')
    for j in range(114, 133, 5):
        d.line([(x-4, j), (x, j+3), (x+4, j)], '#753f30', 3)
        d.line([(x-4, j), (x, j+3), (x+4, j)], GOLD)
    d.line([(x-3, 138), (x+3, 138)], GOLD)


def hanger(d, x):
    """A forged hook at y=34 on a bolted shoe, with its toe inside the recess."""
    # A sloping reveal opens into the unlit wall behind the check.
    for k, c in enumerate(('#986044', '#442630', '#160f1b', '#25141d')):
        cutbox(d, (x-22+k, 28+k, x+21-k, 69-k), 8-k, c)
    cutbox(d, (x-19, 31, x+18, 66), 6, '#120e19', '#1c101a')
    d.line([(x-16, 66), (x-13, 68), (x+11, 68)], '#af6a41')
    d.line([(x-12, 68), (x-7, 68)], '#d4924c')
    # A shadow falls onto the back of the well clear of the icon.
    d.polygon([(x-7, 31), (x+8, 31), (x+13, 37), (x+8, 43), (x+5, 42)], BLACK)
    cutbox(d, (x-9, 21, x+9, 32), 3, BLACK)
    cutbox(d, (x-8, 20, x+8, 31), 3, '#684139', '#b77945')
    d.line([(x-5, 21), (x+5, 21)], LEMON)
    for i in (-5, 5):
        nail(d, x+i, 25)
    d.rectangle((x-2, 23, x+2, 31), HIDE, BLACK)
    d.line([(x-1, 24), (x-1, 31)], LEMON)
    d.line([(x, 24), (x, 31)], GOLD)
    for r, c in ((5, BLACK), (4, HIDE), (3, GOLD), (2, BLACK)):
        disc(d, x, 34, r, c)
    d.arc((x-4, 30, x+4, 38), 188, 319, BONE)
    # The last bright point touches a tag at either y=40 or y=42.
    d.line([(x, 34), (x+2, 39), (x+1, 42), (x-2, 42), (x-4, 40), (x-4, 38)], HIDE, 2)
    d.line([(x, 34), (x+2, 39), (x+1, 41), (x-2, 41), (x-4, 39)], LEMON)
    d.line([(x-4, 39), (x-4, 38)], BONE)
    d.point((x, 34), BONE)


def landing():
    """Three deep shadow boxes under an iron beam on the lift's two hoists."""
    w, h = 288, 164
    im = stock(w, h, 42).convert('RGBA')
    im.paste(stock(w-10, 54, 184, True), (5, 18))
    d = ImageDraw.Draw(im)
    for j in (43, 59):
        d.line([(6, j), (w-7, j)], '#271422')
        d.line([(6, j+1), (w-7, j+1)], '#77412e')
    # A black iron girder. Each hanger interrupts the upper and lower flanges.
    for y, thick, c in [(18, 14, BLACK), (19, 1, '#926043'), (20, 8, '#3d3039'),
                        (27, 1, '#745548'), (29, 1, '#986144')]:
        d.rectangle((5, y, w-6, y+thick-1), c)
    for x in range(12, w-11, 12):
        nail(d, x, 23)
    for x in (37, 108, 180, 250):
        cutbox(d, (x-4, 20, x+4, 33), 2, IRON, BLACK)
        d.line([(x-3, 22), (x-3, 29)], '#966242')
        nail(d, x, 25, True)
        for j in (42, 50, 58):
            d.line([(x-4, j-2), (x, j+1), (x+4, j-2)], BLACK, 2)
            d.line([(x-4, j-2), (x, j+1), (x+4, j-2)], '#9e5737')
    for x in (72, 144, 216):
        hanger(d, x)
    # Keep the labels on one strip so long names can overlap its divisions.
    d.rectangle((5, 71, w-6, 84), '#211321', '#68372c')
    for x in (108, 180):
        disc(d, x, 77, 1, HIDE)
    # The slate extends to the bottom rail. Keep the writing and the price
    # away from the rust scale under the hanging counterweights. Between its
    # rules: what is said of a tag, the two ways down, and the foot.
    rules = (82, 118, 138)
    for j in rules:
        d.line([(28, j), (w-29, j)], '#593736')
        d.line([(28, j-1), (w-29, j-1)], BLACK)
    for x, s in ((18, 1), (w-19, -1)):
        pulley(d, x, s)
        for j in rules:
            d.line([(x+s*7, j-3), (x+s*10, j), (x+s*22, j)], HIDE)
            d.point((x+s*10, j), GOLD)
        for j in (10, 144):
            d.polygon([(x-4, j), (x, j-3), (x+4, j), (x, j+3)], HIDE)
            d.line([(x-3, j), (x, j-2), (x+3, j)], GOLD)
            d.point((x, j), BONE)
        for j in (10, 153):
            nail(d, 8 if s == 1 else 279, j, True)
    # A tiny version of the lift's diamond, with the cables sloping down.
    for s in (-1, 1):
        for j, c in ((0, HIDE), (3, GOLD)):
            d.line([(144+s*5, 153+j), (144+s*22, 153+j),
                    (144+s*27, 149+j), (144+s*52, 149+j)], c)
    d.polygon([(134, 153), (144, 148), (154, 153), (144, 159)], GOLD)
    d.polygon([(136, 153), (144, 149), (152, 153), (144, 158)], SOOT)
    d.polygon([(141, 153), (144, 150), (147, 153), (144, 157)], LEMON)
    d.line([(143, 153), (144, 152), (145, 153)], BONE)
    mask = Image.new('L', im.size)
    cutbox(ImageDraw.Draw(mask), (0, 0, w-1, h-1), 9, 255)
    im.putalpha(mask)
    border(d, (0, 0, w-1, h-1), 9)
    light = .69+.39*field(im, 47, 19, 101, 98)+.41*field(im, 220, 29, 94, 54)
    light[32:39] *= np.linspace(.52, 1, 7)[:, None, None]
    light[72:85] *= .79
    light[139:149] *= .82
    spill = field(im, 26, 64, 44, 28)*(31, 9, 2)+field(im, 144, 159, 72, 10)*(53, 15, 4)
    for x in (72, 144, 216):
        spill += field(im, x, 38, 9, 9)*(32, 13, 3)
    return lit(im, light, spill)


def belt():
    """What has been found on a run lies on this: oiled hide between two seams, a brass buckle at one end and a tip at the
    other. Between x = 12 and x = 292 it stays plain."""
    w, h = 304, 24
    y, x = np.mgrid[:h, :w]
    grain = noise(401, 24, 5, 3, x, y, (w, h))+.6*noise(77, 90, 9, 2, x, y, (w, h))
    round_ = np.interp(np.arange(h), [0, 1, 3, 7, 14, 20, 22, 23], [.4, 1.5, 1.22, 1.02, .9, .74, .56, .3])[:, None]
    hide = (round_*(1+.11*grain))[..., None]*(72, 38, 30)
    im = Image.fromarray(np.uint8(np.clip(hide, 0, 255))).convert('RGBA')
    d = ImageDraw.Draw(im)
    d.line([(0, 0), (w-1, 0)], BLACK)
    d.line([(0, h-1), (w-1, h-1)], BLACK)
    for j in (3, 20):
        d.line([(12, j+1), (w-13, j+1)], '#2a1418')
        for i in range(13, w-14, 5):
            d.line([(i, j), (i+2, j)], '#c08a4c' if j == 3 else '#91623a')
    # Three holes, of which the last has been worn wide by the prong.
    for i, r in ((w-26, 1), (w-18, 1)):
        disc(d, i, 12, r+1, '#a06a40')
        disc(d, i, 12, r, BLACK)
    # The tip, riveted on.
    d.polygon([(w-10, 0), (w-5, 0), (w-1, 6), (w-1, 17), (w-5, 23), (w-10, 23)], HIDE, BLACK)
    d.line([(w-9, 1), (w-6, 1), (w-2, 7)], LEMON)
    d.line([(w-9, 2), (w-9, 21)], GOLD)
    nail(d, w-6, 7)
    nail(d, w-6, 17)
    # The buckle, a frame with its prong lying across it.
    d.rectangle((0, 0, 10, 23), BLACK)
    d.rectangle((1, 1, 9, 22), HIDE)
    d.rectangle((1, 1, 8, 21), GOLD)
    d.line([(1, 21), (1, 1), (8, 1)], BONE)
    d.rectangle((3, 4, 6, 19), BLACK)
    d.line([(2, 12), (11, 12)], BLACK, 3)
    d.line([(2, 11), (11, 11)], BONE)
    d.line([(2, 12), (11, 12)], GOLD)
    light = .82+.3*field(im, 60, 4, 120, 30)+.2*field(im, 250, 2, 70, 24)
    return lit(im, light)


def bench():
    """An oak specimen tray under brass binding, with a slate for notes."""
    wood = np.asarray(stock(320, 40, 81, True), float)
    im = Image.fromarray(np.uint8(np.clip(wood*(1.53, 1.40, 1.08), 0, 255)))
    d = ImageDraw.Draw(im)
    for y, c in ((0, BLACK), (1, '#dc9d54'), (2, HIDE), (37, '#9b5835'),
                 (38, '#553030'), (39, BLACK)):
        d.line([(0, y), (319, y)], c)
    # Brass straps pin down the two ends and the divider. The slate is
    # recessed into its own dark bevel to make the bottom text row usable.
    for x in (3, 235, 317):
        d.rectangle((x-2, 1, x+2, 38), '#673426', '#3d2227')
        d.line([(x-1, 1), (x-1, 37)], GOLD)
        d.line([(x, 3), (x, 34)], '#9b5835')
        for y in (5, 19, 34):
            nail(d, x, y)
    cutbox(d, (238, 2, 315, 37), 3, BLACK, HIDE)
    d.line([(240, 36), (312, 36), (314, 34)], GOLD)
    im.paste(stock(74, 32, 268), (240, 4))
    # The top lip is in shadow. A thin highlight catches the front edge.
    # Leave each sample a full 15 by 13 cells of uninterrupted darkness.
    for row in range(2):
        y = 4+row*17
        for col in range(12):
            x = 8+col*19
            d.line([(x, y+15), (x+16, y+15)], '#4b2725')
            d.line([(x-1, y), (x-1, y+14)], '#552d29')
            d.rectangle((x, y, x+16, y+14), '#080711', '#2a1520')
            d.line([(x, y+14), (x+16, y+14), (x+16, y)], '#aa6840')
            d.line([(x+1, y+14), (x+8, y+14)], '#d39956')
            d.line([(x+16, y+1), (x+16, y+8)], '#6e382b')
            d.line([(x, y), (x, y+5)], BLACK)
            d.point((x+16, y+14), HIDE)
            d.point((x+1, y+14), '#edbb72')
        for x in (63, 120, 177):
            d.line([(x, y+2), (x, y+12)], GOLD)
            d.point((x, y+2), LEMON)
            d.point((x, y+12), BLACK)
            d.line([(x-1, y+6), (x, y+6)], HIDE)
            d.point((x, y+7), BONE)
    light = .77+.34*field(im, 77, 1, 144, 35)+.29*field(im, 278, 33, 56, 32)
    return lit(im, light)


def selection():
    """A hot brass rim and four projecting tabs. No spill into a sample."""
    y, x = np.mgrid[:19, :21]
    u, v = np.minimum(x, 20-x), np.minimum(y, 18-y)
    inset = np.minimum(u, v)
    corner = np.maximum(u, v)
    # Radiance is added in the game. The entire outer ring still fits on
    # the oak between neighbours, even on the last row of the tray.
    light = np.zeros((19, 21, 3))
    light[inset == 0] = (.05, .01, 0)
    light[inset == 1] = (.36, .085, .012)
    light[inset == 2] = (1.25, .64, .135)
    light[(inset == 0) & (corner < 6)] = (.86, .27, .05)
    light[(inset == 1) & (corner < 5)] = (1.85, 1.36, .68)
    light[(inset == 2) & (corner < 4)] = (1.75, 1., .46)
    light[corner == 0] = 0
    return light
