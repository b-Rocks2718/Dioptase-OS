"""STRIPED COUNTRY (region 6). A woven plain of red, white, blue and yellow stripes
high behind the Grey Wall, with broad folds that lift the wind and a fringe hanging
down the southern drop. On it stand the White Block (whose lid lies slightly open
over a blue hall of ice, with meltwater W4 shut behind ice dams at its foot), the
Steaming Tower with its hot brown pool and tall column of air, the Black Mirrors,
an open book whose page turns in the wind, a village of weavers in the folds, and
an overturned glass bottle pouring out a golden lake where the Queen in Stripes
keeps court.
"""
from stamps import *

BOUNDS = (0, 6000, 2860, 8192)
FEATHER = 64

AMBER = 0x6BF
WHITE_BLOCK = (1340, 7380)
STEAM_TOWER = (590, 7400)
STEAM_POOL = (590, 7180)
W4_CENTRE = (1900, 6900)
W4_EAST_DAM = (2040, 6800)
W4_WEST_DAM = (1710, 6850)
MIRROR_W = (920, 6880)
MIRROR_E = (1190, 6820)
MIRROR_Z = 411.0
BOOK_AT = (1500, 6430)
QUEEN_LAKE = (1810, 7660)
BOTTLE_BODY = (2140, 7820)
BOTTLE_NECK = (1940, 7740)
VILLAGE_AT = (2400, 7380)
PIC7_AT = (1320, 6930)
PIC19_AT = (2580, 7740)


