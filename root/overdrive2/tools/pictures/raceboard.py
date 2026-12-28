"""What stands over a race of the Grand Prix and on its pages, beside the pictures of prix.py: the place in tall chrome
figures, the deck in which a cassette turns, a string of coloured bulbs, streaks of speed, small signs. The same hand as
the title: light from above, a dark horizon, depth to the lower left, an edge of ink that holds against a bright sky.
"""
import math
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from . import prix
from .prix import K, scaled, sheet, small
from .type import SKELETON, FINE, Face, fine_ink, NOTE, SPORT, SPEED, note

INK = (22, 18, 34)
TALL = Face(37, 25, 7, 9, .2, 0, 0, None, .5)
ORDER = Face(12, 9, 2.4, 3, .2, 0, 0, None, .5)

# Light, body, horizon, foot, and the depth behind: gold, silver, bronze, then the blue of the evening and its violet.
METALS = {1: ('#fffbe0', '#ffd84a', '#c87410', '#ffe884', '#6a2c08'), 2: ('#ffffff', '#dfe8f8', '#7484a8', '#f0f6ff', '#2c3450'),
          3: ('#fff0dc', '#ffb070', '#a8481c', '#ffcc98', '#54200c'), 4: ('#ffffff', '#bfe8ff', '#3c7cc8', '#c8f4ff', '#142c5c'),
          9: ('#ffffff', '#e4c8ff', '#8048c0', '#f0d8ff', '#2c1450'),
          'gold': ('#ffffee', '#ffe070', '#e07c1c', '#ffd070', '#5c2410'), 'steel': ('#ffffff', '#d8e8ff', '#6c8cc8', '#e4f0ff', '#1c2c54'),
          'rose': ('#fff0fa', '#ff98d0', '#d82880', '#ffb4dc', '#4c0c40'), 'mint': ('#f8fff8', '#9cffc8', '#1ca878', '#c0ffe0', '#0c4040'),
          'ice': ('#ffffff', '#b4e4ff', '#3c90e0', '#c8f0ff', '#10305c'), 'dusk': ('#fff4ff', '#dcb4ff', '#7c40d0', '#e8ccff', '#241050'),
          'plain': ('#ffffff', '#ececec', '#888888', '#f4f4f4', '#303030'), 'fire': ('#fff8d0', '#ffb050', '#e02c38', '#ff9468', '#4c0c20')}


def rgb(c):
    return np.array([int(c[i:i+2], 16) for i in (1, 3, 5)], float)


def flow(h, top, high, colours):
    """Rows of colour from `top` over `high` pixels, FINE times as fine."""
    t = np.clip(((np.arange(h*FINE)+.5)/FINE-top)/high, 0, 1)
    stops = np.array([0, .30, .52, .60, 1.])
    c = np.array([rgb(v) for v in colours])
    return np.stack([np.interp(t, stops, c[:, i]) for i in range(3)], axis=1)[:, None, :]


def rimmed(rgba, ink=INK):
    """An edge of one dark pixel round a picture that leaves room for it."""
    a = rgba.getchannel('A').point(lambda v: 255 if v > 110 else 0)
    solid = Image.new('RGBA', rgba.size, (*ink, 255))
    solid.alpha_composite(rgba)
    out = Image.new('RGBA', rgba.size, (*ink, 0))
    out.paste(solid, mask=a)
    wide = a.filter(ImageFilter.MaxFilter(3))
    edge = Image.new('RGBA', rgba.size, (*ink, 255))
    out = Image.composite(out, edge, a)
    out.putalpha(wide)
    return out


def advance(f, ch):
    """How far a letter takes the next one along."""
    broad = 1.25 if ch in 'MW' else .3 if ch in 'I!.' else .88 if ch == '1' else 1
    return f.wide*.6 if ch == ' ' else max(f.wide*broad, f.upright)+max(1.6, f.across*.42)


def cut(text, high, metal, deep=None):
    """A word whose capitals are `high` pixels tall, in one of the metals."""
    f = Face(high, round(high*.74), max(2, round(high*.19*2)/2), max(2.5, round(high*.25*2)/2), .2, 0, 0, None, .5)
    deep = deep if deep is not None else 1 if high < 14 else 2 if high < 24 else 3
    w = int(3+sum(advance(f, c) for c in text)+f.lean*(high+deep+4)+deep)
    im = chrome(w, high+deep+4, [(text, f, 2+deep/2, 2)], metal, deep)
    box = im.getbbox()
    return im.crop((box[0], 0, box[2], im.height))


