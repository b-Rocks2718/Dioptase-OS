#!/usr/bin/env python3
"""Proof data/ui and data/0.look with python3 tools/uibook.py.

Build the lookbooks when missing or stale. Output is in build/uibook/.
Each plate gets a whole screen. The icon and inscription sheets are proofs
for comparison. Only the play mock-ups illustrate live sprite budgets.
The board filled to capacity is a fitting test, not a sprite allocation.
"""
from pathlib import Path
import struct
import subprocess
import sys
import textwrap

from art0 import HANG, LIGHT          # Bound the palette tools' thread pools first.
import pack
import numpy as np
from PIL import Image, ImageDraw, ImageColor

from boards import HOOKS, RING
from enamel import FIRES, plume
from packui import CLEAR, INK
from script import LINES

TOOLS = Path(__file__).resolve().parent
GAME = TOOLS.parent
BUILD = GAME / 'build'
DATA = GAME / 'data'
OUT = BUILD / 'uibook'
PAPER, AMBER, SAGE = '#feb', '#fc6', '#bfe'
FULL = (pack.WHITE+pack.LIGHT_FULL)//pack.STEP
# See struct Look. Two word tables, two signed byte tables, then the far
# palette and the four halfwords of ambient light precede the three curves.
CURVE_AT = 10*pack.COLOURS+256*4+4*2
SCRIPTS = {name: line for name, _, line in LINES}
OFFERS = ('gift-0', 'gift-1', 'gift-2', 'gift-3', 'heat', 'flame')
SAMPLES = [(8+19*col, 4+17*row) for row in range(2) for col in range(12)]


def check(ok, why):
    """A proof must fail loudly if a drawing drifts away from its interface."""
    if not ok:
        raise ValueError(why)


def kit(n):
    """Regenerate previews one at a time, also after changes to the host renderer."""
    home = BUILD / f'lookbook-{n}'
    last = home / ('page-0-title-lit.png' if n == 0 else 'page-9-fireside.tones')
    sources = [DATA/f'{n}.look', DATA/'noise', TOOLS/'lookbook.py',
               *TOOLS.glob('host/*.c'), *GAME.glob('*.h'), *GAME.glob('*.c')]
    if n == 0:
        sources.append(TOOLS/'art0.py')
    if not last.exists() or any(f.stat().st_mtime > last.stat().st_mtime for f in sources):
        subprocess.run([sys.executable, TOOLS/'lookbook.py', str(n)], check=True)
    return home


def unpack_name(name):
    """Read the fixed-size C label up to its terminator."""
    return name.split(b'\0')[0].decode('ascii')


def colour(words, ink=None):
    """Decode BGR nibbles, preserving transparency and the character colour."""
    rgba = np.empty((*words.shape, 4), dtype=np.uint8)
    rgba[..., :3] = (words[..., None] >> np.array([0, 4, 8]) & 15)*17
    rgba[..., 3] = np.where(words == CLEAR, 0, 255)
    if ink is not None:
        rgba[words == INK, :3] = ImageColor.getrgb(ink)
    return Image.fromarray(rgba)


