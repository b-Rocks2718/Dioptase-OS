"""THE FLATS: a wide starlit salt lake, lit silhouettes far apart, a convoy on the rim.

East-west across the centre runs Pan, an uncut EDGE_WIDE salt flat (256 m across) paved in
24 m tiled salt_wet (FACE_ROAD | FACE_WET, ready for the post-rain sky mirror), holding
the parked lit train carriage, the uplit wood of thirty white salt pillars, the 90 m
seven-lamp red radio mast, the burning-barrel playground, and the fire-lit plane wreck
showing film 4 (with an upside-down mirror screen below it after the rain). SaltRim
completes a 7.4 km wide salt circuit lined with lone lit phone boxes, two glowing caravans
with lines of washing and waving figures, a parked lit locomotive, and an uplit fuel tower,
meeting HarbourRd (west), CityRd (east), the flooded Gallery to the Pass (north, requiring
the skirt), and the 40-arch Aqueduct. Along the south run OldRoad (telegraph poles &
Station 1), the 2 km sunken concrete Canal, and SaltRamp.
"""
import numpy as np
from kit import *
from kit.terrain import fit_verges

w = World("flats", horizon=3, dusk=(260, 5), dawn=(75, 5), seed=41)
bumps = noise(17, 320.0, 4)
fine = noise(31, 48.0, 2)


def nearest(r, x, y):
    """Metres along road `r` closest to map point (x, y)."""
    return float(r.line.d[np.argmin(np.sum((r.line.p[:, :2] - [x, y]) ** 2, axis=1))])


def quad_panel(mid, right, up, wide, high, tex, flags=BOTH, layer=ALWAYS, tag=None, uv=(128, 128), style=None):
    """Add a centred rectangular face oriented by (right, up) with explicit texel extents."""
    p = np.asarray(mid, float)
    rx = np.asarray(right, float) * (wide * 0.5)
    uz = np.asarray(up, float) * (high * 0.5)
    u, v = uv
    w.face([p - rx - uz, p - rx + uz, p + rx + uz, p + rx - uz],
           [(0, v), (0, 0), (u, 0), (u, v)], tex, flags, layer, tag, style=style)


# --- 1. Wide salt lake circuit (Pan + SaltRim) ---
# Pan: 2.4 km dead-straight uncut EDGE_WIDE salt flat across the centre (256 m wide, +/-128 m).
pan = w.road("Pan", [(-1200, 0, 0), (1200, 0, 0)],
             width=156, lanes=0, ground="salt", sides=("soft", "soft"), bank=0)
pan.widen(-1, 140, 2260, 50, soft=160)
pan.widen(1, 140, 2260, 50, soft=160)

north_loop = w.road("SaltRim", [
    pan.end.out(0),
    (1760, 0, 0, 240),
    (1760, 1020, 0, 240),
    (-1760, 1020, 0, 240),
    (-1760, 0, 0, 240),
    pan.at(0).into(0),
], width=156, lanes=0, ground="salt", sides=("soft", "soft"), bank=0)

# --- 2. Regional portals (Harbour west, City east, Pass flooded gallery north) ---
s_west = nearest(north_loop, -1760, 480)
harbour_in = w.road("HarbourRd", [
    (-2460, 620, 14),
    (-2040, 620, 8, 90),
    (-1844, 620, 0, 50),
    north_loop.at(s_west).into(84),
], width=12, lanes=3, ground="asphalt", sides=("rail", "rail"), bank=0)

s_east = nearest(north_loop, 1760, 480)
city_in = w.road("CityRd", [
    (2460, 340, 14),
    (2040, 340, 8, 90),
    (1844, 340, 0, 50),
    north_loop.at(s_east).into(84),
], width=12, lanes=3, ground="asphalt", sides=("rail", "rail"), bank=0)

s_north_pass = nearest(north_loop, 0, 1020)
pass_road = w.road("Gallery", [
    north_loop.at(s_north_pass).out(84),
    (-180, 1104, 0, 60),
    (-180, 1440, 0, 90),
    (-180, 1880, 15),
], width=12, lanes=2, ground="concrete", sides=("wall", "wall"), bank=0)
# Flooded water stretch inside the stone gallery (requires PART_SKIRT and > 38 m/s).
pass_road.ground("water", 220, 460)
pass_road.room("tunnel", 210, 470)
pass_road.free.append((200, 480, "gallery"))

# --- 3. Elevated 40-arch Aqueduct + rubble ramps across the northern salt ---
s_aqua_in = nearest(north_loop, 960, 1020)
s_aqua_out = nearest(north_loop, -960, 1020)
aqueduct = w.road("Aqueduct", [
    north_loop.at(s_aqua_in).out(-82),
    (760, 938, 0, 55),
    (680, 680, 14, 70),
    (460, 620, 14, 90),
    (-460, 620, 14, 90),
    (-680, 680, 14, 70),
    (-760, 938, 0, 55),
    north_loop.at(s_aqua_out).into(-82),
], width=8, lanes=2, ground="concrete", sides=("rail", "rail"), bank=0)
aqueduct.ground("gravel", 0, 260)
aqueduct.ground("gravel", aqueduct.length - 260, aqueduct.length)
aqueduct.free.append((220, aqueduct.length - 220, "bridge"))
aqueduct.side(-1, "drop", aqueduct.length - 560, aqueduct.length - 440)

# --- 4. Southern telegraph-pole OldRoad, 2 km sunken concrete Canal, and SaltRamp ---
old_road = w.road("OldRoad", [
    harbour_in.at(240).out(11),
    (-2040, 609, 8, 55),
    (-1960, -340, 0, 140),
    (-1440, -560, 0, 180),
    (1440, -560, 0, 180),
    (1960, -560, 0, 160),
    (2380, -340, 0, 140),
    (2380, 329, 11.4, 55),
    city_in.at(240).into(-11),
], width=10, lanes=2, ground="gravel", sides=("soft", "soft"), bank=0)

s_can_w = nearest(old_road, -1100, -560)
s_can_e = nearest(old_road, 1100, -560)
canal = w.road("Canal", [
    old_road.at(s_can_w).out(9.5),
    (-940, -569.5, 0, 50),
    (-880, -760, -2.6, 55),
    (880, -760, -2.6, 55),
    (940, -569.5, 0, 50),
    old_road.at(s_can_e).into(9.5),
], width=9, lanes=2, ground="concrete", sides=("wall", "wall"), bank=0)

s_ramp_w = nearest(old_road, -360, -560)
s_ramp_e = nearest(old_road, 360, -560)
salt_ramp = w.road("SaltRamp", [
    old_road.at(s_ramp_w).out(-9),
    (-180, -551, 0, 45),
    (-120, -420, 0, 50),
    (0, -420, 6.2, 50),
    (120, -420, 0, 50),
    (180, -551, 0, 45),
    old_road.at(s_ramp_e).into(-9),
], width=8, lanes=1, ground="salt", sides=("soft", "soft"), bank=0)


