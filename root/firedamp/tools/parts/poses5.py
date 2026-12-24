"""Slag Foundry. Movements of machines fitted with a little too much dignity."""
from puppet_b import pin, score

POSES, MOVES = {}, {}

# Kettle foot line at zero. Cup feet high-step, setting the loose lid off its
# seat. It lifts clear after the last rattle at 31 ticks and tips at 27.
for p, body, rise, legs, lid, gap in (
        ('left', 6, 0, (-11, 4), -12, 1), ('pass', 1, -2, (14, -13), 6, 2),
        ('right', -4, 0, (30, -35), 7, 0), ('step', 2, -2, (10, -6), -8, 1),
        ('rest', 0, 0, (1, -3), 0, 0), ('rack', -4, 0, (-8, 4), -17, 2),
        ('clack', 3, 1, (2, 7), 16, 3), ('steam', -6, 1, (-14, 19), 23, 10),
        ('back', -16, 1, (-17, 12), -13, 0), ('tip', 51, -2, (-18, 21), 62, 1)):
    base = (0, rise-12)
    POSES['kettle-'+p] = [
        ('kettle-leg', x, base[1]-1, angle, False, 1., .66 if (p, x) in (('pass', 6), ('step', -5)) else 1.)
        for x, angle in zip((-5, 6), legs)] + [
        ('kettle-body', *base, body), ('kettle-lid', *pin(base, body, 0, -24-gap), lid)]
score(MOVES, 'kettle', {
    'walks*': 'left/6 pass/6 right/6 step/6',
    'boils': 'rest/10 rack/5 clack/4 rack/4 clack/4 rack/4 steam/16/hold steam/7/in rest/5',
    'tips': 'rest/17 back/5/hold back/5/in tip/17/hold tip/13 rest/1',
})

# Warden's tyre touches y0. His bent elbows and heavy claw pads lag behind
# the boiler. The wheel travels one revolution per 48 ticks of rolling.
def usher(key, tilt, face, turn, far, near):
    """Hang both pincers on the ends of their telescoping pistons."""
    hip = (0, -19)
    arms = []
    for x, (angle, hand, span, gap) in zip((14, -12), (far, near)):
        shoulder = pin(hip, tilt, x, -32)
        arms.append([('warden-arm', *shoulder, angle, False, span),
                     ('warden-hand', *pin(shoulder, angle, 29*span), hand, False, 1., gap)])
    POSES['warden-'+key] = [
        *arms[0], ('warden-wheel', 0, -12, turn), ('warden-body', *hip, tilt),
        ('warden-head', *pin(hip, tilt, 1, -42), face), *arms[1]]


for i in range(4):
    usher('roll'+str(i), 5-i%2*3, 2+i%2*6, i*90,
          (47+i%2*5, 52, .87, .9), (103-i%2*6, 72, .86, .9))
usher('wait', 0, 0, 0, (54, 47, .87, .9), (100, 83, .83, .88))
usher('look', -7, -23, -18, (49, 32, .88, .91), (91, 66, .9, .8))
usher('lean', 12, 18, 18, (64, 52, .84, .9), (111, 65, .87, .77))
usher('ask', -9, -14, -23, (5, -14, .72, 1.15), (59, 26, .94, 1.15))
usher('catch', 15, 13, 44, (11, -9, 1.31, .62), (28, -5, 1.47, .66))
usher('carry', -6, 11, 0, (11, -11, .87, .63), (41, -39, 1.12, .66))
usher('heft', -9, 6, 0, (2, -15, .86, .63), (32, -45, 1.12, .65))
usher('hail', 1, -9, 0, (-53, -100, 1., 1.), (89, 67, .91, .83))
usher('wave', 4, -6, 0, (-37, -50, 1., 1.13), (94, 73, .91, .86))
score(MOVES, 'warden', {
    'rolls*': 'roll0/12 roll1/12 roll2/12 roll3/12',
    'looks*': 'wait/27 look/17/hold look/26/smooth lean/24/hold lean/18/smooth',
    'grabs': 'wait/17/out ask/6/hold ask/5/in catch/8/hold catch/14 carry/2',
    'carries*': 'carry/22/smooth heft/17/smooth',
    'waves': 'wait/23/out hail/11 wave/14 hail/10 wave/14 hail/16 wait/2',
})