class Book:
    """Read the shipped offsets, palette indices and masks afresh from data/ui."""

    def __init__(self):
        """Check all three sections, including the halves of both tile and lamp."""
        blob = (DATA/'ui').read_bytes()
        count, at, icons, start, letters = struct.unpack_from('<5i', blob)
        self.plates, self.icons = {}, {}
        for i in range(count):
            tag, w, h, add, tones, indices = struct.unpack_from('<16s2h3i', blob, at+i*32)
            name = unpack_name(tag)
            check(name not in self.plates, f'Duplicate plate name {name}')
            table = np.frombuffer(blob, '<u4', 256, at+i*32+tones)
            index = np.frombuffer(blob, np.uint8, w*h, at+i*32+indices).reshape(h, w)
            channels = (table[:, None] >> np.array([22, 12, 2]) & 255).astype(np.uint8)
            self.plates[name] = add, index != 0, channels[index]
        for i in range(icons):
            tag, address = struct.unpack_from('<16si', blob, start+i*20)
            name = unpack_name(tag)
            check(name not in self.icons, f'Duplicate icon name {name}')
            pixels = np.frombuffer(blob, '<u2', 32*32, start+i*20+address).reshape(32, 32)
            self.icons[name] = colour(pixels)
        self.font = np.frombuffer(blob, '<u2', 95*128, letters).reshape(95, 16, 8)
        check(not np.any(self.font[0] != CLEAR), 'Space must leave all pixels clear')
        for j, glyph in enumerate(self.font[1:], 33):
            ink = glyph == INK
            check(ink.any(), f'Character {chr(j)!r} has no ink')
            for y, x in np.argwhere(ink):
                check(0 < y < 15 and 0 < x < 7 and (glyph[y-1:y+2, x-1:x+2] != CLEAR).all(),
                      f'Missing keyline for {chr(j)!r} at ({x},{y})')
        window = np.vstack([np.asarray(self.icons[f'lantern-{i}']) for i in (0, 1)])
        check(not window[16:52, 8:24, 3].any(), 'Lamp metal covers the clear flame rectangle')
        check(len(self.icons) == 52 and len(self.plates) == 27, f'Expected 52 icons and 27 plates, got {icons} and {count}')
        check(len({self.icons[n].getchannel('A').tobytes() for n in OFFERS}) == len(OFFERS),
              'Two landing gifts have identical silhouettes')
        expected = {f'{kind}-{i}' for kind in ('place', 'boss') for i in range(1, 8)}
        expected.update('lamp-lit hearth-lit fire-out deep crucible good-morning'.split())
        expected.update('frame-text frame-map frame-panel frame-hearth frame-landing frame-bench bench-mark'.split())
        check(self.plates.keys() == expected, f'Mismatched plate names {self.plates.keys() ^ expected}')
        check(len({a.tobytes() for a in self.font}) == 95, 'Two font punches have the same shape')
        shapes = {self.icons[f'salt-{n}'].getchannel('A').tobytes() for n in range(8)}
        check(len(shapes) == 8, 'Two salts have identical outlines')
        tags = {self.icons[f'tally-{n}'].tobytes() for n in range(24)}
        check(len(tags) == 24, 'Two Stokers have identical tags')

    def say(self, im, line, row, col=None, ink=PAPER):
        """Typeset at tile origins, centring on the nearest tile by default."""
        if col is None:
            col = (80-len(line))//2
        check(0 <= col <= 80-len(line) and 0 <= row <= 57, f'Offscreen text at ({col},{row}) {line!r}')
        run = np.hstack([self.font[ord(c)-32] for c in line])
        label = colour(run, ink)
        im.paste(label, (col*8, row*8), label)

    def put(self, im, name, x, y):
        """Place an entire sprite at screen resolution."""
        icon = self.icons[name]
        im.paste(icon, (x, y), icon)


class Room:
    """A render before its final curve, plus the original screen for comparison."""

    def __init__(self, n, scene):
        """Reproduce the noise origin from shade_noise_row and compare every pixel."""
        base = BUILD / f'lookbook-{n}' / f'page-9-{scene}'
        raw = base.with_suffix('.tones').read_bytes()
        frame = raw[0]
        self.codes = np.frombuffer(raw, np.uint8, offset=1).reshape(236, 320, 3)
        self.curve = np.fromfile(DATA/f'{n}.look', np.uint8, 3*256, offset=CURVE_AT).reshape(3, 256)
        noise = np.fromfile(DATA/'noise', np.uint8).reshape(64, 64)
        y, x = np.ogrid[:236, :320]
        self.noise = noise[(y+frame*25) % 64, (x+8+frame*40) % 64, None]
        pixels = self.expose(self.codes)
        check(np.array_equal(pixels, np.asarray(Image.open(base.with_suffix('.ppm')))),
              f'{base} disagrees with its log-light capture. Rebuild the lookbook and check shade.c')
        self.picture = screen(pixels)

    def expose(self, codes):
        """Use the actual packed curve for this stratum and the game's rounding."""
        return ((self.curve[np.arange(3), codes]+self.noise) >> 4)*17

    def overlay(self, plate, x, y, *above):
        """Accumulate all layers in the game's light before the final exposure."""
        codes = self.codes.copy()
        for item, left, top in ((plate, x, y), *above):
            self.lay(codes, item, left, top)
        return screen(self.expose(codes))

    @staticmethod
    def lay(codes, plate, x, y):
        """Undo both logarithms before adding the light of an inscription or rim."""
        add, mask, art = plate
        h, w = mask.shape
        dest = codes[y:y+h, x:x+w]
        if add:
            light = np.exp2((dest.astype(float)-FULL)/16) + np.exp2((art.astype(float)-FULL)/16)
            art = np.clip(np.rint(FULL+16*np.log2(light)), 0, 255).astype(np.uint8)
        dest[mask] = art[mask]


