#!/usr/bin/env python3
"""stubfig.py NAME ...: write data/NAME.fig with plain blocks of the sizes in
tools/parts/NAME.txt, for as long as the painted parts are not there."""
import colorsys
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from packfig import Figures

here = os.path.dirname(os.path.abspath(__file__))


def spec(name):
    """The parts of a file: (name, width, height, joint x, joint y, text)."""
    out = []
    for line in open(os.path.join(here, 'parts', f'{name}.txt')):
        if line.strip() and line[0] != '#':
            n, w, h, x, y, text = line.split(None, 5)
            out.append((n, int(w), int(h), int(x), int(y), text.strip()))
    return out


def stub(name):
    f = Figures(name)
    kinds = sorted({n.split('-')[0] for n, *_ in spec(name)})
    for i, (n, w, h, x, y, _) in enumerate(spec(name)):
        yy, xx = np.mgrid[0:h, 0:w] + .5
        # A rounded block, lighter towards the end it points to, with a dot at its joint.
        d = np.maximum(abs(xx - w / 2) / (w / 2), abs(yy - h / 2) / (h / 2))
        r = np.hypot((xx - w / 2) / (w / 2), (yy - h / 2) / (h / 2))
        mask = (d * .5 + r * .5) < 1.02
        c = np.array(colorsys.hsv_to_rgb(kinds.index(n.split('-')[0]) / len(kinds), .5, .55 + .3 * (i % 2)))
        albedo = c * (.6 + .4 * xx / w)[..., None]
        albedo[np.hypot(xx - .5 - x, yy - .5 - y) < 1.6] = (.9, .9, .9)
        f.part(n, albedo, 6 * (1 - r) ** .5 if False else 6 * np.sqrt(np.clip(1.1 - d, 0, 1)), mask, (x, y))
    f.write()


if __name__ == '__main__':
    for name in sys.argv[1:] or ['all', *'1234567']:
        stub(name)
