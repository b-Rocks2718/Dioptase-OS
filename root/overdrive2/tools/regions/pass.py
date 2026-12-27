"""THE PASS: three o'clock in the morning, snow.

Eleven distinct hairpins with a varied climbing rhythm (three quick ones, a long
avalanche gallery, one lone promontory bend, two very tight ones, three varied
climbs, and two high final bends) — each with its own unmistakable outer landmark
— three cobbled mule-road shortcuts, avalanche galleries with valley windows, the
Grand Alpine Hotel drive-through lobby and terrace launch, dark Cable Car Station
2, emerald Ice Half-Pipe tunnel (curl), Summit Over Clouds, Ski Jump, Missing-Arch
Viaduct (lip + wing), Old-Lamps Shoulder, Film 5 as large as a mountain, glowing
city_below valley floor, three petrol stations, and Veit's snow-hunt loop.

All coordinates in metres (x east, y north, z up), horizon 4 (ring_peaks).
"""
import numpy as np
from kit import *
from kit.terrain import fit_verges
from kit.street import _panel, seven

w = World("pass", horizon=4, dusk=(210, 5), dawn=(55, 6), seed=5, rich=180)
bumps = noise(11, 240.0, 3)
crags = noise(23, 65.0, 2)

# ---------------------------------------------------------------------------
# 1. MAIN PASS TRUNK (~14.5 km): VARIED HAIRPIN RHYTHM + HIGH ALPINE LOOP
# ---------------------------------------------------------------------------
pass_pts = [
    (0, -960, 12),
    (0, -640, 13, 180),
    (0, -340, 18, 160),
    (110, -140, 26, 130),
]

# Eleven hairpins with varied rhythm:
#   HP 1..3 : three quick switchbacks (320 m straights, r=28..30)
#   Gal 0   : long 590 m traverse with 260 m open-bay avalanche gallery
#   HP 4    : lone wide west promontory hairpin (r=36) + 620 m open sweep
#   HP 5..6 : two very tight back-to-back hairpins (r=25)
#   HP 7..9 : three varied alpine climbs (r=30..32)
#   HP 10..11: two high final bends rising below the Grand Hotel terrace
# Tuple: (num, side +1 east / -1 west, x_turn, y_in, y_out, z_in, z_out, radius)
hp_specs = [
    (1,   1,  250.0,  -40.0,   42.0,  32.0,  42.0, 30),  # Large numbered stone
    (2,  -1,  -70.0,   42.0,  124.0,  48.0,  58.0, 28),  # Chapel with candle
    (3,   1,  250.0,  124.0,  206.0,  64.0,  74.0, 28),  # Stuck bus & fire
    (4,  -1, -360.0,  290.0,  410.0,  98.0, 112.0, 36),  # Lone promontory: green icefall
    (5,   1,  260.0,  410.0,  484.0, 124.0, 134.0, 25),  # Tight #1: cable-car winding house
    (6,  -1, -120.0,  484.0,  558.0, 144.0, 154.0, 25),  # Tight #2: snow plough & beacon
    (7,   1,  330.0,  558.0,  654.0, 166.0, 178.0, 32),  # Wayside cross
    (8,  -1, -210.0,  654.0,  750.0, 188.0, 200.0, 30),  # Closed kiosk
    (9,   1,  280.0,  750.0,  846.0, 210.0, 222.0, 30),  # Barred tunnel mouth
    (10, -1, -190.0,  846.0,  938.0, 232.0, 244.0, 32),  # Leaping stag
    (11,  1,  320.0,  938.0, 1030.0, 250.0, 260.0, 34),  # Hotel terrace preview
]

hp_info = []  # (x_outer, y_mid, z_mid, num, side, x_turn, y_in, y_out)
for num, side, xt, yi, yo, zi, zo, rad in hp_specs:
    pass_pts.append((xt, yi, zi, rad))
    pass_pts.append((xt, yo, zo, rad))
    hp_info.append((xt + side * 16.0, 0.5 * (yi + yo), 0.5 * (zi + zo), num, side, xt, yi, yo))

y_top_hp = 1030.0
z_top_hp = 262.0
pass_pts.extend([
    (-140, y_top_hp, z_top_hp + 2, 75),
    (-140, y_top_hp + 260, z_top_hp + 10, 95),
    (220, y_top_hp + 380, z_top_hp + 18, 130),     # Gallery 1 entry
    (680, y_top_hp + 420, z_top_hp + 26, 150),     # Exposed avalanche run
    (1120, y_top_hp + 560, z_top_hp + 34, 130),    # Refuge gallery 2
    (1320, y_top_hp + 780, z_top_hp + 38, 90),     # Approach to Grand Hotel
    (1320, y_top_hp + 1120, z_top_hp + 41, 85),    # Through Grand Hotel & terrace launch crest
    (1320, y_top_hp + 1360, z_top_hp + 28, 95),    # Terrace landing & bend west
    (1020, y_top_hp + 1540, z_top_hp + 46, 120),   # Cable Car Station (Station 2 dark)
    (660, y_top_hp + 1620, z_top_hp + 62, 130),    # Ice tunnel entrance
    (200, y_top_hp + 1620, z_top_hp + 78, 130),    # Ice half-pipe tunnel
    (-220, y_top_hp + 1560, z_top_hp + 92, 130),   # Emerge above the clouds!
    (-560, y_top_hp + 1340, z_top_hp + 96, 140),   # Summit panorama (z = 358 m)
    (-720, y_top_hp + 1040, z_top_hp + 84, 110),   # Ski jump run-up
    (-720, y_top_hp + 640, z_top_hp + 54, 140),    # Ski jump ramp
    (-720, y_top_hp + 560, z_top_hp + 57, 140),    # Ski jump kicker lip (launches skyward!)
    (-720, y_top_hp + 260, z_top_hp + 14, 140),    # Steep wide snow landing apron
    (-800, 820, 236, 130),
    (-660, 460, 202, 115),
    (-860, 120, 166, 115),
    (-680, -200, 130, 115),                        # Station 3 on descent
    (-820, -520, 96, 115),
    (-680, -820, 72, 120),
    (-680, -1100, 56),                             # City Snow Gate (Exit 2)
])

trunk = w.road("Pass", pass_pts, width=10.0, lanes=2, ground="snow", sides=("soft", "rail"))


def near_pt(road, xy, s_lo=0.0, s_hi=None):
    """Station s along road closest to (x, y) within [s_lo, s_hi]."""
    s_hi = road.length if s_hi is None else s_hi
    mask = (road.line.d >= s_lo) & (road.line.d <= s_hi)
    idx = np.where(mask)[0]
    p = road.line.p[idx, :2]
    best = idx[int(np.argmin(((p - np.array(xy)) ** 2).sum(1)))]
    return float(road.line.d[best])


def tangent_pt(road, s, side_x, dist, dz=0.0, radius=0):
    """Point `dist` m along road's tangent from (s, side_x) for smooth branch joints."""
    p, ah, _, rt = road.line.at(s)
    q = p + rt * side_x + ah * dist + np.array([0.0, 0.0, dz])
    return (float(q[0]), float(q[1]), float(q[2]), radius)


def open_stretches(road, *closed):
    """Sub-intervals of `road` outside all (a, b) closed spans."""
    out, at = [], 0.0
    for a, b in sorted(closed):
        if a > at + 1.0:
            out.append((at, a))
        at = max(at, b)
    if road.length > at + 1.0:
        out.append((at, road.length))
    return out


# Key stations along trunk (searched sequentially so each stays monotonic)
s_foot = near_pt(trunk, (0, -340), 0, 1000)
s_hp_start = near_pt(trunk, (110, -140), 400, 1400)
hp_s = []
cur_s = s_hp_start
for hx, hy, hz, num, side, xt, yi, yo in hp_info:
    sk = near_pt(trunk, (xt, 0.5 * (yi + yo)), cur_s, cur_s + 950)
    hp_s.append(sk)
    cur_s = sk + 60.0
s_hp_end = near_pt(trunk, (-140, y_top_hp), cur_s, cur_s + 900)

# Long mid-hairpin Gallery 0 between HP 3 (quick trio) and HP 4 (lone promontory!)
s_gal0_a = hp_s[2] + 220.0
s_gal0_b = s_gal0_a + 260.0

