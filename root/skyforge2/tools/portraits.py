"""The faces in the radio box: three of ours under their helmets, five of the Thorn in their
shells. Each is painted four times: mouth shut and open, eyes open and shut (bits 0 and 1).
"""
from art import Art, rgb

SIDE = 36


def mirror(points, middle=18):
    return [(2*middle-x, y) for x, y in points]


def cabin(top, low):
    """What lies behind one of ours: a lit cockpit with the light of the instruments below."""
    a = Art(SIDE, SIDE, '#000000')
    a.fill([(0, 0), (36, 0), (36, 36), (0, 36)], a.flow((0, 0), (0, 36), [top, low]))
    for x in (3, 33):
        a.line([(x, 0), (x+(2 if x < 18 else -2), 36)], 1.2, '#0a2036', .7)
    a.shine([(0, 33), (36, 33), (36, 36), (0, 36)], '#30c8e8', 5, .7)
    return a


def eyes(a, y, wide, shut, iris, brow, lift=0, size=2.2):
    """A pair of eyes that look at us, and their brows. `lift` raises the right brow."""
    for side in (-1, 1):
        x = 18+side*wide
        if shut:
            a.line([(x-size, y+.6), (x, y+1.1), (x+size, y+.6)], .9, '#1c0c10')
        else:
            a.fill((x-size, y-1.5, x+size, y+1.7), '#fdf6ec')
            a.fill((x-1.25, y-1.4, x+1.25, y+1.5), iris)
            a.fill((x-.6, y-.7, x+.6, y+.8), '#0a0808')
            a.fill((x-.9, y-1.2, x-.1, y-.4), '#ffffff')
            a.line([(x-size, y-.7), (x, y-1.7), (x+size, y-.7)], .8, '#1c0c10')
        up = lift if side > 0 else 0
        a.line([(x-side*2.2, y-3.0-up*.4), (x+side*.6, y-3.9-up), (x+side*2.6, y-3.1-up)], 1.2, brow)


def mouth(a, y, open_, lip, wide=2.7, skew=0):
    if open_:
        a.fill((18-wide, y-1.3, 18+wide, y+2.2), '#34090f')
        a.fill([(18-wide*.75, y-.9), (18+wide*.75, y-.9), (18+wide*.55, y), (18-wide*.55, y)], '#fff4e8')
        a.fill((18-wide*.6, y+.9, 18+wide*.6, y+2.1), '#c64a4e')
    else:
        a.line([(18-wide, y+.2-skew), (18, y+.5), (18+wide, y+.2+skew)], 1., lip)


def head(a, skin, shade, light, wide=8, top=9, chin=29.5):
    """Neck, face, cheeks, nose: lit from the upper left, by the panel from below."""
    a.fill([(14, 25), (22, 25), (22.6, 36), (13.4, 36)], shade)
    face = [(18-wide, top), (18+wide, top), (18+wide, 21), (18+wide-2.2, 26), (21, chin), (15, chin), (18-wide+2.2, 26), (18-wide, 21)]
    a.fill(face, a.flow((10, 10), (28, 28), [light, skin, skin, shade]))
    a.fill([(18+wide, top), (18+wide, 21), (18+wide-2.2, 26), (21, chin), (18+wide-4, 24), (18+wide-2.6, 15)], shade, .55)
    a.line([(18.2, 16), (19.3, 20.8), (17.6, 21.3)], .8, shade)
    a.line([(17.2, 16.5), (17.4, 20)], .9, light, .8)


