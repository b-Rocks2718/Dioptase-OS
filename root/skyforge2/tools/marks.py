"""The signs of the display: sights, brackets, arrows, the radar's glass, weapons, small signs,
medals, key caps, the title. Most are grey and get their colour from the game; every one that
stands over the land has a dark edge, so that snow and night are the same to it.
"""
import math
import numpy as np
from PIL import Image, ImageFilter
from art import Art, rgb
from faces import SKELETON, Face, HEAD, small, label, dressed, fine_ink, FINE

DARK = (17, 17, 17)
W, G1, G2, G3 = '#ffffff', '#c8c8c8', '#8c8c8c', '#505050'


def rimmed(im, dark=DARK):
    """A picture with an edge of one dark pixel round it. It must leave room for that."""
    a = im.getchannel('A')
    out = Image.new('RGBA', im.size, (*dark, 0))
    out.putalpha(a.filter(ImageFilter.MaxFilter(3)))
    out.paste(Image.new('RGBA', im.size, (*dark, 255)), mask=out.getchannel('A'))
    out.alpha_composite(im)
    return out


def lines(w, h, strokes, width=1., light=W):
    """Bright lines [(x, y) ...] with a dark edge."""
    a = Art(w, h)
    for p in strokes:
        a.line(p, width, light)
    return rimmed(a.done(.42))


def pixels(rows, inks={'#': 255, '+': 190, '-': 120}):
    """A small sign set by hand: '#' bright, '+' and '-' darker, with its dark edge."""
    h, w = len(rows), max(map(len, rows))
    im = Image.new('RGBA', (w+2, h+2))
    for y, row in enumerate(rows):
        for x, c in enumerate(row):
            if c in inks:
                im.putpixel((x+1, y+1), (inks[c],)*3+(255,))
    return rimmed(im)


def turned(points, angle, at):
    c, s = math.cos(angle), math.sin(angle)
    return [(at[0]+x*c-y*s, at[1]+x*s+y*c) for x, y in points]


def sights():
    """Where the guns point: four short strokes and a point; and the same with a target in it."""
    m = 12.5
    ticks = [[(m, m-9), (m, m-5)], [(m, m+5), (m, m+9)], [(m-9, m), (m-5, m)], [(m+5, m), (m+9, m)]]
    yield 'SIGHT', lines(25, 25, ticks+[[(m, m), (m, m)]], 1.2), (12, 12)
    near = [[(m, m-10.5), (m, m-5)], [(m, m+5), (m, m+10.5)], [(m-10.5, m), (m-5, m)], [(m+5, m), (m+10.5, m)]]
    yield 'SIGHT_HOT', lines(25, 25, near+[[(m, m), (m, m)]], 1.9), (12, 12)
    yield 'HIT', lines(25, 25, [[(m+i*4.5, m+j*4.5), (m+i*7.5, m+j*7.5)] for i in (-1, 1) for j in (-1, 1)], 1.3), (12, 12)
    ring = [(8.5+6*math.cos(k*math.pi/16), 8.5+6*math.sin(k*math.pi/16)) for k in range(33)]
    yield 'LEAD', lines(17, 17, [ring, [(8.5, 8.5), (8.5, 8.5)]], 1.2), (8, 8)


