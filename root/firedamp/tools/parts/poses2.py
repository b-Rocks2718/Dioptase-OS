"""Rootwell. Screen-space pivots with movement timed in sixtieths of a second."""
from math import sin, cos, radians
from joints_a import pin, pair

POSES, MOVES = {}, {}


# Dust moths flutter with a slow closing upstroke. Feeding tips the head
# against the flower while the abdomen and wing tips follow it.
def moth(name, arc, breadth, y, length=1):
    """Fold the wings on the shoulder line behind the thorax."""
    POSES['moth-'+name] = pair('moth-wing', 3, y, arc, breadth) + [
        ('moth-body', 0, y, 0, False, 1, length)]


moth('wide', -12, 1, 0)
moth('clap', -31, .30, 2)
moth('push', 14, .82, -1)
moth('fold', 29, .33, 0)
moth('rest', 24, .45, 0, 1.04)
moth('sip', -3, .61, -4, .91)
moth('search', 10, .93, 1, 1.1)
MOVES.update({
    'moth-flies': (True, [('moth-wide', 6, 'smooth'), ('moth-clap', 3, 'in'), ('moth-push', 4, 'out')]),
    'moth-sits': (True, [('moth-fold', 35, 'smooth'), ('moth-rest', 39, 'smooth')]),
    'moth-feeds': (True, [('moth-search', 17, 'smooth'), ('moth-sip', 7), ('moth-clap', 5),
                          ('moth-sip', 8), ('moth-rest', 23, 'smooth')])})


# The live chain draws the body at eight-pixel intervals. Call grub-spits
# only at the head. Its mouth compresses for 21 ticks, then darts out.
for name, phase, lift in [('rest', 0, 0), ('hunch', 2, 3), ('haul', 4, 2), ('rear', 5, 12)]:
    row = []
    for j in range(6, -1, -1):
        part = 'grub-head' if not j else 'grub-tail' if j == 6 else 'grub-link'
        row.append((part, -8*j, round(2*sin(phase+j)-lift*max(0, 1-j/3)), -lift if not j else 0))
    POSES['grub-'+name] = row
POSES['grub-nose'] = [('grub-head', 0, 0, 0)]
POSES['grub-draw'] = [('grub-head', -3, -1, -16, False, .78, 1.23)]
POSES['grub-spit'] = [('grub-head', 3, 0, -4, False, 1.3, .80)]
MOVES['grub-spits'] = (False, [('grub-nose', 21, 'out'), ('grub-draw', 4, 'snap'),
                              ('grub-spit', 13), ('grub-nose', 1)])


# The snapper bends from its bulb to its hinge. Opening curls the stalk back,
# then the whole curve straightens as the jaws interlock. The root stays fixed.
def snap(name, lean, bow, turn, gape, length=1):
    """Bend each segment along the tangent and let both lips share one pivot."""
    row, x, y = [], 0, -7
    for k in range(9):
        t = lean+bow*(k-4)/4
        row.append(('snap-stalk', x, y, t))
        x, y = round(x+6*length*sin(radians(t))), round(y-6*length*cos(radians(t)))
    POSES['snap-'+name] = row+[('snap-root', 0, 0, 0),
                               ('snap-lower', x, y, turn+gape*.51),
                               ('snap-upper', x, y, turn-gape*.49)]


snap('sleep', -8, 18, 19, -3, .89)
snap('nod', 7, 27, 4, 9, 1)
snap('scent', -4, 34, -11, 21)
snap('pull', -22, 18, -18, 52)
snap('gape', -14, 36, 0, 71, 1.03)
snap('aim', 6, 42, 14, 75, 1.05)
snap('hit', 52, 17, 18, -8, 1.14)
snap('catch', 47, 13, 22, -6)
snap('sag', 28, 8, 36, -4, .92)
MOVES.update({
    'snap-waits': (True, [('snap-sleep', 45, 'smooth'), ('snap-nod', 24, 'smooth'), ('snap-scent', 40, 'smooth')]),
    'snap-opens': (False, [('snap-nod', 15), ('snap-pull', 12, 'out'), ('snap-gape', 1)]),
    'snap-bites': (False, [('snap-gape', 19, 'out'), ('snap-aim', 3, 'hold'), ('snap-aim', 5, 'in'),
                           ('snap-hit', 6, 'snap'), ('snap-catch', 12), ('snap-sag', 25), ('snap-nod', 1)])})