def heron(speaks, shut):
    a = cabin('#123a5c', '#1d6c86')
    a.fill([(1, 36), (4, 30.5), (13, 28), (23, 28), (32, 30.5), (35, 36)], a.flow((0, 28), (0, 36), ['#33507c', '#1c2c50']))
    a.fill([(13, 28), (18, 36), (23, 28), (26, 29), (20, 36), (16, 36), (10, 29)], '#f0c050')
    head(a, '#d99a72', '#8c5044', '#f8c89c')
    a.fill([(9.4, 9), (9.4, 18), (11, 17), (11.4, 11)], '#b8c4cc')
    a.fill([(26.6, 9), (26.6, 18), (25, 17), (24.6, 11)], '#7c8894')
    eyes(a, 16.6, 4, shut, '#3c6c98', '#dfe6ea')
    a.line([(13, 19.4), (15.5, 19.6)], .5, '#8c5044', .7)
    a.line([(20.5, 19.6), (23, 19.4)], .5, '#8c5044', .7)
    mouth(a, 24.8, speaks, '#7a3c38', 2.6)
    # The moustache hides the upper lip.
    a.fill([(18, 21.8), (22, 22.4), (24.6, 25.4), (22, 24.8), (18, 24), (14, 24.8), (11.4, 25.4), (14, 22.4)], a.flow((12, 21), (24, 26), ['#ffffff', '#c4ced6', '#8a96a2']))
    # A cap with a shining peak.
    a.fill([(8, 9.5), (6.6, 5), (11, 1.6), (18, .8), (25, 1.6), (29.4, 5), (28, 9.5)], a.flow((8, 1), (28, 9), ['#f4fbff', '#c8dcec', '#7f9cb8']))
    a.fill([(8, 8), (28, 8), (28.4, 10.6), (7.6, 10.6)], '#1a2a4a')
    a.fill([(7.4, 10.4), (28.6, 10.4), (26, 13), (18, 13.8), (10, 13)], a.flow((8, 10), (24, 14), ['#54708c', '#0e1830']))
    a.fill([(18, 3), (20.6, 6), (18, 9.4), (15.4, 6)], '#ffcc48')
    a.fill([(18, 4.4), (19.3, 6), (18, 7.8), (16.7, 6)], '#38e0a0')
    # The headset.
    a.fill((5, 13, 10.4, 21), '#101c30')
    a.fill((6, 14.4, 9.4, 19.6), a.flow((6, 14), (9, 20), ['#8ce8ff', '#2c6c94']))
    a.line([(7.4, 20.5), (9.5, 26), (13.8, 26.8)], .9, '#101c30')
    a.fill((12.6, 25.6, 15, 27.8), '#8ce8ff')
    return a


def helmet(a, shell, stripe, visor, rim):
    """A pilot's helmet round a face: the shell, a pushed up visor, the edge round the face."""
    out = [(5.4, 25), (4.4, 15), (6.4, 7), (11.4, 2), (18, .8), (24.6, 2), (29.6, 7), (31.6, 15), (30.6, 25), (27.4, 28.6), (26.4, 22), (26.8, 13), (24, 10.6),
           (12, 10.6), (9.2, 13), (9.6, 22), (8.6, 28.6)]
    a.fill(out, a.flow((7, 2), (30, 24), shell))
    a.line([(9.4, 26.4), (9.6, 21), (9.2, 13.2), (12, 10.8), (24, 10.8), (26.8, 13.2), (26.4, 21), (26.6, 26.4)], 1.1, rim)
    for p in stripe[0]:
        a.fill(p, stripe[1])
    glass = [(7.4, 10.8), (8.2, 6.6), (13, 4.4), (18, 3.9), (23, 4.4), (27.8, 6.6), (28.6, 10.8), (24, 9.4), (18, 8.9), (12, 9.4)]
    a.fill(glass, a.flow((8, 4), (28, 11), visor))
    a.line([(9.4, 8.4), (13, 6.2), (17.4, 5.6)], .9, '#ffffff', .85)
    for x in (4.9, 27.5):
        a.fill((x, 15, x+3.6, 21), '#0c1626')
        a.fill((x+.8, 16.2, x+2.8, 19.8), '#7fe4ff')


