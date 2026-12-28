"""THE FLATS (region 2): a vast tidal mirror of rippled wet sand, shallow
luminous pools, tall spiral sand coils, a reversing western creek, a stilt
village with rafts beneath its decks, a half-buried larger metal cylinder in
the west, and the Walking Tower on its endless march.

The eastern creek from the Rocks to the sea is kept wide, open and falling.
"""
from stamps import *

BOUNDS = (200, 960, 6200, 3040)
FEATHER = 64
AMBER = 0x6BF
FIGURES = dict(re.findall(r'#define FIG_(\w+) (\d+)', (GAME/'figures.h').read_text()))

# Eastern creek corridor from base.py: never raise, coil, or obstruct this line.
EAST_CREEK = [(5830, 2790), (5510, 2440), (5600, 2100), (5310, 1940), (5250, 1610), (4890, 1100)]
WEST_CREEK = [(1510, 2660), (1310, 2350), (1490, 2100), (1270, 1860), (1380, 1510), (1050, 975)]


def stilt_house(kind=0, size=1):
    """A timber-and-plaster dwelling perched high on four corner stilts above a deck."""
    r = (6, 8, 9, 10)[size]
    p = Picture(2 * r + 8, 2 * r + 8)
    x, y = p.x, p.y
    # Timber boardwalk deck supported on four dark corner pilings.
    p.rect(0, 0, 2 * r + 4, 2 * r + 4, 7, 3, WALL_PLANKS, 2)
    p.ink((abs(x) > r) & (abs(y) > r), 9.5, 1, WALL_PLANKS, 1)
    roof = (LIME, WHITE, RED, JADE, 13, 9)[kind % 6]
    shade = (3, 4, 2, 7, 3, 2)[kind % 6]
    h = 14 + size * 2
    p.rect(0, 0, 2 * r - 2, 2 * r - 2, h, WHITE, WALL_WINDOWS, shade)
    if kind % 2 == 0:
        p.ink((abs(x) < r) & (abs(y) < r), h + 0.55 * (r - abs(x)), roof, WALL_PLANKS, 1)
    else:
        p.rect(0, 0, 2 * r - 1, 2 * r - 1, h + 1.5, roof, WALL_COURSES, shade)
        p.rect(r * 0.3, r * 0.3, r * 0.7, r * 0.7, h + 4.5, WHITE, WALL_WINDOWS, 3)
    # Warm doorway lamp on the boardwalk edge.
    p.rect(0, -r, 4, 2, 10, 6, WALL_SHOPS)
    p.rect(2, -r, 2, 2, 11, LAMP)
    return p


def jetty(length=44):
    """A narrow wooden stilt walkway with tall mooring posts."""
    p = Picture(length, 10)
    p.ink(p.r >= 0, 6.5, 3, WALL_PLANKS, 2)
    p.ink((abs(p.y) > 3) & ((p.x % 10) < 2), 10, 1, WALL_PLANKS, 1)
    return p


def mirror_flats(w):
    """Broad wet mirror bands, delicate low ripples, and shell bars across the plain."""
    p = w.window(240, 1280, 5080, 2940)
    # Fine 1 m ripples that glint under low morning and evening sun.
    rip = 0.75 * ripples(p, 44, 86, 211) + 0.40 * ripples(p, 21, 94, 219)
    band = smooth(1300, 1560, p.y) * smooth(2680, 2240, p.y) * smooth(5050, 4680, p.x)
    p.height += band * rip
    # Wide wet sky-mirror aprons alternating with damp combed flats.
    mirror = (p.height < 213 + 3.5 * noise(p, 240, 223)) & (p.y > 1420) & (p.y < 2460)
    p.paint(mirror, WET)
    # Glittering shell drift ridges along the wash and lagoon rim.
    bar = smooth(110, 18, np.abs(p.y - 1340 - 40 * noise(p, 280, 229)))
    p.paint((bar > 0.58) & (fractal(p, 75, 3, 231) > 0.12), SHELLS)