# Feet rake backwards in opposing tripods. The warm belly is on the far
# side of the shell until the beetle rolls. The snout braces for the flip.
def bug(name, turn, y, pitch, gait, bob=0):
    """Carry the joints around the shell as a unit, even while upside down."""
    body = ('weevil-shell', 0, y, turn)
    far, near = [], []
    for j, x in enumerate((-13, 0, 12)):
        for side, row in ((-1, far), (1, near)):
            phase = gait*side*(-1 if j == 1 else 1)
            t = turn+116-j*48+phase
            u, v = pin(body, x, 1 if side > 0 else -2)
            wide, tall = (1.02, 1.08) if side>0 else (.90, .96)
            # On the ground the last claw sits 15 across and 4 below its pin.
            # Shorten a planted leg when the weight of the shell comes down.
            if turn < 90 and sin(radians(t)) > .4:
                reach = (-v-4*tall*cos(radians(t)))/(15*sin(radians(t)))
                wide = min(wide, max(.60, reach))
            row.append(('weevil-leg', u, v, t, False, wide, tall))
    roll = max(0, -cos(radians(turn)))
    belly = ('weevil-belly', *pin(body, 0, round(4*roll)-2), turn, False, 1, .54+.65*roll+bob)
    POSES['weevil-'+name] = far+[belly, body, ('weevil-head', *pin(body, 18, -6), turn+pitch)]+near


bug('step', 0, -15, -3, -20)
bug('pass', 1, -14, 7, 0)
bug('stride', -1, -15, 3, 20)
bug('brace', 7, -13, 24, 9)
bug('rush', 4, -14, -12, 23)
bug('drive', 2, -14, -19, -23)
bug('back', 183, -26, 6, -34, .15)
bug('kick', 174, -26, 34, 31, .33)
bug('rock', 210, -29, 22, 43)
bug('tip', 246, -27, 35, -31)
bug('flip', 305, -33, 17, 14)
MOVES.update({
    'weevil-walks': (True, [('weevil-step', 6), ('weevil-pass', 5), ('weevil-stride', 6), ('weevil-pass', 5)]),
    'weevil-charges': (False, [('weevil-pass', 18, 'out'), ('weevil-brace', 4, 'hold'), ('weevil-brace', 4, 'in'),
                               ('weevil-rush', 5), ('weevil-drive', 5), ('weevil-rush', 5),
                               ('weevil-drive', 5), ('weevil-rush', 1)]),
    'weevil-lies': (True, [('weevil-back', 9, 'smooth'), ('weevil-kick', 7, 'smooth')]),
    'weevil-turns': (False, [('weevil-back', 7), ('weevil-kick', 11, 'in'), ('weevil-rock', 5),
                             ('weevil-tip', 5), ('weevil-flip', 6, 'in'), ('weevil-brace', 8, 'snap'),
                             ('weevil-pass', 1)])})


# The porter's broad cap lags behind each short step, then he sneezes.
# Compression exposes the gills, a short upward kick releases the cloud.
def puff(name, pitch, lean, tall, width, step, lift=0):
    """Keep the cap resting on the top of the stalk as the stalk compresses."""
    stem = ('puff-stem', 0, -5, pitch, False, 1/tall**.5, tall)
    POSES['puff-'+name] = [('puff-foot', 5+step, -5+min(0, lift), -step*2),
                          ('puff-foot', -4-step, -5-max(0, lift), step*2),
                          stem, ('puff-cap', *pin(stem, 0, -20), lean, False, width, 1/width)]


puff('step', 9, -8, .96, 1, 3)
puff('pass', -1, 8, 1.04, .98, 0, 4)
puff('stride', -8, 10, .94, 1.04, -4)
puff('drag', 2, -9, 1.03, 1, -1, -3)
puff('yawn', -8, -16, 1.09, .92, 0)
puff('bun', 6, 3, .62, 1.22, 1)
puff('spore', -2, -7, 1.20, .91, 2)
puff('nod', 13, 17, .78, 1.07, 1)
puff('sleep', 10, 13, .70, 1.12, 1)
MOVES.update({
    'puff-walks': (True, [('puff-step', 8), ('puff-pass', 10), ('puff-stride', 8), ('puff-drag', 10)]),
    'puff-puffs': (False, [('puff-step', 12), ('puff-yawn', 13), ('puff-bun', 6, 'hold'), ('puff-bun', 4, 'snap'),
                           ('puff-spore', 10, 'out'), ('puff-nod', 12), ('puff-step', 1)]),
    'puff-sleeps': (True, [('puff-sleep', 52, 'smooth'), ('puff-nod', 56, 'smooth')])})

