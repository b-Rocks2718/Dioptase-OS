"""Render the name of the game and ten large digits into data/logo.dat: 256 x 64
and ten times 32 x 32 pixels of 0x0BGR, 0xF000 where the picture behind shows
(hud.c). The letters are cut like stones, and all of them are cut in two along
the middle: the upper half is teal, the lower one amber, and it has slipped a
little."""
import os
import sys

import numpy as np

W, H = 256, 64
SS = 4                      # samples per pixel and axis
TALL, STROKE, CUT = 54.0, 10.0, 9.0


def chamfer(x0, y0, x1, y1, c):
    """Outline of a rectangle without its corners."""
    return [(x0 + c, y0), (x1 - c, y0), (x1, y0 + c), (x1, y1 - c), (x1 - c, y1), (x0 + c, y1), (x0, y1 - c), (x0, y0 + c)]


# Each letter: outlines (even-odd), in a box of its width and TALL; y down.
T, S, K = TALL, STROKE, CUT
LETTERS = {
    "C": (36, [[(K, 0), (36 - 3, 0), (36, 3), (36, S), (K + 4, S), (S, K + 4), (S, T - K - 4), (K + 4, T - S), (36, T - S), (36, T - 3), (36 - 3, T), (K, T), (0, T - K), (0, K)]]),
    "L": (32, [[(3, 0), (S, 0), (S, T - S - 3), (S + 3, T - S), (32, T - S), (32, T - 3), (29, T), (K, T), (0, T - K), (0, 3)]]),
    "E": (34, [[(K, 0), (31, 0), (34, 3), (34, S), (K + 4, S), (S, K + 4), (S, T / 2 - S / 2), (28, T / 2 - S / 2), (28, T / 2 + S / 2), (S, T / 2 + S / 2), (S, T - K - 4), (K + 4, T - S), (34, T - S), (34, T - 3), (31, T), (K, T), (0, T - K), (0, K)]]),
    "A": (40, [[(14, 0), (26, 0), (40, 18), (40, T), (40 - S, T), (40 - S, 38), (S, 38), (S, T), (0, T), (0, 18)],
               [(18, S - 1), (22, S - 1), (40 - S, 22), (40 - S, 38 - S + 1), (S, 38 - S + 1), (S, 22)]]),
    "V": (40, [[(0, 0), (S, 0), (S, 30), (18, T - 13), (22, T - 13), (40 - S, 30), (40 - S, 0), (40, 0), (40, 34), (25, T), (15, T), (0, 34)]]),
}
GAP = 5.0


def distance(px, py, loops):
    """Distance to the outlines, positive inside, and the outward normal of the
    nearest edge."""
    best = np.full(px.shape, 1e9)
    nx = np.zeros(px.shape)
    ny = np.zeros(px.shape)
    inside = np.zeros(px.shape, bool)
    for loop in loops:
        for (x0, y0), (x1, y1) in zip(loop, loop[1:] + loop[:1]):
            ex, ey = x1 - x0, y1 - y0
            t = np.clip(((px - x0) * ex + (py - y0) * ey) / (ex * ex + ey * ey), 0, 1)
            dx, dy = px - (x0 + t * ex), py - (y0 + t * ey)
            d = np.hypot(dx, dy)
            near = d < best
            best = np.where(near, d, best)
            nx = np.where(near, dx / np.maximum(d, 1e-6), nx)
            ny = np.where(near, dy / np.maximum(d, 1e-6), ny)
            cross = (y0 > py) != (y1 > py)
            at = x0 + (py - y0) * ex / (ey if ey else 1)
            inside ^= cross & (px < at)
    sign = np.where(inside, 1.0, -1.0)
    return best * sign, -nx * sign, -ny * sign