def mirror_pools(w):
    """Five luminous shallow pools across the Flats so water is always within reach
    for flooding trenches at both low and high tide.
    """
    pools = [
        (2850, 2060, 212.5, 98, 6),   # west-central mirror pool
        (3720, 2080, 211.5, 94, 7),   # central pool along Tower's round
        (3880, 2660, 226.5, 86, 8),   # upper pool below the Wall (stays above stage 3 tide)
        (4780, 2120, 214.0, 92, 9),   # east-central pool (clear of coils and eastern creek)
        (2420, 2560, 229.5, 82, 10),  # western terrace pool near the buried shell
    ]
    for idx, (x, y, level, r, spring_id) in enumerate(pools):
        q = w.around(x, y, r * 1.65)
        d = q.distance(x, y) + 0.14 * r * fractal(q, 76, 3, 240 + idx)
        rim = smooth(r * 1.38, r * 0.96, d)
        bed = level - 4.8 + 6.2 * smooth(r * 0.42, r * 1.02, d)
        q.height[:] = mix(q.height, np.minimum(q.height, bed), rim)
        # Keep a subtle damp sill so each pool holds its water until cut.
        lip = smooth(r * 1.35, r * 1.05, d) * smooth(r * 0.85, r * 1.02, d)
        q.height[:] = np.maximum(q.height, mix(q.height, level + 1.2, lip * 0.85))
        q.paint(d < r * 1.18, WET)
        q.paint((d >= r * 1.02) & (d < r * 1.25) & (noise(q, 32, 250 + idx) > 0.15), SHELLS)
        q.lake(x, y, level)
        # Gentle seep keeps the pool replenished when tapped into a trench.
        w.thing(THING_SPRING, x, y, spring_id, 6, 0)
        w.thing(THING_LAMP, x, y, 0xEC8, 380, z=1)
    w.place('THE MIRROR POOLS', REGION_FLATS, 3720, 2080, 240, 1)


def west_creek_detail(w):
    """Shape the western tidal creek with sandbanks and a gentle morning headwater
    so it runs seaward at morning and reverses inland as the tide rises.
    """
    p, d, t = pathfield(w, WEST_CREEK, 120)
    # Subtle damp levee banks along the winding channel.
    bank = smooth(105, 58, d) * smooth(32, 54, d)
    p.height += 2.2 * bank * (0.6 + 0.4 * noise(p, 90, 261))
    p.paint(d < 46, WET)
    p.paint((d >= 46) & (d < 78), DAMP)
    # Small headwater pool at the north end feeds a morning seaward trickle.
    q = w.around(1510, 2660, 74)
    rd = q.distance(1510, 2660)
    q.height[:] = mix(q.height, 224.0, smooth(70, 32, rd))
    q.lake(1510, 2660, 227.5)
    w.thing(THING_SPRING, 1510, 2660, 11, 4, 0)
    w.place('WEST CREEK', REGION_FLATS, 1340, 2040, 240, 1)


def buried_shell(w):
    """A second, larger, cleaner ribbed metal cylinder lying half-buried in the west.
    Its eastern mouth is choked with loose sand that the player can dig out in stage 3.
    """
    # Place on a gentle western shelf (~235 m) that stays clear through stages 0..4.
    plateau(w, 2060, 2640, 120, 235.0, 56)
    # Larger cleaner cylinder (100 m long, 46 m radius) resting along east-west axis.
    cylinder(w, (1975, 2640), (2082, 2640), 46, METAL, offset=-8)
    # Three subtle raised circumferential ribs on the exposed metal barrel.
    p = w.around(2030, 2640, 82)
    u, v = local(p, 2030, 2640)
    on_cyl = (p.cover == METAL) & (abs(u) < 48)
    rib = np.cos(u * math.pi / 14) > 0.72
    p.height[on_cyl & rib] += 1.4
    # Sand drift half-burying the eastern open mouth (around 2096, 2640) — diggable!
    q = w.around(2102, 2640, 76)
    mound = 11.5 * q.bump(2102, 2640, 56)
    q.height += mound
    q.paint(mound > 0.4, SAND)
    # Dark shallow hollow just inside the lip so the mouth reads from the air.
    w.paint((w.distance(2086, 2640) < 22) & (w.x > 2076), DAMP)
    w.place('THE BURIED SHELL', REGION_FLATS, 2060, 2640, 210, 1)


