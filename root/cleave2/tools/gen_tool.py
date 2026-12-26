"""Renders the cleaver, the device in the player's hands, by marching rays
through a signed distance field, and writes data/tool.dat: seven pictures of
160 x 136 pixels of 16 bits, top row first. Bits 0..4, 5..10 and 11..15 are
red, green and blue; the picture is followed by a mask of one byte per pixel,
0 clear, 1 lit by the room, 2 shining by itself.

    python3 tools/gen_tool.py [preview.png]

The camera is the game's: 90 degrees across 320 pixels. The picture covers
columns 176..335 and rows 116..251 of the screen, so a little more than can be
seen, for when the device sways. In every frame the blank counter glass is
20 by 12 pixels starting at (37, 84) in the picture, or (213, 200) at rest.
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
    """Turn the device about one of its three local axes."""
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
    """Signed distance to a box with optionally rounded edges."""
    q = np.abs(p - np.array(c)) - np.array(h) + r
    return np.linalg.norm(np.maximum(q, 0), axis=-1) + np.minimum(q.max(-1), 0) - r


def cut_box(p, c, h, cut, r=0.0):
    """A box whose long edges (along z) are cut off, as an emerald's are."""
    q = np.abs(p - np.array(c))
    d = np.maximum(q[..., 0] - h[0], q[..., 1] - h[1])
    d = np.maximum(d, (q[..., 0] + q[..., 1] - h[0] - h[1] + cut) * 0.7071)
    return np.maximum(d, q[..., 2] - h[2]) - r


