"""Rime Vaults. Origins and contact times are relative to act_draw at 60 Hz."""
from math import cos, radians, sin
from puppet_b import pin, score
POSES, MOVES = {}, {}


# Shoulder origin. Fold the wings around the breast to sleep. The brow stays
# level over the wingbeat. A falcon's tuck, then show both claws on tick 28.
for phase, angle, span, tilt, feet, y, head in (
        ('rest', 59, .6, 5, 14, 1, -2), ('breathe', 53, .64, 7, 12, 0, -3),
        ('look', 47, .71, -8, 8, 0, -6), ('ear', 43, .73, 25, 12, -1, -7),
        ('rise', -56, 1., -4, 22, 1, -7), ('wide', -12, 1.04, -2, 15, -2, -5),
        ('beat', 41, .92, 4, 9, -4, -5), ('fold', 13, .79, 6, 21, 1, -6),
        ('tuck', -78, .78, 9, 27, -5, -1), ('take', -17, 1.1, 0, -37, 5, -3)):
    POSES['owl-'+phase] = [
        ('owl-wing', s*10, y-5, s*angle, s < 0, span, .72 if span < .74 else 1.)
        for s in (-1, 1)] + [('owl-body', 0, y, 0)] + [
        ('owl-claw', s*(8 if phase == 'take' else 6), y+14, s*feet, s < 0,
         1.2 if phase == 'take' else 1., 1.24 if phase == 'take' else 1.)
        for s in (-1, 1)] + [
        ('owl-shut' if phase in ('rest', 'breathe') else 'owl-head', 0, y+head, tilt)]
MOVES.update({
    'owl-sleeps': (True, [('owl-rest', 62, 'smooth'), ('owl-breathe', 53, 'smooth')]),
    'owl-looks': (True, [('owl-look', 42, 'hold'), ('owl-look', 11, 'snap'), ('owl-ear', 31, 'hold'),
                         ('owl-ear', 17, 'out')]),
    'owl-flies': (True, [('owl-rise', 6, 'in'), ('owl-wide', 5, 'out'), ('owl-beat', 9, 'in'), ('owl-fold', 10, 'out')]),
    'owl-dives': (False, [('owl-wide', 19, 'out'), ('owl-tuck', 4, 'hold'), ('owl-tuck', 5, 'in'),
                          ('owl-take', 12, 'hold'), ('owl-take', 14), ('owl-wide', 1)]),
})

# Foot origin. Stow the cook, arms and all, inside the drift. The pot comes
# up last. The long arm winds back overhead. Release at (30,-24), tick 24.
for phase, tall, head, tilt, far, near, span in (
        ('heap', .5, -4, 0, -6, -174, .33), ('peek', .61, -13, -15, -5, -170, .59),
        ('pop', 1.11, -39, 11, -35, -143, 1.), ('sit', 1., -29, 4, 12, 157, .92),
        ('wind', .88, -26, -14, -10, -148, 1.28), ('up', 1.04, -30, -4, 23, -108, 1.43),
        ('cast', .92, -28, 12, 22, -9, 1.1), ('miss', .81, -25, 18, 17, 12, 1.),
        ('recover', .93, -26, 9, 13, 86, .49)):
    hidden = phase in ('heap', 'peek')
    POSES['drift-'+phase] = [
        ('drift-arm', 5 if hidden else 13, -18*tall, far, False, min(span, 1.), min(span, 1.)),
        ('drift-arm', 7 if phase in ('cast', 'miss') else -4 if hidden else -11, -21*tall, near, False, span, min(span, 1.)),
        ('drift-head', 1, head, tilt, False, span if hidden else 1., .35 if hidden else 1.),
        ('drift-heap' if hidden else 'drift-body', 0, 0, 0, False, 1.15-.15*tall, tall)]
score(MOVES, 'drift', {
    'sleeps*': 'heap/60', 'rises': 'heap/17 peek/9/out pop/15 sit/4',
    'throws': 'sit/17/out wind/4/in up/3/even cast/7/out miss/9/even recover/8/out sit/2',
    'sinks': 'sit/13/in peek/15/out heap/1',
})

# Runner origin. Lift the prow twice to gather speed, drive it level, then
# let the heavy horn nod down independently when the sledge hits the wall.
for phase, body, horn, tall, wide in (
        ('slide', 0, 0, 1, 1), ('hop', -4, 6, 1.06, .98), ('dig', 3, 21, .84, .99),
        ('rear', -17, -26, 1.08, .93), ('go', 1, 11, .83, 1.14),
        ('hit', -7, 35, 1.1, .84), ('nod', 0, 39, .76, 1.)):
    # Pivot about whichever end of the runner is on the ice.
    bed = -max(pin((0, 0), body, x*wide, 2*tall)[1] for x in (-16, 15))
    POSES['ram-'+phase] = [('ram-body', 0, bed, body, False, wide, tall),
                           ('ram-horn', *pin((0, bed), body, 17*wide, -21*tall), horn)]