# The anchoring thread stays taut as the pupa shifts below it.
for name, angle, length in [('still', 0, 1), ('curl', 9, .93), ('stretch', -11, 1.04), ('split', 4, 1.1)]:
    POSES['cocoon-'+name] = [('cocoon', 0, 0, angle, False, 1/length, length)]

# The Mother sails on broad forewings. Hindwings keep opening as the front
# pair folds. Her head and combs trail her shoulders and her feet clutch air.
# The gust follows 31 ticks of drawing in. Rage and fall use charred wings.
def mother(name, lift, arc, reach, trail, span, tilt, neck, comb, feet, burnt=False):
    """Articulate the combs about the moving head and foreshorten each fan."""
    body = ('mother-body', 0, lift, tilt)
    head = ('mother-head', *pin(body, 0, -18), neck)
    row = pair('mother-hind', 13, lift+17, trail, span, .89+.11*span)
    wing = 'mother-burnt' if burnt else 'mother-wing'
    row += pair(wing, 14, lift, arc, reach, .84+.16*reach)
    for y, turn in ((18, 50+feet), (3, 15+feet), (-11, -32-feet)):
        row += pair('mother-leg', 14, lift+y, turn)
    for s in (-1, 1):
        row.append(('mother-feel', *pin(head, s*10, -24), neck+s*comb, s < 0))
    POSES['mother-'+name] = row+[body, head]


mother('wide', 0, -7, 1, 7, 1, 0, 0, 0, 0)
mother('float', -6, 6, .81, -8, 1, -3, 2, 10, 12)
mother('fold', 0, 21, .37, 7, .66, 2, -3, -18, 22)
mother('open', 7, -17, .76, 19, .66, 4, -1, -13, 14)
mother('rest', 6, 28, .31, 12, .43, 1, -4, 19, 16)
mother('probe', -1, 18, .50, 3, .51, -3, 12, 6, 8)
mother('drink', -8, 26, .38, 6, .60, 3, 4, -5, 2)
mother('draw', 9, -11, .58, -6, .93, 0, 1, -19, 17)
mother('peak', 5, -29, .99, -18, 1.05, 0, 0, -20, -13)
mother('blast', -9, 25, 1.07, -12, .88, 0, 0, 28, -17)
mother('sweep', -3, 38, .54, 18, .76, -3, 5, 16, 12)
mother('burn', 2, -11, 1.02, 3, 1.02, -4, 5, -8, -4, True)
mother('flinch', -8, 19, .55, -10, .79, 9, -9, 22, 13, True)
mother('flare', 5, -23, .91, 12, .70, -5, 4, -15, -13, True)
mother('drop', 1, -27, .59, -19, .95, -9, 12, -26, 16, True)
mother('catch', 10, -7, .92, 16, .76, 7, -12, 22, -18, True)
mother('spent', 13, 27, .45, 9, .50, -7, 21, 37, 24, True)
MOVES.update({
    'mother-flies': (True, [('mother-wide', 8, 'out'), ('mother-float', 10, 'smooth'),
                            ('mother-fold', 16, 'smooth'), ('mother-open', 8, 'in')]),
    'mother-feeds': (True, [('mother-rest', 24, 'smooth'), ('mother-probe', 13, 'in'),
                            ('mother-drink', 29, 'out'), ('mother-probe', 18, 'smooth')]),
    'mother-gusts': (False, [('mother-wide', 11, 'out'), ('mother-draw', 16),
                             ('mother-peak', 4, 'hold'), ('mother-peak', 6, 'in'),
                             ('mother-blast', 9, 'out'), ('mother-sweep', 23), ('mother-wide', 1)]),
    'mother-rages': (True, [('mother-burn', 6, 'out'), ('mother-flinch', 12, 'smooth'),
                            ('mother-flare', 5, 'in')]),
    'mother-falls': (False, [('mother-burn', 15, 'out'), ('mother-drop', 23, 'in'),
                             ('mother-catch', 24, 'out'), ('mother-spent', 1)])})
