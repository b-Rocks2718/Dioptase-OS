"""In the Damp only these hard parts have a fixed form. The game supplies
the liquid between them. Origins are for the eye, wrist, mask and heart.
"""
from puppet_b import pin, score

POSES, MOVES = {}, {}

# The upper lid slides twice as fast as the lower. The wet slit shifts before
# the whole eye rolls. Shut the aperture again for two beats on the blink.
for p, x, y, turn, gap in (
        ('shut', 0, 0, 0, 0.), ('crack', 1, 0, -7, .33), ('open', 0, 0, 0, 1.),
        ('right', 5, -2, -16, .9), ('left', -5, 2, 12, .79), ('up', 0, -3, 5, .95)):
    POSES['watch-'+p] = [
        ('watch-ball', x, y, turn, False, .91+.09*gap, .72+.28*gap), ('watch-upper', 0, -15*gap, 0, False, 1., 1.-.33*gap),
        ('watch-lower', 0, 11*gap, 0, False, 1., 1.-.21*gap)]
score(MOVES, 'watch', {
    'shut*': 'shut/60', 'opens': 'shut/16 crack/12/hold crack/8/snap open/14',
    'stares*': 'open/23/hold open/7/out right/29/hold right/11/snap left/18/hold left/11/out up/17/smooth',
    'blinks': 'open/5/in shut/2/hold shut/7/out open/1',
})

# Wrist origin. The reacher tests the air with its long fingers before
# lunging. Set the tip of the liquid arm at the wrist of the current part.
for p, x, y, angle, wide, tall in (
        ('rest', 0, 0, -9, 1., 1.), ('feel', 3, -5, -32, 1.09, .88),
        ('find', 4, 3, 12, .94, 1.), ('wait', -4, 0, 21, .76, 1.14),
        ('back', -9, 2, -28, .86, 1.21), ('snatch', 12, 0, 2, 1.21, .92),
        ('take', 15, 1, 8, 1.11, 1.14), ('pull', -4, -3, -21, 1., 1.)):
    POSES['reach-'+p] = [('reach-fist' if p in ('take', 'pull') else 'reach-hand', x, y, angle, False, wide, tall)]
score(MOVES, 'reach', {
    'gropes*': 'rest/24/smooth feel/17/smooth find/28/smooth wait/24/smooth',
    'grabs': 'rest/19/out back/4/hold back/5/in snatch/4 take/11/hold take/15 pull/8',
})

# Centre origin. Exchange faces at the narrowest part of each turn so the
# same shell seems to have three sides. The smile hesitates on its return.
for p, mood, y, turn, span in (
        ('still', 'calm', 1, -5, 1.), ('sway', 'calm', -4, 8, .96),
        ('edge', 'calm', 2, -13, .2), ('first', 'glad', 2, -13, .2),
        ('glad', 'glad', 0, 6, .96), ('thin', 'glad', -2, 11, .18),
        ('other', 'lost', -2, 11, .18), ('lost', 'lost', 3, -11, 1.),
        ('last', 'lost', 0, -7, .2)):
    POSES['mask-'+p] = [('mask-'+mood, 0, y, turn, False, span)]
score(MOVES, 'mask', {
    'floats*': 'still/51/smooth sway/46/smooth',
    'turns': 'still/14/in edge/2 first/13/out glad/26/hold glad/10/in thin/2 other/9/out lost/36/hold lost/11/in last/2 edge/13/out still/1',
})


# The liquid body rises around the glass heart at (0,0). Suspend the mask
# just above it. The hands can be joined to it by dark arms to the wrist
# pins. The eight shells turn round the heart even with zero translation.
def shape(name, face, hands, split=0, roll=0, beat=1.):
    """Fan the crust open in alternating pairs. As the heart opens the dry
    pieces move away from it and the face slowly loses its expression.
    """
    x, y, tilt = face
    parts = [('shape-heart', 0, 0, 0, False, beat, beat)]
    for i in range(8):
        direction = i*45+roll
        sign = 1 if i%2 else -1
        radius = split*(1.+.16*sign)-max(0, 8-split*.75)
        parts.append(('shape-shell', *pin((0, 0), direction, 0, -radius), direction+sign*split*.38))
    parts.append(('shape-mask', x, y, tilt))
    for s, (u, v, angle, swell) in zip((-1, 1), hands):
        parts.append(('shape-hand', s*u, v, s*angle, s < 0, swell, swell))
    POSES['shape-'+name] = parts


shape('still', (0, -68, -7), ((45, -14, 68, .8), (43, -21, 43, .84)))
shape('hear', (-6, -72, -21), ((48, -18, 39, .79), (48, -11, 71, .86)), 1, -7, 1.04)
shape('see', (8, -65, 13), ((46, -19, 59, .85), (44, -32, 6, .84)), 0, 9, .96)
shape('coil', (-7, -77, -16), ((47, -14, 73, .93), (45, -45, -64, .84)), 3, -16, 1.05)
shape('high', (-3, -78, 1), ((46, -15, 76, .82), (52, -57, -37, 1.)), 3, -12, 1.07)
shape('hit', (9, -58, 15), ((40, -25, 43, .75), (62, 1, 25, 1.26)), 1, 7, .93)
shape('drag', (6, -60, 18), ((43, -20, 52, .76), (49, 20, 42, 1.07)), 0, 12)
shape('grief', (1, -57, 9), ((44, -9, 87, .69), (45, -11, 92, .73)), 0, 0, .83)
shape('give', (-2, -77, -10), ((54, -26, 4, .93), (54, -26, 6, .93)), 11, 18, 1.08)
shape('open', (0, -87, 2), ((66, -19, -24, .91), (66, -19, -24, .91)), 27, 26, 1.)
shape('pulse', (0, -90, -2), ((68, -21, -29, .89), (68, -21, -29, .89)), 29, 32, 1.07)
score(MOVES, 'shape', {
    'looks*': 'still/39/smooth hear/23/hold hear/16/out see/27/hold see/38/smooth',
    'strikes': 'still/19/out coil/8 high/6/in hit/7/out drag/9/hold drag/25 still/1',
    'opens': 'still/23 grief/7/hold grief/19/out give/21 open/16 pulse/16 open/1',
    'shuts': 'open/17 pulse/11/in give/10/in grief/6/hold grief/27 still/1',
})
