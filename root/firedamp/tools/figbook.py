#!/usr/bin/env python3
"""figbook.py NAME [OUT.png]: look at the painted parts of data/NAME.fig and at the
creatures put together from them, in the light of the game.

Every part is shown four times its size, lit from the upper left, from the upper
right, from below, and as it is far from any lamp. Below come the poses and moves
of tools/parts/posesNAME.py (packfig.py says how they are written). Poses are
shown at one, two and four times their size: the first is what the player sees.
Of a move, twelve moments at equal times are shown twice their size, and it is
written to build/fig-NAME-MOVE.gif as well, three times its size and at its
speed."""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), 'parts'))
import numpy as np
from PIL import Image, ImageDraw
from packfig import moves_of

here = os.path.dirname(os.path.abspath(__file__))


def load(name):
    """name -> dict with colour HxWx3, lean x and y, mask, glow, joint."""
    import struct
    data = open(os.path.join(here, '..', 'data', f'{name}.fig'), 'rb').read()
    count, at, first, colours = struct.unpack_from('<4i', data)
    tones = struct.unpack_from('<96I', data, 16)
    table, shines = np.zeros((256, 3)), np.zeros(256, bool)
    for i in range(colours):
        t = tones[i]
        shines[first + i] = bool(t & 0x40000000)
        off = 384 if shines[first + i] else 0
        table[first + i] = [2 ** ((((t >> s) & 1023) - off - 384) / 64) for s in (20, 10, 0)]
    out = {}
    for i in range(count):
        n, w, h, x, y, p = struct.unpack_from('<16s4hi', data, at + i * 28)
        c = np.frombuffer(data, '<u2', w * h, p).reshape(h, w).astype(int)
        out[n.split(b'\0')[0].decode()] = dict(colour=table[c & 255], lx=(c >> 8 & 15) - 8, ly=(c >> 12) - 8, mask=c != 0, glow=shines[c & 255], joint=(x, y))
    return out


class Sheet:
    """What skin.c does: parts put on top of each other, then light."""

    def __init__(self, w, h):
        self.w, self.h = w, h
        self.colour, self.lx, self.ly = np.zeros((h, w, 3)), np.zeros((h, w)), np.zeros((h, w))
        self.mask, self.glow = np.zeros((h, w), bool), np.zeros((h, w), bool)

    def put(self, p, x, y, angle=0, mirror=False, wide=1.0, tall=1.0):
        """Sample only the projected rectangle of the part. A hand may be
        less than one percent of the sheet of a large moving creature.
        """
        a = math.radians(angle)
        c, s = math.cos(a), math.sin(a)
        h, w = p['mask'].shape
        jx, jy = p['joint']
        # Include off-canvas joints (the plates around the Damp's heart).
        u0, v0 = max(abs(jx), abs(w-jx))*wide, max(abs(jy), abs(h-jy))*tall
        rx, ry = abs(c)*u0 + abs(s)*v0 + 2, abs(s)*u0 + abs(c)*v0 + 2
        area = np.s_[max(0, int(y-ry)):max(0, int(y+ry)+1), max(0, int(x-rx)):max(0, int(x+rx)+1)]
        dy = np.arange(self.h)[area[0], None] - y
        dx = np.arange(self.w)[None, area[1]] - x
        u, v = (dx * c + dy * s) / wide, (dy * c - dx * s) / tall
        if mirror:
            u = -u
        u, v = np.floor(u + p['joint'][0] + .5).astype(int), np.floor(v + p['joint'][1] + .5).astype(int)
        inside = (u >= 0) & (v >= 0) & (u < w) & (v < h)
        u, v = np.where(inside, u, 0), np.where(inside, v, 0)
        m = inside & p['mask'][v, u]
        lx, ly = p['lx'][v, u] * (-1 if mirror else 1), p['ly'][v, u]
        self.colour[area][m] = p['colour'][v, u][m]
        self.lx[area][m], self.ly[area][m] = (lx * c - ly * s)[m], (lx * s + ly * c)[m]
        self.glow[area][m] = p['glow'][v, u][m]
        self.mask[area] |= m

    def lit(self, dx, dy, light, back=(.05, .045, .055), box=None):
        """In light of a colour from the direction (dx, dy), each -2 .. 2."""
        x0, y0, x1, y1 = box or (0, 0, self.w, self.h)
        area = np.s_[y0:y1, x0:x1]
        d = np.clip((self.lx[area] * dx + self.ly[area] * dy) * 7 / 8, -16, 14)
        x = self.colour[area] * np.asarray(light) * 2 ** (d / 16)[..., None]
        x = np.where(self.glow[area][..., None], self.colour[area], x)
        x = np.where(self.mask[area][..., None], x, np.asarray(back) * np.asarray(light) * 1.6)
        v = np.sqrt(1 - np.exp(-x * 1.9))
        # Four bits a channel on the screen; the game rounds by a pattern of noise.
        return Image.fromarray((np.clip(np.rint(v * 15), 0, 15) * 17).astype(np.uint8))


