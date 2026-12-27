"""THE CITY: wet indigo and neon, roads stacked on levels over a river and under a hillside.

One arrives from the coast out of a dark tunnel high on the south hillside (100 m above the
plain), bursting straight out looking DOWN over a sea of lights (`city_below`) stretching to the
horizon: ninety lit skyline towers, the elevated Ring motorway glowing as a necklace of lamps
through a skyscraper canyon, the dark river with four lit arch bridges and its mirror-streaked
opposite bank, and the harbour's red beacons beyond. A long panoramic ridge descent drops into
Signal Street's wet neon canyon, where the city opens into stacked loops: the Ring passing
through a skyscraper eight storeys up and between twin walls of glass, the low Market underpass
with pillars, the eleven-storey Park Tower spiral with roof jumps, the Tram Tunnel with niches,
the River Bank with boats and opposite-bank houses, Lantern Hill's wall-to-wall village with
lanterns every 12 m and a hilltop fountain square overlooking everything, the riveted steel
underside of the Ring, and exits to the coast, harbour, flats and pass.
"""
import numpy as np
from kit import *

w = World("city", horizon=1, dusk=(245, 7), dawn=(70, 6), seed=2)
bumps = noise(11, 240.0, 4)
fine = noise(19, 36.0, 2)

# Style indices reserved for city interactive lighting (r_city.c controls these via g_style[]).
STYLE_SIGN_1 = 20          # dead neon sign on Signal St south (answers flash)
STYLE_SIGN_2 = 21          # dead neon sign on Signal St north (answers flash)
STYLE_SIG_RED_0 = 30       # 30..35: six red traffic signals down Signal Street
STYLE_SIG_GRN_0 = 40       # 40..45: six green traffic signals down Signal Street
STYLE_SIG_BEAT = 48        # amber 120 BPM rhythm beacon at Signal Street foot
STYLE_SIGNAL_DONE = 49     # saved completion marker for Signal Street in time
STYLE_FLOOR_0 = 50         # 50..55: six storeys of the answering house on Signal Street
STYLE_BAR_INSIDE = 58      # warm glow inside the night bar when flashed open
STYLE_CIRCLE_0 = 60        # 60..67: eight dark rooftop lamps around Park Tower circles
STYLE_CIRCLES_SEVEN_0 = 70 # 70..75: six window tiers forming a giant glowing 7 opposite Park Roof
STYLE_BUS_STOP = 78        # warm shelter roof light at the Last Bus stop on Signal Street
STYLE_BUS_GONE = 79        # saved completion marker once the couple have boarded the bus
STYLE_NEON_WAVE_0 = 80     # 80..85: six Signal Street neon bands for the blackout & return wave
STYLE_CHEV_0 = 90          # 90..92: three chasing chevron light styles on dead-end avenue walls

# Colour palette for neon signs matching pictures/neon.py.
_PINK, _BLUE, _GOLD, _GREEN = (246, 45, 115), (36, 181, 239), (248, 159, 39), (53, 233, 113)
_NEON = dict(zip("abcdefghijkl", (_PINK, _BLUE, _PINK, _BLUE, _PINK, _BLUE,
                                  _PINK, _BLUE, _GOLD, _BLUE, _PINK, _GREEN)))


def near_xy(road, x, y):
    """Metres along a road where it passes closest to (x, y), nudged away from PIECE multiples."""
    p = road.line.p[:, :2]
    i = int(np.argmin((p[:, 0] - x) ** 2 + (p[:, 1] - y) ** 2))
    s = float(road.line.d[i])
    rem = s % PIECE
    if rem < 1.2 or rem > PIECE - 1.2:
        s = min(max(s + 2.5, 2.5), road.length - 2.5)
    return s


def panel(middle, right, up, wide, high, tex, tag=None, flags=BOTH, layer=ALWAYS, uv=(128, 128), style=None):
    """Centred quad oriented along right and up; letters read left-to-right."""
    x = np.asarray(right, float) * (wide / 2.0)
    z = np.asarray(up, float) * (high / 2.0)
    p = np.asarray(middle, float)
    u, v = uv
    w.face([p - x - z, p - x + z, p + x + z, p + x - z],
           [(0, v), (0, 0), (u, 0), (u, v)], tex, flags, layer, tag, style=style)


def double_panel(middle, right, up, wide, high, tex, tag=None, flags=0, layer=ALWAYS, uv=(128, 128), style=None, sep=0.06):
    """Two single-sided lettered faces back to back (6 cm apart) so text reads left-to-right from both sides."""
    r = np.asarray(right, float)
    u = np.asarray(up, float)
    p = np.asarray(middle, float)
    n = unit(np.cross(u, r))
    f1 = flags & ~BOTH
    panel(p + n * (sep / 2.0), r, u, wide, high, tex, tag, f1, layer, uv, style=style)
    panel(p - n * (sep / 2.0), -r, u, wide, high, tex, tag, f1, layer, uv, style=style)


def double_board(r, s, side, tex, wide=4.0, high=2.3, bottom=0.4, off=1.0):
    """Roadside painted sign on a post with back-to-back single-sided faces so letters never mirror."""
    left, right = r.halves(np.array([s]))
    x = side * (float((left if side < 0 else right)[0]) + off + wide / 2.0)
    p, f, u, d = r.frame(s, x)
    tag = ("board", r.name, s, side)
    double_panel(p + u * (bottom + high / 2.0), d, u, wide, high, tex, tag, 0, ALWAYS)
    for axis, layer in ((d, NEAR), (f, NEAR), (d, FAR)):
        panel(p + u * (bottom / 2.0 + 0.5), axis, u, 0.24, bottom + 1.0, "post", tag, BOTH, layer, (8, 32 * (bottom + 1.0)))


_ROAD_ENV = None


def _init_road_clearance():
    """Pre-sample every road's 3D frame & half-widths so parapets, decks, posts and houses never cut another road."""
    global _ROAD_ENV
    env = []
    for r in w.roads:
        n = max(int(np.ceil(r.length / 2.0)) + 1, 4)
        s = np.linspace(0.0, r.length, n)
        p, f, u, d = r.line.at(s)
        hl, hr = r.halves(s)
        pad = float(max(hl.max(), hr.max())) + 4.5
        lo = p.min(axis=0) - pad
        hi = p.max(axis=0) + pad
        env.append((r, p, f, u, d, hl, hr, lo, hi))
    _ROAD_ENV = env


def _hits_other_road(self_road, pts, margin_xy=0.9, z_lo=0.30, z_hi=2.85):
    """True if any 3D query point enters another road's bumper-to-roof clearance box."""
    if _ROAD_ENV is None:
        return False
    Q = np.atleast_2d(np.asarray(pts, float))
    q_lo, q_hi = Q.min(axis=0), Q.max(axis=0)
    for r, P, F, U, D, HL, HR, lo, hi in _ROAD_ENV:
        if r is self_road:
            continue
        if np.any(q_hi < lo) or np.any(q_lo > hi):
            continue
        for q in Q:
            v = q - P
            along = np.abs(np.einsum('ij,ij->i', v, F))
            m = along <= 1.6
            if not np.any(m):
                continue
            vm = v[m]
            ht = np.einsum('ij,ij->i', vm, U[m])
            hm = (ht >= z_lo) & (ht <= z_hi)
            if not np.any(hm):
                continue
            lat = np.einsum('ij,ij->i', vm[hm], D[m][hm])
            if np.any((lat >= -(HL[m][hm] + margin_xy)) & (lat <= (HR[m][hm] + margin_xy))):
                return True
    return False


def _strip_clear(r, s, A, B, tex, flags, layer, tag, size=(4.0, 4.0), margin_xy=0.9):
    """Like kit.strip(), but skips any quad whose surface enters another road's 3D clearance envelope."""
    p0 = r.place(s, A[:, 0], A[:, 1])
    p1 = r.place(s, B[:, 0], B[:, 1])
    u0, u1 = 0.0, 0.0
    sw, sh = size
    for i in range(len(s) - 1):
        a0, a1, b1, b0 = p0[i], p0[i + 1], p1[i + 1], p1[i]
        du = float(np.linalg.norm(a1 - a0)) / sw * 128.0
        dv = float(np.linalg.norm(b0 - a0)) / sh * 128.0
        # Sample 9 points across the quad (4 corners, 4 mid-edges, center) so diagonal crossings never slip through.
        mid_a = 0.5 * (a0 + a1)
        mid_b = 0.5 * (b0 + b1)
        mid_0 = 0.5 * (a0 + b0)
        mid_1 = 0.5 * (a1 + b1)
        ctr = 0.5 * (mid_a + mid_b)
        if not _hits_other_road(r, (a0, a1, b1, b0, mid_a, mid_b, mid_0, mid_1, ctr), margin_xy=margin_xy):
            w.face([a0, a1, b1, b0], [(u0, dv), (u0 + du, dv), (u0 + du, 0.0), (u0, 0.0)],
                   tex, flags, layer, tag)
        u0 += du


def city_lamps(r, side=1, every=LAMP_EVERY, s0=None, s1=None, height=8.4, off=1.0, arm=2.6,
               colour=(255, 190, 105), size=0.45, reach=10.2, power=52.0, both=False, post=True, bake_every=3):
    """30 m rhythm lamps: edge posts emit full glows/streaks (power=0), centre light bakes road pools."""
    a, b = r.stretch(s0, s1)
    n = 0
    for s in np.arange(np.ceil(a / every) * every, b - 0.5, every):
        sides_ = (-1, 1) if both else (side if side else (1 if n % 2 else -1),)
        tag = ("road", r.name, round(np.floor(s / PIECE) * PIECE, 1))
        for k in sides_:
            left, right = r.halves(np.array([s]))
            x = k * (float((left if k < 0 else right)[0]) + off)
            p, f, u, d = r.frame(s, x)
            if post:
                post_pts = [p + u * zt for zt in (0.6, 1.4, 2.4, 3.6)]
                if not _hits_other_road(r, post_pts, margin_xy=0.8):
                    panel(p + u * (height / 2.0), d, u, 0.28, height, "lamp_post", tag, BOTH, NEAR, (16, 128))
            w.lamp(p + u * (height - 0.15) - d * (k * arm), colour, size, LAMP_ROW, reach, 0.0, tag)
        # Bake road pools from centreline at z=8.4 m so distance to parapets/walls stays >8 m (zero splits!).
        if power > 0 and n % bake_every == 0:
            w.lamp(r.place(s, 0.0, height), colour, 0.0, 0, reach, power, tag, glow=False)
        n += 1


def centre_lamps(r, every=30.0, s0=None, s1=None, height=8.4, colours=((70, 210, 255), (255, 85, 165)),
                 size=0.46, reach=10.2, power=52.0, bake_every=2):
    """Overhead centre-hung lamps: stay >8 m from canyon walls so zero facades split into 5 m grids."""
    a, b = r.stretch(s0, s1)
    n = 0
    for s in np.arange(np.ceil(a / every) * every, b - 0.5, every):
        p, f, u, d = r.frame(s, 0.0)
        tag = ("road", r.name, round(np.floor(s / PIECE) * PIECE, 1))
        col = colours[n % len(colours)]
        lit_pow = power if (n % bake_every == 0) else 0.0
        w.lamp(p + u * height, col, size, LAMP_ROW, reach, lit_pow, tag)
        n += 1


def city_deck(r, s0=None, s1=None, thick=1.7, side_tex="concrete", under_tex="under_deck", piers=96.0,
              ground_fn=None, portal_ranges=(), skip_piers=()):
    """Lean bridge deck: 3 strips at 19.2/64.0 m spacing plus sparse piers (auto-trimmed clear of other roads)."""
    a0, b0 = r.stretch(s0, s1)
    r.free.append((a0, b0, "bridge"))
    for a, b in pieces(r, a0, b0):
        tag = ("road", r.name, round(a, 1))
        edge = next((e for e in r.edges() if e[0] - 1e-6 <= (a + b) / 2 <= e[1]), (0, r.length))
        for layer, long in ((NEAR, 16.0), (FAR, 64.0)):
            s = steps(a, b, long)
            left, right = r.halves(s, edge)
            n = len(s)
            A = np.c_[-left - 0.35, np.zeros(n)]
            B = np.c_[right + 0.35, np.zeros(n)]
            A2, B2 = A - [0, thick], B - [0, thick]
            _strip_clear(r, s, A2, A, side_tex, 0, layer, tag, margin_xy=0.7)
            _strip_clear(r, s, B, B2, side_tex, 0, layer, tag, margin_xy=0.7)
            _strip_clear(r, s, B2, A2, under_tex, 0, layer, tag, margin_xy=0.7)
    if piers:
        for s in np.arange(a0 + piers / 2.0, b0, piers):
            if any(lo <= s <= hi for lo, hi in skip_piers):
                continue
            in_portal = any(lo <= s <= hi for lo, hi in portal_ranges)
            tag_p = ("road", r.name, round(np.floor(s / PIECE) * PIECE, 1))
            f_dir = r.line.at(s)[1] * [1, 1, 0]
            if in_portal:
                # Twin portal piers standing cleanly outside the drivable underside width (never blocking car or camera).
                left_w, right_w = r.halves(s)
                for px_off in (-(float(left_w) + 3.0), float(right_w) + 3.0):
                    foot = r.place(s, px_off, -thick)
                    g = ground_fn(foot[0], foot[1]) if callable(ground_fn) else (ground_fn if ground_fn is not None else 0.0)
                    if foot[2] - g > 2.0:
                        zs = np.linspace(g, foot[2], max(int((foot[2] - g) / 1.5), 3))
                        ppts = np.c_[np.full(len(zs), foot[0]), np.full(len(zs), foot[1]), zs]
                        if not _hits_other_road(r, ppts, margin_xy=1.6):
                            box(w, (foot[0], foot[1], (foot[2] + g) / 2.0 - 0.5), (2.2, 2.2, foot[2] - g + 1.0),
                                f_dir, "pillar", tag_p, NEAR, top=False, bottom=False)
                # Crosshead tucked right under the upper deck, well above the inverted underside road.
                top_mid = r.place(s, 0.0, -thick - 1.0)
                box(w, top_mid, (2.2, float(left_w + right_w) + 8.0, 2.0), f_dir, "pillar", tag_p, NEAR)
            else:
                foot = r.place(s, 0, -thick)
                g = ground_fn(foot[0], foot[1]) if callable(ground_fn) else (ground_fn if ground_fn is not None else 0.0)
                if foot[2] - g > 2.0:
                    zs = np.linspace(g, foot[2], max(int((foot[2] - g) / 1.5), 3))
                    ppts = np.c_[np.full(len(zs), foot[0]), np.full(len(zs), foot[1]), zs]
                    if not _hits_other_road(r, ppts, margin_xy=2.6):
                        box(w, (foot[0], foot[1], (foot[2] + g) / 2.0 - 0.5), (2.4, 4.6, foot[2] - g + 1.0),
                            f_dir, side_tex, tag_p, NEAR, top=False, bottom=False)


def parapet(r, side, s0=None, s1=None, height=1.05, tex="barrier_concrete", step=12.0):
    """NEAR-only motorway parapet auto-trimmed where ramps or cross-streets merge."""
    a0, b0 = r.stretch(s0, s1)
    for a, b in pieces(r, a0, b0):
        tag = ("road", r.name, round(a, 1))
        edge = next((e for e in r.edges() if e[0] - 1e-6 <= (a + b) / 2 <= e[1]), (0, r.length))
        s = steps(a, b, step)
        left, right = r.halves(s, edge)
        x = (left if side < 0 else right).copy()
        n = len(s)
        P, Q = np.c_[side * x, np.zeros(n)], np.c_[side * (x + 0.25), np.full(n, height)]
        if side < 0:
            P, Q = Q, P
        _strip_clear(r, s, P, Q, tex, BOTH, NEAR, tag, size=(height, height), margin_xy=0.6)
    return r.side(side, "wall", s0, s1)


def city_tunnel(r, s0, s1, wall="tunnel_wall", roof="tunnel_roof", high=5.4, every=36.0,
                colour=(255, 160, 60), face=None, mouth=(18.0, 14.0), lit=True, reach=6.4, power=40.0):
    """Lean box-arch tunnel (3 faces per 9.6/24 m; reach < half-width avoids wall tessellation)."""
    s0, s1 = r.stretch(s0, s1)
    r.side(0, "wall", s0, s1).room("tunnel", s0, s1)
    r.free.append((s0, s1, "tunnel"))
    for a, b in pieces(r, s0, s1):
        tag = ("road", r.name, round(a, 1))
        edge = next((e for e in r.edges() if e[0] - 1e-6 <= (a + b) / 2 <= e[1]), (0, r.length))
        for layer, long in ((NEAR, 9.6), (FAR, 24.0)):
            s = steps(a, b, long)
            left, right = r.halves(s, edge)
            n = len(s)
            lb, lt = np.c_[-left, np.zeros(n)], np.c_[-left, np.full(n, high)]
            rt, rb = np.c_[right, np.full(n, high)], np.c_[right, np.zeros(n)]
            strip(w, r, s, lt, lb, wall, 0, layer, tag, size=(4.0, 4.0))
            strip(w, r, s, rt, lt, roof, 0, layer, tag, size=(4.0, 4.0))
            strip(w, r, s, rb, rt, wall, 0, layer, tag, size=(4.0, 4.0))
    if every and lit:
        for s in np.arange(np.ceil(s0 / every) * every, s1 + 0.01, every):
            w.lamp(r.place(s, 0, high - 0.25), colour, 0.35, LAMP_ROW, reach, power,
                   ("road", r.name, round(np.floor(s / PIECE) * PIECE, 1)))
    if face:
        for s, back in ((s0, False), (s1, True)):
            if s < 1 or s > r.length - 1:
                continue
            left, right = (float(q[0]) for q in r.halves(np.array([s])))
            left += 0.55
            right += 0.55
            W, H = mouth
            tag = ("road", r.name, round(np.floor(min(s, r.length - 1) / PIECE) * PIECE, 1))
            quads = [
                [(-left - W, -2.0), (-left - W, high + H), (-left, high + H), (-left, -2.0)],
                [(right, -2.0), (right, high + H), (right + W, high + H), (right + W, -2.0)],
                [(-left, high), (-left, high + H), (right, high + H), (right, high)],
            ]
            for q2 in quads:
                c = [r.place(s, x, h) for x, h in q2]
                t = [(x * 24, -h * 24) for x, h in q2]
                if back:
                    c, t = c[::-1], t[::-1]
                w.face(c, t, face, 0, ALWAYS, tag)


