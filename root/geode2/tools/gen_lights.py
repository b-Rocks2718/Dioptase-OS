"""Writes lights.c: the colours of light of every world (lights.py), and the curves
that turn distance and light in the air into brightness.

    python3 tools/gen_lights.py

Brightness is reckoned in 0..255 of what the screen shows, which is about even to the
eye; so light falls off almost evenly here, not with the square of the distance.
"""
from pathlib import Path

import lights
from blocks import HUES

# In the order of worldkit/marks.py, WORLDS.
WORLDS = ["island", "underwood", "sea", "drift", "works", "hush", "sampler", "red", "opal", "black", "sky", "meadow", "hearts"]
ALSO = {"sampler": "underwood", "sky": "black", "hearts": "meadow"}


def rgb(c):
    """0xRRGGBB of three numbers 0..1."""
    r, g, b = (min(255, max(0, round(v * 255))) for v in c)
    return "0x%02X%02X%02X" % (r, g, b)


def table(kind, name, values, comment):
    """One C array."""
    rows = [", ".join(str(v) for v in values[i:i + 16]) for i in range(0, len(values), 16)]
    return "/* %s */\n%s %s[%d] = {\n  %s\n};\n" % (comment, kind, name, len(values), ",\n  ".join(rows))


def lamp(d):
    """The player's lamp at a distance of d blocks: a pool of light with a soft edge at
    14, and beyond it a breath of light in which one can still guess large things."""
    pool = 222 * max(0, 1 - (d / 14) ** 2) ** 1.25 / (1 + .5 * (d / 7) ** 2)
    breath = 38 * max(0, 1 - (d / 31) ** 2)
    return pool + breath * min(1, d / 10)


def main():
    """Everything into one file."""
    out = ["/* Written by tools/gen_lights.py. Do not edit. */", '#include "geo.h"', '#include "air.h"', ""]
    out.append(table("int", "light_hues", [round(v * 256) for h in HUES for v in lights.HUES[h]],
                     "The sixteen hues of light, red green blue, 256 for all of the channel."))
    rows = []
    for w in WORLDS:
        fog, over, dark = lights.WORLDS[ALSO.get(w, w)]
        rows.append("  {%s, %s, {%d, %d, %d}}," % (rgb(fog), rgb(dark), *(round(v * 256) for v in over)))
    out.append("/* The air of each world, awake and asleep, and its light from above. */\n"
               "struct WorldAir world_air[%d] = {\n%s\n};\n" % (len(WORLDS), "\n".join(rows)))
    out.append(table("unsigned char", "curve_lamp", [round(lamp(i / 8)) for i in range(256)],
                     "The player's lamp by eighths of a block."))
    out.append(table("unsigned char", "curve_glow", [min(255, round(250 * (i / 62) ** .9)) for i in range(64)],
                     "Glow at a corner."))
    out.append(table("unsigned char", "curve_sun", [0] + [round(238 * .865 ** (15 - i)) for i in range(1, 16)],
                     "Sun in the air."))
    faces, opens = (1, .8, .66, .55), (.5, .66, .83, 1)
    out.append(table("unsigned char", "curve_open", [round(255 * f * o) for f in faces for o in opens],
                     "What a face keeps of the light: top, two sides, bottom, each from a closed corner to an open one."))
    (Path(__file__).resolve().parents[1] / "lights.c").write_text("\n".join(out))


if __name__ == "__main__":
    main()
