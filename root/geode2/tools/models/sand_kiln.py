"""Kilnheart is a great coil-built pot, held together by two iron hoops. A firebox opens
like a grin. When the hoops fly off, only a swimming coal will be left of all this heat."""
import numpy as np
import vox

CLAY = (.68, .25, .12)
SOOT = (.15, .10, .13)
RUST = (.37, .17, .12)
IRON = (.24, .22, .29)
EDGE = (.55, .48, .44)
FIRE = (1., .33, .04)
GOLD = (1., .82, .23)
WHITE = (1., 1., .80)
WATER = (.18, .68, 1.)
LIT = vox.GLOW_OWN


def pot(state):
    """The mouth is dark when shut, striped before a jet, solid gold after it."""
    c = vox.Canvas(24, 24, 30)
    x, y, z = c.gx, c.gy, c.gz
    r = np.hypot(x, z)
    a = np.arctan2(x, z)
    wall = np.interp(y, [0, 3, 7, 16, 21, 24, 26], [7, 10, 10, 9, 5, 5, 7])
    body = (r < wall) & (r >= wall - 2.5) & (y < 26)
    dark = state == 4
    hot = state == 3
    c.fill_mask(body, SOOT if dark else CLAY)
    grout = (y % 4 < 1) | (np.sin(6*a + np.floor(y/4)*1.5) > .92)
    c.paint_mask(body & grout, IRON if dark else FIRE if hot else RUST, glow=LIT if hot else 0)
    c.paint_mask(body & (y > 24), EDGE)
    if state < 3:
        for h in (4, 16):
            hoop = (np.abs(y-h)<1.5) & (r < wall+1.1) & (r > wall-1.5)
            c.fill_mask(hoop, IRON)
            c.paint_mask(hoop & (np.cos(10*a)>.91), EDGE)
    # The two tall flues spit alternating plumes.
    for side in (-1, 1):
        c.cone((side*7, 14, 0), (side*9, 24, 0), 2.4, 1.6, SOOT)
        c.ellipsoid((side*9, 24, 0), (2, 1, 2), EDGE if dark else FIRE, glow=0 if dark else LIT)
        c.capsule((side*2, 14, 9), (side*6, 16, 8), 1., 1.4, IRON)
        c.ellipsoid((side*4, 13, 9), (1.7, .85, 1.3), WATER if dark else WHITE, glow=LIT)
    front = (np.abs(x)<6) & (y>5) & (y<12) & (z>4)
    c.paint_mask(body & front, SOOT)
    mouth = body & front & (np.abs(x)<5) & (y>6) & (y<11)
    if state in (2, 4):
        c.paint_mask(mouth, GOLD, glow=LIT)
        c.paint_mask(mouth & (np.abs(x)<2) & (np.abs(y-8)<1.1), WHITE, glow=LIT)
    else:
        c.paint_mask(mouth & ((np.floor(x)+1) % 3 != 0), WHITE if state == 1 else FIRE, glow=LIT)
    return c


def slab():
    """One plate of nine bricks pulled out of the floor."""
    c = vox.Canvas(12, 12, 4)
    for x in (-4, 0, 4):
        for z in (-4, 0, 4):
            c.round_box((x, 1.5, z), (2, 1.5, 2), .7, CLAY if (x+z)%8 else RUST)
    c.paint_mask(np.broadcast_to(c.gy < 1, c.filled.shape), FIRE, glow=LIT)
    return c


def jar(broken):
    """Blue water shines through slits in thin pale clay. A shattered jar leaves its foot."""
    c = vox.Canvas(14, 14, 19)
    c.cone((0, 0, 0), (0, 4, 0), 5., 6., RUST)
    if not broken:
        c.cone((0, 3, 0), (0, 15, 0), 6., 4.7, (.89, .60, .36))
        c.cone((0, 14, 0), (0, 17, 0), 4.8, 6., IRON)
        c.ellipsoid((0, 17, 0), (5., 1., 5.), WATER, glow=LIT)
        c.paint_mask((c.gy>4) & (c.gy<14) & (np.cos(np.arctan2(c.gx,c.gz)*6)>.18), WATER, glow=LIT)
    return c


def coal(opened):
    """An incandescent seed between two curled halves of slag."""
    c = vox.Canvas(14, 14, 14)
    c.ellipsoid((0, 6, 0), (5., 6., 5.), GOLD if opened else FIRE, glow=LIT)
    for i in range(6):
        a = i*np.pi/3
        r = 5.5 if opened else 4.5
        c.capsule((0, 1, 0), (np.cos(a)*r, 6 if opened else 10, np.sin(a)*r), 2., 1.5, SOOT)
    c.ellipsoid((0, 10, 0), (2., 3., 2.), WHITE, glow=LIT)
    return c


def build():
    """Keep the loose plates and cisterns separate from the body for culling."""
    return [vox.ModelDef('kiln_pot', 4, [('burns', [pot(i) for i in range(5)])]),
            vox.ModelDef('kiln_plate', 4, [('flies', [slab()])]),
            vox.ModelDef('kiln_jar', 4, [('stands', [jar(False), jar(True)])]),
            vox.ModelDef('kiln_coal', 4, [('swims', [coal(False), coal(True)])])]
