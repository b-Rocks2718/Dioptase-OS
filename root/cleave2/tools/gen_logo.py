"""Render the name of the game and ten large digits into data/logo.dat: 256 x 64
and ten times 32 x 32 pixels of 0x0BGR, 0xF000 where the picture behind shows
(hud.c). The title is limestone split once across the A. The original small
two-colour number sprites are still used for the game counters."""
import os
import sys

import numpy as np

W, H = 256, 64
SS = 4                      # samples per pixel and axis
TALL, STROKE, CUT = 54.0, 10.0, 9.0


# Each letter: outlines (even-odd), in a box of its width and TALL; y down.
T, S, K = TALL, STROKE, CUT
LETTERS = {
    "C": (36, [[(K, 0), (36 - 3, 0), (36, 3), (36, S), (K + 4, S), (S, K + 4), (S, T - K - 4), (K + 4, T - S), (36, T - S), (36, T - 3), (36 - 3, T), (K, T), (0, T - K), (0, K)]]),
    "L": (32, [[(3, 0), (S, 0), (S, T - S - 3), (S + 3, T - S), (32, T - S), (32, T - 3), (29, T), (K, T), (0, T - K), (0, 3)]]),
    "E": (34, [[(K, 0), (31, 0), (34, 3), (34, S), (K + 4, S), (S, K + 4), (S, T / 2 - S / 2), (28, T / 2 - S / 2), (28, T / 2 + S / 2), (S, T / 2 + S / 2), (S, T - K - 4), (K + 4, T - S), (34, T - S), (34, T - 3), (31, T), (K, T), (0, T - K), (0, K)]]),
    "A": (40, [[(14, 0), (26, 0), (40, 18), (40, T), (40 - S, T), (40 - S, 38), (S, 38), (S, T), (0, T), (0, 18)],
               [(18, S - 1), (22, S - 1), (40 - S, 22), (40 - S, 38 - S + 1), (S, 38 - S + 1), (S, 22)]]),
    "V": (40, [[(0, 0), (S, 0), (S, 30), (18, T - 13), (22, T - 13), (40 - S, 30), (40 - S, 0), (40, 0), (40, 34), (25, T), (15, T), (0, 34)]]),
    "2": (36, [[(0, 9), (9, 0), (27, 0), (36, 9), (36, 22), (10, 42), (10, 44),
                 (36, 44), (36, 51), (33, 54), (0, 54), (0, 37), (26, 17), (26, 13),
                 (23, 10), (13, 10), (10, 13), (10, 16), (0, 16)]]),
}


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
    """Build a sampler for one of the ten smaller counter sprites."""
    def shape(xs, ys, slip):
        """Pull the top and bottom strokes apart along the original horizontal cut."""
        w, h, s = 17.0, 25.0, 5.6
        lines = [[(7 + x * w, 3.5 + y * h) for x, y in line] for line in DIGITS[n]]
        yield stroke_distance(xs + 0.5 - slip * 0.4, ys, lines, s / 2)
    return shape


def title():
    """A single rift through the A separates two luminous, freshly cut edges."""
    y, x = np.mgrid[0:H*SS, 0:W*SS]
    x, y = (x+.5)/SS, (y+.5)/SS
    rgb = np.zeros(x.shape + (3,))
    solid = np.zeros_like(x, bool)
    # The letters use the old inscription's construction grid. Extra side
    # bearings on the A leave room for the two pieces to move independently.
    letters = "CLEAVE2"
    gaps = (4, 4, 7, 7, 4, 12, 0)
    scale = .82
    origin = (W - sum(scale*LETTERS[c][0]+space for c, space in zip(letters, gaps)))/2
    for ch, gap in zip(letters, gaps):
        w, loops = LETTERS[ch]
        for side in ((-1, 1) if ch == "A" else (0,)):
            # Distances in the unbroken letter, before the two offsets.
            u = (x-origin-side*1.55)/scale
            v = (y-4.5-side*1.9)/.75
            d, nx, ny = distance(u, v, loops)
            d *= .78
            mask = d > 0
            # Two rings of hard facets around a fine-grained limestone table.
            bevel = np.clip(.68 - .32*ny - .17*nx, .22, 1)
            table = .84 + .035*np.sin(.11*x+.23*y) + .025*np.sin(.25*x-.42*y)
            table += .055*(np.abs((x+.7*y) % 37 - 12) < 1.2)
            tone = np.where(d < 1.9, bevel, np.where(d < 2.75, .46+.44*bevel, table))
            color = tone[..., None]*np.array((249, 248, 231))
            color += (1-tone[..., None])*np.array((-25, 14, 47))
            if side:
                cut = side*(v + .9*u - 47)*.58
                mask &= cut >= 0
                edge = np.array((11, 238, 205) if side < 0 else (255, 151, 21))
                glow = np.where(cut < 2.5, 1, .86*np.exp(-(cut-2.5)/3))
                color = color*(1-glow[..., None]) + edge*glow[..., None]
                color += 115*np.maximum(1-cut, 0)[..., None]
            rgb[mask] = color[mask]
            solid |= mask
        origin += w*scale + gap

    out = finish(rgb, solid, W, H)
    subtitle(out)
    return out


def subtitle(out):
    """Set the second line on whole pixels, with two rules meeting at the words."""
    import font
    text = "WAIT FOR ME"
    advance = 13
    start = (W - (len(text)-1)*advance - 7)//2
    ink = np.zeros_like(out, bool)
    for i, letter in enumerate(text):
        left = start+i*advance
        if letter in "WM":
            # Both diagonals need an extra column on each side when the word
            # is shown over a moving scene. The two letters share a punch.
            punch = ("##.....##", "##.....##", "##.....##", "##.....##", "##..#..##",
                     "##.###.##", "##.###.##", "####.####", ".###.###.", ".##...##.")
            for row, pattern in enumerate(punch):
                for col, pixel in enumerate(pattern):
                    if pixel == "#":
                        ink[52+row if letter == "W" else 61-row, left+col-1] = True
        else:
            for x, y in font.pixels(letter):
                ink[61-y, left+x] = True
    for side, color in ((-1, 0xBD3), (1, 0x3AF)):
        at = start-13 if side<0 else W-start+12
        for i in range(2):
            out[56+i, min(at, at+side*39):max(at, at+side*39)] = color
        for dy in range(-3, 4):
            radius = 3-abs(dy)
            out[57+dy, at-radius:at+radius+1] = color
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            out[np.roll(ink, (dy, dx), (0, 1))] = 0
    out[ink] = 0xDEF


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
    return finish(rgb, cover, W, H)


def finish(rgb, cover, W, H):
    """Resolve the coverage, add the dark rim and dither to the sprite palette."""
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
    """Keep the title and all ten counter sprites in the order hud.c reads."""
    out = title()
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