def brackets():
    """The corners round a target, and the four wedges that close on it when it is locked."""
    for k in range(4):
        x, y = (1 if k & 1 else -1), (1 if k & 2 else -1)
        rows = [['.']*8 for _ in range(8)]
        for i in range(7):
            for t in range(2):
                rows[t][i] = rows[i][t] = '#'
        a = np.array([list(r) for r in rows])[:7, :7]
        a = a[::-1] if y > 0 else a
        a = a[:, ::-1] if x > 0 else a
        yield f'BRACKET_{k}', pixels([''.join(r) for r in a]), (4, 4)
    for k in range(4):
        a = Art(13, 13)
        a.fill(turned([(4.6, 0), (-3, -4.6), (-1.4, 0), (-3, 4.6)], k*math.pi/2, (6.5, 6.5)), W)
        yield f'WEDGE_{k}', rimmed(a.done()), (6, 6)
    yield 'CARET', pixels(['#######', '.#####.', '..###..', '...#...']), (4, 3)
    yield 'BEACON', lines(15, 15, [[(7.5, 2), (13, 7.5), (7.5, 13), (2, 7.5), (7.5, 2)], [(7.5, 7.5), (7.5, 7.5)]], 1.3), (7, 7)
    for k in range(16):
        a = Art(21, 21)
        way = k*math.pi/8
        a.fill(turned([(8, 0), (-3.4, -7), (-.4, 0), (-3.4, 7)], way, (10.5, 10.5)), W)
        a.fill(turned([(-3, -7), (-6.6, -7), (-3.6, 0), (-6.6, 7), (-3, 7), (0, 0)], way, (10.5, 10.5)), G2, 0)
        yield f'EDGE_{k}', rimmed(a.done()), (10, 10)
    # Where a blow came from: a piece of a ring, thick in its middle.
    for k in range(16):
        a = Art(39, 39)
        way, r = k*math.pi/8, 46
        c = (19.5-r*math.cos(way), 19.5-r*math.sin(way))
        span = [t*.34/8 for t in range(-8, 9)]
        outer = [(c[0]+(r+4)*math.cos(way+t), c[1]+(r+4)*math.sin(way+t)) for t in span]
        inner = [(c[0]+(r+3.6-4.6*(1-(t/.34)**2))*math.cos(way+t), c[1]+(r+3.6-4.6*(1-(t/.34)**2))*math.sin(way+t)) for t in span]
        a.fill(outer+inner[::-1], W)
        yield f'BLOW_{k}', rimmed(a.done()), (19, 19)


def radar():
    """The glass of the radar, 45 pixels wide, and what is seen on it."""
    a = Art(47, 47)
    m = 23.5
    a.fill((.5, .5, 46.5, 46.5), '#0a1420')
    a.fill((1.4, 1.4, 45.6, 45.6), a.round((m, m), 23, ['#1c4456', '#12303f', '#0c1e2c']))
    a.fill([(m, m), (m-15.4, m-16), (m-8, m-20.5), (m, m-22.1), (m+8, m-20.5), (m+15.4, m-16)], '#3c9cb4', .34)
    ring = lambda r: [(m+r*math.cos(k*math.pi/24), m+r*math.sin(k*math.pi/24)) for k in range(49)]
    a.line(ring(21.9), 1.1, '#6cdcf4')
    a.line(ring(11), .7, '#2c7488')
    for k in range(4):
        c, s = math.cos(k*math.pi/2), math.sin(k*math.pi/2)
        a.line([(m+c*19, m+s*19), (m+c*22, m+s*22)], 1.2, '#e0fbff')
    im = a.done()
    for x, y in ((23, 21), (22, 22), (23, 22), (24, 22), (21, 23), (22, 23), (23, 23), (24, 23), (25, 23), (23, 24), (22, 25), (24, 25)):
        im.putpixel((x, y), (255, 255, 255, 255))
    yield 'SCOPE', im, (23, 23)
    yield 'BLIP', pixels(['##', '##']), (2, 2)
    yield 'BLIP_UP', pixels(['.#.', '###']), (2, 2)
    yield 'BLIP_DOWN', pixels(['###', '.#.']), (2, 2)
    yield 'BLIP_BIG', pixels(['.##.', '####', '####', '.##.']), (3, 3)
    yield 'BLIP_GOAL', pixels(['..#..', '.#.#.', '#...#', '.#.#.', '..#..']), (3, 3)