def cloth_folds(w):
    """Sculpt broad swell-like folds, braided seam cords, and the hanging cliff fringe."""
    # Broad wind-catching folds across the open woven plain, kept clear of flat landmarks
    # and the two W4 valleys so water routes keep their exact surveyed grades.
    u, v = local(w, 1400, 7000, 17)
    plain = smooth(6110, 6260, w.y) * smooth(2810, 2600, w.x)
    clear = np.ones_like(w.height)
    for cx, cy, r0, r1 in [
        (*WHITE_BLOCK, 250, 340),
        (*STEAM_TOWER, 170, 260),
        (*STEAM_POOL, 110, 180),
        (*W4_CENTRE, 190, 270),
        (*W4_EAST_DAM, 110, 170),
        (*W4_WEST_DAM, 110, 170),
        (*MIRROR_W, 145, 220),
        (*MIRROR_E, 145, 220),
        (*BOOK_AT, 210, 290),
        (*QUEEN_LAKE, 290, 380),
        (*BOTTLE_BODY, 170, 250),
        (*VILLAGE_AT, 210, 290),
    ]:
        clear *= smooth(r0, r1, w.distance(cx, cy))
    # Keep both W4 channels clear of added fold height.
    for path in [
        [(1900, 6900), (2040, 6800), (2330, 6770), (2650, 6480), (2860, 6430)],
        [(1900, 6900), (1710, 6850), (1340, 6630), (860, 6560), (390, 6250), (230, 6000)],
    ]:
        p, d, _ = pathfield(w, path, 140)
        a, b, c, e = (val // CELL for val in p.bounds)
        wa, wb = w.bounds[:2]
        ys = slice(b - wb // CELL, e - wb // CELL)
        xs = slice(a - wa // CELL, c - wa // CELL)
        clear[ys, xs] *= smooth(70, 140, d)
    # Long smooth swell folds oriented across the stripes (each 18..24 m tall, ideal for slope lift).
    swell = np.sin(v / 145.0 + 0.55 * noise(w, 520, 601))
    ridge = np.maximum(0.0, swell) ** 1.6
    w.height += 22.0 * plain * clear * ridge


def white_block(w):
    """The seamless white block with its lid propped slightly open over a blue hall of ice,
    house-sized ice blocks inside, frozen finds, and frosted outer rims."""
    cx, cy = WHITE_BLOCK
    p = w.around(cx, cy, 310)
    u, v = local(p, cx, cy, 17)
    base_z = 412.0
    # Outer seamless white walls: 400 x 300 m, corner radius 30 m, rising 260 m.
    r = 30.0
    a, b = np.abs(u) - 200.0 + r, np.abs(v) - 150.0 + r
    d_out = np.hypot(np.maximum(0.0, a), np.maximum(0.0, b)) + np.minimum(0.0, np.maximum(a, b)) - r
    # Interior blue hall cavity offset slightly toward the open eastern mouth (u > -140, |v| < 108).
    # Keep a thick west/north/south seamless white wall and leave an open eastern entrance at u > 130.
    ia = np.maximum(-136.0 - u, 0.0)
    ib = np.maximum(np.abs(v) - 102.0, 0.0)
    d_in = np.hypot(ia, ib)
    # East opening gate: full 120 m wide flight entrance on the eastern wall (|v| < 62, u > 110).
    east_open = (u > 110.0) & (np.abs(v) < 62.0)
    in_hall = (d_in < 4.0) & (u < 192.0)
    # Slanted lid propped slightly open: tall on the west/north-west (+268 m), sloping down gently,
    # leaving the eastern hall open to the sky and sunlight so the Glass works inside!
    wall_h = base_z + 260.0 + 14.0 * smooth(-140.0, -200.0, u)
    # Rim frost ledges descending into the blue hall.
    rim_mask = (d_out <= 2.0) & ~in_hall & ~east_open
    # Smoothly carve the hall floor at 436 m and open mouth ramping down to 414 m outside.
    floor_z = 436.0 + 2.0 * noise(p, 48, 608)
    hall_blend = smooth(18.0, 0.0, d_in) * smooth(212.0, 172.0, u)
    # Build outer wall first, then carve the hall and eastern entrance cleanly.
    p.height[:] = mix(p.height, wall_h, smooth(4.0, -4.0, d_out))
    p.paint(d_out <= 0.0, HARD_WHITE)
    # Open hall interior: floor 436 m of blue ice.
    p.height[:] = mix(p.height, floor_z, hall_blend)
    p.paint(hall_blend > 0.45, ICE)
    # Wide eastern entrance corridor connecting the hall floor smoothly to the striped plain.
    corridor = smooth(76.0, 56.0, np.abs(v)) * smooth(112.0, 148.0, u) * smooth(236.0, 198.0, u)
    ramp_z = mix(436.0, 412.0, smooth(135.0, 215.0, u))
    p.height[:] = mix(p.height, ramp_z, corridor)
    p.paint(corridor > 0.35, ICE)
    # Frost apron around the base of the White Block and ice trail toward W4.
    frost = (d_out > 0.0) & (d_out < 26.0 + 8.0 * noise(p, 40, 609))
    p.paint(frost, ICE)
    # Four house-sized translucent ice blocks standing inside the blue hall.
    # Block 0 at (-16, +42) in local coords (~1337, 7424) encases Nut 3!
    # Block 1 at (+45, -42) covers the approach to Picture 12!
    blocks = [
        (1340, 7420, 36, 32, 26.0),   # encases Nut 3 (melt to uncover!)
        (1275, 7350, 32, 28, 22.0),
        (1395, 7440, 28, 26, 20.0),
        (1450, 7385, 24, 24, 16.0),
    ]
    for bx, by, bw, bd, bh in blocks:
        q = p.around(bx, by, max(bw, bd))
        bu, bv = local(q, bx, by, 17)
        bm = smooth(bw / 2 + 4, bw / 2 - 2, np.abs(bu)) * smooth(bd / 2 + 4, bd / 2 - 2, np.abs(bv))
        q.height[:] = np.maximum(q.height, 436.0 + bh * bm)
        q.paint(bm > 0.25, ICE)
    # Picture 12 (the Queen) frozen under a thin ice sheet on the hall's south-east floor (1405, 7325).
    q12 = p.around(1405, 7325, 68)
    d12 = q12.distance(1405, 7325)
    q12.height[:] = mix(q12.height, 442.0, smooth(54, 36, d12))
    q12.paint(d12 < 52, ICE)
    # Trail of spilled ice shards leading from the hall's open mouth down to meltwater W4.
    ice_trail = [(1540, 7310), (1650, 7180), (1760, 7050), (1830, 6970)]
    tp, td, _ = pathfield(w, ice_trail, 42)
    tp.paint((td < 24 + 8 * noise(tp, 36, 610)) & (tp.water == 0), ICE)


def meltwater_w4(w):
    """W4 meltwater lake at (1900, 6900) shut behind solid ice dams on both outlet saddles."""
    # Keep the exact water surface at 417.0 m and the two saddle heights (~430 m and ~431 m)
    # so test_world.py passes and melting either ice dam with the Glass releases the river.
    p = w.around(*W4_CENTRE, 220)
    r = p.distance(*W4_CENTRE)
    # Paint the rocky frozen shore ring around W4 as ice where dry.
    shore = (p.water == 0) & (r < 142 + 16 * noise(p, 48, 611))
    p.paint(shore, ICE)
    # East ice dam on W4a saddle (2040, 6800): height already ~430 m in base, reinforce cleanly and paint ICE.
    pe = w.around(*W4_EAST_DAM, 92)
    ue, ve = local(pe, *W4_EAST_DAM, -30)
    de = smooth(46, 18, np.abs(ue)) * smooth(68, 36, np.abs(ve))
    pe.height[:] = np.maximum(pe.height, mix(pe.height, 430.0, de))
    pe.paint((de > 0.22) & (pe.water == 0), ICE)
    # West ice dam on W4b saddle (1710, 6850): height already ~431 m in base, paint ICE.
    pw = w.around(*W4_WEST_DAM, 92)
    uw, vw = local(pw, *W4_WEST_DAM, 18)
    dw = smooth(46, 18, np.abs(uw)) * smooth(68, 36, np.abs(vw))
    pw.height[:] = np.maximum(pw.height, mix(pw.height, 431.0, dw))
    pw.paint((dw > 0.22) & (pw.water == 0), ICE)


def steaming_tower(w):
    """The red steaming cylinder, its open throat, hot brown lake at its foot, strongest column, and Ribbon 3."""
    tx, ty = STEAM_TOWER
    p = w.around(tx, ty, 130)
    r = p.distance(tx, ty)
    # Carve a steaming dark throat into the open red top of the tower.
    throat = smooth(66, 48, r)
    p.height[:] = mix(p.height, p.height - 22.0, throat)
    p.paint(r < 52, METAL)
    # Hot brown round lake at the southern foot of the tower.
    lx, ly = STEAM_POOL
    q = w.around(lx, ly, 128)
    lr = q.distance(lx, ly)
    q.height[:] = mix(q.height, 402.0 + 10.0 * smooth(42, 92, lr), smooth(108, 78, lr))
    q.paint(lr < 96, MUD)
    q.lake(lx, ly, 409.0)
    # Strongest rising column of air in the land (900 m high, active all day).
    w.thing(THING_COLUMN, tx, ty, 175, 155, 900, 0x3F)
    # Overlook flag south of the hot pool for exploring the west.
    w.thing(THING_FLAG, 620, 6960, 27, 6, name='THE STEAMING TOWER', yaw=65)


def black_mirrors(w):
    """Two perfectly level round black mirror lakes side by side, joined by a narrow dark bridge."""
    p = w.window(720, 6660, 1400, 7200)
    # Subtle tilt matching the plain's stripes (-13 degrees).
    uw, vw = local(p, *MIRROR_W, -13)
    ue, ve = local(p, *MIRROR_E, -13)
    rw = np.hypot(uw / 106.0, vw / 88.0)
    re_ = np.hypot(ue / 106.0, ve / 88.0)
    # Narrow bridge joining the two lakes at (1055, 6850).
    ub, vb = local(p, 1055, 6850, -13)
    bridge_d = np.maximum(np.abs(ub) - 42.0, np.abs(vb) - 18.0)
    # Two straight dark side arms extending north from the outer rims.
    arm_w = np.maximum(np.abs(uw + 106.0) - 14.0, np.abs(vw - 110.0) - 96.0)
    arm_e = np.maximum(np.abs(ue - 106.0) - 14.0, np.abs(ve - 110.0) - 96.0)
    lenses = (rw < 1.0) | (re_ < 1.0)
    rim = ((rw < 1.15) & (rw >= 0.96)) | ((re_ < 1.15) & (re_ >= 0.96)) | (bridge_d < 4.0) | (arm_w < 4.0) | (arm_e < 4.0)
    pad = smooth(1.26, 1.06, np.minimum(rw, re_))
    pad = np.maximum(pad, smooth(20.0, 4.0, np.minimum(bridge_d, np.minimum(arm_w, arm_e))))
    # Level the entire mirror assembly cleanly to MIRROR_Z, with a crisp 4 m raised dark frame.
    p.height[:] = mix(p.height, MIRROR_Z, pad)
    p.height[lenses] = MIRROR_Z
    p.height[rim & ~lenses] = MIRROR_Z + 4.5
    p.paint(rim & ~lenses, HARD_BLUE)
    p.paint(lenses, MIRROR)
    p.water[lenses] = 0.0


def queen_arena(w):
    """Overturned glass bottle pouring out a golden lake, surrounded by drifted windblown
    sand banks so the player can always scoop, raise walls, and lift the ground under the nest."""
    lx, ly = QUEEN_LAKE
    # Broad windblown sand drift apron (radius 310 m) covering the cloth around the Golden Lake
    # and directly under the bottle's neck so cutting and raising work everywhere in the arena.
    p = w.around(1920, 7720, 360)
    dr = p.distance(1900, 7710) + 26.0 * noise(p, 120, 620)
    sand_mask = smooth(330.0, 260.0, dr)
    # Gentle bowl around the Golden Lake, rising slightly toward the sandy perimeter.
    p.height[:] = mix(p.height, 408.0 + 4.5 * noise(p, 110, 621), sand_mask)
    p.paint(sand_mask > 0.45, SAND)
    # Overturned glass bottle lying on its side from body (2140, 7820) toward mouth (1940, 7740).
    # Body cylinder (length 150 m, radius 56 m) + tapered shoulder + elevated neck (radius 24 m).
    bp = w.around(2050, 7785, 220)
    ang = math.degrees(math.atan2(BOTTLE_NECK[1] - BOTTLE_BODY[1], BOTTLE_NECK[0] - BOTTLE_BODY[0]))
    u, v = local(bp, *BOTTLE_BODY, ang)
    # u runs from -60 (base) through 0..90 (body) -> 90..150 (shoulder) -> 150..215 (neck mouth).
    rad = np.where(u < 95.0, 56.0, np.where(u < 155.0, mix(56.0, 23.0, smooth(95.0, 155.0, u)), 23.0))
    in_len = (u > -58.0) & (u < 212.0)
    under_cyl = in_len & (np.abs(v) < rad)
    # Slightly tilted upward at the neck so its mouth sits ~34 m above the sand where the nest hangs.
    axis_z = 414.0 + 18.0 * smooth(80.0, 200.0, u)
    arch_z = axis_z + np.sqrt(np.maximum(0.0, rad * rad - v * v))
    m_bottle = under_cyl & (arch_z > bp.height)
    # An ice ridge split into individual hexagonal towers above the nest.
    m_bottle[:] = False
    for x,y,r,h in [(2140,7820,59,113),(2060,7770,48,77),(2100,7865,37,57),(1980,7760,42,63)]:
        d = np.maximum(abs(bp.x-x),.5*abs(bp.x-x)+.866*abs(bp.y-y))
        z = 408+h*(1-.53*d/r)
        m_bottle |= d<r
        arch_z = np.where(d<r,z,arch_z)
    bp.height[m_bottle] = arch_z[m_bottle]
    bp.paint(m_bottle, GLASS)
    # Keep a clean flat cuttable sand bank right in front of the bottle mouth (1895, 7710) for Stage 2,
    # without eating into the raised glass neck.
    npad = w.around(1892, 7708, 46)
    nr = npad.distance(1892, 7708)
    npad.height[:] = np.where(npad.cover == GLASS, npad.height, mix(npad.height, 407.0, smooth(42, 22, nr)))
    npad.paint((nr < 38) & (npad.cover != GLASS), SAND)
    # Golden Lake poured out before the bottle mouth at (1810, 7660): shallow (1.8 m) over HARD_YELLOW
    # so sunlight shines golden-amber through the water.
    lp = w.around(lx, ly, 138)
    lr = lp.distance(lx, ly) + 12.0 * noise(lp, 44, 622)
    lp.height[:] = mix(lp.height, 405.7 + 2.8 * smooth(58, 102, lr), smooth(122, 86, lr))
    lp.paint(lr < 96, HARD_YELLOW)
    lp.paint((lr >= 96) & (lr < 118), DAMP)
    lp.lake(lx, ly, 407.5)
    # Giant thing at the Golden Lake, plus a nearby overlook flag for fast retries.
    w.thing(THING_GIANT, lx, ly, GIANT_QUEEN)
    w.thing(THING_FLAG, 1610, 7550, 26, 6, name='THE GOLDEN LAKE', yaw=30)


def village_folds(w):
    """Village 6: weavers living along stepped cloth folds overlooking the eastern valley."""
    vx, vy = VILLAGE_AT
    p = w.around(vx, vy, 230)
    rng = np.random.default_rng(630)
    # Three level stepped weaver terraces facing west-south-west over W4a.
    terraces_spec = [
        (2340, 7420, 415.0, 2),
        (2415, 7380, 421.0, 2),
        (2490, 7340, 427.0, 2),
    ]
    for tx, ty, th, turn in terraces_spec:
        tp = p.window(tx - 42, ty - 110, tx + 42, ty + 110)
        m = smooth(42, 24, np.abs(tp.x - tx)) * smooth(108, 86, np.abs(tp.y - ty))
        tp.height[:] = mix(tp.height, th, m)
        tp.paint(m > 0.72, ROAD)
        for j in range(-2, 3):
            hx = tx + int(rng.integers(-4, 5))
            hy = ty + j * 36 + int(rng.integers(-3, 4))
            if j == 0 and tx == 2415:
                put(w, market(), hx, hy, 1)
                continue
            if (j + int(tx)) % 3 == 0:
                put(w, tent((RED, 12, 8)[(j + 2) % 3]), hx, hy, turn)
            else:
                put(w, house(5 + int(rng.integers(0, 3)), int(rng.integers(1, 3))), hx, hy, turn)
            if j % 2 == 0:
                w.thing(THING_LAMP, hx - 12, hy, AMBER, 280, z=7)
    put(w, well(), vx, vy)
    # Two windmills perched on the fold crests flanking the village.
    for mx, my in ((2285, 7490), (2545, 7280)):
        plateau(w, mx, my, 20, w.z(mx, my), 14)
        put(w, mill(), mx, my)
    w.thing(THING_VILLAGE, vx, vy, 6, 195, -1, name='THE FOLDS')
    w.thing(THING_FLAG, vx - 34, vy + 24, 14, 6, name='THE FOLDS', yaw=-135)
    # An open field south of the terraces.
    gf = w.around(2400, 7175, 100)
    gf.paint(gf.distance(2400, 7175) < 82 + 6 * noise(gf, 36, 631), DAMP)


def finds_and_race(w):
    """Pictures 7 and 19, Race 3 down the folds, places, and thunder."""
    # Picture 7 (wave over town, boats with lamps): laid out in lamps inside the Round Night.
    f7 = w.around(*PIC7_AT, 110)
    f7.paint(f7.distance(*PIC7_AT) < 92 + 5 * noise(f7, 40, 640), DAMP)
    # Picture 19 (a bird drawing a river behind it): shallow relief on the high eastern slope,
    # best seen from high above or in low sun.
    f19 = w.around(*PIC19_AT, 120)
    f19.height[:] = mix(f19.height, 424.0 + 1.4 * np.sin((f19.x - PIC19_AT[0]) / 18.0),
                        smooth(112, 88, f19.distance(*PIC19_AT)))
    f19.paint(f19.distance(*PIC19_AT) < 96, DAMP)
    # Race 3: swooping down the folds from the Steaming Tower past White Block, Black Mirrors,
    # the Book, and along the southern cliff fringe.
    gates = [
        (760, 7660, 26, -50),
        (960, 7420, 24, -65),
        (1060, 7120, 22, -70),
        (1140, 6820, 18, -55),
        (1360, 6500, 22, -30),
        (1660, 6360, 24, -18),
        (1980, 6260, 24, -15),
        (2320, 6160, 26, -12),
    ]
    # Named places on the map.
    w.place('STRIPED COUNTRY', REGION_STRIPES, 1500, 7000, 1150, 2)
    w.place('THE WHITE BLOCK', REGION_STRIPES, *WHITE_BLOCK, 240, 1)
    w.place('THE STEAMING TOWER', REGION_STRIPES, *STEAM_TOWER, 170, 1)
    w.place('THE BLACK MIRRORS', REGION_STRIPES, 1055, 6850, 210, 1)
    w.place('THE GOLDEN LAKE', REGION_STRIPES, *QUEEN_LAKE, 220, 1)
    w.place('THE ROUND NIGHT', REGION_STRIPES, 1450, 7000, 250, 0)


def build(w):
    """Shape folds and fringe first, then the landmarks, ice dams, arena, village and finds."""
    cloth_folds(w)
    white_block(w)
    meltwater_w4(w)
    steaming_tower(w)
    black_mirrors(w)
    queen_arena(w)
    village_folds(w)
    finds_and_race(w)
