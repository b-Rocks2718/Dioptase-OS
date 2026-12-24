"""Drowned Cistern. Relative joints in screen pixels, durations in 60 Hz ticks."""
from math import sin, cos, radians
from joints_a import pin

POSES, MOVES = {}, {}


# Leaper. A short beat of the tail runs into the body. The white eye rises
# and holds before a stroke that closes the mouth at tick 27.
def leaper(name, x, y, tilt, kick, gape, width=1):
    """Place the tail in reverse with the split fin trailing behind the blade."""
    body = ('leaper-body', x, y, tilt, False, width, 1)
    POSES['leaper-'+name] = [('leaper-tail', *pin(body, -14, 1), kick, True),
                            ('leaper-jaw', *pin(body, 4, 2), tilt+gape), body]


leaper('glide', 0, 0, 0, 4, -2)
leaper('rise', 0, -1, -8, 22, 6)
leaper('pass', 1, 0, 1, -4, 2)
leaper('flick', -1, 1, 7, -25, -4)
leaper('cock', -3, 2, -21, 34, 29, .91)
leaper('gape', -5, -1, -26, 35, 59, 1)
leaper('hit', 6, -1, 5, 0, -5, 1.13)
leaper('pull', 3, 2, 11, -18, -3)
MOVES.update({
    'leaper-swims': (True, [('leaper-glide', 6), ('leaper-rise', 7), ('leaper-pass', 5), ('leaper-flick', 7)]),
    'leaper-bites': (False, [('leaper-glide', 11, 'out'), ('leaper-cock', 10), ('leaper-gape', 2, 'hold'),
                             ('leaper-gape', 4, 'in'), ('leaper-hit', 6, 'out'), ('leaper-pull', 12), ('leaper-glide', 1)])})


# Jelly. Water fills the bell slowly, followed by one sharp squeeze.
# The hanging arms continue down as the bell starts upwards.
def jelly(name, y, width, height, curl, length, trail):
    """Let the frill fan out under the open bell and stream after it closes."""
    POSES['jelly-'+name] = [('jelly-frill', 0, y+trail, curl, False, width, length),
                           ('jelly-bell', 0, y, -curl*.25, False, width, height)]


jelly('rest', 0, 1, 1, 5, 1, 0)
jelly('full', 3, 1.21, .79, -7, .98, -2)
jelly('push', 0, .79, 1.26, -12, 1.24, 0)
jelly('rise', -4, .88, 1.1, 4, 1.39, 1)
jelly('drift', -2, 1.05, .96, 14, 1.04, 1)
MOVES['jelly-swims'] = (True, [('jelly-rest', 14, 'smooth'), ('jelly-full', 6, 'in'),
                              ('jelly-push', 10, 'out'), ('jelly-rise', 13), ('jelly-drift', 18, 'smooth')])


# Pot crab. Alternating pairs of feet scuttle under the rim. The eyes
# disappear before the claws do. A dip of the pot throws the pincer out.
def crab(name, y, turn, step, reach, arm, look, hide=0):
    """Retract everything behind the pot without changing the drawing order."""
    row = []
    for side in (-1, 1):
        for j in range(3):
            angle = 8+j*21+step*(1 if j%2 else -1)*side
            wide, tall = 1-.76*hide, 1-.60*hide
            # The hind pair holds the pot off the floor as it tips. Keep
            # the more horizontal reaching feet free to rise and scuttle.
            if j == 2 and not hide:
                reach = (-y-5*cos(radians(angle)))/(15*sin(radians(angle)))
                wide = max(.68, min(1.22, reach))
            row.append(('crab-leg', side*(10-j*3), y, side*angle, side < 0, wide, tall))
    row += [('crab-claw', -12+round(10*hide), y, -15+turn, True, .69-.4*hide, .7-.37*hide),
            ('crab-claw', 17-round(10*hide), y, arm, False, reach, .93-.4*hide),
            ('crab-eyes', round(23-18*hide), y-2, look, False, 1, 1-.42*hide),
            ('crab-pot', 0, y, turn)]
    POSES['crab-'+name] = row