def magpie(speaks, shut):
    a = cabin('#0f3454', '#23788c')
    a.fill([(1, 36), (4, 31), (13, 28.4), (23, 28.4), (32, 31), (35, 36)], a.flow((0, 28), (0, 36), ['#e8f0f4', '#5c7084']))
    a.fill([(11, 29), (18, 34), (25, 29), (25, 36), (11, 36)], '#141c2c')
    head(a, '#a8623e', '#5a2c28', '#d8925c', 8.2, 9, 29.6)
    eyes(a, 17, 4, shut, '#3a2010', '#170c10', 1.3)
    mouth(a, 25, speaks, '#4a1820', 3, .8)
    white = [[(18, .8), (20.6, 1), (20.2, 10.6), (15.8, 10.6), (15.4, 1)]], '#f4fbff'
    helmet(a, ['#5c6880', '#1c2434', '#070b14'], white, ['#ffd890', '#ff9a30', '#8c3410'], '#e8f4fa')
    a.fill([(5, 21.4), (8.8, 22), (8.6, 28), (6, 25.6)], '#f4fbff')
    a.fill([(31, 21.4), (27.2, 22), (27.4, 28), (30, 25.6)], '#a8bac8')
    return a


def wren(speaks, shut):
    a = cabin('#14406a', '#2a8898')
    a.fill([(1, 36), (4, 31), (13, 28.4), (23, 28.4), (32, 31), (35, 36)], a.flow((0, 28), (0, 36), ['#4c8cd0', '#1c3c74']))
    a.fill([(12, 29), (18, 33), (24, 29), (24, 36), (12, 36)], '#f0a050')
    head(a, '#f2b48c', '#b0644c', '#ffdcb8', 7.8, 9, 28.8)
    for x, y in ((12, 21), (13.6, 21.8), (15, 20.9), (21.2, 20.9), (22.8, 21.8), (24.2, 21)):
        a.fill((x-.45, y-.45, x+.45, y+.45), '#b8603c')
    eyes(a, 17.4, 4, shut, '#2c9868', '#a8481c', .3, 2.5)
    mouth(a, 24.8, speaks, '#a03c3c', 2.3)
    # Hair that has escaped.
    a.fill([(10, 10), (18, 10), (14, 14.4), (12, 13), (10.4, 18)], a.flow((10, 10), (16, 15), ['#ffa050', '#c4501c']))
    a.fill([(19, 10), (26, 10), (25.8, 16), (23.4, 12.4)], '#c4501c')
    blue = [[(6.4, 7), (11.4, 2), (13, 1.6), (9.6, 7.4), (8.8, 12), (4.9, 12)], [(29.6, 7), (24.6, 2), (23, 1.6), (26.4, 7.4), (27.2, 12), (31.1, 12)]], '#3c84e0'
    helmet(a, ['#ffcc90', '#e0803c', '#84381c'], blue, ['#c8fff4', '#38b8c8', '#14486c'], '#ffe8c8')
    return a


def hollow(tint, deep):
    """What lies behind one of the Thorn: dark, with veins of their light."""
    a = Art(SIDE, SIDE, '#08030f')
    a.fill((-6, -8, 42, 40), a.round((18, 17), 23, [tint, deep, '#07020d']))
    for v in ([(0, 6), (6, 9), (8, 15), (3, 20)], [(36, 4), (30, 9), (32, 16)], [(2, 30), (7, 27), (9, 31)], [(34, 31), (29, 26)]):
        a.line(v, .5, tint, .8)
    return a


SHELL = ['#8a86b0', '#2c2844', '#0a0814', '#05040a']


def eye(a, points, colour, shut, white=.75):
    """A glowing slit; shut, a thread of it is left."""
    middle = sum(y for _, y in points)/len(points)
    if shut:
        points = [(x, middle+(y-middle)*.18) for x, y in points]
    m = a.mask(points)
    a.shine(m, colour, 2.2, 1.3)
    a.fill(m, colour)
    inner = [(sum(x for x, _ in points)/len(points)*(1-white)+x*white, middle+(y-middle)*white*.7) for x, y in points]
    if not shut:
        a.fill(inner, '#fff4ff')