s_gal1_a = near_pt(trunk, (160, y_top_hp + 365), s_hp_end, s_hp_end + 1400)
s_gal1_b = s_gal1_a + 180.0
s_gal2_a = near_pt(trunk, (1080, y_top_hp + 545), s_gal1_b, s_gal1_b + 1400)
s_gal2_b = s_gal2_a + 150.0
s_hotel_mid = near_pt(trunk, (1320, y_top_hp + 960), s_gal2_b, s_gal2_b + 900)
s_hotel_a = s_hotel_mid - 46.0
s_hotel_b = s_hotel_mid + 46.0
s_terrace_a = s_hotel_b + 8.0
s_terrace_b = s_terrace_a + 22.0
s_cable = near_pt(trunk, (1020, y_top_hp + 1540), s_terrace_b, s_terrace_b + 1000)
s_ice_a = near_pt(trunk, (660, y_top_hp + 1620), s_cable, s_cable + 800)
s_ice_b = near_pt(trunk, (-160, y_top_hp + 1570), s_ice_a, s_ice_a + 1200)
s_summit = near_pt(trunk, (-560, y_top_hp + 1340), s_ice_b, s_ice_b + 900)
s_jump_lip = near_pt(trunk, (-720, y_top_hp + 560), s_summit, s_summit + 1200)
s_jump_a = s_jump_lip - 130.0
s_jump_gap_b = s_jump_lip + 22.0
# Real ski-jump takeoff kicker before High_Bridge / Valley_Link join behind the drop;
# land on a snow slope rather than a bottomless pit so cautious drivers land safely
# while fast drivers soar 2+ m high past photo_4.
trunk.lip(s_jump_lip, 22.0, 2.0)
trunk.ground("snow", s_jump_lip, s_jump_gap_b)
s_mid_join = near_pt(trunk, (-720, y_top_hp + 200), s_jump_gap_b, s_jump_gap_b + 700)
s_station3 = near_pt(trunk, (-680, -200), s_mid_join, trunk.length)
s_desc_join = near_pt(trunk, (-760, -400), s_station3, trunk.length)

# Ground & acoustic room assignments on trunk
trunk.ground("water", 40, 260).room("tunnel", 0, 280)
trunk.ground("asphalt", 260, 560)
trunk.side(-1, "soft", s_hp_start, s_hp_end).side(1, "drop", s_hp_start, s_hp_end)
# Inner side soft snowbank on hairpins; outer side red snow poles + cliff rail/drop
for idx_h, (_, _, _, _, side, _, _, _) in enumerate(hp_info):
    sk = hp_s[idx_h]
    if side > 0:
        trunk.side(-1, "soft", max(s_hp_start, sk - 180), min(s_hp_end, sk + 180))
        trunk.side(1, "rail", max(s_hp_start, sk - 180), min(s_hp_end, sk + 180))
    else:
        trunk.side(1, "soft", max(s_hp_start, sk - 180), min(s_hp_end, sk + 180))
        trunk.side(-1, "rail", max(s_hp_start, sk - 180), min(s_hp_end, sk + 180))
trunk.room("tunnel", s_gal0_a, s_gal0_b)
trunk.room("tunnel", s_gal1_a, s_gal1_b).room("tunnel", s_gal2_a, s_gal2_b)
trunk.ground("wood", s_hotel_a, s_hotel_b).room("hall", s_hotel_a, s_hotel_b)
trunk.side(0, "wall", s_hotel_a, s_hotel_b)
trunk.ground("ice", s_ice_a, s_ice_b).room("tunnel", s_ice_a, s_ice_b)
trunk.curl(s_ice_a + 24, s_ice_b - 24, radius=14.0, soft=32.0)
trunk.ground("wood", s_jump_a, s_jump_lip)
trunk.ground("ice", s_station3 - 420, s_station3 - 180)  # Icy descent bend before Station 3!

# ---------------------------------------------------------------------------
# 2. THREE OLD MULE ROAD SHORTCUTS (cutting inside Hairpins 3, 6, 9)
# ---------------------------------------------------------------------------
mules = []
mule_entries = []
mule_sides = []
for idx_m, k_hp in enumerate((2, 5, 8)):
    _, _, _, _, side, xt, yi, yo = hp_info[k_hp]
    sk = hp_s[k_hp]
    x_cut = (xt - 175.0) if side > 0 else (xt + 175.0)
    s_a = near_pt(trunk, (x_cut, yi), max(s_hp_start, sk - 280), sk - 40)
    s_b = near_pt(trunk, (x_cut, yo), sk + 40, min(s_hp_end, sk + 300))
    mule_entries.append((s_a, s_b))
    p_a, ah_a, _, rt_a = trunk.line.at(s_a)
    p_b, ah_b, _, rt_b = trunk.line.at(s_b)
    side_out = 7.5 if rt_a[1] > 0 else -7.5
    mule_sides.append(1 if side_out > 0 else -1)
    side_in = 7.5 if rt_b[1] < 0 else -7.5
    q1 = p_a + rt_a * side_out + ah_a * 72.0 + np.array([0.0, 0.0, 1.7])
    q2 = p_b + rt_b * side_in - ah_b * 72.0 - np.array([0.0, 0.0, 3.5])
    m_road = w.road(
        f"Mule {idx_m + 1}",
        [
            trunk.at(s_a).out(side_out),
            (float(q1[0]), float(q1[1]), float(q1[2]), 23),
            (float(q2[0]), float(q2[1]), float(q2[2]), 22),
            trunk.at(s_b).into(side_in),
        ],
        width=5.0, lanes=1, ground="cobbles", sides=("wall", "wall"), flags=SECRET,
    )
    mules.append(m_road)

# ---------------------------------------------------------------------------
# 3. HIGH BRIDGE, VALLEY LINK, AND MISSING-ARCH VIADUCT (Wing + Old Lamps)
# ---------------------------------------------------------------------------
s_hp_top_north = near_pt(trunk, (-140, y_top_hp + 160), s_hp_end, s_gal1_a)
mid_link = w.road(
    "High Bridge",
    [
        trunk.at(s_mid_join).out(-9.5),
        tangent_pt(trunk, s_mid_join, -9.5, 130.0, -.5),
        (-420, y_top_hp + 40, z_top_hp + 6, 65),
        tangent_pt(trunk, s_hp_top_north, -9.5, -130.0, -.5),
        trunk.at(s_hp_top_north).into(-9.5),
    ],
    width=9.0, lanes=2, ground="snow", sides=("rail", "rail"),
)

low_link = w.road(
    "Valley Link",
    [
        trunk.at(s_desc_join).out(-9.5),
        tangent_pt(trunk, s_desc_join, -9.5, 140.0, -.5),
        (-360, -640, 56, 80),
        tangent_pt(trunk, s_foot - 60, -9.5, -140.0, 1.0),
        trunk.at(s_foot - 60).into(-9.5),
    ],
    width=9.0, lanes=2, ground="snow", sides=("rail", "rail"),
)

s_via_out = near_pt(trunk, (680, y_top_hp + 420), s_gal1_b, s_gal2_a)
viaduct = w.road(
    "Missing Viaduct",
    [
        trunk.at(s_via_out).out(9.5),
        tangent_pt(trunk, s_via_out, 9.5, 130.0, 1.0),
        (1060, y_top_hp + 180, z_top_hp + 26, 90),
        (1380, y_top_hp + 165, z_top_hp + 28, 120),
        (1740, y_top_hp + 220, z_top_hp + 30, 120),
        (1980, y_top_hp + 500, z_top_hp + 42, 100),
        (2220, y_top_hp + 780, z_top_hp + 58),
    ],
    width=9.0, lanes=2, ground="concrete", sides=("rail", "rail"),
)
s_gap = near_pt(viaduct, (1300, y_top_hp + 165), 250, viaduct.length - 400)
s_gap_b = s_gap + 42.0
viaduct.lip(s_gap, 42.0, 2.8, ramp=48.0)
s_old_a = viaduct.length - 360.0
viaduct.cuts.add(s_old_a)  # Separate edge for Old-Lamps shoulder!

