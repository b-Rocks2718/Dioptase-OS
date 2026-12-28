"""A causeway over the flats by moonlight, for the Grand Prix, at three states of the tide: sand and road have a picture
each for low water, for the first water that comes over them, and for the sea that has closed over both. Their names end
in the number of the state (texture.h, textures_turn). And what stands out there: a church tower with its clock still lit,
walls of drowned houses, a refuge on poles, bathing huts, boats aground and afloat."""
import numpy as np
from .paint import Brush, X, Y, TAU, mix, ramp, tile, tone
from .tracks_noon import drawn, scaled

GLINT = [150, 255, 240]


def wave_lines(b, many, bend, seed=0):
    """Crests that run across a picture and close on themselves; 0 on a crest, up to 1 between two."""
    v = Y * many / 128 + np.sin(X * TAU / 128 + seed) * bend + np.sin(X * TAU / 64 + seed * 2.3) * bend * .45 + b.n(5, 9) * .3
    return abs((v % 1) - .5) * 2


# Sixteen metres by sixteen. Low water: sand in ripples, pools that hold the sky between them.
def sand(state):
    b = Brush(711)
    field = b.n(3) * .62 + b.n(7) * .34 + b.n(17) * .12          # the same hollows in every state
    ripple = wave_lines(b, 14, 1.1)
    dry = ramp('6a5c50 94805e c4a270 ecc68c', .52 + field * .22 + (ripple - .5) * .3 + b.n() * .03)
    wet = ramp('2a4a6e 3f6f96 6fa8c4', .45 + b.n(5, 11) * .3 + (ripple - .5) * .2)
    level = (-.42, .12, 9)[state]
    water = field < level
    col = np.where(water[..., None], wet, dry)
    rim = (abs(field - level) < .035)
    if state < 2:
        col[(field >= level) & (field < level + .16)] *= .74      # wet sand round the pools
        col[rim] = [206, 226, 232] if state == 0 else [170, 240, 238]
    if state == 1:
        crest = wave_lines(b, 7, .8, 1.0)
        col[water & (crest < .10)] = [120, 214, 220]
    if state == 2:
        crest, small = wave_lines(b, 5, .7, 2.0), wave_lines(b, 11, .9, .7)
        col = ramp('0e2a48 17456a 23688a 3a97a8', .42 + b.n(4, 8) * .3 + (1 - crest) * .3)
        col[(small < .09) & (b.n(9) > -.1)] = [64, 176, 188]
        col[(crest < .11) & (b.n(7) > -.45)] = GLINT
        return tile('tide_flat_2', tone(col, b.n() * 3), ((crest < .11) & (b.n(7) > -.45)) * 20)
    return tile(f'tide_flat_{state}', tone(col, b.n() * 4))


# The causeway, sixteen metres by sixteen: rows of setts, pale stones along both edges and a row of them down the middle.
def way(state):
    b = Brush(723)
    row = np.floor(Y / 5.333)
    x = X + (row % 2) * 3.5
    joint = ((Y % 5.333) < 1.0) | ((x % 7) < 1.0)
    stone = np.sin(np.floor(x / 7) * 12.9898 + row * 78.233) * 43758.5453 % 1
    col = ramp('4c5068 646882 807f96 9c98a8', .3 + stone * .5 + b.n(5) * .16)
    col[joint] *= .55
    side = np.minimum(X, 127 - X)
    edge = (side >= 3) & (side < 9)
    pale = edge & ((Y % 16) > 1.4)
    col[side < 3] = [96, 92, 100]
    col[pale] = [226, 218, 196]
    middle = (abs(X - 63.5) < 2) & (Y % 64 < 30)
    col[middle] = [236, 206, 128]
    field = b.n(4, 3) * .6 + b.n(9, 7) * .4
    if state == 0:
        pool = field < -.44
        col[pool] = mix(col, np.array([90, 140, 176.]), .72)[pool]
        weed = (side < 16 + b.n(12) * 7) & (b.n(30) > .3) & ~pale
        col[weed] = [58, 88, 66]
        return tile('tide_way_0', tone(col, b.n() * 4))
    if state == 1:
        film = field < .30
        col[film] = mix(col * .8, np.array([64, 128, 160.]), .52)[film]
        lace = abs(field - .30) < .045
        col[lace & ~pale] = [214, 246, 246]
        crest = wave_lines(b, 6, .6, 1.0)
        col[film & (crest < .07) & ~pale] = [130, 222, 226]
        return tile('tide_way_1', tone(col, b.n() * 3))
    crest, small = wave_lines(b, 4, .5, .4), wave_lines(b, 10, .8, 1.7)
    deep = ramp('14385a 1d5876 2c7f94', .4 + b.n(4, 7) * .3 + (1 - crest) * .3)
    col = mix(deep, col, .24)
    col[pale] = mix(col, np.array([210, 250, 236.]), .72)[pale]
    col[middle] = mix(col, np.array([250, 226, 150.]), .6)[middle]
    col[(small < .10) & (b.n(9) > .1) & ~pale] = [80, 190, 198]
    glint = (crest < .07) & (b.n(8) > -.1) & ~pale
    col[glint] = [96, 214, 210]
    return tile('tide_way_2', tone(col, b.n() * 3), glint * 16)


