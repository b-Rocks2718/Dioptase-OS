"""Lifting doors for FIREDAMP. Each iron leaf slides between two bright guides.

The game keeps rows 0..13 and 46..59, and repeats as much of 14..45
as it needs. The six-pixel glass in the head stays dark until lit in play.
"""
from paint import Relief, INK, IRON, GOLD, curve, rgb, stamp


def stripes(a, y, second):
    """Coal-black rubber behind broad diagonal strips of yellow brass."""
    for j in range(12):
        for i in range(8):
            k = (i+j) % 8
            if k < 4:
                a.disc(3+i, y+j, 0, 'ffbf4b', 4)
    a.line([(4, y+10), (6, y+8)], 'a47848', 3)


def copperwood(a, y, second):
    """A vine winds around the copper spindle in alternate directions."""
    a.box((3, y, 10, y+11), '465547', 2)
    a.box((5, y, 8, y+11), 'a45d47', 3)
    a.box((6, y, 7, y+11), 'f49e61', 4)
    u, v = (4, 9) if second else (9, 4)
    a.line(curve([(u, y-1), (u, y+6), (v, y+6), (v, y+12)]), '589967', 5, 3)
    a.poly([(v, y+1), (v, y+5), (6, y+6), (6, y+3)], 'cdf09a', 6)
    a.line([(u, y+5), (u, y+9)], '86c985', 6, 2)
    a.disc(v, y+9, 1, 'f4aca0', 6)


def grille(a, y, second):
    """Two opposite knees of a tide-green grille over a deep sluice."""
    a.box((3, y, 10, y+11), '404759', 1)
    for x, d in ((6, -1), (7, 1)):
        pts = [(x, y), (x+3*d, y+5), (x+3*d, y+6), (x, y+11)]
        a.line(pts, '55baa6', 5, 3)
        a.line([(i-d, j) for i, j in pts], '9ce8c5', 6)
        a.line(pts, 'ceffe5', 7)
    if second:
        a.box((6, y+4, 7, y+7), 'f5c375', 4)


def frost(a, y, second):
    """Cut, staggered ice boards strapped across the grain."""
    a.box((3, y, 5, y+11), '7791c3', 3)
    a.box((7, y, 10, y+11), 'a4d8ea', 4)
    a.line([(9, y+2), (8, y+4), (9, y+7), (8, y+9)], '6884b0', 3)
    side = 3 if second else 10
    a.line([(side, y+9), (13-side, y+2)], '52527a', 5, 4)
    a.line([(side, y+9), (13-side, y+2)], 'def9ff', 7, 2)
    a.poly([(3, y), (9, y), (8, y+3), (6, y+1), (4, y+4)], 'e6fbff', 5)


def teeth(a, y, second):
    """A foundry shutter with two sulphur-yellow notches in each casting."""
    for j in (0, 6):
        a.poly([(3, y+j), (6, y+j+2), (7, y+j+2), (10, y+j),
                (10, y+j+2), (7, y+j+5), (6, y+j+5), (3, y+j+2)], 'ffd549', 5)


def prisms(a, y, second):
    """A row of salt lozenges let into the brass of a reliquary."""
    a.box((3, y, 10, y+11), '643f63', 2)
    a.poly([(6, y-1), (7, y-1), (10, y+5), (10, y+6),
            (7, y+12), (6, y+12), (3, y+6), (3, y+5)], 'f38f9a', 4)
    a.poly([(6, y), (7, y), (8, y+6), (6, y+10), (4, y+6)], 'fff4e1', 6)
    a.poly([(6, y+5), (9, y+5), (6, y+11)], 'dca6cc', 5)
    a.line([(6, y+1), (6, y+5)], 'fff9e6', 7)


def ribs(a, y, second):
    """The last door grips its central seam with long, unequal fingers."""
    a.box((3, y, 10, y+11), '4d435e', 2)
    for j in range(3):
        x, d = (3, 1) if (j%2 == 0) != second else (10, -1)
        v = y+j*4
        a.line([(x, v), (x+3*d, v+2), (x+4*d, v+5)], '71949f', 5, 3)
        a.line([(x, v), (x+3*d, v+1), (x+4*d, v+4)], 'e9efff', 6)
        a.disc(x+4*d, v+4, 1, 'c2d1ed', 6)


# Guide, worn edge, lens surround, infill. Keep the two guide rails bright
# even in the last stratum, where the surrounding masonry absorbs most light.
TRADES = {
    1: (IRON, 'e3c092', GOLD, stripes),
    2: ('af684c', 'ffc289', 'e2ffb0', copperwood),
    3: ('4f9b91', '8ee6c7', 'ffdb90', grille),
    4: ('786985', 'cfddf9', 'ffe4a3', frost),
    5: ('c05040', 'f28655', 'ffdb5d', teeth),
    6: ('c28a54', 'ffdd86', 'ffefe9', prisms),
    7: ('735976', '9fabc8', 'dcebfa', ribs),
}


def door(p, stratum):
    """Full metal across the leaf, including the dark glass centre at (7,7)."""
    metal, edge, ring, carve = TRADES[stratum]
    a = Relief(14, 60, 'metal')
    a.box((0, 0, 13, 59), INK, 1)
    for y in (16, 32):
        carve(a, y, y == 32)
    for x, d in ((0, 1), (13, -1)):
        a.line([(x, 1), (x, 58)], metal, 3)
        a.line([(x+d, 1), (x+d, 58)], edge, 6)
        a.line([(x+2*d, 1), (x+2*d, 58)], INK, 2)
    # Tiny luminous studs pick out the rails where the shutter blocks the
    # room light. Only the game lights the glass inside the surrounding rim.
    shine = (.22, .30, .36) if stratum in (3, 4, 7) else (.35, .27, .17)
    stud = p.glow(rgb(ring), shine, solid=True)
    a.box((0, 0, 13, 1), metal, 5)
    a.box((2, 0, 11, 0), edge, 7)
    # Sample at pixel centres. The six-wide glass then has a four-pixel
    # chord across its crown, which keeps the lens round at game scale.
    for radius, pigment, z in ((6, INK, 3), (5, ring, 8), (3, '40435b', 3)):
        for j in range(7-radius, 7+radius):
            for i in range(7-radius, 7+radius):
                if (i-6.5)**2 + (j-6.5)**2 < radius**2:
                    a.disc(i, j, 0, pigment, z)
    a.box((5, 3, 8, 3), stud, 8)
    # The guards and the repeat both meet halfway through the same crossbar.
    # The two rows either side agree, including the halo used for normals.
    for y in (12, 28, 44):
        a.box((0, y, 13, y+3), metal, 6)
        a.line([(3, y), (10, y)], edge, 7)
        a.line([(3, y+3), (10, y+3)], INK, 3)
        for x in (1, 10):
            a.box((x-1, y, x+2, y+3), INK, 4)
            a.box((x, y+1, x+1, y+2), stud, 8)
    # The foot has a rebated handle above its heavy sill. It stays visible
    # when a short opening leaves room for only two rows of the middle.
    a.box((3, 48, 10, 57), metal, 4)
    a.box((3, 50, 10, 55), INK, 1)
    a.box((5, 51, 8, 53), edge, 5)
    a.box((0, 56, 13, 59), metal, 6)
    a.box((1, 56, 12, 57), edge, 8)
    a.line([(0, 59), (13, 59)], INK, 2)
    for x in (2, 10):
        a.box((x, 56, x+1, 57), stud, 8)
    stamp(p, 'door', front=a)
