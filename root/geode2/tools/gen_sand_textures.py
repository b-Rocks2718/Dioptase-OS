"""Build data/sand.dat, the pictures of the sandbox's blocks (sand_blocks.py), in the same
form and with the same palette as the story's textures.dat (gen_textures.py).

A picture that the story has is taken from there. The new ones are painted by
pictures/sand.py; what nobody has painted yet gets stripes in the block's `ink`, so that the
game can always be built.

    gen_sand_textures.py [--sheet PNG [NAME...]]     a sheet of all pictures, or of those
"""
import argparse
from pathlib import Path
import numpy as np
import gen_textures as story
import sand_blocks
from pictures.paint import RGB, KINDS, RAMPS, grid, beds, paint

try:
    from pictures import sand
except ImportError:
    sand = None

DATA = Path(__file__).resolve().parents[1]/"data"


def ramp_near(ink):
    """The family of inks whose middle tone is nearest to 0xRRGGBB."""
    want = np.array([(ink >> 16) & 255, (ink >> 8) & 255, ink & 255])/17
    names = list(RAMPS)
    middles = np.array([RGB[1+i*5+2] for i in range(len(names))])
    return names[int(((middles-want)**2).sum(axis=1).argmin())]


def stand_in(block, name, n):
    """A picture for a block that has none yet: soft beds of its ink, brighter spots if it glows."""
    x, y, u, v = grid(n)
    f = beds(u, v)
    tone = np.where(f < -.7, 1, np.where(f > .8, 3, 2))
    glow = np.where((f > 1.1), 2, 0) if block.glow else 0
    rgb, strength = paint(ramp_near(block.ink), tone, glow)
    strength = np.array(strength)
    if "cut" in block.flags:
        strength[(x.astype(int)//3+y.astype(int)//3) % 3 == 0] = -1
    if "clear" in block.flags and "cut" not in block.flags:
        edge = (x < 1) | (y < 1) | (x > n-1) | (y > n-1)
        strength = np.where(edge | ((x+y).astype(int) % 7 == 0), strength, -1)
    return rgb, strength


def pictures():
    """Name, the light it is shown under, and the encoded texels, for every picture in order."""
    known = {name: (world, face) for name, world, face in story.pictures()}
    painted = 0
    missing = []
    for name in sand_blocks.pictures():
        if name in known:
            world, face = known[name]
            yield name, world, face
            continue
        block = next(b for b in sand_blocks.BLOCKS if b and name in (b.top, b.side, b.bottom))
        n = 16 if name.startswith("=") else 32
        drawn = sand.draw(name.lstrip("="), n) if sand else None
        if drawn is None:
            missing.append(name)
            drawn = stand_in(block, name, n)
        painted += 1
        rgb, strength = drawn
        assert rgb.shape == (n, n, 3) and strength.shape == (n, n), name
        yield name, "island", story.encode(rgb, strength, 1 if block.glow else 0)
    if missing:
        print("%d of %d new pictures are not painted yet: %s" % (len(missing), painted, " ".join(missing)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sheet", nargs="+")
    args = parser.parse_args()
    items = list(pictures())
    # The packing is the story's, with this list's places.
    story.blocks = sand_blocks
    path = DATA/"sand.dat"
    temp = path.with_suffix(".new")
    temp.write_bytes(story.pack(items))
    temp.replace(path)
    if args.sheet:
        some = args.sheet[1:]
        story.sheet([i for i in items if not some or i[0].lstrip("=") in some], args.sheet[0])


if __name__ == "__main__":
    main()
