#!/usr/bin/env python3
"""Pack painted parts of creatures into a .fig file (see skin.h).

  f = Figures('1')                         data/1.fig, the creatures of stratum 1
  f.part('husk-head', albedo, height, mask, joint=(9, 14))
  f.write()

albedo is H x W x 3, 0..1, linear: the colour the surface has in white light,
without any light or shadow painted in. height is H x W in pixels, larger is
nearer to the viewer; the lean of every pixel is taken from it. mask is H x W,
true where there is something. joint is the pixel (x, y) that is put at the place
the game asks for, and that the part turns around; it may lie outside. glow, H x W,
true where a pixel shines by itself: there the albedo is the colour it has on the
screen. All parts of a file share 72 colours (32 in all.fig).

write() also packs the poses and moves of tools/parts/posesNAME.py behind the
parts, for the game to play (act.h). After a change to that file alone,

  python3 tools/packfig.py NAME

puts the new ones into the file that is there.

  POSES = {'husk-1': [('husk-leg', -3, 0, 20), ('husk-body', 0, 0, 0), ...], ...}

is a list of parts from back to front, each with the place of its joint relative to
the creature's own in pixels, its angle in degrees clockwise, and if need be
mirrored (True), wide and tall (1.0 is its own size).

  MOVES = {'husk-walks': (True, [('husk-1', 12), ('husk-2', 12), ...]),
           'husk-strikes': (False, [('husk-1', 20, 'out'), ('husk-3', 5, 'in'), ('husk-4', 30)])}

is a row of poses, whether it goes on from the last one to the first for ever, and
how many ticks (60 to the second) it is from each pose to the next, with how it gets
there: 'even', 'smooth' (starts and ends slowly), 'in' (starts slowly), 'out' (ends
slowly), 'snap' (quickly, a little too far, and back) or 'hold' (not at all until the
time is up). Without that it is even in a loop and smooth otherwise. The last pose of
a move that does not loop stays; its ticks count for how long the move takes. The
parts of two poses that follow each other are matched by their place in the list, so
a creature's poses name the same parts in the same order; a part may be replaced by
another one of the same creature (a head by one with its mouth open), which happens
halfway. Names have at most 15 letters."""
import importlib
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'parts'))
from pack import WHITE, cluster, field, leans, nearest
import numpy as np

here = os.path.dirname(os.path.abspath(__file__))
GLOWS, FULL = 0x40000000, 384
SPACES = {'all': (72, 32)}
DARK = 1 / 32
HEAD = 16 + 96 * 4 + 16
EASES = ('even', 'smooth', 'in', 'out', 'snap', 'hold')


def moves_of(name):
    """POSES and MOVES of a file; empty ones if it has none yet."""
    try:
        m = importlib.import_module('poses' + str(name))
    except ImportError:
        return {}, {}
    return getattr(m, 'POSES', {}), getattr(m, 'MOVES', {})


def pack_moves(name, numbers, at):
    """The poses and moves as bytes that will stand at offset `at` of the file:
    (count and offset of the poses, count and offset of the moves), bytes.
    numbers: name of a part -> its number."""
    poses, moves = moves_of(name)
    base = 0 if str(name) == 'all' else 2048
    names = list(poses)
    records, pinned = b'', b''
    pinned_at = at + 24 * len(poses)
    for n, pose in poses.items():
        assert len(n) < 16, n
        records += struct.pack('<16s2i', n.encode(), len(pose), pinned_at + len(pinned))
        for q in pose:
            part, x, y, angle, mirror, wide, tall = (*q, *(0, 0, 0, False, 1.0, 1.0)[len(q) - 1:])
            assert part in numbers, f'{n}: there is no part {part}'
            pinned += struct.pack('<8h', base + numbers[part], round(x * 16), round(y * 16), round(angle * 1024 / 360) % 1024, bool(mirror), round(wide * 256), round(tall * 256), 0)
    moves_at = pinned_at + len(pinned)
    steps_at = moves_at + 32 * len(moves)
    heads, steps = b'', b''
    for n, (loops, row) in moves.items():
        assert len(n) < 16, n
        heads += struct.pack('<16s4i', n.encode(), bool(loops), len(row), steps_at + len(steps), sum(s[1] for s in row))
        for s in row:
            assert s[0] in poses, f'{n}: there is no pose {s[0]}'
            steps += struct.pack('<4h', names.index(s[0]), s[1], EASES.index(s[2] if len(s) > 2 else 'even' if loops else 'smooth'), 0)
        for a, b in zip(row, row[1:] + (row[:1] if loops else [])):
            pa, pb = [q[0].split('-')[0] for q in poses[a[0]]], [q[0].split('-')[0] for q in poses[b[0]]]
            if [q[0] for q in poses[a[0]]] != [q[0] for q in poses[b[0]]] and (len(pa) != len(pb) or pa != pb):
                print(f'packfig: {n}: {a[0]} and {b[0]} do not have the same parts in the same order')
    return (len(poses), at, len(moves), moves_at), records + pinned + heads + steps


def repack(name):
    """Put the present poses and moves into a file that is there."""
    path = os.path.join(here, '..', 'data', f'{name}.fig')
    data = open(path, 'rb').read()
    count, at = struct.unpack_from('<2i', data)
    end = struct.unpack_from('<i', data, HEAD - 12)[0]
    numbers = {data[at + i * 28:at + i * 28 + 16].split(b'\0')[0].decode(): i for i in range(count)}
    where, body = pack_moves(name, numbers, end)
    open(path, 'wb').write(data[:HEAD - 16] + struct.pack('<4i', *where) + data[HEAD:end] + body)
    print(f'{os.path.relpath(path)}: {where[0]} poses, {where[2]} moves')