def chrome(w, h, parts, metal, deep=3):
    """Letters [(text, face, x, y)] in metal with depth behind them, cut from the skeleton of type.py."""
    face_ = np.zeros((h*FINE, w*FINE))
    for text, f, x, y in parts:
        s = f.upright/f.across
        for ch in text:
            if ch == ' ':
                x += f.wide*.6
                continue
            paths = [[(u+x/s, v+y) for u, v in f.path(q)] for q in SKELETON[ch]]
            m = fine_ink(paths, w, h, f.across/2, f.lean, s)
            face_ = np.maximum(face_, np.roll(m, -round(f.lean*(h-y-f.high)*FINE), axis=1))
            x += advance(f, ch)
    light, body, dark, foot, depth = METALS[metal]
    out = np.zeros((h*FINE, w*FINE, 3))
    alpha = np.zeros((h*FINE, w*FINE))
    for k in range(deep*2, 0, -1):
        m = np.roll(np.roll(face_, k*FINE//2, axis=0), -k*FINE//4, axis=1)
        out += (rgb(depth)-out)*m[..., None]
        alpha = np.maximum(alpha, m)
    top, high = parts[0][3], parts[0][1].high
    out += (flow(h, top, high, (light, body, dark, foot, light))-out)*face_[..., None]
    lip = np.clip(face_-np.roll(face_, FINE, axis=0), 0, 1)
    out += (255-out)*(lip*.8)[..., None]
    alpha = np.maximum(alpha, face_)
    box = lambda v: v.reshape(h, FINE, w, FINE, -1).mean(axis=(1, 3))
    a = box(alpha)[..., 0]
    c = box(out*alpha[..., None])/np.maximum(a, .02)[..., None]
    im = np.zeros((h, w, 4), 'B')
    im[..., :3] = np.clip(c, 0, 255)
    im[..., 3] = np.clip(a*255, 0, 255)
    return rimmed(Image.fromarray(im))


def places():
    for n in range(1, 13):
        end = {1: 'ST', 2: 'ND', 3: 'RD'}.get(n, 'TH')
        metal = n if n < 4 else 4 if n < 9 else 9
        wide = 60 if n < 10 else 82
        at = 2 if n < 10 else 0
        yield f'tall_{n}', chrome(wide, 46, [(str(n), TALL, at+2, 2), (end, ORDER, wide-26, 2)], metal)


# ---- the deck ----

def deck(full):
    """The front of a cassette deck, 62 x 34: a window in the middle, a reel at each side."""
    im, d = sheet(62, 34)
    edge = (255, 196, 84) if full else (104, 108, 136)
    d.polygon(scaled([(7, 1), (61, 1), (61, 27), (55, 33), (1, 33), (1, 7)]), edge)
    d.polygon(scaled([(7.6, 2.4), (59.6, 2.4), (59.6, 26.4), (54.4, 31.6), (2.4, 31.6), (2.4, 7.6)]), (30, 26, 52) if full else (24, 22, 40))
    d.rectangle((17*K, 4*K, 45*K, 30*K), (62, 44, 96) if full else (32, 30, 52))
    d.rectangle((17*K, 4*K, 45*K, 5.4*K), (150, 110, 190) if full else (52, 50, 78))
    if not full:
        # An empty bay: the slot, waiting for a tape.
        d.rounded_rectangle((21*K, 14*K, 41*K, 20*K), K, (12, 10, 22))
        d.rectangle((22*K, 19*K, 40*K, 20*K), (84, 84, 112))
    for x in (4, 48):
        d.rectangle((x*K, 24*K, (x+10)*K, 25.4*K), (90, 70, 130) if full else (44, 42, 66))
    return small(im)


def reel(k, lit=True):
    """The hub of a tape in one of four positions of a sixth of a turn."""
    im, d = sheet(13, 13)
    d.ellipse((1*K, 1*K, 12*K, 12*K), (244, 238, 224) if lit else (96, 96, 120))
    d.ellipse((3*K, 3*K, 10*K, 10*K), (40, 34, 58))
    for a in range(3):
        t = a*2*math.pi/3+k*math.pi/6
        d.line([(6.5*K, 6.5*K), ((6.5+4.4*math.cos(t))*K, (6.5+4.4*math.sin(t))*K)], (244, 238, 224) if lit else (96, 96, 120), int(1.7*K))
    d.ellipse((5.2*K, 5.2*K, 7.8*K, 7.8*K), (40, 34, 58))
    return small(im)


def pocket():
    """Where the tape waits that comes next."""
    im, d = sheet(24, 22)
    d.polygon(scaled([(5, 1), (23, 1), (23, 17), (19, 21), (1, 21), (1, 5)]), (150, 150, 180))
    d.polygon(scaled([(5.6, 2.2), (21.8, 2.2), (21.8, 16.4), (18.4, 19.8), (2.2, 19.8), (2.2, 5.6)]), (30, 26, 52))
    return small(im)


# ---- the string of bulbs ----

BULBS = ((255, 92, 80), (255, 204, 72), (96, 232, 120), (88, 184, 255), (240, 120, 255))


def droop(k):
    """Where the bulb k of ten hangs on the wire, from the wire's upper left."""
    x = 7+k*12.4
    return x, 3+7*(1-((x-63)/63)**2)


def wire():
    im, d = sheet(127, 22)
    pts = [(x*K, (2+7*(1-((x-63)/63)**2))*K) for x in range(0, 127, 3)]
    d.line(pts, (60, 52, 80), int(1.2*K))
    for k in range(10):
        x, y = droop(k)
        d.rectangle(((x-1.2)*K, y*K, (x+1.2)*K, (y+2)*K), (120, 116, 140))
        d.ellipse(((x-2.6)*K, (y+1.4)*K, (x+2.6)*K, (y+7.4)*K), (64, 58, 88))
    return small(im)


def bulb(c):
    im, d = sheet(9, 11)
    d.rectangle((3.4*K, .6*K, 5.6*K, 3*K), (190, 186, 200))
    d.ellipse((1*K, 2*K, 8*K, 10*K), c)
    d.ellipse((2.2*K, 3.4*K, 5*K, 6.4*K), (255, 255, 246))
    return small(im)


# ---- small signs ----

def pixels(rows, inks={'#': 255, '+': 190, '-': 120}):
    """Set by hand: '#' bright, '+' and '-' darker grey, on a dark edge; the game gives the colour."""
    h, w = len(rows), max(map(len, rows))
    im = Image.new('RGBA', (w+2, h+2))
    for y, row in enumerate(rows):
        for x, c in enumerate(row):
            if c in inks:
                im.putpixel((x+1, y+1), (inks[c],)*3+(255,))
    a = im.getchannel('A')
    out = Image.new('RGBA', im.size, (17, 17, 17, 0))
    out.putalpha(a.filter(ImageFilter.MaxFilter(3)))
    out.alpha_composite(im)
    return out


SIGNS = {'pointer': ['##.....', '.###...', '..####.', '...####', '..####.', '.###...', '##.....'],
         'left': ['....##', '..####', '######', '..####', '....##'], 'right': ['##....', '####..', '######', '####..', '##....'],
         'behind': ['......##......', '.....####.....', '....######....', '...###..###...', '..###....###..', '.###..##..###.', '###..####..###', '....######....', '...###..###...', '..###....###..'],
         'done': ['.....##', '....##.', '##.##..', '.###...', '..#....'], 'locked': ['.####.', '##..##', '##..##', '######', '##++##', '##++##', '######'],
         'pump': ['######...', '#++++#.#.', '#++++##.#', '######..#', '######.##', '######.#.', '######.#.', '########.', '######...', '########.'],
         'up': ['..#..', '.###.', '#####'], 'down': ['#####', '.###.', '..#..'], 'dot': ['.#.', '###', '.#.'],
         'us': ['.###.', '#####', '#####', '#####', '.###.'], 'car': ['##', '##'],
         'charge': ['....##', '...##.', '..###.', '.####.', '..###.', '..##..', '.##...', '##....']}


def streak(k):
    """Air that rushes by: a line that points away from the middle of the picture, in one of twelve directions."""
    im, d = sheet(37, 37)
    t = k*math.pi/6
    c, s = math.cos(t), math.sin(t)
    p = [(18.5+c*u-s*v, 18.5+s*u+c*v) for u, v in ((-17, 0), (12, -1.1), (17, 0), (12, 1.1))]
    d.polygon(scaled(p), (255, 255, 255))
    out = im.resize((37, 37), Image.LANCZOS)
    out.putalpha(out.getchannel('A').point(lambda v: 255 if v > 90 else 0))
    return out


WORDS = (('big_go', 'GO!', 40, 'mint'), ('big_last', 'LAST LAP', 25, 'fire'), ('big_wrong', 'WRONG WAY', 22, 'fire'), ('big_out', 'LAMPS OUT', 24, 'fire'),
         ('big_finish', 'FINISH', 30, 'gold'), ('big_winner', 'WINNER!', 30, 'gold'), ('big_through', 'STILL IN', 24, 'mint'))


DRIVERS = ('KIT', 'ODETTE', 'BRAM', 'INES', 'PIM+PO', 'VEIT', 'SAL', 'SEVEN', 'OLE', 'BELL', 'REX', 'LOU')


def pictures():
    """All of them by name. The letters of a face follow each other as in ASCII; gp_hud.c counts on the order within a row."""
    for name, glyph in (('sport', SPORT.glyph), ('note', note), ('speed', SPEED.glyph)):
        for code in range(32, 127):
            if name == 'speed' and not chr(code).isdigit():
                yield f'{name}_{code}', Image.new('RGBA', (10, 26))
                continue
            yield f'{name}_{code}', glyph(chr(code))
    yield from places()
    yield 'deck_empty', deck(False)
    yield 'deck_full', deck(True)
    for k in range(4):
        yield f'reel_{k}', reel(k)
    yield 'reel_still', reel(1, False)
    yield 'pocket', pocket()
    for name, draw in prix.ITEMS:
        im, d = sheet(24, 24)
        draw(d)
        yield f'little_{name}', small(im.resize((16*K, 16*K), Image.LANCZOS))
    yield 'wire', wire()
    for k, c in enumerate(BULBS):
        yield f'bulb_{k}', bulb(c)
    for name, rows in SIGNS.items():
        yield f'sign_{name}', pixels(rows)
    for k in range(12):
        yield f'streak_{k}', streak(k)
    for name, text, high, ink in WORDS:
        yield f'say_{name}', cut(text, high, ink)
    # The drivers in the order of g_drivers, grey: the game gives each his colour.
    for k, text in enumerate(DRIVERS):
        yield f'name_{k}', cut(text, 18, 'plain')