# Each digit: strokes through these points, in a box of 1 x 1, y down.
A, B = 0.30, 0.18
DIGITS = [
    [[(A, 0), (1 - A, 0), (1, B), (1, 1 - B), (1 - A, 1), (A, 1), (0, 1 - B), (0, B), (A, 0)]],
    [[(0.1, 0.2), (0.5, 0), (0.5, 1)], [(0.1, 1), (0.9, 1)]],
    [[(0, B), (A, 0), (1 - A, 0), (1, B), (1, 0.42), (0, 1), (1, 1)]],
    [[(0, 0), (1, 0), (0.45, 0.40), (1 - A, 0.40), (1, 0.40 + B), (1, 1 - B), (1 - A, 1), (A, 1), (0, 1 - B)]],
    [[(0.72, 1), (0.72, 0), (0, 0.70), (1, 0.70)]],
    [[(1, 0), (0, 0), (0, 0.42), (1 - A, 0.42), (1, 0.42 + B), (1, 1 - B), (1 - A, 1), (A, 1), (0, 1 - B)]],
    [[(1, B), (1 - A, 0), (A, 0), (0, B), (0, 1 - B), (A, 1), (1 - A, 1), (1, 1 - B), (1, 0.44 + B), (1 - A, 0.44), (0, 0.44)]],
    [[(0, 0), (1, 0), (0.35, 1)]],
    [[(A, 0), (1 - A, 0), (1, B), (1, 0.46 - B * 0.7), (1 - A * 0.6, 0.46), (1, 0.46 + B * 0.7), (1, 1 - B), (1 - A, 1), (A, 1),
      (0, 1 - B), (0, 0.46 + B * 0.7), (A * 0.6, 0.46), (0, 0.46 - B * 0.7), (0, B), (A, 0)], [(A * 0.6, 0.46), (1 - A * 0.6, 0.46)]],
    [[(0, 1 - B), (A, 1), (1 - A, 1), (1, 1 - B), (1, B), (1 - A, 0), (A, 0), (0, B), (0, 0.56 - B), (A, 0.56), (1, 0.56)]],
]


def stroke_distance(px, py, lines, half):
    """The same as distance() for strokes of a half width with cut ends."""
    best = np.full(px.shape, 1e9)
    nx = np.zeros(px.shape)
    ny = np.zeros(px.shape)
    for line in lines:
        for (x0, y0), (x1, y1) in zip(line, line[1:]):
            ex, ey = x1 - x0, y1 - y0
            t = np.clip(((px - x0) * ex + (py - y0) * ey) / (ex * ex + ey * ey), 0, 1)
            dx, dy = px - (x0 + t * ex), py - (y0 + t * ey)
            ax, ay = np.abs(dx), np.abs(dy)
            along = np.hypot(dx, dy)
            cut = np.maximum(np.maximum(ax, ay), (ax + ay) * 0.7071)
            d = np.where((t > 0) & (t < 1), along, cut)
            near = d < best
            best = np.where(near, d, best)
            nx = np.where(near, dx / np.maximum(along, 1e-6), nx)
            ny = np.where(near, dy / np.maximum(along, 1e-6), ny)
    return half - best, nx, ny


def digit(n):
    def shape(xs, ys, slip):
        w, h, s = 17.0, 25.0, 5.6
        lines = [[(7 + slip * 0 + x * w, 3.5 + y * h) for x, y in line] for line in DIGITS[n]]
        yield stroke_distance(xs + 0.5 - slip * 0.4, ys, lines, s / 2)
    return shape


def word(xs, ys, slip):
    """The letters of the name, one after the other."""
    text = "CLEAVE"
    width = sum(LETTERS[c][0] for c in text) + GAP * (len(text) - 1)
    x = (W - width) / 2
    for c in text:
        w, loops = LETTERS[c]
        yield distance(xs - x - slip, ys - (H - TALL) / 2, loops)
        x += w + GAP