# --- 5. Road paving (salt at 24 m repeat with FACE_ROAD | FACE_WET for headlights & sky mirror!) ---
def salt_surface(r, piece_len=96.0, step=48.0, far=96.0, tex="salt", tile_m=24.0):
    """Lay world-UV-aligned 24 m salt crust quads over wide salt roads (headlamp & mirror ready)."""
    for a, b in pieces(r, 0, None, long=piece_len):
        edge = next(e for e in r.edges() if e[0] - 1e-6 <= (a + b) / 2 <= e[1] + 1e-6)
        s_n = steps(a, b, step)
        s_f = steps(a, b, far)
        ln, rn = r.halves(s_n, edge)
        lf, rf = r.halves(s_f, edge)
        max_w = float(max(ln.max(), rn.max()))
        band_max = 66.0 if piece_len >= 90.0 else 78.0
        nb_near = max(1, int(np.ceil((2.0 * max_w) / band_max)))
        for layer, sv, lv, rv, nb in ((NEAR, s_n, ln, rn, nb_near), (FAR, s_f, lf, rf, 1)):
            for bi in range(nb):
                f0, f1 = bi / nb, (bi + 1) / nb
                tag = ("salt", r.name, round(a), bi)
                x0 = -lv + (lv + rv) * f0
                x1 = -lv + (lv + rv) * f1
                p = r.place(sv, x0)
                q = r.place(sv, x1)
                for i in range(len(sv) - 1):
                    c = [p[i], p[i + 1], q[i + 1], q[i]]
                    uv = [(pt[0] * 128.0 / tile_m, pt[1] * 128.0 / tile_m) for pt in c]
                    w.face(c, uv, tex, ROAD | WET, layer, tag)


salt_surface(pan, piece_len=96.0, step=48.0, far=96.0, tex="salt", tile_m=24.0)
salt_surface(north_loop, piece_len=86.0, step=43.0, far=86.0, tex="salt", tile_m=24.0)
salt_surface(salt_ramp, piece_len=48.0, step=8.0, far=24.0, tex="salt", tile_m=12.0)
beside(w, salt_ramp, -1, [("salt", 7.0, -3.4, 12.0)], 140, salt_ramp.length - 140, step=12.0, far=36.0)
beside(w, salt_ramp, 1, [("salt", 7.0, -3.4, 12.0)], 140, salt_ramp.length - 140, step=12.0, far=36.0)
# Art review #1: pair of white threshold bars before the rise (both ends) + outside reflector nails!
for base_s in (235.0, salt_ramp.length - 241.0):
    for ds in (0.0, 4.5):
        bp, bf, bu, br = salt_ramp.frame(base_s + ds)
        quad_panel(bp + bu * 0.06, bf, br, 1.3, 7.6, "stop_line", flags=GLOW | BOTH, layer=ALWAYS, tag=("ramp_mark", round(base_s)), uv=(64, 128))
for s in np.arange(140.0, salt_ramp.length - 120.0, 36.0):
    w.lamp(salt_ramp.place(float(s), -4.15, 0.28), (255, 220, 135), 0.28, 0, 8.0, 10.0, tag=("ramp_nail", round(s / 120)))

# Regional entry asphalt roads + rails (gapped cleanly at OldRoad junctions s=240!) + sparse sodium lamps.
for r, gap_side in ((harbour_in, 1), (city_in, -1)):
    surface(w, r, step=8.0)
    # OldRoad climbs beside the city approach and shares this verge.
    beside(w, r, -1, [("verge", 2.0, -0.4, 4.0)], 240 if r is city_in else 0, step=12.0, far=64.0)
    beside(w, r, 1, [("verge", 2.0, -0.4, 4.0)], step=12.0, far=64.0)
    for side in (-1, 1):
        if side == gap_side:
            rail(w, r, side, 0, 200)
            rail(w, r, side, 285, r.length - 60)
        else:
            rail(w, r, side, 0, r.length - 60)
    lamps(w, r, side=-gap_side, every=60.0, s0=30, s1=r.length - 90, height=8.0, reach=26.0, power=55.0)

# Flooded stone Gallery to the Pass: dry concrete ends + wet water floor + open stone arcade!
surface(w, pass_road, 0, 220, kind="concrete", wet=True, step=8.0)
surface(w, pass_road, 460, None, kind="concrete", wet=True, step=8.0)
for a, b in pieces(pass_road, 220, 460, long=48.0):
    tag = ("gal_water", round(a))
    for layer, step in ((NEAR, 8.0), (FAR, 24.0)):
        sv = steps(a, b, step)
        p = pass_road.place(sv, -6.0)
        q = pass_road.place(sv, 6.0)
        for i in range(len(sv) - 1):
            c = [p[i], p[i + 1], q[i + 1], q[i]]
            uv = [(pt[0] * 128.0 / 12.0, pt[1] * 128.0 / 12.0) for pt in c]
            w.face(c, uv, "salt_wet", ROAD | WET, layer, tag)

for a, b in pieces(pass_road, 210, 470, long=48.0):
    tag = ("gallery", round(a))
    for layer, step in ((NEAR, 10.0), (FAR, 25.0)):
        sv = steps(a, b, step)
        for side in (-1, 1):
            lo = pass_road.place(sv, side * 6.3, 0.0)
            hi = pass_road.place(sv, side * 6.3, 5.8)
            for i in range(len(sv) - 1):
                span = sv[i + 1] - sv[i]
                u1 = span * 128.0 / 5.0
                c = [lo[i], hi[i], hi[i + 1], lo[i + 1]] if side > 0 else [lo[i + 1], hi[i + 1], hi[i], lo[i]]
                w.face(c, [(0, 128), (0, 0), (u1, 0), (u1, 128)], "gallery", CLEAR | BOTH, layer, tag)
        rl = pass_road.place(sv, -6.6, 5.8)
        rr = pass_road.place(sv, 6.6, 5.8)
        for i in range(len(sv) - 1):
            span = sv[i + 1] - sv[i]
            w.face([rl[i], rl[i + 1], rr[i + 1], rr[i]],
                   [(0, 0), (0, span * 32.0), (13.2 * 32.0, span * 32.0), (13.2 * 32.0, 0)],
                   "concrete", BOTH, layer, tag)
        # Art review #3: thin luminous ice-blue guide line under the dark bays so road/roof never fuse into black!
        for side in (-1, 1):
            gl0 = pass_road.place(sv, side * 6.08, 0.18)
            gl1 = pass_road.place(sv, side * 6.08, 0.38)
            for i in range(len(sv) - 1):
                c = [gl0[i], gl1[i], gl1[i + 1], gl0[i + 1]] if side > 0 else [gl0[i + 1], gl1[i + 1], gl1[i], gl0[i]]
                w.face(c, [(0, 64), (0, 0), (64, 0), (64, 64)], "ice", GLOW | BOTH, layer, tag)
for s in np.arange(235, 455, 45.0):
    w.lamp(pass_road.place(s, 0.0, 5.3), (185, 225, 255), 0.36, LAMP_ROW, 24.0, 44.0, tag=("gallery", round(np.floor(s / 48) * 48)))

# Flash #6: Flooded gallery entrance beacons (wake on headlight flash!).
w.style = 205
for side in (-1, 1):
    w.lamp(pass_road.place(206, side * 6.4, 5.2), (160, 235, 255), 0.65, 0, 24.0, 48.0, tag=("gal_flash", 0))
w.style = 0
w.thing("lights", pass_road, 206, 0.0, 3.0, name="gallery_lamps", p=(205, 1))