# ---------------------------------------------------------------------------
# 4. ALPINE TERRAIN MODEL (snowfields, sheer black rock cliffs, deep gorges)
# ---------------------------------------------------------------------------
def base_height(x, y):
    """Alpine peak rising from the southern foot (z=12) to the summit (z=358),
    with a western opposing cliff for Film 5 and chasms under the viaduct & jump."""
    x = np.asarray(x, float)
    y = np.asarray(y, float)
    slope = np.interp(y, [-1200, -400, 1030, 2400, 3200], [10.0, 18.0, 265.0, 355.0, 400.0])
    peak = 85.0 * np.exp(-((x - 180.0) ** 2 / 750.0 ** 2 + (y - 2450.0) ** 2 / 650.0 ** 2))
    gorge = -150.0 * np.exp(-((x - 1340.0) ** 2 / 260.0 ** 2 + (y - 1180.0) ** 2 / 260.0 ** 2))
    west_wall = 95.0 * np.exp(-((x + 480.0) ** 2 / 180.0 ** 2 + (y - 460.0) ** 2 / 440.0 ** 2))
    jump_bowl = -90.0 * np.exp(-((x + 720.0) ** 2 / 140.0 ** 2 + (y - 1560.0) ** 2 / 140.0 ** 2))
    return slope + peak + gorge + west_wall + jump_bowl + bumps(x, y) * 24.0 + crags(x, y) * 5.0


land = Land(w, base_height, near=6.5, far=38.0)

# ---------------------------------------------------------------------------
# 5. ARCHITECTURAL HELPERS (galleries, hotel, ski jump, stations, 11 landmarks)
# ---------------------------------------------------------------------------
def build_gallery(road, s0, s1, window_side=1):
    """Stone avalanche gallery: solid rock inner wall, heavy concrete roof, and
    open arched bays (`gallery` texture with CLEAR) looking out over the valley."""
    s0, s1 = road.stretch(s0, s1)
    road.free.append((s0, s1, "gallery"))
    high = 6.2
    for a, b in pieces(road, s0, s1):
        tag = ("road", road.name, round(a, 1))
        for layer, step in ((NEAR, 6.0), (FAR, 24.0)):
            s = steps(a, b, step)
            left, right = road.halves(s)
            n = len(s)
            in_x = -window_side * (left if window_side > 0 else right)
            out_x = window_side * (right if window_side > 0 else left)
            p0, p1 = np.c_[in_x, np.zeros(n)], np.c_[in_x, np.full(n, high)]
            if window_side > 0:
                strip(w, road, s, p1, p0, "tunnel_wall", 0, layer, tag, size=(4.0, 4.0))
            else:
                strip(w, road, s, p0, p1, "tunnel_wall", 0, layer, tag, size=(4.0, 4.0))
            q0, q1 = np.c_[out_x, np.zeros(n)], np.c_[out_x, np.full(n, high)]
            if window_side > 0:
                strip(w, road, s, q0, q1, "gallery", CLEAR | BOTH, layer, tag, size=(5.0, 5.0))
            else:
                strip(w, road, s, q1, q0, "gallery", CLEAR | BOTH, layer, tag, size=(5.0, 5.0))
            r0 = np.c_[in_x - window_side * 1.0, np.full(n, high + 1.4)]
            r1 = np.c_[out_x + window_side * 1.2, np.full(n, high - 0.3)]
            if window_side > 0:
                strip(w, road, s, r1, r0, "tunnel_roof", BOTH, layer, tag, size=(4.0, 4.0))
            else:
                strip(w, road, s, r0, r1, "tunnel_roof", BOTH, layer, tag, size=(4.0, 4.0))
    for s in np.arange(s0 + 15.0, s1 - 5.0, 30.0):
        tag = ("road", road.name, round(np.floor(s / PIECE) * PIECE, 1))
        w.lamp(road.place(s, 0.0, high - 0.4), (255, 195, 120), 0.38, LAMP_ROW, 24.0, 32.0, tag)


def build_station(road, s, number, name, dark=False, style_id=0):
    """VYLO alpine petrol station straddling the road with glowing mast sign,
    canopy, pumps, and an attendant who raises a hand."""
    tag = (name,)
    old_style = w.style
    if dark:
        w.style = style_id
    p, ah, _, rt = road.line.at(s)
    box(w, road.place(s, 0.0, 5.6), (22.0, 14.0, 0.9), ah,
        ("station_edge_off" if dark else "station_edge",
         "station_roof_off" if dark else "station_roof"), tag=tag, flags=0 if dark else GLOW)
    for sx in (-6.6, 6.6):
        box(w, road.place(s, sx, 2.7), (1.0, 1.0, 5.4), ah, "station_wall", tag=tag, bottom=False)
        w.block(road, s, 0.55, sx, 0.55, 0.0, 5.2)
    box(w, road.place(s, 11.2, 2.2), (16.0, 6.5, 4.4), ah,
        ("station_window_off" if dark else "station_window", "roof_tile"), tag=tag, flags=0 if dark else WINDOWS)
    mast = road.place(s, -8.5, 6.5)
    box(w, road.place(s, -8.5, 3.0), (0.35, 0.35, 6.0), ah, "lamp_post", tag=tag, layer=NEAR, bottom=False)
    box(w, mast + np.array([0, 0, 2.2]), (0.4, 4.2, 6.5), ah,
        "station_sign_off" if dark else "station_sign", tag=tag, flags=0 if dark else GLOW)
    w.lamp(mast + np.array([0, 0, 3.6]) - ah * 0.6, (255, 175, 68), 0.83, 0, 14.0, 6.0, tag)
    for ds in (-6.0, 0.0, 6.0):
        w.lamp(road.place(s + ds, 0.0, 5.0), (255, 225, 165), 0.42, 0, 26.0, 48.0, tag)
    w.style = old_style
    if number == 1:
        w.thing("figure", road, s - 3.0, x=6.8, name="petrol_pump", yaw=0, p=(0, 100))
    w.thing("station", road, s, name=name, p=(number, 1 if dark else 0, 1300, 900, style_id if dark else 0))


def build_snow_poles(road, side, s0, s1, every=30.0, lamp_step=1):
    """Red-lit snow marker poles standing every 30 m on the outer edge (on the beat!).
    Keep the bright red top visible while curbing road cast so it never competes
    with brake lights."""
    s0, s1 = road.stretch(s0, s1)
    for idx_p, s in enumerate(np.arange(np.ceil(s0 / every) * every, s1 + 0.01, every)):
        if road is trunk and any(a <= s < a + 65 or b - 65 < s <= b for a, b in mule_entries):
            continue
        left, right = road.halves(np.array([s]))
        x = side * (float((left if side < 0 else right)[0]) + 0.7)
        foot = road.place(s, x, 0.0)
        tag = ("road", road.name, round(np.floor(s / PIECE) * PIECE, 1))
        cross(w, foot, 1.0, 2.5, "snow_pole", tag=tag, layer=NEAR)
        if idx_p % lamp_step == 0:
            w.lamp(foot + np.array([0, 0, 2.35]), (255, 58, 42), 0.34, LAMP_ROW, 6.5, 5.0, tag)


