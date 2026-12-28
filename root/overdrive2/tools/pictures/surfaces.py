"""Secondary roads and loose stencils. The grooves of tyres and joints
are strongest along the direction of travel. The new material families
come after the first landscapes so that those keep their picture numbers.
"""
import numpy as np
from PIL import Image, ImageDraw
from .paint import Brush, X, Y, mix, ramp, tile, tone, wrap
from .road import paving, lanes


# Two packed ruts expose the pale bed under the loose aggregate.
def gravel():
    b = Brush(1521)
    pebble, joint, a, c = b.stone(43, 54)
    track = abs(abs(X-64+b.n(4, 3)*2)-29)
    ground = ramp('655351 977558 c19b77', .53+.13*b.n(6)+.075*b.n(17))
    grain = pebble*57 - 12*(joint < .11) + b.n()*7
    return tone(ground, grain*np.clip(track/11,.43,1) + np.clip(13-track,0,13)*1.3)


# Worn granite setts alternate in rows. The joint has a softer second
# band where the rounded corners meet grit washed in from the shoulder.
def cobbles():
    b = Brush(231)
    block, joint = b.blocks(8, 11, .75)
    col = ramp('544852 8c7470 a89f8d', .55 + block*.28)
    return tone(col, -43*(joint<.95) - 12*(joint<1.8) + b.n()*6)


# The lowest points in the shallow tide pools are dark green. Old shells
# cling to the cracks and spill into the sand over the causeway.
def causeway():
    b = Brush(843)
    col = paving(True)
    wear = b.n(5)*.56 + b.n(19)*.32 + b.n()*.15
    col = mix(col, tone([164,139,104],b.n()*8), (wear-.3)*4)
    col = mix(col, [59,78,75], (-wear-.25)*5)
    patch, _, a, c = b.stone(29, 31)
    r = np.hypot(a,c)
    shells = (abs(wear) > .44) & (patch > .04) & (r < .38)
    col[shells] = [186,171,134]
    col[shells & (r<.18)] = [98,79,66]
    return col


# The old surface has a web of narrow joints broken by little shoots.
# Two arcing bands of carbon are rubbed into the aggregate.
def circuit():
    b = Brush(331)
    _, gap, _, _ = b.stone(3, 3, X+b.n(13), Y+b.n(16))
    band = abs(abs(X-64+wrap(Y)**2*.002)-27)
    rubber = np.clip((8-band)*.22,0,1)*np.clip(b.n(11,3)*.25+.68,0,1)
    col = tone(paving(False), -30*rubber - (gap<.035)*34)
    weeds = (gap < .1) & (b.n(7) + b.n(49)*.32 > .57)
    return mix(col, ramp('38452d 748039 aba650', .43+b.n(53)*.36), weeds)


# Snow is deep at the edges. The tyres have compressed two strips of
# blue slush with a little salt and occasional ridges of displaced snow.
def snow():
    b = Brush(445)
    track = abs(abs(X-64+b.n(4, 2)*1.2)-28)
    slush = np.clip((13-track)*.19,0,1)
    col = ramp('6e798e 9faac3 dee0dc', .89-slush*.56 + b.n(14,4)*.08)
    return tone(col, b.n()*4 + (track < 9)*b.n(52, 6)*10)


# Diamond tread, planks and scored ice are all four metre repeats.
def decks():
    b = Brush(1421)
    u, v = wrap(X,8), wrap(Y,8)
    angle = np.where(((X+4)//8+(Y+4)//8)%2, 1,-1)
    tread = (abs(u+angle*v) < 1.4) & (abs(u-angle*v) < 5)
    steel = tone([102,107,126], b.n()*4 + tread*34 - (Y<2)*43 - (X%64<2)*28)
    steel[(wrap(X-5,16)**2 + wrap(Y-6,64)**2) < 4] = [72,65,82]
    yield tile('steel_deck', steel)
    board = b.rng.uniform(-18,18,16)[Y//8]
    wood = tone([155,105,70], b.n(4,124)*11 + board - (Y%8 == 0)*42)
    wood[((X%54 == 9) | (X%54 == 10)) & (Y%8 == 4)] = [70,59,68]
    yield tile('wood_deck', wood)
    _, fissure, _, _ = b.stone(3, 4, X+b.n(16)*.5, Y+b.n(12)*.5)
    ice = ramp('60849e 82a9c2 c1d6e0', .43+b.n(4)*.17+b.n(13,3)*.08)
    yield tile('ice', tone(ice, 49*(fissure < .025) + b.n()*3))


# Stencils leave clear holes for the existing road, including worn spots.
def marks():
    b = Brush(802)
    ink = tone([202,199,190], b.n()*6)
    worn = b.n()+b.n(36)*.44 < -2.4
    straight = [(64,9),(98,55),(74,43),(74,119),(54,119),(54,43),(30,55)]
    turn = [(119,41),(81,9),(91,31),(55,31),(36,50),(36,118),(55,118),
            (55,59),(63,51),(92,51),(81,74)]
    seven = [(27,12),(108,12),(56,118),(32,118),(77,32),(19,32)]
    for name, points in [('arrow',straight),('right',turn),('7',seven)]:
        mask = Image.new('1',(128,128))
        ImageDraw.Draw(mask).polygon(points,1)
        shape = np.asarray(mask)
        yield tile('road_marks_'+name, ink, 12, ~shape | worn)
        if name == 'right':
            yield tile('road_marks_left', ink, 12, ~shape[:,::-1] | worn)
    crossing = (X%32 < 17) & (abs(Y-64) < 48)
    yield tile('road_marks_crossing', ink, 12, ~crossing | worn)
    # Metre squares without a hole: a strip of any length may begin at any row of it.
    chequer = (X//32 + Y//32)%2
    start = mix(mix(ink, [35,31,45], chequer), [92,86,92], worn*.7)
    yield tile('start_line', start, (1-chequer)*12)
    yield tile('stop_line', ink, 12, (abs(Y-63.5)>7) | worn)


# Material families share the lane sizes and dash phases of the Corniche.
def paintings():
    b = Brush(391)
    concrete = tone([137,133,134], b.n()*5+b.n(8)*4-(Y<3)*43-(X<2)*34)
    for name, base in [('concrete',concrete),('snow',snow()),('causeway',causeway()),('ring',circuit())]:
        yield from lanes(name,base)
    yield tile('cobbles', cobbles())
    track = gravel()
    yield tile('gravel', track)
    yield from decks()
    yield from marks()
    # The kit requests family names for the unmarked single-lane gravel
    # roads too. Keep the wheel tracks on the lane, shoulders and bends.
    for suffix in ('edge','plain','lane'):
        yield tile('gravel_'+suffix, track)
    yield tile('gravel_far', np.broadcast_to(track.mean((0,1)),track.shape))
