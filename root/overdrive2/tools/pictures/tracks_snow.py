"""Winter for the Grand Prix: a chalet with light in its windows, firs under snow, the cut bank beside a cleared road, the
road itself, numbers for the bends, a hall of a grand hotel."""
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from .paint import Brush, X, Y, TAU, mix, ramp, tile, tone
from .road import lanes
from .tracks_noon import drawn, scaled


# Four by three metres of dark logs, two windows with a lamp behind each, snow on every sill.
def chalet():
    b = Brush(801)
    log = np.floor(Y / 10.67)
    col = tone(ramp('4a2a22 75452e 9a6238', .5 + .35 * np.sin((Y % 10.67) / 10.67 * np.pi) - .2 + b.n(6, 60) * .08), b.n() * 5)
    col[(Y % 10.67) < 1] *= .5
    x = abs(X % 64 - 31.5)
    frame = (x < 15) & (Y > 30) & (Y < 92)
    col[frame] = [236, 226, 210]
    pane = (x < 12) & (Y > 34) & (Y < 88)
    col[pane] = [255, 196, 96]
    col[pane & (Y > 66)] = [240, 150, 62]
    col[pane & ((x < 1) | (abs(Y - 60) < 1.5))] = [150, 92, 54]
    sill = (x < 19) & (Y >= 88) & (Y < 96 + b.n(20) * 1.5)
    col[sill] = [236, 244, 255]
    col[(Y < 7 + b.n(12) * 2)] = [230, 240, 255]
    return tile('chalet', col, pane * 20)


def fir(d, rng):
    """Six metres by ten: five tiers, white on top of each, blue-green underneath."""
    d.rectangle(scaled([(60, 112), (68, 127)]), fill=(66, 46, 44))
    for k in range(6):
        y0, y1, w = 4 + k * 17, 34 + k * 17.5, 14 + k * 8.6
        edge = [(64 - w + rng.uniform(-3, 3), y1), (64 - w * .6, y1 - 5), (64 - w * .3, y1 + 2), (64, y1 - 4), (64 + w * .35, y1 + 3), (64 + w * .65, y1 - 4), (64 + w + rng.uniform(-3, 3), y1)]
        d.polygon(scaled([(64, y0)] + edge[::-1]), fill=(28, 66, 74))
        d.polygon(scaled([(64, y0)] + [(64 + (x - 64) * .92, y0 + (y - y0) * .74) for x, y in edge[::-1]]), fill=(226, 238, 255))
        d.polygon(scaled([(64, y0 + 5)] + [(64 + (x - 64) * .5, y0 + (y - y0) * .8) for x, y in edge[::-1][:4]]), fill=(168, 196, 236))


# The bank that a plough leaves, eight metres by two and a half: cut layers, blue where it is deep, a soft white edge.
def bank():
    b = Brush(803)
    y = Y + b.n(5) * 5
    col = ramp('6e94d0 9cbbe8 d2e2fa f6faff', np.clip(1.05 - y / 150 + b.n(4, 24) * .09, 0, 1))
    col[(np.floor(y / 17) % 2 == 0)] *= .95
    col[Y < 14 + 6 * np.sin(X * TAU / 64) + b.n(12) * 3] = [250, 252, 255]
    return tile('snow_bank', tone(col, b.n() * 4))


# A cleared road in the cold: dark, with packed snow between the wheel tracks and along the edges.
def cleared():
    b = Brush(804)
    track = np.clip((19 - abs(abs(X - 63.5 + b.n(5, 2) * 2) - 28)) / 7, 0, 1)
    snow = tone(ramp('b8cdec dfeafb f8fbff', .5 + b.n(9, 14) * .2), b.n() * 5)
    dark = tone(np.array([92., 100, 132]), b.n(60, 6) * 7 + b.n() * 6)
    return mix(snow, dark, np.clip(track * 1.1 + b.n(12, 5) * .18 - .05, 0, 1))