def arms():
    """The special weapons in the order of ARM_*, seen from the side, 28 by 14; then the pickups of the
    races in the order of PICK_*, 24 by 24."""
    def missile(a, x, y, k=1.):
        p = lambda q: [(x+u*k, y+v*k) for u, v in q]
        a.fill(p([(-10, -1.6), (6, -1.6), (10.4, 0), (6, 1.6), (-10, 1.6)]), W)
        a.fill(p([(-10, .3), (8.6, .3), (6, 1.6), (-10, 1.6)]), G2)
        a.fill(p([(-10.4, -4.6), (-7.4, -4.6), (-4.6, -1.4), (-10, -1.4)]), G1)
        a.fill(p([(-10.4, 4.6), (-7.4, 4.6), (-4.6, 1.4), (-10, 1.4)]), G2)
        a.fill(p([(-1, -3.4), (.6, -3.4), (3, -1.4), (-.8, -1.4)]), G1)
        a.fill(p([(-1, 3.4), (.6, 3.4), (3, 1.4), (-.8, 1.4)]), G2)

    def bomb(a, x, y):
        a.fill([(x-5, y-3.4), (x+3, y-3.4), (x+7, y-1.4), (x+8.6, y), (x+7, y+1.4), (x+3, y+3.4), (x-5, y+3.4), (x-8, y+1), (x-8, y-1)], a.flow((x, y-4), (x, y+4), [W, G1, G2]))
        a.fill([(x-7, y-1), (x-10, y-4.8), (x-11.4, y-4.8), (x-10.6, y), (x-11.4, y+4.8), (x-10, y+4.8), (x-7, y+1)], G1)
        a.line([(x+3.4, y-3), (x+3.4, y+3)], .9, G3)

    def swarm(a, w=28, h=14):
        for k, (x, y) in enumerate(((9, 2.8), (17, 5.7), (10.5, 8.6), (18.5, 11.4))):
            a.fill([(x-6, y-1), (x+4, y-1), (x+7, y), (x+4, y+1), (x-6, y+1)], W if k % 2 else G1)
            a.line([(x-8.4, y), (x-7, y)], .9, G2)

    def lance(a):
        a.fill([(2, 5.6), (7, 4), (12, 5.6), (12, 8.4), (7, 10), (2, 8.4)], G1)
        a.fill([(4, 7), (7, 5.4), (10, 7), (7, 8.6)], G3)
        a.fill([(12, 6), (26.4, 6.6), (26.4, 7.4), (12, 8)], W)
        a.line([(14, 3.4), (16.5, 2)], .9, G2)
        a.line([(14, 10.6), (16.5, 12)], .9, G2)

    def torpedo(a):
        a.fill([(5, 2.6), (17, 2.6), (21, 4.6), (17, 6.6), (5, 6.6), (3.4, 5.6), (3.4, 3.6)], a.flow((0, 2), (0, 7), [W, G1, G2]))
        a.fill([(21, 1.6), (26, 4.6), (21, 7.6)], W)
        a.line([(1.8, 2), (1.8, 7.2)], 1.2, G1)
        for x in (4, 10, 16, 22):
            a.line([(x-2.6, 11.8), (x, 9.6), (x+2.6, 11.8)], 1, G1)

    for name, paint in (('MISSILES', lambda a: missile(a, 14, 7, 1.15)), ('BOMBS', lambda a: bomb(a, 15, 7)), ('SWARM', swarm), ('LANCE', lance), ('TORPEDO', torpedo)):
        a = Art(28, 14)
        paint(a)
        yield 'ARM_'+name, rimmed(a.done(.45)), (0, 0)

    def gust(a):
        for x, g in ((4, G2), (9.4, G1), (14.8, W)):
            a.fill([(x, 5), (x+3, 5), (x+7, 12), (x+3, 19), (x, 19), (x+4, 12)], g)

    def mine(a):
        for k in range(8):
            c, s = math.cos(k*math.pi/4), math.sin(k*math.pi/4)
            a.line([(12+c*5, 12+s*5), (12+c*9, 12+s*9)], 1.6, G1)
        a.fill((5.6, 5.6, 18.4, 18.4), a.round((10, 9.6), 9, [W, G1, G2]))
        a.fill((9.6, 9.6, 14.4, 14.4), G3)

    def seeker(a):
        ring = lambda r, lo, hi: [(9+r*math.cos(t*math.pi/24), 15+r*math.sin(t*math.pi/24)) for t in range(lo, hi)]
        a.fill((5, 11, 13, 19), W)
        a.line(ring(8, -14, 3), 1.5, G1)
        a.line(ring(12, -14, 3), 1.5, G2)

    def shield(a):
        p = [(12, 2.4), (20, 5), (20, 12), (17, 18), (12, 21.6), (7, 18), (4, 12), (4, 5)]
        a.fill(p, a.flow((5, 3), (19, 20), [W, G1, G2]))
        a.fill([(12+(x-12)*.62, 12+(y-12)*.62) for x, y in p], G3)
        a.fill([(12+(x-12)*.4, 12+(y-12)*.4) for x, y in p], W)

    def rockets(a):
        for x, y, g in ((10, 6, G1), (14, 12, W), (10, 18, G1)):
            a.fill([(x-6, y-1.5), (x+3, y-1.5), (x+7, y), (x+3, y+1.5), (x-6, y+1.5)], g)
            a.fill([(x-6, y-2.8), (x-3, y-1), (x-3, y+1), (x-6, y+2.8)], g)

    def warp(a):
        for k in range(12):
            t = k*math.pi/6+.2
            near, far = (4.4, 10.6) if k % 2 else (5.6, 8)
            c, s = math.cos(t), math.sin(t)
            a.line([(12+c*near, 12+s*near), (12+c*far, 12+s*far)], 1.5, W if k % 2 else G2)
        a.fill((9.4, 9.4, 14.6, 14.6), W)

    for name, paint in (('AFTERBURNER', gust), ('MINE', mine), ('SEEKER', seeker), ('SHIELD', shield), ('ROCKETS', rockets), ('SLIPDRIVE', warp)):
        a = Art(24, 24)
        paint(a)
        yield 'PICK_'+name, rimmed(a.done(.45)), (0, 0)


