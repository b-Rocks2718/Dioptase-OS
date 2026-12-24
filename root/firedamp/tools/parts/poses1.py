"""Cinder motions. Angles run clockwise in degrees, times in 60 Hz ticks."""
from math import sin, cos, radians, degrees, atan2
from joints_a import pin, pair

POSES, MOVES = {}, {}


def miner(name, pitch, head, arm, pick, far, stride=0, dy=0, lift=0):
    """The body carries the helmet and both shoulders. Pin the mattock in
    the near fist. A boot trails, then catches up as the other one plants.
    """
    body = ('husk-body', 0, dy, pitch)
    hand = ('husk-arm', *pin(body, -4, -21), arm)

    def boot(x, angle, raise_by):
        """Compensate for the boot's lost reach as the hip rocks forwards."""
        h = (20.5-dy-raise_by)/(19*cos(radians(angle)))
        return ('husk-leg', x, dy, angle, False, 1, h)

    POSES['husk'+name] = [
        ('husk-arm', *pin(body, 5, -22), far),
        boot(4, -5-stride, max(0, lift*20)), boot(-4, 6+stride, max(0, -lift*20)),
        body, ('husk-head', *pin(body, 3, -26), head),
        ('husk-pick', *pin(hand, 16), pick), hand]


# A slow sag, a hitch in the trailing boot and a heavy wind-up. The pick
# crosses the vertical before the impact at 24. He throws coal with the free arm.
miner('', 6, 7, 36, -35, 68)
miner('-sags', 13, 18, 48, -27, 77, dy=1)
miner('-breath', 3, 3, 32, -44, 60)
miner('-step-1', 11, 6, 34, -27, 85, 22, 1)
miner('-pass-1', 6, 11, 39, -41, 67, 1, -1, -.19)
miner('-step-2', 8, 13, 49, -41, 44, -26, 1)
miner('-pass-2', 13, 12, 43, -34, 63, -2, -1, .14)
miner('-raises', 1, 19, 3, -78, 20, 10)
miner('-high', -9, 9, -58, -109, -46, 14)
miner('-back', -14, -8, -117, -151, -92, 15)
miner('-over', 0, 10, -63, -117, -49, 15)
miner('-cuts', 13, 19, -8, -26, 0, 15)
miner('-hit', 29, 23, 46, 61, 52, 18, 1)
miner('-stuck', 22, 32, 47, 59, 49, 17, 1)
miner('-drag', 16, 17, 40, 18, 33, 11)
miner('-load', -10, -6, 75, -12, -160, 8)
miner('-aim', -12, -17, 74, -3, -120, 12)
miner('-loose', 12, -13, 87, 5, -18, 16)
miner('-through', 18, 5, 89, -8, 33, 16)
miner('-recoil', -15, -25, 30, -70, 8, 5)
MOVES.update({
    'husk-stands': (True, [('husk', 43, 'smooth'), ('husk-sags', 31, 'smooth'), ('husk-breath', 21)]),
    'husk-walks': (True, [('husk-step-1', 8), ('husk-pass-1', 9), ('husk-step-2', 8), ('husk-pass-2', 9)]),
    'husk-strikes': (False, [('husk', 6, 'in'), ('husk-raises', 5, 'even'), ('husk-high', 6, 'out'),
                             ('husk-back', 3, 'hold'), ('husk-back', 2, 'in'), ('husk-over', 1),
                             ('husk-cuts', 1), ('husk-hit', 5, 'hold'), ('husk-hit', 6, 'out'),
                             ('husk-stuck', 7, 'in'), ('husk-drag', 13, 'out'), ('husk', 1)]),
    'husk-throws': (False, [('husk', 14, 'out'), ('husk-load', 8), ('husk-aim', 4, 'in'),
                            ('husk-loose', 5, 'out'), ('husk-through', 18), ('husk', 1)]),
    'husk-hurt': (False, [('husk', 3, 'snap'), ('husk-recoil', 10), ('husk-sags', 8), ('husk', 1)])})


# Wing bones jab upwards, then drive down twice as fast. A hanging bat is
# a separate wrapped silhouette, pivoted at its claws on the ceiling.
def flying(name, angle, width, height, y, roll=0):
    """Wing tips lead the body by half a beat."""
    POSES['bat-'+name] = pair('bat-wing', 5, y-1, angle, width, height) + [('bat-body', 0, y, roll)]


flying('up', -55, .83, .8, 2)
flying('wide', -12, 1.08, 1, 0)
flying('down', 35, .77, .83, -2)
flying('fold', 5, .55, .97, -1)
flying('poise', -64, 1, .95, -4, -12)
flying('dart', 51, .77, .48, 3, 18)
flying('brake', -21, 1.12, 1.12, 3, -5)
POSES['bat-hang'] = [('bat-hang', 0, 0, -4)]
POSES['bat-doze'] = [('bat-hang', 0, 0, 4, False, 1.04, .98)]
MOVES.update({
    'bat-hangs': (True, [('bat-hang', 47, 'smooth'), ('bat-doze', 49, 'smooth')]),
    'bat-flies': (True, [('bat-up', 3, 'in'), ('bat-wide', 2), ('bat-down', 4, 'out'), ('bat-fold', 5)]),
    'bat-swoops': (False, [('bat-wide', 12, 'out'), ('bat-poise', 8, 'hold'), ('bat-poise', 4, 'in'),
                           ('bat-dart', 12, 'hold'), ('bat-dart', 6), ('bat-brake', 8), ('bat-wide', 1)])})