def build_hairpin_landmarks():
    """Give each of the eleven hairpins an unmistakable character on its outer apex."""
    for idx_h, (hx, hy, hz, num, side, xt, yi, yo) in enumerate(hp_info):
        sk = hp_s[idx_h]
        p_ap, ah, _, rt = trunk.line.at(sk)
        # Outer direction points away from the inside of the turn
        out_s = 1.0 if (rt[0] * side > 0) else -1.0
        tag = ("hp", num)
        base = trunk.place(sk, out_s * 10.5, 0.0)
        face_dir = -rt * out_s

        if num == 1:
            # 1. Monumental numbered alpine milestone plinth with glowing white plaque
            box(w, base + np.array([0, 0, 0.6]), (3.6, 3.6, 1.2), face_dir, "concrete", tag=tag, layer=NEAR)
            box(w, base + np.array([0, 0, 2.7]), (2.4, 2.4, 3.4), face_dir, "wall_low", tag=tag, layer=NEAR)
            box(w, base + face_dir * 1.25 + np.array([0, 0, 3.1]), (0.2, 1.7, 1.7), face_dir,
                "wall_white", tag=tag, flags=GLOW, layer=NEAR)
            w.lamp(base + face_dir * 1.8 + np.array([0, 0, 4.6]), (255, 200, 115), 0.55, 0, 24.0, 44.0, tag)

        elif num == 2:
            # 2. White alpine roadside chapel with pitched tile roof, bell turret, and flickering candle.
            # Flashing at the chapel rings SFX_CHAPEL and lights up style 7 (bell tower + valley slope windows).
            box(w, base + np.array([0, 0, 2.4]), (6.2, 5.2, 4.8), face_dir,
                ("wall_white", "roof_tile"), tag=tag, layer=NEAR)
            box(w, base + face_dir * 1.8 + np.array([0, 0, 6.2]), (1.6, 1.6, 3.4), face_dir,
                ("wall_white", "roof_tile"), tag=tag, layer=NEAR)
            box(w, base + face_dir * 3.15 + np.array([0, 0, 1.5]), (0.25, 1.3, 2.4), face_dir,
                "rock_black", tag=tag, layer=NEAR)
            w.lamp(base + face_dir * 3.2 + np.array([0, 0, 1.3]), (255, 168, 52), 0.42, LAMP_BLINKS, 20.0, 38.0, tag)
            old_style = w.style
            w.style = 7
            w.lamp(base + face_dir * 2.2 + np.array([0, 0, 7.6]), (255, 225, 130), 0.72, 0, 32.0, 52.0, ("chapel_lit",))
            # Slope chalets & valley windows that wake up when the chapel bell rings!
            for k_v, (vx, vy, vz) in enumerate([
                (-160, -180, 22), (-260, -340, 18), (180, -260, 20),
                (310, -420, 17), (-90, -520, 15), (210, -640, 14),
            ]):
                house(w, (vx, vy, vz), (10.0, 7.0), yaw=15.0 * k_v, wall="wall_white",
                      roof="roof_tile", windows="windows", floors=2, tag=("valley_lit", k_v))
                w.lamp((vx, vy, vz + 4.5), (255, 205, 115), 0.68, 0, 26.0, 38.0, ("valley_lit", k_v))
            w.style = old_style
            w.thing("lights", trunk, sk, name="chapel_bell", p=(7, 1))

        elif num == 3:
            # 3. Stuck bus turnout (FIG_BUS, flaming FIG_OIL_DRUM, and waving people drawn in r_pass.c)
            box(w, base - face_dir * 2.5 + np.array([0, 0, 1.3]), (10.0, 5.5, 2.6), face_dir,
                "snow_field", tag=tag, layer=NEAR)
            w.lamp(base + face_dir * 2.2 + np.array([0, 0, 1.8]), (255, 130, 38), 0.52, LAMP_BLINKS, 26.0, 48.0, tag)

        elif num == 4:
            # 4. Towering frozen glacial icefall lit bright emerald-cyan on the lone promontory!
            for k_ic, (dx, dy_i, w_i, h_i) in enumerate([
                (-6.5, 0.0, 4.2, 14.0), (-2.2, -1.5, 5.0, 19.0),
                (2.4, -0.8, 4.6, 16.5), (6.4, 0.6, 3.8, 12.0),
            ]):
                ic_p = base + ah * dx - face_dir * (3.5 + dy_i) + np.array([0, 0, h_i * 0.5])
                box(w, ic_p, (w_i, 3.6, h_i), face_dir, "ice_wall", tag=tag, layer=ALWAYS)
            for ds_l in (-4.5, 4.5):
                w.lamp(base + ah * ds_l + face_dir * 0.5 + np.array([0, 0, 4.2]),
                       (70, 245, 220), 0.72, 0, 36.0, 68.0, tag)

        elif num == 5:
            # 5. Winding house of the cable car (lit machinery hall + lattice steel bullwheel pylon)
            box(w, base - face_dir * 2.5 + np.array([0, 0, 4.5]), (12.0, 9.0, 9.0), face_dir,
                ("hotel_wall", "roof_tile"), tag=tag, flags=WINDOWS)
            box(w, base + ah * 5.0 + np.array([0, 0, 9.0]), (1.8, 1.8, 18.0), face_dir,
                "crane_steel", tag=tag, flags=CLEAR, bottom=False)
            w.lamp(base + ah * 5.0 + np.array([0, 0, 18.2]), (255, 70, 50), 0.65, LAMP_BLINKS, 28.0, 34.0, tag)
            w.lamp(base + face_dir * 2.5 + np.array([0, 0, 5.0]), (255, 200, 110), 0.55, 0, 28.0, 48.0, tag)

        elif num == 6:
            # 6. Snow plough turnout (FIG_HAUL + rotating amber beacon drawn in r_pass.c) + refuge house
            box(w, base + face_dir * 0.8 + np.array([0, 0, 1.0]), (1.2, 4.4, 1.5), ah,
                "station_edge", tag=tag, layer=NEAR)  # Angled yellow-steel snow plough blade!
            box(w, base - face_dir * 2.5 + np.array([0, 0, 1.4]), (6.0, 4.0, 2.8), face_dir,
                "snow_field", tag=tag, layer=NEAR)
            # Flash-reactive refuge house overlooking HP 6 (style=5)
            old_style = w.style
            w.style = 5
            house(w, (base[0] - face_dir[0] * 14.0, base[1] - face_dir[1] * 14.0, base[2] - 1.0),
                  (13.0, 8.5), yaw=18.0, wall="wall_white", roof="roof_tile", windows="windows",
                  floors=2, tag=("refuge",))
            w.lamp(base - face_dir * 8.0 + np.array([0, 0, 5.0]), (255, 200, 110), 0.7, 0, 32.0, 48.0, ("refuge",))
            w.style = old_style
            w.thing("lights", trunk, sk, name="refuge_lights", p=(5, 1))

        elif num == 7:
            # 7. Tall alpine wayside cross on a stone cairn with a warm vigil lantern
            box(w, base + np.array([0, 0, 1.0]), (3.6, 3.6, 2.0), face_dir, "wall_low", tag=tag, layer=NEAR)
            box(w, base + np.array([0, 0, 5.8]), (0.65, 0.65, 8.2), face_dir, "wood_deck", tag=tag, layer=ALWAYS)
            box(w, base + np.array([0, 0, 7.6]), (0.65, 4.2, 0.65), face_dir, "wood_deck", tag=tag, layer=ALWAYS)
            w.lamp(base + face_dir * 1.4 + np.array([0, 0, 2.3]), (255, 185, 85), 0.48, 0, 22.0, 38.0, tag)

        elif num == 8:
            # 8. Closed alpine souvenir kiosk (timber shack, snowy roof, dark shutters, dim porch lamp)
            box(w, base - face_dir * 1.0 + np.array([0, 0, 1.9]), (6.4, 4.4, 3.8), face_dir,
                ("station_window_off", "roof_tile"), tag=tag, layer=NEAR)
            box(w, base + face_dir * 1.4 + np.array([0, 0, 3.9]), (7.2, 5.2, 0.65), face_dir,
                "snow_field", tag=tag, layer=NEAR)
            w.lamp(base + face_dir * 2.6 + np.array([0, 0, 3.2]), (255, 190, 95), 0.36, 0, 18.0, 28.0, tag)

        elif num == 9:
            # 9. Abandoned barred tunnel mouth carved into black rock with 5 iron bars
            box(w, base - face_dir * 2.4 + np.array([0, 0, 3.4]), (4.2, 8.8, 6.8), face_dir,
                "rock_black", tag=tag, layer=NEAR)
            box(w, base + face_dir * 0.2 + np.array([0, 0, 6.2]), (1.6, 9.2, 1.4), face_dir,
                "concrete", tag=tag, layer=NEAR)
            for s_post in (-4.0, 4.0):
                box(w, base + face_dir * 0.2 + ah * s_post + np.array([0, 0, 3.0]), (1.6, 1.2, 6.0),
                    face_dir, "concrete", tag=tag, layer=NEAR)
            for k_bar in (-2.6, -1.3, 0.0, 1.3, 2.6):
                box(w, base + face_dir * 0.5 + ah * k_bar + np.array([0, 0, 2.9]), (0.25, 0.25, 5.6),
                    face_dir, "crane_steel", tag=tag, layer=NEAR)
            w.lamp(base - face_dir * 0.2 + np.array([0, 0, 4.4]), (120, 225, 175), 0.48, 0, 22.0, 36.0, tag)

        elif num == 10:
            # 10. Quiet fir clearing where the alpine stag stands & leaps off the road (r_pass.c)
            for ds_f, d_out in ((-8.0, 9.5), (0.0, 13.0), (8.5, 10.0)):
                fir(trunk.place(sk + ds_f, out_s * d_out), 6.5, 11.0, tag)
            w.lamp(base + np.array([0, 0, 4.2]), (190, 215, 255), 0.34, 0, 20.0, 26.0, tag)

        elif num == 11:
            # 11. Grand Hotel cliffside terrace balcony looming right above HP 11 with warm lamps!
            balc = base - face_dir * 5.0 + np.array([0, 0, 5.5])
            box(w, balc, (12.0, 22.0, 11.0), face_dir, ("hotel_wall", "roof_tile"), tag=tag, flags=WINDOWS)
            # The outer end of this level terrace overhangs the descending
            # curve. Carry its stone retaining walls down into the slope.
            box(w, balc - [0, 0, 11.5], (12.0, 22.0, 12.0), face_dir,
                "wall_low", tag=tag, bottom=False, top=False)
            box(w, base + face_dir * 0.5 - [0, 0, 4.6], (1.2, 20.0, 14.8), face_dir,
                "wall_low", tag=tag, layer=NEAR, bottom=False)
            for ds_b in (-7.5, 0.0, 7.5):
                w.lamp(base + face_dir * 1.2 + ah * ds_b + np.array([0, 0, 3.6]),
                       (255, 205, 110), 0.62, 0, 30.0, 56.0, tag)