def sky_block(cx, cy, z0, sx, sy, h, tex="block_a", roof="block_roof", lit=True, tag=None, yaw=0.0):
    """Five-face rectangular tower in its own tight chunk (radius <= 58 m so fits() never splits it!)."""
    # Even a dark tower uses a facade with a few illuminated panes.
    # These should reflect daylight with the rest of the street.
    flags = WINDOWS if lit or tex.startswith("block_") else 0
    tag = tag or ("sky", int(cx // 90), int(cy // 90))
    a = np.radians(yaw)
    ex = np.array([np.cos(a), np.sin(a), 0.0])
    ey = np.array([-np.sin(a), np.cos(a), 0.0])
    ez = np.array([0.0, 0.0, 1.0])
    p = np.array([cx, cy, z0 + h / 2.0])
    panel(p - ey * (sy / 2.0), ex, ez, sx, h, tex, tag, flags, ALWAYS, (8 * sx, h * 128 / 12))
    panel(p + ey * (sy / 2.0), -ex, ez, sx, h, tex, tag, flags, ALWAYS, (8 * sx, h * 128 / 12))
    panel(p + ex * (sx / 2.0), ey, ez, sy, h, tex, tag, flags, ALWAYS, (8 * sy, h * 128 / 12))
    panel(p - ex * (sx / 2.0), -ey, ez, sy, h, tex, tag, flags, ALWAYS, (8 * sy, h * 128 / 12))
    panel(np.array([cx, cy, z0 + h]), ex, ey, sx, sy, roof, tag, 0, ALWAYS, (16 * sx, 16 * sy))


def city_row(r, side, s0, s1, kinds=("a", "b", "c", "d", "e", "f"), heights=(5, 6, 8), depth=15.0,
             gap=4.0, shops=True, signs=None, seed=1, off=2.6, pitch_hint=19.0, sign_style_fn=None):
    """Lean city house row: 4-5 faces per building, zero back-face bloat, unsplit neon sign glows."""
    a, b = r.stretch(s0, s1)
    rng = np.random.default_rng(seed)
    n = max(1, round((b - a) / (pitch_hint + gap)))
    pitch = (b - a) / n
    wide = pitch - gap
    z = np.array([0.0, 0.0, 1.0])
    for i in range(n):
        s = a + pitch * (i + 0.5)
        tag = ("crow", r.name, side, i // 2)
        tex = "block_" + str(rng.choice(kinds))
        h = 3.0 * float(rng.choice(heights))
        left, right = r.halves(np.array([s]))
        verge = float((left if side < 0 else right)[0])
        p, f, _, _ = r.frame(s, side * (verge + off))
        f = unit(f * [1.0, 1.0, 0.0])
        d = np.cross(f, z)
        along, into = -side * f, side * d
        mid = p + into * (depth / 2.0)
        base = -1.2
        # Skip any building whose footprint overlaps a crossing ramp or street.
        chk_pts = [p + along * (ak * wide / 2.0) + into * (dk * depth) + z * zh
                   for ak in (-1.0, 0.0, 1.0) for dk in (0.0, 0.5, 1.0) for zh in (1.2, 4.0)]
        if _hits_other_road(r, chk_pts, margin_xy=1.2, z_lo=0.3, z_hi=2.85):
            continue
        panel(mid + along * (wide / 2.0) + z * ((h + base) / 2.0), into, z, depth, h - base,
              tex, tag, WINDOWS, ALWAYS, (8 * depth, (h - base) * 128 / 12))
        panel(mid - along * (wide / 2.0) + z * ((h + base) / 2.0), -into, z, depth, h - base,
              tex, tag, WINDOWS, ALWAYS, (8 * depth, (h - base) * 128 / 12))
        panel(mid + z * h, along, into, wide, depth, "block_roof", tag, 0, NEAR, (16 * wide, 16 * depth))
        lo = 4.0 if (shops and h > 4.5) else base
        panel(p + z * ((h + base) / 2.0), along, z, wide, h - base, tex, tag, WINDOWS, FAR, (8 * wide, (h - base) * 128 / 12))
        panel(p + z * ((h + lo) / 2.0), along, z, wide, h - lo, tex, tag, WINDOWS, NEAR, (8 * wide, (h - lo) * 128 / 12))
        if shops and h > 4.5:
            stex = "shop_" + str(rng.choice(("a", "b", "c", "d")))
            panel(p + z * 1.9, along, z, wide, 4.2, stex, tag, 0, NEAR, (128 * max(1, round(wide / 8)), 128))
        if signs:
            sk = str(rng.choice(signs))
            wide_sign = sk in "abcdef"
            sw, sh = (8.5, 4.6) if wide_sign else (4.6, 9.2)
            # Keep the shop cantilevers clear of the Pass sign.
            if r == signal_st and 635 < s < 700:
                continue
            foot = p - into * (sw / 2.0 + 0.1) + z * 4.8
            st_n = sign_style_fn(s) if sign_style_fn else None
            stag = ("sign_wave", st_n, i // 2) if st_n is not None else tag
            double_panel(foot + z * (sh / 2.0), d, z, sw, sh, "sign_" + sk, stag, CLEAR | GLOW, NEAR, style=st_n)
            w.lamp(foot + z * (sh * 0.45) - f * 0.4, _NEON.get(sk, _PINK), 0.34, 0, 14.0, 0.0, stag, style=st_n)


def rooftop_billboard(r, s, side, tex, off=9.5, base_z=9.0, plinth_h=15.0, bw=14.0, bh=7.0, col=(255, 210, 140)):
    """Low-rise building beside the Ring topped with an eye-level glowing rooftop billboard."""
    left, right = r.halves(np.array([s]))
    verge = float((left if side < 0 else right)[0])
    p, f, _, _ = r.frame(s, side * (verge + off))
    f_lvl = unit(f * [1.0, 1.0, 0.0])
    d_lvl = np.cross(f_lvl, [0.0, 0.0, 1.0])
    tag = ("bboard", r.name, int(s))
    box_c = np.array([p[0], p[1], base_z + plinth_h / 2.0]) + d_lvl * (side * 6.0)
    box(w, box_c, (16.0, 12.0, plinth_h), f_lvl, ("block_d", "block_roof"), tag, ALWAYS, flags=WINDOWS, bottom=False)
    z_mid = base_z + plinth_h + bh / 2.0 + 0.6
    face_dir = unit(d_lvl * 0.94 - f_lvl * (0.34 * side))
    bp = np.array([p[0], p[1], z_mid]) + d_lvl * (side * 2.2)
    double_panel(bp, face_dir, (0.0, 0.0, 1.0), bw, bh, tex, tag, GLOW, ALWAYS, (128, 128))
    w.lamp(bp - f_lvl * 1.2 + np.array([0.0, 0.0, 1.0]), col, 0.48, 0, 16.0, 0.0, tag)


def concrete_gate(r, s, name, tex="barrier_concrete", high=2.4, bright_closed=False):
    """Removable full-width barrier controlled by region logic (lifted from the far side)."""
    left, right = r.halves(s)
    wide = float(left + right)
    x = float(right - left) / 2.0
    p, f, u, d = r.frame(s, x)
    old = w.group
    w.group = name
    try:
        panel(p + u * (high / 2.0), d, u, wide, high, tex, flags=BOTH, uv=(128 * max(1, round(wide / 4)), 128))
        if bright_closed:
            # Three lit closed boards visible from 250+ m away, matching the coast closed tunnel pattern.
            for bx, btex in ((-wide * 0.30, "paint_closed_2"), (0.0, "barrier_board"), (wide * 0.30, "paint_closed_3")):
                double_panel(p + d * bx + u * (high + 0.95) - f * 0.15, d, u, wide * 0.31, 2.0, btex,
                             flags=GLOW, layer=ALWAYS, uv=(128, 128))
                w.lamp(p + d * bx + u * (high + 2.25) - f * 0.25, (255, 52, 36), 0.85, LAMP_BLINKS, 14.0, 0.0)
                w.lamp(p + d * bx + u * (high + 1.1) - f * 3.2, (255, 224, 175), 0.22, 0, 16.0, 58.0, glow=False)
        else:
            double_panel(p + u * (high + 0.9), d, u, min(wide, 6.0), 1.8, "paint_closed_2", flags=0, uv=(128, 128))
    finally:
        w.group = old
    w.block(r, s, 0.35, x, wide / 2.0, 0.0, high + 1.0, kind="hard", thing=name)
    w.thing("gate", r, s, x, name=name, p=(0, 0, round(high * 100), 6))
    if not bright_closed:
        w.lamp(p + u * (high + 0.3) - f * 0.3, (255, 55, 40), 0.32, LAMP_BLINKS, 14.0, 0.0)


def spiral_line(cx, cy, z0, z1, radius, turns, start_deg, lead_in=20.0, lead_out=20.0):
    """Smooth helical parking-tower ramp with straight horizontal leads at bottom and top."""
    a0 = np.radians(start_deg)
    total_a = 2.0 * np.pi * turns
    n_in = max(int(round(lead_in / STEP)), 2)
    n_arc = max(int(round(total_a * radius / STEP)), 16)
    n_out = max(int(round(lead_out / STEP)), 2)

    t0 = np.array([-np.sin(a0), np.cos(a0), 0.0])
    p0 = np.array([cx + radius * np.cos(a0), cy + radius * np.sin(a0), z0])
    s_in = np.linspace(-lead_in, 0.0, n_in + 1)[:-1]
    pts_in = p0 + np.outer(s_in, t0)

    a = np.linspace(a0, a0 + total_a, n_arc + 1)
    u = np.linspace(0.0, 1.0, n_arc + 1)
    z = z0 + (z1 - z0) * (u - np.sin(2.0 * np.pi * u) / (2.0 * np.pi))
    pts_arc = np.c_[cx + radius * np.cos(a), cy + radius * np.sin(a), z]

    a1 = a0 + total_a
    t1 = np.array([-np.sin(a1), np.cos(a1), 0.0])
    p1 = np.array([cx + radius * np.cos(a1), cy + radius * np.sin(a1), z1])
    s_out = np.linspace(0.0, lead_out, n_out + 1)[1:]
    pts_out = p1 + np.outer(s_out, t1)

    pts = every(np.vstack([pts_in, pts_arc, pts_out]))
    ahead = unit(np.gradient(pts, axis=0))
    right = unit(np.cross(ahead, [0.0, 0.0, 1.0]))
    up = np.cross(right, ahead)
    return Line(pts, up)


def circle_line(cx, cy, z, radius, start_deg=0.0):
    """Smooth closed flat circle (counter-clockwise) for the Park Tower rooftop drift pad."""
    n = max(int(round(2.0 * np.pi * radius / STEP)), 32)
    a0 = np.radians(start_deg)
    a = np.linspace(a0, a0 + 2.0 * np.pi, n + 1)
    pts = np.c_[cx + radius * np.cos(a), cy + radius * np.sin(a), np.full(n + 1, z)]
    pts[-1] = pts[0]
    up = np.tile([0.0, 0.0, 1.0], (len(pts), 1))
    return Line(pts, up)


# ============================================================================
# 1. THE RING (elevated 4-lane motorway, z = 24 m, 14 m over the z = 10 m streets)
# ============================================================================
ring = w.road("Ring", [
    (0, 700, 24),
    (-110, 700, 24),
    (-430, 700, 24, 200),
    (-620, 450, 24, 200),
    (-620, -40, 24, 200),
    (-440, -300, 24, 200),
    (480, -300, 24, 200),
    (620, -60, 24, 200),
    (620, 440, 24, 200),
    (420, 700, 24, 200),
    (110, 700, 24),
    (0, 700, 24),
], width=14.0, lanes=4, ground="wet", sides=("wall", "wall"), flags=CLOSED)
w.tie(ring.at(0).into(0), ring, 1)
ring.free.append((0.0, ring.length, "bridge"))

ru_s0 = near_xy(ring, -390, -300)
ru_s1 = near_xy(ring, 480, -300)
ring_under = w.under(ring, ru_s0, ru_s1, drop=10.4, ramp=105.0, side=1, name="Ring_under")


# ============================================================================
# 2. SIGNAL STREET (the wet neon canyon, z = 10 m) & HIGH PANORAMIC APPROACH
# ============================================================================
signal_st = w.road("Signal_St", [
    (0, -220, 10),
    (0, 40, 10, 145),
    (-55, 185, 10, 140),
    (55, 345, 10, 140),
    (55, 640, 10, 120),
    (55, 760, 12),
], width=14.0, lanes=3, ground="wet", sides=("wall", "wall"), room="street")

# Arrival from Coast: dark 280 m tunnel bursting out of a sheer cliff at (-220, -795, 108)
# aimed NORTH-NORTHEAST straight DOWN over the river bridges, South Ring necklace, 90 skyscrapers,
# and sparkling city_below sea of lights (all 300..1150 m dead ahead!).
approach = w.road("Approach", [
    (-360, -1040, 112),
    (-220, -795, 108, 195),
    (-95, -575, 70, 185),
    (210, -595, 50, 140),
    (520, -610, 36, 60),
    (520, -475, 22, 60),
    (280, -478, 15, 115),
    (95, -445, 10.5, 100),
    (0, -350, 8.6, 90),
    signal_st.at(0).into(0),
], width=12.0, lanes=3, ground="wet", sides=("wall", "wall"))
# Scenic overlook layby for Kit's moped (moped.city) gazing down over the sea of lights.
approach.widen(-1, 430.0, 505.0, 3.2, soft=22.0)
approach.free.append((280.0, approach.length, "bridge"))


# ============================================================================
# 3. DOWNTOWN BOULEVARDS (West Ave, East Ave, South/North cross boulevards, z = 10 m)
#    All same-side junctions spaced >= 85..115 m apart so the full 80 m widening fits
#    and every turning into or out of West_Ave and East_Ave flows smoothly at 40+ m/s!
# ============================================================================
west_ave = w.road("West_Ave", [
    (-380, -190, 10),
    (-380, 600, 10),
], width=12.0, lanes=3, ground="wet", sides=("wall", "wall"), room="street")

east_ave = w.road("East_Ave", [
    (380, -190, 10),
    (380, 600, 10),
], width=12.0, lanes=3, ground="wet", sides=("wall", "wall"), room="street")

south_w = w.road("South_West", [
    west_ave.at(20).back.out(-11.0),
    (-369, -235, 10),
    (-12, -235, 10),
    signal_st.at(110).into(-12.0),
], width=10.0, lanes=2, ground="wet", sides=("wall", "wall"), room="street")

south_e = w.road("South_East", [
    east_ave.at(20).back.out(11.0),
    (369, -235, 10),
    (12, -235, 10),
    signal_st.at(130).into(12.0),
], width=10.0, lanes=2, ground="wet", sides=("wall", "wall"), room="street")

north_w = w.road("North_West", [
    west_ave.at(-20).out(11.0),
    (-369, 650, 10),
    (43, 650, 10),
    signal_st.at(near_xy(signal_st, 55, 555)).back.into(12.0),
], width=10.0, lanes=2, ground="wet", sides=("wall", "wall"), room="street")

north_e = w.road("North_East", [
    east_ave.at(-20).out(-11.0),
    (369, 650, 10),
    (67, 650, 10),
    signal_st.at(near_xy(signal_st, 55, 575)).back.into(-12.0),
], width=10.0, lanes=2, ground="wet", sides=("wall", "wall"), room="street")


# ============================================================================
# 4. MARKET UNDERPASS & 5. TRAM TUNNEL
# ============================================================================
market = w.road("Market", [
    west_ave.at(near_xy(west_ave, -380, 135)).out(13.0),
    (-367, 200, 8.5),
    (-200, 200, 3.2),
    (200, 200, 3.2),
    (367, 200, 8.5),
    east_ave.at(near_xy(east_ave, 380, 265)).into(-13.0),
], width=14.0, lanes=3, ground="wet", sides=("wall", "wall"), room="hall")
market.free.append((130.0, market.length - 130.0, "tunnel"))
signal_st.free.append((near_xy(signal_st, -25, 150), near_xy(signal_st, 45, 260), "bridge"))

tram_tunnel = w.road("Tram_Tunnel", [
    west_ave.at(near_xy(west_ave, -380, 335)).out(11.0),
    (-369, 420, 8.5, 30),
    (-200, 420, 3.5),
    (200, 420, 3.5),
    (369, 420, 8.5, 24),
    east_ave.at(near_xy(east_ave, 380, 495)).into(-11.0),
], width=10.0, lanes=2, ground="cobbles", sides=("wall", "wall"), room="tunnel")
tram_tunnel.free.append((120.0, tram_tunnel.length - 120.0, "tunnel"))
for idx, frac in enumerate((0.26, 0.42, 0.58, 0.74)):
    sc = tram_tunnel.length * frac
    tram_tunnel.widen(-1 if idx % 2 == 0 else 1, sc - 25.0, sc + 25.0, 4.4, soft=14.0)
signal_st.free.append((near_xy(signal_st, 55, 380), near_xy(signal_st, 55, 460), "bridge"))


# ============================================================================
# 6. FOUR RAMPS BETWEEN STREETS & RING
# ============================================================================
ramp_se = w.road("Ramp_SE", [
    east_ave.at(near_xy(east_ave, 380, 95)).out(10.0),
    (390, 195, 14),
    (609, 270, 21),
    ring.at(near_xy(ring, 620, 390)).into(-11.0),
], width=8.0, lanes=2, ground="wet", sides=("wall", "wall"))
ramp_se.free.append((40.0, ramp_se.length, "bridge"))

ramp_ne = w.road("Ramp_NE", [
    east_ave.at(near_xy(east_ave, 380, 365)).out(10.0),
    (390, 689, 18),
    ring.at(near_xy(ring, 240, 700)).into(-11.0),
], width=8.0, lanes=2, ground="wet", sides=("wall", "wall"))
ramp_ne.free.append((40.0, ramp_ne.length, "bridge"))

ramp_nw = w.road("Ramp_NW", [
    west_ave.at(near_xy(west_ave, -380, 465)).out(-10.0),
    (-390, 610, 16),
    (-609, 610, 21),
    ring.at(near_xy(ring, -620, 370)).into(-11.0),
], width=8.0, lanes=2, ground="wet", sides=("wall", "wall"))
ramp_nw.free.append((40.0, ramp_nw.length, "bridge"))

ramp_sw = w.road("Ramp_SW", [
    ring.at(near_xy(ring, -620, 45)).out(-11.0),
    (-609, -170, 16),
    (-390, -170, 11),
    west_ave.at(near_xy(west_ave, -380, -5)).into(-10.0),
], width=8.0, lanes=2, ground="wet", sides=("wall", "wall"))
ramp_sw.free.append((0.0, ramp_sw.length - 40.0, "bridge"))


# ============================================================================
# 7. PARK TOWER (spiral + flat rooftop drift pad "Park_Roof" + jumps + secret ramp)
# ============================================================================
# Park_Roof is a wide flat circular concrete rooftop at z = 34 m (radius 38 m, width 14 m) with
# black tyre circles and eight dark lamps; Park_Tower climbs 2.0 turns (12 m/storey) into its rim.
PARK_CX, PARK_CY, PARK_Z = -505.0, 230.0, 34.0
PARK_ROOF_R = 38.0
park_roof = w.road("Park_Roof", circle_line(PARK_CX, PARK_CY, PARK_Z, PARK_ROOF_R, start_deg=-35.0),
                   width=14.0, lanes=3, ground="concrete", sides=("wall", "wall"), flags=CLOSED)
w.tie(park_roof.at(0).into(0), park_roof, 1)
park_roof.free.append((0.0, park_roof.length, "bridge"))

PARK_IN_ROOF_S = near_xy(park_roof, PARK_CX + PARK_ROOF_R, PARK_CY)
park_line = spiral_line(PARK_CX, PARK_CY, 10.0, PARK_Z, radius=27.0, turns=2.0, start_deg=0.0, lead_in=14.0, lead_out=0.0)
_pt_joint = park_roof.at(PARK_IN_ROOF_S).into(-11.0)
_pt_p, _pt_f, _, _ = _pt_joint.port.frame(_pt_joint.x)
park_line = Line(park_line.p + (_pt_p - park_line.p[-1]), park_line.up)
park_tower = w.road("Park_Tower", park_line, width=9.0, lanes=2, ground="concrete", sides=("wall", "wall"), room="hall")
w.tie(_pt_joint, park_tower, 1)
park_tower.free.append((0.0, park_tower.length, "bridge"))

park_in = w.road("Park_In", [
    west_ave.at(near_xy(west_ave, -380, 65)).out(-10.5),
    park_tower.at(0).into(0),
], width=9.0, lanes=2, ground="concrete", sides=("wall", "wall"))

PARK_JUMP_S = near_xy(park_roof, PARK_CX - PARK_ROOF_R, PARK_CY)
PARK_GAP_AT, PARK_GAP_LEN = 64.0, 18.0
park_jump = w.road("Park_Jump", [
    park_roof.at(PARK_JUMP_S).out(11.5),
    (-556.0, 145, 33.5, 80),
    ring.at(near_xy(ring, -620, -25)).into(-11.5),
], width=9.0, lanes=2, ground="concrete", sides=("drop", "drop"))
park_jump.lip(PARK_GAP_AT, PARK_GAP_LEN, 2.0, ramp=44.0)
park_jump.free.append((0.0, park_jump.length, "bridge"))

WING_JUMP_S = PARK_JUMP_S + 28.0
WING_GAP_AT, WING_GAP_LEN = 52.0, 40.0
wing_jump = w.road("Wing_Jump", [
    park_roof.at(WING_JUMP_S).out(10.5),
    (-526.0, 158, 34.6),
    (-524.5, 95, 24.5),
    (-524.5, -10, 24.5),
], width=8.0, lanes=2, ground="asphalt", sides=("drop", "drop"), flags=SECRET)
wing_jump.lip(WING_GAP_AT, WING_GAP_LEN, 2.0, ramp=44.0)
wing_jump.free.append((0.0, wing_jump.length, "bridge"))

# Secret rooftop sky-bridge opened by lighting all 8 circle lamps on Park_Roof!
CIRCLES_GATE_S = near_xy(park_roof, PARK_CX + 26.0, PARK_CY + 28.0)
circles_ramp = w.road("Circles_Ramp", [
    park_roof.at(CIRCLES_GATE_S).out(11.0),
    (-545, 335, 32.0, 50),
    (-609, 395, 27.0, 50),
    ring.at(near_xy(ring, -620, 495)).back.into(11.0),
], width=8.0, lanes=2, ground="concrete", sides=("rail", "rail"), flags=SECRET)
circles_ramp.free.append((0.0, circles_ramp.length, "bridge"))


# ============================================================================
# 8. RIVER BANK (z = 2.5 m, under four arched bridges!) & SKIRT CROSSING
# ============================================================================
river_bank = w.road("River_Bank", [
    west_ave.at(near_xy(west_ave, -380, -90)).back.out(10.5),
    (-390.5, -345, 2.5),
    (390.5, -345, 2.5),
    east_ave.at(near_xy(east_ave, 380, -90)).into(10.5),
], width=9.0, lanes=2, ground="wet", sides=("wall", "rail"))
RB_SKIRT_W = near_xy(river_bank, -190, -345)
RB_SKIRT_E = near_xy(river_bank, 315, -345)

# Mouth moved 70 m east of Station 3 (-310 -> -190, 120 m clear of canopy) with >= 60 m radii
# so water skimming stays > 41 m/s all the way around; both mouths keep solid slipways & closed
# boards until PART_SKIRT.
river_skirt = w.road("River_Skirt", [
    river_bank.at(RB_SKIRT_W).out(9.5),
    (-60, -354.5, 0.5, 64),
    (-15, -478, 0.2, 64),
    (135, -478, 1.2, 64),
    (185, -354.5, 0.5, 64),
    river_bank.at(RB_SKIRT_E).into(9.5),
], width=10.0, lanes=1, ground="water", sides=("water", "water"), flags=SECRET)
SKIRT_ISL_0 = near_xy(river_skirt, -15, -478)
SKIRT_ISL_1 = near_xy(river_skirt, 135, -478)
SKIRT_SLIP = 30.0
river_skirt.ground("concrete", 0.0, SKIRT_SLIP)
river_skirt.ground("concrete", SKIRT_ISL_0, SKIRT_ISL_1)
river_skirt.ground("concrete", river_skirt.length - SKIRT_SLIP, river_skirt.length)
river_skirt.free.append((SKIRT_SLIP, SKIRT_ISL_0 - 4.0, "water"))
river_skirt.free.append((SKIRT_ISL_1 + 4.0, river_skirt.length - SKIRT_SLIP, "water"))


# ============================================================================
# 9. LANTERN HILL (wall-to-wall village, hilltop fountain square overlooking everything)
# ============================================================================
lantern_hill = w.road("Lantern_Hill", [
    north_w.at(near_xy(north_w, -210, 650)).back.out(9.0),
    (-320, 659, 10),
    (-320, 920, 28),
    (-230, 1060, 21),
    (-330, 1210, 47),
    (-160, 1300, 56),
    (70, 1240, 48),
    (210, 1120, 52),
    (290, 940, 29),
    (290, 659, 10),
    north_e.at(near_xy(north_e, 180, 650)).into(9.0),
], width=8.0, lanes=2, ground="cobbles", sides=("wall", "wall"), room="street")

# Summit Fountain Square: right along the high south-facing crest overlooking downtown & Ring!
LH_SQ_S = near_xy(lantern_hill, -35, 1268)
lantern_hill.widen(1, LH_SQ_S - 46.0, LH_SQ_S + 46.0, 16.0, soft=22.0)

signal_north = w.road("Signal_North", [
    signal_st.end.out(0),
    (55, 860, 18),
    (282, 860, 24),
    lantern_hill.at(near_xy(lantern_hill, 290, 980)).back.into(-8.0),
], width=8.0, lanes=2, ground="cobbles", sides=("wall", "wall"), room="street")

# Shortened to ~245 m total (161 m spectral span + solid terrace at postcard_2) so players with
# zero valves can reach Postcard 2 comfortably within the 5.2 s old-lamps bar!
old_street = w.road("Old_Street", [
    lantern_hill.at(near_xy(lantern_hill, -320, 860)).out(-8.0),
    (-328, 942, 28),
    (-448, 942, 28),
    (-488, 916, 28),
], width=8.0, lanes=2, ground="asphalt", sides=("drop", "drop"), flags=OLD_ROAD | SECRET)
old_street.free.append((44.0, old_street.length, "bridge"))

pass_spur = w.road("Pass_Spur", [
    lantern_hill.at(near_xy(lantern_hill, -180, 1290)).out(-8.5),
    (-110, 1365, 58),
    (-150, 1590, 68),
], width=9.0, lanes=2, ground="asphalt", sides=("wall", "wall"))


# ============================================================================
# 10. HARBOUR GREAT BRIDGE, FLATS MOTORWAY, STEEL TOWER FLANK
# ============================================================================
great_bridge = w.road("Great_Bridge", [
    ring.at(near_xy(ring, 620, 195)).out(13.0),
    (633, 345, 25),
    (1420, 345, 26),
], width=12.0, lanes=3, ground="wet", sides=("wall", "wall"))
great_bridge.free.append((0.0, great_bridge.length, "bridge"))
bridge_under = w.under(great_bridge, 240.0, 590.0, drop=10.0, ramp=100.0, side=1, name="Bridge_under")

flats_way = w.road("Flats_Way", [
    ring.at(near_xy(ring, 620, -15)).out(13.0),
    (633, 105, 24),
    (920, 105, 22),
    (1340, -30, 18),
], width=12.0, lanes=3, ground="wet", sides=("wall", "wall"))
flats_way.free.append((0.0, 240.0, "bridge"))

steel_tower = w.road("Steel_Tower", [
    east_ave.at(near_xy(east_ave, 380, -5)).out(10.0),
    (390, 65, 11),
    (475, 65, 14),
    (475, 355, 36),
    (390, 355, 14),
    east_ave.at(near_xy(east_ave, 380, 445)).into(10.0),
], width=8.0, lanes=1, ground="steel", sides=("rail", "rail"), flags=SECRET)
steel_tower.bank(150.0, 400.0, 88.0, soft=45.0)
steel_tower.free.append((40.0, steel_tower.length - 40.0, "bridge"))

# Pre-sample all road clearance envelopes now that every road, tie and widening is final.
_init_road_clearance()


# ============================================================================
# 11. HEIGHT FUNCTION & PAVING ALL ROADS
# ============================================================================
TUNNEL_END = 280.0


def river_height(x, y):
    """Basin terrain: flat city plain z=9.2, river z=-2.2, sheer south cliff behind tunnel & Lantern Hill."""
    x, y = np.asarray(x, float), np.asarray(y, float)
    z = np.full_like(x, 9.2)
    river_t = np.exp(-((y + 425.0) / 82.0) ** 2)
    z = z * (1.0 - river_t) + (-2.2) * river_t
    bay_t = np.clip((x - 700.0) / 140.0, 0.0, 1.0) * np.exp(-((y - 250.0) / 360.0) ** 2)
    z = z * (1.0 - bay_t) + (-2.5) * bay_t
    # Steep cliff strictly behind y = -795 around the Coast Tunnel so the plain opens straight ahead!
    south_t = np.clip((-795.0 - y) / 140.0, 0.0, 1.0)
    south_t = south_t * south_t * (3.0 - 2.0 * south_t)
    west_mask = np.clip((-40.0 - x) / 220.0, 0.0, 1.0)
    z = z + south_t * west_mask * 102.0
    north_t = np.clip((y - 740.0) / 520.0, 0.0, 1.0)
    north_t = north_t * north_t * (3.0 - 2.0 * north_t)
    z = z + north_t * 54.0
    rough = np.clip((np.hypot(x, y - 160.0) - 560.0) / 260.0, 0.0, 1.0)
    return z + bumps(x, y) * rough * 6.0 + fine(x, y) * rough * 0.8


def ground(x, y):
    h = river_height(x, y)
    x_a, y_a = np.asarray(x, float), np.asarray(y, float)
    # Mountain shoulder embracing ONLY the Coast Tunnel (-360..-230, -1040..-805).
    hill = 28.0 * np.clip(1.0 - np.hypot(x_a + 295.0, y_a + 920.0) / 160.0, 0.0, 1.0) ** 0.8
    return h + hill


for r, kind, wet, step, far, lanes_v in [
    (ring, "wet", True, 12.0, 32.0, 3),
    (signal_st, "wet", True, 12.0, 32.0, 3),
    (approach, "wet", True, 12.0, 32.0, 3),
    (west_ave, "wet", True, 12.0, 32.0, 3),
    (east_ave, "wet", True, 12.0, 32.0, 3),
    (south_w, "wet", True, 12.0, 32.0, 2),
    (south_e, "wet", True, 12.0, 32.0, 2),
    (north_w, "wet", True, 12.0, 32.0, 2),
    (north_e, "wet", True, 12.0, 32.0, 2),
    (market, "wet", True, 12.0, 32.0, 3),
    (tram_tunnel, "tram_rail", False, 12.0, 32.0, 2),
    (ramp_se, "wet", True, 12.0, 32.0, 2),
    (ramp_ne, "wet", True, 12.0, 32.0, 2),
    (ramp_nw, "wet", True, 12.0, 32.0, 2),
    (ramp_sw, "wet", True, 12.0, 32.0, 2),
    (park_in, "asphalt", False, 12.0, 32.0, 2),
    (river_bank, "wet", True, 12.0, 32.0, 2),
    (lantern_hill, "cobbles", True, 12.0, 32.0, 2),
    (signal_north, "cobbles", True, 12.0, 32.0, 2),
    (pass_spur, "asphalt", False, 12.0, 32.0, 2),
    (great_bridge, "wet", True, 12.0, 32.0, 3),
    (flats_way, "wet", True, 12.0, 32.0, 3),
    (steel_tower, "steel_deck", False, 12.0, 32.0, 2),
]:
    surface(w, r, kind=kind, wet=wet, step=step, far=far, lanes=lanes_v)


def _plain_surface(r, s0=None, s1=None, tex="asphalt_plain", step=8.0, far=24.0):
    """Pave a road span with uniform lineless asphalt (no edge/lane stripes across rooftop joins)."""
    a0, b0 = r.stretch(s0, s1)
    for a, b in pieces(r, a0, b0):
        tag = ("road", r.name, round(a, 1))
        edge = next((e for e in r.edges() if e[0] - 1e-6 <= (a + b) / 2 <= e[1] + 1e-6), (0, r.length))
        for layer, long in ((NEAR, step), (FAR, far)):
            s = steps(a, b, long)
            left, right = r.halves(s, edge)
            p = r.place(s, -left)
            q = r.place(s, right)
            for i in range(len(s) - 1):
                v0 = -(s[i] * 32.0 % 128.0)
                v1 = v0 - (s[i + 1] - s[i]) * 32.0
                u0, u1 = -float(left[i]) * 32.0, float(right[i]) * 32.0
                w.face([p[i], p[i + 1], q[i + 1], q[i]],
                       [(u0, v0), (u0, v1), (u1, v1), (u1, v0)], tex, ROAD, layer, tag)


# Unified weathered rooftop asphalt on Park_Roof and the exit/entry mouths of every roof ramp
# so Park_Tower's emergence matches the roof with zero white edge lines crossing the round!
_plain_surface(park_roof, 0.0, park_roof.length, "asphalt_plain", step=8.0, far=24.0)
surface(w, park_tower, 0.0, park_tower.length - 95.0, kind="asphalt", step=8.0, far=24.0, lanes=2)
_plain_surface(park_tower, park_tower.length - 95.0, park_tower.length, "asphalt_plain", step=8.0, far=24.0)
_plain_surface(circles_ramp, 0.0, 28.0, "asphalt_plain", step=8.0, far=24.0)
surface(w, circles_ramp, 28.0, circles_ramp.length, kind="asphalt", step=12.0, far=32.0, lanes=2)

# ---- Inverted Magnet Undersides: a lit riveted-steel world of its own! ----
# Riveted steel_deck, cross girders every 14 m, painted white edge lines, stencil arrows & "7"s,
# low steel flanges with blue-white magnet lamps, maintenance cables & lit gondolas, warm golden
# light bars from the street "above", neon city glow on one side and water moonlight on the other.
def _dress_underside(r, is_bridge=False):
    surface(w, r, kind="steel_deck", wet=False, step=16.0, far=32.0, lanes=3)
    hw = r.half
    # Low side steel flanges, glowing blue-white magnet strips & painted white edge lines (NEAR-only,
    # 32 m segments so distant Ring views stay lean while close views look razor-sharp!).
    for a, b in pieces(r, 0.0, r.length):
        tag = ("road", r.name, round(a, 1))
        s_fl = steps(a, b, 32.0)
        n = len(s_fl)
        for sk in (-1, 1):
            # Raised side girder flange (0.72 m high along the outer kerb).
            P = np.c_[np.full(n, sk * (hw + 0.05)), np.zeros(n)]
            Q = np.c_[np.full(n, sk * (hw + 0.25)), np.full(n, 0.72)]
            if sk < 0:
                P, Q = Q, P
            strip(w, r, s_fl, P, Q, "crane_steel", BOTH, NEAR, tag, size=(1.6, 0.72))
            # Glowing blue-white magnet guide strip along the inner face of each flange.
            B0 = np.c_[np.full(n, sk * (hw - 0.02)), np.full(n, 0.18)]
            B1 = np.c_[np.full(n, sk * (hw - 0.02)), np.full(n, 0.34)]
            if sk > 0:
                B0, B1 = B1, B0
            strip(w, r, s_fl, B0, B1, "sign_b", BOTH | GLOW, NEAR, tag, size=(8.0, 0.2))
            # Crisp painted white maintenance shoulder line on the steel deck.
            W0 = np.c_[np.full(n, sk * (hw - 0.78)), np.full(n, 0.02)]
            W1 = np.c_[np.full(n, sk * (hw - 0.56)), np.full(n, 0.02)]
            if sk < 0:
                W0, W1 = W1, W0
            strip(w, r, s_fl, W0, W1, "wall_white", ROAD | GLOW, NEAR, tag, size=(4.0, 0.25))
            # Parallel maintenance cable conduit on the outer face (single side to keep face count lean).
            if sk < 0:
                C0 = np.c_[np.full(n, sk * (hw + 0.85)), np.full(n, 0.52)]
                C1 = np.c_[np.full(n, sk * (hw + 0.85)), np.full(n, 0.70)]
                strip(w, r, s_fl, C1, C0, "rust_plate", BOTH, NEAR, tag, size=(6.0, 0.2))
    # Cross girders rushing under the wheels every 15 m + stencilled maintenance arrows / "7"s.
    for idx_g, s in enumerate(np.arange(15.0, r.length - 10.0, 15.0)):
        p, f, u, d = r.frame(s, 0.0)
        tag = ("road", r.name, round(np.floor(s / PIECE) * PIECE, 1))
        w.face([p - d * hw - f * 0.28 + u * 0.03, p - d * hw + f * 0.28 + u * 0.03,
                p + d * hw + f * 0.28 + u * 0.03, p + d * hw - f * 0.28 + u * 0.03],
               [(0, 32), (0, 0), (128 * 3, 0), (128 * 3, 32)],
               "hazard" if idx_g % 4 == 0 else "rust_plate", ROAD, NEAR, tag)
        if idx_g % 3 == 1 and s + 7.5 < r.length - 10.0:
            mp, mf, mu, md = r.frame(s + 7.5, 0.0)
            mtex = "road_marks_7" if idx_g % 9 == 4 else "road_marks_arrow"
            w.face([mp - md * 1.4 - mf * 2.4 + mu * 0.04, mp - md * 1.4 + mf * 2.4 + mu * 0.04,
                    mp + md * 1.4 + mf * 2.4 + mu * 0.04, mp + md * 1.4 - mf * 2.4 + mu * 0.04],
                   [(0, 128), (0, 0), (128, 0), (128, 128)], mtex, ROAD | CLEAR | GLOW, NEAR, tag)
    # Rich, high-contrast underside lighting (crisp rivets, warm street bars vs cool water moonlight!):
    for idx_l, s in enumerate(np.arange(16.0, r.length - 8.0, 24.0)):
        tag = ("road", r.name, round(np.floor(s / PIECE) * PIECE, 1))
        for sk in (-1, 1):
            w.lamp(r.place(s, sk * (hw - 0.15), 0.48), (85, 225, 255), 0.38, LAMP_ROW, 10.0, 0.0, tag)
        warm = idx_l % 2 == 0
        bar_col = (255, 172, 78) if warm else (82, 185, 255)
        w.lamp(r.place(s, 0.0, 5.8), bar_col, 0.0, 0, 26.0, 68.0 if warm else 54.0, tag, glow=False)
        city_col = (255, 95, 175) if not is_bridge else (255, 165, 72)
        w.lamp(r.place(s, -(hw - 1.2), 3.4), city_col, 0.0, 0, 18.0, 38.0, tag, glow=False)
        w.lamp(r.place(s, +(hw - 1.2), 3.4), (92, 185, 255), 0.0, 0, 18.0, 34.0, tag, glow=False)
    # Suspended maintenance gondolas with warm lit cabin windows hanging outside the flange.
    gondola_pos = (0.32, 0.72) if not is_bridge else (0.48,)
    for gi, frac in enumerate(gondola_pos):
        sg = r.length * frac
        gp, gf, gu, gd = r.frame(sg, -(hw + 3.2))
        gtag = ("gondola", r.name, gi)
        box(w, gp + gu * 1.4, (4.8, 2.4, 2.2), gf, ("crane_steel", "rust_plate"), gtag, ALWAYS)
        # Warm lit inspection cabin window facing the road.
        panel(gp + gu * 1.4 + gd * 1.26, gf, gu, 3.4, 1.3, "liner_ports", gtag, BOTH | GLOW, ALWAYS, (128, 64))
        # Support cables tying the gondola to the girder flange.
        for ds_c in (-1.8, 1.8):
            panel(gp + gf * ds_c + gu * 0.25 + gd * 1.2, gd, gu, 2.2, 0.22, "rust_plate", gtag, BOTH, NEAR)
        w.lamp(gp + gu * 1.6 + gd * 2.0, (255, 205, 110), 0.55, 0, 16.0, 48.0, gtag)


def _dress_under_ramp(r, parent, fork_s, side, is_entry):
    """Pave and brightly light an inverted magnet ramp with unmistakable cyan-white guide strips."""
    surface(w, r, kind="steel_deck", wet=False, step=12.0, far=28.0, lanes=3)
    hw = r.half
    for a, b in pieces(r, 0.0, r.length):
        tag = ("road", r.name, round(a, 1))
        s_fl = steps(a, b, 16.0)
        n = len(s_fl)
        for sk in (-1, 1):
            B0 = np.c_[np.full(n, sk * (hw - 0.05)), np.full(n, 0.14)]
            B1 = np.c_[np.full(n, sk * (hw - 0.05)), np.full(n, 0.36)]
            if sk > 0:
                B0, B1 = B1, B0
            _strip_clear(r, s_fl, B0, B1, "sign_b", BOTH | GLOW, NEAR, tag, size=(8.0, 0.22), margin_xy=0.6)
    for s in np.arange(10.0, r.length - 6.0, 18.0):
        tag = ("road", r.name, round(np.floor(s / PIECE) * PIECE, 1))
        for sk in (-1, 1):
            w.lamp(r.place(s, sk * (hw - 0.1), 0.55), (75, 230, 255), 0.42, LAMP_ROW, 12.0, 0.0, tag)
        w.lamp(r.place(s, 0.0, 4.8), (105, 210, 255), 0.0, 0, 22.0, 62.0, tag, glow=False)
    if is_entry:
        # Tall glowing cyan magnet cantilever portal over the ramp mouth (single outer pillar so upper road is 100% clear!).
        mp, mf, mu, md = r.frame(12.0, 0.0)
        ptag = ("mag_portal", r.name)
        box(w, mp + md * (side * (hw + 0.6)) + mu * 3.5, (0.55, 0.55, 7.0), mf, "crane_steel", ptag, ALWAYS, bottom=False)
        box(w, mp + mu * 7.0, (0.75, r.width + 1.8, 1.05), mf, "sign_b", ptag, ALWAYS, flags=GLOW)
        for bx in (-hw * 0.65, 0.0, hw * 0.65):
            w.lamp(mp + md * bx + mu * 6.5, (75, 238, 255), 0.95, 0, 22.0, 0.0, ptag)
        # Weathered `seven` arrow board right beside the fork + glowing blue-lit turn arrows on the asphalt!
        seven(w, parent, fork_s - 18.0, side, size=2.3)
        mark_tex = "road_marks_right" if side > 0 else "road_marks_left"
        for dist in (54.0, 36.0, 18.0):
            sa = fork_s - dist
            if sa < 8.0:
                continue
            ap, af, au, ad = parent.frame(sa, side * (parent.half - 1.6))
            atag = ("mag_arrows", r.name)
            w.face([ap - ad * 1.4 - af * 2.5 + au * 0.04, ap - ad * 1.4 + af * 2.5 + au * 0.04,
                    ap + ad * 1.4 + af * 2.5 + au * 0.04, ap + ad * 1.4 - af * 2.5 + au * 0.04],
                   [(0, 128), (0, 0), (128, 0), (128, 128)], mark_tex, ROAD | CLEAR | GLOW, NEAR, atag)
            w.lamp(ap + au * 4.2, (70, 225, 255), 0.35, 0, 14.0, 72.0, atag)


_dress_underside(ring_under, is_bridge=False)
_dress_underside(bridge_under, is_bridge=True)
_dress_under_ramp(ring_under.ramps[0], ring, ru_s0 - 105.0, 1, is_entry=True)
_dress_under_ramp(ring_under.ramps[1], ring, ru_s1 + 105.0, 1, is_entry=False)
_dress_under_ramp(bridge_under.ramps[0], great_bridge, 140.0, 1, is_entry=True)
_dress_under_ramp(bridge_under.ramps[1], great_bridge, 690.0, 1, is_entry=False)

# ---- Upside-down Harbour River & Lit Ship Beneath Great_Bridge (hangs overhead on Bridge_under!) ----
_gb_water_tag = ("gb_bay_water",)
panel((1040.0, 345.0, -2.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), 580.0, 340.0, "river",
      _gb_water_tag, WET | BOTH, ALWAYS, (128 * 9, 128 * 5))
# Warm shore bank lamps reflected across the overhead river water on both banks of the bay.
for bx_w in range(800, 1300, 65):
    for by_w in (215.0, 475.0):
        w.lamp((float(bx_w), by_w, 2.5), (255, 185, 92), 0.65, 0, 20.0, 0.0, _gb_water_tag)
# Lit freighter ship sitting on the harbour river (hangs dramatically upside down overhead on Bridge_under!).
_sh_x, _sh_y, _sh_z = 1045.0, 392.0, -2.0
_sh_tag = ("gb_ship",)
box(w, (_sh_x, _sh_y, _sh_z + 2.8), (54.0, 12.0, 5.6), (1.0, 0.0, 0.0), ("rust_plate", "steel_deck"), _sh_tag, ALWAYS, bottom=False)
box(w, (_sh_x - 14.0, _sh_y, _sh_z + 8.6), (16.0, 10.2, 6.2), (1.0, 0.0, 0.0), ("liner_ports", "steel_deck"), _sh_tag, ALWAYS, flags=WINDOWS | GLOW, bottom=False)
box(w, (_sh_x - 19.0, _sh_y, _sh_z + 13.8), (4.2, 3.6, 4.4), (1.0, 0.0, 0.0), "hazard", _sh_tag, ALWAYS, bottom=False)
panel((_sh_x + 4.0, _sh_y - 6.1, _sh_z + 3.2), (1.0, 0.0, 0.0), (0.0, 0.0, 1.0), 36.0, 2.2, "liner_ports", _sh_tag, BOTH | GLOW, ALWAYS, (128 * 2, 64))
w.lamp((_sh_x - 14.0, _sh_y - 6.5, _sh_z + 9.2), (255, 205, 115), 0.95, 0, 26.0, 55.0, _sh_tag)
w.lamp((_sh_x + 26.0, _sh_y, _sh_z + 7.0), (80, 255, 130), 0.75, LAMP_BLINKS, 18.0, 0.0, _sh_tag)
w.lamp((_sh_x - 19.0, _sh_y, _sh_z + 16.5), (255, 65, 45), 0.85, LAMP_BLINKS, 18.0, 0.0, _sh_tag)

_plain_surface(park_jump, 0.0, 24.0, "asphalt_plain", step=4.0, far=16.0)
surface(w, park_jump, 24.0, PARK_GAP_AT, kind="asphalt", step=4.0, far=16.0)
surface(w, park_jump, PARK_GAP_AT + PARK_GAP_LEN, park_jump.length, kind="asphalt", step=4.0, far=16.0)
_plain_surface(wing_jump, 0.0, 24.0, "asphalt_plain", step=4.0, far=16.0)
surface(w, wing_jump, 24.0, WING_GAP_AT, kind="asphalt", step=4.0, far=16.0)
surface(w, wing_jump, WING_GAP_AT + WING_GAP_LEN, wing_jump.length, kind="asphalt", step=4.0, far=16.0)
for s_mark, r_j, col in ((PARK_GAP_AT - 3.0, park_jump, (255, 190, 60)), (PARK_GAP_AT + PARK_GAP_LEN + 2.0, park_jump, (70, 240, 140)),
                         (WING_GAP_AT - 3.0, wing_jump, (90, 200, 255)), (WING_GAP_AT + WING_GAP_LEN + 3.0, wing_jump, (90, 200, 255))):
    for sk in (-1, 1):
        w.lamp(r_j.place(s_mark, sk * (r_j.half - 0.4), 1.6), col, 0.42, LAMP_BLINKS, 14.0, 0.0)

surface(w, river_skirt, 0.0, SKIRT_SLIP, kind="concrete", wet=True, step=6.0, far=24.0)
surface(w, river_skirt, SKIRT_ISL_0 - 4.0, SKIRT_ISL_1 + 4.0, kind="concrete", wet=True, step=12.0, far=32.0)
surface(w, river_skirt, river_skirt.length - SKIRT_SLIP, river_skirt.length, kind="concrete", wet=True, step=6.0, far=24.0)
# Low stone riverside parapet with warm coping lamps along River_Bank's water edge everywhere except
# across the two River_Skirt mouths, so slow drivers leaving Station 3 scrape safely instead of falling.
for rb_a, rb_b in ((10.0, RB_SKIRT_W - 14.0), (RB_SKIRT_W + 10.0, RB_SKIRT_E - 10.0), (RB_SKIRT_E + 14.0, river_bank.length - 10.0)):
    parapet(river_bank, 1, rb_a, rb_b, height=0.88, tex="wall_low", step=12.0)
    for ls in np.arange(rb_a + 16.0, rb_b - 12.0, 40.0):
        _, rw = river_bank.halves(ls)
        lp, _, lu, _ = river_bank.frame(ls, rw + 0.28)
        if _hits_other_road(river_bank, [lp + lu * 1.15], margin_xy=1.2):
            continue
        tag_rb = ("rb_lamp", int(ls // 160))
        box(w, lp + lu * 1.15, (0.34, 0.34, 0.55), river_bank.line.at(ls)[1], "wall_low", tag_rb, NEAR, bottom=False)
        w.lamp(lp + lu * 1.55, (255, 190, 96), 0.38, 0, 11.0, 22.0, tag_rb)
# Hard closed boards across both mouths of River_Skirt until the player earns PART_SKIRT (coast pattern).
for s_bar, bname, side_s in ((22.0, "skirt_boards_w", 20.5), (river_skirt.length - 18.0, "skirt_boards_e", river_skirt.length - 16.5)):
    barrier(w, river_skirt, s_bar, bname, "boards", wide=10.6, tex="paint_closed_4")
    b_raw = list(w.blocks[-1])
    # Match block `s` to the 4 m sample-index scale used by road_lie() so the solid box sits flush on the board face.
    n_samp = int(round(river_skirt.length / 4.0))
    b_raw[1] = s_bar * ((n_samp * 4.0) / river_skirt.length)
    b_raw[7] = 0  # solid until PART_SKIRT removes it
    w.blocks[-1] = tuple(b_raw)
    w.things[-1] = w.things[-1][:9] + ((4, 0, 170, 3, 0, 0, 0, 0),)
    w.group = bname
    for lx in (-3.6, 3.6):
        w.lamp(river_skirt.place(side_s, lx, 2.7), (255, 60, 40), 0.72, LAMP_BLINKS, 8.0, 5.0)
    w.group = None
for idx_sk, s in enumerate(np.arange(SKIRT_SLIP + 20.0, river_skirt.length - SKIRT_SLIP - 20.0, 24.0)):
    if SKIRT_ISL_0 - 8.0 <= s <= SKIRT_ISL_1 + 8.0:
        continue
    for sk in (-1, 1):
        p, f, u, d = river_skirt.frame(s, sk * 5.2)
        tag = ("skirt_post", int(s // 96))
        panel(p + u * 1.1, d, u, 0.28, 2.4, "post", tag, BOTH, NEAR, (16, 80))
        if idx_sk % 3 == 0 and sk == 1:
            w.lamp(p + u * 2.25, (90, 235, 220), 0.24, 0, 10.0, 0.0, tag)

# ---- Dead-End Chevron Walls & Turn Lane Arrows (visible from 250+ m away!) ----
# Solid walls close behind each boulevard dead end with 3 chasing lit chevron panels pointing into
# the turning, plus painted road_marks_left/_right arrows on the approach lanes; plus clear lit
# stop walls at the cul-de-sac ends of Old_Street and Wing_Jump.
def _dead_end_wall(road, s_wall, approaching_fwd, turn_dir, tag_name, tex="chevron", arrow_offsets=(38.0, 68.0, 98.0, 128.0), wide_pad=1.6):
    """Build a solid chevron wall across a dead end visible from afar and optional approach lane arrows.

    `approaching_fwd`: +1 when drivers approach in increasing `s`, -1 when approaching in decreasing `s`.
    `turn_dir`: +1 right turn, -1 left turn, 0 straight cul-de-sac stop.
    """
    p, f, u, d = road.frame(s_wall, 0.0)
    fwd = f if approaching_fwd > 0 else -f
    rt = d if approaching_fwd > 0 else -d
    left_w, right_w = road.halves(s_wall)
    wide = left_w + right_w + wide_pad
    high = 3.8
    tag = ("dead_end", tag_name)
    # Tall solid concrete wall visible from 250+ m away (ALWAYS layer).
    box(w, p + u * (high / 2.0), (1.4, wide, high), fwd, ("barrier_concrete", "concrete"), tag, ALWAYS, bottom=False)
    w.block(road, s_wall, 1.2, 0.0, (left_w + right_w) / 2.0 + 0.5, high=high)
    # Three big glowing chevron boards across the wall face (chase in direction of turn when turn_dir != 0).
    face_p = p - fwd * 0.78 + u * 2.15
    u_left, u_right = (0, 128) if turn_dir >= 0 else (128, 0)
    offsets = (-wide * 0.30, 0.0, wide * 0.30)
    if turn_dir < 0:
        offsets = offsets[::-1]
    for ci, x_off in enumerate(offsets):
        cp = face_p + rt * x_off
        sx = rt * (wide * 0.145)
        sz = u * 1.28
        st_id = (STYLE_CHEV_0 + ci) if turn_dir != 0 else None
        w.face([cp - sx - sz, cp - sx + sz, cp + sx + sz, cp + sx - sz],
               [(u_left, 128), (u_left, 0), (u_right, 0), (u_right, 128)],
               tex, BOTH | GLOW, ALWAYS, tag, style=st_id)
        w.lamp(cp - fwd * 0.35, (255, 180, 48), 0.92, 0, 18.0, 0.0, tag, style=st_id)
    # Steady top red beacon lamps at both corners so the wall reads as a hard end even between flashes.
    for ex in (-wide * 0.44, wide * 0.44):
        w.lamp(p - fwd * 0.5 + rt * ex + u * (high + 0.45), (255, 55, 40), 0.72, LAMP_BLINKS, 10.0, 0.0, tag)
    # Painted lane turn arrows on the asphalt leading up to the turning.
    if turn_dir != 0 and arrow_offsets:
        mark_tex = "road_marks_right" if turn_dir > 0 else "road_marks_left"
        for dist in arrow_offsets:
            sa = s_wall - approaching_fwd * dist
            if sa < 4.0 or sa > road.length - 4.0:
                continue
            for lane_off in (-3.2, 0.0, 3.2):
                ap, af, au, ad = road.frame(sa, 0.0)
                afwd = af if approaching_fwd > 0 else -af
                art = ad if approaching_fwd > 0 else -ad
                mp = ap + art * lane_off + au * 0.04
                w.face([mp - art * 1.4 - afwd * 2.6, mp - art * 1.4 + afwd * 2.6,
                        mp + art * 1.4 + afwd * 2.6, mp + art * 1.4 - afwd * 2.6],
                       [(0, 128), (0, 0), (128, 0), (128, 128)],
                       mark_tex, ROAD | CLEAR, NEAR, tag)

# Register the three chasing chevron light styles once (r_city.c pulses them in order).
for _ci in range(3):
    w.thing("lights", west_ave, 12.0 + _ci * 2.0, name=f"turn_chev_{_ci}", p=(STYLE_CHEV_0 + _ci, 1))

# The four avenue ends (close behind each turning, seen cleanly from 250+ m down the straight):
#   West_Ave south (heading -y): South_West turns LEFT (+x)
#   West_Ave north (heading +y): North_West turns RIGHT (+x)
#   East_Ave south (heading -y): South_East turns RIGHT (-x)
#   East_Ave north (heading +y): North_East turns LEFT (-x)
_dead_end_wall(west_ave, 7.5, -1, -1, "west_south", wide_pad=-0.6)
_dead_end_wall(west_ave, west_ave.length - 7.5, 1, 1, "west_north")
_dead_end_wall(east_ave, 7.5, -1, 1, "east_south")
_dead_end_wall(east_ave, east_ave.length - 7.5, 1, -1, "east_north")
# Cul-de-sac ends of Old_Street (weathered old_chevron) and Wing_Jump rooftop pad:
_dead_end_wall(old_street, old_street.length - 4.5, 1, 0, "old_street_end", tex="old_chevron", arrow_offsets=())
_dead_end_wall(wing_jump, wing_jump.length - 5.0, 1, 0, "wing_jump_end", tex="chevron", arrow_offsets=())

OLD_SOLID_END = min(old_street.length - 36.0, 204.0)
surface(w, old_street, 0.0, 44.0, kind="asphalt", step=6.0, far=20.0)
surface(w, old_street, OLD_SOLID_END, old_street.length, kind="asphalt", step=6.0, far=20.0)
for a, b in pieces(old_street, 44.0, OLD_SOLID_END):
    tag = ("old_road", round(a, 1))
    s = steps(a, b, 8.0)
    p0, p1 = old_street.place(s, -old_street.half), old_street.place(s, old_street.half)
    for i in range(len(s) - 1):
        v0 = -(s[i] * 16 % 128)
        v1 = v0 - (s[i + 1] - s[i]) * 16
        w.face([p0[i], p0[i + 1], p1[i + 1], p1[i]], [(0, v0), (0, v1), (128, v1), (128, v0)],
               "old_far", ROAD | OLD | GLOW, ALWAYS, tag)
    for sk in (-1, 1):
        for q in np.arange(a + 8.0, b, 18.0):
            p, f, u, d = old_street.frame(q, sk * (old_street.half + 0.2))
            panel(p + u * 1.2, d, u, 0.5, 2.2, "old_lamp", tag, BOTH | CLEAR | OLD | GLOW, NEAR)
            w.lamp(p + u * 2.0, (175, 210, 255), 0.25, 0, 10.0, 0.0, tag)


# ============================================================================
# 12. TUNNELS, BRIDGES, PARAPETS & STREET LAMPS
# ============================================================================
city_tunnel(approach, 0.0, TUNNEL_END, high=6.4, lit=False, face="rock", mouth=(22.0, 18.0))
for s in np.arange(30.0, TUNNEL_END - 10.0, 30.0):
    for sk in (-1, 1):
        w.lamp(approach.place(s, sk * (approach.half - 0.15), 1.1), (255, 110, 40), 0.14, LAMP_ROW, 5.0, 0.0)

# Approach panoramic viaduct: low city-side parapet (0.50 m) hanging 97 m above the glowing sea of lights!
app_br0 = near_xy(approach, 95, -445)
parapet(approach, -1, TUNNEL_END, app_br0, height=0.50)
parapet(approach, -1, app_br0, approach.length, height=1.0)
parapet(approach, 1, TUNNEL_END, approach.length, height=1.05)
city_lamps(approach, side=1, s0=TUNNEL_END + 30.0, s1=approach.length - 20.0, colour=(255, 185, 95), reach=10.0, power=50.0, bake_every=3)
city_deck(approach, TUNNEL_END, app_br0, thick=1.8, piers=130.0, ground_fn=9.0)
city_deck(approach, app_br0, approach.length - 10.0, thick=1.1, piers=0.0)

# The Ring: concrete deck (twin portal piers along Ring_under so zero piers block the road!), parapets, golden lamp necklace!
ring_sig_n = near_xy(ring, 55, 700)
ring_sig_s = near_xy(ring, 0, -300)
city_deck(ring, 0.0, ring.length, thick=1.8, piers=96.0, ground_fn=lambda x, y: float(ground(x, y)),
          portal_ranges=((ru_s0 - 10.0, ru_s1 + 10.0),),
          skip_piers=((ru_s0 - 115.0, ru_s0 + 12.0), (ru_s0 + 375.0, ru_s0 + 445.0), (ru_s1 - 12.0, ru_s1 + 115.0)))
parapet(ring, -1, 0.0, ring_sig_s - 40.0, height=1.02)
parapet(ring, -1, ring_sig_s - 40.0, ring_sig_s + 40.0, height=0.52)
parapet(ring, -1, ring_sig_s + 40.0, ring_sig_n - 40.0, height=1.02)
parapet(ring, -1, ring_sig_n - 40.0, ring_sig_n + 40.0, height=0.52)
parapet(ring, -1, ring_sig_n + 40.0, ring.length, height=1.02)
parapet(ring, 1, 0.0, ring.length, height=1.02)
city_lamps(ring, side=-1, every=30.0, colour=(255, 195, 105), size=0.58, reach=10.2, power=54.0, bake_every=3)

# Four Ring ramps: open decks + parapets + lighting (no mesh gates blocking driving lanes).
for r_ramp in (ramp_se, ramp_ne, ramp_nw, ramp_sw):
    city_deck(r_ramp, 40.0, r_ramp.length - 40.0, thick=1.4, piers=90.0, ground_fn=lambda x, y: float(ground(x, y)))
    parapet(r_ramp, -1)
    parapet(r_ramp, 1)
    city_lamps(r_ramp, side=1, every=60.0, colour=(255, 180, 90), reach=9.8, power=36.0, post=False, bake_every=2)

# Great Bridge (Harbour): twin portal piers along Bridge_under + lit catenary suspension cables & warning lamps before bridge_gate!
city_deck(great_bridge, 0.0, great_bridge.length, thick=1.8, piers=110.0, ground_fn=-2.0,
          portal_ranges=((230.0, 600.0),),
          skip_piers=((130.0, 250.0), (580.0, 700.0)))
parapet(great_bridge, -1)
parapet(great_bridge, 1, 0.0, 126.0)
parapet(great_bridge, 1, 160.0, 670.0)
parapet(great_bridge, 1, 706.0, great_bridge.length)
city_lamps(great_bridge, side=1, every=45.0, colour=(255, 145, 70), reach=10.0, power=44.0, bake_every=3)
# Approach warning lamps along both rails from 200 m before bridge_gate (s = 160..352 m) so the closure is clear from afar!
for s_w in np.arange(164.0, 354.0, 26.0):
    for sk_w in (-1, 1):
        w.lamp(great_bridge.place(s_w, sk_w * 6.0, 1.85), (255, 72, 42), 0.55, LAMP_BLINKS, 10.0, 0.0, ("gb_warn", int(s_w // 120)))
# Bright studs along both rails sell the deck line and height across the open bay.
for s_gb in np.arange(140.0, great_bridge.length - 40.0, 28.0):
    for sk_gb in (-1, 1):
        w.lamp(great_bridge.place(s_gb, sk_gb * 6.1, 1.3), (255, 195, 95) if sk_gb > 0 else (110, 220, 255),
               0.24, LAMP_ROW, 8.0, 0.0, ("gb_studs", int(s_gb // 140)))
_gb_pylons = (780.0, 1080.0, 1340.0)
for bx in _gb_pylons:
    for by in (335.0, 355.0):
        box(w, (bx, by, 38.0), (2.2, 2.2, 32.0), (1, 0, 0), "pillar", ("harbour_pylon", int(bx)), ALWAYS, bottom=False)
        w.lamp((bx, by, 54.5), (255, 45, 35), 1.15, LAMP_BLINKS, 20.0, 0.0, ("harbour_pylon", int(bx)))
# Twin glowing suspension cables draping between the pylons and down to the deck approaches!
for by in (334.5, 355.5):
    for x0, x1 in ((640.0, 780.0), (780.0, 1080.0), (1080.0, 1340.0), (1340.0, 1420.0)):
        segs = 6
        xs = np.linspace(x0, x1, segs + 1)
        for i_c in range(segs):
            xa, xb = float(xs[i_c]), float(xs[i_c + 1])
            def _cat_z(xv):
                if x0 == 640.0:
                    t = (xv - 640.0) / 140.0
                    return 29.4 + 24.6 * (t * t)
                if x1 == 1420.0:
                    t = (1420.0 - xv) / 80.0
                    return 29.4 + 24.6 * (t * t)
                t = (xv - (x0 + x1) / 2.0) / ((x1 - x0) / 2.0)
                return 29.8 + 24.2 * (t * t)
            za, zb = _cat_z(xa), _cat_z(xb)
            pa, pb = np.array([xa, by, za]), np.array([xb, by, zb])
            tag_c = ("gb_cable", int(x0))
            panel((pa + pb) / 2.0, unit(pb - pa), (0.0, 0.0, 1.0), float(np.linalg.norm(pb - pa)), 0.45,
                  "pillar", tag_c, BOTH, ALWAYS, (128, 16))
            if i_c % 2 == 1:
                w.lamp((pa + pb) / 2.0, (255, 130, 65), 0.34, LAMP_ROW, 10.0, 0.0, tag_c)

city_deck(flats_way, 0.0, 240.0, thick=1.6, piers=96.0, ground_fn=lambda x, y: float(ground(x, y)))
parapet(flats_way, -1)
parapet(flats_way, 1)
city_lamps(flats_way, side=1, every=45.0, colour=(255, 195, 120), reach=10.0, power=44.0, bake_every=3)
# Approach warning lamps along both rails from 200 m before flats_gate (s = 140..332 m).
for s_fw in np.arange(144.0, 334.0, 26.0):
    for sk_fw in (-1, 1):
        w.lamp(flats_way.place(s_fw, sk_fw * 6.0, 1.85), (255, 72, 42), 0.55, LAMP_BLINKS, 10.0, 0.0, ("fw_warn", int(s_fw // 120)))

# Market Underpass: continuous warm sodium stalls, glowing colourful awnings & shutters to the far exit!
city_tunnel(market, 150.0, market.length - 150.0, wall="tunnel_wall", roof="under_deck",
            high=5.2, every=60.0, colour=(255, 152, 48), face="concrete", mouth=(8.0, 4.0), reach=6.4, power=42.0)
for idx_st, s_st in enumerate(np.arange(168.0, market.length - 152.0, 44.0)):
    for sk in (-1, 1):
        p, f, u, d = market.frame(s_st, sk * 6.80)
        tag_m = ("road", market.name, round(np.floor(s_st / PIECE) * PIECE, 1))
        stex = ("shop_a", "shop_b", "shop_c", "shop_d", "shutter_shop")[(idx_st + (sk > 0) * 2) % 5]
        panel(p + u * 2.0, -sk * f, u, 11.0, 3.8, stex, tag_m, WINDOWS, ALWAYS, (128, 128))
        panel(p + u * 4.15 - d * (sk * 0.55), -sk * f, u, 14.0, 1.05, "awning", tag_m, BOTH | GLOW, ALWAYS, (128, 64))
        w.lamp(p + u * 3.7 - d * (sk * 0.9), (255, 165, 68), 0.28, LAMP_ROW, 8.0, 0.0, tag_m)
for s_p in np.arange(210.0, market.length - 200.0, 72.0):
    p, f, u, d = market.frame(s_p, 0.0)
    tag = ("road", market.name, round(np.floor(s_p / PIECE) * PIECE, 1))
    box(w, p + u * 2.6, (2.2, 1.5, 5.2), f, "pillar", tag, ALWAYS, bottom=False, top=False)
    panel(p - f * 1.15 + u * 1.2, d, u, 1.5, 1.8, "chevron", tag, BOTH, NEAR)
    panel(p + f * 1.15 + u * 1.2, -d, u, 1.5, 1.8, "chevron", tag, BOTH, NEAR)
    w.block(market, s_p, 1.1, 0.0, 0.78, 0.0, 5.2, kind="hard")

# Tram Tunnel: unmistakable cool turquoise service strips & cyan alcove lamps (contrasts warm Market!).
city_tunnel(tram_tunnel, 140.0, tram_tunnel.length - 140.0, wall="tunnel_wall", roof="tunnel_roof",
            high=5.4, every=48.0, colour=(55, 235, 230), face="concrete", mouth=(8.0, 4.0), reach=5.8, power=28.0)
for s_ts in np.arange(164.0, tram_tunnel.length - 156.0, 48.0):
    for sk in (-1, 1):
        left_t, right_t = tram_tunnel.halves(np.array([s_ts]))
        xt = sk * (float((left_t if sk < 0 else right_t)[0]) + 0.04)
        p, f, u, d = tram_tunnel.frame(s_ts, xt)
        tag_t = ("road", tram_tunnel.name, round(np.floor(s_ts / PIECE) * PIECE, 1))
        panel(p + u * 2.35, -sk * f, u, 16.0, 0.42, "sign_b", tag_t, GLOW, ALWAYS, (128, 32))
        w.lamp(p + u * 2.35 - d * (sk * 0.4), (55, 235, 230), 0.28, LAMP_ROW, 8.0, 0.0, tag_t)
for idx, frac in enumerate((0.26, 0.42, 0.58, 0.74)):
    sc = tram_tunnel.length * frac
    side_k = -1 if idx % 2 == 0 else 1
    w.lamp(tram_tunnel.place(sc, side_k * 7.8, 3.6), (80, 240, 255), 0.40, 0, 10.0, 0.0)

# Park Tower spiral + Park_Roof: muted parking-deck tubes inside the spiral (fading out well before the open roof!).
parapet(park_tower, 1, height=1.25, tex="barrier_concrete", step=6.0)
parapet(park_tower, -1, height=1.40, tex="wall_low", step=6.0)
for idx_pt, s_pt in enumerate(np.arange(14.0, park_tower.length - 86.0, 20.0)):
    tag_pt = ("pt_tubes", idx_pt // 4)
    p_in, f_in, u_in, d_in = park_tower.frame(s_pt, -4.3)
    panel(p_in + u_in * 2.2, f_in, u_in, 4.6, 0.24, "wall_white", tag_pt, BOTH | GLOW, NEAR, (128, 32))
    w.lamp(park_tower.place(s_pt, -1.8, 3.0), (195, 210, 228), 0.28, LAMP_ROW, 13.0, 20.0 if idx_pt % 2 == 0 else 0.0, tag_pt)
    w.lamp(park_tower.place(s_pt, 4.4, 1.15), (255, 185, 75), 0.26, LAMP_ROW, 8.0, 0.0, tag_pt)
# Wing_Jump takeoff & landing hall: muted parking-deck tubes starting cleanly off the roof + blue edge reflectors!
for idx_wj, s_wj in enumerate(list(np.arange(38.0, WING_GAP_AT - 4.0, 16.0)) + list(np.arange(WING_GAP_AT + WING_GAP_LEN + 10.0, wing_jump.length - 10.0, 20.0))):
    tag_wj = ("wj_tubes", idx_wj // 4)
    for sk_wj in (-1, 1):
        p_w, f_w, u_w, d_w = wing_jump.frame(s_wj, sk_wj * 3.8)
        if not _hits_other_road(wing_jump, [p_w + u_w * 2.4, p_w + f_w * 2.4 + u_w * 2.4, p_w - f_w * 2.4 + u_w * 2.4], margin_xy=0.8):
            panel(p_w + u_w * 2.4, f_w, u_w, 4.4, 0.24, "wall_white", tag_wj, BOTH | GLOW, NEAR, (128, 32))
        w.lamp(p_w + u_w * 0.9, (95, 215, 255), 0.28, LAMP_ROW, 8.0, 0.0, tag_wj)
    w.lamp(wing_jump.place(s_wj, 0.0, 4.0), (195, 218, 240), 0.24, LAMP_ROW, 15.0, 24.0, tag_wj)
# 30x30 core stays strictly inside the 22.5 m inner spiral radius (corner = 21.2 m < 22.5 m!).
sky_block(PARK_CX, PARK_CY, 0.0, 30.0, 30.0, PARK_Z - 0.1, tex="concrete", roof="asphalt_plain", lit=False, tag=("park_core",))
# Annular rooftop infield ring around park_core, omitting a generous spiral opening back behind
# Park_Tower's final 130 m (z_hi = 8.5 m) so the camera 7 m behind & 2.6 m above never dips under the deck!
_pr_ang = np.linspace(0.0, 2.0 * np.pi, 17)
for _k in range(16):
    a0, a1 = float(_pr_ang[_k]), float(_pr_ang[_k + 1])
    q_in = [(PARK_CX + 14.5 * np.cos(a0), PARK_CY + 14.5 * np.sin(a0), PARK_Z - 0.06),
            (PARK_CX + 31.4 * np.cos(a0), PARK_CY + 31.4 * np.sin(a0), PARK_Z - 0.06),
            (PARK_CX + 31.4 * np.cos(a1), PARK_CY + 31.4 * np.sin(a1), PARK_Z - 0.06),
            (PARK_CX + 14.5 * np.cos(a1), PARK_CY + 14.5 * np.sin(a1), PARK_Z - 0.06)]
    if not _hits_other_road(park_roof, q_in + [tuple(np.mean(q_in, axis=0))], margin_xy=1.5, z_lo=0.2, z_hi=8.5):
        w.face(q_in, [(0, 0), (128, 0), (128, 128), (0, 128)], "asphalt_plain", 0, ALWAYS, ("park_roof_pad",))
# Low rooftop parapet around Park_Roof (leaving open exits for Park_Jump, Wing_Jump & Circles_Ramp).
parapet(park_roof, 1, 8.0, CIRCLES_GATE_S - 14.0, height=0.95, tex="barrier_concrete", step=8.0)
parapet(park_roof, 1, CIRCLES_GATE_S + 14.0, PARK_JUMP_S - 16.0, height=0.95, tex="barrier_concrete", step=8.0)
parapet(park_roof, 1, WING_JUMP_S + 18.0, park_roof.length - 8.0, height=0.95, tex="barrier_concrete", step=8.0)
city_deck(circles_ramp, 0.0, circles_ramp.length, thick=1.3, piers=60.0, ground_fn=9.0)
city_lamps(circles_ramp, side=1, every=36.0, colour=(255, 200, 95), size=0.40, reach=10.0, power=0.0, post=False)
# Shuttered rooftop gate barring Circles_Ramp until all eight circle lamps burn.
concrete_gate(circles_ramp, 18.0, "circles_gate", tex="shutter_shop", high=2.5)
w.thing("lights", park_roof, 10.0, name="circles_done", p=(STYLE_CIRCLES_SEVEN_0, 2))

# Realistic rubber drift tracks on Park_Roof: 3 overlapping incomplete pairs of thin lines
# (0.26 m wide, 1.50 m wheel track apart) in weathered dark asphalt/rubber (tunnel_roof, NOT black),
# each sweeping ~165..285 deg without closing and trailing smoothly outwards at the exit!
for tr_i, (ocx, ocy, r_in, a_start_deg, a_span_deg, tail_out, segs) in enumerate((
    ( 0.7, -0.6, 36.6,  18.0, 285.0, 3.6, 34),
    (-1.3,  1.0, 35.1, 132.0, 255.0, 3.2, 30),
    ( 1.4,  1.2, 38.6, 205.0, 165.0, 2.8, 22),
)):
    ts = np.linspace(0.0, 1.0, segs + 1)
    ang = np.radians(a_start_deg + a_span_deg * ts)
    # Last 18% of each skid arc peels gently outwards as the drift straightens out.
    tail = np.clip((ts - 0.82) / 0.18, 0.0, 1.0) ** 1.8 * tail_out
    for wheel_off in (0.0, 1.50):
        rr = r_in + wheel_off + tail
        w_half = 0.13  # 0.26 m tyre contact patch width
        for k in range(segs):
            a0, a1 = float(ang[k]), float(ang[k + 1])
            r0, r1 = float(rr[k]), float(rr[k + 1])
            p00 = (PARK_CX + ocx + (r0 - w_half) * np.cos(a0), PARK_CY + ocy + (r0 - w_half) * np.sin(a0), PARK_Z + 0.04)
            p01 = (PARK_CX + ocx + (r0 + w_half) * np.cos(a0), PARK_CY + ocy + (r0 + w_half) * np.sin(a0), PARK_Z + 0.04)
            p11 = (PARK_CX + ocx + (r1 + w_half) * np.cos(a1), PARK_CY + ocy + (r1 + w_half) * np.sin(a1), PARK_Z + 0.04)
            p10 = (PARK_CX + ocx + (r1 - w_half) * np.cos(a1), PARK_CY + ocy + (r1 - w_half) * np.sin(a1), PARK_Z + 0.04)
            w.face([p00, p10, p11, p01], [(0, 0), (128, 0), (128, 32), (0, 32)],
                   "tunnel_roof", 0, NEAR, ("park_skids", tr_i))

# Eight dark rooftop lamps spaced every 45 deg around Park_Roof (STYLE_CIRCLE_0..7 = 60..67).
for idx_c in range(8):
    s_c = (idx_c + 0.5) * park_roof.length / 8.0
    ang_c = (idx_c + 0.5) * (2.0 * np.pi / 8.0)
    lx = PARK_CX + (PARK_ROOF_R + 7.2) * np.cos(ang_c)
    ly = PARK_CY + (PARK_ROOF_R + 7.2) * np.sin(ang_c)
    rad_dir = np.array([np.cos(ang_c), np.sin(ang_c), 0.0])
    tan_dir = np.array([-np.sin(ang_c), np.cos(ang_c), 0.0])
    tag_c = ("circle_lamp", idx_c)
    panel((lx, ly, PARK_Z + 2.7), tan_dir, (0.0, 0.0, 1.0), 0.36, 5.4, "lamp_post", tag_c, BOTH, ALWAYS, (16, 128))
    panel((lx - rad_dir[0] * 1.2, ly - rad_dir[1] * 1.2, PARK_Z + 5.2), rad_dir, (0.0, 0.0, 1.0), 2.4, 0.30, "lamp_post", tag_c, BOTH, ALWAYS, (64, 16))
    panel((lx - rad_dir[0] * 2.2, ly - rad_dir[1] * 2.2, PARK_Z + 5.0), tan_dir, (0.0, 0.0, 1.0), 1.8, 0.72,
          "screen_white", tag_c, BOTH | GLOW, ALWAYS, style=STYLE_CIRCLE_0 + idx_c)
    w.lamp((lx - rad_dir[0] * 2.2, ly - rad_dir[1] * 2.2, PARK_Z + 4.8), (255, 215, 105), 0.85, 0, 22.0, 0.0,
           tag_c, style=STYLE_CIRCLE_0 + idx_c)
    w.thing("lights", park_roof, s_c, x=7.0, name=f"circle_lamp_{idx_c}", p=(STYLE_CIRCLE_0 + idx_c, 2))

# Opposite Dark Tower (just east of Park_Roof at x = -430, y = 230): all windows light up in a
# GIANT GLOWING "7" (6 cascading tiers, STYLE_CIRCLES_SEVEN_0..5) once all eight circle lamps burn!
sky_block(-430.0, PARK_CY, 9.0, 22.0, 52.0, 74.0, tex="block_d", lit=False, tag=("circles_tower",))
_SEVEN_TIERS = [
    # (tier_idx, z_mid, y_mid, width_y, height_z) — west-facing facade (-X): +Y is left, -Y is right!
    (0, 32.0, PARK_CY + 10.0, 11.0, 6.4),   # bottom of stem (shifted left/+Y)
    (1, 40.0, PARK_CY + 5.0, 11.0, 6.4),    # lower-mid stem
    (2, 48.0, PARK_CY + 0.0, 11.0, 6.4),    # mid stem
    (3, 56.0, PARK_CY - 5.0, 11.0, 6.4),    # upper-mid stem
    (4, 64.0, PARK_CY - 10.0, 11.0, 6.4),   # top-right shoulder
    (5, 73.0, PARK_CY + 0.0, 40.0, 7.2),    # bold full horizontal top bar of the "7"!
]
for t_idx, tz, ty, tw, th in _SEVEN_TIERS:
    tag_7 = ("circles_seven", t_idx)
    panel((-441.4, ty, tz), (0.0, -1.0, 0.0), (0.0, 0.0, 1.0), tw, th, "windows",
          tag_7, WINDOWS | GLOW, ALWAYS, (128 * max(1, round(tw / 6.0)), 128), style=STYLE_CIRCLES_SEVEN_0 + t_idx)
    n_bulbs = 4 if tw > 20.0 else 2
    for bk in range(n_bulbs):
        by = ty + (bk - (n_bulbs - 1) / 2.0) * (10.0 if tw > 20.0 else 4.5)
        w.lamp((-442.4, by, tz), (255, 215, 95), 0.90, 0, 24.0, 0.0, tag_7, style=STYLE_CIRCLES_SEVEN_0 + t_idx)
    w.thing("lights", park_roof, 10.0 + t_idx * 4.0, name=f"circles_seven_{t_idx}", p=(STYLE_CIRCLES_SEVEN_0 + t_idx, 2))

# Two weathered `seven` boards at un-signposted secret ways: Wing_Jump (Park_Roof) & River_Skirt!
seven(w, park_roof, WING_JUMP_S + 16.0, 1)
seven(w, river_bank, near_xy(river_bank, -190, -345) - 24.0, 1)

# Photo Place 1 (photo_city): photographer on a rooftop scaffold beside Park_Jump capturing our
# car in mid-air (condition 1) with Park Tower, the giant "7" tower and downtown skyline behind!
P1_S, P1_X, P1_H = PARK_GAP_AT + 16.0, 14.5, -1.2
p1_pos, p1_f, p1_u, p1_d = park_jump.frame(P1_S, P1_X)
p1_f_lvl = unit(p1_f * [1.0, 1.0, 0.0])
box(w, p1_pos + np.array([0.0, 0.0, P1_H - 0.18]), (3.6, 3.0, 0.32), p1_f_lvl, "wood_deck", ("photo1_scaf",), ALWAYS)
for ds_sc in (-1.5, 1.5):
    for dx_sc in (-1.2, 1.2):
        q_sc = park_jump.place(P1_S + ds_sc, P1_X + dx_sc, P1_H - 0.2)
        z_g = 9.0
        box(w, (q_sc[0], q_sc[1], (q_sc[2] + z_g) / 2.0), (0.20, 0.20, max(q_sc[2] - z_g, 1.0)),
            p1_f_lvl, "pillar", ("photo1_scaf",), NEAR, top=False, bottom=False)
w.thing("photo", park_jump, P1_S, x=P1_X, h=P1_H, name="photo_city", p=(1, 1, 0, 2400, -4))

# Photo Place 7 (photo_under): photographer on a steel inspection catwalk beside Ring_under
# capturing our car upside down (condition 2) with the Ring motorway, traffic & city skyline over it!
P7_S, P7_X, P7_H = 410.0, -12.5, 3.2
p7_pos = ring_under.place(P7_S, P7_X, P7_H)
box(w, (p7_pos[0], p7_pos[1], p7_pos[2] - 0.20), (4.2, 2.8, 0.34), (1.0, 0.0, 0.0), "steel_deck", ("photo7_cat",), ALWAYS)
for dx_c in (-1.7, 1.7):
    box(w, (p7_pos[0] + dx_c, p7_pos[1], (p7_pos[2] + 22.0) / 2.0), (0.22, 0.22, 22.0 - p7_pos[2]),
        (1.0, 0.0, 0.0), "pillar", ("photo7_cat",), NEAR, top=False, bottom=False)
w.thing("photo", ring_under, P7_S, x=P7_X, h=P7_H, name="photo_under", p=(7, 2, 0, 2400, -14))

# Steel Tower flank: twin glass slabs with a 58 m sky-bridge portal 10 m above Ramp_SE!
sky_block(498.0, 136.0, 8.0, 24.0, 136.0, 44.0, tex="block_f", roof="block_roof", lit=True, tag=("steel_tower_bldg",))
sky_block(498.0, 318.0, 8.0, 24.0, 118.0, 44.0, tex="block_f", roof="block_roof", lit=True, tag=("steel_tower_bldg",))
sky_block(498.0, 231.5, 27.5, 24.0, 55.0, 24.5, tex="block_f", roof="block_roof", lit=True, tag=("steel_tower_bldg",))
for s in np.arange(60.0, steel_tower.length - 45.0, 45.0):
    w.lamp(steel_tower.place(s, 0.0, 3.4), (95, 225, 255), 0.34, LAMP_ROW, 10.0, 36.0)


# ============================================================================
# 13. SIGNAL STREET (WET NEON CANYON), ANSWERING WORLD & BOULEVARDS
# ============================================================================
def _sig_neon_style(s_pos):
    """Map position along Signal Street into 6 south-to-north neon wave bands (STYLE_NEON_WAVE_0..5)."""
    return STYLE_NEON_WAVE_0 + min(5, max(0, int((s_pos - 120.0) // 105.0)))


city_row(signal_st, -1, 155, 215, kinds=("a", "c", "e"), heights=(5, 6, 8), depth=14, gap=3.5, shops=True, signs=list("acegik"), seed=10, off=2.6, sign_style_fn=_sig_neon_style)
city_row(signal_st, -1, 280, 520, kinds=("b", "d", "f", "a"), heights=(6, 7, 9, 5), depth=15, gap=4.0, shops=True, signs=list("bdfhjl"), seed=11, off=2.6, sign_style_fn=_sig_neon_style)
city_row(signal_st, -1, 600, 745, kinds=("c", "e", "a"), heights=(4, 5, 6), depth=14, gap=4.0, shops=True, signs=list("abghkl"), seed=12, off=2.6, sign_style_fn=_sig_neon_style)

city_row(signal_st, 1, 155, 410, kinds=("b", "c", "f"), heights=(5, 7, 9), depth=15, gap=4.0, shops=True, signs=list("bdhjkl"), seed=13, off=2.6, sign_style_fn=_sig_neon_style)
city_row(signal_st, 1, 475, 515, kinds=("a", "d"), heights=(5, 6), depth=14, gap=3.5, shops=True, signs=list("ace"), seed=14, off=2.6, sign_style_fn=_sig_neon_style)
city_row(signal_st, 1, 560, 595, kinds=("d", "e"), heights=(5, 8), depth=14, gap=3.5, shops=True, signs=list("egi"), seed=15, off=2.6, sign_style_fn=_sig_neon_style)
for s_ov, sk_ov, t_ov in ((60.0, -1, "sign_c"), (95.0, 1, "sign_b"), (633.0, -1, "sign_e"), (715.0, 1, "sign_a"), (745.0, -1, "sign_d")):
    p_o, f_o, u_o, d_o = signal_st.frame(s_ov, sk_ov * 8.2)
    st_ov = _sig_neon_style(s_ov)
    tag_o = ("sig_over", st_ov, int(s_ov))
    double_panel(p_o + u_o * 6.5, d_o, u_o, 7.5, 4.2, t_ov, tag_o, CLEAR | GLOW, ALWAYS, style=st_ov)
    w.lamp(p_o + u_o * 6.5 - f_o * 0.4, _NEON.get(t_ov[-1], _PINK), 0.46, 0, 14.0, 0.0, tag_o, style=st_ov)
for idx_nw in range(6):
    w.thing("lights", signal_st, 140.0 + idx_nw * 105.0, name=f"sig_neon_{idx_nw}", p=(STYLE_NEON_WAVE_0 + idx_nw, 0))

centre_lamps(signal_st, every=30.0, s0=30.0, s1=signal_st.length - 20.0, height=8.4,
             colours=((70, 210, 255), (255, 85, 165)), size=0.48, reach=10.2, power=54.0, bake_every=2)

# --- Meeting 3: Signal Street in Time (six gantries + 120 BPM beat beacon on gantry 0!) ---
for idx, s_sig in enumerate((170.0, 275.0, 380.0, 485.0, 590.0, 695.0)):
    p, f, u, d = signal_st.frame(s_sig)
    lw_g, rw_g = signal_st.halves(s_sig)
    lx_g, rx_g = -(float(lw_g) + 0.9), float(rw_g) + 0.9
    tag_g = ("sig_gantry", idx)
    for gx_p in (lx_g, rx_g):
        panel(p + d * gx_p + u * 3.1, d, u, 0.4, 6.2, "pillar", tag_g, BOTH, NEAR, (16, 128))
    panel(p + d * ((lx_g + rx_g) / 2.0) + u * 6.0, d, u, (rx_g - lx_g) + 0.6, 0.5, "pillar", tag_g, BOTH, ALWAYS, (256, 16))
    for lx in (-2.8, 2.8):
        w.lamp(p + d * lx + u * 5.65 - f * 0.3, (255, 40, 45), 0.50, 0, 10.0, 0.0, tag=("sig_red", idx), style=STYLE_SIG_RED_0 + idx)
        w.lamp(p + d * lx + u * 5.25 - f * 0.3, (50, 255, 115), 0.54, 0, 10.0, 0.0, tag=("sig_grn", idx), style=STYLE_SIG_GRN_0 + idx)
    if idx == 0:
        # Distinct central amber beat beacon on gantry 0 pulsing at 120 BPM to invite a timed flash.
        w.lamp(p + u * 6.50 - f * 0.35, (255, 200, 50), 0.64, 0, 16.0, 0.0, tag=("sig_beat",), style=STYLE_SIG_BEAT)
        w.thing("lights", signal_st, s_sig, name="sig_beat", p=(STYLE_SIG_BEAT, 2))
    w.thing("lights", signal_st, s_sig, name=f"sig_red_{idx}", p=(STYLE_SIG_RED_0 + idx, 0))
    w.thing("lights", signal_st, s_sig, name=f"sig_grn_{idx}", p=(STYLE_SIG_GRN_0 + idx, 2))
w.thing("lights", signal_st, 695.0, name="signal_wave_done", p=(STYLE_SIGNAL_DONE, 2))

# --- Meeting 2: The Last Bus Stop Shelter on Signal Street (s = 538 m, east bay) ---
BUS_STOP_S = 538.0
pbs, fbs, ubs, dbs = signal_st.frame(BUS_STOP_S, 7.6)
fbs_lvl = unit(fbs * [1.0, 1.0, 0.0])
dbs_lvl = np.cross(fbs_lvl, [0.0, 0.0, 1.0])
tag_bs = ("bus_stop",)
# Shelter back wall, side glass frames, bench, and overhanging canopy roof right beside the kerb.
panel(pbs + dbs_lvl * 1.45 + np.array([0.0, 0.0, 1.45]), fbs_lvl, [0.0, 0.0, 1.0], 6.4, 2.9, "shop_b", tag_bs, BOTH, ALWAYS, (128, 128))
for sf in (-3.1, 3.1):
    panel(pbs + fbs_lvl * sf + dbs_lvl * 0.35 + np.array([0.0, 0.0, 1.45]), dbs_lvl, [0.0, 0.0, 1.0], 2.2, 2.9, "pillar", tag_bs, BOTH, NEAR, (48, 128))
box(w, pbs + dbs_lvl * 0.25 + np.array([0.0, 0.0, 2.95]), (6.8, 2.8, 0.22), fbs_lvl, "concrete", tag_bs, ALWAYS)
box(w, pbs + dbs_lvl * 0.85 + np.array([0.0, 0.0, 0.45]), (3.6, 0.65, 0.36), fbs_lvl, "wood_deck", tag_bs, NEAR, bottom=False)
# Bus stop pole + glowing warm shelter fascia & overhead light box (turns OFF once the bus takes them!).
panel(pbs - fbs_lvl * 4.2 - dbs_lvl * 0.3 + np.array([0.0, 0.0, 1.7]), dbs_lvl, [0.0, 0.0, 1.0], 0.22, 3.4, "lamp_post", tag_bs, BOTH, NEAR, (16, 128))
double_panel(pbs - fbs_lvl * 4.2 - dbs_lvl * 0.3 + np.array([0.0, 0.0, 3.1]), dbs_lvl, [0.0, 0.0, 1.0], 1.2, 0.90, "board_city", ("bus_stop_lit",), GLOW, ALWAYS, (128, 128), style=STYLE_BUS_STOP)
panel(pbs + dbs_lvl * 1.28 + np.array([0.0, 0.0, 2.42]), fbs_lvl, [0.0, 0.0, 1.0], 5.6, 0.62, "screen_white", ("bus_stop_lit",), BOTH | GLOW, ALWAYS, (128, 32), style=STYLE_BUS_STOP)
panel(pbs - fbs_lvl * 3.18 + dbs_lvl * 0.35 + np.array([0.0, 0.0, 2.55]), dbs_lvl, [0.0, 0.0, 1.0], 2.2, 0.55, "screen_white", ("bus_stop_lit",), BOTH | GLOW, ALWAYS, (128, 32), style=STYLE_BUS_STOP)
w.lamp(pbs + dbs_lvl * 0.1 + np.array([0.0, 0.0, 2.65]), (255, 218, 115), 0.90, 0, 20.0, 0.0, ("bus_stop_lit",), style=STYLE_BUS_STOP)
w.thing("lights", signal_st, BUS_STOP_S, x=7.6, name="bus_stop_light", p=(STYLE_BUS_STOP, 0))
w.thing("lights", signal_st, BUS_STOP_S, x=7.6, name="last_bus_gone", p=(STYLE_BUS_GONE, 2))

# --- Post-Duel Bram Raised Bonnet (revealed by r_city.c once Bram is beaten!) ---
pbr, fbr, ubr, dbr = signal_st.frame(48.0, 4.6)
fbr_lvl = unit(fbr * [1.0, 1.0, 0.0])
dbr_lvl = np.cross(fbr_lvl, [0.0, 0.0, 1.0])
# Bonnet hinges at front of windshield (+0.7 m) and lifts 40 deg up over the nose (+2.1 m).
bonnet_up = unit(fbr_lvl * 0.72 + np.array([0.0, 0.0, 0.69]))
w.group = "bram_bonnet"
panel(pbr + fbr_lvl * 1.18 + np.array([0.0, 0.0, 1.32]), dbr_lvl, bonnet_up, 1.62, 1.48, "block_f", flags=BOTH, uv=(64, 64))
panel(pbr + fbr_lvl * 1.68 + dbr_lvl * 0.62 + np.array([0.0, 0.0, 1.12]), dbr_lvl, [0.0, 0.0, 1.0], 0.08, 0.72, "pillar", flags=BOTH, uv=(16, 64))
w.lamp(pbr + fbr_lvl * 1.35 + np.array([0.0, 0.0, 1.05]), (255, 232, 165), 0.26, 0, 8.0, 0.0)
w.group = None
w.thing("gate", signal_st, 48.0, x=4.6, name="bram_bonnet", p=(0, 0, 100, 1))

# --- Answering Thing #2: Six-Storey House switching on floor by floor ---
house_s = 246.0
ph, fh, uh, dh = signal_st.frame(house_s, -9.2)
fh_lvl = unit(fh * [1, 1, 0])
dh_lvl = np.cross(fh_lvl, [0, 0, 1])
for fl in range(6):
    z_fl = 10.0 + fl * 3.4 + 1.7
    tag_fl = ("ans_house", fl)
    panel(np.array([ph[0], ph[1], z_fl]) - dh_lvl * 0.2, fh_lvl, [0, 0, 1], 22.0, 3.4, "windows",
          tag_fl, WINDOWS, ALWAYS, (256, 128), style=STYLE_FLOOR_0 + fl)
    w.lamp(np.array([ph[0], ph[1], z_fl]) + dh_lvl * 1.4, (255, 205, 115), 0.35, 0, 14.0, 0.0, tag_fl, style=STYLE_FLOOR_0 + fl)
    w.thing("lights", signal_st, house_s, -9.0, name=f"house_fl_{fl}", p=(STYLE_FLOOR_0 + fl, 2))
sky_block(ph[0] - dh_lvl[0] * 8.0, ph[1] - dh_lvl[1] * 8.0, 9.0, 14.0, 22.0, 22.0, tex="block_d", lit=False, tag=("ans_house_back",))
w.thing("lights", signal_st, house_s, -9.0, name="house_fl_trigger", p=(STYLE_FLOOR_0, 1))

# --- Answering Thing #3: Two Dead Neon Signs ---
for idx, (s_sn, side_sn, tex_sn, col_sn, st_sn) in enumerate([
    (195.0, 1, "sign_l", (55, 240, 120), STYLE_SIGN_1),
    (515.0, -1, "sign_i", (255, 185, 50), STYLE_SIGN_2),
]):
    ps, fs, us, ds = signal_st.frame(s_sn, side_sn * 8.0)
    tag_s = (f"dead_sign_{idx}",)
    double_panel(ps + us * 8.5, ds, us, 5.5, 10.0, tex_sn, tag_s, CLEAR | GLOW, ALWAYS, style=st_sn)
    w.lamp(ps + us * 8.5 - fs * 0.6, col_sn, 0.55, LAMP_ANSWERS, 22.0, 0.0, tag_s, style=st_sn)
    w.thing("lights", signal_st, s_sn, side_sn * 8.0, name=f"neon_sign_{idx}", p=(st_sn, 1))

# --- Answering Thing #4: Night Bar ---
bar_s = 440.0
pb, fb, ub, db = signal_st.frame(bar_s, 8.8)
tag_bar = ("night_bar",)
panel(pb + db * 3.8 + ub * 2.2, -fb, ub, 10.0, 4.4, "shop_d", tag_bar, GLOW, NEAR, (128, 128), style=STYLE_BAR_INSIDE)
w.lamp(pb + db * 2.0 + ub * 2.6, (255, 130, 80), 0.45, 0, 14.0, 0.0, tag_bar, style=STYLE_BAR_INSIDE)
double_panel(pb + db * 0.4 + ub * 6.5, -fb, ub, 9.0, 4.5, "sign_a", tag_bar, CLEAR | GLOW, NEAR)
w.group = "bar_door"
panel(pb + ub * 2.0, -fb, ub, 9.0, 4.0, "shutter_shop", flags=BOTH)
w.group = None
w.thing("gate", signal_st, bar_s, 8.8, name="bar_door", p=(0, 1, 400, 5))
w.thing("lights", signal_st, bar_s, 8.8, name="bar_glow", p=(STYLE_BAR_INSIDE, 1))

# --- Downtown Boulevards ---
city_row(west_ave, -1, 70, 210, kinds=("a", "d"), heights=(5, 7, 9), depth=14, gap=6.0, shops=True, signs=None, seed=20, off=2.8)
city_row(west_ave, 1, 70, 320, kinds=("b", "e", "f"), heights=(6, 8, 10), depth=15, gap=6.0, shops=True, signs=None, seed=21, off=2.8)
city_row(east_ave, -1, 100, 310, kinds=("c", "d", "f"), heights=(6, 8, 10), depth=15, gap=6.0, shops=True, signs=None, seed=22, off=2.8)
centre_lamps(west_ave, every=45.0, colours=((255, 175, 110),), reach=10.2, power=44.0, bake_every=2)
centre_lamps(east_ave, every=45.0, colours=((115, 225, 200),), reach=10.2, power=44.0, bake_every=2)
centre_lamps(south_w, every=45.0, colours=((255, 160, 195),), reach=10.2, power=42.0, bake_every=2)
centre_lamps(south_e, every=45.0, colours=((130, 190, 255),), reach=10.2, power=42.0, bake_every=2)
centre_lamps(north_w, every=45.0, colours=((255, 195, 105),), reach=10.2, power=42.0, bake_every=2)
centre_lamps(north_e, every=45.0, colours=((165, 165, 255),), reach=10.2, power=42.0, bake_every=2)


# ============================================================================
# 14. THE RING THROUGH THE CITY: GATE BUILDING, TWIN GLASS WALLS, BILLBOARDS,
#     8 GANTRIES & 92 SKYLINE TOWERS ON THE SEA OF LIGHTS
# ============================================================================
# --- Set-Piece A: Gate Tower Building — Ring passes THROUGH a hole 8 storeys up! ---
gt_tag = ("ring_gate_tower",)
sky_block(-210.0, 683.6, 9.0, 60.0, 15.2, 26.0, tex="block_f", lit=True, tag=gt_tag)
sky_block(-210.0, 716.4, 9.0, 60.0, 15.2, 26.0, tex="block_f", lit=True, tag=gt_tag)
sky_block(-210.0, 700.0, 35.0, 60.0, 48.0, 61.0, tex="block_f", lit=True, tag=gt_tag)
panel((-210.0, 700.0, 34.85), (1.0, 0.0, 0.0), (0.0, -1.0, 0.0), 60.0, 18.0, "under_deck", gt_tag, BOTH, ALWAYS, (256, 128))
for gx in (-179.5, -240.5):
    for ly in (691.5, 696.5, 703.5, 708.5):
        w.lamp((gx, ly, 34.6), (145, 225, 255), 0.42, LAMP_ROW, 14.0, 0.0, gt_tag)
    for lz in (26.5, 30.5):
        w.lamp((gx, 691.4, lz), (255, 195, 110), 0.36, 0, 12.0, 0.0, gt_tag)
        w.lamp((gx, 708.6, lz), (255, 195, 110), 0.36, 0, 12.0, 0.0, gt_tag)
for gx in (-225.0, -195.0):
    w.lamp((gx, 700.0, 34.4), (255, 210, 130), 0.45, LAMP_ROW, 14.0, 0.0, gt_tag)

# --- Set-Piece B: Twin Walls of Glass (West Ring & East Ring) ---
sky_block(-647.5, 260.0, 9.0, 26.0, 118.0, 79.0, tex="block_f", lit=True, tag=("ring_glass_w",))
sky_block(-592.5, 260.0, 9.0, 26.0, 118.0, 74.0, tex="block_c", lit=True, tag=("ring_glass_w",))
for gy in (210.0, 245.0, 280.0, 315.0):
    w.lamp((-634.0, gy, 29.0), (80, 215, 255), 0.40, LAMP_ROW, 12.0, 0.0, ("ring_glass_w",))
    w.lamp((-606.0, gy, 29.0), (80, 215, 255), 0.40, LAMP_ROW, 12.0, 0.0, ("ring_glass_w",))

sky_block(592.5, 152.0, 9.0, 26.0, 58.0, 68.0, tex="block_c", lit=True, tag=("ring_glass_e",))
sky_block(658.0, 152.0, 9.0, 26.0, 58.0, 76.0, tex="block_f", lit=True, tag=("ring_glass_e",))
for gy in (130.0, 152.0, 174.0):
    w.lamp((606.0, gy, 29.0), (110, 230, 255), 0.38, LAMP_ROW, 12.0, 0.0, ("ring_glass_e",))
    w.lamp((644.5, gy, 29.0), (110, 230, 255), 0.38, LAMP_ROW, 12.0, 0.0, ("ring_glass_e",))

# --- Set-Piece C: Large Blue Motorway Sign Gantries 150..200 m before every Ring exit & route out ---
RING_GANTRIES = [
    (near_xy(ring, 125, 700), "board_city", None, False),
    (near_xy(ring, -355, 700), "board_ring", None, False),
    (near_xy(ring, -620, 440), "board_ring", None, False),
    # 175 m before Ramp_SW (left exit down to City & Coast)
    (near_xy(ring, -620, 45) - 175, "board_coast", "left", False),
    (near_xy(ring, -120, -300), "board_viaduct", None, False),
    # South Ring early notice toward Harbour & Flats on the East Ring
    (near_xy(ring, 360, -300), "board_harbour", "right", False),
    # 175 m before Flats_Way (right exit) & 165 m before Great_Bridge / Harbour (right exit)
    (near_xy(ring, 620, -15) - 175, "board_flats", "right", False),
    (near_xy(ring, 620, 195) - 165, "board_harbour", "right", False),
    # Clockwise (back=True) warning before Great_Bridge / Harbour (clear north of Ramp_SE merge)
    (near_xy(ring, 620, 195) + 245, "board_harbour", "left", True),
    # Clockwise (back=True) 170 m warning before Ramp_SW -> City / Coast (turns right going north)
    (near_xy(ring, -620, 45) + 170, "board_coast", "right", True),
    (near_xy(ring, 560, 565), "board_city", None, False),
]
for gs, gboard, garrow, gback in RING_GANTRIES:
    if garrow and (gboard + "_" + garrow) in ("board_city_left", "board_coast_left", "board_flats_right", "board_harbour_right"):
        gantry(w, ring, gs, gboard + "_" + garrow, wide=17, high=5, back=gback)
    elif garrow:
        gantry(w, ring, gs, gboard, wide=13, high=5, arrow=garrow, back=gback)
    else:
        gantry(w, ring, gs, gboard, back=gback)
gantry(w, approach, near_xy(approach, 220, -475), "board_city")
gantry(w, approach, 1740.0, "board_coast", wide=13, high=4.5, back=True)
gantry(w, pass_spur, 50.0, "board_pass")
board(w, approach, 920.0, 1, "board_coast", back=True)
# Downtown route boards (150..180 m ahead of turns out to Pass, Harbour, and Coast).
gantry(w, signal_st, near_xy(signal_st, 55, 555) - 122, "board_pass_left", wide=13, high=4)
gantry(w, signal_st, 175.0, "board_coast", wide=13, high=4.5, back=True)
gantry(w, south_e, 355.0, "board_coast_left", wide=11, high=4.0)
gantry(w, south_w, 340.0, "board_coast", wide=9.5, high=4.0, arrow="right")
gantry(w, east_ave, 125.0, "board_harbour_right", wide=13, high=4.5)
gantry(w, north_w, near_xy(north_w, -210, 650) + 114, "board_pass_right", wide=15, high=5, back=True)
lh_pass_sign = near_xy(lantern_hill, -180, 1290) - 128
gantry(w, lantern_hill, lh_pass_sign, "board_pass_left", wide=7.8, high=3.2, bottom=4.8)

# --- Set-Piece D: Eye-Level Rooftop Billboards along the Ring ---
RING_BILLBOARDS = [
    (near_xy(ring, -45, 700), 1, "billboard_a", (255, 115, 185)),
    (near_xy(ring, -485, 650), 1, "billboard_b", (95, 220, 255)),
    (near_xy(ring, -620, 150), 1, "billboard_c", (255, 195, 85)),
    (near_xy(ring, -520, -255), 1, "billboard_d", (110, 240, 180)),
    (near_xy(ring, -230, -300), -1, "billboard_a", (255, 125, 175)),
    (near_xy(ring, 220, -300), -1, "billboard_b", (95, 215, 255)),
    (near_xy(ring, 620, 310), -1, "billboard_c", (255, 195, 85)),
    (near_xy(ring, 465, 665), 1, "billboard_d", (140, 200, 255)),
]
for bs, bside, btex, bcol in RING_BILLBOARDS:
    rooftop_billboard(ring, bs, bside, btex, off=10.5, col=bcol)

# --- FILM 2: Eleven storeys high on a dark tower flank, seen from West Ring, Park Tower & Wing_Jump! ---
sky_block(-484.0, 95.0, 9.0, 32.0, 32.0, 44.0, tex="block_d", lit=False, tag=("film2_tower",))
f2_r = unit([-1.0, -1.0, 0.0])
f2_n = unit([-1.0, 1.0, 0.0])
f2_c = np.array([-500.5, 111.5, 32.0])
panel(f2_c, f2_r, (0, 0, 1), 22.0, 12.375, "screen_white", ("film2_tower",), BOTH, ALWAYS)
w.group = "film_2"
panel(f2_c + f2_n * 0.25, f2_r, (0, 0, 1), 22.0, 12.375, "screen_white", flags=FILM | BOTH, uv=(128, 72))
w.group = None
w.thing("film", place=tuple(f2_c + f2_n * 0.5), name="film_2", p=(2, 340))
w.lamp(f2_c + f2_n * 2.0, (220, 235, 255), 0.35, 0, 20.0, 0.0, ("film2_tower",))

# --- Road-Clearance Validator for All Standalone Skyline Towers ---
_road_pts = []
_road_half = []
for _r in w.roads:
    _s = np.linspace(0.0, _r.length, max(int(_r.length / 5.0), 4))
    _p = _r.line.at(_s)[0][:, :2]
    _hl, _hr = _r.halves(_s)
    _road_pts.append(_p)
    _road_half.append(np.maximum(_hl, _hr))
_road_pts = np.vstack(_road_pts)
_road_half = np.concatenate(_road_half)


def _tower_clear(cx, cy, sx, sy, margin=4.8):
    """True when a box centred at (cx, cy) clears every road edge by at least margin metres."""
    dx = np.maximum(np.abs(_road_pts[:, 0] - cx) - sx / 2.0, 0.0)
    dy = np.maximum(np.abs(_road_pts[:, 1] - cy) - sy / 2.0, 0.0)
    dist = np.hypot(dx, dy) - _road_half
    return bool(dist.min() >= margin)


# Central Landmark Beacon Spire (118 m tall, blinking red beacon visible across the whole city!)
sky_block(-150.0, 290.0, 9.0, 44.0, 44.0, 110.0, tex="block_f", lit=True, tag=("beacon_tower",))
w.lamp((-150.0, 290.0, 121.0), (255, 45, 55), 1.4, LAMP_BLINKS, 28.0, 0.0, ("beacon_tower",))

# 92 Skyline Towers: close slim slabs hugging BOTH sides of every Ring segment (6..15 m off edge!),
# thick central skyline core (up to 116 m), and outer sea-of-lights districts out to the horizon!
SKYLINE_TOWERS = [
    # --- RING NORTH CANYON (slim 18-22 m slabs clearing both Ring y=700 & North_W/E y=650!) ---
    (-105, 725, 36, 20, 74, "block_a", True),
    (-105, 675, 36, 18, 64, "block_c", True),
    (-25, 725, 32, 20, 58, "block_e", True),
    (145, 726, 36, 20, 72, "block_b", True),
    (155, 675, 34, 18, 60, "block_f", True),
    (295, 728, 36, 20, 82, "block_a", True),
    (385, 728, 36, 20, 68, "block_d", False),
    (-305, 728, 36, 20, 86, "block_b", True),
    (-390, 728, 34, 20, 70, "block_e", True),
    (-485, 718, 34, 28, 76, "block_c", True),
    # --- RING WEST CANYON (both sides of West Ring + tall occluders right beside Ring.4 90!) ---
    (-654, 520, 26, 42, 84, "block_a", True),
    (-575, 525, 22, 36, 72, "block_e", True),
    (-654, 415, 26, 38, 68, "block_d", False),
    (-654, 145, 26, 36, 78, "block_b", True),
    (-654, 40, 26, 40, 90, "block_f", True),
    (-654, -75, 26, 38, 74, "block_c", True),
    (-578, -95, 22, 34, 66, "block_a", True),
    (-654, -185, 28, 36, 70, "block_e", True),
    (-565, -245, 24, 26, 62, "block_b", False),
    (-515, -335, 36, 22, 66, "block_f", True),
    # --- RING SOUTH CANYON (tall inner towers y=-274 + slim outer canyon towers y=-322!) ---
    (-420, -274, 34, 20, 72, "block_c", True),
    (-330, -274, 36, 20, 86, "block_f", True),
    (-245, -274, 34, 20, 68, "block_b", True),
    (-155, -274, 34, 20, 76, "block_a", True),
    (-75, -274, 32, 20, 80, "block_e", True),
    (75, -274, 32, 20, 74, "block_b", True),
    (160, -274, 34, 20, 88, "block_f", True),
    (255, -274, 34, 20, 70, "block_c", True),
    (345, -274, 36, 20, 82, "block_d", False),
    (435, -274, 34, 20, 78, "block_a", True),
    # Slim outer-side towers flanking South Ring (blocks Ring.4 90 cross-city view while leaving River windows!)
    (-355, -322, 32, 16, 56, "block_e", True),
    (-155, -322, 30, 16, 62, "block_a", True),
    (175, -322, 32, 16, 58, "block_c", True),
    (365, -322, 32, 16, 64, "block_f", True),
    # --- RING EAST CANYON (flanking Flats_Way, Great_Bridge & Ramp_SE) ---
    (656, -155, 26, 38, 76, "block_e", True),
    (568, -145, 24, 34, 66, "block_b", True),
    (568, -15, 24, 34, 82, "block_f", True),
    (568, 200, 26, 38, 90, "block_a", True),
    (668, 270, 26, 32, 74, "block_c", True),
    (656, 455, 26, 38, 86, "block_b", True),
    (568, 465, 24, 34, 70, "block_d", False),
    (618, 580, 30, 34, 78, "block_e", True),
    (515, 680, 30, 26, 68, "block_a", True),
    # --- CENTRAL DOWNTOWN CORE (tallest towers 60..116 m, thickest toward the middle!) ---
    (-135, -155, 42, 42, 86, "block_f", True),
    (125, -155, 42, 42, 92, "block_a", True),
    (-105, -45, 42, 40, 82, "block_c", True),
    (110, -45, 42, 40, 96, "block_e", True),
    (-210, 45, 44, 44, 90, "block_a", True),
    (-225, -105, 42, 42, 66, "block_b", False),
    (-165, 495, 44, 42, 98, "block_c", True),
    (-265, 315, 42, 40, 76, "block_d", True),
    (205, 45, 44, 44, 106, "block_e", True),
    (215, -105, 42, 40, 64, "block_c", False),
    (225, 325, 46, 44, 116, "block_f", True),
    (210, 510, 44, 42, 86, "block_b", True),
    (-190, 130, 38, 36, 74, "block_e", False),
    (185, 130, 38, 38, 94, "block_f", True),
    (-265, 555, 42, 38, 70, "block_d", False),
    (185, -35, 38, 36, 80, "block_b", True),
    (-275, 120, 40, 38, 68, "block_a", True),
    (275, 125, 40, 38, 78, "block_c", True),
    (-270, 480, 38, 34, 84, "block_f", True),
    (275, 480, 38, 34, 72, "block_e", True),
    (-165, -40, 38, 36, 76, "block_c", True),
    (185, 265, 38, 38, 100, "block_a", True),
    (-195, 365, 40, 38, 88, "block_b", True),
    (270, -110, 38, 38, 60, "block_d", True),
    (-475, 425, 34, 36, 62, "block_b", True),
    (495, 425, 34, 34, 66, "block_c", True),
    # --- SOUTH-BANK & VALLEY FOREGROUND TOWERS (seen straight DOWN right out of the Coast Tunnel!) ---
    (-440, -540, 38, 36, 44, "block_a", True),
    (-355, -530, 36, 34, 52, "block_f", True),
    (-265, -535, 36, 34, 38, "block_c", True),
    (-175, -540, 34, 32, 46, "block_e", True),
    (-40, -530, 34, 30, 36, "block_b", True),
    (55, -535, 34, 32, 42, "block_d", True),
    (155, -545, 36, 32, 48, "block_a", True),
    (255, -555, 36, 32, 38, "block_f", True),
    (360, -555, 36, 32, 44, "block_c", True),
    (-485, -625, 42, 38, 42, "block_b", True),
    (-350, -645, 40, 36, 34, "block_e", True),
    (45, -660, 42, 38, 46, "block_f", True),
    (175, -665, 42, 38, 40, "block_a", True),
    (330, -670, 42, 38, 48, "block_c", True),
    # --- OUTER METROPOLITAN DISTRICTS (on city_below out to the horizon!) ---
    (-820, 120, 54, 64, 64, "block_a", True),
    (-820, 340, 58, 68, 76, "block_f", True),
    (-810, 560, 56, 60, 56, "block_c", False),
    (-840, -120, 54, 58, 50, "block_b", True),
    (-1060, 260, 66, 72, 54, "block_e", True),
    (-1080, 620, 64, 64, 46, "block_d", True),
    (-1040, -60, 62, 58, 40, "block_a", False),
    (-1340, 420, 74, 74, 48, "block_c", True),
    (-1320, 100, 68, 68, 36, "block_b", True),
    (830, 530, 58, 62, 68, "block_e", True),
    (860, 760, 58, 58, 54, "block_a", True),
    (850, -180, 56, 58, 50, "block_b", True),
    (1120, 640, 68, 68, 56, "block_f", True),
    (1160, 920, 66, 66, 44, "block_c", False),
    (1380, 540, 72, 72, 42, "block_d", True),
    (-540, 1160, 58, 58, 46, "block_d", False),
    (-760, 1060, 62, 62, 52, "block_a", True),
    (-980, 1260, 68, 68, 40, "block_b", True),
    (520, 1060, 60, 60, 58, "block_f", True),
    (740, 1140, 62, 62, 48, "block_e", True),
    (960, 1320, 68, 68, 38, "block_c", True),
    (-480, 1520, 64, 64, 44, "block_b", True),
    (440, 1480, 64, 64, 50, "block_a", True),
    (120, 1620, 68, 64, 40, "block_e", False),
    (-860, -580, 56, 56, 38, "block_c", True),
    (-1120, -440, 62, 62, 34, "block_d", True),
    (920, -560, 58, 58, 38, "block_a", True),
    (1180, -420, 64, 64, 32, "block_b", False),
]
_placed_towers = 0
for cx, cy, sx, sy, h, tex, lit in SKYLINE_TOWERS:
    if _tower_clear(cx, cy, sx, sy, margin=4.5):
        sky_block(cx, cy, 9.0, sx, sy, h, tex=tex, lit=lit)
        _placed_towers += 1


# ============================================================================
# 15. THE RIVER: CLOSER OPPOSITE BANK + STREAKS, 7 BOATS, 4 ARCHED BRIDGES
# ============================================================================
parapet(river_bank, -1, height=2.2, tex="wall_low", step=16.0)
city_lamps(river_bank, side=-1, every=40.0, colour=(95, 195, 235), reach=10.0, power=42.0, bake_every=3)

# North stone quay retaining wall backing River_Bank up to downtown z = 9.2 m (clear of Approach & River_Bank curves).
for qa, qb in ((-296.0, -18.0), (18.0, 308.0)):
    qmid = 0.5 * (qa + qb)
    qlen = qb - qa
    panel((qmid, -335.0, 5.6), (1.0, 0.0, 0.0), (0.0, 0.0, 1.0), qlen, 7.6,
          "quay", ("river_quay_n", 0 if qa < 0 else 1), 0, ALWAYS, (128 * round(qlen / 8.0), 128))

# --- Opposite (South) Bank of the River: y = -458 (prominent right across the water!),
#     stepping smoothly south to y = -552 behind River_Skirt's concrete island (-105..+175)
#     and Approach's east descent so ZERO houses ever float over any road! ---
_rng_riv = np.random.default_rng(77)
for idx_oh, hx in enumerate(np.arange(-420.0, 430.0, 18.0)):
    if -175.0 < hx < 195.0:
        hy_bank = -548.0   # cleanly behind River_Skirt island (-488)
    elif 195.0 <= hx < 380.0:
        hy_bank = -520.0   # cleanly behind Approach ramp (-478)
    else:
        hy_bank = -452.0   # close opposite waterfront right across the river!
    hd = 12.0
    hy = hy_bank - hd / 2.0
    hz = 4.2
    floors = int(_rng_riv.choice((3, 4, 4, 5)))
    hh = floors * 3.0
    hw = 17.6
    tag_oh = ("opp_bank", idx_oh // 3)
    # Stone quay plinth & roof on NEAR to keep River_Bank.0 & Pass_Spur poor lists lean!
    panel((hx, hy_bank, 2.1), (-1.0, 0.0, 0.0), (0.0, 0.0, 1.0), hw + 0.4, 4.4,
          "quay", tag_oh, 0, NEAR, (128 * 2, 80))
    # Lit waterfront facade facing north across the river stays ALWAYS so the bank shines from afar!
    panel((hx, hy_bank, hz + hh / 2.0), (-1.0, 0.0, 0.0), (0.0, 0.0, 1.0), hw, hh,
          "windows", tag_oh, WINDOWS, ALWAYS, (128 * 4, 128 * floors))
    panel((hx, hy, hz + hh), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), hw, hd,
          "roof_tile", tag_oh, 0, NEAR, (128 * 2, 128))
    # Bright warm golden window/quay lamps cast shimmering vertical mirror streaks across the WET river!
    col_oh = (255, 200, 110) if idx_oh % 2 == 0 else (255, 165, 85)
    w.lamp((hx, hy_bank + 1.5, 2.2), col_oh, 0.58, 0, 12.0, 0.0, tag_oh)
    w.lamp((hx, hy_bank + 1.5, hz + 3.5 + (idx_oh % 2) * 3.0), col_oh, 0.46, 0, 12.0, 0.0, tag_oh)

# --- 7 River Boats / Barges right in view off River_Bank (y = -368..-406, clear of River_Skirt!) ---
RIVER_BOATS = [
    (-340.0, -372.0, 8.0, (255, 205, 105), (255, 65, 55)),
    (-255.0, -394.0, -6.0, (255, 190, 95), (65, 240, 110)),
    (-140.0, -370.0, 10.0, (255, 215, 120), (255, 65, 55)),
    (40.0, -388.0, -5.0, (255, 200, 105), (65, 240, 110)),
    (125.0, -408.0, -10.0, (255, 195, 100), (65, 240, 110)),
    (295.0, -370.0, 5.0, (255, 210, 115), (255, 65, 55)),
    (415.0, -398.0, -4.0, (255, 190, 95), (255, 65, 55)),
]
for idx_b, (bx, by, byaw, c_cab, c_nav) in enumerate(RIVER_BOATS):
    ba = np.radians(byaw)
    bf = (np.cos(ba), np.sin(ba), 0.0)
    tag_b = ("river_boat", idx_b // 2)
    box(w, (bx, by, 0.8), (16.0, 4.8, 1.6), bf, ("concrete", "wood_deck"), tag_b, ALWAYS, bottom=False)
    box(w, (bx - bf[0] * 3.0, by - bf[1] * 3.0, 2.6), (6.0, 3.6, 2.2), bf,
        ("windows", "concrete"), tag_b, ALWAYS, flags=WINDOWS, bottom=False)
    w.lamp((bx - bf[0] * 3.0, by - bf[1] * 3.0, 4.8), c_cab, 0.52, 0, 12.0, 0.0, tag_b)
    w.lamp((bx + bf[0] * 7.0, by + bf[1] * 7.0, 2.4), c_nav, 0.36, 0, 10.0, 0.0, tag_b)


# --- 4 Multi-Span Arched River Bridges with Real Vaulted Arches & Glowing Golden Lamp in Each! ---
def river_arch_bridge(bx, deck_z=10.6, deck_w=11.0, deck_tex="concrete", make_deck=True,
                      piers_y=(-333.0, -357.0, -412.0, -462.0)):
    """Build a 3-span vaulted arch bridge over River_Bank (y=-345) and the river (-345..-460)."""
    tag_br = ("river_arch", int(bx))
    for py in piers_y:
        box(w, (bx, py, deck_z / 2.0 - 0.5), (deck_w * 0.94, 3.2, deck_z + 1.0),
            (1.0, 0.0, 0.0), "pillar", tag_br, ALWAYS, bottom=False)
    if make_deck:
        y_mid = 0.5 * (piers_y[0] + piers_y[-1])
        y_span = abs(piers_y[0] - piers_y[-1]) + 5.0
        box(w, (bx, y_mid, deck_z + 0.5), (deck_w, y_span, 1.3),
            (1.0, 0.0, 0.0), deck_tex, tag_br, ALWAYS)
    for y0, y1 in zip(piers_y[:-1], piers_y[1:]):
        ym = (y0 + y1) / 2.0
        span = abs(y1 - y0)
        q_len = min(span * 0.28, 11.0)
        z_spring = max(deck_z - 4.0, 4.8)
        z_crown = deck_z - 0.35
        for sgn, y_end in ((1.0, y0), (-1.0, y1)):
            p0 = np.array([bx, y_end - sgn * 1.6, z_spring])
            p1 = np.array([bx, y_end - sgn * (1.6 + q_len), z_crown])
            mid = (p0 + p1) / 2.0
            tangent = unit(p1 - p0)
            seg_len = float(np.linalg.norm(p1 - p0))
            panel(mid, (1.0, 0.0, 0.0), tangent, deck_w * 0.94, seg_len, "under_deck", tag_br, BOTH, ALWAYS, (128, 96))
        # Prominent glowing golden arch lantern clearly visible under every span!
        w.lamp((bx, ym, z_crown - 1.15), (255, 195, 78), 0.62, 0, 14.0, 0.0, tag_br)


river_arch_bridge(-265.0, deck_z=10.6, deck_w=10.5, deck_tex="concrete", make_deck=True)
river_arch_bridge(0.0, deck_z=7.9, deck_w=12.4, deck_tex="concrete", make_deck=False, piers_y=(-333.0, -357.0, -408.0, -445.0))
river_arch_bridge(105.0, deck_z=15.0, deck_w=9.5, deck_tex="wall_low", make_deck=True)
river_arch_bridge(255.0, deck_z=10.8, deck_w=11.0, deck_tex="steel_deck", make_deck=True, piers_y=(-333.0, -372.0, -418.0, -462.0))


# ============================================================================
# 16. LANTERN HILL: WALL-TO-WALL VILLAGE, LANTERNS AT EYE HEIGHT EVERY 12 m,
#     WASHING LINES, STEPPED ALLEYS & HILLTOP FOUNTAIN SQUARE
# ============================================================================
lh_old_s = near_xy(lantern_hill, -320, 860)
lh_pass_s = near_xy(lantern_hill, -180, 1290)
lh_sn_s = near_xy(lantern_hill, 290, 960)
st2_s = near_xy(lantern_hill, 140, 1180)
_rng_lh = np.random.default_rng(91)

# Pre-compute which slots have houses so we omit unseen internal party walls between touching neighbours!
lh_stations = list(np.arange(44.0, lantern_hill.length - 44.0, 15.0))
step_alley_slots = {6, 14, 24, 34, 52, 64}
lh_has = {}
for idx_lh, s_lh in enumerate(lh_stations):
    skip_j = (abs(s_lh - lh_old_s) < 34.0 or abs(s_lh - lh_pass_s) < 34.0 or
              abs(s_lh - lh_sn_s) < 34.0 or abs(s_lh - st2_s) < 36.0)
    in_sq = abs(s_lh - LH_SQ_S) < 48.0
    for side_k in (-1, 1):
        if skip_j or (in_sq and side_k == 1) or (side_k == -1 and idx_lh in step_alley_slots):
            lh_has[(idx_lh, side_k)] = False
        else:
            p_c, f_c, _, _ = lantern_hill.frame(s_lh)
            f_c = unit(f_c * [1.0, 1.0, 0.0])
            d_c = np.cross(f_c, [0.0, 0.0, 1.0])
            lw_c, rw_c = lantern_hill.halves(np.array([s_lh]))
            vg_c = float((lw_c if side_k < 0 else rw_c)[0])
            fp_c = p_c + d_c * (side_k * (vg_c + 1.1))
            in_c = side_k * d_c
            pts_c = [fp_c + f_c * (ak * 7.6) + in_c * (dk * 9.5) + np.array([0.0, 0.0, zh])
                     for ak in (-1.0, 0.0, 1.0) for dk in (0.0, 0.5, 1.0) for zh in (1.2, 2.4)]
            # Reject any village house that intrudes onto any connecting road or Lantern_Hill's own hairpin!
            lh_has[(idx_lh, side_k)] = not _hits_other_road(None, pts_c, margin_xy=0.45, z_lo=0.3, z_hi=2.85)

for idx_lh, s_lh in enumerate(lh_stations):
    p, f, u, d = lantern_hill.frame(s_lh)
    f_lvl = unit(f * [1.0, 1.0, 0.0])
    d_lvl = np.cross(f_lvl, [0.0, 0.0, 1.0])
    tag_lh = ("lh_vil", idx_lh // 4)
    left_w, right_w = lantern_hill.halves(np.array([s_lh]))
    for side_k in (-1, 1):
        # Stepped pedestrian alleys on the outer hillside side between wall-to-wall houses!
        if side_k == -1 and idx_lh in step_alley_slots and not (
            abs(s_lh - lh_old_s) < 34.0 or abs(s_lh - lh_pass_s) < 34.0 or abs(s_lh - lh_sn_s) < 34.0 or abs(s_lh - st2_s) < 36.0
        ):
            verge = float(left_w[0])
            ap = p - d_lvl * (verge + 1.0)
            for st_i in range(4):
                sp = ap - d_lvl * (st_i * 1.8 + 0.9) + np.array([0.0, 0.0, st_i * 0.65 + 0.3])
                panel(sp, f_lvl, [0, 0, 1], 4.0, 0.65, "cobbles", tag_lh, BOTH, NEAR, (128, 32))
            w.lamp(ap - d_lvl * 7.5 + np.array([0.0, 0.0, 4.2]), (255, 175, 75), 0.34, 0, 10.0, 0.0, tag_lh)
            continue
        if not lh_has[(idx_lh, side_k)]:
            continue
        verge = float((left_w if side_k < 0 else right_w)[0])
        hw = 15.0
        hd = 9.5
        floors = int(_rng_lh.choice((2, 2, 3, 3, 4)))
        hh = floors * 3.0
        base = -2.2
        front_p = p + d_lvl * (side_k * (verge + 0.9))
        along, into = -side_k * f_lvl, side_k * d_lvl
        mid = front_p + into * (hd / 2.0)
        # Independent U/V offsets + alternating dark shuttered ground storeys break up window repetition!
        u_off = float(_rng_lh.choice((0.0, 48.0, 96.0, 144.0, 192.0))) + (64.0 if side_k > 0 else 0.0)
        v_off = float(_rng_lh.choice((0.0, 64.0, 128.0)))
        has_shutter = ((idx_lh + (1 if side_k > 0 else 0)) % 2 == 0) and floors >= 3
        up_lo = 3.4 if has_shutter else base
        u_span = 128.0 * 3.0
        v_span = (hh - up_lo) * 128.0 / 3.0
        fp_up = front_p + np.array([0.0, 0.0, (hh + up_lo) / 2.0])
        x_h, z_h = along * (hw / 2.0), np.array([0.0, 0.0, (hh - up_lo) / 2.0])
        w.face([fp_up - x_h - z_h, fp_up - x_h + z_h, fp_up + x_h + z_h, fp_up + x_h - z_h],
               [(u_off, v_off + v_span), (u_off, v_off), (u_off + u_span, v_off), (u_off + u_span, v_off + v_span)],
               "windows", WINDOWS, ALWAYS, tag_lh)
        if has_shutter:
            stex_lh = str(_rng_lh.choice(("shutter_shop", "shutter_shop", "shop_a", "shop_c")))
            panel(front_p + np.array([0.0, 0.0, (3.4 + base) / 2.0]), along, [0, 0, 1], hw, 3.4 - base,
                  stex_lh, tag_lh, 0, ALWAYS, (128 * 2, 128))
        panel(mid + np.array([0.0, 0.0, hh]), along, into, hw, hd, "roof_tile", tag_lh, 0, ALWAYS, (128 * 2, 128))
        if not lh_has.get((idx_lh - 1, side_k), False):
            panel(mid - f_lvl * (hw / 2.0) + np.array([0.0, 0.0, (hh + base) / 2.0]), -side_k * into, [0, 0, 1], hd, hh - base,
                  "wall_white", tag_lh, 0, ALWAYS, (128 * 2, (hh - base) * 128 / 3.0))
        if not lh_has.get((idx_lh + 1, side_k), False):
            panel(mid + f_lvl * (hw / 2.0) + np.array([0.0, 0.0, (hh + base) / 2.0]), side_k * into, [0, 0, 1], hd, hh - base,
                  "wall_white", tag_lh, 0, ALWAYS, (128 * 2, (hh - base) * 128 / 3.0))

# --- Glowing Lanterns across Lantern Hill lane EVERY 12 m (at eye-catching z=4.3 m!) + Washing Lines! ---
for idx_l, s_l in enumerate(np.arange(36.0, lantern_hill.length - 36.0, 12.0)):
    if abs(s_l - LH_SQ_S) < 44.0 or abs(s_l - st2_s) < 28.0:
        continue
    p, f, u, d = lantern_hill.frame(s_l)
    tag_ll = ("lh_lan", idx_l // 4)
    col_l = ((255, 168, 58), (255, 115, 68), (255, 205, 95))[idx_l % 3]
    # reach=4.6 m at z=4.25 m lights the cobbles below without touching house walls 4.9 m away!
    w.lamp(p + u * 4.25, col_l, 0.46, LAMP_ROW, 4.6, 32.0 if idx_l % 4 == 0 else 0.0, tag_ll)
    # Dark slim overhead cord holding the lantern across the narrow cobbled street.
    panel(p + u * 4.68, d, u, 9.6, 0.08, "pillar", tag_ll, BOTH, NEAR, (128, 16))
    # Cat's cradle of crisscrossing washing lines overhead every 24 m!
    if idx_l % 2 == 0 and abs(s_l - lh_pass_sign) > 34:
        tilt_a = unit(d * 0.90 + f * 0.44)
        tilt_b = unit(d * 0.90 - f * 0.44)
        panel(p + u * 5.65, tilt_a, u, 9.8, 0.65, "awning", tag_ll, BOTH, NEAR, (128, 48))
        panel(p + u * 6.50, tilt_b, u, 9.8, 0.52, "wall_white", tag_ll, BOTH, NEAR, (128, 40))

# --- Hilltop Fountain Square at the Crest of Lantern Hill (open view back over the whole city!) ---
parapet(lantern_hill, 1, LH_SQ_S - 46.0, LH_SQ_S + 46.0, height=0.78, tex="wall_low")
fp, ff, fu, fd = lantern_hill.frame(LH_SQ_S, 24.8)
tag_fnt = ("lh_fountain",)
box(w, fp - fu * 0.4, (11.5, 11.5, 0.8), ff, ("wall_low", "concrete"), tag_fnt, ALWAYS, bottom=False)
box(w, fp + fu * 0.5, (8.4, 8.4, 1.0), ff, ("wall_low", "concrete"), tag_fnt, ALWAYS, bottom=False)
panel(fp + fu * 1.04, fd, ff, 7.2, 7.2, "river", tag_fnt, WET, ALWAYS, (64, 64))
box(w, fp + fu * 2.1, (1.8, 1.8, 2.4), ff, "concrete", tag_fnt, ALWAYS, bottom=False)
panel(fp + fu * 3.6, fd, fu, 4.4, 2.4, "foam", tag_fnt, BOTH | CLEAR | GLOW, ALWAYS, (128, 128))
panel(fp + fu * 3.6, ff, fu, 4.4, 2.4, "foam", tag_fnt, BOTH | CLEAR | GLOW, ALWAYS, (128, 128))
w.lamp(fp + fu * 4.0, (125, 225, 255), 0.56, 0, 14.0, 0.0, tag_fnt)
for sk in (-1, 1):
    w.lamp(fp + ff * (sk * 14.0) + fu * 4.5, (255, 190, 95), 0.44, 0, 12.0, 0.0, tag_fnt)

city_lamps(signal_north, side=1, every=48.0, colour=(255, 175, 78), reach=9.8, power=40.0, bake_every=3)
city_lamps(pass_spur, side=1, every=48.0, colour=(180, 215, 255), reach=9.8, power=40.0, bake_every=3)
# Approach warning lamps along both sides of Pass_Spur leading up to pass_gate (150 m).
for s_ps in np.arange(14.0, 146.0, 22.0):
    for sk_ps in (-1, 1):
        w.lamp(pass_spur.place(s_ps, sk_ps * 4.5, 1.8), (255, 72, 42), 0.55, LAMP_BLINKS, 10.0, 0.0, ("ps_warn", int(s_ps // 80)))


# ============================================================================
# 17. THREE PETROL STATIONS (ONE DARK!), EXIT GATES, PICKS & PEOPLE
# ============================================================================
station(w, signal_st, near_xy(signal_st, 55, 708), number=1, side=1, dark=False, style=129, name="station_1")
w.thing("figure", signal_st, near_xy(signal_st, 55, 708) + 3.0, x=9.2, yaw=180, name="attendant")

station(w, lantern_hill, st2_s, number=2, side=1, dark=False, style=130, name="station_2")

st3_s = near_xy(river_bank, -310, -345)
station(w, river_bank, st3_s, number=3, side=-1, dark=True, style=131, name="station_3")

concrete_gate(great_bridge, 360.0, "bridge_gate", tex="barrier_concrete", bright_closed=True)
concrete_gate(flats_way, 340.0, "flats_gate", tex="barrier_concrete", bright_closed=True)
concrete_gate(pass_spur, 150.0, "pass_gate", tex="barrier_board", bright_closed=True)

w.thing("start", approach, 45.0, name="from_coast", p=(1,))
w.thing("start", great_bridge, great_bridge.length - 60.0, yaw=180, name="from_harbour", p=(2,))
w.thing("start", flats_way, flats_way.length - 60.0, yaw=180, name="from_flats", p=(3,))
w.thing("start", pass_spur, pass_spur.length - 60.0, yaw=180, name="from_pass", p=(4,))

w.thing("area", great_bridge, great_bridge.length - 80.0, name="open_bridge", target="bridge_gate", p=(3000, 1500, 1))
w.thing("area", flats_way, flats_way.length - 80.0, name="open_flats", target="flats_gate", p=(3000, 1500, 1))
w.thing("area", pass_spur, pass_spur.length - 80.0, name="open_pass", target="pass_gate", p=(3000, 1500, 1))

w.thing("exit", approach, 12.0, name="to_coast", p=(0, 1))
w.thing("exit", great_bridge, great_bridge.length - 12.0, name="to_harbour", p=(2, 1))
w.thing("exit", flats_way, flats_way.length - 12.0, name="to_flats", p=(3, 3))
w.thing("exit", pass_spur, pass_spur.length - 12.0, name="to_pass", p=(4, 2))

w.thing("title", approach, TUNNEL_END + 25.0, p=(1,))
w.thing("traffic", signal_st, 220.0, p=(0, 0, 0, 0, 0, 10))
w.thing("rival", signal_st, 48.0, x=4.6, name="bram", p=(2, 0, 22))

# All 7 City Finds (exact world.md table).
w.thing("pick", ring, near_xy(ring, 560, 560), x=-3.5, name="tape_city_neon", p=(0, 4))
w.thing("pick", market, market.length * 0.52, x=4.8, name="tape_underpass", p=(0, 5))
w.thing("pick", steel_tower, steel_tower.length * 0.55, x=0.0, name="lamp_1", p=(1, 1))
w.thing("pick", ring_under, ring_under.length * 0.50, x=0.0, name="valve_2", p=(2, 2))
w.thing("pick", river_skirt, (SKIRT_ISL_0 + SKIRT_ISL_1) * 0.5, x=0.0, name="paint_2", p=(3, 2))
w.thing("pick", wing_jump, wing_jump.length - 35.0, x=0.0, name="paint_3", p=(3, 3))
w.thing("pick", old_street, OLD_SOLID_END + 14.0, x=0.0, name="postcard_2", p=(4, 2))

# Kit on the moped: standing in the widened panoramic overlook gazing down over the sea of lights!
w.thing("figure", approach, 470.0, x=-6.8, yaw=135, name="moped.city", p=(0, 0, 2))

w.thing("figure", signal_st, 310.0, x=-7.8, yaw=90, name="phone_box")
w.thing("figure", market, 260.0, x=-6.2, yaw=0, name="crate")
w.thing("figure", river_bank, 320.0, x=-4.8, yaw=0, name="oil_drum")
w.thing("figure", lantern_hill, 380.0, x=4.6, yaw=90, name="sign_post")
double_board(west_ave, 295.0, -1, "paint_closed_3", wide=4.0, high=2.3, bottom=0.4, off=1.0)
double_board(east_ave, 250.0, -1, "paint_closed_4", wide=4.0, high=2.3, bottom=0.4, off=1.0)
double_board(lantern_hill, 220.0, 1, "paint_hello", wide=4.0, high=2.3, bottom=0.4, off=1.0)


# ============================================================================
# 18. SEA OF LIGHTS (city_below AT z = 9), HILLSIDE TERRAIN & WET RIVER
# ============================================================================
for r_flat in (signal_st, west_ave, east_ave, south_w, south_e, north_w, north_e, park_in, market, tram_tunnel):
    r_flat.free.append((0.0, r_flat.length, "downtown"))

# Inner city floor in shining city_below (1 repeat = 256 m), using lean 128 m tiles now that
# seeing.h keeps 240 poor slots — cuts city_below chunk count 4x at Ring.1, River_Bank & Pass_Spur!
_cb_k = 128.0 / 256.0
for gx in range(-640, 640, 128):
    for gy in range(-768, 768, 128):
        cx, cy = gx + 64.0, gy + 64.0
        # Skip the river channel (-552..-332) cleanly.
        if -544 <= cy <= -336:
            continue
        # Skip Market (y=200) and Tram Tunnel (y=420) portal ramps.
        if (150 < cy < 250 or 370 < cy < 470) and (180 < abs(cx) < 400):
            continue
        # Along Ring_under (y = -336..-256, x = -512..+512), replace coarse city_below with a real
        # street & paved plazas seen from above so upside-down Ring_under shows crisp asphalt, zebra
        # crossings, lamp pools, parked cars and lit kiosks instead of giant city_below pixels!
        if gy == -384 and -512 <= gx < 512:
            continue
        z_cb = 9.2 if gy >= -384 else 9.0
        x0_cb, x1_cb = float(gx), float(gx + 128)
        # Keep city_below clear of River_Bank.0 (x=-390.5) and River_Bank.2 (x=+390.5) ramps down to the river.
        if gy == -256 and gx == -512:
            x1_cb = -399.0
        elif gy == -256 and gx == 384:
            x0_cb = 399.0
        y0 = max(float(gy), -336.0) if (-384 <= gy < -256) else float(gy)
        y1 = min(float(gy + 128), -544.0) if (-640 <= gy < -512) else float(gy + 128)
        if y1 <= y0 or x1_cb <= x0_cb:
            continue
        lay_cb = ALWAYS if cy < -128.0 else NEAR
        c = [(x0_cb, y0, z_cb), (x0_cb, y1, z_cb), (x1_cb, y1, z_cb), (x1_cb, y0, z_cb)]
        uv = [(x * _cb_k, -y * _cb_k) for x, y, _ in c]
        w.face(c, uv, "city_below", GLOW, lay_cb, ("cbelow_in", gx // 128, gy // 128))

# Real street & paved squares directly beneath Ring_under (y = -336..-256, x = -512..+512, z = 9.2):
# large 64 m tiles WITHOUT ROAD flag so mkroad never tessellates them (keeps Ring.5 lean!), with
# wet asphalt lane lines, zebra crossings, plazas, lamp pools, lit kiosks and parked cars overhead!
for gx in range(-512, 512, 64):
    tag_us = ("under_st", gx // 64)
    x0, x1 = float(gx), float(gx + 64)
    z0 = 9.2
    # Central wet 3-lane avenue right beneath Ring_under (y = -309..-291, wet_far shows crisp lane lines).
    w.face([(x0, -309.0, z0), (x0, -291.0, z0), (x1, -291.0, z0), (x1, -309.0, z0)],
           [(0, 0), (128, 0), (128, 128 * 4), (0, 128 * 4)], "wet_far", WET, ALWAYS, tag_us)
    # Paved concrete / cobbled plazas flanking both sides of the boulevard (leaving a clean slot at x=-12..+12 for Approach!).
    sq_tex = "cobbles" if (gx // 128) % 2 == 0 else "concrete"
    sx0 = x0 if gx != 0 else 12.0
    sx1 = x1 if gx != -64 else -12.0
    w.face([(sx0, -336.0, z0), (sx0, -309.0, z0), (sx1, -309.0, z0), (sx1, -336.0, z0)],
           [(0, 0), (0, 128 * 3), (128 * 6, 128 * 3), (128 * 6, 0)], sq_tex, 0, ALWAYS, tag_us)
    w.face([(x0, -291.0, z0), (x0, -256.0, z0), (x1, -256.0, z0), (x1, -291.0, z0)],
           [(0, 0), (0, 128 * 4), (128 * 6, 128 * 4), (128 * 6, 0)], sq_tex, 0, ALWAYS, tag_us)
    # Crisp zebra crossing across the boulevard once per 128 m block.
    if (gx // 64) % 2 == 0:
        zx = x0 + 60.0
        w.face([(zx - 3.2, -309.0, z0 + 0.04), (zx - 3.2, -291.0, z0 + 0.04),
                (zx + 3.2, -291.0, z0 + 0.04), (zx + 3.2, -309.0, z0 + 0.04)],
               [(0, 0), (128, 0), (128, 128), (0, 128)], "road_marks_crossing", CLEAR | GLOW, NEAR, tag_us)
    # Warm golden street-lamp pools baked right on the tile corners & glowing kerb globes along the boulevard!
    w.lamp((x0, -309.0, z0 + 2.6), (255, 192, 92), 0.46, 0, 14.0, 0.0, tag_us)
    w.lamp((x0 + 32.0, -291.0, z0 + 2.6), (255, 192, 92), 0.46, 0, 14.0, 0.0, tag_us)
    w.lamp((x0, -300.0, z0 + 6.5), (255, 188, 95), 0.0, 0, 26.0, 96.0, tag_us, glow=False)
# Three warm lit street kiosks on the plazas & five parked cars along the plaza kerbs (clear of Ring_under!).
for kx, ky, ktex in ((-265.0, -280.0, "shop_a"), (-115.0, -320.0, "shop_c"), (225.0, -280.0, "shop_b")):
    ktag = ("under_kiosk", int(kx))
    box(w, (kx, ky, 9.2 + 1.4), (7.5, 4.4, 2.8), (1.0, 0.0, 0.0), (ktex, "block_roof"), ktag, NEAR, flags=WINDOWS | GLOW, bottom=False)
    w.lamp((kx, ky + (2.8 if ky < -300 else -2.8), 11.4), (255, 200, 105), 0.48, 0, 14.0, 0.0, ktag)
for px, py, ptex in ((-320.0, -284.0, "paint_closed_2"), (-180.0, -316.0, "wall_white"),
                     (140.0, -284.0, "sign_b"), (310.0, -316.0, "awning"), (395.0, -284.0, "wall_white")):
    ptag = ("under_car", int(px))
    box(w, (px, py, 9.2 + 0.72), (4.4, 1.9, 1.44), (1.0, 0.0, 0.0), (ptex, ptex), ptag, NEAR, bottom=False)
    w.lamp((px - 2.3, py, 9.2 + 0.75), (255, 45, 35), 0.24, 0, 6.0, 0.0, ptag)
    w.lamp((px + 2.3, py, 9.2 + 0.75), (255, 240, 200), 0.24, 0, 8.0, 0.0, ptag)

# Outer sea of lights: huge 512 m landmark tiles (FAR only, outside roads so fits() keeps them unsplit!)
for gx in range(-2176, 2176, 512):
    for gy in range(-768, 2304, 512):
        if -640 <= gx < 640 and -768 <= gy < 1280:
            continue
        if gx >= 640 and -768 <= gy < 512:
            continue
        c = [(gx, gy, 9.0), (gx, gy + 512.0, 9.0), (gx + 512.0, gy + 512.0, 9.0), (gx + 512.0, gy, 9.0)]
        uv = [(x * _cb_k, -y * _cb_k) for x, y, _ in c]
        w.face(c, uv, "city_below", GLOW, FAR, ("cbelow_out", gx // 512, gy // 512))

# Sculpted terrain ONLY on the Coast Tunnel mountain cliff (y < -795, x < -40) and Lantern Hill (y > 720)!
land = Land(w, ground, near=2.5, far=36.0)


def paint(x, y, z, steep):
    if z < 0.5:
        return "sand"
    if steep > 0.28:
        return "rock_wet"
    if y > 700:
        return "concrete"
    return "rock"


land.lay(paint, reach=12.0, cell=36.0, mid_reach=48.0, far_cell=96.0, far_reach=200.0,
         skip=lambda x, y, z: z < -1.2 or (-795 <= y <= 720) or (y < -795 and x > -40) or (y > 1580) or (abs(x) > 740 and y > -795))

# River & Harbour water with WET flag (128 m tiles so River_Bank stays well under 2800 corners!).
_riv_k = 128.0 / 16.0
for rx in range(-768, 640, 128):
    for ry in (-560.0, -448.0):
        h_r = 112.0 if ry < -500 else 116.0
        c = [(rx, ry, 0.0), (rx, ry + h_r, 0.0), (rx + 128.0, ry + h_r, 0.0), (rx + 128.0, ry, 0.0)]
        w.face(c, [(0, 0), (0, -h_r * _riv_k), (128.0 * _riv_k, -h_r * _riv_k), (128.0 * _riv_k, 0)],
               "river", WET, NEAR if -512 <= rx < 512 else ALWAYS, ("river_wet", rx // 128, int(ry > -500)))
for rx in range(640, 2176, 512):
    for ry in (-560.0, 0.0):
        h_r = 560.0 if ry < 0 else 512.0
        c = [(rx, ry, 0.0), (rx, ry + h_r, 0.0), (rx + 512.0, ry + h_r, 0.0), (rx + 512.0, ry, 0.0)]
        w.face(c, [(0, 0), (0, -h_r * _riv_k), (512.0 * _riv_k, -h_r * _riv_k), (512.0 * _riv_k, 0)],
               "river", WET, FAR, ("bay_wet", rx // 512, int(ry >= 0)))


from kit.stretch import stretch
stretch(w, 3, (ring, 124, None), (ring, 0, 110))
stretch(w, 4, (approach, 162, None), (signal_st, 0, None), (signal_north, 0, None),
        (lantern_hill, near_xy(lantern_hill, 290, 980), 142))
w.write("build/city.raw")
