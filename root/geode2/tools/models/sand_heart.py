"""The heart of a geode: a cut stone in the shape of a heart that shines by itself, one for each
of the eight colours."""
import numpy as np
import vox

# Dark side, own colour, lit side, edge.
STONES = [
    ("green", (0.06, 0.52, 0.30), (0.16, 0.90, 0.46), (0.58, 1.00, 0.66), (0.94, 1.00, 0.90)),
    ("blue", (0.10, 0.24, 0.80), (0.20, 0.56, 1.00), (0.56, 0.86, 1.00), (0.94, 1.00, 1.00)),
    ("white", (0.58, 0.68, 0.86), (0.86, 0.92, 1.00), (0.98, 1.00, 1.00), (1.00, 1.00, 1.00)),
    ("yellow", (0.80, 0.44, 0.06), (1.00, 0.78, 0.18), (1.00, 0.94, 0.52), (1.00, 1.00, 0.90)),
    ("violet", (0.36, 0.12, 0.72), (0.66, 0.34, 1.00), (0.86, 0.66, 1.00), (1.00, 0.94, 1.00)),
    ("red", (0.62, 0.06, 0.10), (1.00, 0.22, 0.18), (1.00, 0.60, 0.44), (1.00, 0.94, 0.86)),
    ("opal", (0.80, 0.34, 0.62), (1.00, 0.62, 0.80), (0.70, 0.96, 0.92), (1.00, 1.00, 0.94)),
    ("black", (0.07, 0.07, 0.09), (0.20, 0.19, 0.25), (0.44, 0.42, 0.54), (0.86, 0.80, 1.00)),
]


def _heart(dark, own, lit, edge):
    c = vox.Canvas(24, 16, 24)
    x = c.gx / 9.4
    y = (c.gy - 11.6) / 9.0
    z = c.gz / 6.4
    # Two lobes above and a point below, thinner from front to back.
    f = (x * x + z * z * 1.1 + y * y - 1.0) ** 3 - x * x * y ** 3 - 0.1 * z * z * y ** 3
    c.fill_mask(np.broadcast_to(f < 0.0, c.filled.shape), own, glow=vox.GLOW_OWN)
    # Cut into flat faces: how a place lies to the light says which tone it has.
    wide = lambda m: np.broadcast_to(m, c.filled.shape)
    slope = -0.60 * x + 0.80 * y - 0.45 * np.abs(z)
    c.paint_mask(wide(slope > 0.30), lit)
    c.paint_mask(wide(slope < -0.34), dark)
    # The table of the cut, its ridges, and a glint.
    table = np.abs(x) + np.abs(y + 0.05) * 0.9
    c.paint_mask(wide((np.abs(table - 0.52) < 0.07) & (np.abs(z) > 0.3)), edge)
    c.paint_mask(wide((np.abs(np.abs(x) - 0.55 - 0.35 * y) < 0.05) & (y > 0.1)), edge)
    c.paint_mask(wide((np.abs(x + 0.52) < 0.15) & (np.abs(y - 0.50) < 0.12)), edge)
    return c


def build():
    return [vox.ModelDef("geode_heart", 16, [(n, [_heart(*tones)]) for n, *tones in STONES])]