def racer():
    """A jet of the league from above, in the frame of the radio: the game gives it its rider's colour."""
    a = Art(36, 36, '#1c1c1c')
    for y in range(0, 36, 4):
        a.line([(0, y+1), (36, y+1)], .8, '#303030')
    a.fill([(18, 2), (20.4, 12), (22, 18), (34, 27), (33, 30), (22.6, 28), (21.6, 33), (18, 31), (14.4, 33), (13.4, 28), (3, 30), (2, 27), (14, 18), (15.6, 12)], a.flow((6, 6), (28, 32), [W, W, G1]))
    a.fill([(18, 9), (19.6, 14), (18, 19), (16.4, 14)], G3)
    for x in (15.4, 20.6):
        a.line([(x, 24), (x, 32)], 1.6, G3)
        a.fill((x-1.3, 31, x+1.3, 35), W)
    return a.done()


def signs():
    """What stands before a bar or a word, set by hand."""
    yield 'SIGN_HULL', pixels(['...#...', '...#...', '..###..', '.##+##.', '###+###', '#..#..#', '..###..']), (0, 0)
    yield 'SIGN_BOOST', pixels(['#..#...', '.#..#..', '..#..#.', '...#..#', '..#..#.', '.#..#..', '#..#...']), (0, 0)
    yield 'SIGN_HEAT', pixels(['.......', '#####..', '#######', '#######', '#####..', '.##....', '.##....']), (0, 0)
    yield 'SIGN_FLARE', pixels(['...#...', '.#.#.#.', '..###..', '#######', '..###..', '.#.#.#.', '...#...']), (0, 0)
    yield 'SIGN_JET', pixels(['....#....', '....#....', '...###...', '..#####..', '.###+###.', '####+####', '#..###..#', '...#.#...']), (0, 0)
    yield 'SIGN_GOAL', pixels(['..#..', '.###.', '#####', '.###.', '..#..']), (0, 0)
    yield 'SIGN_DONE', pixels(['.....##', '....##.', '##.##..', '.###...', '..#....']), (0, 0)
    yield 'SIGN_LOCKED', pixels(['.####.', '##..##', '##..##', '######', '##++##', '##++##', '######']), (0, 0)
    yield 'SIGN_ALERT', pixels(['.....#.....', '....###....', '...##.##...', '...##.##...', '..###.###..', '..###.###..', '.#########.', '.####.####.', '###########']), (0, 0)
    yield 'SIGN_BOSS', pixels(['#.......#', '##.....##', '###.#.###', '.#######.', '.#.###.#.', '.##.#.##.', '..#####..', '...#.#...']), (0, 0)
    yield 'SIGN_CROWN', pixels(['#...#...#', '##.###.##', '#########', '#########', '.#######.']), (0, 0)
    yield 'POINTER', pixels(['##.....', '####...', '######.', '#######', '######.', '####...', '##.....']), (0, 0)
    yield 'ARROW_LEFT', pixels(['....##', '..####', '######', '..####', '....##']), (0, 0)
    yield 'ARROW_RIGHT', pixels(['##....', '####..', '######', '####..', '##....']), (0, 0)


