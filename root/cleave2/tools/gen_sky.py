"""Turn tools/art/sky_NAME.png into the six faces of data/skyN.dat.

Run python3 tools/gen_sky.py NAME N with the same number used by Place.sky.
The panorama starts at east and runs northwards, with the zenith at the top.
The faces have the game's surface coordinates, including on the far sides of
the box, so there are no camera-dependent flips or rotations.
"""
import argparse
from pathlib import Path

import numpy as np
from PIL import Image

from gentex import MAX_TEXTURES, N

TOOLS = Path(__file__).resolve().parent
DATA = TOOLS.parent / "data"
SIDE = 224  # SKY_SIDE in surf.h
SIZE = (4 * SIDE, 2 * SIDE)
SAMPLES = 3  # Subdivide a texel near the poles, where longitudes crowd together.


def dither(path):
    """Read surf.c's blue noise after the CLW2 header and fixed texture table."""
    with path.open("rb") as f:
        header = f.read(16)
        if header[:4] != b"CLW2":
            raise ValueError(f"{path}: expected CLW2 magic, got {header[:4]!r}")
        f.seek(16 * MAX_TEXTURES, 1)  # Four little-endian words per texture.
        noise = np.fromfile(f, dtype=np.uint8, count=N * N)
    if noise.size != N * N:
        raise ValueError(f"{path}: expected {N*N} bytes of blue noise, got {noise.size}")
    i = np.arange(SIDE) % N
    return (noise.reshape(N, N)[np.ix_(i, i)] + 0.5) / 256


def sample(panorama, x, y, z):
    """Interpolate between texel centres, wrapping east and clamping at the poles."""
    w, h = SIZE
    u = np.arctan2(y, x) * (w / (2 * np.pi)) - 0.5
    v = np.clip(np.arctan2(np.hypot(x, y), z) * (h / np.pi) - 0.5, 0, h - 1)
    i, j = np.floor(u).astype(int), np.floor(v).astype(int)
    a, b = (u - i)[..., None], (v - j)[..., None]
    left, right = i % w, (i + 1) % w
    below = np.minimum(j + 1, h - 1)
    top = (1 - a) * panorama[j, left] + a * panorama[j, right]
    bottom = (1 - a) * panorama[below, left] + a * panorama[below, right]
    return (1 - b) * top + b * bottom


def face(panorama, direction, noise):
    """Average a small grid centred on each ray before dithering to 0x0BGR."""
    axis, negative = divmod(direction, 2)
    t = (np.arange(SIDE * SAMPLES) + 0.5) * (2 / (SIDE * SAMPLES)) - 1
    row, col = np.meshgrid(t, t, indexing="ij")
    # Columns run along the lower remaining axis, rows along the higher one.
    ray = [col, row]
    ray.insert(axis, -1 if negative else 1)
    rgb = sample(panorama, *ray).reshape(SIDE, SAMPLES, SIDE, SAMPLES, 3)
    rgb = rgb.mean(axis=(1, 3))
    r, g, b = np.floor(rgb * (15 / 255) + noise[..., None]).astype(np.uint16).transpose(2, 0, 1)
    return (r | g << 4 | b << 8).astype("<u2")


def build(name, number):
    """Load one full sphere and write headerless faces in +x -x +y -y +z -z order."""
    source = TOOLS / "art" / f"sky_{name}.png"
    target = DATA / f"sky{number}.dat"
    if number < 0:
        raise ValueError(f"expected a nonnegative sky number for {source}, got {number}")
    with Image.open(source) as img:
        if img.size != SIZE:
            raise ValueError(f"{source}: expected {SIZE[0]} x {SIZE[1]}, got {img.width} x {img.height}")
        panorama = np.asarray(img.convert("RGB"))
    noise = dither(DATA / "walls.dat")
    with target.open("wb") as out:
        for direction in range(6):
            face(panorama, direction, noise).tofile(out)
    print(f"gen_sky: {source.name} -> {target.name}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("name", help="NAME in tools/art/sky_NAME.png")
    parser.add_argument("number", type=int, help="N in data/skyN.dat")
    args = parser.parse_args()
    try:
        build(args.name, args.number)
    except (OSError, ValueError) as error:
        parser.error(str(error))