def build_hotel(road, s_a, s_b, s_mid):
    """THE ONE PICTURE #1 — The Grand Alpine Hotel:
    Big doors stand wide open front and back; warm chandelier-lit lobby hall,
    a grand piano on the right, a porter raising his hand, and the stone terrace
    launching straight out into the winter air!"""
    tag = ("hotel",)
    p_m, ah, _, rt = road.line.at(s_mid)
    long = s_b - s_a
    hall_h = 8.4
    half_w = 7.4
    for side in (-1, 1):
        box(w, road.place(s_mid, side * (half_w + 5.5), 7.5), (long + 8.0, 11.0, 15.0),
            ah, ("hotel_wall", "roof_tile"), tag=tag, flags=WINDOWS)
        s = steps(s_a, s_b, 8.0)
        n = len(s)
        x0 = np.full(n, side * half_w)
        p0, p1 = np.c_[x0, np.zeros(n)], np.c_[x0, np.full(n, hall_h)]
        if side > 0:
            strip(w, road, s, p0, p1, "hotel_wall", WINDOWS, ALWAYS, tag, size=(6.0, 3.0))
        else:
            strip(w, road, s, p1, p0, "hotel_wall", WINDOWS, ALWAYS, tag, size=(6.0, 3.0))
    box(w, road.place(s_mid, 0.0, hall_h + 3.8), (long + 4.0, half_w * 2.0 + 1.0, 7.2),
        ah, ("hotel_wall", "roof_tile"), tag=tag, flags=WINDOWS)
    for ds in (-28.0, -9.0, 9.0, 28.0):
        ch_p = road.place(s_mid + ds, 0.0, hall_h - 1.5)
        box(w, ch_p + np.array([0, 0, 0.9]), (0.25, 0.25, 1.4), ah, "lamp_post", tag=tag, layer=NEAR)
        box(w, ch_p, (2.2, 2.2, 0.6), ah, "station_edge", tag=tag, flags=GLOW, layer=NEAR)
        w.lamp(ch_p - np.array([0, 0, 0.2]), (255, 215, 125), 0.78, 0, 38.0, 96.0, tag)
    w.lamp(road.place(s_a + 14.0, -2.0, 3.8), (255, 205, 115), 0.45, 0, 26.0, 72.0, tag)
    w.lamp(road.place(s_mid + 6.0, 2.2, 3.8), (255, 205, 115), 0.45, 0, 26.0, 72.0, tag)
    piano_s = s_mid + 6.0
    box(w, road.place(piano_s, 4.6, 0.85), (2.6, 1.8, 0.7), ah, "rock_black", tag=tag, layer=NEAR)
    box(w, road.place(piano_s, 4.8, 1.45), (2.2, 1.5, 0.14), ah, "rock_black", tag=tag, layer=NEAR, up=(0, -0.35, 0.94))
    box(w, road.place(piano_s - 1.15, 4.6, 0.95), (0.35, 1.55, 0.18), ah, "wall_white", tag=tag, layer=NEAR, flags=GLOW)
    w.block(road, piano_s, 1.75, 4.6, 1.15, 0.0, 2.0)
    w.thing("figure", road, s_a + 10.0, x=-4.6, name="attendant", yaw=0, p=(1, 105))
    old_style = w.style
    w.style = 2
    for ds in (-36.0, 36.0):
        for sx in (-10.0, 10.0):
            w.lamp(road.place(s_mid + ds, sx, 11.5), (255, 200, 110), 0.85, 0, 48.0, 65.0, ("hotel_glow",))
    w.style = old_style
    w.thing("lights", road, s_a - 20.0, name="hotel_lights", p=(2, 1))
    box(w, road.place(s_a - 14.0, -10.5, 2.2), (18.0, 8.0, 4.4), ah, "snow_field", tag=tag, layer=NEAR)
    box(w, road.place(s_b + 4.0, -6.2, 0.6), (8.0, 0.6, 1.2), ah, "wall_low", tag=tag, layer=NEAR)
    box(w, road.place(s_b + 4.0, 6.2, 0.6), (8.0, 0.6, 1.2), ah, "wall_low", tag=tag, layer=NEAR)
    for sx in (-5.8, 5.8):
        w.lamp(road.place(s_b + 7.0, sx, 1.5), (255, 195, 95), 0.55, 0, 24.0, 42.0, tag)


def build_ski_jump(road, s_a, s_lip, s_land):
    """THE ONE PICTURE #2 — The Ski Jump:
    Glowing twin launch rails, tall judge's tower beside the takeoff lip,
    massive flight over the snowy chasm onto the floodlit snow landing slope."""
    tag = ("skijump",)
    p_l, ah, _, rt = road.line.at(s_lip)
    bridge(w, road, s_a, s_lip, thick=2.4, side="concrete", under="concrete", piers=36.0,
           ground=lambda x, y: float(base_height(x, y)), rails=False)
    for side in (-1, 1):
        rail(w, road, side, s_a, s_lip, height=1.1, tex="rail")
    old_style = w.style
    w.style = 3
    for s in np.arange(s_a + 8.0, s_lip + 1.0, 18.0):
        for side in (-1, 1):
            w.lamp(road.place(s, side * 5.6, 1.35), (140, 225, 255), 0.48, LAMP_ROW, 24.0, 32.0, tag)
    for s in np.arange(s_land + 10.0, s_land + 120.0, 30.0):
        for side in (-1, 1):
            w.lamp(road.place(s, side * 6.5, 5.5), (255, 220, 150), 0.65, 0, 36.0, 46.0, tag)
    w.style = old_style
    w.thing("lights", road, s_a, name="skijump_lights", p=(3, 1))
    box(w, road.place(s_lip - 18.0, 11.5, 9.0), (10.0, 7.0, 18.0), ah,
        ("hotel_wall", "roof_tile"), tag=tag, flags=WINDOWS)
    w.lamp(road.place(s_lip - 18.0, 7.5, 16.5), (255, 210, 120), 0.8, 0, 38.0, 52.0, tag)


