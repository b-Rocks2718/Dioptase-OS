"""Creatures of the sandbox that are made of the dark: the gloomling.

A drop of night with two pale eyes and a wisp for a tail. It draws itself long before it darts,
like a string before the arrow goes; when it has missed it hangs there with its eyes turned
round. One that has drunk light carries it in its belly.
"""
import math
import numpy as np
import vox

NIGHT = (0.10, 0.09, 0.17)
NIGHT_LIGHT = (0.22, 0.20, 0.36)
EDGE = (0.42, 0.36, 0.72)
EYE = (0.94, 0.98, 1.00)
WARM = (1.00, 0.84, 0.42)


def _gloomling(phase=0.0, long=0.0, eyes=1.0, fat=0.0, dizzy=None):
    """long: 0 a drop .. 1 drawn back into a streak; fat: how much light it has drunk."""
    c = vox.Canvas(22, 40, 26)
    y = 9.0 + 0.9 * math.sin(phase)
    r = 4.3 + 1.7 * fat
    s = c.sdf()
    s.ellipsoid((0.0, y, 0.0), (r * (1.0 - 0.38 * long), r * (1.0 - 0.32 * long), r + 3.0 * long))
    # The wisp: up and back while it hangs there, straight back when it is drawn long.
    pts = []
    for i in range(6):
        t = i / 5.0
        sway = 1.3 * math.sin(phase - t * 3.0) * t
        up = (r * 0.7 + 8.0 * t) * (1.0 - long)
        back = 2.0 * t + long * (r + 11.0 * t)
        pts.append((sway, y + up, -back))
    for i in range(5):
        r0 = (r * 0.62) * (1.0 - i / 5.0) + 0.5
        r1 = (r * 0.62) * (1.0 - (i + 1) / 5.0) + 0.4
        s.capsule(pts[i], pts[i + 1], r0, r1, k=1.4)
    # Two small wisps like hands below.
    for sx in (-1.0, 1.0):
        sw = 0.7 * math.sin(phase + sx)
        s.capsule((sx * r * 0.7, y - r * 0.5, 0.0), (sx * (r * 0.9 + sw), y - r * 1.2, -1.0 - 4.0 * long), 1.2, 0.5, k=1.2)
    m = c.fill_sdf(s, NIGHT)
    c.paint_mask(m & (c.gy > y + r * 0.25), NIGHT_LIGHT)
    c.paint_rim(EDGE, glow=vox.GLOW_OWN, min_exposed=4, mask=m)
    c.paint_near_point(pts[5], 1.8, EDGE, glow=vox.GLOW_OWN, mask=m)
    if fat > 0.0:
        c.paint_near_point((0.0, y - r * 0.45, r * 0.75), 2.0 + 1.2 * fat, WARM, glow=vox.GLOW_OWN, mask=m)
    fz = (r + 3.0 * long) * 0.86
    for sx in (-1.0, 1.0):
        ex = sx * r * 0.42 * (1.0 - 0.2 * long)
        if dizzy is None:
            c.ellipsoid((ex, y + 0.6, fz), (1.0 + 0.25 * eyes, 0.75 + 0.75 * eyes, 1.0), EYE, glow=vox.GLOW_OWN)
        else:
            # Its eyes roll: a small light that goes round where the eye was.
            a = dizzy * math.pi + (0.0 if sx > 0 else math.pi / 2)
            c.put(ex + 1.2 * math.cos(a), y + 0.6 + 1.2 * math.sin(a), fz, EYE, vox.GLOW_OWN)
            c.put(ex + 1.2 * math.cos(a), y + 0.6 + 1.2 * math.sin(a), fz + 1.0, EYE, vox.GLOW_OWN)
            c.put(ex - 1.2 * math.cos(a), y + 0.6 - 1.2 * math.sin(a), fz, EYE, vox.GLOW_OWN)
            c.put(ex - 1.2 * math.cos(a), y + 0.6 - 1.2 * math.sin(a), fz + 1.0, EYE, vox.GLOW_OWN)
    c.fill_interior(NIGHT)
    return c


def gloomling():
    """Everything a gloomling does."""
    tau = math.tau
    return vox.ModelDef("gloomling", 16, [
        ("hover", [_gloomling(i * tau / 4) for i in range(4)]),
        ("draw", [_gloomling(0.5, 0.35, 1.2), _gloomling(1.0, 0.7, 1.7), _gloomling(1.6, 1.0, 2.2)]),
        ("dart", [_gloomling(0.0, 0.8, 0.5), _gloomling(2.0, 0.9, 0.5)]),
        ("dizzy", [_gloomling(i * 1.5, 0.0, 1.0, dizzy=i / 4.0) for i in range(4)]),
        ("fat", [_gloomling(i * tau / 2, 0.0, 0.6, fat=1.0) for i in range(2)]),
    ])


def build():
    return [gloomling()]
