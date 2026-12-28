"""Build 128-square sunlight masks, one byte of opacity per texel in CAST_* order.

With no arguments write the game's casts.dat. Further masks may be drawn
as 128 by 128 greyscale images, white where the light is blocked.
"""
from pathlib import Path
import sys
from PIL import Image

SIDE = 128


def round_mask():
    """Leave a solid heart and feather the outer third with a smoothstep."""
    result = bytearray()
    for y in range(SIDE):
        for x in range(SIDE):
            r = ((x + .5 - SIDE / 2) ** 2 + (y + .5 - SIDE / 2) ** 2) ** .5
            a = max(0, min(1, (SIDE / 2 - r) / (SIDE / 6)))
            result.append(round(255 * a * a * (3 - 2 * a)))
    return result


def build(paths):
    """Append optional extra masks in the order given on the command line."""
    data = round_mask()
    for path in paths:
        with Image.open(path) as im:
            if im.size != (SIDE, SIDE):
                raise ValueError(f"{path} must be {SIDE} by {SIDE}, saw {im.size}")
            data.extend(im.convert("L").tobytes())
    (Path(__file__).resolve().parents[1] / "data/casts.dat").write_bytes(data)


if __name__ == "__main__":
    build(sys.argv[1:])