def build_ice_tunnel(road, s0, s1):
    """Summit ice half-pipe tunnel (`curl`): glowing emerald-cyan ice lamps,
    translucent ice columns, vaulted glacial ceiling."""
    s0, s1 = road.stretch(s0, s1)
    road.free.append((s0, s1, "ice_tunnel"))
    high = 7.4
    ring = [(0.0, 0.0), (0.0, high * 0.65), (0.2, high * 0.9), (0.5, high)]
    for a, b in pieces(road, s0, s1):
        tag = ("road", road.name, round(a, 1))
        for layer, step in ((NEAR, 6.0), (FAR, 24.0)):
            s = steps(a, b, step)
            left, right = road.halves(s)
            wide = left + right
            n = len(s)
            pts = ([np.c_[-left + wide * k, np.full(n, h)] for k, h in ring]
                   + [np.c_[right - wide * k, np.full(n, h)] for k, h in ring[-2::-1]])
            for i in range(len(pts) - 1):
                strip(w, road, s, pts[i + 1], pts[i], "ice_wall", 0, layer, tag, size=(8.0, 8.0))
    for s in np.arange(s0 + 15.0, s1 - 5.0, 30.0):
        tag = ("road", road.name, round(np.floor(s / PIECE) * PIECE, 1))
        # The columns lean with the ice at their feet, even in the half-pipe.
        for side in (-1, 1):
            foot, ahead, up, _ = road.frame(s, side * 5.45)
            box(w, foot + up * 3.2, (0.9, 0.9, 6.4), ahead, "ice_wall", tag=tag, layer=NEAR,
                up=up, bottom=False)
        w.lamp(road.place(s, 0.0, high - 0.5), (85, 240, 225), 0.55, LAMP_ROW, 30.0, 42.0, tag)


# ---------------------------------------------------------------------------
# 6. LAY SURFACES, GALLERIES, HOTEL, ICE TUNNEL, SKI JUMP, BRIDGES & POLES
# ---------------------------------------------------------------------------
surface(w, trunk, 0.0, 40.0, kind="snow", step=6.0, far=24.0)
for a, b in pieces(trunk, 40.0, 260.0):
    s = steps(a, b, 8.0)
    n = len(s)
    strip(w, trunk, s, np.c_[np.full(n, -5.0), np.zeros(n)], np.c_[np.full(n, 5.0), np.zeros(n)],
          "water_oil", ROAD | WET, ALWAYS, ("road", "Pass", round(a, 1)), size=(16.0, 16.0))
tunnel(w, trunk, 0.0, 280.0, wall="tunnel_wall", roof="tunnel_roof", colour=(140, 210, 255), power=26.0)
for s in np.arange(56.0, 250.0, 24.0):
    for side in (-1, 1):
        box(w, trunk.place(s, side * 4.5, 0.7), (0.25, 0.25, 1.4), trunk.line.at(s)[1],
            "post", tag=("road", "Pass", round(np.floor(s / PIECE) * PIECE, 1)), layer=NEAR, bottom=False)
surface(w, trunk, 260.0, 560.0, kind="asphalt", wet=True, step=6.0, far=24.0)

special_spans = [
    (0.0, 560.0),
    (s_hotel_a, s_hotel_b),
    (s_ice_a, s_ice_b),
    (s_jump_a, s_jump_lip),
    (s_station3 - 420.0, s_station3 - 180.0),
]
for a, b in open_stretches(trunk, *special_spans):
    surface(w, trunk, a, b, kind="snow", step=8.0, far=32.0)
surface(w, trunk, s_hotel_a, s_hotel_b, kind="wood_deck", wet=True, step=6.0, far=24.0, lanes=1)
surface(w, trunk, s_ice_a, s_ice_b, kind="ice", wet=True, step=6.0, far=24.0, lanes=1)
surface(w, trunk, s_jump_a, s_jump_lip, kind="wood_deck", step=6.0, far=24.0, lanes=1)
surface(w, trunk, s_station3 - 420.0, s_station3 - 180.0, kind="ice", wet=True, step=6.0, far=24.0, lanes=1)

# Galleries (including long mid-hairpin Gallery 0!), Hotel, Ice Tunnel, Ski Jump
build_gallery(trunk, s_gal0_a, s_gal0_b, window_side=-1)
build_gallery(trunk, s_gal1_a, s_gal1_b, window_side=1)
build_gallery(trunk, s_gal2_a, s_gal2_b, window_side=1)
build_hotel(trunk, s_hotel_a, s_hotel_b, s_hotel_mid)
build_ice_tunnel(trunk, s_ice_a, s_ice_b)
build_ski_jump(trunk, s_jump_a, s_jump_lip, s_jump_gap_b)

trunk.free.append((s_terrace_a - 6.0, s_terrace_b + 12.0, "jump"))
trunk.free.append((s_jump_lip - 6.0, s_jump_gap_b + 12.0, "jump"))
trunk.free.append((s_hotel_a - 4.0, s_hotel_b + 4.0, "hotel"))

enclosed = [(0.0, 280.0), (s_gal0_a, s_gal0_b), (s_gal1_a, s_gal1_b), (s_gal2_a, s_gal2_b),
            (s_hotel_a, s_terrace_b), (s_ice_a, s_ice_b), (s_jump_a, s_jump_gap_b)]
# Keep the raised bank off parallel approaches, including the flare
# at each end where the side road and the trunk share a wider surface.
mouths = [(s_mid_join - 8, s_mid_join + 144), (s_hp_top_north - 144, s_hp_top_north + 8),
          (s_desc_join - 8, s_desc_join + 152), (s_foot - 212, s_foot + 32)]
for start, end in mule_entries:
    mouths.extend(((start - 10, start + 82), (end - 82, end + 10)))
for a, b in open_stretches(trunk, *enclosed, *mouths):
    beside(w, trunk, -1, [("snow_field", 3.0, 0.8, 12.0)], a, b, step=18.0, far=48.0)
for a, b in open_stretches(trunk, *enclosed):
    beside(w, trunk, 1, [("snow_field", 2.8, -1.4, 12.0)], a, b, step=18.0, far=48.0)
    in_hp = (b > s_hp_start and a < s_hp_end)
    build_snow_poles(trunk, 1, a, b, every=34.0, lamp_step=2 if in_hp else 1)

# Warm golden lamps along the hairpins so lower switchbacks glow below without clipping snow to white
# Leave the left verge open where the first shortcut rejoins the trunk.
merge = mule_entries[0][1]
for start, end in ((s_hp_start, merge - 70), (merge + 20, s_hp_end)):
    lamps(w, trunk, side=-1, every=100.0, s0=start, s1=end, height=7.5, arm=2.2,
          colour=(255, 185, 95), reach=24.0, power=34.0)


# Cable Car Station terminal & overhead cable pylons (gondolas drawn dynamically in r_pass.c)
p_cab, ah_cab, _, rt_cab = trunk.line.at(s_cable)
box(w, trunk.place(s_cable, -12.0, 4.5), (16.0, 8.0, 9.0), ah_cab,
    ("concrete", "roof_tile"), tag=("cable",), flags=WINDOWS)
for sx in (-10.0, 10.0):
    box(w, trunk.place(s_cable + 28.0, sx, 7.5), (1.2, 1.2, 15.0), ah_cab, "crane_steel",
        tag=("cable",), flags=CLEAR, bottom=False)
    w.lamp(trunk.place(s_cable + 28.0, sx, 14.5), (255, 90, 60), 0.55, LAMP_BLINKS, 22.0, 26.0, ("cable",))

# Summit weather beacon (flash-reactive #6: style=6)
old_style = w.style
w.style = 6
box(w, trunk.place(s_summit, -11.0, 7.0), (0.8, 0.8, 14.0), trunk.line.at(s_summit)[1],
    "crane_steel", tag=("summit_mast",), flags=CLEAR, bottom=False)
w.lamp(trunk.place(s_summit, -11.0, 14.2), (255, 240, 180), 0.9, LAMP_BLINKS, 42.0, 56.0, ("summit_mast",))
w.style = old_style
w.thing("lights", trunk, s_summit, name="summit_beacon", p=(6, 1))

# Three Old Mule Road shortcuts (cobbles, stone walls, warm entrance lanterns)
for idx_m, mr in enumerate(mules):
    surface(w, mr, kind="cobbles", step=8.0, far=28.0, lanes=1)
    beside(w, mr, -1, [("wall_low", 0.5, 1.0, 6.0)], 8, -8, step=6, far=36.0)
    beside(w, mr, 1, [("wall_low", 0.5, 1.0, 6.0)], 8, -8, step=6, far=36.0)
    for sm in (18.0, mr.length - 18.0):
        w.lamp(mr.place(sm, 0.0, 4.2), (255, 175, 75), 0.45, 0, 22.0, 32.0, ("mule", idx_m))

