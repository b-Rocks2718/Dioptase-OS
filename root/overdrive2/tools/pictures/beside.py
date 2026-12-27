"""A pale edge at dusk, punctuated by warm reflectors. The geometry runs
along V for the kerb and U for the rail. The top sixty-four rows of the
rail are the steel itself, its posts are separate boxes in the road kit.
"""
import numpy as np
from .paint import Brush, X, Y, mix, ramp, tile, tone, wrap
from .letters import lettering


# Two stripes of red enamel between the worn aggregate and the road.
def kerb(b):
    grit = b.n()*8 + b.n(22)*4 + b.n(8)*4
    base = tone([171,159,141], grit)
    red = (Y < 64) & (X%64 < 54) & (b.n(46)+b.n()*.4 < 1.55)
    base = mix(base, tone([171,58,46], grit), red)
    base = tone(base, -30*(X%32 < 2) - 27*(Y%64 < 2))
    return tile('kerb', base)


# The road cuts through hard dusty grass and a scattering of pebbles.
def verge(b):
    ground = b.n(7)*.18 + b.n(23)*.1 + b.n()*.05
    colour = ramp('666137 969055 b79d6b c1b08a', .55+ground)
    pebble, gap, a, c = b.stone(31, 42)
    stones = (a*a+c*c < .08) & (pebble > .17) & (gap > .12)
    return tile('verge', tone(colour, b.n()*6 + stones*(pebble*78-49)))


# The reflector is wide enough to read edge-on. Keep the two flutes
# distinct on the small copies where the bolt heads have vanished.
def rail(b):
    edge = abs(wrap(Y-15, 32))
    col = ramp('5a5866 9495a1 bfc4c4 858897', np.floor(edge/4)/3)
    col = tone(col, b.n(6, 64)*4 + b.n()*4 - (X < 3)*46)
    col[(X-9)**2 + 0.15*wrap(Y-16, 32)**2 < 5] = [72,66,79]
    panel = (abs(X-63) < 6) & (abs(Y-31) < 21)
    col[panel] = [47,41,55]
    lens = (abs(X-63) < 5) & (abs(Y-31) < 18)
    col[lens] = [242,87,23]
    col[lens & (X < 62)] = [255,185,65]
    return tile('rail', col, lens*20, Y >= 64)


# Both kinds of upright are mapped from the top left of a four metre
# square. Repeat the motif across the narrow faces of the posts.
def upright(b, lamp):
    metal = tone([101,106,126] if lamp else [175,168,154], b.n(56, 5)*6+b.n()*4)
    band = (Y >= 86) & (Y < 103) if lamp else (Y >= 7) & (Y < 13)
    metal[band] = [46,42,55]
    plate = (Y >= 90) & (Y < 97) if lamp else (Y >= 8) & (Y < 12)
    metal[plate] = [236,169,65] if lamp else [237,65,34]
    return tile('lamp_post' if lamp else 'post', metal, plate*12)


# Short, worn masonry with patches of white lime still on the face.
def wall(b):
    block, seam = b.blocks(4, 7)
    a = b.n(7)*.6 + b.n(27)*.45 + b.n()*.25
    stone = ramp('796158 bd9073', .55+block*.35)
    lime = tone([188,181,159], 7*a)
    return tile('wall_low', tone(mix(stone, lime, (a+1)*3), -44*(seam < 1.2)))


# Several scales of wire support the cut-out pattern as the mesh recedes.
def fence(b):
    wire = (abs(wrap(X-Y, 16)) < 1.5) | (abs(wrap(X+Y, 16)) < 1.5)
    frame = (X < 6) | (Y < 5) | (Y >= 123)
    rust = ramp('623939 996447 a9a09a', b.n(6)*.3 + b.n(35)*.11 + .59)
    return tile('fence_mesh', tone(rust, -20*frame), 0, ~(wire | frame))


# A single right turn. Reverse the U coordinates to mark a left turn.
def chevron():
    border = np.minimum(abs(X-63.5), 64) > 57
    border |= abs(Y-63.5) > 57
    stripe = abs(X-90+abs(Y-63.5)*.91) < 19
    ink = mix([31,25,39], [254,180,46], stripe | border)
    return tile('chevron', ink, (stripe | border)*16)


# Three weathered planks, still showing the grain through the whitewash.
def board(b):
    plank = tone([204,179,131], b.n(7, 106)*9 + b.n()*4 - (Y%43 < 2)*51)
    paint = lettering('CLOSED', (9,7,118,38), 4, 4, True)
    plank[paint] = [158,39,32]
    dark = lettering('TILL IT', (10,52,116,77), 4, 1, True)
    dark |= lettering('GETS LIGHT', (6,94,121,117), 2, 2, True)
    plank[dark] = [39,32,52]
    plank[(abs(X-63.5) > 61) & (abs(Y%43-21) < 2)] = [81,67,62]
    return tile('barrier_board', plank)


# Keep roadside objects in the same order as the material catalogue.
def paintings():
    b = Brush(402)
    yield kerb(b)
    yield verge(b)
    yield rail(b)
    yield upright(b, False)
    yield upright(b, True)
    yield wall(b)
    yield fence(b)
    yield chevron()
    yield board(b)