def render(shapes, W, H, bevel):
    """Shade shapes on W x H pixels; bevel is the width of the two rings of
    facets."""
    ys, xs = np.mgrid[0:H * SS, 0:W * SS]
    xs = (xs + 0.5) / SS
    ys = (ys + 0.5) / SS
    slip = np.where(ys < H / 2, 2.0, -2.0)
    rgb = np.zeros(xs.shape + (3,))
    cover = np.zeros(xs.shape)
    teal = [np.array(c, float) for c in ((6, 60, 62), (22, 150, 140), (70, 225, 200), (215, 255, 245))]
    amber = [np.array(c, float) for c in ((74, 30, 4), (190, 92, 14), (255, 172, 48), (255, 240, 205))]
    for d, nx, ny in shapes(xs, ys, slip):
        px, py = xs, ys
        # Two rings of facets and a table on top.
        lit = np.where(d < bevel[0], 0.52 - 0.42 * ny - 0.24 * nx, np.where(d < bevel[1], 0.46 - 0.22 * ny - 0.12 * nx, 0.42))
        # A slow sheen across the table, and a streak.
        sheen = 0.16 * np.sin((px + py * 0.6) * 0.23) + 0.20 * (np.abs(((px + py * 0.7) % 44) - 9) < 2.2)
        lit = lit + np.where(d >= bevel[1], sheen, 0)
        lit += 0.25 * np.exp(-np.abs(ys - H / 2) / 3.0)
        lit = np.clip(lit, 0, 1) * 3
        for half, ramp in ((ys < H / 2, teal), (ys >= H / 2, amber)):
            m = half & (d > 0)
            i = np.minimum(lit[m].astype(int), 2)
            f = (lit[m] - i)[:, None]
            r = np.array(ramp)
            rgb[m] = r[i] * (1 - f) + r[i + 1] * f
        cover = np.maximum(cover, (d > 0).astype(float))
    # The cut itself.
    cut = np.abs(ys - H / 2) < 0.75
    cover[cut] = 0
    small = rgb.reshape(H, SS, W, SS, 3).sum((1, 3))
    n = cover.reshape(H, SS, W, SS).sum((1, 3))
    small = small / np.maximum(n, 1)[..., None]
    solid = n >= SS * SS / 2
    # A dark edge all around keeps it readable on any picture.
    around = np.zeros_like(solid)
    wide = np.pad(solid, 2)
    for dy in (-1, 0, 1, 2):
        for dx in (-1, 0, 1, 2):
            around |= wide[2 - dy:2 - dy + H, 2 - dx:2 - dx + W]
    edge = around & ~solid
    bayer = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0
    dither = np.tile(bayer, (H // 4, W // 4))[..., None]
    q = np.clip(np.floor(small / 17.0 + dither), 0, 15).astype(int)
    out = np.full((H, W), 0xF000)
    out[edge] = 0
    out[solid] = (q[..., 0] | q[..., 1] << 4 | q[..., 2] << 8)[solid]
    return out


def main():
    out = render(word, W, H, (2.6, 4.4))
    digits = [render(digit(n), 32, 32, (1.3, 2.2)) for n in range(10)]
    here = os.path.dirname(os.path.abspath(__file__))
    with open(os.path.join(here, "..", "data", "logo.dat"), "wb") as f:
        f.write(out.astype("<u2").tobytes())
        for d in digits:
            f.write(d.astype("<u2").tobytes())
    if len(sys.argv) > 1:
        from PIL import Image
        out = np.concatenate([out, np.concatenate(digits[:8], 1), np.concatenate(digits[8:] + digits[:6], 1)])
        view = np.zeros(out.shape + (3,), np.uint8) + 40
        clear = out == 0xF000
        for k in range(3):
            view[..., k] = np.where(clear, 30 + 8 * k, ((out >> (4 * k)) & 15) * 17)
        Image.fromarray(view).resize((out.shape[1] * 4, out.shape[0] * 4), Image.NEAREST).save(sys.argv[1])


if __name__ == "__main__":
    main()