# The bends' numbers, sixteen fields of a board: 1 to 11, then arrows. Each field two metres square, white on red.
def numbers():
    im = Image.new('RGB', (512, 512), (206, 40, 44))
    d = ImageDraw.Draw(im)
    font = ImageFont.load_default(size=104)
    for k in range(16):
        x, y = k % 4 * 128, k // 4 * 128
        d.rectangle((x + 6, y + 6, x + 121, y + 121), outline=(255, 250, 240), width=7)
        if k < 11:
            d.text((x + 64, y + 62), str(k + 1), fill=(255, 250, 240), font=font, anchor='mm', stroke_width=4, stroke_fill=(255, 250, 240))
        else:
            d.polygon([(x + 30, y + 40), (x + 98, y + 40), (x + 64, y + 96)], fill=(255, 250, 240))
    rgb = np.asarray(im.resize((128, 128), Image.LANCZOS)).astype(float)
    return tile('bend_numbers', rgb, 16)


# Polished floor of a hall, six metres square: cream and oxblood marble in a star, a thread of brass.
def marble():
    b = Brush(806)
    u, v = X - 63.5, Y - 63.5
    a = np.arctan2(v, u)
    r = np.hypot(u, v)
    star = r < 34 + 14 * np.cos(a * 8)
    vein = b.n(7) * .5 + b.n(23) * .3
    cream = ramp('cdb89a eadcc2 fbf4e4', .55 + vein * .25)
    red = ramp('54181e 862a30 ae4a44', .5 + vein * .3)
    col = np.where(star[..., None], red, cream)
    line = abs(r - 56) < 1.6
    col[line] = [222, 170, 84]
    col[(X < 2) | (Y < 2)] = [150, 110, 80]
    return tile('marble', tone(col, b.n() * 2))


# Six metres by five of a wall in that hall: dark panels below, red paper with a gold pattern above, a lamp on each pillar.
def panelling():
    b = Brush(807)
    col = ramp('7a1c2a a02c36 b8403f', .5 + b.n(6) * .1)
    motif = (np.sin(X * TAU / 16) * np.cos(Y * TAU / 16) > .55) & (Y < 70)
    col[motif] = [222, 164, 84]
    low = Y >= 74
    wood = ramp('3e2220 6a3c2a 8a5434', .5 + b.n(40, 6) * .14)
    col[low] = wood[low]
    x = X % 64
    col[low & ((x < 5) | (x > 58) | (Y < 80) | (Y > 121))] *= .66
    pillar = (X < 14)
    col[pillar] = tone(np.array([226., 206, 172]), 26 * np.sin(X / 14 * np.pi) - 12)[pillar]
    col[(Y < 8)] = [236, 214, 170]
    lamp = (X - 7) ** 2 + (Y - 40) ** 2
    col[lamp < 60] = [255, 214, 130]
    col[lamp < 22] = [255, 250, 226]
    return tile('hall_wall', tone(col, b.n() * 3), (lamp < 60) * 24)




# The grand hotel from outside, eight by three and a half a storey: cream stucco, tall lit windows with little balconies.
def facade():
    b = Brush(808)
    col = tone(np.array([232., 214, 186]), b.n(6) * 5 + b.n() * 3)
    x = abs(X % 32 - 15.5)
    frame = (x < 8.5) & (Y > 18) & (Y < 104)
    col[frame] = [255, 248, 230]
    pane = (x < 6.5) & (Y > 22) & (Y < 104)
    on = np.isin(X // 32, (0, 1, 3))
    col[pane & on] = [255, 204, 110]
    col[pane & on & (Y > 70)] = [246, 164, 74]
    col[pane & ~on] = [58, 66, 104]
    col[pane & (x < .8)] = [180, 130, 80]
    rail = (x < 11) & (Y > 84) & (Y < 106) & ((X % 3 < 1) | (Y < 87) | (Y > 103))
    col[rail] = [64, 58, 78]
    col[Y > 120] = [206, 176, 140]
    col[Y < 5] = [236, 244, 255]
    return tile('hotel_front', col, (pane & on) * 20)


def paintings():
    yield chalet()
    yield drawn('fir_snow', fir, 802, 3)
    yield bank()
    yield from lanes('winter', cleared())
    yield numbers()
    yield marble()
    yield panelling()
    yield facade()
