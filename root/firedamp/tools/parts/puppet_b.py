"""Joint placement and timing for the deep strata. Angles in clockwise degrees."""
from math import cos, radians, sin


def pin(origin, angle, dx, dy=0):
    """Attach a joint to a landmark in another part's local coordinates."""
    c, s = cos(radians(angle)), sin(radians(angle))
    return round(origin[0]+dx*c-dy*s, 3), round(origin[1]+dx*s+dy*c, 3)


def score(moves, cast, rows):
    """Expand local pose names and tick counts into packfig's step lists.

    An asterisk on the action means repeat. Each group gives a pose, its
    time to the next mark and optionally an easing curve.
    """
    for action, line in rows.items():
        row = []
        for group in line.split():
            pose, ticks, *ease = group.split('/')
            row.append((cast+'-'+pose, int(ticks), *ease))
        moves[cast+'-'+action.rstrip('*')] = action.endswith('*'), row
