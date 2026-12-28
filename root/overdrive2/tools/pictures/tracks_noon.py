"""What the tracks of the Grand Prix show by daylight, which the night never needed: plaster in four colours, a crowd
in summer shirts, strings of flags, parasols, palms, a lagoon, the arches of a viaduct, windows cut into a cliff.

Everything is flatter and more saturated than the pictures of the night: it stands in full sun.
"""
import numpy as np
from PIL import Image, ImageDraw
from .paint import Brush, X, Y, TAU, mix, ramp, tile, tone, wrap

K = 4                                # cut-outs are drawn so much larger and brought down


def drawn(name, draw, seed=1, grain=5, glow=0):
    """A cut-out from strokes of a pen on a large transparent sheet."""
    im = Image.new('RGBA', (128 * K, 128 * K), (0, 0, 0, 0))
    draw(ImageDraw.Draw(im), np.random.default_rng(seed))
    small = np.asarray(im.resize((128, 128), Image.LANCZOS)).astype(float)
    solid = small[..., 3] > 120
    rgb = small[..., :3] * 255 / np.maximum(small[..., 3:], 1)
    return tile(name, tone(np.clip(rgb, 0, 255), Brush(seed).n() * grain * solid), glow, ~solid)


def scaled(points):
    """Points on the sheet of 128 in those of the large one."""
    return [(x * K, y * K) for x, y in points]


# Four by three metres of a village house: two tall windows with their shutters open, a sill with flowers under one. The
# strip at the left edge is plain plaster, for gables.
def plastered(name, wall, shutter, seed):
    b = Brush(seed)
    col = tone(np.array(wall, float), b.n(6) * 4 + b.n(46) * 3 + b.n() * 2)
    col[Y > 122] *= .86
    x = abs(X % 64 - 31.5)
    frame = (x < 13) & (Y >= 24) & (Y < 98)
    col[frame] = [246, 238, 220]
    panes = (x < 10) & (Y >= 28) & (Y < 95)
    col[panes] = [52, 78, 112]
    col[panes & (Y < 46)] = [96, 146, 186]
    col[(x < 1) & frame] = [246, 238, 220]
    col[(abs(Y - 60) < 1.5) & frame] = [246, 238, 220]
    leaf = (x >= 13) & (x < 25) & (Y >= 24) & (Y < 98)
    col[leaf] = shutter
    col[leaf & (Y % 6 < 2)] = np.array(shutter) * .72
    col[(x < 16) & (Y >= 98) & (Y < 103)] = [250, 240, 214]
    box = (X > 64) & (x < 15) & (Y >= 88) & (Y < 99) & (b.n(40) > -.5)
    col[box] = [58, 122, 62]
    col[box & (b.n(50) > .5)] = [236, 62, 92]
    lit = panes & (X >= 64)
    return tile(name, col, lit * 0)


# Eight by four: two arches of a cafe under a striped awning, blackboard, somebody inside.
def cafe():
    b = Brush(77)
    col = tone([232, 214, 180], b.n(8) * 4 + b.n() * 3)
    x = X % 64 - 31.5
    arch = (abs(x) < 22) & ((Y > 58) | (x * x + (Y - 58) ** 2 < 22 * 22))
    col[arch] = [58, 38, 44]
    col[arch & (Y > 78)] = [98, 58, 48]
    lamp = (x * x + (Y - 62) ** 2 < 20)
    col[lamp] = [255, 206, 112]
    col[arch & (abs(x) > 19)] = [132, 78, 54]
    stripes = (Y > 14) & (Y < 42 + 3 * np.cos(X * TAU / 16))
    red = X % 16 < 8
    col[stripes & red] = [214, 48, 44]
    col[stripes & ~red] = [250, 240, 216]
    col[stripes & (Y > 36)] *= .84
    for k, cx in enumerate((12, 60, 76, 118)):
        table = (abs(X - cx) < 7) & (abs(Y - 100) < 1.6) | (abs(X - cx) < 1) & (Y > 100)
        col[table] = [252, 250, 240]
        guest = ((X - cx - 9) ** 2 + (Y - 90) ** 2 < 10)
        col[guest] = [214, 150, 110]
        shirt = (abs(X - cx - 9) < 4) & (Y > 93) & (Y < 112)
        col[shirt] = [[42, 122, 196], [240, 190, 50], [60, 160, 110], [230, 90, 120]][k]
    return tile('cafe', col, lamp * 16)


SHIRTS = [(236, 62, 52), (252, 196, 44), (44, 130, 214), (250, 250, 244), (54, 178, 118), (244, 110, 158), (250, 134, 40), (112, 84, 200)]


