"""Draws the wall materials and writes data/walls.dat.

    python3 tools/gentex.py [preview.png] [name ...]

File layout, little endian, as src surf.c reads it: magic "CLW2", number of
pictures, number of textures, 0; 96 textures of 4 words (first picture, across,
count, 0); 4096 bytes of blue noise, the dither pattern baked into every lit wall;
then the pictures, 64 x 64 texels as RGB565 half words, bottom row first.

What it drew is noted in tools/walls.json for carve.py: the number and mean colour
of each texture. See textures/__init__.py for how to add one.
"""
import importlib
import json
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
N = 64
MAX_TEXTURES, MAX_PICTURES = 96, 320
MODULES = ["idle", "hotel", "wheel", "station", "kernel", "hub", "pictures"]


def blue_noise(n=N, sigma=1.5):
    """Void-and-cluster ranking of an n x n torus, as bytes 0..255."""
    rng = np.random.default_rng(20)
    d = np.minimum(np.arange(n), n - np.arange(n)).astype(float)
    kernel = np.exp(-(d[:, None] ** 2 + d[None, :] ** 2) / (2 * sigma * sigma))
    count = n * n
    pattern = np.zeros((n, n), bool)
    energy = np.zeros((n, n))

    def flip(y, x, sign):
        pattern[y, x] = sign > 0
        energy[:] += sign * np.roll(np.roll(kernel, y, 0), x, 1)

    first = count // 10
    for i in rng.permutation(count)[:first]:
        flip(i // n, i % n, 1)
    while True:
        tight = np.argmax(np.where(pattern, energy, -1))
        flip(tight // n, tight % n, -1)
        loose = np.argmin(np.where(pattern, 1e9, energy))
        flip(loose // n, loose % n, 1)
        if tight == loose:
            break
    rank = np.zeros((n, n), int)
    saved, saved_energy = pattern.copy(), energy.copy()
    for r in range(first - 1, -1, -1):
        i = np.argmax(np.where(pattern, energy, -1))
        rank[i // n, i % n] = r
        flip(i // n, i % n, -1)
    pattern[:], energy[:] = saved, saved_energy
    for r in range(first, count):
        i = np.argmin(np.where(pattern, 1e9, energy))
        rank[i // n, i % n] = r
        flip(i // n, i % n, 1)
    return (rank * 256 // count).astype(np.uint8)


def from_file(name, across, count):
    """The picture of a texture from tools/art, or None."""
    path = os.path.join(HERE, "art", name + ".png")
    if not os.path.exists(path):
        return None
    from PIL import Image
    img = np.asarray(Image.open(path).convert("RGB")).astype(float) / 255
    want = (N * across, N * across * count)
    if img.shape[:2] != want:
        raise SystemExit("gentex: %s is %d x %d texels, expected %d x %d" % (path, img.shape[1], img.shape[0], want[1], want[0]))
    return [p[::-1] for p in np.split(img, count, axis=1)]


def all_textures():
    """(name, across, pictures as they lie in the file) of every module."""
    out = []
    for m in MODULES:
        if not os.path.exists(os.path.join(HERE, "textures", m + ".py")):
            continue
        for name, (across, count, draw) in importlib.import_module("textures." + m).TEXTURES.items():
            if across not in (1, 2, 4, 8) or count not in (1, 2, 4, 8) or (across > 1 and count > 1):
                raise SystemExit("gentex: texture %s: %d across and %d variants cannot be" % (name, across, count))
            whole = from_file(name, across, count) or [np.clip(draw(v), 0, 0.94) for v in range(count)]
            if whole[0].shape != (N * across, N * across, 3):
                raise SystemExit("gentex: texture %s drew %s" % (name, whole[0].shape))
            if across > 1:
                whole = [whole[0][y * N:(y + 1) * N, x * N:(x + 1) * N] for y in range(across) for x in range(across)]
            out.append((name, across, whole))
    return out


def main():
    noise = blue_noise()
    shift = np.roll(noise.astype(float) / 256, 17, 0)[..., None]
    textures = all_textures()
    npictures = sum(len(p) for _, _, p in textures)
    if len(textures) > MAX_TEXTURES or npictures > MAX_PICTURES:
        raise SystemExit("gentex: %d textures with %d pictures are more than there may be" % (len(textures), npictures))
    table = np.zeros((MAX_TEXTURES, 4), "<i4")
    notes = {}
    first = 0
    for i, (name, across, pictures) in enumerate(textures):
        table[i] = (first, across, len(pictures) if across == 1 else across * across, 0)
        notes[name] = {"number": i, "mean": [round(float(c), 4) for c in np.mean(pictures, axis=(0, 1, 2))]}
        first += len(pictures)
    with open(os.path.join(HERE, "../data/walls.dat"), "wb") as f:
        np.array([0x32574C43, npictures, len(textures), 0], "<i4").tofile(f)
        table.tofile(f)
        noise.tofile(f)
        for _, _, pictures in textures:
            for img in pictures:
                q = np.floor(img * np.array((31, 63, 31)) + shift).astype(int)
                q = np.clip(q, 0, (31, 63, 31))
                (q[..., 0] | q[..., 1] << 5 | q[..., 2] << 11).astype("<u2").tofile(f)
    with open(os.path.join(HERE, "walls.json"), "w") as f:
        json.dump(notes, f, indent=1)
        f.write("\n")
    print("gentex: %d textures, %d pictures" % (len(textures), npictures))
    if len(sys.argv) > 1:
        preview(sys.argv[1], [t for t in textures if len(sys.argv) == 2 or t[0] in sys.argv[2:]])


def preview(path, textures):
    """A sheet of what was drawn, a row of 4 x 4 pictures for each, repeated."""
    from PIL import Image
    rows = []
    for _, across, pictures in textures:
        if across == 1:
            row = np.concatenate([pictures[(x * 7 + y * 13 + ((x * y) >> 1)) % len(pictures)] for y in range(1) for x in range(8)], 1)
        else:
            whole = np.concatenate([np.concatenate(pictures[y * across:(y + 1) * across], 1) for y in range(across)], 0)
            row = np.tile(whole, (1, 8 // across, 1))
        rows.append(row[::-1])
    sheet = np.concatenate(rows, 0)
    Image.fromarray((np.clip(sheet, 0, 1) * 255).astype(np.uint8)).resize((sheet.shape[1] * 2, sheet.shape[0] * 2), 0).save(path)


if __name__ == "__main__":
    main()
