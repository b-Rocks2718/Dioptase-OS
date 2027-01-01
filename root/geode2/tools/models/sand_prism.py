"""Light through opal. Six folded petals surround a floating eye. In the split each
petal has an eye of its own. Only one can keep the light from reaching the floor."""
import math
import numpy as np
import vox

SPECTRUM = [(1., .23, .24), (1., .47, .11), (1., .94, .29),
            (.19, 1., .57), (.13, .69, 1.), (.76, .33, 1.)]
PEARL = (.98, .91, 1.)
INDIGO = (.22, .16, .37)
GOLD = (1., .80, .17)
SILVER = (.65, .85, .97)
LIT = vox.GLOW_OWN


def eye(opened):
    """The light is suspended between opposed pyramids of coloured facets."""
    # Keep the outer facets close to the actual striking radius. The renderer walks
    # every empty column between a wing and the pupil on oblique views.
    c = vox.Canvas(18, 18, 18)
    c.gx *= 1.5
    c.gz *= 1.5
    c.gy *= 1.5
    for i, colour in enumerate(SPECTRUM):
        a = math.pi*i/3
        x, z = math.cos(a), math.sin(a)
        d = 10 if opened else 8
        for s in [-1, 1]:
            c.cone((x*d, 14, z*d), (x*3, 14+s*13, z*3), 2.3, .6, colour, glow=LIT)
    c.ellipsoid((0, 14, 0), (7., 7., 7.), PEARL, glow=LIT)
    disk = np.hypot(c.gx, c.gy-14)
    c.paint_mask((disk<6) & (c.gz>0), GOLD if opened else INDIGO, glow=LIT if opened else 0)
    c.paint_mask((disk<3) & (c.gz>0), PEARL if opened else SILVER, glow=LIT)
    return c


def pane(turned):
    """A pivoted oval in a fork of black metal, with a stripe to show the angle."""
    c = vox.Canvas(12, 6, 16)
    c.gx *= 1.22
    c.gz *= 1.34
    c.gy *= 1.28
    for s in [-1, 1]:
        c.capsule((s*6, 1, 0), (s*6, 10, 0), .85, 1., INDIGO)
    c.round_box((0, 1, 0), (7, 1, 3), .65, INDIGO)
    c.ellipsoid((0, 10, 0), (6.4, 8.6, 1.7), GOLD if turned else PEARL, glow=LIT)
    c.paint_mask(np.hypot(c.gx, (c.gy-10)*.72)<4.8, (.25, .50, .76))
    c.paint_mask(np.abs(c.gx-(c.gy-10)*.48)<1., GOLD if turned else SILVER, glow=LIT)
    return c


def splinter(i):
    """A coloured kite with two swept wings and the same pupil as the undivided eye."""
    c = vox.Canvas(14, 12, 17)
    colour = SPECTRUM[i]
    c.cone((0, 10, 0), (0, 0, 0), 4.5, .4, colour, glow=LIT)
    c.cone((0, 10, 0), (0, 16, 0), 4.5, .4, colour, glow=LIT)
    for s in [-1, 1]:
        c.cone((s*3, 7, 0), (s*6.4, 15, -3), 1.8, .5, colour, glow=LIT)
    c.ellipsoid((0, 10, 3.5), (3., 2., 1.6), PEARL, glow=LIT)
    c.ellipsoid((0, 10, 4.6), (1.2, 1.5, 1.), INDIGO)
    return c


def shade():
    """The pointed silhouette extends behind the real kite."""
    c = vox.Canvas(18, 24, 1)
    c.fill_mask((np.abs(c.gx) + np.abs(c.gz)*.56 < 6.8) & (c.gy<1), (.065, .035, .11))
    return c


def image(opened):
    """An inverted eye whose point comes almost up to the underside of the glass."""
    c = vox.Canvas(16, 16, 12)
    c.cone((0, 3, 0), (0, 12, 0), 6., .7, SILVER, glow=LIT)
    for i, colour in enumerate(SPECTRUM):
        a = math.pi*i/3
        c.capsule((0, 3, 0), (7*math.cos(a), 9, 7*math.sin(a)), 1., 1.2, colour, glow=LIT)
    c.ellipsoid((0, 9, 0), (4., 2.5, 4.), GOLD if opened else PEARL, glow=LIT)
    return c


def build():
    """The order of the kites is also the order of their six attacks."""
    return [vox.ModelDef('prism_eye', 4, [('iris', [eye(False), eye(True)])]),
            vox.ModelDef('prism_pane', 4, [('turn', [pane(False), pane(True)])]),
            vox.ModelDef('prism_kite', 4, [('hue', [splinter(i) for i in range(6)])]),
            vox.ModelDef('prism_shade', 4, [('shade', [shade()])]),
            vox.ModelDef('prism_image', 4, [('iris', [image(False), image(True)])])]