def pair(a, points, start, end, colours):
    """A plate on the left and its image on the right, which has less of the light."""
    a.fill(points, a.flow(start, end, colours))
    dim = [tuple(rgb(c)*.62) for c in colours]
    a.fill(mirror(points), a.flow(*mirror([start, end]), dim))


def razor(speaks, shut):
    a = hollow('#7c1048', '#2c0420')
    red = '#ff3c6c'
    # Blades that sweep back from a wedge.
    pair(a, [(12, 14), (1, 2), (4.4, 13), (0, 14.6), (6, 19), (2.4, 24), (10, 24)], (0, 2), (13, 24), ['#ff88b0', '#54304c', '#0c0814'])
    a.fill([(18, 3), (24.4, 10), (27.4, 19), (23, 28), (18, 35), (13, 28), (8.6, 19), (11.6, 10)], a.flow((10, 4), (27, 30), SHELL))
    a.line([(18, 3), (18, 13)], .7, '#a8a4cc')
    a.line([(11.6, 10), (18, 14.6), (24.4, 10)], .8, '#6c6890')
    for side in (lambda p: p, mirror):
        eye(a, side([(9.8, 14.4), (17, 18.6), (15.4, 20), (10.4, 17.6)]), red, shut)
        eye(a, side([(11.6, 20.4), (15.4, 22), (14.4, 23)]), red, shut)
    gap = 3.2 if speaks else .7
    pair(a, [(18-gap*.6, 25), (12.6, 24), (13.6-gap*.5, 30), (17.4-gap*.7, 35.4)], (12, 24), (18, 35), ['#a49cc0', '#1c182c'])
    m = a.mask([(18, 24.4), (18+gap*.8, 27), (18, 33+gap), (18-gap*.8, 27)])
    a.shine(m, red, 2, 1.4 if speaks else .6)
    a.fill(m, '#ffd0dc' if speaks else red)
    return a


def shard(speaks, shut, second):
    colour, tint, deep = ('#58e8ff', '#1c3c84', '#0c1036') if not second else ('#ff5ce8', '#6c1c84', '#200834')
    a = hollow(tint, deep)
    # Half a face of splinters that hang beside each other; its other half is the other one.
    pieces = [[(16, 1), (24, 4), (21, 13), (13.4, 11)], [(25.4, 5), (32, 12), (28.4, 18), (22.4, 13.6)], [(12.6, 12.6), (20.8, 14.4), (18.6, 18), (9.6, 18)],
              [(23, 21), (30.8, 19.4), (28, 27.4), (22, 27)], [(9.8, 23.4), (20, 23.4), (18.4, 28), (11.6, 28)], [(13, 30), (20.4, 29.6), (17, 36), (14.6, 35.6)], [(5, 8), (10.6, 3), (10.8, 11), (7, 16)]]
    off = .9 if speaks else 0
    for k, p in enumerate(pieces):
        p = [(x+(off if k % 2 else -off), y+(off if k > 3 else 0)) for x, y in p]
        a.shine(a.stroke(p+p[:1], .8), colour, .9, .55)
        a.fill(p, a.flow(p[0], p[2], ['#c0bcdc', '#38345a', '#0c0a18']))
        a.line([p[0], p[1]], .6, colour, .9)
    e = [(10.6, 20.6), (18, 16.6), (26.4, 20), (18.6, 24.6)]
    eye(a, e, colour, shut)
    if not shut:
        a.fill((16.6, 18.4, 20.4, 22.6), '#100818')
        a.fill((17.6, 19.2, 18.8, 20.4), '#ffffff')
    if speaks:
        m = a.mask([(12, 29.2), (20, 29), (15.6, 30.4)])
        a.shine(m, colour, 1.6, 1.2)
        a.fill(m, '#ffffff')
    return Art_flip(a) if second else a


def Art_flip(a):
    a.p, a.a = a.p[:, ::-1].copy(), a.a[:, ::-1].copy()
    return a