# Press at floor level. Open the stance and pull the piston up into the frame
# before it falls at tick 30. The backwards lurch exposes the vent on its back.
for p, y, tilt, ram, feet, shake in (
        ('left', -22, -4, -24, (13, -22), 0), ('up', -24, 0, -26, (0, 0), 0),
        ('right', -22, 4, -24, (-22, 13), 0), ('down', -20, 0, -23, (0, 0), 0),
        ('wait', -22, 0, -22, (-2, 3), 0), ('aim', -24, -4, -32, (12, -12), 0),
        ('cock', -25, 0, -37, (19, -19), -1), ('slam', -19, 0, -18, (24, -24), 0),
        ('stuck', -21, 0, -16, (14, -14), 0), ('tug', -23, -5, -14, (18, -18), -3)):
    POSES['press-'+p] = [
        ('press-leg', x, y-1, a, False, 1., (-y+1)/24-.015)
        for x, a in zip((-21, 21), feet)] + [
        ('press-ram', 0, y+ram, 0), ('press-body', shake, y, tilt),
        ('press-vent', *pin((shake, y), tilt, -25, -17), tilt)]
score(MOVES, 'press', {
    'walks*': 'left/10 up/9 right/10 down/9', 'aims': 'wait/20 aim/11 cock/5',
    'slams': 'aim/18 cock/5/hold cock/7/in slam/11/hold slam/9 stuck/1',
    'stuck*': 'stuck/16/in tug/4/out stuck/21/hold',
})

# Hanging bell at the suspension point. Twitch up, drop 80, squash, rebound.
for p, y, angle, height in (
        ('a', 0, -7, 1.), ('b', 0, 7, 1.), ('ready', -8, 0, .93),
        ('floor', 80, 0, 1.), ('clang', 85, 0, .88), ('ring', 78, -4, 1.02)):
    POSES['snuff-'+p] = [('snuffer', 0, y, angle, False, 1./height, height)]
score(MOVES, 'snuff', {'hangs*': 'a/45/smooth b/45/smooth',
                       'drops': 'a/20 ready/4/hold ready/12/in floor/3 clang/5 ring/7 floor/3'})

# Ladle at bail height. Draw back before pouring from the right lip, then
# carry the swing just a little beyond the vertical on the way back.
for p, a in (('up', 0), ('back', -19), ('tip', 67), ('pour', 83), ('rock', -11)):
    POSES['ladle-'+p] = [('ladle', 0, 0, a)]
score(MOVES, 'ladle', {'tips': 'up/19 back/5/hold back/11/in tip/18/out pour/13/hold pour/20 rock/11 up/1'})


# Body origin at the base. The firebox is [-30,30) by [-74,-22), centre
# (0,-48). Shoulder pins are (+/-65,-93), nominal bone lengths 59 and 64.
# The hammer is on the viewer's left. A closed jaw is followed by the two
# lamps so the grate can drop independently when the helmet looks down.
def fore(key, head, jaw, hammer, claw, turn, door=1., eyes=1., drop=0):
    """Drive both hands from the flywheels. Sleeve lengths are foreshortened
    as the machine points out of the picture, towards the viewer.
    """
    limbs = []
    for s, arm in ((-1, hammer), (1, claw)):
        a, b, c, span, *opening = arm
        pivot = (65*s, -93+drop)
        elbow = pin(pivot, a*s, s*59*span)
        wrist = pin(elbow, b*s, s*64*span)
        limbs.extend([('fore-upper', *pivot, a*s, s < 0, span),
                      ('fore-lower', *elbow, b*s, s < 0, span),
                      ('fore-joint', *pivot, turn*s, s < 0)])
        if s < 0:
            limbs.append(('fore-hammer', *wrist, -c, True))
        else:
            limbs.extend([('fore-claw-a', *wrist, c-opening[0]), ('fore-claw-b', *wrist, c+opening[0])])
    neck = (head*.29, -124+drop)
    POSES['fore-'+key] = [
        ('fore-torso', 0, drop, 0), ('fore-door', -30, -48+drop, 0, door < 0, abs(door)),
        *limbs, ('fore-head', *neck, head),
        ('fore-hot' if key in ('fever', 'boil') else 'fore-jaw', *pin(neck, head, 0, -17+jaw), head),
        *[('fore-lamp', *pin(neck, head, x, -27), head, False, eyes, eyes) for x in (-17, 16)]]


