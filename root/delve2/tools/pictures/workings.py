"""The mine has three ages of exposed colour. Broken blue shale gives way
to iron-rich clay, reclaimed timber and the pale salt of old water lines.
"""
import numpy as np
from .paint import Brush, X, Y, TAU, mix, ramp, tile, tone, wrap


# A second fracture scale cuts obliquely through broad beds of shale.
def rock(seed, colours='352d35 604a46 886958 a2846a c8ad89'):
    b = Brush(seed)
    bed = Y+X+b.n(5)*3
    c, gap, dx, dy = b.stone(5, 8, X+b.n(6)*2, bed + b.n(23))
    f, hair, _, _ = b.stone(10, 19, X+b.n(10), Y+X+b.n(13))
    bands = np.sin(TAU*(Y*7+X*4)/128 + b.n(6)*1.2)
    value = .5 + c*.5 + f*.2 + bands*.045 + b.n(12)*.057 + b.n()*.034
    value += .09*(abs(dx)+abs(dy) > .61) - .12*(hair < .08)
    return ramp(colours, value - .31*(gap < .115) - .14*(gap < .046))


# The vein crosses tile boundaries and breaks into individual cut crystals.
def vein():
    b = Brush(31)
    d = abs(wrap(Y-X+17+6*b.n(5)+b.n(30)))
    c, gap, u, v = b.stone(13, 12)
    f = .49+c*.49+.18*(abs(u) > abs(v))-.38*(gap < .14)
    gem = ramp('113136 126454 159769 43ca8e a5ffca', f)
    seam = d < 7+c*12
    return tile('rock_vein', mix(rock(22), gem, seam),
                np.where(seam & (gap > .15), np.where(f > .67, 24, 16), 0))


# Clinker and efflorescence collect on individual bricks. Moss follows damp joints.
def brick(seed, moss=False):
    b = Brush(seed)
    c, edge = b.blocks(4, 8)
    marks = b.n(18, 45)
    value = .52 + c*.24 + b.n(6)*.07 + marks*.064 + b.n()*.04
    value += .12*(edge < 2.4) - .18*(marks > 1.3)
    clay = ramp('432d37 703f3c 9d5643 bc7651 dba873', value)
    mortar = ramp('30282f 52403d 928174', .36+b.n(22)*.16+b.n()*.09)
    wall = mix(mortar, clay, (edge-.7)*2)
    if moss:
        damp = b.n(5)*.44 + b.n(20)*.22 + (edge < 2)*.28 + b.n()*.1
        fern = ramp('333828 55572c 82943c b1b754', damp-.24+b.n(51)*.25)
        wall = mix(wall, fern, (damp-.16)*3)
    return wall


# Grain flows round the knots in each length, without a seam at the ends.
def wood(seed, boards=0, colours='38232b 694032 995f3c c08b56 e0af76'):
    b = Brush(seed)
    u = X + b.n(6, 3)*1.9 + b.n(27, 5)*.57
    knots = np.zeros_like(u)
    for cx, cy in b.rng.integers(0, 128, (6, 2)):
        dx, dy = wrap(X-cx), wrap(Y-cy)*.55
        r = np.hypot(dx, dy)
        u += dx*1.85*np.exp(-r*r/80)
        knots += (np.cos(r*2.2)*.15-.15)*np.exp(-r*r/32)
    ring = np.sin(TAU*u*18/128+b.n(12, 2))
    f = .53 + b.n(24, 3)*.104 + b.n(80, 8)*.07 + ring*.055 + knots
    if boards:
        w = 128/boards
        f += b.rng.uniform(-.13, .13, boards)[(X//w).astype(int)]
        f -= .41*(abs(wrap(X+b.n(4, 10)*.23, w)) < .95)
        f -= .34*(np.hypot(abs(wrap(X, w))-4, wrap(Y-7, 64)) < 1.45)
    return ramp(colours, f+b.n()*.026-.15*(ring < -.91))


# Iron under a crust of burnt orange oxide, either solid or riveted.
def metal(seed, rusty):
    b = Brush(seed)
    f = .56+b.n(7)*.08 + b.n(43)*.06 + b.n()*.04
    if not rusty:
        p, q = abs(wrap(X, 64)), abs(wrap(Y, 32))
        bolt = np.hypot(p-5, q-5)
        f += .2*(bolt < 2) - .31*((bolt < 3) & (bolt >= 2))
        f -= .35*(np.minimum(p, q) < 1)
    rust = b.n(6)*.41+b.n(22)*.23+b.n()*.13
    return mix(ramp('282631 56616a 97a7a4', f),
               ramp('502f32 983d26 b36836 d89550', rust*.62+b.n(58)*.18),
               4*(rust+(.12 if rusty else -.65)))


# Lay the sleepers across a bed of shale chips before fitting the rails.
def ballast(tracks):
    b = Brush(7)
    c, gap, u, v = b.stone(22, 25, X+b.n(53)*.4, Y+b.n(58)*.4)
    f = .53+c*.57 - .26*(gap < .19) + b.n()*.065 + .1*(abs(u) > abs(v))
    a = ramp('322931 5c5048 907567 b09980 d6b58d', f)
    if tracks:
        rail = abs(wrap(X-32, 64))
        sleeper = abs(wrap(Y, 32))
        a = mix(a, wood(4).transpose(1, 0, 2), (sleeper < 7) & (abs(X-64) < 53))
        a = mix(a, metal(4, True), ((rail < 8) & (sleeper < 4)) | (rail < 4))
        a = mix(a, tone(np.array([151, 149, 137]), b.n(48, 5)*7), rail < 2)
    return a


# Keep the first sixteen indices stable for regions built against the first release.
def paintings():
    for i, suffix in enumerate(('', '_2', '_3')):
        yield tile('rock_brown'+suffix, rock(13+i))
    yield vein()
    for i, suffix in enumerate(('', '_2', '_3')):
        yield tile('brick_old'+suffix, brick(20+i))
    yield tile('brick_moss', brick(23, True))
    yield tile('timber', wood(51))
    yield tile('planks', wood(55, 6))
    b = Brush(6)
    r = np.hypot(X-64, Y-64)+b.n(9)*.71
    yield tile('log_end', ramp('573023 98603f c4935a e6c48a',
                                .51+.18*np.sin(r*1.63)+b.n()*.046-.28*(r > 58)))
    yield tile('gravel', ballast(False))
    yield tile('rail_floor', ballast(True))
    yield tile('iron_rust', metal(18, True))
    yield tile('iron_plate', metal(2, False))
    c, edge = b.blocks(3, 4, 1.3)
    yield tile('slate_floor', ramp('232331 454153 666878 868e99 b0b9bc',
                                    .54+c*.16-.34*(edge < 1.24)+b.n(12)*.08+b.n()*.04))
