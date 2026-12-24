"""Place articulated parts exactly as figbook does, in local screen pixels."""
from math import cos, sin, radians


def pin(item, across, down=0):
    """Position of a second joint after stretching, mirroring and turning."""
    _, x, y, deg, mirror, wide, tall = (*item, *(False, 1., 1.)[len(item)-4:])
    t = radians(deg)
    dx = across * wide * (-1 if mirror else 1)
    dy = down * tall
    return round(x + dx*cos(t) - dy*sin(t)), round(y + dx*sin(t) + dy*cos(t))


def pair(name, x, y, angle, wide=1., tall=1.):
    """Mirrored left and right limbs turn by opposite amounts."""
    return [(name, -x, y, -angle, True, wide, tall), (name, x, y, angle, False, wide, tall)]