def nocturne(speaks, shut):
    a = hollow('#44308c', '#120a34')
    glow = '#b48cff'
    # Petals that open like a night flower round a narrow mask.
    pair(a, [(15, 20), (9, 14), (1, 1), (11, 5), (16, 12)], (2, 1), (16, 18), ['#e4d4ff', '#6c50b0', '#161030'])
    pair(a, [(14, 22), (7, 20), (0, 13), (3.6, 25), (12, 29)], (0, 13), (14, 26), ['#c4a8f8', '#443478', '#0e0a20'])
    for side in (lambda p: p, mirror):
        a.line(side([(3, 3), (10, 11), (15, 18)]), .5, glow, .9)
        a.line(side([(1.4, 15), (7, 23), (13, 25)]), .5, glow, .9)
    a.fill([(18, 1), (21.4, 9), (24.6, 15), (23.4, 24), (18, 35), (12.6, 24), (11.4, 15), (14.6, 9)], a.flow((12, 4), (25, 30), ['#d8d0f4', '#4c4474', '#120e22', '#0a0814']))
    a.fill([(18, 2.4), (19.6, 9), (18, 14), (16.4, 9)], '#f0e4ff')
    a.shine([(18, 2.4), (19.6, 9), (18, 14), (16.4, 9)], glow, 1.6, .8)
    for side in (lambda p: p, mirror):
        eye(a, side([(11.8, 14.6), (16.8, 18.6), (15.8, 20.4), (12.6, 18.4)]), glow, shut)
    m = a.mask([(18, 24.4), (19.6, 27), (18, 30.6), (16.4, 27)] if speaks else [(18, 25.6), (18.8, 27), (18, 29.4), (17.2, 27)])
    a.shine(m, glow, 1.8, 1.4 if speaks else .5)
    a.fill(m, '#ffffff' if speaks else glow)
    return a


def warden(speaks, shut):
    a = hollow('#8c3410', '#2c0c10')
    fire = '#ff8a30'
    pair(a, [(11, 9), (5.6, 0), (3.4, 9), (0, 5.6), (1.6, 17), (8, 21)], (1, 0), (11, 20), ['#ffc890', '#6c4844', '#120c14'])
    # A mask like a gate, in two leaves.
    pair(a, [(17.4, 1.6), (10.4, 5), (6, 14), (7, 26), (12, 34.4), (17.4, 36)], (7, 3), (18, 34), ['#a49cb4', '#3c3448', '#14101c', '#0a080e'])
    for side in (lambda p: p, mirror):
        a.line(side([(10.4, 5), (12.4, 12), (8.4, 15)]), .7, '#d0c4d4', .8)
        a.fill(side([(8.6, 24), (15.4, 26), (15, 28), (9.4, 27)]), '#050308')
        a.line(side([(12, 34.4), (12.6, 29.4), (16, 30)]), .6, '#8c8098', .7)
    m = a.mask([(18, 4), (19.2, 13), (18.6, 35), (17.4, 35), (16.8, 13)])
    a.shine(m, fire, 2.6 if speaks else 1.6, 1.5 if speaks else .8)
    a.fill(m, '#fff0c8' if speaks else fire)
    for side in (lambda p: p, mirror):
        eye(a, side([(7.6, 15), (15.8, 17.8), (15.6, 21), (9, 19.8)]), fire, shut, .7)
    if speaks:
        for side in (lambda p: p, mirror):
            q = a.mask(side([(9, 24.6), (15, 26.4), (14.8, 27.6), (9.6, 26.6)]))
            a.shine(q, fire, 1.2, 1)
            a.fill(q, '#ffd890')
    return a


PAINTERS = [('HERON', heron), ('MAGPIE', magpie), ('WREN', wren), ('RAZOR', razor), ('SHARD_A', lambda s, b: shard(s, b, False)),
            ('SHARD_B', lambda s, b: shard(s, b, True)), ('NOCTURNE', nocturne), ('WARDEN', warden)]


def portraits():
    """Name, cel and picture of each, in the order of HUD_HERON .. HUD_WARDEN."""
    for name, paint in PAINTERS:
        for cel in range(4):
            yield name, cel, paint(cel & 1, cel >> 1).done()