def capsule(p, a, b, r):
    """Use the closest point on the segment to give the rod round caps."""
    a, b = np.array(a, float), np.array(b, float)
    t = np.clip(((p - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1)
    return np.linalg.norm(p - a - t[..., None] * (b - a), axis=-1) - r


def ring(p, c, big, small):
    """A toroidal collar coaxial with the barrel."""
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


# Pixel coordinates inside each 160 by 136 picture, from the top left. The
# whole wrist comes down with the device. Nothing inside the glass should move
# relative to it, even when the two prongs are far apart.
DISPLAY_X, DISPLAY_Y, DISPLAY_W, DISPLAY_H = 37, 84, 20, 12
GLASS_DEPTH = .196


def camera_point(x, y, z):
    """A point on a picture ray at camera depth z, in the cleaver's axes."""
    return (np.array(((x + X0 - 160)*z/160, (118 - Y0 - y)*z/160, z)) - AT) @ TURN


def empty_hand(reach):
    """Joint positions of the left hand, from the little finger to the thumb.

    The knuckles are laid out on the picture plane relative to the fixed
    wrist. Depth is in metres. At rest the fingers curl away from the eye,
    so the short last joints disappear behind the padded knuckles.
    """
    fingers = (
        ((32, 59, .261), (27, 48, .282), (25, 42, .294), (26, 39, .302)),
        ((43, 54, .267), (41, 38, .292), (41, 29, .308), (42, 25, .321)),
        ((54, 52, .270), (56, 34, .296), (58, 23, .314), (59, 17, .327)),
        ((65, 55, .267), (71, 40, .293), (75, 29, .309), (76, 23, .322)),
        ((66, 77, .233), (77, 68, .248), (86, 61, .265), (91, 52, .282)),
    ) if reach else (
        ((32, 68, .257), (33, 57, .276), (37, 58, .296), (40, 65, .300)),
        ((43, 64, .262), (46, 49, .285), (51, 51, .306), (53, 60, .312)),
        ((54, 61, .264), (60, 44, .286), (65, 45, .307), (68, 55, .317)),
        ((65, 62, .260), (74, 44, .282), (81, 43, .301), (85, 49, .311)),
        ((66, 80, .235), (76, 74, .253), (81, 69, .269), (82, 65, .282)),
    )
    bones = []

    def segment(a, b, radius, material):
        """Convert a glove seam or finger segment to the model's coordinates once."""
        bones.append((camera_point(*a), camera_point(*b), radius, material))

    for i, (a, b, c, d) in enumerate(fingers):
        r = (.008, .009, .0095, .0095, .0105)[i]
        # The web between fingers ends well before the first joint.
        root = (34+i*8, 84, .229)
        segment(root, a, .012 if i < 4 else .015, SKIN)
        segment(a, b, r, SKIN)
        segment(b, c, r*.94, DARK)
        segment(c, d, r*.86, SKIN)
        if i < 4:
            # A separate patch of leather protects each knuckle.
            x, y, z = a
            segment((x, y, z-.010), (x, y+5, z-.015), .0065, SKIN)
    return bones


def glove(p, bones=None):
    """The supporting hand reaches under the collar with a thumb over its side.

    The back of the cuff carries a flat instrument facing the eye. Model its
    stepped bezel in the camera plane so its opening is an exact pixel rectangle.
    """
    centre = camera_point(DISPLAY_X + DISPLAY_W/2, DISPLAY_Y + DISPLAY_H/2, GLASS_DEPTH)
    unit = GLASS_DEPTH/160
    screen = (p-centre) @ TURN.T / unit
    arm = capsule(p, camera_point(38, 153, .175), camera_point(52, 102, .236), .029)
    hand = []
    if bones is None:
        palm = capsule(p, camera_point(50, 105, .229), camera_point(65, 96, .263), .024)
        thumb = capsule(p, camera_point(46, 89, .245), camera_point(66, 74, .251), .010)
        arm = np.minimum(np.minimum(arm, palm), thumb)
    else:
        hand = [(capsule(p, a, b, r), material) for a, b, r, material in bones]
        # A patch of suede on the back of the glove, edged in green piping.
        pad = (p-camera_point(47, 71, .224)) @ TURN.T @ rot(2, 6)
        hand.append((box(pad, (0, 0, 0), (.023, .008, .005), .004), SKIN))
        hand.append((box(pad, (0, .005, -.004), (.016, .0014, .001), .001), TRIM))
    cuff = capsule(p, camera_point(42, 116, .22), camera_point(48, 104, .224), .031)
    # Two ceramic end caps and contrasting pins are part of the bezel, outside
    # the rectangle the game uses for its digits.
    side = screen.copy()
    side[..., 0] = np.abs(side[..., 0])
    return hand + [
        (arm, SKIN),
        (box(side, (14.7, 0, .4), (1.6, 6.9, 1.6), .7)*unit, SHELL),
        (box(screen, (-14.7, 2.5, -1.3), (1, 1, .4), .25)*unit, LED_T),
        (box(screen, (-14.7, -2.5, -1.3), (1, 1, .4), .25)*unit, LED_A),
        (cuff, DARK),
        (cut_box(screen, (0, 0, 5), (18, 12, 4), 4, .7)*unit, STEEL),
        (cut_box(screen, (0, 0, 1), (15, 10, 1), 3, .5)*unit, DARK),
        (cut_box(screen, (0, 0, -.6), (11, 7, .4), 1)*unit, TRIM),
    ]


def closest(parts):
    """Return the signed distance and material of the nearest part for each ray."""
    d = np.stack([a for a, _ in parts], -1)
    k = d.argmin(-1)
    return d.min(-1), np.array([m for _, m in parts])[k]


def scene(p, spread, gap, bones):
    """Distance to the nearest surface and its material. spread opens the
    prongs, gap parts the halves of the crystal."""
    if bones is not None:
        return closest(glove(p, bones))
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
            """A joint on this side of the crystal at radius r."""
            return u * r + np.array((0, 0, z))
        parts += [
            (capsule(p, at(0.018, 0.060), at(o, 0.088), 0.0058), STEEL),
            (capsule(p, at(o, 0.088), at(o + 0.002, 0.138), 0.0052), SHELL),
            (capsule(p, at(o + 0.002, 0.138), at(o - 0.013, 0.172), 0.0040), STEEL),
            (capsule(p, at(o - 0.013, 0.172), at(o - 0.017, 0.177), 0.0050), DARK),
        ]
        shift = np.array((0.8, 0.6, 0)) * s * gap
        parts.append((crystal(p - shift, GEM_AT, 0.0195, 0.050, s), GEM))
    return closest(parts + glove(p))


def shell_wear(base, p, n, m):
    """Wear on the bevel facing the bearer, in millimetres along and across it.

    The ringed planet is the one in the child's drawing. Print it on the
    shell before lighting so the flash washes over it with the white paint.
    """
    bevel = (m == SHELL) & (n[:, 1]-n[:, 0] > 1.32) & (p[:, 2] < .045)
    x, y, z = p[bevel].T
    u, v = -1000*z-25, 1000*(x+y)/np.sqrt(2)
    color = base[bevel]
    radius = np.hypot(u, v)
    color[radius < 11] = (.72, .65, .48)
    color[radius < 9.7] = (.035, .105, .20)
    planet = radius < 5.5
    color[planet] = (.07, .54, .62)
    ring = np.hypot(u/8.2, (v-.23*u)/2.5)
    color[(abs(ring-1) < .28) & ((v < .23*u) | ~planet)] = (.96, .50, .10)
    color[(u+3)**2 + (v-6)**2 < 1.3] = (.94, .93, .81)
    # Each score has a fine bare edge and a darker groove. One catches
    # the edge of the old sticker, taking some of its ink off with it.
    for start, end, at, slope, width in (
        (-61, -48, 3, -.40, .62), (-59, -52, 5, -.48, .43),
        (-31, -21, -3, .29, .41), (-23, -15, -1, .35, .76),
        (3, 14, -9, .22, .62), (14, 21, 5, .33, .58),
        (37, 56, 4, -.27, .81), (45, 53, 5, -.31, .41),
    ):
        along = (u > start) & (u < end)
        d = v-at-slope*(u-start)
        color[along & (d > 0) & (d < width)] = (.84, .86, .83)
        color[along & (d < 0) & (d > -width)] = (.19, .20, .23)
    base[bevel] = color


def render(spread=0., gap=0., light=TEAL, flash=0., busy=0, reach=None):
    """One picture, linear light: (colour, mask). light is the colour the
    crystal glows in, flash how strongly. With a boolean reach, show the
    empty hand instead, either relaxed or outstretched."""
    bones = None if reach is None else empty_hand(reach)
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
        dist, m = scene(p, spread, gap, bones)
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
    n = np.stack([scene(p + e * np.eye(3)[a], spread, gap, bones)[0] - scene(p - e * np.eye(3)[a], spread, gap, bones)[0] for a in range(3)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True) + 1e-9
    m = mat[idx]
    v = -d[idx]
    ao = np.ones(len(idx))
    for step in (0.006, 0.016, 0.035):
        ao -= np.clip(step - scene(p + n * step, spread, gap, bones)[0], 0, step) / step * 0.24
    ao = np.clip(ao, 0.15, 1)
    base = COLOR[m]
    if bones is None:
        shell_wear(base, p, n, m)
    out = base * (0.20 + 0.12 * n[:, 1:2]) * ao[:, None]
    for L, k in (((-0.45, 0.85, -0.35), 0.72), ((0.75, 0.25, -0.2), 0.16), ((-0.2, -0.6, 0.6), 0.08)):
        L = np.array(L) / np.linalg.norm(L)
        s = np.clip(n @ L, 0, 1)
        if k > 0.5:
            shade = np.ones(len(idx))
            for step in (0.008, 0.02, 0.04, 0.07):
                shade = np.minimum(shade, np.clip(scene(p + n * 0.002 + L * step, spread, gap, bones)[0] / step * 6, 0, 1))
            s = s * (0.25 + 0.75 * shade)
        hv = L + v
        hv /= np.linalg.norm(hv, axis=-1, keepdims=True)
        g = GLOSS[m]
        spec = np.clip((n * hv).sum(-1), 0, 1) ** 46 * g * 0.9
        out += (base * s[:, None] + spec[:, None]) * k * (0.5 + 0.5 * ao[:, None])
    if bones is None:
        # Only the crystal casts coloured light onto the glove.
        to = np.array(GEM_AT) - p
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
    color = np.sqrt(np.clip(small, 0, 1))
    # Snap the glass to the pixel grid after supersampling. Give it the same
    # dark colour in every shade so the counter has predictable contrast.
    glass = np.s_[DISPLAY_Y:DISPLAY_Y+DISPLAY_H, DISPLAY_X:DISPLAY_X+DISPLAY_W]
    color[glass] = (1/31, 4/63, 2/31)
    kind[glass] = 2
    return color, kind


FRAMES = (
    dict(spread=0.0, gap=0.0, light=TEAL, flash=0.0, busy=0),
    dict(spread=0.0, gap=0.0, light=AMBER, flash=0.0, busy=0),
    dict(spread=0.012, gap=0.0085, light=TEAL, flash=1.0, busy=0),
    dict(spread=0.012, gap=0.0085, light=AMBER, flash=1.0, busy=0),
    dict(spread=0.016, gap=0.003, light=np.array((0.35, 0.75, 1.0)), flash=0.25, busy=0),
    dict(reach=False),  # TOOL_BARE
    dict(reach=True),   # TOOL_REACH
)


def main():
    """Pack the poses in tool.h order with a separate coverage mask each."""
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
