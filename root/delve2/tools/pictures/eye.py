"""Somebody who bends down to the round window of the playroom: skin with an opening in it, the ball
behind that, which turns, and the same skin with its lids shut. Only ever append here.
"""
import numpy as np
from .paint import Brush, X, Y, mix, ramp, tile, tone

# Along the lids from corner to corner, -1 .. 1, and how far each lid is from the line between them.
ALONG = (X-64)/51.
ARCH = np.clip(1-ALONG**2, 0, 1)
UPPER = 65-27*ARCH**.72+3.5*ALONG
LOWER = 65+16*ARCH**.85+3.5*ALONG
SHUT = 65+13*ARCH**.8+3.5*ALONG


def near(row, width):
    """How close each texel is to a line across the picture, 1 on it, 0 at `width` from it."""
    return np.clip(1-abs(Y-row)/width, 0, 1)*(abs(ALONG) < 1.02)


def hairs(b, roots, length, spread, up):
    """Lashes or a brow: a short bent stroke from each root (x, y)."""
    out = np.zeros((128, 128))
    for x, y in roots:
        lean = (x-64)/51*spread+b.rng.uniform(-.12, .12)
        size = length*b.rng.uniform(.75, 1.1)
        for k in np.linspace(0, 1, 26):
            px = x+lean*size*k*(.6+.4*k)
            py = y-up*size*k*(1-.25*k)
            out = np.maximum(out, np.clip(1.25-np.hypot(X-px, Y-py)/(1.15-.7*k), 0, 1))
    return out


def skin(b):
    """Cheek, socket and forehead, dark towards the edge of the window where the lamp does not reach."""
    far = np.hypot(X-64, Y-68)/64
    f = .74+.075*b.n(5)+.045*b.n(15)+.03*b.n(48)-.42*far**2.4
    f -= .16*np.exp(-((X-17)/13.)**2-((Y-70)/17.)**2)
    # The socket lies deeper than the brow over it and the cheek under it.
    f += .10*np.exp(-((Y-20)/9.)**2)+.09*np.exp(-((Y-101)/12.)**2)-.13*np.exp(-((Y-40)/8.)**2)*(abs(ALONG) < 1.1)
    a = ramp('160908 3d1d16 7a4432 b2755a d8a385 ecc3a4', np.clip(f, 0, 1))
    for row, width, much in ((UPPER-10.5, 2.4, .62), (LOWER+8.5, 2.2, .34), (LOWER+13.5, 1.8, .18)):
        a = mix(a, a*.42, near(row, width)*much)
        a = mix(a, a*1.22, near(row+3, 2.2)*much*.6)
    brow = [(x, 23-9*(1-((x-66)/50.)**2)+b.rng.uniform(-2.6, 2.6)) for x in np.linspace(20, 112, 64)]
    return mix(a, ramp('1d0f0b 3a2118', .5+.2*b.n(30)), hairs(b, brow, 11, .95, .35)*.85)


def paintings():
    """Yield the lids with a hole between them, the ball with its iris, and the lids shut."""
    b = Brush(91)
    a = skin(b)
    hole = (Y > UPPER+1) & (Y < LOWER-1) & (abs(ALONG) < 1)
    a = mix(a, ramp('d99683 f0b8a4', .5+.2*b.n(25)), near(LOWER+.5, 3.0)*.85)
    a = mix(a, np.zeros((128, 128, 3))+[24, 10, 8], near(UPPER-.3, 2.6))
    lashes = [(x, np.interp(x, X[0], UPPER[0])+1) for x in np.linspace(18, 111, 27)]
    a = mix(a, np.zeros((128, 128, 3))+[16, 8, 7], hairs(b, lashes, 13, .8, 1))
    under = [(x, np.interp(x, X[0], LOWER[0])) for x in np.linspace(30, 104, 17)]
    a = mix(a, np.zeros((128, 128, 3))+[38, 18, 14], hairs(b, under, 5, .8, -1)*.7)
    yield tile('eye_lids', np.where(hole[..., None], 0, a), 0, hole)

    b = Brush(92)
    r, turn = np.hypot(X-64, Y-66), np.arctan2(Y-66, X-64)
    white = ramp('8d7a70 cfc3b4 f3ece0', np.clip(1.05-r/92+.03*b.n(20)-.2*np.clip((58-Y)/20., 0, 1), 0, 1))
    # Veins that come in from both corners and thin out towards the middle.
    veins = np.zeros((128, 128))
    for side in (-1, 1):
        for k in range(7):
            y0, bend, wave = b.rng.uniform(44, 88), b.rng.uniform(-9, 9), b.rng.uniform(0, 6)
            s = (X-64)*side
            line = y0+bend*(s-24)/40+2.2*np.sin(s/5+wave)
            veins = np.maximum(veins, np.clip(1-abs(Y-line)/.9, 0, 1)*np.clip((s-26)/26, 0, .8))
    white = mix(white, np.zeros((128, 128, 3))+[176, 58, 48], veins*.75)
    fibre = .5+.17*np.sin(turn*31+2.4*b.n(9))+.13*np.sin(turn*67+b.n(20))+.12*b.n(40)-.25*np.clip((r-13)/9, 0, 1)
    iris = ramp('0b2621 1c5a4b 3f8f74 8fc59a d7d79a', np.clip(fibre+.28*np.exp(-((r-10)/3.)**2), 0, 1))
    iris = mix(iris, iris*.18, np.clip((r-19.5)/3, 0, 1))
    a = mix(white, iris, np.clip(23-r, 0, 1))
    a = mix(a, np.zeros((128, 128, 3))+[4, 4, 7], np.clip(9.6-r+.5*b.n(12), 0, 1))
    # What it is looking at: two small windows with light in them.
    for x in (57, 65):
        a = mix(a, np.zeros((128, 128, 3))+[255, 196, 104], (abs(X-x-1.5) < 2.6) & (abs(Y-63) < 2.6) & (abs(X-x-1.5) > .4))
    a = mix(a, np.zeros((128, 128, 3))+255, np.clip(4.4-np.hypot((X-75)/1.2, Y-55), 0, 1))
    yield tile('eye_ball', a, np.where((r < 10) & (a.sum(-1) < 90), 0, 16))

    b = Brush(91)
    a = skin(b)
    lid = (Y > UPPER-6) & (Y < SHUT) & (abs(ALONG) < 1)
    a = mix(a, tone(a*1.12, 5), lid*.8)
    a = mix(a, np.zeros((128, 128, 3))+[22, 10, 8], near(SHUT, 2.4))
    lashes = [(x, np.interp(x, X[0], SHUT[0])) for x in np.linspace(18, 111, 27)]
    a = mix(a, np.zeros((128, 128, 3))+[16, 8, 7], hairs(b, lashes, 12, .7, -1))
    yield tile('eye_shut', a, 0)
