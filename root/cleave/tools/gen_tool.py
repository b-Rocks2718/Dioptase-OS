"""Renders the cleaver, the device in the player's hands, by marching rays
through a signed distance field, and writes data/tool.dat: five pictures of
160 x 136 pixels of 16 bits, top row first. Bits 0..4, 5..10 and 11..15 are
red, green and blue; the picture is followed by a mask of one byte per pixel,
0 clear, 1 lit by the room, 2 shining by itself.

    python3 tools/gen_tool.py [preview.png]

The camera is the game's: 90 degrees across 320 pixels. The picture covers
columns 176..335 and rows 116..251 of the screen, so a little more than can be
seen, for when the device sways.
"""
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
W, H, X0, Y0 = 160, 136, 176, 116
SS = 4
TEAL = np.array((0.08, 0.95, 0.72))
AMBER = np.array((1.0, 0.58, 0.10))


def rot(axis, deg):
    a = np.radians(deg)
    c, s = np.cos(a), np.sin(a)
    m = np.eye(3)
    i, j = [(1, 2), (2, 0), (0, 1)][axis]
    m[i, i] = m[j, j] = c
    m[i, j], m[j, i] = -s, s
    return m


# Axes of the device: x right, y up, z forward. It points ahead, a little up
# and towards the middle.
TURN = rot(1, -13) @ rot(0, -9) @ rot(2, -14)
AT = np.array((0.158, -0.142, 0.250))


def box(p, c, h, r=0.0):
    q = np.abs(p - np.array(c)) - np.array(h) + r
    return np.linalg.norm(np.maximum(q, 0), axis=-1) + np.minimum(q.max(-1), 0) - r


def cut_box(p, c, h, cut, r=0.0):
    """A box whose long edges (along z) are cut off, as an emerald's are."""
    q = np.abs(p - np.array(c))
    d = np.maximum(q[..., 0] - h[0], q[..., 1] - h[1])
    d = np.maximum(d, (q[..., 0] + q[..., 1] - h[0] - h[1] + cut) * 0.7071)
    return np.maximum(d, q[..., 2] - h[2]) - r