def big_coils(w):
    """Tall spiral sand coils (40..55 m high) rising out of the mirror plain to give
    wind slopes across the Flats and lift Feather 1 high above the tide.
    """
    # Tall western coil carrying Feather 1 on its wind-carved crest.
    q = w.around(1920, 2080, 185)
    q.height += 36 * q.bump(1920, 2080, 145)
    coil(w, 1920, 2080, 138, 16, 3.2, 16)
    stones(w, 1920, 2080, 170, 22, 271, 10, SHELLS)
    # Tall central-east coil giving a landmark and ridge lift between Village 2 and the creek.
    q = w.around(4380, 2460, 170)
    q.height += 32 * q.bump(4380, 2460, 132)
    coil(w, 4380, 2460, 126, 15, 3.0, 15)
    stones(w, 4380, 2460, 158, 18, 279, 9, SHELLS)
    # Quiet low coil site at (3520, 1920) that erupts in r_flats.c to lift Picture 10.
    coil(w, 3520, 1920, 68, 6, 2.2, 12)


def stilt_village(w):
    """Village 2 (STILT WALK): houses on timber poles over wet sand, boardwalk jetties,
    and moored rafts waiting beneath the decks for the afternoon tide.
    """
    cx, cy = 3190, 2390
    # Flat damp platform (~223 m: dry in morning, gently flooded from stage 4 on).
    plateau(w, cx, cy, 175, 223.0, 54)
    p = w.around(cx, cy, 220)
    u, v = local(p, cx, cy)
    r = p.distance(cx, cy)
    p.paint((r < 175) & (p.water == 0), DAMP)
    # Timber cross-boardwalks meeting at the central well.
    walk = ((abs(u) < 9) & (abs(v) < 138)) | ((abs(v) < 9) & (abs(u) < 148))
    p.paint(walk, WOOD)
    put(w, well(), cx, cy)
    # Four boardwalk jetties reaching out to the moorings.
    for dx, dy, turn in [(0, -82, 1), (0, 82, 1), (-86, 0, 0), (86, 0, 0)]:
        put(w, jetty(46), cx + dx, cy + dy, turn)

    # Ring of twelve stilt houses with decks and corner pilings.
    plots = [
        (-54, -44, 0, 2, 0), (54, -44, 1, 2, 0), (-54, 44, 2, 2, 2), (54, 44, 3, 2, 2),
        (-96, -38, 4, 1, 0), (96, -38, 5, 1, 0), (-96, 38, 0, 1, 2), (96, 38, 1, 1, 2),
        (-36, -92, 2, 1, 0), (36, -92, 3, 1, 0), (-128, -28, 4, 0, 1), (128, 28, 5, 0, 3),
    ]
    for ox, oy, kind, sz, turn in plots:
        hx, hy = cx + ox, cy + oy
        put(w, stilt_house(kind, sz), hx, hy, turn)
        # Lamps on the stilt houses (lit from late afternoon in thing.c, and from stage 3 in r_flats.c).
        w.thing(THING_LAMP, hx, hy, AMBER, 320, z=14)
    # Extra stilt boat sheds and mooring platforms on the seaward south edge.
    put(w, shed(), cx - 72, cy - 110, 0)
    put(w, shed(), cx + 72, cy - 110, 0)
    for ox in (-110, -45, 45, 110):
        put(w, stilts(), cx + ox, cy - 122, 0)
    # Moored rafts tucked beneath the stilt boardwalks for the coming tide.
    raft_fig = int(FIGURES['RAFT'])
    for ox, oy, yaw in [(-30, -56, 15), (30, -56, -12), (-74, -18, 85), (74, -18, -80), (0, -118, 0)]:
        w.thing(THING_FIGURE, cx + ox, cy + oy, raft_fig, 100, 1, 0, 2, yaw=yaw)
        w.thing(THING_FIGURE, cx + ox, cy + oy, raft_fig, 100, 0, 3, 0, yaw=yaw)

    w.thing(THING_VILLAGE, cx, cy, 2, 175, -1, name='STILT WALK')
    w.thing(THING_FLAG, cx + 18, cy, 10, 2, name='STILT WALK', yaw=-90)
    w.place('STILT WALK', REGION_FLATS, cx, cy, 220, 1)

    # An open field just north of the village.
    p.paint((abs(u) < 74) & (abs(v - 146) < 70) & (p.water == 0), DAMP)


