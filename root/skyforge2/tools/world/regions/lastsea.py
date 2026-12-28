"""THE LAST SEA (region 4): a black weed forest running across the whole width of the
land, anchored in the west by the inhabited Grey Wall and in the east by the half-buried
Green Hall. All surveyed river passages (W2, W4, W5) remain clear of obstructions.
"""
from stamps import *
from ways import WAYS

BOUNDS = (0, 5020, 8192, 6040)
FEATHER = 64

AMBER = 0x6BF
FIGURES = dict(re.findall(r'#define FIG_(\w+) (\d+)', (GAME / 'figures.h').read_text()))

# Coordinates shared with r_lastsea.c for interactive features.
HALL_CENTER = (7060, 5520)
HALL_FLOOR = 316.0
PLUME_AT = (6020, 5560)
WEB_CENTER = (5050, 5560)
CORK_AT = (4280, 5510)
BRIDGE_AT = (4340, 5340)

# Gas bladder cushions placed along the forest floor and outside landmarks.
BLADDERS = [
    (3350, 5580), (3440, 5380), (3840, 5660), (4140, 5560),
    (4410, 5620), (4820, 5440), (5210, 5610), (5420, 5410),
    (5840, 5520), (5960, 5630), (6120, 5480), (6360, 5580),
    (6620, 5520), (6790, 5460), (6810, 5590), (7480, 5540),
]

def way_distance(w):
    """Distance in metres from each cell to the nearest surveyed river valley segment."""
    near = np.full(w.height.shape, 1e6, 'f')
    a, b, c, d = w.bounds
    for branches in WAYS:
        for route in branches:
            for p0, p1 in zip(route, route[1:]):
                if max(p0[1], p1[1]) < b - 200 or min(p0[1], p1[1]) > d + 200:
                    continue
                x0, y0 = p0[0], p0[1]
                x1, y1 = p1[0], p1[1]
                du, dv = x1 - x0, y1 - y0
                l2 = du * du + dv * dv
                if l2 <= 0:
                    continue
                t = np.clip(((w.x - x0) * du + (w.y - y0) * dv) / l2, 0, 1)
                dist = np.hypot(w.x - x0 - t * du, w.y - y0 - t * dv)
                np.minimum(near, dist, out=near)
    return near


def timber_ledge(width=36, depth=18):
    """A small dark timber balcony projecting from a bored hole in the Grey Wall."""
    p = Picture(width, depth)
    p.rect(0, 0, width - 2, depth - 2, 2.0, 2, WALL_PLANKS, 1)
    p.ink((np.abs(p.y) > depth / 2 - 3) & ((p.x % 6) < 2), 4.5, 1, WALL_PLANKS, 1)
    return p