# Eight by four: three rows of people in the sun, arms up, some flags of the track.
def crowd(d, rng):
    skins = [(240, 190, 150), (206, 146, 104), (142, 92, 66), (250, 208, 170)]
    hair = [(60, 40, 34), (30, 26, 34), (196, 140, 70), (120, 66, 40)]
    for row in range(3):
        for j in range(12):
            x, y = 5 + j * 10.7 + rng.uniform(-2, 2) + row % 2 * 4, 26 + row * 34 + rng.uniform(-5, 5)
            shirt, skin = SHIRTS[rng.integers(8)], skins[rng.integers(4)]
            up = rng.random() < .55
            for side in (-1, 1):
                if up or rng.random() < .3:
                    d.line(scaled([(x + side * 4, y + 10), (x + side * 8, y + 2), (x + side * rng.uniform(5, 10), y - rng.uniform(5, 13))]), fill=skin, width=int(2.4 * K))
            d.polygon(scaled([(x - 5, y + 7), (x + 5, y + 7), (x + 6, y + 40), (x - 6, y + 40)]), fill=shirt)
            d.ellipse(scaled([(x - 3.6, y - 3), (x + 3.6, y + 6)]), fill=skin)
            d.pieslice(scaled([(x - 4, y - 4), (x + 4, y + 5)]), 180, 360, fill=hair[rng.integers(4)] if rng.random() < .7 else SHIRTS[rng.integers(8)])
    for x, y, c in ((22, 22, 0), (66, 16, 1), (104, 24, 2)):
        d.line(scaled([(x, y + 26), (x, y - 14)]), fill=(240, 230, 210), width=K)
        d.polygon(scaled([(x, y - 14), (x + 15, y - 9), (x, y - 3)]), fill=SHIRTS[c])


# Eight metres of a string with nine pennants, hanging through.
def bunting(d, rng):
    line = [(x, 8 + 30 * (1 - ((x - 64) / 64) ** 2)) for x in range(0, 129, 4)]
    d.line(scaled(line), fill=(250, 246, 236), width=int(1.6 * K))
    for i in range(9):
        x = 7 + i * 14.2
        y = 8 + 30 * (1 - ((x - 64) / 64) ** 2)
        d.polygon(scaled([(x - 6, y), (x + 6, y), (x + rng.uniform(-3, 3), y + 44)]), fill=SHIRTS[(i * 3) % 8])


def parasol(first, second):
    def draw(d, rng):
        d.line(scaled([(64, 14), (64, 127)]), fill=(236, 226, 206), width=3 * K)
        for i in range(8):
            a, b = i / 8, (i + 1) / 8
            x0, x1 = 3 + 122 * a, 3 + 122 * b
            low = lambda x: 58 + 5 * abs(np.sin((x - 3) / 122 * 8 * np.pi)) - 0
            fan = [(64, 10)] + [(64 + (x - 64) * np.sin(t * np.pi / 2), 10 + (low(x) - 10) * (1 - np.cos(t * np.pi / 2))) for x, t in ((x0, .4), (x0, .75), (x0, 1), (x1, 1), (x1, .75), (x1, .4))]
            d.polygon(scaled(fan), fill=first if i % 2 else second)
        d.rectangle(scaled([(30, 96), (98, 100)]), fill=(250, 244, 230))
    return draw


# A tall palm: a bent stem with rings, a crown of arched fronds.
def palm(d, rng):
    stem = [(58 + 9 * np.sin(t * 1.7), 127 - 84 * t) for t in np.linspace(0, 1, 15)]
    for i, (p, q) in enumerate(zip(stem, stem[1:])):
        d.line(scaled([p, q]), fill=(150, 112, 78) if i % 2 else (118, 86, 62), width=int((6.5 - i * .15) * K))
    cx, cy = stem[-1]
    greens = [(38, 92, 60), (62, 132, 66), (104, 168, 70), (150, 196, 88)]
    for k, a in enumerate(np.r_[np.linspace(200, 340, 8), np.linspace(188, 352, 9)]):
        long = 56 + rng.uniform(-6, 6) - 16 * abs(np.cos(np.radians(a))) ** 6
        dx, dy = np.cos(np.radians(a)) * long, np.sin(np.radians(a)) * long * .72
        droop = 30 + 12 * rng.random()
        spine = [(cx + dx * t, cy + dy * t + droop * t * t) for t in np.linspace(0, 1, 9)]
        g = greens[k % 4]
        for t, (p, q) in enumerate(zip(spine, spine[1:])):
            wide = 9 * (1 - abs(t / 8 - .35))
            d.polygon(scaled([p, q, (q[0] - 1, q[1] + wide), (p[0] - 1, p[1] + wide)]), fill=g)
            d.polygon(scaled([p, q, (q[0], q[1] - wide * .4), (p[0], p[1] - wide * .4)]), fill=greens[min(k % 4 + 1, 3)])
    for x in (-4, 3):
        d.ellipse(scaled([(cx + x - 3, cy), (cx + x + 3, cy + 6)]), fill=(222, 134, 48))