# Stag meeting guide lantern at Mule 1 entrance (style=8, starts dark, lit only when told by r_pass.c)
old_style = w.style
w.style = 8
w.lamp(mules[0].place(10.0, 0.0, 3.6), (255, 220, 145), 0.65, 0, 28.0, 44.0, ("stag_guide",))
w.style = old_style
w.thing("lights", trunk, mule_entries[0][0], name="pass_stag", p=(8, 2))

# Two weathered `paint_seven_arrow` boards (shared kit.street.seven) at secret / off-route entries:
#   1. Entry of Mule 2 (cobbled shortcut holding Cassette 9)
#   2. Entry of Missing Viaduct (Wing route to Cassette 10, Paint 6, and Old-Lamps Ring exit)
seven(w, trunk, mule_entries[1][0] - 18.0, mule_sides[1])
seven(w, trunk, s_via_out - 18.0, 1)

# High Bridge & Valley Link
surface(w, mid_link, kind="snow", step=8.0, far=28.0)
bridge(w, mid_link, 120.0, mid_link.length - 120.0, piers=64.0,
       ground=lambda x, y: float(base_height(x, y)), rails=True)
build_snow_poles(mid_link, 1, 100, mid_link.length - 100, every=30.0)

surface(w, low_link, kind="snow", step=8.0, far=28.0)
bridge(w, low_link, 160.0, low_link.length - 160.0, piers=72.0,
       ground=lambda x, y: float(base_height(x, y)), rails=True)
build_snow_poles(low_link, 1, 100, low_link.length - 100, every=30.0)

# Missing-Arch Viaduct (lip + gap requires Wing!) + exposed buttresses & hanging broken rails
surface(w, viaduct, 0.0, s_gap, kind="concrete", step=8.0, far=28.0)
surface(w, viaduct, s_gap_b, s_old_a, kind="concrete", step=8.0, far=28.0)
bridge(w, viaduct, 140.0, s_gap, piers=56.0, ground=lambda x, y: float(base_height(x, y)), rails=True)
bridge(w, viaduct, s_gap_b, s_old_a - 40.0, piers=56.0, ground=lambda x, y: float(base_height(x, y)), rails=True)
# Exposed stone buttresses jutting outside the deck and broken hanging rails along the gorge
for s_b in np.arange(200.0, s_old_a - 60.0, 72.0):
    if s_gap - 12.0 <= s_b <= s_gap_b + 12.0:
        continue
    ah_v = viaduct.line.at(s_b)[1]
    tag_v = ("road", viaduct.name, round(np.floor(s_b / PIECE) * PIECE, 1))
    for side_v in (-1, 1):
        box(w, viaduct.place(s_b, side_v * 6.2, -3.5), (3.2, 2.8, 9.0), ah_v, "concrete", tag=tag_v, layer=NEAR)
    # Periodic bent/hanging rail section overlooking the deep chasm
    if int(s_b) % 144 < 72:
        box(w, viaduct.place(s_b + 18.0, 5.2, -0.4), (9.0, 0.35, 1.0), ah_v, "crane_steel",
            tag=tag_v, layer=NEAR, up=(0.0, 0.45, 0.89))
# Broken concrete pier stubs framing both sides of the missing arch
for s_stub in (s_gap - 3.0, s_gap_b + 3.0):
    ah_v = viaduct.line.at(s_stub)[1]
    for side_v in (-1, 1):
        box(w, viaduct.place(s_stub, side_v * 5.6, 0.8), (2.4, 2.0, 4.6), ah_v, "concrete",
            tag=("via_stub",), layer=NEAR)
# Two pairs of planks for whoever creeps, as on the bridge by the sea.
for x_p in (-4.0, 4.0):
    for off_p in (-0.8, 0.8):
        q0_p, q1_p = viaduct.place(s_gap - 1.0, x_p + off_p, 0.06), viaduct.place(s_gap_b + 1.0, x_p + off_p, 0.06)
        box(w, (q0_p + q1_p) / 2, (float(np.linalg.norm(q1_p - q0_p)), 0.55, 0.14), q1_p - q0_p, "wood_deck", ("planks", 0))
viaduct.free.append((s_gap - 8.0, s_gap_b + 8.0, "gap"))
old_style = w.style
w.style = 4
for s in np.arange(s_gap_b + 6.0, s_gap_b + 130.0, 30.0):
    for side in (-1, 1):
        w.lamp(viaduct.place(s, side * 4.8, 3.8), (130, 235, 255), 0.72, LAMP_ROW, 34.0, 48.0, ("via_far",))
w.style = old_style
w.thing("lights", viaduct, s_gap - 40.0, name="viaduct_lights", p=(4, 1))
for a, b in pieces(viaduct, s_old_a, viaduct.length):
    s = steps(a, b, 8.0)
    n = len(s)
    strip(w, viaduct, s, np.c_[np.full(n, -4.5), np.zeros(n)], np.c_[np.full(n, 4.5), np.zeros(n)],
          "old_lane", ROAD | OLD | GLOW, ALWAYS, ("old_ring", round(a, 1)), size=(9.0, 4.0))
for s in np.arange(s_old_a + 15.0, viaduct.length - 10.0, 30.0):
    w.lamp(viaduct.place(s, 4.8, 4.5), (255, 220, 140), 0.55, LAMP_ROW, 24.0, 32.0, ("old_ring",))

# ---------------------------------------------------------------------------
# 7. LUMINOUS CITY FLOOR FAR BELOW (`city_below`, 256 m tiles) + FILM 5
# ---------------------------------------------------------------------------
# Tile luminous city lights far across the southern valley floor (256 m texel repeat
# in FAR layer so distant valley lights shine from upper hairpins at minimal cost).
tile = 512.0
for ix in range(-2, 2):
    for iy in range(2):
        x0_c = ix * tile
        y0_c = -1150.0 - (iy + 1) * tile
        z_c = 8.0
        c_pts = [
            (x0_c,        y0_c,        z_c),
            (x0_c,        y0_c + tile, z_c),
            (x0_c + tile, y0_c + tile, z_c),
            (x0_c + tile, y0_c,        z_c),
        ]
        w.face(c_pts, [(0, 256), (0, 0), (256, 0), (256, 256)], "city_below", GLOW, FAR, ("city_valley", ix, iy))

# Film 5 mounted on the opposing western cliff face (128 m x 72 m, facing east toward the hairpins!)
w.group = "film_5"
film_wall(w, (-420.0, 460.0, 212.0), (-1.0, 0.0, 0.0), 128.0, 72.0)
w.group = None
w.thing("film", trunk, near_pt(trunk, (40, 460), s_hp_start, s_hp_end), name="film_5", p=(5, 1100))

# ---------------------------------------------------------------------------
# 8. LAY ALPINE TERRAIN (snow, black rock, ice; coarser far grid for high fps)
# ---------------------------------------------------------------------------
def paint_pass(x, y, z, steep):
    if steep > 0.54:
        return "ice_wall" if z > 295.0 else "rock_black"
    if steep > 0.35:
        return "ice_wall" if z > 295.0 else "rock"
    return "snow_field"


def bank_spacing(road, a, b):
    """Follow each tight mule track into the hairpin without cutting across it."""
    if road in mules or road == low_link or road == mid_link:
        return 7
    return 12 if road == trunk and (a < 3900 or b > 12000) else 28


# Where a drift falls away from the outside rail, keep a shelf of
# snow over the last few metres of shoulder and fold it into the rock.
for side, a, b in ((-1, 4700, 4752), (-1, 13980, 14008), (-1, 14174, 14211), (1, 13610, 13648)):
    beside(w, trunk, side, [(None, .25, -.6, 1), ("snow_field", 6.4, -2.1, 12),
                            ("rock_black", .55, -4.0, 8)], a, b, step=7, far=14)


