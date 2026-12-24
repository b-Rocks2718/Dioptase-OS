"""Salt Cathedral. Choir defaults to the old man, b and c have their own
scores so that the seven voices need not lift their heads at the same time.
"""
from math import atan2, degrees, hypot
from puppet_b import pin, score

POSES, MOVES = {}, {}


# A singer hangs from the neck. A breath draws the hands in, the light comes
# on just after they lift. An elder's halo turns like a slow escapement.
def voice(name, head, scale, lag):
    """The open and shut heads have identical pivots. A choir member can
    change voice without breaking the path of the chin or the halo.
    """
    elder = name != 'singer'
    kind = 'choir' if elder else 'singer'
    for p, y, face, robe, x, v, hand, halo in (
            ('wait', 0, 5, -2, 16, 20, 36, 0), ('float', -4, -1, 2, 17, 17, 25, 12),
            ('breath', 3, 11, 0, 10, 17, -100, -10),
            ('note', -6, -6, -3, 17, 12, -44, 17), ('rise', -8, -9, 1, 18, 10, -63, 32),
            ('hurt', 5, 24, 6, 15, 16, -30, -17), ('bow', 6, 17, 1, 12, 13, -124, 37)):
        high = p in ('note', 'rise')
        parts = [('choir-halo', 0, y-21, halo)] if elder else []
        portrait = head+('-sings' if high else '') if elder else ('singer-sings' if high else 'singer-head')
        parts += [(kind+'-robe', 0, y, robe), (portrait, face*.15, y+2, face)]
        for s in (-1, 1):
            parts.append((kind+'-hand', s*x*scale, y+v*scale, s*hand, s < 0))
        POSES[name+'-'+p] = parts
    score(MOVES, name, {
        'waits*': f'wait/{41+lag}/smooth float/{38+lag}/smooth',
        'sings': f'wait/{16+lag} breath/6/hold breath/7/out note/15 rise/17 note/12 rise/15 float/8 wait/1',
        'weeps' if elder else 'hurt': 'wait/11/in hurt/9/out bow/39/hold bow/23 wait/1' if elder
        else 'wait/6/out hurt/8/hold hurt/7 bow/10 wait/1',
    })


voice('singer', 'singer', 1., 0)

# The prism carries its weight on alternate pairs. Each knee is a closed
# pin between two splinters, the lens slips across its brow as it turns.
for phase, pitch, y, beat, turn in (
        ('a', 3, 0, -1, 1.), ('b', -2, 2, 0, 1.), ('c', -4, 0, 1, 1.),
        ('d', 2, -1, 0, 1.), ('cock', -14, 2, 1, .91), ('turn', 6, -4, 0, .58),
        ('stare', 11, 1, -1, .85)):
    legs = []
    # Eight separate knee peaks around the stone. Step the near and
    # far sets in opposite phase without sliding the weight-bearing tips.
    for s in (-1, 1):
        for i, (high, width, toe) in enumerate(((-17, 11, 16), (-13, 18, 27), (-6, 27, 39), (4, 31, 47))):
            step = s*beat*(1 if i%2 else -1)
            hip = ((7+i)*turn, y+5)
            elbow = (width*turn+step*3, high+y-step*2)
            foot = (toe*turn+step*7, 23-max(step, 0)*8)
            for start, end, length in ((hip, elbow, 22), (elbow, foot, 26)):
                dx, dy = end[0]-start[0], end[1]-start[1]
                legs.append(('prism-leg', s*start[0], start[1], s*degrees(atan2(dy, dx)),
                             s < 0, hypot(dx, dy)/length, .77))
    POSES['prism-'+phase] = [*legs, ('prism-body', 0, y, pitch, False, turn),
                             ('prism-eye', *pin((0, y), pitch, 10*turn, -1), pitch)]
score(MOVES, 'prism', {
    'walks*': 'a/7 b/6 c/7 d/6',
    'turns': 'a/17 cock/5/hold cock/6/in turn/7/out stare/14 a/1',
})