# Four by two, repeats: blossom that hangs over a wall.
def blossom():
    b = Brush(219)
    lump, gap, _, _ = b.stone(12, 12)
    top = 26 + 14 * np.sin(X * TAU / 64) + 9 * np.sin(X * TAU / 128 * 5 + 1) + b.n(24) * 5
    col = ramp('24563a 3f7f42 74ab4c', .5 + lump * .6 + (40 - Y) * .004)
    bloom = (b.n(18) + lump > .05)
    col[bloom] = ramp('b41c6e e83a92 ff86bc', .5 + lump * .8 + b.n(40) * .1)[bloom]
    return tile('blossom', tone(col, b.n() * 6), 0, (Y < top) | (b.n(40) > 1.9))


# A window's worth of sun on the road, four by four, leaning the way the light comes in.
def patch():
    b = Brush(5)
    u = X + (Y - 64) * .45
    inside = (u > 24) & (u < 104)
    col = tone([232, 206, 158], b.n(18) * 8 + b.n() * 10)
    edge = np.minimum(u - 24, 104 - u) < 5
    col[edge] = tone([190, 162, 140], b.n() * 10)[edge]
    return tile('sun_patch', col, inside * 12, ~inside)


def ashlar(b, warm=0):
    block, seam = b.blocks(4, 8, .6)
    stone = ramp('b48a62 d9b684 efd5a4', .5 + block * .42 + b.n(20) * .06)
    return tone(stone, b.n() * 4 - 46 * (seam < 1.1)) + warm


# One bay of the viaduct, twenty-four metres wide and thirty-two high: a round arch between two piers.
def arch():
    b = Brush(331)
    col = ashlar(b)
    x = abs(X - 63.5)
    r = 52
    opening = (x < r) & ((Y > 66) | (x * x + (Y - 66) ** 2 < r * r))
    ring = (x * x + (Y - 66) ** 2 < 60 ** 2) & (Y < 66) & ~opening
    col[ring] = ashlar(b, 14)[ring]
    joints = ring & (np.floor(np.degrees(np.arctan2(66 - Y, X - 63.5)) / 9) % 2 == 0)
    col[joints] *= .84
    col[Y < 5] = [250, 232, 192]
    col[(Y >= 5) & (Y < 8)] = [128, 92, 74]
    col[~opening & (x > 52) & (Y > 64) & (Y < 68)] = [250, 232, 192]
    return tile('arches', col, 0, opening)


# Eight by six and a half: a window hewn into the cliff, its near edge bright, bars of iron low in it.
def window():
    b = Brush(62)
    mass, joint, _, _ = b.stone(6, 7)
    col = tone(ramp('6b4238 a8674c d49a68', .45 + mass * .5), b.n() * 5 - 30 * (joint < .08))
    x = X - 63.5
    opening = (abs(x) < 46) & (Y < 96) & ((Y > 54) | ((x / 46) ** 2 + ((Y - 54) / 40) ** 2 < 1))
    grown = (abs(x) < 52) & (Y < 100) & ((Y > 54) | ((x / 52) ** 2 + ((Y - 54) / 46) ** 2 < 1))
    col[grown & ~opening] = tone([244, 214, 160], b.n() * 6)[grown & ~opening]
    bars = opening & ((abs(Y - 78) < 2) | (abs(Y - 90) < 1.5) | (abs(wrap(x, 23)) < 1.4) & (Y > 77))
    col[bars] = [44, 70, 84]
    return tile('cliff_window', col, 0, opening & ~bars)


# The cove: light sand under clear water, a net of light on it. Sixteen by sixteen.
def lagoon():
    b = Brush(808)
    y = Y + b.n(6) * 2
    a, seam, _, _ = b.stone(7, 11, X + b.n(9) * 2, y)
    deep = .45 + .2 * b.n(3) + a * .22
    col = ramp('0b7f9e 16a3b4 3cc4c0 82dccb', deep)
    net = seam < .09
    col[net] = ramp('5cd2cc b4f0dc', .5 + a)[net]
    glint = (b.n(16, 90) > 1.75)
    col[glint] = [236, 255, 240]
    return tile('lagoon', col, glint * 8)