def forest(w, clear):
    """Deepen the black weed ropes and leaves while framing the open river corridors."""
    # Preserve the Grey Wall footprint, all surveyed river channels, and the Green Hall site.
    wall_p, wall_d, _ = pathfield(w, [(500, 5900), (3300, 5450)], 260)
    wall_clear = np.ones(w.height.shape, 'f')
    wa, wb, wc, wd = (v // CELL for v in wall_p.bounds)
    a0, b0 = w.bounds[0] // CELL, w.bounds[1] // CELL
    wall_clear[wb - b0:wd - b0, wa - a0:wc - a0] = smooth(130, 210, wall_d)

    hall_clear = smooth(170, 260, np.hypot((w.x - HALL_CENTER[0]) * 0.65, w.y - HALL_CENTER[1]))
    plume_clear = smooth(60, 120, w.distance(*PLUME_AT))
    bridge_clear = smooth(75, 130, w.distance(*BRIDGE_AT))
    web_clear = smooth(55, 110, w.distance(*WEB_CENTER))
    cork_clear = smooth(50, 95, w.distance(*CORK_AT))
    mask = clear * wall_clear * hall_clear * plume_clear * bridge_clear * web_clear * cork_clear

    # Sweeping dark weed ropes running east-west along the wrack line (20..60 m high).
    spine = 5535 + 115 * noise(w, 820, 410) + 42 * noise(w, 210, 411)
    band = smooth(320, 95, np.abs(w.y - spine))
    ropes = np.maximum(0, 1 - np.abs(np.sin((w.y - spine) / 36 + 1.4 * noise(w, 160, 412)))) ** 2.2
    leaves = np.maximum(0, fractal(w, 120, 3, 413) + 0.28)
    lift = mask * band * (26 * ropes + 22 * leaves * ropes)
    w.height += lift
    w.paint((lift > 5.5) & (mask > 0.45), WEED)
    w.paint((lift > 9.0) & (noise(w, 95, 414) > 0.36) & (mask > 0.5), WEED_GREEN)

    # Frame the open gaps (W5a, W2a, W2b) with prominent dark flanking banks visible from 300 m.
    for gx, gy in [(3435, 5520), (3665, 5500), (4460, 5560), (4700, 5540), (5440, 5530), (5780, 5510)]:
        p = w.around(gx, gy, 110)
        m = p.bump(gx, gy, 95) * smooth(42, 85, way_distance(p))
        p.height += 34 * m
        p.paint(m > 0.25, WEED)

    # Two weed-choked side gullies between the open ways: dry channels plugged by dense weed.
    for cx in (4180, 5260):
        channel(w, [(cx, 5860), (cx + 20, 5560), (cx - 10, 5240)], 324, 294, width=22, bank=26, cut_only=True)
        dam(w, [(cx - 32, 5560), (cx + 52, 5560)], 332, width=48, crest=0.45, material=WEED)

    # Fallen driftwood trunks scattered across the mid-forest for Race 2 slalom and landmarks.
    # Placed strictly outside all surveyed river corridors (W2, W4, W5).
    trunks = [
        ((3370, 5340), (3465, 5420), 40, 420),
        ((4060, 5570), (4200, 5670), 46, 421),
        ((4060, 5360), (4210, 5470), 44, 422),
        ((4380, 5620), (4470, 5730), 44, 423),
        ((4770, 5390), (4930, 5480), 50, 424),
        ((5220, 5430), (5390, 5510), 46, 425),
        ((5820, 5600), (5970, 5690), 48, 426),
        ((6220, 5440), (6390, 5550), 52, 427),
        ((6540, 5640), (6710, 5580), 46, 428),
        ((7420, 5470), (7620, 5580), 54, 429),
    ]
    for a, b, diam, seed in trunks:
        base_z = min(w.z(*a), w.z(*b)) - diam * 0.25
        trunk(w, a, b, diameter=diam, seed=seed, base=base_z)

    # Rounded dark-green weed cushions beneath every interactive gas bladder.
    for bx, by in BLADDERS:
        p = w.around(bx, by, 26)
        m = p.bump(bx, by, 22)
        p.height += 5.5 * m
        p.paint(m > 0.25, WEED_GREEN)


def grey_wall(w):
    """Carve bored ledges into the Grey Wall, build Village 4 in its hollows, and lift its wind."""
    # Broaden the central knot hollow at (2096, 5644) into a habitable amphitheatre bowl.
    cx, cy = 2096, 5644
    p = w.around(cx, cy, 85)
    r = p.distance(cx, cy)
    p.height[:] = mix(p.height, 476.0, smooth(54, 28, r))
    p.paint(r < 42, WOOD)
    p.paint(r < 24, ROAD)

    # Carve terraced bored-hole ledges along the dramatic south flank of the trunk.
    ledges = [
        (1940, 5588, 30, 468.0),
        (2020, 5575, 28, 456.0),
        (2205, 5552, 32, 462.0),
        (2290, 5538, 28, 448.0),
        (2375, 5525, 26, 434.0),
        (2145, 5540, 26, 412.0),
        (1995, 5558, 24, 404.0),
        (2255, 5520, 24, 398.0),
    ]
    for lx, ly, lr, lz in ledges:
        q = w.around(lx, ly, lr + 18)
        m = smooth(lr + 14, lr - 4, q.distance(lx, ly))
        q.height[:] = mix(q.height, lz, m)
        q.paint(m > 0.35, WOOD)

    # Sheltered timber-and-sand terrace at the south foot of the wall, well north of W4b.
    plateau(w, 2120, 5415, 54, 326.0, 26)
    w.paint(w.distance(2120, 5415) < 52, DAMP)
    w.paint(w.distance(2120, 5415) < 28, ROAD)

    # Houses tucked into the knot bowl, the south flank ledges, and the lower terrace.
    wall_houses = [
        (2082, 5652, 4, 1, 2), (2112, 5646, 6, 1, 2), (2096, 5628, 3, 0, 0),
        (1940, 5588, 4, 1, 2), (2020, 5575, 6, 1, 2), (2205, 5552, 4, 2, 2),
        (2290, 5538, 3, 1, 2), (2375, 5525, 6, 1, 2), (2145, 5540, 4, 1, 2),
        (1995, 5558, 3, 0, 2), (2255, 5520, 4, 1, 2),
        (2095, 5422, 4, 2, 0), (2135, 5424, 6, 2, 0), (2115, 5398, 3, 1, 2),
        (2154, 5402, 4, 1, 2), (2074, 5406, 6, 1, 0),
    ]
    for hx, hy, kind, size, turn in wall_houses:
        put(w, house(kind, size), hx, hy, turn)

    # Projecting timber balconies and three luminous tiers of burrow lamps along the south wall.
    for bx, by in [(1940, 5576), (2205, 5540), (2290, 5526)]:
        put(w, timber_ledge(30, 14), bx, by, 0)

    for tier_off, lamp_sz in [(56, 420), (82, 480), (108, 520)]:
        for i in range(11):
            frac = 0.34 + i * 0.036
            tx = 500 + (3300 - 500) * frac
            ty = 5900 + (5450 - 5900) * frac - tier_off
            w.thing(THING_LAMP, round(tx), round(ty), AMBER, lamp_sz, z=9)

    # Rope suspension bridges spanning the central knot hollow and connecting south ledges.
    bridge_fig = int(FIGURES['BRIDGE'])
    for bx, by, bz, byaw, bscale in [
        (2096, 5638, 488, -10, 145),
        (2072, 5556, 442, -14, 165),
        (2248, 5544, 456, -12, 130),
        (2115, 5466, 366, 80, 145),
    ]:
        w.thing(THING_FIGURE, bx, by, bridge_fig, bscale, 0, 0, 0,
                z=bz, yaw=byaw, flags=THING_ABSOLUTE)

    # Two windmills perched on the windy crest above the village.
    for mx, my in [(2036, 5666), (2338, 5608)]:
        plateau(w, mx, my, 18, w.z(mx, my), 10)
        put(w, mill(), mx, my)

    # Village 4 registration and its crest flag.
    w.thing(THING_VILLAGE, 2120, 5560, 4, 260, -1, name='THE GREY WALL')
    w.thing(THING_FLAG, 2110, 5642, 12, 4, name='THE GREY WALL', yaw=-10)

    # Village 4's laid picture (Picture 2: the large sitting figure and the small one) on the
    # clear pale sand apron south of the wall, north of W4b.
    f = w.around(2160, 5310, 118)
    fr = f.distance(2160, 5310) + 14 * noise(f, 70, 431)
    f.height[:] = mix(f.height, 304.0, smooth(110, 78, fr))
    f.paint(fr < 96, DAMP)

    # Picture 22 (two figures from behind, hand in hand, long shadows) tucked in the shadow of
    # the western Grey Wall so low sun and midday light reveal it differently.
    g = w.around(1180, 5440, 118)
    gr = g.distance(1180, 5440) + 14 * noise(g, 70, 432)
    g.height[:] = mix(g.height, 314.0, smooth(110, 78, gr))
    g.paint(gr < 96, DAMP)

    # Strong ridge updraft columns hugging the entire south face of the Grey Wall so soaring
    # up and over the 230 m trunk works at every hour of the day.
    for i in range(6):
        frac = 0.14 + i * 0.15
        ux = round(500 + (3300 - 500) * frac)
        uy = round(5900 + (5450 - 5900) * frac - 120)
        w.thing(THING_COLUMN, ux, uy, 125, 145, 340, 0x3F)


def landmarks(w):
    """Build the Cork, the wooden slab bridge, the Web pilings, the White Plume, and finds."""
    # 1. The Cork: as large as a house, with a pitted crown and two lanterns at its foot.
    cx, cy = CORK_AT
    plateau(w, cx, cy, 48, 316.0, 28)
    w.paint(w.distance(cx, cy) < 46, DAMP)
    round_block(w, cx, cy, 16, 42, WOOD)
    put(w, mill(), cx, cy)
    w.thing(THING_LAMP, cx - 24, cy - 12, AMBER, 280, z=5)
    w.thing(THING_LAMP, cx + 24, cy + 10, AMBER, 280, z=5)

    # Clear low dark-weed flats around each hopper crowd so their warning and leap are in view.
    for hx, hy in [(4180, 5610), (5260, 5580), (6260, 5560), (6640, 5640)]:
        q = w.around(hx, hy, 56)
        m = smooth(54, 32, q.distance(hx, hy))
        q.height[:] = mix(q.height, 316.0, m)
        q.paint(m > 0.35, WEED)

    # 2. The Wooden Slab Bridge: a snapped timber plank spanning a deep weed cleft.
    bx, by = BRIDGE_AT
    p = w.around(bx, by, 85)
    u, v = local(p, bx, by, 0)
    # Deep N-S cleft beneath the bridge, leaving solid banks east and west.
    cleft = smooth(28, 10, np.abs(u)) * smooth(74, 46, np.abs(v))
    p.height[:] = mix(p.height, 294.0, cleft)
    p.paint(cleft > 0.3, WEED)
    # Level bridge abutments and footpath approaches east and west.
    for side in (-1, 1):
        ab = smooth(32, 16, np.hypot(u - side * 56, v))
        p.height[:] = mix(p.height, 316.0, ab)
        p.paint(ab > 0.4, ROAD)
    # The wooden slab itself: rounded west end, snapped jagged east end, 104 x 24 m.
    west_cap = np.hypot(u + 40, v) < 12
    deck = (u >= -40) & (u <= 48 + 3.5 * np.sin(v * 0.7)) & (np.abs(v) < 12)
    slab = west_cap | deck
    p.height[slab] = 317.0
    p.paint(slab, WOOD)
    put(w, house(4, 0), bx - 64, by + 18, 0)
    put(w, house(6, 0), bx + 64, by - 18, 2)
    w.thing(THING_LAMP, bx - 54, by, AMBER, 240, z=5)
    w.thing(THING_LAMP, bx + 54, by, AMBER, 240, z=5)

    # 3. The Web: a shadowed canyon between two tall timber pilings; r_lastsea.c hangs the net.
    wx, wy = WEB_CENTER
    q = w.around(wx, wy, 100)
    u, v = local(q, wx, wy, 0)
    n_web = 10 * noise(q, 52, 435)
    pass_mask = smooth(54, 28, np.abs(v) + n_web) * smooth(84, 42, np.abs(u) + n_web)
    q.height[:] = mix(q.height, 314.0, pass_mask)
    q.paint(pass_mask > 0.38, DAMP)
    # Tall flanking weed walls framing the narrow approach into the Web.
    for side in (-1, 1):
        flank = smooth(46, 14, np.hypot(u * 0.85, v - side * 66) + n_web * 0.6)
        q.height[:] = np.maximum(q.height, 314.0 + 44.0 * flank)
        q.paint(flank > 0.25, WEED)
    for py in (wy - 46, wy + 46):
        round_block(w, wx, py, 5, 56, WOOD)
        w.thing(THING_LAMP, wx, py, AMBER, 220, z=56)

    # 4. The White Plume: stark white landmark rising out of a dark weed clearing; Ribbon 2 at top.
    px, py = PLUME_AT
    plateau(w, px, py, 44, 316.0, 26)
    w.paint(w.distance(px, py) < 52, WEED)

    # 5. Picture 18 (eleven hills crossed out by waves): huge 195 m pale basin south of the east
    # wrack, best recognized from 250-350 m up after climbing off a bladder or the White Plume.
    h = w.around(6440, 5280, 142)
    r = h.distance(6440, 5280) + 14 * noise(h, 76, 436)
    h.height[:] = mix(h.height, 307.0, smooth(130, 96, r))
    h.paint(r < 114, DAMP)
    # Low black weed rim framing the pale picture bowl.
    rim = smooth(138, 118, r) * smooth(98, 112, r)
    h.height[:] += 12.0 * rim
    h.paint(rim > 0.3, WEED)

    # 6. Low-sun shallow relief (1.3 m deep, no paint contrast): invisible at noon, sharp in
    # morning and evening light across the smooth southern sand apron.
    s = w.around(6020, 5210, 165)
    sr = s.distance(6020, 5210)
    s.height[:] = mix(s.height, 306.0, smooth(160, 126, sr))
    s.paint(sr < 138, SAND)
    ang = np.arctan2(s.y - 5210, s.x - 6020)
    spiral = np.sin(sr / 11.5 - ang * 2.0)
    s.height[:] += 1.35 * spiral * smooth(124, 96, sr) * smooth(10, 28, sr)

    # Midday thermals over broad sun-warmed dark weed beds.
    for tx, ty in [(4080, 5600), (5880, 5600), (6640, 5480)]:
        w.thing(THING_COLUMN, tx, ty, 85, 95, 290, 0x1E)


def green_hall_site(w):
    """Level the floor of the Green Hall, lay its paper sheet and letter, and bank its flanks."""
    hx, hy = HALL_CENTER
    # Organic sandy approach glade from the west so the player glides straight into the mouth.
    app = w.window(6640, 5410, 6950, 5630)
    n_app = 14 * noise(app, 68, 439)
    m_app = smooth(6655, 6810, app.x + n_app) * smooth(74, 34, np.abs(app.y - hy) + n_app * 0.7)
    app.height[:] = mix(app.height, HALL_FLOOR, m_app)
    app.paint(m_app > 0.38, SAND)

    # Level interior floor of the 280 x 75 m vault plus naturally drifted outer flanks.
    p = w.window(hx - 170, hy - 98, hx + 184, hy + 98)
    u, v = local(p, hx, hy, 0)
    # Taper the floor width along the eastern bottle shoulder/neck (u > 92).
    half_w = np.where(u < 92, 37.5, np.where(u < 123, mix(37.5, 14.0, (u - 92) / 31.0), 14.0))
    inside = smooth(146, 134, np.abs(u)) * smooth(half_w + 10, half_w - 1, np.abs(v))
    p.height[:] = mix(p.height, HALL_FLOOR, inside)
    p.paint(inside > 0.25, SAND)

    # Half-bury the north and south sides and the eastern neck under dark weed and blown sand.
    n_flank = 7.0 * noise(p, 48, 441)
    for side in (-1, 1):
        out = side * v - half_w
        bank = smooth(158, 108, np.abs(u - 12)) * smooth(0, 26, out + n_flank * 0.4) * smooth(54, 22, out)
        p.height[:] = np.maximum(p.height, HALL_FLOOR + 24.0 * bank + 3.5 * noise(p, 36, 440 + side))
        p.paint(bank > 0.30, WEED)
        p.paint((bank > 0.14) & (out < 12), SAND)

    east_bank = smooth(122, 150, u + n_flank * 0.6) * smooth(180, 154, u) * smooth(58, 16, np.abs(v))
    p.height[:] = np.maximum(p.height, HALL_FLOOR + 22.0 * east_bank)
    p.paint(east_bank > 0.22, SAND)
    p.paint(east_bank > 0.50, WEED)

    p.paint((abs(u)<123)&(abs(v)<31),ROCK)


def race_and_places(w):
    """Register Race 2 through the trunks and all regional map names."""

    w.place('THE LAST SEA', REGION_LAST_SEA, 4600, 5540, 800, 2)
    w.place('THE GREY WALL', REGION_LAST_SEA, 2060, 5680, 380, 1)
    w.place('THE GREEN HALL', REGION_LAST_SEA, HALL_CENTER[0], HALL_CENTER[1], 260, 1)
    w.place('THE WEB', REGION_LAST_SEA, WEB_CENTER[0], WEB_CENTER[1], 180, 1)
    w.place('THE CORK', REGION_LAST_SEA, CORK_AT[0], CORK_AT[1], 150, 1)
    w.place('THE WHITE PLUME', REGION_LAST_SEA, PLUME_AT[0], PLUME_AT[1], 180, 1)


def build(w):
    """Shape the black forest, Grey Wall village, landmarks, Green Hall floor, and race."""
    clear = smooth(46, 118, way_distance(w))
    forest(w, clear)
    grey_wall(w)
    landmarks(w)
    green_hall_site(w)
    race_and_places(w)