# The crab scuttles sideways at ground level. The near, enlarged pincer is
# raised alone as a warning. Both come together in front of the eyes.
for phase, y, tilt, pace, left, right, gap in (
        ('left', -6, -7, -1, -16, -26, 1.), ('step', -7, 0, 0, -24, -17, 1.),
        ('right', -6, 7, 1, -12, -28, 1.), ('lift', -6, -8, 0, 0, -61, 1.27),
        ('snap', -5, 9, 0, -12, -3, .45), ('release', -5, 2, 0, -11, -18, .72)):
    legs = []
    for s in (-1, 1):
        for i in range(3):
            angle = -8+i*23 + pace*s*(1 if i == 1 else -1)*14
            legs.append(('salter-leg', s*(6+i*2), y-1-i, s*angle, s < 0, 1.33))
    POSES['salter-'+phase] = [
        *legs, ('salter-body', 0, y, tilt), ('salter-claw', -10, y-1, -left, True, .77, .8),
        ('salter-claw', 10, y-1, right, False, 1.12, gap)]
score(MOVES, 'salter', {
    'walks*': 'left/5 step/5 right/5 step/5',
    'snaps': 'step/15 lift/7/hold lift/4/in snap/6/hold snap/9 release/8 step/1',
})

# The censer pauses at each end of its arc, passing the bottom at full speed.
# Hang its ring on the last link of the chain.
POSES['censer-a'] = [('censer', 0, 0, -46)]
POSES['censer-b'] = [('censer', 0, 0, 46)]
score(MOVES, 'censer', {'swings*': 'a/52/smooth b/52/smooth'})

voice('choir', 'choir-a', 1.36, 7)
voice('choir-b', 'choir-b', 1.36, 4)
voice('choir-c', 'choir-c', 1.36, 1)

# The great face hangs about its centre. Raise the lids into the brows.
# The chin drops on the first vowel, then the face follows the note upwards.
# Eye centres (+/-32,-7), mouth (0,51), both before the whole head turns.
for phase, y, tilt, lid, jaw, cant in (
        ('sleep', 1, 0, 1., 0, 0), ('dream', -2, 0, 1., 1, 0),
        ('half', 2, 0, .63, 3, -1), ('open', 0, 0, .17, 0, 0),
        ('draw', 5, -3, .55, -1, 0), ('sing', -9, 0, .17, 31, 0),
        ('note', -7, 2, .26, 22, 3), ('echo', -4, -2, .48, 15, -2),
        ('break', 3, 6, .95, 26, 13), ('slip', 12, -9, 1., 38, -16),
        ('split', 23, -14, .7, 78, -35)):
    root = (0, y)
    POSES['great-'+phase] = [('great-face', *root, tilt),
        *[('great-lid', *pin(root, tilt, s*32, -7-(1-lid)*13), tilt, s < 0, 1., lid)
          for s in (-1, 1)],
        ('great-jaw', *pin(root, tilt, 0, 39+jaw), tilt+cant)]
score(MOVES, 'great', {
    'sleeps*': 'sleep/72/smooth dream/64/smooth',
    'opens': 'sleep/35/in half/6/hold half/12/out open/23',
    'sings': 'open/20 draw/5/hold draw/7/in sing/12 note/7 sing/12 echo/9 note/12 echo/21 open/1',
    'breaks': 'open/8/in break/7/out echo/11 break/13/in slip/17/in split/6',
})

# Independent hands. The broad palm turns edge-on in withdrawal and swells
# towards the audience on the strike. Its light leads the wrist by 30 px.
# The move name great-hand-hit fits the 15-byte field.
for p, x, y, a, wide, tall in (
        ('lie', 0, 0, -8, 1., 1.), ('sway', 1, -4, -13, 1., .97),
        ('back', -24, -27, -54, .95, .68), ('high', -18, -31, -35, 1., .84),
        ('hit', 23, 18, 13, 1.14, 1.08), ('stop', 28, 20, 16, 1.08, .92)):
    POSES['great-hand-'+p] = [('great-hand', x, y, a, False, wide, tall)]
score(MOVES, 'great-hand', {'lies*': 'lie/44/smooth sway/51/smooth',
                      'hit': 'lie/18/out back/7 high/6/in hit/4/out stop/14/hold stop/21 lie/1'})
