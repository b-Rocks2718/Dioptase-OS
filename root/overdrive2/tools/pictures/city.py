"""Signal Street is built in bands. Wide windows and dots of office light
at the top, great hanging letters in the middle and little illuminated
stages below. The wet asphalt takes the colours of the lamps in the game.
"""
import numpy as np
from .paint import Brush, X, Y, mix, ramp, tone, tile, wrap
from .letters import lettering

# Four materials, including the unoccupied glass. The palette of an
# occupied room stays the same on both sides of a mullion.
ROOMS = np.array([[47,56,89], [234,157,78], [111,181,213], [233,109,92]])


# Each building has a distinct rhythm and proportion of dark rooms.
# Clerestories, recessed balconies and curtain walls break up the grids.
def facade(k):
    b = Brush(381+k)
    columns, rows, gap, lintel, wall = [
        (8, 4, 3, 12, [126,111,129]),
        (12, 3, 2, 6, [52,78,108]),
        (5, 4, 8, 10, [148,125,108]),
        (4, 3, 4, 17, [116,116,140]),
        (10, 5, 5, 7, [124,81,91]),
        (6, 3, 5, 7, [92,95,130]),
    ][k]
    i, j = X*columns//128, Y*rows//128
    x, y = (X*columns%128)/columns, (Y*rows%128)/rows
    glass = (x >= gap) & (y >= lintel)
    panel = np.array(wall) + b.n(32, 8)[...,None]*3
    if k == 0:
        panel[y < 3] = [58,52,70]
        glass &= y != 19
    elif k == 1:
        panel[y < 3] = [34,37,66]
        glass &= (y < 33) | (y >= 35)
    elif k == 2:
        panel[(y < 5) & (x > 1)] = [86,66,79]
        glass &= (abs(x-16) > 1) & (y < 29)
    elif k == 3:
        panel[(y > 4) & (y < 16)] = [65,65,91]
        glass &= (x%9 > 1) & (y < 40)
    elif k == 4:
        panel[x < 2] = [85,54,75]
        glass &= y < 22
    else:
        panel[x < 3] = [163,153,153]
        glass &= (y < 36) & (abs(x-13) > 1) & (abs(y-17) > 1)
    homes = b.rng.choice(4, (rows, columns), p=[.6,.18,.14,.08])
    occupants = homes[j, i]
    blind = b.rng.uniform(lintel-10, lintel+11, (rows, columns))[j,i]
    ink = ROOMS[occupants]*np.where(y < blind, .63, 1)[...,None]
    panel[glass] = ink[glass]
    lit = glass & (occupants > 0)
    return tile('block_'+chr(97+k), panel, lit*np.where(y < blind, 12, 16))


# Lit counters through shop glass, from a row of books to the warm
# horizontal slats in a late diner. The rightmost bay is the door.
def shop(k):
    b = Brush(128+k)
    brand, pigment, glow = [
        ('PIER', [166,48,58], [246,149,67]),
        ('LUX', [30,104,151], [84,193,217]),
        ('SODA', [182,60,108], [240,121,144]),
        ('HIFI', [182,99,51], [241,182,88]),
    ][k]
    col = np.zeros((128,128,3), float) + [49,45,75]
    light = np.zeros_like(X)
    glass = (X%32 >= 3) & (X >= 5) & (X < 123) & (Y > 41) & (Y < 107)
    inside = np.array(glow) * (.76+b.n(8, 3)*.08)[...,None]
    if k == 0:
        shelf = (Y%18 < 4) | ((Y%18 < b.rng.integers(7,18,43)[X//3]) & (X%3 != 0))
        inside[shelf & (Y > 57)] *= .36
    elif k == 1:
        for x in (16,48,80):
            lamp = (abs(X-x) < 4+(Y-54)*.6) & (Y > 54) & (Y < 65)
            inside[lamp] = [246,208,146]
            inside[(abs(X-x)<2) & (Y<56)] = [52,46,73]
        inside[(Y > 86) & (X < 95)] *= .44
    elif k == 2:
        inside[(Y%7 < 2) & (Y < 70)] *= .56
        inside[(Y > 81) & (Y < 86)] = [248,201,133]
        inside[(Y > 85) & (X%23 < 12) & (Y < 93)] = [116,43,71]
        inside[(Y > 92) & (abs(wrap(X-5,23)) < 2)] = [47,36,57]
    else:
        inside[(Y > 64) & (X < 94)] *= .26
        dial = np.hypot(wrap(X-17,32),Y-84)
        inside[(dial < 11) & (X < 94)] = [101,74,86]
        inside[(dial < 5) & (X < 94)] = [242,119,46]
    inside[(X>96) & (Y>80)] *= .32
    col[glass] = inside[glass]
    light[glass] = 12
    col[(Y > 4) & (Y < 36)] = pigment
    brand_mask = lettering(brand, (17, 8, 111, 31), 4, 6)
    col[brand_mask] = [246,215,164]
    light[brand_mask] = 20
    col[Y == 39] = glow
    light[Y == 39] = 16
    return tile('shop_'+chr(97+k), col, light)


# Surfaces between the signs. V follows traffic for the deck, rails and
# barrier. The barrier bands mirror so either side may face the road.
def engineering():
    b = Brush(75)
    grit = b.n(6)*5 + b.n()*4
    seam = (X%32 < 2) | (Y%64 < 2)
    yield tile('block_roof', tone([91,89,111], grit-20*seam))
    pillar = tone([130,127,142], grit + b.n(36,4)*6 - (X%16 < 2)*23)
    pillar[(Y > 88) & (Y < 96)] = [180,77,42]
    pillar[abs(Y-100) < 2] = [210,143,71]
    yield tile('pillar', pillar)
    deck = tone([97,91,108], grit - (X%32 < 10)*31 - (Y < 4)*17)
    deck[X%32 < 2] = [123,105,110]
    yield tile('under_deck', deck)
    cement = tone([143,137,143], grit + b.n(4, 38)*6 - (Y < 3)*33)
    band = abs(X-63.5)
    cement[band > 44] = [63,61,81]
    paint = (band > 48) & (band < 57)
    cement[paint] = [209,162,79]
    reflector = paint & (Y >= 15) & (Y < 38)
    cement[reflector] = [252,107,28]
    yield tile('barrier_concrete', cement, reflector*16)
    ripples = b.n(6, 64)*.2 + b.n(4, 12)*.14 + .46
    river = ramp('151f40 313b60 475679 776487', ripples)
    yield tile('river', river)
    t = abs(abs(X-63.5)-23)
    track = tone([98,91,107], grit - seam*14)
    track[t < 5] = [38,35,48]
    track[t < 2] = [169,168,182]
    yield tile('tram_rail', track)


# Facades, street level and engineering use stable letter suffixes.
def paintings():
    for k in range(6):
        yield facade(k)
    for k in range(4):
        yield shop(k)
    yield from engineering()