def screen(pixels):
    """Double the game picture, leaving the kernel's bottom eight rows alone."""
    im = Image.new('RGB', (640, 480))
    im.paste(Image.fromarray(pixels).resize((640, 472), Image.NEAREST))
    return im


def sheet(frames, columns=2, gap=6):
    """Place same-size proofs on black gutters without resampling any pixels."""
    w, h = frames[0].size
    check(all(frame.size == (w, h) for frame in frames), 'Contact sheet needs equal-size frames')
    rows = (len(frames)+columns-1)//columns
    im = Image.new('RGB', ((w+gap)*columns-gap, (h+gap)*rows-gap), '#100e17')
    for i, frame in enumerate(frames):
        im.paste(frame, (i%columns*(w+gap), i//columns*(h+gap)))
    return im


def title():
    """Verify the actual stamp materials and a connected route to every coal."""
    look = (DATA/'0.look').read_bytes()
    count, pos = struct.unpack_from('<2i', look, CURVE_AT+768+17*4)
    stamps = {}
    for i in range(count):
        tag, w, h, cells, wall = struct.unpack_from('<16s2h2i', look, pos+28*i)
        stamps[unpack_name(tag)] = w, h, cells, wall
    check(stamps['chain'][:3] == (7, 12, 0) and stamps['chain'][3], 'Chain must repeat on the wall at pitch 12')
    for c, (x, y, pin) in zip('firedamp', HANG, strict=True):
        w, h, offset, _ = stamps['letter-'+c]
        check(30 <= w <= 38 and offset != 0, f'Invalid width or empty foreground for letter-{c}')
        mat = np.frombuffer(look, '<u2', w*h, offset).reshape(h, w) & 63
        check(np.isin(mat, [0, pack.MATERIALS['coal'], pack.MATERIALS['metal']]).all(),
              f'Unexpected material in letter-{c}')
        check(x+w <= 320 and y+h <= 236 and 0 <= pin < w, f'Invalid hanging position for letter-{c}')
        coal = set(zip(*np.nonzero(mat == pack.MATERIALS['coal'])))
        for u, v in LIGHT[c]:
            check((v, u) in coal, f'Ignition misses the bed of letter-{c} at {u},{v}')
        start = (0, LIGHT[c][0][0])
        check(start in coal, f'Vent of letter-{c} sealed over')
        todo = [start]
        coal.remove(start)
        while todo:
            j, i = todo.pop()
            for q in ((j-1, i), (j+1, i), (j, i-1), (j, i+1)):
                if q in coal:
                    coal.remove(q)
                    todo.append(q)
        check(not coal, f'Isolated coal in letter-{c} near {next(iter(coal), None)}')
    home = BUILD / 'lookbook-0'
    shaft = Image.new('RGB', (1024, 768))
    for j, key in enumerate('abcd'):
        shaft.paste(Image.open(home/f'page-8-vista-{key}.png'), (j%2*384, j//2*296))
    shaft.save(OUT/'shaft.png')
    stages = [Image.open(home/f'page-0-title-{state}.png') for state in ('cold', 'lit')]
    sheet(stages, 1).save(OUT/'title.png')
    return stages[1]


def sprites(book):
    """Arrange the whole sprite set on bright dust and on shaded rock."""
    dark = Image.open(BUILD/'lookbook-2/page-4-cave.png').crop((76, 8, 476, 248))
    bright = Image.open(BUILD/'lookbook-1/page-8-vista-a.png').crop((104, 206, 504, 446))
    pages = []
    for im in (dark, bright):
        for j in (0, 1):
            book.put(im, f'lantern-{j}', 4, 8+32*j)
        for j in range(8):
            book.put(im, f'salt-{j}', 44+40*j, 4)
        for j, form in enumerate(('jet', 'bomb', 'nova', 'lance', 'brazier', 'wisps')):
            book.put(im, 'form-'+form, 44+40*j, 44)
        for j, name in enumerate(('pointer', 'arrow', 'gate')):
            book.put(im, name, 284+40*j, 44)
        book.put(im, 'ember', 364, 4)
        for j, name in enumerate(('lamp-on', 'lamp-off')):
            book.put(im, name, 4+j*360, 84)
        for j in range(24):
            book.put(im, f'tally-{j}', 44+40*(j%8), 84+40*(j//8))
        for j, name in enumerate(OFFERS):
            book.put(im, name, 84+40*j, 204)
        pages.append(im)
    # Keep both native proofs above their enlargements for pixel comparison.
    proofs = Image.new('RGB', (800, 1212), '#100e17')
    proofs.paste(sheet(pages, gap=0))
    for j, im in enumerate(pages):
        proofs.paste(im.resize((800, 480), Image.NEAREST), (0, 246+486*j))
    proofs.save(OUT/'icons.png')


def typeset(book, rooms):
    """Set the entire script on rendered plates at a 78-character measure."""
    im = rooms[1].picture.copy()
    samples = ['ABCDEFGHIJKLMNOPQRSTUVWXYZ', 'abcdefghijklmnopqrstuvwxyz',
               '0123456789    00O0O   lI1Il   568S   B8   G6',
               ''.join(chr(i) for i in range(33, 127) if not chr(i).isalnum())]
    for i, sample in enumerate(samples):
        book.say(im, sample, 3+3*i, ink=PAPER if i%2 else AMBER)
    for j, key in enumerate(('cinder-name', 'slag-hearth', 'salt-lamp-3', 'damp-lamp-1', 'damp-end')):
        for i, line in enumerate(textwrap.wrap(SCRIPTS[key], 78)):
            book.say(im, line, 20+8*j+2*i)
    im.save(OUT/'font.png')
    row, page = 2, 0
    im = rooms[0].picture.copy()
    for _, _, text in LINES:
        lines = textwrap.wrap(text, 78)
        if row+2*len(lines) > 58:
            im.save(OUT/f'script-{page+1}.png')
            page, row = page+1, 2
            im = rooms[page % len(rooms)].picture.copy()
        for line in lines:
            book.say(im, line, row, 1)
            row += 2
        row += 1
    im.save(OUT/f'script-{page+1}.png')


def play(book, room, root):
    """A tile-aligned flame burns behind the two sprites. Ten sprites in all."""
    im = room.picture.copy()
    d = ImageDraw.Draw(im)
    d.rectangle((16, 24, 31, 59), '#112')
    plume(d, 23, 59, 14, 25 if root else 32, FIRES[1 if root else 0], 1)
    for j in (0, 1):
        book.put(im, f'lantern-{j}', 8, 8+32*j)
    book.put(im, 'salt-1' if root else 'salt-0', 48, 8)
    book.put(im, 'form-wisps' if root else 'form-jet', 84, 8)
    book.put(im, 'ember', 48, 40)
    book.say(im, '126' if root else '37', 6, 10, AMBER)
    for i in range(3):
        book.put(im, 'lamp-on' if i < (1 if root else 2) else 'lamp-off', 528+36*i, 8)
    book.put(im, 'pointer', 436 if root else 389, 226 if root else 298)
    book.put(im, 'arrow', 597, 255)
    text = SCRIPTS['root-tube-1' if root else 'cinder-hearth']
    lines = textwrap.wrap(text, 55 if root else 45)
    for i, line in enumerate(lines):
        book.say(im, line, 57-2*(len(lines)-i))
    im.save(OUT/('play-root.png' if root else 'play.png'))
    return im


def boards(book, plates):
    """Exercise the fitting notes with ordinary menu copy and the named owners."""
    im = plates['frame-hearth'].copy()
    for i, (x, y) in enumerate(HOOKS+RING):
        book.put(im, f'tally-{i%24}', 2*x-16, 2*y-16)
    book.say(im, 'Marl   /   An egg in an apron', 24, ink=AMBER)
    for j, line in enumerate(('At the hearth', '', 'Tam         A shovel', 'Ansa        An open hand',
                              'Corrie      A hare', 'Ilse        A kettle', 'Bram        A needle',
                              'Odd         Four dots', '', 'Six tallies on the ring.')):
        if line:
            book.say(im, line, 32+2*j, 39, AMBER if j == 0 else PAPER)
    im.save(OUT/'tallies.png')
    pause = plates['frame-panel'].copy()
    for i, label in enumerate(('At rest', 'Return to the shaft', 'Options', 'Leave')):
        book.say(pause, label, 19+6*i, ink=AMBER if i == 0 else PAPER)
    book.put(pause, 'arrow', 8*23, 24*8)
    pause.save(OUT/'pause.png')
    text = plates['frame-text'].copy()
    for j, line in enumerate(textwrap.wrap(SCRIPTS['salt-hearth'], 42)):
        book.say(text, line, 41+2*j)
    text.save(OUT/'tablet.png')
    chart = plates['frame-map'].copy()
    book.say(chart, 'CINDER GALLERIES', 2)
    book.say(chart, 'The shaft     *     Two lamps burning', 54, ink=SAGE)
    chart.save(OUT/'survey.png')
    return im


def landing(book, empty):
    """Set both rows of new gifts where screens.c hangs them, including a swing."""
    names = ('Dash', 'Puff', 'Burrow', 'Sail', 'Hotter fire', 'A larger flame')
    descriptions = ('Leap again in the air, on nothing but steam.', 'Your spits and specials do more harm.')
    pages = []
    for row, line in enumerate(descriptions):
        im = empty.copy()
        book.say(im, 'Landing below floor 12', 11, 12, AMBER)
        book.say(im, '26 embers', 11, 59, '#f80')
        for i, x in enumerate((88, 160, 232)):
            n = row*3+i
            book.put(im, OFFERS[n], 2*x-16+(3 if i == 1 else 0), 2*84-16)
            book.say(im, names[n], 27, x//4-len(names[n])//2, '#f80' if i == 1 else '#a9a')
        book.say(im, line, 30, 12)
        book.say(im, 'Enter: take it', 36, ink='#a9a')
        book.say(im, 'The Drowned Cistern: high water, a hoard', 39, 14)
        book.say(im, 'The Slag Foundry: the lift is above, more tags', 41, 14)
        book.say(im, 'Other tags, 15 embers', 44, 14, '#a9a')
        book.say(im, 'Home, 26 embers', 44, 48, '#a9a')
        pages.append(im)
    sheet(pages).save(OUT/'landing.png')


def bench(book, room):
    """Fit 24 actual lookbook swatches and try the light on every well."""
    tray, rim = book.plates['frame-bench'], book.plates['bench-mark']
    _, mask, art = tray
    check(mask.all(), 'Bench has open holes into the room')
    check(not rim[1][3:16, 3:18].any(), 'Selection light intrudes into a sample')
    for i, (x, y) in enumerate(SAMPLES):
        interior = art[y+1:y+14, x+1:x+16]
        check(interior.max() <= FULL-7*16, f'Sample {i} has a bright or occupied interior')
        codes = art.copy()
        room.lay(codes, rim, x-2, y-2)
        changed = (codes != art).any(axis=2)
        check(changed[y, x:x+17].all() and changed[y+14, x:x+17].all() and
              changed[y:y+15, x].all() and changed[y:y+15, x+16].all(),
              f'Selection light misses the rim of sample {i}')
        for j, (u, v) in enumerate(SAMPLES):
            check(i == j or not changed[v:v+15, u:u+17].any(), f'Selection {i} reaches sample {j}')

    # Paste sample textures only into this proof. The game fills the empty tray.
    x, y = SAMPLES[7]
    im = room.overlay(tray, 0, 196, (rim, x-2, 196+y-2))
    for row in range(2):
        home = BUILD / f'lookbook-{row+1}'
        faces = Image.open(home/'page-1-faces.ppm')
        fire = Image.open(home/'page-5-fire.ppm')
        for col in range(12):
            u, v = SAMPLES[row*12+col]
            if col < 10:
                a, b = 21+64*(col%5), 39+118*(col//5)
                source = faces
            else:
                a, b = ((32, 112), (112, 140))[col-10]
                source = fire
            crop = source.crop((a, b, a+15, b+13))
            im.paste(crop.resize((30, 26), Image.NEAREST), (2*(u+1), 2*(196+v+1)))
    book.say(im, 'Moss', 51, 61, AMBER)
    book.say(im, 'Sample 08', 54, 61)
    book.say(im, 'Cinder Galleries', 56, 61)
    im.save(OUT/'bench.png')


def main():
    """Render individual proofs, a cropped lettering sheet and a play spread."""
    OUT.mkdir(parents=True, exist_ok=True)
    for n in (0, 1, 2):
        kit(n)
    book = Book()
    sign = title()
    rooms = [Room(1, 'workshop'), Room(1, 'fireside'), Room(2, 'landing'), Room(2, 'fireside')]
    sprites(book)
    typeset(book, rooms)
    game = play(book, rooms[1], False)
    play(book, rooms[2], True)
    placements = {'frame-panel': (60, 44, 200, 150), 'frame-text': (20, 148, 280, 72),
                  'frame-map': (0, 0, 320, 236), 'frame-hearth': (0, 0, 320, 236),
                  'frame-landing': (16, 36, 288, 164), 'frame-bench': (0, 196, 320, 40)}
    plates, strips = {}, []
    for name, plate in book.plates.items():
        add, mask, _ = plate
        if name == 'bench-mark':
            check(add and mask.shape == (19, 21), f'Invalid selection light at {mask.shape}, add={add}')
            x, y = SAMPLES[-1]
            rooms[1].overlay(book.plates['frame-bench'], 0, 196, (plate, x-2, 196+y-2)).save(OUT/'bench-mark.png')
            continue
        x, y, w, h = placements.get(name, (10, 18, 300, 56))
        check(mask.shape == (h, w) and add == (name not in placements),
              f'Wrong plate dimensions or blend for {name} at {mask.shape}, add={add}')
        room = rooms[2 if name.endswith(('-2', '-3', '-6', '-7')) else 1]
        im = room.overlay(plate, x, y)
        im.save(OUT/(name+'.png'))
        plates[name] = im
        if add:
            strips.append(im.crop((x*2, y*2, (x+w)*2, (y+h)*2)))
    sheet(strips).save(OUT/'lettering.png')
    tallies = boards(book, plates)
    landing(book, plates['frame-landing'])
    bench(book, rooms[0])
    sheet([sign.crop((0, 0, 640, 472)), game.crop((0, 0, 640, 472)),
           plates['place-2'].crop((0, 0, 640, 472)), tallies.crop((0, 0, 640, 472))]).save(OUT/'book.png')
    print(OUT, 'checked 95 letters, 52 sprites, 27 plates, 24 wells, 8 connected beds and', len(LINES), 'lines')


if __name__ == '__main__':
    main()
