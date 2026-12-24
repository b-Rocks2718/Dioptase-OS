#!/usr/bin/env python3
"""lookbook.py N [out.png] : draw everything in data/N.look with the game's own
renderer (tools/host/lookbook.c) and put the pages into one picture, twice their
size and with names. Single pages stay in build/lookbook-N/."""
import glob
import os
import subprocess
import sys
from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from play import build

here = os.path.dirname(os.path.abspath(__file__))
game = os.path.dirname(here)


def main():
    """Draw each host room, passing the title hanging plan only to kit zero."""
    n = sys.argv[1]
    out = os.path.join(game, 'build', 'lookbook-' + n)
    os.makedirs(out, exist_ok=True)
    for old in glob.glob(out + '/page-*'):
        os.remove(old)
    program = build(False, 'lookbook')
    positions = []
    if n == '0':
        from art0 import HANG
        positions = [str(value) for letter in HANG for value in letter]
    subprocess.check_call([program, game, n, out, *positions])
    pages = []
    for f in sorted(glob.glob(out + '/page-*.ppm')):
        im = Image.open(f)
        im = im.resize((im.width * 2, im.height * 2), Image.NEAREST)
        im.save(f[:-4] + '.png')
        sheet = Image.new('RGB', (im.width, im.height + 14), (24, 24, 24))
        sheet.paste(im, (0, 14))
        d = ImageDraw.Draw(sheet)
        d.text((4, 1), os.path.basename(f)[5:-4], fill=(255, 220, 80))
        notes = f[:-4] + '.txt'
        if os.path.exists(notes):
            for line in open(notes):
                x, y, name = line.split(None, 2)
                d.text((int(x) * 2 + 1, int(y) * 2 + 15), name.strip(), fill=(0, 0, 0))
                d.text((int(x) * 2, int(y) * 2 + 14), name.strip(), fill=(255, 255, 255))
        pages.append(sheet)
    cols = 2
    w, h = pages[0].width + 6, pages[0].height + 6
    book = Image.new('RGB', (w * cols, h * ((len(pages) + cols - 1) // cols)), (24, 24, 24))
    for i, p in enumerate(pages):
        book.paste(p, (i % cols * w, i // cols * h))
    target = sys.argv[2] if len(sys.argv) > 2 else os.path.join(out, 'book.png')
    book.save(target)
    print(target, book.size)


main()