def goal_signs():
    """A star for the bonus goal, a shield for what must not fall, a hill in the way, a lock that is open, two things that change places."""
    yield 'SIGN_STAR', pixels(['...#...', '...#...', '#######', '.#####.', '..###..', '.##.##.', '.#...#.']), (0, 0)
    yield 'SIGN_SHIELD', pixels(['#########', '#########', '####+####', '###+++###', '.###+###.', '.#######.', '..#####..', '...###...']), (0, 0)
    yield 'SIGN_HILL', pixels(['....#......', '...###.....', '..#####.#..', '.##########', '###########']), (0, 0)
    yield 'SIGN_OPEN', pixels(['...####.', '..##..##', '..##....', '######..', '##++##..', '##++##..', '######..']), (0, 0)
    yield 'SIGN_SWAP', pixels(['..#...#..', '.###..#..', '#####.#..', '..#...#..', '..#.#####', '..#..###.', '..#...#..']), (0, 0)
    yield 'ARROW_UP', pixels(['...#...', '..###..', '.#####.', '#######']), (0, 0)
    yield 'ARROW_DOWN', pixels(['#######', '.#####.', '..###..', '...#...']), (0, 0)


def crystal(size, tones, face='', wings=True):
    """A medal: a crystal of the planet in a setting with two wings."""
    k = size/40
    a = Art(size, size)
    p = lambda q: [(x*k, y*k) for x, y in q]
    dark, mid, lit, white = tones
    if wings:
        for s in (0, 1):
            f = (lambda q: q) if not s else (lambda q: [(40-x, y) for x, y in q])
            for q in ([(14, 24), (1.4, 12), (2.6, 18), (13, 30)], [(14, 28), (3.4, 20.6), (5, 25.6), (14, 33)], [(15, 32), (6.4, 28), (8.4, 32), (16, 36)]):
                a.fill(p(f(q)), a.flow(p(f([q[1]]))[0], p(f([q[3]]))[0], [white, mid, dark] if not s else [lit, dark, dark]))
    a.fill(p([(20, 1.4), (30, 9), (30, 29), (20, 38.6), (10, 29), (10, 9)]), dark)
    a.fill(p([(20, 1.4), (10, 9), (15, 13), (20, 9.6)]), white)
    a.fill(p([(20, 1.4), (30, 9), (25, 13), (20, 9.6)]), lit)
    a.fill(p([(10, 9), (15, 13), (15, 26), (10, 29)]), lit)
    a.fill(p([(30, 9), (25, 13), (25, 26), (30, 29)]), mid)
    a.fill(p([(10, 29), (15, 26), (20, 30), (20, 38.6)]), mid)
    a.fill(p([(15, 13), (20, 9.6), (25, 13), (25, 26), (20, 30), (15, 26)]), a.flow(p([(14, 10)])[0], p([(26, 30)])[0], [white, lit, mid]))
    a.fill(p([(16.2, 14.4), (18, 13), (18, 26.4), (16.2, 25)]), white, .65)
    return rimmed(a.done())


TONES = [('WON', ['#1c3c50', '#3c7890', '#7cc4d8', '#dcf8ff']), ('BRONZE', ['#5c2410', '#a85424', '#e8945c', '#ffe0c0']),
         ('SILVER', ['#444c5c', '#8c98ac', '#ccd8e8', '#ffffff']), ('GOLD', ['#7c4400', '#d08c10', '#ffd048', '#fff8c8'])]


def medals():
    """Large for the page of the results, small for the map: in the order of mission.medal, 1..4."""
    for name, tones in TONES:
        yield 'MEDAL_'+name, crystal(44, tones), (22, 22)
    for name, (dark, mid, lit, white) in [('NONE', ['#0c1c2c', '#142c40', '#1c3c54', '#34607c'])]+TONES:
        a = Art(9, 10)
        a.fill([(4.5, 1), (8, 3.6), (8, 6.8), (4.5, 9), (1, 6.8), (1, 3.6)], a.flow((1, 1), (8, 9), [white, lit, mid, dark]))
        a.line([(3.2, 3.6), (3.2, 5.8)], 1, white)
        yield 'GEM_'+name, rimmed(a.done(.4)), (0, 0)


PLACES = Face(26, 19, 4, 6, .2, 0, 0, None, .5)
SUFFIX = Face(9, 7, 2, 2, .2, 0, 0, None, 1)
COUNTS = Face(48, 36, 8, 11, .16, 0, 0, None, .5)