# Eight metres by twenty-four: a church tower that has stood in the sea for a hundred years. The clock is lit.
def steeple():
    b = Brush(731)
    row = np.floor(Y / 6)
    x = X + (row % 2) * 7
    stone = np.sin(np.floor(x / 14) * 12.9898 + row * 78.233) * 43758.5453 % 1
    col = ramp('5a5668 77707e 978d94', .3 + stone * .5 + b.n(5) * .2)
    col[((Y % 6) < 1) | ((x % 14) < 1)] *= .66
    weed = Y > 84 + b.n(9) * 9
    col[weed] = mix(col, np.array([44, 92, 78.]), .62)[weed]
    for y in (24, 62):
        col[(Y > y) & (Y < y + 3)] = [170, 158, 156]
    louvre = (abs(X - 63.5) < 17) & (Y > 4) & (Y < 23)
    col[louvre] = np.where((Y % 4 < 2)[..., None], [60, 48, 56], [122, 92, 74])[louvre]
    r = np.hypot(X - 63.5, (Y - 43) * 3)
    a = np.arctan2(X - 63.5, -(Y - 43) * 3)
    face = r < 41
    col[r < 47] = [70, 58, 62]
    col[face] = [255, 236, 176]
    col[face & (r > 31) & (abs((a * 12 / TAU + .5) % 1 - .5) < .16)] = [70, 48, 60]
    hand = lambda t, long: (abs((X - 63.5) * np.cos(t) + (Y - 43) * 3 * np.sin(t)) < 3.4) & ((X - 63.5) * np.sin(t) - (Y - 43) * 3 * np.cos(t) > 0) & (r < long)
    col[hand(-.35, 34) | hand(-.02, 23)] = [60, 40, 56]
    door = (abs(X - 63.5) < 15) & (Y > 98) & (np.hypot(X - 63.5, (Y - 108) * 3) < 32)
    col[door] = [30, 28, 44]
    return tile('steeple', tone(col, b.n() * 3), face * 28)


# Sixteen metres by five and a half of a street whose roofs are gone.
def ruin():
    b = Brush(741)
    row = np.floor(Y / 9)
    x = X + (row % 2) * 6
    stone = np.sin(np.floor(x / 12) * 12.9898 + row * 78.233) * 43758.5453 % 1
    col = ramp('5c5464 7e7078 a48e88', .3 + stone * .5 + b.n(6) * .2)
    col[((Y % 9) < 1.2) | ((x % 12) < 1.2)] *= .66
    top = 20 + 14 * np.sin(X * TAU / 128 + 1) + 9 * np.sin(X * TAU / 42.67) + 6 * (np.floor(X / 12) % 2)
    hole = Y < top
    for cx, y0, y1, wide in ((22, 48, 92, 9), (62, 40, 128, 11), (104, 50, 92, 9)):
        arch = (abs(X - cx) < wide) & (Y > y0) & (Y < y1)
        frame = (abs(X - cx) < wide + 3) & (Y > y0 - 4) & (Y < y1 + 2)
        col[frame] = [186, 170, 160]
        hole |= arch
    weed = Y > 98 + b.n(9) * 10
    col[weed] = mix(col, np.array([40, 96, 80.]), .6)[weed]
    return tile('ruin', tone(col, b.n() * 3), 0, hole)