score(MOVES, 'ram', {
    'slides*': 'slide/17/smooth hop/19/smooth',
    'charges': 'slide/8 dig/12 rear/4/hold rear/6/in go/12',
    'stunned*': 'hit/12/out nod/23/smooth dig/15/in',
})

# Spine origin 25 above ground. Long double suspension, the jaw hangs on the
# back of the muzzle. The howl curls the tail and tips the teeth at the sky.
for phase, y, pitch, face, gape, tail, legs in (
        ('stand', 0, 0, 0, 1, 24, (-13, -18, 13, 5)),
        ('pant', 1, 1, 5, 17, 4, (-13, -18, 13, 5)),
        ('reach', -4, -3, 4, 10, 2, (42, -31, 57, -54)),
        ('plant', 0, 6, -3, 16, 15, (26, 7, -4, -18)),
        ('pass', -3, 2, -10, 20, -16, (-33, 29, -47, 44)),
        ('drive', 1, -7, -9, 12, -11, (-8, 24, 15, 8)),
        ('low', 5, 12, -14, 13, 46, (13, -45, 42, -63)),
        ('spring', -4, -18, -21, 33, -14, (41, -72, 70, -54)),
        ('coil', 3, -12, -33, 47, 27, (36, -29, 15, -48)),
        ('bite', 1, 9, 3, 0, 2, (38, -27, 31, -8)),
        ('sing', -1, -14, -62, 32, 55, (-19, -18, 21, 4)),
        ('cry', -2, -12, -56, 42, 60, (-19, -18, 21, 4))):
    neck = pin((0, y), pitch, 18, -1)
    # The feet plant at y25 in the weight-bearing poses.
    limbs = []
    for x, a in zip((-11, 14, -13, 16), legs):
        sx, sy = pin((0, y), pitch, x, 5)
        plant = phase in ('stand', 'pant', 'drive', 'plant', 'sing', 'cry', 'bite')
        toe = max(pin((0, 0), a, edge, 0)[1] for edge in (-2, 4))
        length = max(.66, (25-sy-toe)/pin((0, 0), a, 0, 20)[1])
        limbs.append(('hound-leg', sx, sy, a, False, .94, min(1.24 if plant else 1., length)))
    POSES['hound-'+phase] = [
        ('hound-tail', *pin((0, y), pitch, -16, 2), tail, True), *limbs[:2],
        ('hound-body', 0, y, pitch), *limbs[2:],
        ('hound-jaw', *pin(neck, face, 9, 5), face+gape), ('hound-head', *neck, face)]
score(MOVES, 'hound', {
    'stands*': 'stand/24/smooth pant/17/smooth',
    'runs*': 'reach/6 plant/6 pass/5 drive/5',
    'leaps': 'stand/17 low/5/hold low/6/in spring/10 reach/7 plant/9 stand/1',
    'bites': 'stand/17/out coil/5/hold coil/5/in bite/10/hold bite/15 pant/2',
    'howls': 'stand/12 low/12/out sing/8 cry/9 sing/10 cry/19 pant/1',
})


# Tam's origin is 75 above the floor. The shoulders swing with the trunk,
# forearms trail and the mitts close on the way up. The arms have to take
# the weight before he can push himself up. His left and right here are ours.
# On the frozen sit put ice-a at (-47,-10) and (43,-14), ice-b at (0,9)
# and ice-c at (0,-68). Remove the crown before the head comes up.
# The sweep crosses y75 at ticks 37..44. Release his throw on 43.
# A small fire at (0,60) sits between the mittens during tam-warms.
def tam(phase, hips, coat, head, left, right=None, legs=8, fist=False, lean=0):
    """Bend both arms from the shoulder, bringing the mittens over the knees."""
    origin = (lean, hips)
    pose = []
    for s in (-1, 1):
        # As he sits, the heel rolls to the floor in place of the sole.
        t = radians(legs)
        height = (81-hips-15*sin(t))/(75*cos(t)) if legs < 70 else 1.
        sole = 75-15*sin(t)-72*cos(t)*height-3
        pose.append(('tam-leg', lean+s*27, sole, -s*legs, s < 0, 1., height))
    pose.append(('tam-body', *origin, coat))
    arms = []
    for s, angles in ((-1, left), (1, right or left)):
        upper, fore, hand = angles
        shoulder = pin(origin, coat, s*46, -71)
        # Foreshorten both sleeves when he leans on his hands. Interpolating
        # long straight links through a half turn would put them below ground.
        reach = 51*sin(radians(upper)) + 57*sin(radians(fore))
        v, u = sin(radians(hand)), cos(radians(hand))
        glove = 12 + (23 if fist else 27)*max(0, v) + (5 if fist else 1)*abs(u) + (1 if fist else 3)*u
        # His thumb is the low point of the upturned open glove.
        if not fist:
            glove = max(glove, 14*v-15*u+6)
        scale = min(1., (75-shoulder[1]-max(17, glove))/reach) if reach > 12 else 1.
        if phase in ('high', 'throw', 'fall'):
            scale = .74
        elbow = pin(shoulder, s*upper, s*51*scale)
        wrist = pin(elbow, s*fore, s*57*scale)
        arms.extend([('tam-upper', *shoulder, s*upper, s < 0, scale),
                     ('tam-fore', *elbow, s*fore, s < 0, scale),
                     ('tam-fist' if fist else 'tam-hand', *wrist, s*hand, s < 0)])
    face = {'doze': 'tam-sleeps', 'thaw': 'tam-sleeps', 'blink': 'tam-blink'}.get(phase, 'tam-head')
    pose += arms[:3] + [arms[3], (face, *pin(origin, coat, 6, -84), head), *arms[4:]]
    POSES['tam-'+phase] = pose