# --- 6. Southern OldRoad (telegraph poles + Station 1) & sunken 2 km Canal ---
surface(w, old_road, kind="gravel", step=8.0, far=32.0)
beside(w, old_road, -1, [("verge", 1.8, -0.25, 4.0)], step=16.0, far=96.0)
beside(w, old_road, 1, [("verge", 1.8, -0.25, 4.0)], step=16.0, far=96.0)
s_st1 = nearest(old_road, -620, -560)
poles(w, old_road, -1, 460, s_st1 - 50, every=64.0, off=2.4, tex="pole", size=(6.0, 10.0))
# Carry the line on the south verge where the old road shares both ramp mouths.
for start, end, side in ((s_st1 + 50, s_ramp_w - 32, -1), (s_ramp_w, s_ramp_e, 1),
                         (s_ramp_e + 32, old_road.length - 460, -1)):
    poles(w, old_road, side, start, end, every=64.0, off=2.4, tex="pole", size=(6.0, 10.0))

surface(w, canal, kind="concrete", wet=True, step=8.0, far=24.0)
wall(w, canal, -1, 110, canal.length - 110, height=3.0, tex="concrete", off=0.1, step=16.0, far=48.0)
wall(w, canal, 1, 110, canal.length - 110, height=3.0, tex="concrete", off=0.1, step=16.0, far=48.0)
# A narrow line of pale mineral crust marks the high water level even
# between lamp pools. Keep it below the coping on both sides.
for a, b in pieces(canal, 110, canal.length - 110, long=96.0):
    sv = steps(a, b, 16.0)
    tag = ("canal_tide", round(a))
    for side in (-1, 1):
        t0 = canal.place(sv, side * 4.48, 1.62)
        t1 = canal.place(sv, side * 4.48, 1.74)
        for i in range(len(sv) - 1):
            c = [t0[i], t0[i + 1], t1[i + 1], t1[i]] if side > 0 else [t1[i], t1[i + 1], t0[i + 1], t0[i]]
            w.face(c, [(0, 32), (128, 32), (128, 0), (0, 0)], "salt", BOTH | GLOW, NEAR, tag)
for sc in (130.0, 250.0, 370.0, canal.length - 370.0, canal.length - 250.0, canal.length - 130.0):
    w.lamp(canal.place(float(sc), 4.35, 1.45), (255, 198, 92), 0.42, 0, 22.0, 32.0, tag=("canal_ref", round(sc / 200)))
for s in np.arange(180, canal.length - 180, 96.0):
    tag = ("canal_lamp", round(s / 96))
    w.lamp(canal.place(s, -4.4, 2.5), (255, 190, 110), 0.34, LAMP_ROW, 26.0, 42.0, tag=tag)

# --- 7. Two Petrol Stations visible from across the entire lake ---
st1_style = station(w, old_road, s_st1, 1, side=1, dark=False, name="station_1")
w.style = st1_style
w.lamp(old_road.place(s_st1 - 14, 9.5, 22.0), (255, 195, 85), 1.40, 0, 12.0, 6.0, tag=("station", "station_1"))
w.style = 0
w.thing("figure", old_road, s_st1 - 2, 7.6, 0.0, name="attendant.1", yaw=-90, p=(0, 100))

st2_style = station(w, pass_road, 130, 2, side=1, dark=True, name="station_2")
# The near forecourt support also stands on the straight rim below
# the junction. Here along points west and across points north.
forecourt, ahead, _, right = pass_road.frame(130)
foot = forecourt - ahead * 8 - right * (pass_road.half + 1.6)
w.block(north_loop, s_north_pass - foot[0], .4, foot[1] - 1020, .4, 0, 6)
w.style = st2_style
w.lamp(pass_road.place(116, 10.0, 22.0), (255, 195, 85), 1.40, 0, 12.0, 6.0, tag=("station", "station_2"))
w.style = 0
w.thing("figure", pass_road, 128, 8.2, 0.0, name="attendant.2", yaw=-90, p=(0, 100))

# --- 8. 40-Arch Aqueduct (with always-on base uplights + Flash #5 full bank) ---
surface(w, aqueduct, 0, 250, kind="gravel", step=8.0, far=24.0)
surface(w, aqueduct, 250, aqueduct.length - 250, kind="concrete", step=8.0, far=24.0)
surface(w, aqueduct, aqueduct.length - 250, None, kind="gravel", step=8.0, far=24.0)
rail(w, aqueduct, 1, 240, aqueduct.length - 240, height=0.85, tex="wall_low")
rail(w, aqueduct, -1, 240, aqueduct.length - 565, height=0.85, tex="wall_low")
rail(w, aqueduct, -1, aqueduct.length - 435, aqueduct.length - 240, height=0.85, tex="wall_low")
beside(w, aqueduct, -1, [("wall_low", 1.8, -2.2, 6.0)], 30, 210, step=16.0, far=36.0)
beside(w, aqueduct, 1, [("wall_low", 1.8, -2.2, 6.0)], 30, 210, step=16.0, far=36.0)
beside(w, aqueduct, -1, [("wall_low", 1.8, -2.2, 6.0)], aqueduct.length - 210, aqueduct.length - 30, step=16.0, far=36.0)
beside(w, aqueduct, 1, [("wall_low", 1.8, -2.2, 6.0)], aqueduct.length - 210, aqueduct.length - 30, step=16.0, far=36.0)

