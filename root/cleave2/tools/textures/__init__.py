"""The pictures of the wall materials, a module for each part of the game.

Every module has a dictionary TEXTURES: name -> (across, count, draw).

across 1:  `count` (1, 2 or 4) pictures of 64 x 64 texels, draw(v) returns
           variant v; the game mixes them.
across 2, 4, 8:  one pattern of across x across pictures; draw(0) returns all of
           it, 64 * across texels square, tiling at its edges. count is 1.

A picture is an array [row, column, 3] of numbers 0..1 as the display shows
them (gamma encoded), row 0 at the bottom. How many texels go to a metre is up
to the material that uses it: see materials.py. A PNG named NAME.png in
tools/art (with across > 1 of 64 * across texels, else count pictures side by
side) replaces what the module draws.
"""