# The bellows fills up from the chin, lifting the front end. The hind legs
# straighten behind in flight and fold again before the belly hits the floor.
def croak(name, y, pitch, throat, fore, thigh, shin, tall=1, neck=0):
    """Work from the pelvis to each knee, then hinge the webbed shin there."""
    body = ('toad-body', 0, y, pitch, False, 1, tall)
    head = ('toad-head', *pin(body, 12, -5), neck+pitch)

    def hind(side):
        """Offset the far knee just enough to read both feet at rest."""
        haunch = ('toad-thigh', *pin(body, -13+side*3, 2), thigh-side*9)
        return [haunch, ('toad-foot', *pin(haunch, 12, 2), shin+side*6, True)]

    sac = ('toad-sac', *pin(head, 9, 4), neck//2, False, .78+.44*throat, throat)
    POSES['toad-'+name] = hind(1) + [('toad-arm', *pin(body, 13, -3), fore-20),
                                     body, sac, head] + hind(0) + [('toad-arm', *pin(body, 6, -2), fore)]


croak('rest', -6, 0, .45, -5, 13, -9)
croak('air', -7, -4, .73, -12, 15, -11, 1.03, -3)
croak('press', -3, 5, .36, -44, 0, -7, .72, 6)
croak('fly', -4, -13, .55, -66, 119, -27, .9, 5)
croak('float', 0, 0, .52, -45, 132, -24, .94)
croak('fall', 0, 11, .43, -16, 88, -14, 1, 0)
croak('full', -10, -9, 1.04, 2, 23, -11, 1.08, -5)
croak('bulge', -13, -15, 1.46, 8, 26, -15, 1.11, -9)
croak('empty', -4, 1, .34, -25, 5, -6, .79, 6)
MOVES.update({
    'toad-sits': (True, [('toad-rest', 32, 'smooth'), ('toad-air', 28, 'smooth'), ('toad-rest', 13)]),
    'toad-jumps': (False, [('toad-press', 6, 'out'), ('toad-fly', 12), ('toad-float', 13), ('toad-fall', 1)]),
    'toad-lands': (False, [('toad-fall', 4, 'snap'), ('toad-press', 8, 'out'), ('toad-air', 8), ('toad-rest', 1)]),
    'toad-swells': (False, [('toad-rest', 17), ('toad-full', 21, 'out'), ('toad-bulge', 6, 'hold'),
                            ('toad-bulge', 3, 'out'), ('toad-empty', 13), ('toad-rest', 10)])})


# Cable links trail the sparking head at five-pixel centres. A wave shortens
# the fuse before its lunge. These are examples for the game's live chain.
def fuse(name, phase, lift):
    """Orient each braid towards the preceding link."""
    points = [(-5*i, round(3*sin(phase+.65*i)-lift*max(0, 1-i/6))) for i in range(13)]
    row = []
    for i in range(12, -1, -1):
        x, y = points[i]
        t = degrees(atan2(points[i-1][1]-y, 5)) if i else -lift*2
        row.append(('worm-head' if i == 0 else 'worm-tail' if i == 12 else 'worm-link', x, y, t))
    POSES['worm-'+name] = row


fuse('rest', 0, 0)
fuse('creep', 1.6, 1)
fuse('draw', 3.2, 0)
fuse('rear', 4.8, 11)


# Drivers turn in phase 44 pixels apart. The rod runs on pins eight
# pixels ahead of their centres. Use the rail as y=0. Only the chassis
# shudders on its springs. The lamp thrusts forwards when the grate opens.
def locomotive(name, jaw, scale, jolt, wheel=0):
    """A rolling reference for the engine code and a stationary jaw action."""
    dx, dy = round(8*cos(radians(wheel))), round(8*sin(radians(wheel)))
    POSES['train-'+name] = [
        ('train-body', 0, jolt, 0), ('train-bogie', 42, -10, wheel*1.6),
        ('train-wheel', -37, -16, wheel), ('train-wheel', 7, -16, wheel),
        ('train-rod', -37+dx, -16+dy, 0),
        ('train-jaw', 42, -23+jolt, jaw),
        ('train-lamp', 54+round((scale-1)*7), -43+jolt, 0, False, scale, scale)]


locomotive('idle', -14, 1, 0)
locomotive('steam', -9, .93, -1)
locomotive('load', -19, .82, 2)
locomotive('roars', 13, 1.27, -3)
locomotive('rattle', 8, 1.15, -1)
locomotive('run-a', -11, 1, 0, 90)
locomotive('run-b', -8, 1, -1, 180)
locomotive('run-c', -10, 1, 0, 270)
for cargo in ('powder', 'oil'):
    POSES['wagon-'+cargo] = [('train-'+cargo, 0, 0, 0),
                           ('train-bogie', -18, -10, 0), ('train-bogie', 17, -10, 0)]
MOVES.update({
    'train-idle': (True, [('train-idle', 24, 'smooth'), ('train-steam', 19, 'smooth')]),
    'train-roars': (False, [('train-idle', 20), ('train-load', 5, 'snap'), ('train-roars', 6),
                            ('train-rattle', 5), ('train-roars', 7), ('train-rattle', 15), ('train-idle', 1)])})