# Boats: one under sail, eight by twelve; one of the fishermen, eight by five.
def sail(d, rng):
    d.line(scaled([(62, 2), (62, 112)]), fill=(120, 84, 60), width=2 * K)
    d.polygon(scaled([(59, 6), (59, 98), (12, 98)]), fill=(252, 246, 232))
    d.polygon(scaled([(59, 58), (59, 74), (22, 74), (32, 58)]), fill=(232, 62, 52))
    d.polygon(scaled([(66, 14), (66, 98), (106, 98)]), fill=(240, 228, 206))
    d.polygon(scaled([(6, 106), (120, 106), (106, 122), (22, 122)]), fill=(38, 86, 148))
    d.polygon(scaled([(6, 106), (120, 106), (118, 110), (9, 110)]), fill=(252, 246, 232))


def fisher(d, rng):
    d.polygon(scaled([(2, 62), (40, 74), (100, 74), (126, 56), (112, 124), (18, 124)]), fill=(28, 118, 170))
    d.polygon(scaled([(2, 62), (40, 74), (100, 74), (126, 56), (124, 68), (100, 84), (40, 84), (4, 74)]), fill=(250, 206, 60))
    d.polygon(scaled([(18, 124), (112, 124), (114, 112), (15, 112)]), fill=(206, 52, 44))
    d.rectangle(scaled([(54, 34), (86, 74)]), fill=(250, 244, 230))
    d.rectangle(scaled([(50, 28), (90, 36)]), fill=(206, 52, 44))
    d.rectangle(scaled([(60, 42), (80, 56)]), fill=(56, 88, 116))
    d.line(scaled([(34, 72), (34, 4), (8, 60)]), fill=(120, 84, 60), width=2 * K)
    d.polygon(scaled([(34, 6), (50, 12), (34, 18)]), fill=(250, 134, 40))
    d.ellipse(scaled([(20, 88), (32, 100)]), fill=(250, 250, 244))


# A sail of the windmill, three by twelve metres: cloth on a lattice, its foot in the hub.
def vane(d, rng):
    d.rectangle(scaled([(22, 0), (34, 127)]), fill=(120, 74, 50))
    d.polygon(scaled([(34, 4), (112, 4), (112, 104), (34, 104)]), fill=(250, 240, 216))
    for y in range(4, 106, 14):
        d.line(scaled([(34, y), (112, y)]), fill=(168, 116, 80), width=2 * K)
    d.line(scaled([(112, 4), (112, 104)]), fill=(168, 116, 80), width=3 * K)
    d.line(scaled([(74, 4), (74, 104)]), fill=(168, 116, 80), width=2 * K)
    d.polygon(scaled([(34, 4), (112, 4), (112, 18), (34, 18)]), fill=(222, 58, 50))


# A banner on a bent pole, as they stand along a race: one and a half by five.
def feather(first, second):
    def draw(d, rng):
        d.line(scaled([(26, 127), (26, 20), (34, 6), (60, 2)]), fill=(240, 240, 240), width=4 * K)
        d.polygon(scaled([(30, 22), (38, 8), (62, 4), (92, 12), (104, 30), (96, 100), (30, 92)]), fill=first)
        d.polygon(scaled([(30, 44), (103, 38), (101, 60), (30, 66)]), fill=second)
    return draw


def paintings():
    yield plastered('house_rose', (244, 150, 134), (38, 112, 128), 11)
    yield plastered('house_lemon', (252, 210, 110), (36, 128, 84), 12)
    yield plastered('house_azure', (132, 190, 226), (246, 240, 224), 13)
    yield plastered('house_chalk', (250, 240, 222), (38, 96, 176), 14)
    yield cafe()
    yield drawn('crowd_day', crowd, 21)
    yield drawn('bunting', bunting, 22, 3)
    yield drawn('parasol_red', parasol((226, 52, 48), (252, 244, 226)), 23, 3)
    yield drawn('parasol_blue', parasol((30, 122, 176), (252, 214, 82)), 24, 3)
    yield drawn('palm', palm, 25)
    yield blossom()
    yield patch()
    yield arch()
    yield window()
    yield lagoon()
    yield drawn('sailboat', sail, 26, 3)
    yield drawn('fisher', fisher, 27, 3)
    yield drawn('vane', vane, 28, 3)
    yield drawn('feather_red', feather((236, 58, 50), (252, 246, 232)), 29, 3)
    yield drawn('feather_gold', feather((252, 190, 40), (38, 96, 176)), 30, 3)