crab('wait', -14, 0, 0, 1, 13, 21)
crab('step', -15, 5, -14, .94, 10, 13)
crab('pass', -13, -1, 0, 1, 6, 27)
crab('stride', -15, -5, 14, 1, 15, 18)
crab('drag', -13, 0, -2, .92, 16, 24)
crab('start', -16, -6, 8, .85, 18, -13, .28)
crab('hide', -4, 0, 0, .25, -27, 0, 1)
crab('raise', -16, -12, 2, 1.07, -53, 35)
crab('high', -18, -14, 10, 1.13, -72, 43)
crab('strike', -12, 10, -12, 1.38, 8, 22)
crab('tuck', -13, 6, 0, 1.10, 13, 12)
MOVES.update({
    'crab-walks': (True, [('crab-step', 5), ('crab-pass', 4), ('crab-stride', 5), ('crab-drag', 4)]),
    'crab-hides': (False, [('crab-wait', 6, 'out'), ('crab-start', 6, 'in'), ('crab-hide', 1)]),
    'crab-snaps': (False, [('crab-wait', 12, 'out'), ('crab-raise', 10), ('crab-high', 4, 'hold'),
                           ('crab-high', 4, 'in'), ('crab-strike', 7, 'out'),
                           ('crab-tuck', 11), ('crab-wait', 1)])})

# Pump man. Draw at hip height, 19 above the floor. The free hand paddles
# forwards against the bucket. His helmet lolls on, even after the coat stops.
def pump(name, lean, head, arm, bucket, other, step=0, lift=0, y=0, reach=1, shoulder=-3):
    """Pin the bail in his glove. Only the shoulder leads the throw."""
    coat = ('pump-body', 0, y, lean)
    sleeve = ('pump-arm', *pin(coat, shoulder, -23), arm, False, reach, 1)

    def boot(side):
        """Give each planted foot a constant reach as the hip rises and falls."""
        angle = side*(step+7)
        h = (19-y-max(0, side*lift))/(19*cos(radians(angle)))
        return ('pump-leg', -4*side, y, angle, False, 1, h)

    POSES['pump-'+name] = [
        ('pump-arm', *pin(coat, -shoulder, -23), other),
        boot(-1), boot(1), coat,
        ('pump-head', *pin(coat, 1, -29), head),
        sleeve, ('pump-bucket', *pin(sleeve, 16, 1), bucket)]


pump('rest', 10, 18, 44, -10, 68, shoulder=3)
pump('hang', 16, 31, 64, -14, 74, y=1, shoulder=2)
pump('listen', 6, 1, 49, 3, 57, shoulder=4)
pump('step', 14, 11, 80, -24, 45, 17, y=1)
pump('pass', 8, 16, 49, -13, 64, 0, 4, -1)
pump('stride', 9, 23, 33, 9, 87, -28, y=1, shoulder=2)
pump('drag', 15, 24, 64, 12, 72, -6, -3)
pump('wind', -8, 16, 111, 26, 19, 6)
pump('back', -16, -9, 154, 21, -16, 10, y=1, shoulder=-7)
pump('swing', 3, -13, 93, 39, 6, 10)
pump('pour', 22, 9, 23, 112, 87, 14, y=1, reach=1.24, shoulder=8)
pump('empty', 25, 22, 12, 149, 111, 14, y=2, reach=1.18, shoulder=8)
pump('drop', 18, 27, 54, -29, 86, 11, y=2, shoulder=5)
MOVES.update({
    'pump-walks': (True, [('pump-step', 10), ('pump-pass', 10), ('pump-stride', 12), ('pump-drag', 13)]),
    'pump-drips': (True, [('pump-rest', 38, 'smooth'), ('pump-hang', 29, 'smooth'),
                          ('pump-listen', 22, 'smooth')]),
    'pump-throws': (False, [('pump-rest', 9, 'out'), ('pump-wind', 8, 'out'), ('pump-back', 3, 'hold'),
                            ('pump-back', 2, 'in'), ('pump-swing', 2), ('pump-pour', 5, 'out'),
                            ('pump-empty', 6, 'hold'), ('pump-empty', 7), ('pump-pour', 13, 'out'),
                            ('pump-drop', 21), ('pump-rest', 1)])})


