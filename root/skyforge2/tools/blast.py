"""Bake evolving lobes of fire and smoke for the combat sprite pass.

Each sample stores three byte-spaced channels premultiplied by coverage
in sixteenths, plus inverse coverage. Transparent pixels are zero. Fully
opaque samples are already display words. The same format is read on
the host and the machine. Use --sheet PATH to inspect the decoded frames.
"""
import argparse
from pathlib import Path
import numpy as np
from PIL import Image

SIDE = 64
FRAMES = 24
Y, X = (np.indices((SIDE, SIDE)) + .5) / (SIDE / 2) - 1
R = np.hypot(X, Y)
A = np.arctan2(Y, X)


def unit(x):
    """Clamp light or coverage, including values beyond the outline."""
    return np.clip(x, 0., 1.)


def paint(keys, t):
    """Sample an artist's ramp in linear display coordinates."""
    return np.stack([np.interp(t, np.linspace(0, 1, len(keys)), c) for c in zip(*keys)], axis=-1)


def turbulence(x, y, t):
    """Advect several intersecting ripples through the outer shell."""
    p = x * 9 + np.sin(5*y+t*9)
    q = y * 10 + np.cos(7*x-t*6)
    return (np.sin(p+t*5)*np.sin(q-t*4) + .55*np.cos(1.8*p-2*q+t*8)
            + .25*np.cos(3*p+2.4*q-t*6) + .18*np.sin(5*p-t*10)*np.cos(5*q))


def burst(frame, thorn=False):
    """A white shock, expanding clumps of flame, then rising cool ash."""
    t = frame / (FRAMES-1)
    spread = .19 + .63*(1-np.exp(-5*t))
    x, y = X/spread, Y/spread
    cloud = turbulence(x, y, t)
    shape = np.hypot(x, y) + .072*cloud
    edge = 1-shape
    light = .48-.3*y-.2*x
    for n in range(11):
        phi = (n*7 % 11)*2*np.pi/11 + .21*np.sin(n*71 + t*5)
        reach = (.52+.09*np.cos(n*31))*(1-.22*t)
        u, v = x-np.cos(phi)*reach, y-np.sin(phi)*reach+.09*t
        dist = np.hypot(u, v) + .047*cloud
        radius = .36+.1*np.sin(n*13+1)+.11*t
        lobe = radius-dist
        light = np.where(lobe > edge, .46-.48*(u+v)/radius, light)
        edge = np.maximum(edge, lobe)
    alpha = unit(.55+edge*6)*unit((1-t)*2.2)
    heat = 1.26 - 1.92*t - .52*shape + .24*cloud + .21*edge + .08*light
    ash = paint([(31,25,39),(54,46,60),(98,83,81),(149,125,109),(205,182,151)],
                unit(.34+.43*light+.13*cloud+.19*t))
    fire = paint([(81,35,35),(174,48,25),(239,81,24),(255,153,24),
                  (255,220,71),(255,252,186),(255,255,255)], unit(heat))
    if thorn:
        ash = paint([(16,12,28),(44,33,56),(84,74,102),(136,111,157)],
                    unit(.24+.38*light+.1*cloud+.13*t))
        fire = paint([(59,13,95),(115,18,193),(219,41,249),(252,92,245),
                      (208,162,255),(238,216,255),(255,255,255)], unit(heat))
    rgb = ash + (fire-ash)*unit((heat+.035)*6)[..., None]
    if frame < 4:
        rays = (np.maximum(0, np.cos(A*9 + .6) + .2*np.sin(A*19))**10
                + .65*np.maximum(0, np.cos(A*5-.8))**15)
        glow = unit((1-R)**2 + rays*unit(1-R)*1.7 + np.exp(-np.abs(Y)*108)*unit(1-R)*1.4)
        alpha = np.maximum(alpha, glow*(1-t*6))
        flash = [(117,18,220),(249,140,255)] if thorn else [(255,92,10),(255,224,92)]
        rgb = np.maximum(rgb, paint(flash+[(255,255,255)], glow*(1-t*6)))
    return rgb, alpha


def ring():
    """A ragged, sand-coloured annulus with a lit leading edge."""
    r = R + .045*turbulence(X, Y, .3)
    return (paint([(132,90,66),(251,209,148),(255,241,203)], unit((r-.54)*3)),
            .83*unit(1-abs(r-.76)*5) * unit((1-R)*9))


def exhaust(warm):
    """A hot core, reflected colour and a narrow diffraction streak."""
    glow = np.exp(-4*R) + np.exp(-18*np.abs(Y))*unit(1-R)*.45
    tint = [(226,39,9),(255,148,23)] if warm else [(35,51,248),(53,198,255)]
    if warm == 2:
        tint = [(104,8,239),(235,48,255)]
    return paint(tint+[(255,254,219),(255,255,255)], glow), unit((glow-.02)*2.25)


def encode(rgb, alpha):
    """Keep channels byte-separated in the order used by the span mixer."""
    r, g, b = np.moveaxis(np.rint(rgb / 17).astype(np.uint32), -1, 0)
    k = np.rint(alpha*16).astype(np.uint32)
    word = ((r | b << 8 | g << 16)*k + 0x080808) | ((16-k) << 24)
    return np.where(k == 0, 0, np.where(k == 16, r | g << 4 | b << 8, word)).astype('<u4')


def proof(atlas, out):
    """Decode on a muted blue-grey background at three times game size."""
    sheet = Image.new('RGB', (6*SIDE, ((len(atlas)+5)//6)*SIDE), '#50637a')
    for i, w in enumerate(atlas):
        keep = w >> 24
        clean = []
        for high, low, bg in [(0,0,5),(16,4,6),(8,8,7)]:
            c = np.where(keep, ((w >> high & 255)+bg*keep) >> 4, w >> low & 15)
            clean.append(np.where(w, c, bg)*17)
        image = Image.fromarray(np.stack(clean, axis=-1).astype(np.uint8))
        sheet.paste(image, (i%6*SIDE, i//6*SIDE))
    sheet.resize((sheet.width*3, sheet.height*3), Image.Resampling.NEAREST).save(out)


def main():
    """Write the fixed-layout catalogue and an optional proof."""
    parser = argparse.ArgumentParser()
    parser.add_argument('--sheet')
    parser.add_argument('--out', default=Path(__file__).resolve().parents[1]/'data'/'blast.dat')
    args = parser.parse_args()
    raw = [burst(i) for i in range(FRAMES)] + [ring(), exhaust(False), exhaust(True)]
    raw.extend([exhaust(2)] + [burst(i, True) for i in range(FRAMES)])
    atlas = [encode(*frame) for frame in raw]
    Path(args.out).write_bytes(b''.join(w.tobytes() for w in atlas))
    if args.sheet:
        proof(atlas, args.sheet)


if __name__ == '__main__':
    main()
