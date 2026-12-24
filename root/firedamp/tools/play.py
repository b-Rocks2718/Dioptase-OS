#!/usr/bin/env python3
"""play.py STRATUM 'SCRIPT' [-o DIR] [-c COLUMNS] [-w WIDTH] [-san]

Plays the game on this machine from a script (tools/host/play.c explains its
words) and makes PNG files of the pictures it takes, in build/play or DIR. The
pictures of a film, and all single ones if there are several, are also put into
one sheet. Stratum 0 is the title.

  play.py 1 'wait 60 shot start right 120 shot hall state'
  play.py 1 'chart map reach'
  play.py 1 'bot 7 20000' -san       with checks for bad memory accesses
"""
import glob
import hashlib
import os
import subprocess
import sys

from PIL import Image, ImageDraw

here = os.path.dirname(os.path.abspath(__file__))
game = os.path.dirname(here)
MARKS = {'lamp': (255, 200, 60), 'gate': (255, 120, 40), 'hearth': (255, 80, 20), 'foe': (255, 70, 90), 'nest': (255, 0, 120),
         'tally': (255, 240, 120), 'heart': (255, 90, 160), 'cache': (240, 170, 70), 'altar': (120, 255, 180), 'shrine': (120, 220, 255),
         'gift': (180, 160, 255), 'start': (255, 255, 255), 'tablet': (190, 190, 170), 'tube': (200, 200, 120), 'hint': (150, 200, 255)}


def build(san, main='play'):
    """Compile the game with the stand-ins for the machine and tools/host/<main>.c, if anything changed."""
    out = os.path.join(game, 'build', 'host-san' if san else 'host')
    os.makedirs(out, exist_ok=True)
    skip = {'plat.c', 'crew.c', 'input.c', 'sound.c', 'synth.c', 'voice.c', 'mix.c', 'main.c'}
    sources = [f for f in sorted(glob.glob(game + '/*.c')) if os.path.basename(f) not in skip]
    sources += [os.path.join(here, 'host', f + '.c') for f in ('plat_host', 'crew_host', 'input_host', 'sound_host', 'loops_host', 'path', 'eel', 'think', 'worlds', main)]
    headers = sorted(glob.glob(game + '/*.h') + glob.glob(here + '/host/*.h'))
    flags = ['-std=gnu11', '-O2', '-fwrapv', '-g', '-Wall', '-Wno-parentheses', '-Wno-unused-function', '-Wno-unused-parameter', '-Wno-format-truncation']
    if san:
        flags += ['-fsanitize=address,undefined', '-fno-sanitize=shift,alignment', '-fno-sanitize-recover=undefined']
    # What an object was made from is written down beside it. Times would not do: files copied from another tree keep theirs,
    # and an object that knows an older struct than the others is worse than none.
    common = hashlib.md5(' '.join(flags).encode())
    for h in headers:
        common.update(open(h, 'rb').read())
    objects, jobs, sums = [], [], {}
    for s in sources:
        o = os.path.join(out, os.path.basename(s)[:-2] + '.o')
        objects.append(o)
        whole = common.copy()
        whole.update(open(s, 'rb').read())
        sums[o] = whole.hexdigest()
        if not os.path.exists(o) or not os.path.exists(o + '.sum') or open(o + '.sum').read() != sums[o]:
            jobs.append((s, o))
    # At most two compilers at a time.
    running = []
    failed = False
    while jobs or running:
        while jobs and len(running) < 2:
            s, o = jobs.pop()
            if os.path.exists(o + '.sum'):
                os.remove(o + '.sum')
            running.append((subprocess.Popen(['gcc', *flags, '-c', '-o', o, s]), o))
        p, o = running.pop(0)
        if p.wait():
            failed = True
        else:
            with open(o + '.sum', 'w') as f:
                f.write(sums[o])
    if failed:
        sys.exit('play.py: the game does not compile')
    program = os.path.join(out, main)
    if not os.path.exists(program) or os.path.getmtime(program) < max(os.path.getmtime(o) for o in objects):
        if subprocess.call(['gcc', *flags, '-o', program, *objects, '-lm']):
            sys.exit('play.py: the game cannot be linked')
    return program


