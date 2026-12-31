"""Umbra is a piece of night which folds up like cloth. Its hood has two long points
swept back from the eyes, repeated on the hands, the lantern cages and the hanging
folds which unfurl across the hall when all four lights have been swallowed."""
import numpy as np
import vox

INK = (.045, .03, .105)
FOLD = (.13, .08, .21)
RIM = (.36, .22, .48)
SILK = (.56, .47, .86)
FLAME = (1., .80, .22)
HOT = (1., .97, .72)
LIT = vox.GLOW_OWN


def hood(state):
    """Two luminous eyes can travel without their hood. The mouth is gold as it feeds."""
    c = vox.Canvas(17, 18, 21)
    if state:
        y = c.gy
        r = np.hypot(c.gx, c.gz)
        a = np.arctan2(c.gx, c.gz)
        rib = np.cos(7*a + .2*y)
        mantle = (r<7.6-.25*y+.6*rib) & (y<13) & (y>1.4+1.5*rib)
        c.fill_mask(mantle, INK)
        c.paint_mask(mantle & (rib>.3), FOLD)
        c.paint_mask(mantle & (y<2.7+1.5*rib), RIM)
        c.ellipsoid((0, 12, 1), (5.6, 5.8, 5.7), FOLD)
        c.ellipsoid((0, 11, 3), (4.7, 4.9, 4.5), INK)
        for s in (-1, 1):
            c.cone((s*3, 14, 0), (s*7.5, 20, -7), 3., .5, RIM)
            c.capsule((s*4, 10, 0), (s*7, 4, 3), 1.9, 1., FOLD)
            c.capsule((s*7, 4, 3), (s*5, 3, 6), 1., .6, SILK)
        if state == 2:
            c.ellipsoid((0, 7, 5), (3., 3., 3.), FLAME, glow=LIT)
            c.ellipsoid((0, 7, 7), (1.8, 2., 1.4), HOT, glow=LIT)
    for s in (-1, 1):
        c.capsule((s*1.3, 11, 7), (s*3, 13, 6), 1.05, .72, HOT, glow=LIT)
    return c


def lantern(on):
    """A hanging seed under a forked arch. The empty iron cage remains easy to find."""
    c = vox.Canvas(10, 10, 15)
    for s in (-1, 1):
        c.capsule((s*3.6, 0, 0), (s*3.6, 10, 0), .8, .85, RIM)
        c.capsule((s*3.6, 10, 0), (0, 14, 0), .8, 1., SILK, glow=LIT)
    c.cylinder((0, 0, 0), (0, 2, 0), 4., FOLD)
    c.ellipsoid((0, 7, 0), (2.8, 4., 2.8), FLAME if on else RIM, glow=LIT if on else 0)
    if on:
        c.paint_mask(np.broadcast_to((c.gy>5)&(c.gy<9), c.filled.shape), HOT, glow=LIT)
    return c


def palm(opened):
    """Three hooked fingers spread to reveal the trapped light in the palm."""
    c = vox.Canvas(17, 14, 17)
    c.cone((0, 0, 0), (0, 7, 0), 3., 5., FOLD)
    for i in (-1, 0, 1):
        q = (i*6., 14-abs(i), 1.)
        c.capsule((i*3, 5, 0), q, 2., 1.4, INK)
        c.capsule(q, (i*(6 if opened else 4), 11-abs(i), 5), 1.3, .55, SILK)
    c.ellipsoid((0, 6, 3), (3.4, 3.5, 2.6), FLAME if opened else RIM, glow=LIT if opened else 0)
    return c


def fold():
    """One rib of the canopy flares outward from a light to the crown of the dome."""
    c = vox.Canvas(24, 18, 32)
    x, y, z = c.gx, c.gy, c.gz
    width = 3 + y*.28
    hem = np.cos(2*x + y*.18)
    cloth = (np.abs(x)<width) & (np.abs(z+6-y*y/80+hem)<2.4)
    c.fill_mask(cloth, INK)
    c.paint_mask(cloth & (hem>.12), FOLD)
    c.paint_mask(cloth & (np.abs(x)>width-1.2), RIM)
    return c


def pool():
    """The safe pool of light has a scalloped golden border."""
    c = vox.Canvas(28, 28, 1)
    r = np.hypot(c.gx, c.gz)
    a = np.arctan2(c.gx, c.gz)
    c.fill_mask((r<13) & (r>11.3+np.cos(16*a)) & (c.gy<1), FLAME, glow=LIT)
    c.fill_mask((r<7) & (np.cos(8*a)>.86) & (c.gy<1), HOT, glow=LIT)
    return c


def build():
    """The remnant is the very same hood at half the original height."""
    return [vox.ModelDef('umbra_hood', 4, [('appears', [hood(i) for i in range(3)])]),
            vox.ModelDef('umbra_small', 8, [('flees', [hood(1), hood(2)])]),
            vox.ModelDef('umbra_lamp', 4, [('lit', [lantern(False), lantern(True)])]),
            vox.ModelDef('umbra_hand', 4, [('opens', [palm(False), palm(True)])]),
            vox.ModelDef('umbra_fold', 4, [('hangs', [fold()])]),
            vox.ModelDef('umbra_pool', 4, [('shines', [pool()])])]