# The face is mortared in. Its lower lip rises to seal the mouth, hesitates,
# then drops thirteen pixels with a single heavy rebound.
for name, y, roll in [('rest', 13, 0), ('leak', 15, 1), ('seal', 10, -2),
                      ('fall', 23, 2), ('flow', 21, 0), ('catch', 17, 3)]:
    POSES['face-'+name] = [('face-stone', 0, 0, 0), ('face-jaw', 0, y, roll)]
MOVES.update({
    'face-rests': (True, [('face-rest', 60, 'smooth'), ('face-leak', 48, 'smooth')]),
    'face-spouts': (False, [('face-rest', 16), ('face-seal', 7, 'hold'), ('face-seal', 4, 'in'),
                            ('face-fall', 5, 'out'), ('face-flow', 24, 'hold'), ('face-flow', 11),
                            ('face-catch', 8), ('face-rest', 1)])})

# The Weir. The chain follows the neck. The free jaw turns through seventy
# degrees, the skull turns back, then both close at tick 26. Draw just the
# two-part move at the neck after the chain, including during the lunge.
def head(name, x, y, pitch, gape):
    """Keep the jaw pin just ahead of the last gill, even at full gape."""
    skull = ('weir-head', x, y, pitch)
    POSES['weir-'+name] = [('weir-jaw', *pin(skull, 14, 4), pitch+gape), skull]


head('still', 0, 0, -2, -5)
head('eye', 0, -2, -10, 3)
head('scent', 1, 1, 9, 5)
head('lift', -3, -3, -24, 35)
head('open', -5, -5, -31, 64)
head('tense', -6, -3, -23, 67)
head('lunge', 5, -1, -7, 33)
head('hit', 9, 1, 5, -8)
head('crush', 4, 5, 11, -7)
head('bend', 0, 3, 7, -3)
MOVES.update({
    'weir-looks': (True, [('weir-still', 38, 'smooth'), ('weir-eye', 56, 'smooth'),
                          ('weir-scent', 31, 'smooth')]),
    'weir-gapes': (False, [('weir-still', 15), ('weir-lift', 17, 'out'), ('weir-open', 1)]),
    'weir-bites': (False, [('weir-open', 17, 'out'), ('weir-tense', 4, 'hold'),
                           ('weir-tense', 3, 'in'), ('weir-lunge', 2), ('weir-hit', 5, 'hold'),
                           ('weir-hit', 8, 'out'), ('weir-crush', 12), ('weir-bend', 16), ('weir-still', 1)])})


def stream(name, phase, pose):
    """Examples for the live chain. Large links run 23 pixels apart, small ones 19.
    Draw the fins behind the links, and reverse both fins and the forked tail.
    """
    row, fins = [], []
    x, y = 0, 0
    for i in range(8):
        tilt = 32*sin(.83*i+phase)
        step = 18 if i==0 else 23 if i<=3 else 19
        x -= round(step*cos(radians(tilt)))
        y -= round(step*sin(radians(tilt)))
        if i==7:
            row.append(('weir-tail', x, y, tilt, True))
        else:
            thin = i>=4
            limb = ('weir-thin' if thin else 'weir-link', x, y, tilt)
            scale = (.67 if thin else 1)*(.78 if i%2 else 1)
            fins.append(('weir-fin', *pin(limb, 7, -12 if thin else -19),
                         tilt+12*sin(phase+i), True, scale, scale))
            row.append(limb)
    POSES['weir-'+name] = fins + row[::-1] + POSES['weir-'+pose]


stream('rest', .2, 'still')
stream('swim-a', 1.65, 'eye')
stream('swim-b', 3.7, 'scent')
stream('rear', 4.4, 'open')
stream('attack', 5.1, 'hit')