def label(im, notes):
    """Write the names of the things on a chart, and the characters' numbers on
    its edges. Names that would lie on each other move down."""
    d = ImageDraw.Draw(im)
    for k in range(16, im.width // 8, 16):
        d.text((k * 8 + 2, 0), str(k), fill=(255, 255, 255))
    for k in range(16, im.height // 8, 16):
        d.text((1, k * 8 + 1), str(k), fill=(255, 255, 255))
    taken = []
    for line in open(notes):
        x, y, kind, word, value, more = line.split()
        x, y = int(x), int(y)
        if kind in ('stamp', 'stampm', 'hang', 'wall', 'light'):
            d.rectangle((x - 1, y - 1, x + 1, y + 1), fill=(120, 200, 120))
            continue
        c = MARKS.get(kind, (220, 220, 220))
        d.ellipse((x - 2, y - 2, x + 2, y + 2), outline=c)
        text = word if kind == 'foe' else kind + (' ' + word if word != '-' else '') + (' ' + value if value != '0' or kind in ('lamp', 'altar', 'tally', 'gift', 'shrine', 'tablet', 'hint', 'way') else '')
        w = int(d.textlength(text))
        tx, ty = min(x + 4, im.width - w), y - 6
        while any(tx < bx + bw and bx < tx + w and abs(ty - by) < 9 for bx, by, bw in taken):
            ty += 9
        taken.append((tx, ty, w))
        d.text((tx + 1, ty + 1), text, fill=(0, 0, 0))
        d.text((tx, ty), text, fill=c)


def sheet(files, target, cols, width):
    """Put pictures side by side, named."""
    ims = [Image.open(f) for f in files]
    h = max(i.height * width // i.width for i in ims) + 14
    rows = (len(ims) + cols - 1) // cols
    book = Image.new('RGB', (cols * (width + 4), rows * h), (20, 20, 20))
    d = ImageDraw.Draw(book)
    for k, (f, im) in enumerate(zip(files, ims)):
        x, y = k % cols * (width + 4), k // cols * h
        d.text((x + 3, y + 1), os.path.basename(f)[:-4], fill=(255, 220, 80))
        im = im.convert('RGB').resize((width, im.height * width // im.width), Image.BOX if width < im.width else Image.NEAREST)
        book.paste(im, (x, y + 14))
    book.save(target)
    print(target, book.size)


def main():
    args = sys.argv[1:]
    out, cols, width, san = os.path.join(game, 'build', 'play'), 3, 480, False
    rest = []
    while args:
        a = args.pop(0)
        if a == '-o':
            out = args.pop(0)
        elif a == '-c':
            cols = int(args.pop(0))
        elif a == '-w':
            width = int(args.pop(0))
        elif a == '-san':
            san = True
        else:
            rest.append(a)
    if len(rest) != 2:
        sys.exit(__doc__)
    program = build(san)
    os.makedirs(out, exist_ok=True)
    for old in glob.glob(out + '/*.ppm') + glob.glob(out + '/*.png') + glob.glob(out + '/*.txt'):
        os.remove(old)
    script = open(rest[1]).read() if os.path.exists(rest[1]) else rest[1]
    result = subprocess.run([program, game, out, rest[0], script])
    pictures = []
    for f in sorted(glob.glob(out + '/*.ppm'), key=os.path.getmtime):
        im = Image.open(f)
        target = f[:-4] + '.png'
        if os.path.exists(f[:-4] + '.txt'):
            label(im, f[:-4] + '.txt')
            print(target, im.size)
        else:
            pictures.append(target)
        im.save(target)
        os.remove(f)
    if len(pictures) > 1:
        sheet(pictures, out + '/sheet.png', cols, width)
    elif pictures:
        print(pictures[0])
    sys.exit(result.returncode)


if __name__ == '__main__':
    main()