def capsule(p, a, b, r):
    a, b = np.array(a, float), np.array(b, float)
    t = np.clip(((p - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1)
    return np.linalg.norm(p - a - t[..., None] * (b - a), axis=-1) - r


def ring(p, c, big, small):
    q = p - np.array(c)
    return np.hypot(np.hypot(q[..., 0], q[..., 1]) - big, q[..., 2]) - small


def crystal(p, c, r, half, side):
    """Half of a six-sided crystal that lies along z: side -1 or 1 of the
    plane it is cleft along."""
    q = p - np.array(c)
    x, y, z = q[..., 0], q[..., 1], np.abs(q[..., 2])
    d = np.maximum.reduce([np.abs(x), np.abs(x * 0.5 + y * 0.866), np.abs(x * 0.5 - y * 0.866)]) - r
    tip = [(x * np.cos(a) + y * np.sin(a)) * 0.72 + z * 0.69 - half * 0.69 for a in np.radians((0, 60, 120, 180, 240, 300))]
    d = np.maximum(d, np.maximum.reduce(tip))
    return np.maximum(d, -side * (x * 0.8 + y * 0.6))


# Materials: colour, how much it shines (gloss), light it gives off.
SHELL, DARK, STEEL, GEM, LED_T, LED_A, SKIN, TRIM = range(8)
COLOR = np.array(((0.60, 0.63, 0.66), (0.050, 0.055, 0.07), (0.30, 0.33, 0.37), (0.05, 0.75, 0.56), TEAL, AMBER,
                  (0.13, 0.14, 0.17), (0.04, 0.30, 0.24)))
GLOSS = np.array((0.30, 0.22, 0.8, 1.0, 0, 0, 0.12, 0.5))
GEM_AT = (0, 0, 0.128)
PRONG = np.radians(38)


def scene(p, spread, gap):
    """Distance to the nearest surface and its material. spread opens the
    prongs, gap parts the halves of the crystal."""
    parts = [
        # shell in three pieces with dark seams
        (cut_box(p, (0, 0, -0.085), (0.034, 0.031, 0.030), 0.020, 0.002), SHELL),
        (cut_box(p, (0, 0, -0.022), (0.037, 0.034, 0.029), 0.022, 0.002), SHELL),
        (cut_box(p, (0, 0, 0.030), (0.033, 0.030, 0.0175), 0.019, 0.002), SHELL),
        (cut_box(p, (0, 0, -0.03), (0.030, 0.027, 0.082), 0.018), DARK),
        (cut_box(p, (0, 0, 0.0095), (0.035, 0.032, 0.0022), 0.020), TRIM),
        # ridge with the two lights
        (box(p, (0, 0.034, -0.045), (0.0095, 0.006, 0.062), 0.002), DARK),
        (box(p, (0, 0.0395, -0.010), (0.0058, 0.002, 0.010), 0.001), LED_T),
        (box(p, (0, 0.0395, -0.040), (0.0058, 0.002, 0.010), 0.001), LED_A),
        # collar that holds the prongs
        (ring(p, (0, 0, 0.058), 0.022, 0.0065), STEEL),
        (cut_box(p, (0, 0, 0.058), (0.021, 0.021, 0.012), 0.013), DARK),
        (ring(p, (0, 0, 0.070), 0.014, 0.004), STEEL),
        # side vents
        (box(p, (-0.0395, 0.002, -0.036), (0.002, 0.011, 0.0028)), DARK),
        (box(p, (-0.0395, 0.002, -0.026), (0.002, 0.011, 0.0028)), DARK),
        (box(p, (-0.0395, 0.002, -0.016), (0.002, 0.011, 0.0028)), DARK),
        # hand and arm of the one who holds it
        (box(p, (0.004, -0.046, -0.045), (0.020, 0.018, 0.030), 0.012), SKIN),
        (capsule(p, (0.010, -0.060, -0.050), (0.070, -0.170, -0.17), 0.028), SKIN),
    ]
    for s in (-1, 1):
        u = np.array((np.cos(PRONG), np.sin(PRONG), 0)) * s
        o = 0.034 + spread
        def at(r, z):
            return u * r + np.array((0, 0, z))
        parts += [
            (capsule(p, at(0.018, 0.060), at(o, 0.088), 0.0058), STEEL),
            (capsule(p, at(o, 0.088), at(o + 0.002, 0.138), 0.0052), SHELL),
            (capsule(p, at(o + 0.002, 0.138), at(o - 0.013, 0.172), 0.0040), STEEL),
            (capsule(p, at(o - 0.013, 0.172), at(o - 0.017, 0.177), 0.0050), DARK),
        ]
        shift = np.array((0.8, 0.6, 0)) * s * gap
        parts.append((crystal(p - shift, GEM_AT, 0.0195, 0.050, s), GEM))
    d = np.stack([a for a, _ in parts], -1)
    k = d.argmin(-1)
    return d.min(-1), np.array([m for _, m in parts])[k]


def render(spread, gap, light, flash, busy):
    """One picture, linear light: (colour, mask). light is the colour the
    crystal glows in, flash how strongly."""
    w, h = W * SS, H * SS
    sx = (np.arange(w) + 0.5) / SS + X0 - 160
    sy = (np.arange(h) + 0.5) / SS + Y0 - 118
    d = np.stack(np.broadcast_arrays(sx[None, :] / 160, -sy[:, None] / 160, 1.0), -1)
    d /= np.linalg.norm(d, axis=-1, keepdims=True)
    o = (-AT) @ TURN
    d = d @ TURN
    d = d.reshape(-1, 3)
    t = np.full(len(d), 0.05)
    live = np.arange(len(d))
    hit = np.zeros(len(d), bool)
    mat = np.zeros(len(d), int)
    for _ in range(110):
        p = o + d[live] * t[live, None]
        dist, m = scene(p, spread, gap)
        t[live] += dist * 0.9
        done = dist < 0.0002
        hit[live[done]] = True
        mat[live[done]] = m[done]
        live = live[~done & (t[live] < 0.9)]
        if not len(live):
            break
    color = np.zeros((len(d), 3))
    mask = np.zeros(len(d))
    idx = np.nonzero(hit)[0]
    p = o + d[idx] * t[idx, None]
    e = 0.0004
    n = np.stack([scene(p + e * np.eye(3)[a], spread, gap)[0] - scene(p - e * np.eye(3)[a], spread, gap)[0] for a in range(3)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True) + 1e-9
    m = mat[idx]
    v = -d[idx]
    ao = np.ones(len(idx))
    for step in (0.006, 0.016, 0.035):
        ao -= np.clip(step - scene(p + n * step, spread, gap)[0], 0, step) / step * 0.24
    ao = np.clip(ao, 0.15, 1)
    base = COLOR[m]
    out = base * (0.20 + 0.12 * n[:, 1:2]) * ao[:, None]
    for L, k in (((-0.45, 0.85, -0.35), 0.72), ((0.75, 0.25, -0.2), 0.16), ((-0.2, -0.6, 0.6), 0.08)):
        L = np.array(L) / np.linalg.norm(L)
        s = np.clip(n @ L, 0, 1)
        if k > 0.5:
            shade = np.ones(len(idx))
            for step in (0.008, 0.02, 0.04, 0.07):
                shade = np.minimum(shade, np.clip(scene(p + n * 0.002 + L * step, spread, gap)[0] / step * 6, 0, 1))
            s = s * (0.25 + 0.75 * shade)
        hv = L + v
        hv /= np.linalg.norm(hv, axis=-1, keepdims=True)
        g = GLOSS[m]
        spec = np.clip((n * hv).sum(-1), 0, 1) ** 46 * g * 0.9
        out += (base * s[:, None] + spec[:, None]) * k * (0.5 + 0.5 * ao[:, None])
    # light of the crystal on what is around it
    c = np.array(GEM_AT)
    to = c - p
    r2 = (to ** 2).sum(-1)
    lit = np.clip((n * to).sum(-1) / np.sqrt(r2), 0, 1) / (r2 * 700 + 0.30)
    out += base * lit[:, None] * light * (0.35 + 2.2 * flash)
    gem = m == GEM
    face = np.clip((n[gem] * v[gem]).sum(-1), 0, 1)
    glint = np.clip((n[gem] @ (np.array((-0.5, 0.7, -0.5)) / 0.995)), 0, 1)
    # Every facet has a tone of its own, and planes of cleavage run through all.
    key = np.round(n[gem] * 2.2) @ np.array((3.1, 5.7, 9.2))
    tone = 0.5 + 0.5 * np.sin(key * 2.4)
    veil = np.abs(((p[gem] @ np.array((0.8, 0.6, 0.35))) * 90 + 0.2) % 1 - 0.5) * 2
    inner = 0.12 + 0.55 * tone + 0.5 * (1 - face) ** 2 + 0.35 * (veil > 0.8)
    glow = light * inner[:, None] * (0.75 + 1.1 * flash) + (glint ** 8)[:, None] * 0.9 + flash * 0.30
    out[gem] = glow * (0.45 if busy else 1)
    led = (m == LED_T) | (m == LED_A)
    out[led] = COLOR[m[led]] * 1.1
    color[idx] = out
    mask[idx] = 1 + (gem | led)
    color = color.reshape(h, w, 3)
    mask = mask.reshape(h, w)
    cover = (mask > 0).reshape(H, SS, W, SS).mean((1, 3))
    own = (mask > 1).reshape(H, SS, W, SS).mean((1, 3))
    small = color.reshape(H, SS, W, SS, 3).sum((1, 3)) / np.maximum((mask > 0).reshape(H, SS, W, SS).sum((1, 3)), 1)[..., None]
    kind = np.where(cover < 0.5, 0, np.where(own > 0.4 * cover, 2, 1))
    return np.clip(small, 0, 1) ** (1 / 2.0), kind


FRAMES = (
    dict(spread=0.0, gap=0.0, light=TEAL, flash=0.0, busy=0),
    dict(spread=0.0, gap=0.0, light=AMBER, flash=0.0, busy=0),
    dict(spread=0.012, gap=0.0085, light=TEAL, flash=1.0, busy=0),
    dict(spread=0.012, gap=0.0085, light=AMBER, flash=1.0, busy=0),
    dict(spread=0.016, gap=0.003, light=np.array((0.35, 0.75, 1.0)), flash=0.25, busy=0),
)


def main():
    pics = [render(**f) for f in FRAMES]
    rng = np.random.default_rng(3)
    with open(os.path.join(HERE, "../data/tool.dat"), "wb") as f:
        for c, k in pics:
            q = np.clip(np.floor(c * np.array((31, 63, 31)) + rng.random(c.shape[:2])[..., None] * 0.999), 0, (31, 63, 31)).astype(int)
            (q[..., 0] | q[..., 1] << 5 | q[..., 2] << 11).astype("<u2").tofile(f)
            k.astype(np.uint8).tofile(f)
    if len(sys.argv) > 1:
        from PIL import Image
        tiles = []
        for c, k in pics:
            back = np.array((0.42, 0.44, 0.45))
            im = np.where(k[..., None] > 0, c, back)
            im = np.floor(im * 15 + 0.5) / 15
            tiles.append(im)
        im = np.concatenate(tiles, 1)
        Image.fromarray((im * 255).astype(np.uint8)).resize((im.shape[1] * 3, im.shape[0] * 3), 0).save(sys.argv[1])
    print("covered:", *[int((k > 0).sum()) for _, k in pics])


if __name__ == "__main__":
    main()