# The strokes of the hammer take it past the shoulder before it drops.
# Keeping that intermediate key prevents the forearm collapsing into the elbow.
idle = (-21, 115, 107, .58)
hook = (6, 105, 71, .52, 9)
fore('wait', 0, 0, idle, hook, 0)
fore('steam', 3, 3, (-16, 113, 106, .53), (4, 108, 70, .53, 5), 14, eyes=.91, drop=2)
fore('count', -9, 1, (-19, 114, 110, .56), (3, 118, 56, .62, 18), -35)
fore('point', 9, 6, idle, (35, -54, -12, .69, 1), 34, eyes=1.06)
fore('raise', -6, 1, (-64, 62, 78, .72), hook, -53)
fore('high', -11, 5, (-82, -37, -5, .74), (16, 117, 81, .57, 19), -99, eyes=1.16)
fore('fall', -1, 0, (-55, 35, 44, .71), hook, -43)
fore('land', 7, 4, (-40, 86, 90, 1.08), (0, 121, 70, .54, 12), 17, eyes=1.12)
fore('shock', 12, 7, (-43, 87, 88, 1.), (4, 98, 70, .56, 8), 29, drop=4)
fore('reach', 14, 2, idle, (11, -4, 5, .95, 18), 60)
fore('grip', 12, 4, idle, (16, 2, 5, .96, 0), 73)
fore('snatch', 4, 3, idle, (12, 56, 23, .64, 1), 46)
fore('edge', -4, 3, (-22, 108, 106, .6), hook, -13, .17)
fore('ajar', -8, 8, (-24, 90, 91, .6), (-3, 101, 65, .56, 16), -30, -.82, 1.16)
fore('hurt', -15, 12, (-26, 94, 89, .58), (27, 27, 41, .57, 21), -54, -.8, .67, 6)
fore('fever', 14, 11, (-28, 106, 86, .57), (-19, 72, 38, .79, 19), 28, -.72, 1.57, 6)
fore('boil', -11, 3, (-42, 71, 41, .76), (7, 96, 66, .54, 3), 52, -.88, 1.29, 0)
fore('spent', 7, 7, idle, hook, 17, -.61, .7, 7)
fore('stop', 17, 11, (-32, 107, 91, .56), (-14, 108, 102, .53, 3), 3, -.5, .18, 9)
score(MOVES, 'fore', {
    'waits*': 'wait/33/smooth steam/39/smooth',
    'points': 'wait/18 count/9/out point/26/hold point/20 wait/1',
    'hammers': 'wait/14/out raise/16/out high/5/hold high/6/in fall/3/even land/4/out shock/14/hold shock/15 land/19 wait/1',
    'grabs': 'wait/20 count/4/hold count/6/in reach/5/in grip/9/hold grip/12/out snatch/19 wait/1',
    'opens': 'wait/15/in edge/13/out ajar/16',
    'hurt': 'ajar/6/out hurt/7/hold hurt/13 ajar/1',
    'burns*': 'ajar/12/in fever/7/out boil/8/in fever/11/out',
    'stops': 'boil/15 spent/11/in stop/36',
})