def set_word(w, h, words):
    """Words [(text, face, x, y)] set side by side in polished metal, for signs that are one picture."""
    total = np.zeros((h*FINE, w*FINE))
    for text, face, x, y in words:
        s = face.upright/face.across
        for ch in text:
            paths = [[(u+x/s, v+y) for u, v in face.path(q)] for q in SKELETON[ch]]
            m = fine_ink(paths, w, h, face.across/2, face.lean, s)
            total = np.maximum(total, np.roll(m, -round(face.lean*(h-y-face.high)*FINE), axis=1))
            x += face.wide+max(2, face.across*.6)
    cover = total.reshape(h, FINE, w, FINE).mean(axis=(1, 3))
    y0, high = words[0][3], words[0][1].high
    t = np.clip((np.arange(h)+.5-y0)/high, 0, 1)
    light = np.where(t < .34, 1., np.where(t < .56, .92-.3*(t-.34)/.22, .58+.4*(t-.56)/.44))
    return dressed(cover, np.broadcast_to(light[:, None], cover.shape))


def large():
    """The place in a race, 1ST to 8TH, and the count before it: 3, 2, 1, GO."""
    for k, end in enumerate(('ST', 'ND', 'RD', 'TH', 'TH', 'TH', 'TH', 'TH')):
        yield f'PLACE_{k+1}', set_word(50, 32, [(str(k+1), PLACES, 2, 3), (end, SUFFIX, 27, 3)]), (0, 0)
    for name, wide in (('3', 50), ('2', 50), ('1', 46), ('GO', 98)):
        yield 'COUNT_'+name, set_word(wide, 54, [(name, COUNTS, 3, 3)]), (0, 0)


def cup():
    """The prize of a race cup; the game gives it its metal."""
    a = Art(48, 52)
    a.line([(10, 8), (4, 10), (5, 18), (13, 24)], 2.4, G1)
    a.line([(38, 8), (44, 10), (43, 18), (35, 24)], 2.4, G2)
    a.fill([(9, 4), (39, 4), (37, 18), (31, 27), (26, 30), (26, 38), (22, 38), (22, 30), (17, 27), (11, 18)], a.flow((8, 0), (40, 6), [G1, W, W, G1, G2, G3]))
    a.fill([(9, 4), (39, 4), (38.4, 7), (9.6, 7)], W)
    a.fill([(14, 9), (17, 9), (19, 22), (17, 22)], W, .8)
    a.fill([(24, 10), (28.4, 13), (28.4, 19), (24, 23), (19.6, 19), (19.6, 13)], G3)
    a.fill([(24, 12), (26.8, 14), (26.8, 18), (24, 21), (21.2, 18), (21.2, 14)], W)
    a.fill([(16, 38), (32, 38), (34, 42), (14, 42)], G1)
    a.fill([(11, 42), (37, 42), (39, 50), (9, 50)], a.flow((10, 42), (38, 50), [G1, G2, G3]))
    a.fill([(16, 44.4), (32, 44.4), (32, 47.4), (16, 47.4)], G3)
    return rimmed(a.done())