fit_verges(w, ("snow_field", "rock_black"))
land.lay(paint_pass, reach=26.0, cell=bank_spacing, mid_reach=110.0, far_cell=120.0, far_reach=440.0)


def fir(p, width, height, tag, turn=0):
    """Sink the trunk into the hillside after cutting the switchbacks."""
    z = land.ground.at(*p[:2])
    if z is not None:
        cross(w, (*p[:2], z-.3), width, height, "fir", tag=tag, layer=NEAR, turn=turn)


build_hairpin_landmarks()
# Sparse alpine fir clusters near lower/mid slopes, merged into existing road chunks
rng = w.random
for s in np.arange(320.0, s_hp_end, 130.0):
    for side in (-1, 1):
        if rng.random() > 0.45:
            continue
        offset = 11.0 + rng.uniform(2.0, 8.0)
        if side < 0 and any(a <= s <= b for a, b in mouths):
            offset += 9
        p_t = trunk.place(s, side * offset, -0.3)
        fir(p_t, 6.0, 10.0, ("road", "Pass", round(np.floor(s / PIECE) * PIECE, 1)),
            turn=float(rng.uniform(0, 90)))

# ---------------------------------------------------------------------------
# 9. THREE PETROL STATIONS, GATES, EXITS, FINDS, TRAFFIC, AND VEIT'S ROUND
# ---------------------------------------------------------------------------
build_station(trunk, 410.0, 1, "station_1", dark=False)
build_station(trunk, s_cable - 20.0, 2, "station_2", dark=True, style_id=1)
build_station(trunk, s_station3, 3, "station_3", dark=False)

# City Snow Gate at Exit 2 (opens automatically once Veit is beaten)
s_snow_gate = trunk.length - 120.0
w.group = "snow_gate"
_, _, up_gate, right_gate = trunk.frame(s_snow_gate)
for x_gate, board_gate in ((-3.4, "paint_closed_3"), (0.0, "barrier_board"), (3.4, "paint_closed_2")):
    for way_gate in (1, -1):                                      # its letters read the right way round from either side
        _panel(w, trunk.place(s_snow_gate - .06 * way_gate, x_gate, 1.45), right_gate * way_gate, up_gate, 3.3, 2.5, board_gate,
               flags=GLOW)
w.lamp(trunk.place(s_snow_gate, 0.0, 3.2), (255, 70, 50), 0.65, LAMP_BLINKS, 22.0, 30.0)
w.group = None
w.block(trunk, s_snow_gate, 0.6, 0.0, 5.2, 0.0, 3.2, kind="hard", thing="snow_gate")
w.thing("gate", trunk, s_snow_gate, name="snow_gate", p=(0, 0, 350, 12))

# Rusted mesh gate beside Gallery 1 guarding Valve 5 (opened by Shunt)
s_mesh = s_gal1_a - 35.0
w.group = "mesh_valve"
box(w, trunk.place(s_mesh, -6.2, 1.3), (0.5, 3.2, 2.6), trunk.line.at(s_mesh)[1], "fence_mesh", flags=CLEAR | BOTH)
w.group = None
w.block(trunk, s_mesh, 0.4, -6.2, 1.8, 0.0, 2.6, kind="mesh", thing="mesh_valve")
w.thing("gate", trunk, s_mesh, x=-6.2, name="mesh_valve", p=(4, 2, 0, 6))

# Starts and Exits (matching design/world.md)
w.thing("start", trunk, 80.0, name="from_flats", p=(1,))
w.thing("start", trunk, trunk.length - 70.0, name="from_city", yaw=180, p=(2,))
w.thing("start", viaduct, viaduct.length - 70.0, name="from_ring", yaw=180, p=(3,))
w.thing("start", trunk, 360.0, name="foot_test", p=(0,))

w.thing("exit", trunk, 12.0, name="to_flats", p=(3, 2))
w.thing("exit", trunk, trunk.length - 12.0, name="to_city", p=(1, 4))
w.thing("sign", viaduct, s_gap - 26.0, p=(4,))
w.thing("exit", viaduct, viaduct.length - 12.0, name="to_ring", p=(6, 2))

# Collectibles (matching design/world.md: Cassettes 9 & 10, Lamp 4, Valve 5, Paint 6, Postcard 5)
w.thing("pick", mules[1], mules[1].length * 0.5, name="tape_pass", p=(0, 9))
w.thing("pick", viaduct, s_gap_b + 120.0, name="tape_gallery", p=(0, 10))
w.thing("pick", trunk, s_summit, x=-3.6, name="lamp_4", p=(1, 4))
w.thing("pick", trunk, s_mesh + 10.0, x=-6.2, name="valve_5", p=(2, 5))
w.thing("pick", viaduct, s_old_a - 40.0, x=2.0, name="paint_6", p=(3, 6))
w.thing("pick", trunk, s_hotel_b + 3.0, x=-3.2, name="postcard_5", p=(4, 5))

# Title trigger, ambient sound hums, traffic, photographer, and Kit on moped
w.thing("title", trunk, 340.0, p=(4,))
w.thing("sound", trunk, s_gal1_b + 120.0, name="wind_ledge", p=(8, 300))
w.thing("traffic", trunk, 900.0, p=(0, 0, 18, 0, 0, 3))
# Photographer on a wooden scaffold beside the Ski Jump apex (condition 1: in the air;
# camera sits west, level with the airborne car, framing the glowing jump & valley/city_below behind!)
PHOTO_S = s_jump_lip + 15.0
PHOTO_X = 12.4
PHOTO_H = 1.6
box(w, trunk.place(PHOTO_S, PHOTO_X, PHOTO_H - 0.15), (3.4, 2.8, 0.3), trunk.line.at(PHOTO_S)[1],
    "wood_deck", ("photo_scaffold", 0))
for ds in (-1.4, 1.4):
    for dx in (-1.1, 1.1):
        qp = trunk.place(PHOTO_S + ds, PHOTO_X + dx, PHOTO_H - 0.2)
        zg = float(land.height(qp[0], qp[1]))
        h_leg = max(2.0, qp[2] - zg)
        box(w, (qp[0], qp[1], (qp[2] + zg) * 0.5), (0.18, 0.18, h_leg), trunk.line.at(PHOTO_S)[1],
            "wood_deck", ("photo_scaffold", 0))
w.thing("photo", trunk, PHOTO_S, x=PHOTO_X, h=PHOTO_H, name="photo_4", p=(4, 1, 0, 2600, 0))
# Kit on moped standing at the Summit Over Clouds overlook (single lamp visible down the road)
w.thing("figure", trunk, s_summit - 65.0, x=-5.6, h=0.1, name="moped.pass", yaw=175, p=(0, 0, 2))

# Rival 5: Veit — waits at the Summit Over the Clouds, leads the hunt round the Pass!
w.thing("rival", trunk, s_summit + 40.0, x=2.8, name="veit", p=(5, 0))
follow_pts = [
    (trunk, s_summit + 20.0),      # Pass.9 (Summit -> Ski Jump)
    (trunk, s_station3),           # Pass.10 (West Ridge Descent)
    (low_link, 200.0),             # Valley_Link (back to foot)
    (trunk, s_hp_start + 120.0),   # Pass.1 (HP 1..2)
    (mules[0], 60.0),              # Mule_1 (Shortcut 1 inside HP 3)
    (trunk, hp_s[3] + 100.0),      # Pass.3 (Gallery 0 -> HP 4 -> HP 5)
    (mules[1], 60.0),              # Mule_2 (Shortcut 2 inside HP 6)
    (trunk, hp_s[6] + 100.0),      # Pass.5 (HP 7 -> HP 8)
    (mules[2], 60.0),              # Mule_3 (Shortcut 3 inside HP 9)
    (trunk, hp_s[9] + 100.0),      # Pass.7 (HP 10 -> HP 11)
    (trunk, s_gal1_a + 120.0),     # Pass.8 (Avalanche Galleries)
]
for idx_f, (rf, sf) in enumerate(follow_pts):
    w.thing("follow", rf, sf, p=(idx_f + 1,))


from kit.stretch import stretch
stretch(w, 9, (trunk, 695, 4420))
stretch(w, 10, (trunk, 9460, trunk.length-168))
w.write("build/pass.raw")