def picture_relief_zero(w):
    """Picture 0 (sea, and a hand over it): shallow 1.4 m relief with no stones,
    invisible at high noon and gleaming out in morning and evening low sun.
    """
    cx, cy = 2660, 1660
    q = w.around(cx, cy, 155)
    u, v = local(q, cx, cy)
    # Press a clean stylized open hand and rolling wave lines 1.4 m into smooth wet sand.
    relief = np.zeros_like(q.height)
    # Palm
    relief = np.maximum(relief, smooth(32, 24, np.hypot(u / 1.1, (v + 12) / 0.95)))
    # Five fingers reaching north
    for fx, fy, flen in [(-32, 18, 36), (-18, 36, 48), (0, 44, 52), (18, 36, 46), (34, 14, 34)]:
        t = np.clip(((v - (fy - flen * 0.5)) / flen), 0, 1)
        d = np.hypot(u - fx, v - (fy - flen * 0.5 + t * flen))
        relief = np.maximum(relief, smooth(8.5, 4.0, d))
    # Two horizontal wave bands below the hand
    for wy in (-64, -84):
        wave_d = np.abs(v - wy - 7 * np.sin(u / 22))
        relief = np.maximum(relief, smooth(6.5, 2.5, wave_d) * smooth(112, 92, np.abs(u)))
    q.height -= 1.45 * relief
    q.paint(q.distance(cx, cy) < 135, WET)


def finds_and_race(w):
    """Place the region's fixed finds (feather 1, nut 1, pictures 0, 10, 16),
    Race 1 skimming two metres above the mirrors, the Walking Tower giant,
    warm air columns, and the Flats thunder line.
    """
    # Picture 0: low-sun relief hand-over-sea.
    picture_relief_zero(w)
    # Picture 16: a giant 280 m ship on the flat western mirror, readable from 300 m up.
    p = w.around(920, 1940, 180)
    p.paint(p.distance(920, 1940) < 165, DAMP)

    # Race 1: eight wide gates skimming two metres over the mirror flats.
    gates = [
        (2460, 1700, 10),
        (2860, 1760, 8),
        (3280, 1740, -6),
        (3720, 1680, 4),
        (4160, 1750, 18),
        (4560, 1920, 52),
        (4720, 2320, 115),
        (4340, 2580, 170),
    ]

    # Warm air columns rising off sun-warmed shell bars and coils in noon/afternoon stages.
    for cx, cy in [(2260, 2240), (3440, 2120), (4520, 2380)]:
        w.thing(THING_COLUMN, cx, cy, 95, 95, 340, 0x1E)

    # The Walking Tower giant starting on the central mirrors.
    w.thing(THING_GIANT, 3600, 1880, GIANT_TOWER, yaw=10)
    w.place('THE FLATS', REGION_FLATS, 4000, 2100, 1220, 2)
    w.place("RUNNERS' WASH", REGION_FLATS, 3620, 1340, 260, 1)


def protect_east_creek(w, orig_height, orig_water, orig_cover):
    """Guarantee the eastern creek corridor stays untouched, wide, and falling to the sea."""
    p, d, _ = pathfield(w, EAST_CREEK, 160)
    a, b, c, e = ((v - o) // CELL for v, o in zip(p.bounds, w.bounds[:2] * 2))
    keep = smooth(150, 95, d)
    p.height[:] = mix(p.height, orig_height[b:e, a:c], keep)
    p.water[:] = mix(p.water, orig_water[b:e, a:c], keep)
    np.copyto(p.cover, orig_cover[b:e, a:c], where=keep > 0.5)


def build(w):
    """Shape the mirror flats, luminous pools, reversing creek, buried shell, coils,
    stilt village, finds, and race while preserving the eastern creek corridor.
    """
    orig_h, orig_w, orig_c = w.height.copy(), w.water.copy(), w.cover.copy()
    mirror_flats(w)
    mirror_pools(w)
    west_creek_detail(w)
    buried_shell(w)
    big_coils(w)
    stilt_village(w)
    finds_and_race(w)
    protect_east_creek(w, orig_h, orig_w, orig_c)