LIGHTS = [(-1.4, -1.4, (1.0, .57, .23)), (1.4, -1.4, (1.0, .57, .23)), (0, 2, (.33, 1.0, .5)), (0, 0, (.035, .04, .07))]


def big(im, k):
    return im.resize((im.width * k, im.height * k), Image.NEAREST)


def eased(t, how):
    """What act.c does with the time between two poses."""
    return {'even': t, 'smooth': t * t * (3 - 2 * t), 'in': t * t, 'out': 1 - (1 - t) ** 2,
            'snap': 1 - (1 - t) ** 2 * (1 - 2.5 * t), 'hold': 0}[how]


def whole(q):
    """A part of a pose with everything that may be left out."""
    return (*q, *(0, 0, 0, False, 1.0, 1.0)[len(q) - 1:])


def moment(poses, move, time):
    """The pose of a move at a time, as act.c finds it."""
    loops, row = move
    if loops:
        time %= max(sum(s[1] for s in row), 1)
    k = 0
    while k < len(row) - 1 and time >= row[k][1]:
        time -= row[k][1]
        k += 1
    following = k + 1 if k + 1 < len(row) else 0 if loops else k
    how = row[k][2] if len(row[k]) > 2 else 'even' if loops else 'smooth'
    t = 0 if following == k or row[k][1] <= 0 else eased(min(time / row[k][1], 1), how)
    a, b = [whole(q) for q in poses[row[k][0]]], [whole(q) for q in poses[row[following][0]]]
    out = []
    for i in range(max(len(a), len(b))):
        if i >= len(a) or i >= len(b):
            if i < len(b if t >= .5 else a):
                out.append((b if t >= .5 else a)[i])
            continue
        p, q = a[i], b[i]
        turn = (q[3] - p[3] + 180) % 360 - 180
        late = q if t >= .5 else p
        out.append((late[0], p[1] + (q[1] - p[1]) * t, p[2] + (q[2] - p[2]) * t, p[3] + turn * t, late[4], p[5] + (q[5] - p[5]) * t, p[6] + (q[6] - p[6]) * t))
    return out