def keycap(name):
    """A key of dark glass with a light rim, and the same pressed."""
    shape = {'UP': ['...#...', '..###..', '.#####.', '#######'], 'DOWN': ['#######', '.#####.', '..###..', '...#...'],
             'LEFT': ['...#', '..##', '.###', '####', '.###', '..##', '...#'], 'RIGHT': ['#...', '##..', '###.', '####', '###.', '##..', '#...']}
    if name in shape:
        sign = pixels(shape[name])
    else:
        sign = label({'BACKSPACE': 'BACK'}.get(name, name), small, -1)
        sign = sign.crop((0, 0, sign.width, 9))
    w = max(17, sign.width+8)
    for down in (False, True):
        a = Art(w, 17)
        y = 2 if down else 0
        cut = lambda d, y0, y1: [(d+2, y0), (w-d, y0), (w-d, y1-2), (w-d-2, y1), (d, y1), (d, y0+2)]
        if not down:
            a.fill(cut(0, 2, 17), '#0c4c64')
        a.fill(cut(0, y, y+15), '#7ce8ff' if not down else '#ffe070')
        a.fill(cut(1, y+1, y+14), a.flow((0, y), (0, y+15), ['#28506c', '#10243c'] if not down else ['#fff0a0', '#f0a828']))
        im = a.done()
        ink = sign
        if down:
            ink = Image.new('RGBA', sign.size, (32, 20, 8, 0))
            ink.putalpha(sign.getchannel('R').point(lambda v: 255 if v > 100 else 0))
        im.alpha_composite(ink, ((w-sign.width+(name not in shape and 0))//2, y+(14-sign.height)//2+1))
        yield 'KEY_'+name+('_DOWN' if down else ''), im, (0, 0)


def title():
    """SKYFORGE in cut metal under a cold sky, a burning 2 with thorns, LANDFALL between two streaks."""
    w, h = 300, 78
    big = Face(37, 28, 6, 8.5, .24, 0, 0, None, .5)
    s = big.upright/big.across
    a = Art(w, h)
    x, top = 5., 7
    word = np.zeros((h*FINE, w*FINE))
    two = np.zeros_like(word)
    for ch in 'SKYFORGE2':
        if ch == '2':
            x += 9
        size = big if ch != '2' else Face(42, 32, 7, 9.5, .24, 0, 0, None, .5)
        paths = [[(u+x/s, v+top+(37-size.high)/2) for u, v in size.path(q)] for q in SKELETON[ch]]
        m = fine_ink(paths, w, h, size.across/2, .24, s if ch != '2' else size.upright/size.across)
        # The lean is taken from the foot of the picture: bring the word back to its line.
        shift = round(.24*(h-top-37)*FINE)
        m = np.roll(m, -shift, axis=1)
        if ch == '2':
            two = np.maximum(two, m)
        else:
            word = np.maximum(word, m)
        x += size.wide+(1.6 if ch not in 'YF' else -1)
    both = np.maximum(word, two)
    # Depth below and to the left, then the faces.
    for k in range(5, 0, -1):
        a.fill(np.roll(np.roll(word, k*FINE*4//5, axis=0), -k*FINE//3, axis=1), '#0a3c5c' if k > 1 else '#0a1c34')
        a.fill(np.roll(np.roll(two, k*FINE*4//5, axis=0), -k*FINE//3, axis=1), '#5c0c3c' if k > 1 else '#2c0418')
    sky = a.flow((0, top), (0, top+37), ['#ffffff', '#ffffff', '#c4f4ff', '#5cc0f0', '#1c68b8', '#103878', '#58d8f8', '#c8fcff', '#ffffff'])
    fire = a.flow((0, top-3), (0, top+40), ['#fff4c0', '#ffd860', '#ff9434', '#f0386c', '#8c0c50', '#ff3c8c', '#ff98c0', '#fff0f4'])
    a.fill(word, sky)
    a.fill(two, fire)
    # A light edge above, and the cut of a wing through the whole word.
    lip = np.clip(word-np.roll(word, int(1.1*FINE), axis=0), 0, 1)
    a.fill(lip, '#ffffff', .9)
    lip = np.clip(two-np.roll(two, int(1.1*FINE), axis=0), 0, 1)
    a.fill(lip, '#fffce0', .9)
    name = label('LANDFALL', HEAD.glyph, 9)
    im = a.done(.5)
    im = rimmed(im, (4, 10, 24))
    nx, ny = (w-name.width)//2+8, 60
    tint = np.asarray(name).copy()
    for i, c in enumerate((255, 214, 96)):
        tint[..., i] = tint[..., i]*(c/255)
    streak = Art(w, h)
    y = ny+6
    for d, c in ((0, '#ffd860'), (4, '#58c8f0')):
        streak.fill([(8+d*4, y-.8+d), (nx-10, y-.8+d), (nx-10, y+.8+d), (20+d*4, y+.8+d)], c)
        r = nx+name.width+8
        streak.fill([(r, y-.8+d), (w-24-d*4, y-.8+d), (w-12-d*4, y+.8+d), (r, y+.8+d)], c)
    im.alpha_composite(rimmed(streak.done(.4), (4, 10, 24)))
    im.alpha_composite(Image.fromarray(tint), (nx, ny))
    return im


def marks():
    """Everything of this file with its name and its hot point."""
    for part in (sights(), brackets(), radar(), arms(), signs(), medals(), large()):
        yield from part
    yield 'CUP', cup(), (24, 26)
    yield 'RACER', racer(), (0, 0)