arch_s0, arch_s1 = 270.0, aqueduct.length - 270.0
arch_ss = np.linspace(arch_s0, arch_s1, 41)
for idx in range(40):
    sa, sb = float(arch_ss[idx]), float(arch_ss[idx + 1])
    sm = 0.5 * (sa + sb)
    tag = ("aqua_arch", idx // 5)
    p, fwd, up, rgt = aqueduct.frame(sm)
    span = sb - sa
    for side in (-1, 1):
        quad_panel(p + rgt * (side * 4.1) - up * 1.4, fwd * side, up, span, 2.8,
                   "concrete", flags=BOTH, layer=ALWAYS, tag=tag, uv=(span * 16.0, 48.0))
    if idx in (32, 33):
        foot = np.array([p[0], p[1], 1.1])
        box(w, foot, (5.0, 4.2, 2.2), fwd, "rock", tag=tag, layer=NEAR, bottom=False)
        continue
    pa, fa, ua, ra = aqueduct.frame(sa)
    h_pier = max(2.0, float(pa[2]))
    mid_pier = np.array([pa[0], pa[1], h_pier * 0.5])
    quad_panel(mid_pier, ra, [0, 0, 1], 7.4, h_pier, "concrete", flags=BOTH, layer=ALWAYS, tag=tag, uv=(128, h_pier * 24))
    quad_panel(mid_pier, fa, [0, 0, 1], 2.4, h_pier, "concrete", flags=BOTH, layer=NEAR, tag=tag, uv=(48, h_pier * 24))
    # Always-on warm uplight every 8 arches so the aqueduct silhouette glows across the dark salt!
    if idx % 8 == 4:
        w.lamp(np.array([pa[0], pa[1], 1.2]) - ra * 4.6, (255, 190, 105), 0.72, 0, 32.0, 46.0, tag=tag)

# Flash #5: Additional aqueduct arch uplights (wake on headlight flash!).
w.style = 204
for idx in range(2, 39, 6):
    pa = aqueduct.place(float(arch_ss[idx]), -4.8, -11.5)
    w.lamp(pa, (255, 200, 115), 0.75, 0, 30.0, 56.0, tag=("aqua_flash", idx // 12))
w.style = 0
w.thing("lights", aqueduct, 0.5 * (arch_s0 + arch_s1), 0.0, 0.0, name="aqueduct_lamps", p=(204, 1))

barrier(w, aqueduct, 0.5 * (arch_s0 + arch_s1) - 180.0, "aqua_boards", kind="boards")

# --- 9. The 90-Metre Seven-Lamp Red Radio Mast on Pan (tallest silhouette on the horizon!) ---
mast_s, mast_x = 1280.0, 68.0
mp, mf, mu, mr = pan.frame(mast_s, mast_x)
mast_tag = ("mast", 0)
box(w, mp + np.array([0, 0, 1.8]), (5.2, 5.2, 3.6), mf, "concrete", tag=mast_tag, layer=ALWAYS, bottom=False)
# 8 stacked skeletal steel lattice tiers rising 90 m into the starry sky!
for tier in range(8):
    z0 = 3.6 + tier * 10.8
    z1 = z0 + 10.8
    w0 = 5.0 - tier * 0.42
    for axis, layer in ((mr, ALWAYS), (mf, NEAR)):
        quad_panel(mp + np.array([0, 0, 0.5 * (z0 + z1)]), axis, [0, 0, 1], w0, 10.8,
                   "crane_steel", flags=CLEAR | BOTH, layer=layer, tag=mast_tag, uv=(128, 256))
# Seven bright pulsing red aircraft-warning lamps stacked up to 90.5 m!
for bz in (18.0, 30.0, 42.0, 54.0, 66.0, 78.0, 90.5):
    w.lamp(mp + np.array([0, 0, bz]), (255, 24, 18), 1.42, LAMP_BLINKS, 16.0, 8.0, tag=mast_tag)
# Strong always-on warm uplight at the foot of the mast so its base steel glows from 1+ km away!
w.lamp(mp + np.array([-4.2, -2.5, 1.2]), (255, 190, 95), 0.90, 0, 44.0, 84.0, tag=mast_tag)
w.lamp(mp + np.array([4.2, 2.5, 1.2]), (255, 190, 95), 0.78, 0, 40.0, 68.0, tag=mast_tag)
w.block(pan, mast_s, 2.6, mast_x, 2.6, 0.0, 90.0, kind="hard")

# Meeting 1 ("A hundred and four and a half"): warm broadcast hut nestled at the foot of the 90 m mast!
hut_s, hut_x = mast_s - 6.0, mast_x - 5.5
hp, hf, hu, hr = pan.frame(hut_s, hut_x)
hut_tag = ("mast_hut", 0)
# Back, roof, east/west walls, and lower front wall below the tall open warm broadcast window!
box(w, hp + hr * 0.9 + np.array([0, 0, 1.65]), (5.6, 2.0, 3.3), hf, ("station_wall", "block_roof"), tag=hut_tag, layer=ALWAYS, bottom=False)
box(w, hp - hr * 1.0 + np.array([0, 0, 0.48]), (5.6, 1.8, 0.96), hf, "station_wall", tag=hut_tag, layer=NEAR, bottom=False)
box(w, hp - hr * 1.0 + np.array([0, 0, 2.88]), (5.6, 1.8, 0.84), hf, ("station_wall", "block_roof"), tag=hut_tag, layer=NEAR, bottom=False)
for sx in (-2.25, 2.25):
    box(w, hp + hf * sx - hr * 1.0 + np.array([0, 0, 1.72]), (1.1, 1.8, 1.52), hf, "station_wall", tag=hut_tag, layer=NEAR, bottom=False)
# Glowing golden interior back wall inside the recessed window alcove so the operator silhouettes crisply!
quad_panel(hp - hr * 0.14 + np.array([0, 0, 1.72]), hf, hu, 3.4, 1.50, "station_window",
           flags=GLOW | BOTH, layer=ALWAYS, tag=hut_tag, uv=(128, 64))
# Turntable console desk inside the sill + warm interior spill lamp.
box(w, hp - hr * 1.15 + np.array([0, 0, 1.02]), (2.8, 0.7, 0.14), hf, "concrete", tag=hut_tag, layer=NEAR, bottom=False)
w.lamp(hp - hr * 2.4 + np.array([0, 0, 1.95]), (255, 192, 88), 0.88, 0, 36.0, 62.0, tag=hut_tag)
w.block(pan, hut_s, 2.8, hut_x, 2.0, 0.0, 3.3, kind="hard")
# Style 210 (`hut_done`): vivid crimson ON-AIR roof beacon + brighter warm spill once visited!
w.style = 210
w.lamp(hp - hr * 1.95 + np.array([0, 0, 2.95]), (255, 36, 24), 0.76, 0, 22.0, 34.0, tag=("hut_done", 0))
w.lamp(hp - hr * 3.8 + np.array([0, 0, 1.4]), (255, 210, 115), 0.72, 0, 38.0, 60.0, tag=("hut_done", 0))
w.style = 0
w.thing("lights", pan, hut_s, hut_x - 3.0, 2.0, name="hut_done", p=(210, 2))
w.thing("sound", pan, hut_s, hut_x, 1.5, name="hut_radio", p=(12, 110))
w.thing("area", pan, hut_s, hut_x - 7.0, 0.0, name="flats_hut_window", target="say_flats_hut", p=(2200, 1400, 1))

# Meeting 2 ("The Plough"): seven dark lamp-poles on north Pan mirroring the 7 stars right above them!
# Pole 0 (Alkaid) stands near Pan's western pillars so a flash meant for the pillars wakes it by surprise.
plough_pts = [
    (740.0, -24.0),   # 0: Alkaid (handle tip near Pan lane)
    (840.0, -48.0),   # 1: Mizar
    (940.0, -70.0),   # 2: Alioth
    (1040.0, -88.0),  # 3: Megrez (bowl NW)
    (1090.0, -34.0),  # 4: Phecda (bowl SW)
    (1210.0, -42.0),  # 5: Merak  (bowl SE)
    (1230.0, -104.0), # 6: Dubhe  (bowl NE)
]
for pi, (ps, px) in enumerate(plough_pts):
    pp = pan.place(ps, px, 0.0)
    ptag = ("plough_pole", pi)
    # Broadside [0,1,0] plane on ALWAYS so all 7 dark poles read clearly from afar before one is lit!
    quad_panel(pp + [0, 0, 5.8], [0, 1, 0], [0, 0, 1], 1.15, 11.6, "pole", flags=CLEAR | BOTH, layer=ALWAYS, tag=ptag, uv=(128, 128))
    quad_panel(pp + [0, 0, 5.8], [1, 0, 0], [0, 0, 1], 1.15, 11.6, "pole", flags=CLEAR | BOTH, layer=NEAR, tag=ptag, uv=(128, 128))
    quad_panel(pp + [0, 0, 11.4], [0, 1, 0], [0, 0, 1], 1.60, 0.90, "concrete", flags=BOTH, layer=ALWAYS, tag=ptag, uv=(32, 32))
    quad_panel(pp + [0, 0, 11.4], [1, 0, 0], [0, 0, 1], 1.60, 0.90, "concrete", flags=BOTH, layer=NEAR, tag=ptag, uv=(32, 32))
    w.block(pan, ps, 0.45, px, 0.45, 0.0, 11.8, kind="hard")
    w.style = 211 + pi
    w.lamp(pp + [0, 0, 11.9], (215, 238, 255), 1.42, 0, 48.0, 82.0, tag=("plough_lit", pi))
    w.style = 0
    w.thing("lights", pan, ps, px, 11.2, name=f"plough_{pi}", p=(211 + pi, 2))

# What the Plough frames inside its bowl: a pale star-compass inlay + 6 golden ground beacons (style 218)!
bowl_s, bowl_x = 1142.0, -67.0
bp = pan.place(bowl_s, bowl_x, 0.0)
for ang_deg in (0.0, 45.0):
    a = np.radians(ang_deg)
    u_ax = np.array([np.cos(a), np.sin(a), 0.0])
    v_ax = np.array([-np.sin(a), np.cos(a), 0.0])
    quad_panel(bp + [0, 0, 0.05], u_ax, v_ax, 12.0, 1.8, "screen_white", flags=BOTH, layer=NEAR, tag=("plough_bowl", 0), uv=(128, 32))
w.style = 218
for k in range(6):
    ang = k * np.pi / 3.0
    w.lamp(bp + [np.cos(ang) * 9.0, np.sin(ang) * 9.0, 0.9], (255, 224, 140), 0.95, 0, 44.0, 74.0, tag=("plough_bowl", 0))
w.style = 0
w.thing("lights", pan, bowl_s, bowl_x, 1.0, name="plough_done", p=(218, 2))

# Meeting 3 ("Something runs before us"): permanent warm lantern trail lit once you follow the hopping light!
w.style = 219
for ri, (rs, rx) in enumerate(((1120.0, 46.0), (1380.0, 62.0), (1620.0, 32.0), (1780.0, -24.0), (1846.0, -82.0))):
    w.lamp(pan.place(rs, rx, 1.1), (130, 245, 225), 0.85, 0, 38.0, 62.0, tag=("runner_trail", ri))
w.style = 0
w.thing("lights", pan, 1846.0, -82.0, 1.0, name="runner_done", p=(219, 2))
# Flash #2: Extra brilliant upward floodlights at mast base (wake on headlight flash!).
w.style = 201
for dx, dy in ((-4.0, 0), (4.0, 0), (0, -4.0), (0, 4.0)):
    w.lamp(mp + np.array([dx, dy, 2.6]), (255, 238, 200), 0.80, 0, 34.0, 64.0, tag=("mast_flash", 0))
w.style = 0
w.thing("lights", pan, mast_s, mast_x, 2.5, name="mast_lamps", p=(201, 1))

# --- 10. Wood of 22 White Salt Pillars on Pan (clear of the north Plough stage s > 680!) ---
rng_pil = np.random.default_rng(77)
for i in range(24):
    ps = 505.0 + (i % 12) * 44.0 + float(rng_pil.uniform(-8, 8))
    side = -1.0 if (i % 2 == 0) else 1.0
    # Leave the north Plough clearing (s > 670, north side) completely unobstructed so all 7 dark poles stand clear!
    if side < 0 and ps > 665.0:
        side = 1.0
    lane_band = 34.0 + ((i // 2) % 4) * 20.0 + float(rng_pil.uniform(-4, 4))
    px = side * min(112.0, lane_band)
    ph = float(rng_pil.uniform(6.5, 12.2))
    pw = float(rng_pil.uniform(1.9, 2.8))
    pp = pan.place(ps, px, 0.0)
    tag = ("pillars", i // 8)
    quad_panel(pp + [0, 0, ph * 0.5], [1, 0, 0], [0, 0, 1], pw, ph, "salt", BOTH, ALWAYS, tag, uv=(36, ph * 14))
    quad_panel(pp + [0, 0, ph * 0.5], [0, 1, 0], [0, 0, 1], pw, ph, "salt", BOTH, NEAR, tag, uv=(36, ph * 14))
    # Visible ground-level uplight at the foot of every 4th pillar (6 glowing pools lighting all 24 spires!).
    if i % 4 == 0:
        col = (200, 232, 255) if (i % 8 == 0) else (255, 205, 125)
        w.lamp(pp + [0.0, -side * 1.8, 0.75], col, 0.82, 0, 44.0, 78.0, tag=tag)
    w.block(pan, ps, pw * 0.55, px, pw * 0.55, 0.0, ph, kind="hard")

# --- 11. Burning Barrels Playground on Pan (8 fire drums + 3 crates/cones clear of ±28 m lane + Flash #4) ---
for i in range(8):
    ang = (i / 7.0 - 0.5) * 2.4
    bs = 1440.0 + i * 31.0
    bx = 46.0 + 18.0 * np.sin(ang * 2.0)
    w.thing("figure", pan, bs, bx, 0.0, name=f"oil_drum.{i}", yaw=float(i * 47), p=(0, 125))
    w.block(pan, bs, 0.55, bx, 0.55, 0.0, 1.3, kind="hard")
    if i % 2 == 0 or i == 5:
        w.lamp(pan.place(bs, bx, 1.50), (255, 132, 34), 0.72, LAMP_BLINKS, 30.0, 52.0, tag=("barrels", 0))
for i in range(3):
    cs = 1475.0 + i * 68.0
    cx = 36.0 + (14.0 if i % 2 else 0.0)
    w.thing("figure", pan, cs, cx, 0.0, name=(f"cone.{i}" if i % 2 else f"crate.{i}"), yaw=float(i * 51), p=(0, 115))
    w.block(pan, cs, 0.5, cx, 0.5, 0.0, 1.1, kind="light")
w.style = 203
for fs in (1450.0, 1550.0, 1650.0):
    w.lamp(pan.place(fs, 78.0, 3.8), (255, 165, 55), 0.72, 0, 28.0, 50.0, tag=("barrel_flash", 0))
w.style = 0
w.thing("lights", pan, 1550.0, 56.0, 2.0, name="barrel_lamps", p=(203, 1))

# --- 12. Grounded Plane Wreck + Fire Barrel + Film 4 + Mirror Screen + Valve 4 Mesh Pen ---
wreck_s, wreck_x = 1800.0, -56.0
wp = pan.place(wreck_s, wreck_x, 0.0)
w_fwd = np.array([0.96, -0.28, 0.0])
w_rgt = np.array([0.28, 0.96, 0.0])
w_up = np.array([0.0, 0.0, 1.0])
w_tag = ("wreck", 0)
box(w, wp + [0, 0, 2.6], (36.0, 5.2, 5.2), w_fwd, ("plane_skin", "plane_skin"),
    tag=w_tag, layer=ALWAYS, up=w_up, metre=64.0, bottom=False)
box(w, wp + w_fwd * 20.5 + [0, 0, 2.1], (5.5, 3.6, 3.8), w_fwd, "plane_skin",
    tag=w_tag, layer=NEAR, up=w_up, metre=64.0, bottom=False)
quad_panel(wp - w_fwd * 15.0 + [0, 0, 8.6], w_fwd, w_up, 7.5, 7.2,
           "plane_skin", flags=BOTH, layer=ALWAYS, tag=w_tag, uv=(192, 192))
for sgn in (-1.0, 1.0):
    wing_mid = wp + w_rgt * (sgn * 10.5) + [0, 0, 1.8 if sgn > 0 else 1.2]
    quad_panel(wing_mid, w_fwd, w_rgt * sgn + [0, 0, -0.14], 6.4, 16.0,
               "steel_deck", flags=BOTH, layer=ALWAYS, tag=w_tag, uv=(128, 256))
# Project short sections of the angled hull, nose and wings onto Pan's
# (east, south) axes. A single enclosing rectangle would block empty salt.
for start, end, width in ((-18, 18, 2.9), (17.75, 23.25, 1.8)):
    steps = int(np.ceil((end - start) / 2))
    half = (end - start) / (2 * steps)
    for t in np.linspace(start + half, end - half, steps):
        w.block(pan, wreck_s + .96*t, .96*half + .28*width, wreck_x + .28*t, .28*half + .96*width, 0, 6)
for sign in (-1, 1):
    for t in sign * np.arange(3.5, 19, 2):
        w.block(pan, wreck_s + .28*t, 3.36, wreck_x - .96*t, 1.86, 0, 3)

# Fire in burning barrels right by the plane wreck so the riveted hull glows warmly from 700+ m!
for bi, (bs, bx) in enumerate(((wreck_s - 24.0, wreck_x + 15.0), (wreck_s + 16.0, wreck_x + 14.0))):
    w.thing("figure", pan, bs, bx, 0.0, name=f"oil_drum.{12 + bi}", yaw=float(bi * 70), p=(0, 130))
    w.block(pan, bs, 0.55, bx, 0.55, 0.0, 1.3, kind="hard")
    w.lamp(pan.place(bs, bx, 1.55), (255, 130, 32), 0.76, LAMP_BLINKS, 36.0, 64.0, tag=w_tag)

scr_pos = wp - w_rgt * 2.75 + [0, 0, 5.2]
quad_panel(scr_pos, w_fwd, w_up, 16.2, 9.2, "screen_white", flags=BOTH, layer=ALWAYS, tag=w_tag)

w.group = "film_4"
quad_panel(scr_pos - w_rgt * 0.12, w_fwd, w_up, 16.0, 9.0, "screen_white",
           flags=FILM | BOTH, layer=ALWAYS, uv=(128, 72))
w.group = None
w.thing("film", pan, wreck_s, wreck_x + 4.0, 5.2, name="film_4", p=(4, 170))

mir_mid = wp - w_rgt * 20.8 + [0, 0, 0.14]
mir_rx = w_fwd * 8.2
mir_ry = (-w_rgt) * 18.0
w.group = "film_4_mirror"
w.face([mir_mid - mir_rx + mir_ry - [0, 0, 0.04], mir_mid - mir_rx - mir_ry + [0, 0, 0.04],
        mir_mid + mir_rx - mir_ry + [0, 0, 0.04], mir_mid + mir_rx + mir_ry - [0, 0, 0.04]],
       [(0, 0), (0, 72), (128, 72), (128, 0)], "screen_white", FILM | BOTH, ALWAYS)
w.group = None
w.thing("sign", pan, wreck_s, wreck_x + 8.0, 0.0, name="film_4_mirror", p=(0,))

# Flash #3: Plane wreck wingtip strobes & cabin beacon (wake on headlight flash!).
w.style = 202
w.lamp(wp + w_rgt * 17.5 + [0, 0, 1.2], (255, 45, 35), 0.68, LAMP_BLINKS, 18.0, 26.0, tag=("wreck_flash", 0))
w.lamp(wp - w_rgt * 17.5 + [0, 0, 0.9], (60, 245, 110), 0.68, LAMP_BLINKS, 18.0, 26.0, tag=("wreck_flash", 0))
w.lamp(wp + w_fwd * 18.0 + [0, 0, 2.8], (210, 235, 255), 0.76, 0, 34.0, 60.0, tag=("wreck_flash", 0))
w.style = 0
w.thing("lights", pan, wreck_s, wreck_x, 3.0, name="wreck_lamps", p=(202, 1))

pen_s, pen_x = 1860.0, -88.0
pen_p = pan.place(pen_s - 5.0, pen_x, 0.0)
# Drive-through scrap corridor flanking valve 4 on north/south behind a breakable mesh fence 14 m ahead.
for dy in (-6.2, 6.2):
    box(w, pen_p + [0.0, dy, 1.3], (18.0, 0.4, 2.6), [1, 0, 0], "rust_plate", tag=("wreck_pen", 0), layer=NEAR, bottom=False)
w.block(pan, pen_s - 5.0, 9.0, pen_x - 6.2, 0.5, 0.0, 3.0, kind="hard")
w.block(pan, pen_s - 5.0, 9.0, pen_x + 6.2, 0.5, 0.0, 3.0, kind="hard")
barrier(w, pan, pen_s - 14.0, "wreck_mesh", kind="mesh", x=pen_x, wide=11.4, high=2.6)

# --- 13. Always Something Ahead: Lone Phone Boxes, Caravans + Washing + Waving People, Train Carriage, Loco, Fuel Tower ---
def add_caravan_camp(road, s_at, x_at, idx):
    """Build a caravan with a lit window, somebody who raises a hand, and a fluttering line of washing."""
    cp, cf, cu, cr = road.frame(s_at, x_at)
    tag = ("camp", idx)
    # Caravan body with warm glowing window facing the open salt.
    box(w, cp + [0, 0, 1.55], (6.6, 2.6, 2.5), cf, ("station_wall", "block_roof"), tag=tag, layer=ALWAYS, bottom=False)
    quad_panel(cp + cr * 1.36 + [0, 0, 1.75], cf, cu, 3.2, 1.3, "station_window", flags=GLOW | BOTH, layer=ALWAYS, tag=tag, uv=(128, 64))
    quad_panel(cp - cr * 1.36 + [0, 0, 1.75], cf, cu, 3.2, 1.3, "station_window", flags=GLOW | BOTH, layer=ALWAYS, tag=tag, uv=(128, 64))
    # Warm camp lantern & ground uplight visible from > 800 m across the salt!
    w.lamp(cp + cf * 4.2 + [0, 0, 2.6], (255, 200, 105), 0.88, 0, 36.0, 64.0, tag=tag)
    w.lamp(cp - cr * 2.2 + [0, 0, 0.9], (255, 185, 90), 0.52, 0, 28.0, 44.0, tag=tag)
    w.block(road, s_at, 3.9, x_at, 1.7, 0.0, 3.0, kind="hard")
    # Somebody standing beside the lit caravan who raises a hand as you drive by!
    w.thing("figure", road, s_at + 4.8, x_at - 2.6, 0.0, name=f"attendant.{3 + idx}", yaw=90, p=(0, 110))
    # A line of washing strung between two posts beside the caravan!
    p0 = road.place(s_at - 5, x_at)
    p1 = road.place(s_at - 17, x_at)
    for ep, offset in ((p0, 5), (p1, 17)):
        w.block(road, s_at - offset, .35, x_at, .2, 0, 4.4)
        quad_panel(ep + [0, 0, 2.2], cr, cu, 0.16, 4.4, "post", flags=BOTH, layer=NEAR, tag=tag, uv=(8, 96))
    # Rope + 4 pale sheets & shirts fluttering in the night salt breeze.
    for k, (frac, w_sh, h_sh, tex_sh) in enumerate(((0.18, 1.8, 1.2, "screen_white"), (0.40, 1.5, 1.0, "awning"),
                                                    (0.62, 1.9, 1.3, "screen_white"), (0.82, 1.4, 0.95, "station_edge"))):
        sh_p = p0 * (1.0 - frac) + p1 * frac + np.array([0.0, 0.0, 3.65 - 0.18 * np.sin(frac * np.pi)])
        quad_panel(sh_p, cf, cu, w_sh, h_sh, tex_sh, flags=BOTH, layer=ALWAYS, tag=tag, uv=(64, 64))


# A. Lone lit phone box right on the approach from HarbourRd onto SaltRim.5!
s_pb1 = nearest(north_loop, -1760, 210)
w.thing("figure", north_loop, s_pb1, -24.0, 0.0, name="phone_box.0", yaw=90, p=(0, 130))
w.block(north_loop, s_pb1, 0.7, -24.0, 0.7, 0.0, 2.8, kind="hard")
w.lamp(north_loop.place(s_pb1, -24.0, 2.5), (255, 210, 110), 0.90, 0, 38.0, 68.0, tag=("phonebox", 0))

# B. Parked lit train carriage on Pan arrival (huge warm silhouette immediately visible from HarbourRd!).
coach_s, coach_x = 220.0, -40.0
w.thing("figure", pan, coach_s, coach_x, 0.0, name="coach.0", yaw=16, p=(0, 118))
w.block(pan, coach_s, 9.0, coach_x, 2.2, 0.0, 4.2, kind="hard")
cp_c = pan.place(coach_s, coach_x, 0.0)
w.lamp(cp_c + [-4.0, -2.5, 2.2], (255, 198, 95), 0.92, 0, 42.0, 76.0, tag=("coach_lit", 0))
w.lamp(cp_c + [4.0, -2.5, 2.2], (255, 198, 95), 0.92, 0, 42.0, 76.0, tag=("coach_lit", 0))

# C. Two caravan camps with lit windows, waving figures, and lines of washing (Harbour->Aqueduct->NE sightline!).
s_camp1 = nearest(north_loop, -1320, 1020)
add_caravan_camp(north_loop, s_camp1, -24.0, 0)
s_camp2 = nearest(north_loop, 500, 1020)
add_caravan_camp(north_loop, s_camp2, -24.0, 1)

# D. Second lone lit phone box + fire drum + NW uplit salt-pillar cluster + 28 m signal tower (Harbour->Aqueduct)!
s_pb2 = nearest(north_loop, -1760, 680)
w.thing("figure", north_loop, s_pb2, -24.0, 0.0, name="phone_box.1", yaw=90, p=(0, 130))
w.thing("figure", north_loop, s_pb2 + 10.0, -26.0, 0.0, name="oil_drum.14", yaw=30, p=(0, 125))
w.block(north_loop, s_pb2, 0.7, -24.0, 0.7, 0.0, 2.8, kind="hard")
w.lamp(north_loop.place(s_pb2, -24.0, 2.5), (255, 210, 110), 0.92, 0, 38.0, 68.0, tag=("phonebox", 1))
w.lamp(north_loop.place(s_pb2 + 10.0, -26.0, 1.5), (255, 130, 35), 0.74, LAMP_BLINKS, 32.0, 56.0, tag=("phonebox", 1))

# NW uplit salt-pillar cluster + parked lit coach at the NW bend so Harbour->Aqueduct is never empty!
for ci, (cx_w, cy_w) in enumerate(((-1700, 960), (1120, 1020))):
    sc = nearest(north_loop, cx_w, cy_w)
    for k, (ds, dx, ph) in enumerate(((-14.0, -26.0, 14.5), (0.0, -32.0, 17.5), (14.0, -25.0, 13.0))):
        pp = north_loop.place(sc + ds, dx, 0.0)
        tag = ("rim_pil", ci)
        quad_panel(pp + [0, 0, ph * 0.5], [1, 0, 0], [0, 0, 1], 2.5, ph, "salt", BOTH, ALWAYS, tag, uv=(36, ph * 14))
        quad_panel(pp + [0, 0, ph * 0.5], [0, 1, 0], [0, 0, 1], 2.5, ph, "salt", BOTH, ALWAYS, tag, uv=(36, ph * 14))
        w.block(north_loop, sc + ds, 1.4, dx, 1.4, 0.0, ph, kind="hard")
    w.lamp(north_loop.place(sc, -26.0, 1.0), (255, 205, 120), 0.90, 0, 46.0, 84.0, tag=("rim_pil", ci))

# Tall 28 m uplit steel lattice signal tower between Caravan Camp 1 and Aqueduct / Station 2!
s_sig = nearest(north_loop, -760, 1020)
sp = north_loop.place(s_sig, -28.0, 0.0)
box(w, sp + [0, 0, 1.6], (4.4, 4.4, 3.2), [1, 0, 0], "concrete", tag=("sig_tower", 0), layer=ALWAYS, bottom=False)
for tier in range(3):
    z_mid = 3.2 + tier * 8.2 + 4.1
    quad_panel(sp + [0, 0, z_mid], [1, 0, 0], [0, 0, 1], 3.4 - tier * 0.5, 8.2, "crane_steel", CLEAR | BOTH, ALWAYS, tag=("sig_tower", 0), uv=(128, 256))
    quad_panel(sp + [0, 0, z_mid], [0, 1, 0], [0, 0, 1], 3.4 - tier * 0.5, 8.2, "crane_steel", CLEAR | BOTH, ALWAYS, tag=("sig_tower", 0), uv=(128, 256))
for bz in (12.0, 20.0, 28.0):
    w.lamp(sp + [0, 0, bz], (255, 32, 22), 1.15, LAMP_BLINKS, 14.0, 6.0, tag=("sig_tower", 0))
w.lamp(sp + [0, -3.5, 1.2], (255, 195, 100), 0.90, 0, 44.0, 82.0, tag=("sig_tower", 0))
w.block(north_loop, s_sig, 2.3, -28.0, 2.3, 0.0, 28.0, kind="hard")

# E. Parked lit locomotive on SaltRim.0 SE corner shining its warm headlamps west over the flat!
s_loco = nearest(north_loop, 1760, 220)
w.thing("figure", north_loop, s_loco, -26.0, 0.0, name="loco.0", yaw=-110, p=(0, 115))
w.block(north_loop, s_loco, 8.5, -26.0, 2.3, 0.0, 4.4, kind="hard")
w.lamp(north_loop.place(s_loco, -26.0, 2.8), (255, 225, 145), 0.98, 0, 44.0, 80.0, tag=("loco_lit", 0))

# F. Uplit 24 m fuel tank tower on SaltRim.1 NE corner (tall lit silhouette visible from CityRd, Aqueduct & Pan!).
s_tank = nearest(north_loop, 1760, 740)
tp = north_loop.place(s_tank, -28.0, 0.0)
box(w, tp + [0, 0, 5.5], (9.0, 9.0, 11.0), [1, 0, 0], ("tank", "block_roof"), tag=("tank_tower", 0), layer=ALWAYS, bottom=False)
quad_panel(tp + [0, 0, 17.5], [1, 0, 0], [0, 0, 1], 2.6, 13.0, "crane_steel", flags=CLEAR | BOTH, layer=ALWAYS, tag=("tank_tower", 0), uv=(128, 256))
quad_panel(tp + [0, 0, 17.5], [0, 1, 0], [0, 0, 1], 2.6, 13.0, "crane_steel", flags=CLEAR | BOTH, layer=ALWAYS, tag=("tank_tower", 0), uv=(128, 256))
w.lamp(tp + [0, 0, 24.5], (255, 28, 22), 1.18, LAMP_BLINKS, 14.0, 6.0, tag=("tank_tower", 0))
w.lamp(tp + [-5.6, 0, 1.2], (255, 190, 95), 0.92, 0, 44.0, 82.0, tag=("tank_tower", 0))
w.block(north_loop, s_tank, 4.9, -28.0, 4.6, 0.0, 12.0, kind="hard")

# --- 14. Outer seamless salt flats & low desert rim terrain ---
def salt_fill_slab(x0, y0, x1, y1, nx=2, ny=2):
    xs = np.linspace(x0, x1, nx + 1)
    ys = np.linspace(y0, y1, ny + 1)
    for ix in range(nx):
        for iy in range(ny):
            xa, xb, ya, yb = xs[ix], xs[ix + 1], ys[iy], ys[iy + 1]
            c = [[xa, ya, -0.04], [xa, yb, -0.04], [xb, yb, -0.04], [xb, ya, -0.04]]
            uv = [(pt[0] * 128.0 / 24.0, pt[1] * 128.0 / 24.0) for pt in c]
            w.face(c, uv, "salt", WET, ALWAYS, tag=("salt_far", round(xa), round(ya)))


# Carry the level crust past each edge of the lake roads, matching
# their world texture phase. The inboard overlap covers differences
# between chords through bends, and tucks below the driving surface.
def crust(road, a, b, spacing):
    """Lay a strip below each shoulder, even where the dune mesh stops."""
    for start, end in pieces(road, a, b, long=96):
        edge = next(e for e in road.edges() if e[0] <= (start + end) / 2 <= e[1])
        s = np.linspace(start, end, int(np.ceil((end-start) / spacing)) + 1)
        for side, width in zip((-1, 1), road.halves(s, edge)):
            inner = road.place(s, side * (width - 2), -.18)
            outer = road.place(s, side * (width + 11), -.32)
            for j in range(len(s)-1):
                quad = np.array([inner[j], inner[j+1], outer[j+1], outer[j]])
                if side < 0:
                    quad = quad[::-1]
                w.face(quad, quad[:,:2] * (128 / 24), "salt", WET, ALWAYS,
                       ("road", road.name, round(start, 1)))


for r in (pan, north_loop, old_road, canal, harbour_in, city_in, pass_road):
    crust(r, 0, r.length, 24 if r in (pan, north_loop, old_road) else 12)
for r, stop in ((aqueduct, 222), (salt_ramp, 146)):
    crust(r, 0, stop, 9)
    crust(r, r.length - stop, r.length, 9)


salt_fill_slab(-1500, 140, 1500, 920, nx=5, ny=1)
salt_fill_slab(-1500, -520, -280, -140, nx=3, ny=1)
salt_fill_slab(280, -520, 1500, -140, nx=3, ny=1)


def ground(x, y):
    """Flat salt basin (z=0) ringed by gentle low sandy desert dunes and pass foothills."""
    x = np.asarray(x, float)
    y = np.asarray(y, float)
    rx = np.maximum(0.0, np.abs(x) - 1920.0)
    ry_n = np.maximum(0.0, y - 1140.0)
    ry_s = np.maximum(0.0, -860.0 - y)
    edge = np.hypot(rx, np.maximum(ry_n, ry_s))
    rim = np.clip(edge / 420.0, 0.0, 1.0) ** 1.4 * 26.0
    north_hills = np.clip((y - 1280.0) / 520.0, 0.0, 1.0) ** 1.3 * 34.0
    dunes = bumps(x, y) * np.clip(edge / 260.0, 0.0, 1.0) * 9.0 + fine(x, y) * np.clip(edge / 180.0, 0.0, 1.0) * 1.4
    return rim + north_hills + dunes


land = Land(w, ground, near=8.0, far=144.0)


def paint_land(x, y, z, steep):
    if z < 1.2:
        return "salt"
    if steep > 0.34 or z > 18.0:
        return "rock"
    return "sand"


fit_verges(w, ("salt", "verge"))
land.lay(paint_land, skip=lambda x, y, z: (abs(x) < 1880 and -840 < y < 1120) or z < 0.2)

# --- 15. Directional Boards, Signs & Two Old `paint_seven_arrow` Marks ---
board(w, harbour_in, 120, 1, "board_flats", 8, 4)
board(w, city_in, 120, 1, "board_flats", 8, 4)
board(w, pass_road, 55, 1, "board_pass", 8, 4)
board(w, harbour_in, 50, -1, "board_harbour", 8, 4, back=True)
board(w, city_in, 50, -1, "board_city", 8, 4, back=True)

# Two small weathered `paint_seven_arrow` boards via kit's seven() ONLY at hidden secret road entries:
# 1) Unsigned turn from OldRoad into the sunken Canal (tin_flats); 2) Unsigned SaltRamp jump entry!
seven(w, old_road, s_can_w - 18.0, 1)
seven(w, old_road, s_ramp_w - 18.0, -1)

# --- 16. Things: Spawns, Exits, Immediate Title, Photo, Kit (moped.flats), Rival, Follow Round, Pickups ---
w.thing("start", harbour_in, 80, name="from_harbour_0", p=(0,))
w.thing("start", harbour_in, 80, name="from_harbour", p=(1,))
w.thing("start", pass_road, pass_road.length - 60, name="from_pass", yaw=180, p=(2,))
w.thing("start", city_in, 80, name="from_city", p=(3,))

w.thing("exit", harbour_in, 24, name="to_harbour", p=(2, 2))
w.thing("sign", pass_road, 206, p=(3,))
w.thing("exit", pass_road, pass_road.length - 20, name="to_pass", p=(4, 1))
w.thing("exit", city_in, 24, name="to_city", p=(1, 3))

# Title card triggers immediately as you leave the asphalt onto the open salt flat!
w.thing("title", harbour_in, harbour_in.length - 36, p=(3,))
w.thing("title", city_in, city_in.length - 36, p=(3,))

# Photographer (REGION_FLATS = 3, condition 3 = faster than 42 m/s): level side shot directly
# north of the 90 m mast (s=1280, x=+68) framing Seven against the red mast & starry horizon!
w.thing("photo", pan, 1280.0, x=-24.0, h=0.0, name="photo_flats", p=(3, 3, 42, 2400, 0))

# Kit on the moped off the Pan edge right after HarbourRd: single warm lamp visible from afar!
w.thing("figure", pan, 115.0, x=26.0, h=0.0, name="moped.flats", yaw=-145, p=(0, 0, 2))

# Rival 4: Pim and Po waiting on the western salt pan, with a closed follow round around the lake!
w.thing("rival", pan, 360, x=8.0, name="twins", p=(4, 0))
follow_pts = [
    (pan, 1200.0),
    (north_loop, nearest(north_loop, 1760, 480)),
    (north_loop, nearest(north_loop, 500, 1020)),
    (north_loop, nearest(north_loop, -500, 1020)),
    (north_loop, nearest(north_loop, -1760, 480)),
]
for idx, (r, s) in enumerate(follow_pts):
    w.thing("follow", r, s, p=(idx + 1,))

# All 6 collectibles for THE FLATS (design/world.md):
w.thing("pick", pan, 800.0, -46.0, 0.0, name="tape_flats", p=(0, 7))
w.thing("pick", pass_road, 340.0, 2.5, 0.0, name="tape_rain", p=(0, 8))
w.thing("pick", aqueduct, 0.5 * (arch_s0 + arch_s1) + 40.0, 0.0, 0.0, name="bulb_flats", p=(1, 3))
w.thing("pick", pan, pen_s, pen_x, 0.0, name="valve_flats", p=(2, 4))
w.thing("pick", canal, canal.length * 0.5, 0.0, 0.0, name="tin_flats", p=(3, 5))
w.thing("pick", aqueduct, aqueduct.length - 480.0, -1.5, 0.0, name="card_flats", p=(4, 4))


from kit.stretch import stretch
stretch(w, 7, (north_loop, north_loop.length-2450, None), (pan, 0, 2230))
stretch(w, 8, (old_road, 380, 4580))
w.write("build/flats.raw")