def film(name, parts, poses, title, move):
    """Twelve moments of a move beside each other, and the move as a moving picture."""
    long_ = max(sum(s[1] for s in move[1]), 1)
    reach = 8 + max(max(abs(q[1]), abs(q[2])) + max(parts[q[0]]['mask'].shape) for s in move[1] for q in poses[s[0]])
    reach = int(reach)

    def picture(time):
        """Crop at the moving silhouette now so only small colour pictures
        need to be kept while we determine the full extent of the swing.
        """
        s = Sheet(2 * reach, 2 * reach)
        for q in moment(poses, move, time):
            s.put(parts[q[0]], reach + q[1], reach + q[2], *q[3:])
        ys, xs = np.nonzero(s.mask)
        box = (max(xs.min()-4, 0), max(ys.min()-4, 0), xs.max()+5, ys.max()+5)
        return box, s.lit(*LIGHTS[0], box=box)

    # A fast hand can pass the limits of the twelve stills between samples.
    stills = [picture(k * long_ / 12) for k in range(12)]
    filmstrip = [picture(t) for t in range(0, long_, 3)]
    boxes = [b for b, _ in stills + filmstrip]
    x, y, r, b = [fn(rect[i] for rect in boxes) for i, fn in enumerate((min, min, max, max))]

    def mount(frame):
        """Keep the actor's origin fixed on every frame of this move."""
        rect, image = frame
        canvas = Image.new('RGB', (r-x, b-y), image.getpixel((0, 0)))
        canvas.paste(image, (rect[0]-x, rect[1]-y))
        return canvas

    k = 2 if (r-x) * 24 < 1900 else 1
    views = [big(mount(frame), k) for frame in stills]
    cols = max(1, min(12, 1900 // (views[0].width + 3)))
    rows = (12 + cols - 1) // cols
    t = Image.new('RGB', (cols * (views[0].width + 3), rows * (views[0].height + 3) + 14), (30, 30, 34))
    ImageDraw.Draw(t).text((2, 1), f'MOVE {title}  {long_} ticks{", again and again" if move[0] else ""}', fill=(150, 200, 255))
    for i, v in enumerate(views):
        t.paste(v, (i % cols * (v.width + 3), 14 + i // cols * (v.height + 3)))
    # Pillow otherwise dithers to its fixed palette *after* enlargement,
    # so even a flat wall appears to crawl and the mineral colours shift.
    frames = [big(mount(frame).quantize(dither=Image.NONE), 3) for frame in filmstrip]
    frames[0].save(os.path.join(here, '..', 'build', f'fig-{name}-{title}.gif'), save_all=True, append_images=frames[1:] + ([] if move[0] else [frames[-1]] * 10), duration=50, loop=0)
    return t


def book(name, out):
    parts = load(name)
    tiles = []
    for n, p in parts.items():
        h, w = p['mask'].shape
        s = Sheet(w + 4, h + 4)
        s.put(p, p['joint'][0] + 2, p['joint'][1] + 2)
        k = 4 if max(w, h) < 70 else 2
        views = [big(s.lit(*light), k) for light in LIGHTS]
        t = Image.new('RGB', (sum(v.width for v in views) + 12, views[0].height + 14), (30, 30, 34))
        d = ImageDraw.Draw(t)
        d.text((2, 1), f'{n}  {w} x {h}  joint {p["joint"][0]}, {p["joint"][1]}', fill=(255, 220, 90))
        at = 0
        for v in views:
            t.paste(v, (at, 14))
            at += v.width + 4
        jx, jy = (p['joint'][0] + 2) * k + k // 2, (p['joint'][1] + 2) * k + 14 + k // 2
        d.line((jx - 4, jy, jx + 4, jy), fill=(255, 255, 255))
        d.line((jx, jy - 4, jx, jy + 4), fill=(255, 255, 255))
        tiles.append(t)
    poses, moves = moves_of(name)
    for n, pose in poses.items():
        reach = int(24 + max(max(abs(q[1]), abs(q[2])) + max(parts[q[0]]['mask'].shape) for q in pose))
        s = Sheet(2 * reach, 2 * reach)
        for q in pose:
            s.put(parts[q[0]], reach + q[1], reach + q[2], *q[3:])
        ys, xs = np.nonzero(s.mask)
        box = (max(xs.min() - 6, 0), max(ys.min() - 6, 0), xs.max() + 7, ys.max() + 7)
        views = [big(s.lit(*LIGHTS[i], box=box), k) for k, i in ((1, 0), (2, 1), (3 if box[2] - box[0] > 120 else 4, 0), (2, 3))]
        t = Image.new('RGB', (sum(v.width + 4 for v in views), max(v.height for v in views) + 14), (30, 30, 34))
        ImageDraw.Draw(t).text((2, 1), f'POSE {n}', fill=(140, 255, 160))
        at = 0
        for v in views:
            t.paste(v, (at, 14))
            at += v.width + 4
        tiles.append(t)
    for n, move in moves.items():
        tiles.append(film(name, parts, poses, n, move))
    # Fill rows of a page.
    width = max(1500, max(t.width for t in tiles) + 6)
    rows, row, used = [], [], 0
    for t in tiles:
        if used + t.width + 6 > width and row:
            rows.append(row)
            row, used = [], 0
        row.append(t)
        used += t.width + 6
    rows.append(row)
    page = Image.new('RGB', (width, sum(max(t.height for t in r) + 6 for r in rows)), (12, 12, 14))
    y = 0
    for r in rows:
        x = 0
        for t in r:
            page.paste(t, (x, y))
            x += t.width + 6
        y += max(t.height for t in r) + 6
    page.save(out)
    print(out, page.size)


if __name__ == '__main__':
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    book(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else os.path.join(here, '..', 'build', f'fig-{sys.argv[1]}.png'))