for rest in ('sit', 'blink'):
    tam(rest, 52, -4, 14, (61, 138, 164), (68, 142, 166), 80)
tam('stir', 50, -7, -12, (58, 112, 126), (63, 134, 171), 78)
tam('plant', 45, 1, 6, (46, 101, 95), (53, 110, 98), 74)
tam('brace', 41, 6, 17, (37, 89, 55), (51, 100, 55), 70)
tam('push', 21, 11, 24, (46, 79, 79), (60, 99, 71), 48)
tam('stand', 4, 0, 0, (62, 93, 91), (72, 67, 51))
tam('breath', 6, 1, 4, (65, 95, 99), (69, 71, 58))
tam('lift', 1, -3, -7, (32, -59, -76), (28, -60, -70), 14, True)
tam('high', -1, 0, -9, (-14, -82, -95), legs=16, fist=True)
tam('fall', 9, 1, 0, (23, -7, 20), legs=26, fist=True)
tam('land', 24, 0, 23, (48, 72, 80), legs=46, fist=True)
tam('settle', 27, 0, 26, (45, 70, 79), legs=49, fist=True)
tam('wind', 21, -13, -10, (50, 88, 106), (42, 158, 153), 46, lean=-12)
tam('low', 30, 3, 13, (45, 72, 80), (74, 122, 122), 53)
tam('skim', 29, 6, 16, (54, 68, 65), (76, 77, 84), 51, lean=7)
tam('sweep', 27, 9, 18, (64, 65, 52), (78, 34, 39), 48, lean=13)
tam('after', 19, 13, 11, (69, 110, 95), (52, -7, 1), 42, lean=16)
tam('draw', 10, -9, -6, (49, 137, 155), (80, 192, 205), 22, True)
tam('throw', 3, -4, -12, (64, 127, 147), (-23, -111, -122), 14, True)
tam('fling', 13, 11, 9, (60, 106, 131), (22, -22, -19), 31, lean=10)
tam('hurt', 12, -11, -19, (48, 119, 133), (44, 156, 201), 31, True, -8)
tam('kneel', 44, 4, 16, (48, 148, 165), (49, 142, 139), 74)
tam('warm', 45, 5, 13, (31, 142, 127), (35, 148, 134), 74)
tam('near', 45, 4, 17, (42, 145, 129), (38, 152, 141), 74)
tam('thaw', 49, 2, 11, (65, 149, 162), (62, 146, 149), 78)
tam('doze', 52, 1, 20, (65, 139, 161), (64, 142, 164), 80)
score(MOVES, 'tam', {
    'sits*': 'sit/147/hold blink/5/hold',
    'wakes': 'sit/22 stir/10 plant/9/even brace/17/in push/22/out stand/9',
    'stands*': 'stand/46/smooth breath/51/smooth',
    'slams': 'stand/17/out lift/11 high/4/hold high/5/in fall/3/even land/4/out settle/15/hold settle/25 stand/1',
    'sweeps': 'stand/23/out wind/7/hold wind/7/in low/4/even skim/3/even sweep/9/out after/23 stand/1',
    'throws': 'stand/16 draw/15/out throw/5/hold throw/7/in fling/10/out after/23 stand/1',
    'hurt': 'stand/7/out hurt/10/hold hurt/22 stand/1',
    'kneels': 'stand/19/in push/21/out brace/8/in plant/8/out kneel/1',
    'warms*': 'warm/45/smooth near/39/smooth',
    'sleeps': 'near/41 thaw/49 doze/35',
})