# Five metres by twelve: a cabin on poles, for whoever has not looked at the clock, with a ladder and a red lamp.
def refuge(d, rng):
    pole = (196, 186, 176)
    for x in (34, 94):
        d.line(scaled([(x + (64 - x) * .3, 52), (x, 128)]), fill=pole, width=26)
    for y in (76, 102):
        d.line(scaled([(38, y), (90, y + 6)]), fill=(150, 140, 140), width=14)
    d.line(scaled([(58, 52), (58, 128)]), fill=pole, width=9)
    d.line(scaled([(70, 52), (70, 128)]), fill=pole, width=9)
    for y in range(56, 128, 5):
        d.line(scaled([(58, y), (70, y)]), fill=pole, width=8)
    d.rectangle(scaled([(26, 28), (102, 52)]), fill=(232, 226, 214))
    for x in (26, 50, 74):
        d.rectangle(scaled([(x, 28), (x + 12, 52)]), fill=(206, 52, 50))
    d.rectangle(scaled([(52, 32), (76, 46)]), fill=(255, 220, 120))
    d.polygon(scaled([(18, 29), (64, 14), (110, 29)]), fill=(96, 70, 86))
    d.line(scaled([(64, 16), (64, 6)]), fill=pole, width=10)
    d.ellipse(scaled([(54, 1), (74, 11)]), fill=(255, 84, 70))


# Sixteen metres by four: bathing huts in a row, a string of lamps along their roofs.
def huts(d, rng):
    for k, (c, e) in enumerate((((224, 62, 70), (250, 240, 224)), ((40, 128, 190), (250, 240, 224)), ((246, 190, 60), (250, 244, 230)), ((60, 158, 116), (250, 240, 224)))):
        x = k * 32
        d.rectangle(scaled([(x + 2, 42), (x + 30, 128)]), fill=e)
        for j in range(4):
            d.rectangle(scaled([(x + 2 + j * 7.4, 42), (x + 5.6 + j * 7.4, 128)]), fill=c)
        d.polygon(scaled([(x - 1, 46), (x + 16, 14), (x + 33, 46)]), fill=c)
        d.polygon(scaled([(x + 6, 42), (x + 16, 23), (x + 26, 42)]), fill=e)
        d.rectangle(scaled([(x + 9, 66), (x + 23, 126)]), fill=(90, 60, 76) if k % 2 else (255, 214, 120))
    for k in range(17):
        x = k * 8
        d.ellipse(scaled([(x - 2.6, 5 + 5 * abs(np.sin(k * 1.2))), (x + 2.6, 13 + 5 * abs(np.sin(k * 1.2)))]), fill=[(255, 226, 140), (255, 130, 110), (140, 240, 220)][k % 3])


def boat(lean, lit):
    """Ten metres by eight: a small fishing boat, aground on its side or afloat with its lamps on."""
    def draw(d, rng):
        a = np.radians(lean)
        def p(*q):
            return scaled([(64 + (x - 64) * np.cos(a) - (y - 104) * np.sin(a), 104 + (x - 64) * np.sin(a) + (y - 104) * np.cos(a)) for x, y in q])
        d.polygon(p((8, 78), (120, 74), (108, 112), (24, 114)), fill=(38, 96, 140))
        d.polygon(p((8, 78), (120, 74), (118, 81), (10, 85)), fill=(244, 236, 220))
        d.polygon(p((14, 98), (114, 95), (108, 112), (24, 114)), fill=(190, 60, 56))
        d.polygon(p((70, 48), (100, 48), (102, 77), (68, 78)), fill=(240, 234, 220))
        d.polygon(p((74, 53), (96, 53), (97, 65), (73, 65)), fill=(255, 220, 120) if lit else (70, 96, 126))
        d.polygon(p((66, 44), (104, 44), (104, 49), (66, 49)), fill=(214, 92, 60))
        d.line(p((46, 78), (46, 8)), fill=(170, 140, 116), width=11)
        d.line(p((46, 12), (112, 44)), fill=(130, 120, 130), width=5)
        d.line(p((46, 12), (10, 78)), fill=(130, 120, 130), width=5)
        if lit:
            for k in range(7):
                x, y = 46 + k * 11, 12 + k * 5.4 + 3
                q = p((x - 3, y - 3), (x + 3, y + 3))
                c = ((q[0][0] + q[1][0]) / 2, (q[0][1] + q[1][1]) / 2)
                d.ellipse([c[0] - 11, c[1] - 11, c[0] + 11, c[1] + 11], fill=[(255, 226, 140), (255, 120, 110), (140, 240, 230)][k % 3])
            q = p((46, 7), (46, 7))[0]
            d.ellipse([q[0] - 16, q[1] - 16, q[0] + 16, q[1] + 16], fill=(255, 250, 214))
    return draw


def paintings():
    for state in range(3):
        yield sand(state)
    for state in range(3):
        yield way(state)
    yield steeple()
    yield ruin()
    yield drawn('refuge', refuge, 751, 3)
    yield drawn('beach_huts', huts, 752, 3)
    yield drawn('boat_aground', boat(-15, False), 753, 3)
    yield drawn('boat_afloat', boat(3, True), 754, 3)
