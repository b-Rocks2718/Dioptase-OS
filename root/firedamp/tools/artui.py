#!/usr/bin/env python3
"""Make data/ui with python3 tools/artui.py.

Fitting notes. Rectangles are (left, top, width, height) measured from each
plate's top left in 320 x 236 picture cells, except for the sprite notes.
One text column spans four cells, one line eight. Centre announcements at
(160, y) by placing their 300 x 56 plates at (10, y-28). The book uses y=46.

frame-map 320 x 236: chart (32,20,256,192), heading (32,8,256,8),
    legend (32,216,256,12). The sheet is dark blue-green.
frame-hearth 320 x 236: tag centres (34+36*col,24+28*row), 8 across by 3.
    Hook eyes are six cells above the centres. Caption (20,96,280,12).
    Ring about (76,168), from noon clockwise (76,128), (110,148),
    (110,188), (76,208), (42,188), (42,148). Slate (148,124,152,92).
    Each tag takes 16 x 16 cells. Place its sprite at (2*x-16,2*y-16).
frame-landing 288 x 164 at (16,36). Hook eyes at (72,34), (144,34),
    (216,34). Recesses centred at y=50. The sprite centres in screens.c
    are at y=48 here, giving screen-cell centres (88,84), (160,84), (232,84).
    Heading (24,6,240,10), names (24,71,240,10), explanation (32,83,224,33),
    ways (32,119,224,17), foot (32,139,224,9).
frame-belt 304 x 24 at (8,200): below that board, for small pictures 16 high
    and numbers with their middle at y = 212.
frame-bench 320 x 40 at (0,196). Recess i starts at x=8+19*(i%12),
    y=4+17*(i//12) for i in 0..23. Paint (x+1,y+1,15,13) and use the
    slate (240,4,74,32). Add bench-mark 21 x 19 at (x-2,y-2), i.e.
    (x-2,196+y-2) onscreen. Its middle (3,3,15,13) stays clear.
frame-panel 200 x 150: place at (60,44), text (16,20,168,112).
frame-text 280 x 72: text (16,12,248,48). Suggested origin (20,148).

Sprite pixels (640 x 480). Put lantern-1 32 pixels below lantern-0. Draw the
glass backing and live flame UNDER the sprites in the clear (8,16,16,36),
x8..23, y16..51 with the wick at (15,51). The pointer aims at (15,15).
The arrow points right.
"""
import os
from pathlib import Path

# Bound the palette fitter even on hosts with a larger default BLAS pool.
for lib in ('OPENBLAS', 'OMP', 'MKL'):
    os.environ[lib+'_NUM_THREADS'] = '1'

import numpy as np

import boards
import pack
from art0 import EXPOSURE, GRADE, glows
from badges import MARKS, tally
from enamel import equipment, landing_gifts, prices
from inscriptions import messages, verses
from packui import PackUi
from punches import alphabet


def add_sprite(ui, name, im):
    """Reject translucent edges instead of silently flattening them."""
    pixels = np.asarray(im)
    if np.any(pixels % 17) or not np.isin(pixels[..., 3], [0, 255]).all():
        raise ValueError(f'Non-12-bit enamel or partial alpha in {name}')
    ui.icon(name, pixels[..., :3]/255, pixels[..., 3] > 0)


def main():
    """Keep the distinct sprite, tile and lit plate palettes separate."""
    ui = PackUi()
    ui.font(dict(alphabet()), (1/15, 0, 1/15))
    for name, im in equipment():
        add_sprite(ui, name, im)
    for i in range(len(MARKS)):
        add_sprite(ui, f'tally-{i}', tally(i))
    for name, im in landing_gifts():
        add_sprite(ui, name, im)
    for name, im in prices():
        add_sprite(ui, name, im)
    for name, light in messages():
        ui.plate(name, light, add=True)
    for name, light in verses():
        ui.plate(name, light, add=True)
    for name, light in glows(pack.Pack(exposure=EXPOSURE, grade=GRADE)):
        ui.plate(name, light, add=True)
    ui.plate('frame-map', *boards.chart())
    ui.plate('frame-hearth', *boards.hearth())
    ui.plate('frame-panel', *boards.panel())
    ui.plate('frame-text', *boards.panel(True))
    ui.plate('frame-landing', *boards.landing())
    ui.plate('frame-belt', *boards.belt())
    ui.plate('frame-bench', *boards.bench())
    ui.plate('bench-mark', boards.selection(), add=True)
    target = Path(__file__).resolve().parents[1] / 'data' / 'ui'
    print(target, ui.write(target), 'bytes,', len(ui.icons), 'icons,', len(ui.plates), 'plates')


if __name__ == '__main__':
    main()