class Figures:
    def __init__(self, name, colours=None):
        self.name = str(name)
        self.first, self.room = SPACES.get(self.name, (104, 72))
        self.room = colours or self.room
        self.parts = []

    def part(self, name, albedo, height=None, mask=None, joint=(0, 0), strength=.5, glow=None, weight=1.0):
        """One part. weight: how much its colours count when they are chosen."""
        albedo = np.clip(np.asarray(albedo, float), 0, 1)
        h, w = albedo.shape[:2]
        assert len(name) < 16, name
        assert w <= 255 and h <= 236, (name, w, h)
        height = np.zeros((h, w)) if height is None else np.asarray(height, float)
        mask = np.ones((h, w), bool) if mask is None else np.asarray(mask, bool)
        glow = np.zeros((h, w), bool) if glow is None else np.asarray(glow, bool)
        # At its edge a part falls away from the viewer.
        rim = np.where(mask, height, height[mask].min() - 1 if mask.any() else 0)
        wide = np.pad(rim, 1, mode='edge')
        lx, ly = leans(wide, strength)
        lx, ly = (np.rint(v[1:-1, 1:-1]).astype(int) for v in (lx, ly))
        self.parts.append((name, albedo, lx, ly, mask, glow, joint, weight))

    def write(self):
        points, weights, glows = [], [], []
        for _, albedo, _, _, mask, glow, _, weight in self.parts:
            points.append((np.log2(np.clip(albedo[mask], DARK, 1)) * 16))
            # Few pixels of a small part are worth as much as many of a large one.
            weights.append(np.full(mask.sum(), weight / max(mask.sum(), 40) ** .5))
            glows.append(glow[mask])
        points = np.concatenate(points).astype(np.float32)
        weights, glows = np.concatenate(weights), np.concatenate(glows)
        index = np.zeros(len(points), int)
        tones = []
        # What shines has colours of its own, as many as its share deserves.
        shining = min(max(int(self.room * weights[glows].sum() / weights.sum()), 4), self.room // 3) if glows.any() else 0
        for which, room in ((~glows, self.room - shining), (glows, shining)):
            if not which.any():
                continue
            p, w = points[which], weights[which]
            distinct = np.unique(np.rint(p), axis=0)
            centres = distinct.astype(np.float32) if len(distinct) <= room else cluster(p, w.astype(np.float64), room)
            centres = centres[np.argsort(centres.sum(1))]
            index[which] = nearest(p, centres) + len(tones)
            for c in centres:
                r, g, b = (int(np.clip(np.rint(WHITE / 4 + v), 0, 250)) * 4 for v in c)
                if which is glows:
                    tones.append((r + FULL) << 20 | (g + FULL) << 10 | (b + FULL) | GLOWS)
                else:
                    tones.append(r << 20 | g << 10 | b)
        assert len(tones) <= self.room
        head = HEAD
        body, records, at = b'', b'', 0
        for name, _, lx, ly, mask, _, joint, _ in self.parts:
            n = int(mask.sum())
            colour = np.zeros(mask.shape, int)
            colour[mask] = index[at:at + n] + self.first
            at += n
            cells = np.where(mask, ((ly + 8) << 4 | (lx + 8)) << 8 | colour, 0).astype('<u2').tobytes()
            h, w = mask.shape
            records += struct.pack('<16s4hi', name.encode(), w, h, int(joint[0]), int(joint[1]), head + len(self.parts) * 28 + len(body))
            body += cells + b'\0' * (-len(cells) % 4)
        end = head + len(records) + len(body)
        where, moves = pack_moves(self.name, {p[0]: i for i, p in enumerate(self.parts)}, end)
        data = struct.pack('<4i', len(self.parts), head, self.first, len(tones))
        data += struct.pack('<96I', *(tones + [0] * (96 - len(tones)))) + struct.pack('<4i', *where) + records + body + moves
        path = os.path.join(here, '..', 'data', self.name + '.fig')
        open(path, 'wb').write(data)
        print(f'{os.path.relpath(path)}: {len(self.parts)} parts, {len(tones)} colours, {where[0]} poses, {where[2]} moves, {len(data)} bytes')


def read(name):
    """name -> (width, height, joint, colours HxW of 0..1 as in white light, mask) of a file, for looking at it."""
    data = open(os.path.join(here, '..', 'data', f'{name}.fig'), 'rb').read()
    count, at, first, colours = struct.unpack_from('<4i', data)
    tones = struct.unpack_from('<96I', data, 16)
    table = np.zeros((256, 3))
    for i in range(colours):
        t = tones[i]
        off = FULL if t & GLOWS else 0
        table[first + i] = [2 ** ((((t >> s) & 1023) - off - WHITE) / 64) for s in (20, 10, 0)]
    out = {}
    for i in range(count):
        n, w, h, x, y, p = struct.unpack_from('<16s4hi', data, at + i * 28)
        cells = np.frombuffer(data, '<u2', w * h, p).reshape(h, w)
        out[n.split(b'\0')[0].decode()] = (w, h, (x, y), table[cells & 255], cells != 0)
    return out


if __name__ == '__main__':
    for name in sys.argv[1:]:
        repack(name)
