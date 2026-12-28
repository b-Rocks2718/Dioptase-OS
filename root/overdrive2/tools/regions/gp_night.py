"""THE WHOLE NIGHT: one lap of four and a half kilometres, from sunset to sunrise.

One leaves over the salt while the sun goes down, and with every few hundred metres an hour of the night passes: the coast
in the last light, the harbour, where the quay turns over like a corkscrew, the town with its trams and the light that runs,
thunder over an arena, a pipe and the leap out of it over a river, a glacier under northern lights, straight through a hotel,
the bends downhill in the snow, the lighthouse and the flooded road before dawn. Then the salt again, and the sun comes up
behind the line. The light changes with the place where we are, and so does the weather (gp_night.c); what moves on the way
comes from the tracks that are quoted.
"""
import numpy as np
from kit import *
from kit.path import tilted
from kit.town import apart, UP

w = World("gp_night", horizon=3, dusk=(95, 7), dawn=(2, 9), seed=9, rich=80, visibility=390)
bright(False)
bumps = noise(3, 130.0, 3)

# --- roads: with the clock, all in one piece ---
main = circuit(w, "Night", [(0, 0), (560, 0, 80), (560, 330, 70), (900, 330, 66), (900, 720, 66), (420, 720, 60), (420, 930, 68), (-160, 930, 88), (-160, 480, 62), (-420, 480, 50), (-420, 330, 48),
                            (-310, 330, 48), (-310, 180, 50), (-800, 180, 88), (-800, 0, 88)],
               [(0, 0, 1), (440, 0, 1), (560, 200, 14), (640, 330, 14), (780, 330, 10), (900, 430, 15), (900, 620, 15), (860, 720, 11), (640, 720, 7), (480, 720, 7), (420, 830, 6), (300, 930, 12),
                (0, 930, 15), (-70, 930, 12), (-160, 760, 20), (-160, 560, 31), (-300, 480, 31), (-420, 410, 26), (-365, 330, 22), (-310, 255, 17), (-430, 180, 10), (-700, 180, 3), (-800, 90, 1.4), (-600, 0, 1), (-200, 0, 1)],
               width=16, lanes=4, sides=("wall", "wall"))
at = lambda x, y, a=0.0: near(main, x, y, a)
END = main.length
R0, R1 = at(900, 424), at(900, 630)                              # the quay turns over once
t = np.clip((main.line.d - R0) / (R1 - R0), 0, 1)
main.line = tilted(main.line, 360 * t * t * (3 - 2 * t))
main.ground("steel", R0 - 30, R1 + 30)
LEAP, GAP = at(0, 930), 38
leap(w, main, LEAP, gap=GAP, high=1.2, ramp=26)
END = main.length
SALT0, SALT1 = at(330, 0), at(-660, 0, 2000)                     # the salt ends, and begins again
for side in (-1, 1):
    main.wider.append((side, 0.0, SALT0, 7.0, 60, -1))
    main.wider.append((side, SALT1, END, 7.0, 60, 1))
R = 8.0                                                          # the pipe
P0, P1 = at(262, 930), at(62, 930)
FAN = 48.0
main.cuts.update((P0, P1))
main.pipes.append((P0, P1))
main.ground("steel", P0 - FAN, P1 + FAN).room("tunnel", P0, P1)
for side in (-1, 1):
    main.widen(side, P0 - FAN, P1 + FAN, np.pi * R - main.half, FAN)
main.curl(P0 - 42, P1 + 42, R, 42)
main.curl(P0, P1, R, 0)
I0, I1 = at(-160, 800), at(-160, 610)                            # the glacier
main.curl(I0 - 20, I1 + 20, 12.0, 26)
main.ground("steel", I0 - 24, I1 + 24)
H0, H1 = at(-186, 480), at(-290, 480)                            # the hotel
C0, C1 = at(-316, 480), at(-668, 180)
chute = w.road("Chute", [main.at(C0).out(12), (-556, 492, 30, 58), (-556, 192, 8.6, 43), main.at(C1).into(12)], width=9, lanes=1, ground="snow", sides=("wall", "wall"))
chute.ground("sand", 250, 310)                                   # deep snow on the slope
LINE = at(90, 0)
CITY0, CITY1 = at(832, 720), at(482, 720)
TRAM = at(660, 720)
print("lap", END, "roll", R0, R1, "city", CITY0, CITY1, "pipe", P0, P1, "leap", LEAP, "ice", I0, I1, "hotel", H0, H1, "chute", C0, C1, chute.length, "salt", SALT0, SALT1)
main.free += [(R0 - 20, R1 + 20, "roll"), (P0 - 10, P1 + FAN, "pipe"), (LEAP - 4, LEAP + GAP + 4, "leap")]


def tag_(s, r=main):
    return "road", r.name, round(np.floor(s / PIECE) * PIECE, 1)


def between_(a, b, *holes):
    """What is left of a stretch without some others."""
    for lo, hi in sorted(holes):
        if a < lo < b:
            yield a, lo
        if lo < b:
            a = max(a, hi)
    if b > a + 2:
        yield a, b


# --- the road, chapter by chapter ---
B1_ = at(560, 300)                                               # places where one kind of road ends and another begins
YARD, ARENA, SNOW0, SNOW1, TIDE = at(780, 330), at(425, 760), at(-80, 930), at(-480, 180), at(-760, 180)
crust = lambda a, b: [strip(w, main, s, np.c_[-main.halves(s)[0], 0 * s], np.c_[main.halves(s)[1], 0 * s], "salt_way", ROAD, layer, ("road", main.name, round(p, 1)), size=(10, 10))
                      for p, q in pieces(main, a, b) for layer, long in ((NEAR, 20), (FAR, 48)) for s in [steps(p, q, long)]]
crust(0, SALT0)
paved(w, main, SALT0, YARD, kind="asphalt")
paved(w, main, YARD, R0 - 30, kind="concrete")
surface(w, main, R0 - 30, R1 + 30, kind="steel_deck", step=8, far=16, lanes=1)
paved(w, main, R1 + 30, ARENA, kind="wet")
paved(w, main, ARENA, P0 - FAN, kind="wet")
paved(w, main, LEAP + GAP, I0 - 24, kind="winter")
for lo, hi in pieces(main, I0 - 24, I1 + 24):
    for layer, long in ((NEAR, 16), (FAR, 40)):
        s = steps(lo, hi, long)
        for i in range(3):
            strip(w, main, s, np.c_[-8 + 16 * i / 3 + 0 * s, 0 * s], np.c_[-8 + 16 * (i + 1) / 3 + 0 * s, 0 * s], "ice_run", ROAD, layer, ("road", main.name, round(lo, 1)), size=(16 / 3, 6))
paved(w, main, I1 + 24, H0, kind="winter")
for lo, hi in pieces(main, H0, H1):
    for layer, long in ((NEAR, 12), (FAR, 26)):
        s = steps(lo, hi, long)
        strip(w, main, s, np.c_[-8 + 0 * s, 0 * s], np.c_[8 + 0 * s, 0 * s], "marble", ROAD, layer, ("road", main.name, round(lo, 1)), size=(5.4, 5.4))
paved(w, main, H1, SNOW1, kind="winter")
paved(w, main, SNOW1, TIDE, kind="noon")
paved(w, main, TIDE, SALT1, kind="wet")
crust(SALT1, END)
for lo, hi in pieces(chute, 0, chute.length):
    s = steps(lo, hi, 12)
    strip(w, chute, s, np.c_[-chute.halves(s)[0], 0 * s], np.c_[chute.halves(s)[1], 0 * s], "snow_field", ROAD | GLOW, ALWAYS, ("road", chute.name, round(lo, 1)), size=(12, 12))

# --- the pipe ---
for s0, s1 in pieces(main, P0 - FAN, P1 + FAN):
    opens = s0 < P0 - 1 or s1 > P1 + 1
    for layer, long in ((NEAR, 6 if opens else 24), (FAR, 15 if opens else 60)):
        s = steps(s0, s1, long)
        left, right = main.halves(s, next(e for e in main.edges() if e[0] - 1e-6 <= (s0 + s1) / 2 <= e[1]))
        for j in range(12):
            strip(w, main, s, np.c_[-left + (left + right) * j / 12, 0 * s], np.c_[-left + (left + right) * (j + 1) / 12, 0 * s], "pipe_warm", ROAD, layer, ("road", main.name, round(s0, 1)), size=(4.19, 8.0))
for s in np.arange(P0 + 2, P1 + 1, 32):
    x = np.linspace(-np.pi * R, np.pi * R, 13)
    p, q = main.place(np.full(13, s - .2), x, .08), main.place(np.full(13, s + .2), x, .08)
    v = TUBES["amber"] * 16
    for j in range(12):
        w.face([p[j], q[j], q[j + 1], p[j + 1]], [(0, v + 14), (0, v + 2), (120, v + 2), (120, v + 14)], "tubes", GLOW | BOTH, NEAR, ("ring", round(s)))
    w.lamp(main.place(s, 0, R), (255, 190, 104), 0, 0, 24, 58, ("ring", round(s)), glow=False)
with zone(w, "shell", hide=[(P0 + 4, P1 + 30)]):
    c = [(8.55 * np.sin(a), R - 8.55 * np.cos(a)) for a in np.linspace(-np.pi, np.pi, 9)]
    for s0, s1 in zip(steps(P0, P1, 34), steps(P0, P1, 34)[1:]):
        for (x0, h0), (x1, h1) in zip(c, c[1:]):
            f0, f1 = main.line.at(s0), main.line.at(s1)
            e = lambda f, x, h: f[0] + f[3] * x + f[2] * h
            w.face([e(f1, x0, h0), e(f1, x1, h1), e(f0, x1, h1), e(f0, x0, h0)], [(0, s1 * 16 % 1024 + 1024), (107, s1 * 16 % 1024 + 1024), (107, s1 * 16 % 1024 + 1024 - (s1 - s0) * 16), (0, s1 * 16 % 1024 + 1024 - (s1 - s0) * 16)], "pipe_shell", 0, ALWAYS, ("shell", 0))

# --- walls beside the road, in every chapter others ---
CUTS = [(LEAP, LEAP + GAP), (H0, H1), (P0 - FAN, P1 + FAN)]
WALLS = [(0, SALT0, "salt_border", .7), (SALT0, YARD, "fort_wall", .9), (YARD, R1 + 30, "wall_gold", 1), (R1 + 30, ARENA, "wall_mile", 1), (ARENA, P0 - FAN, "wall_storm", 1), (P1 + FAN, SNOW0, "wall_gold", 1),
         (SNOW0, SNOW1, "snow_bank", 1.3), (SNOW1, SALT1, "fort_wall", .9), (SALT1, END, "salt_border", .7)]
for side in (-1, 1):
    out = [(C0 - 84, C0 + 6), (C1 - 30, C1 + 84)] if side > 0 else []
    for a, b, tex, high in WALLS:
        for lo, hi in between_(a, b, *CUTS, *out):
            border(w, main, side, lo, hi, tex, high=high, cover=8 if tex in ("fort_wall", "salt_border") else 4, glow=tex.startswith("wall"))
    border(w, chute, side, 30, chute.length - 34, "snow_bank", high=1.0)

# --- the ground ---
w.style = 15
follow = rolling([main, chute], skip=[(main, R0 - 20, R1 + 20), (main, P0 - 10, LEAP + GAP + 10)], soft=30)


def ground(x, y):
    """After the roads, but the sea in the east and the south-west, the quay's basin and the river."""
    x, y = np.asarray(x, float), np.asarray(y, float)
    h = follow(x, y) + bumps(x, y) * np.where((y < 90) & (x < 480), .0, 2.2) - .5
    coast = np.clip((x - 585) / 40, 0, 1) * np.clip((285 - y) / 30, 0, 1)
    h = h * (1 - coast) - 7 * coast
    basin = np.clip((x - 800) / 30, 0, 1) * np.clip((y - 350) / 20, 0, 1) * np.clip((690 - y) / 20, 0, 1)
    h = h * (1 - basin) - 6 * basin
    river = np.clip((x + 96) / 14, 0, 1) * np.clip((52 - x) / 14, 0, 1) * np.clip((y - 780) / 30, 0, 1)
    h = h * (1 - river) - 4 * river
    tide = np.clip((-640 - x) / 30, 0, 1) * np.clip((300 - y) / 40, 0, 1) * np.clip((y + 160) / 20, 0, 1)
    h = h * (1 - tide) - 6 * tide
    slope = np.clip((y - 560) / 60, 0, 1) * np.clip((-190 - x) / 60, 0, 1) * 26        # behind the hotel the mountain goes on
    return h + slope


def paint(x, y, z, steep):
    if y > 780 and -110 < x < 90:                                # the banks of the river
        return "snow_field" if x < -20 else "quay"
    if x < -50 and y > 235:
        return "rock_black" if steep > .75 else "snow_field"
    if y < 110 and -720 < x < 470:
        return "salt_dawn"
    if x <= -50:
        return "sand" if x < -640 or z < 4 else "snow_field" if y > 215 else "grass_dry"
    if y < 300:
        return "rock" if steep > .5 else "sand" if z < 1.5 else "meadow"
    if x > 700 and y < 690:
        return "concrete_plain"
    if x > 470:
        return "concrete_plain"
    return "turf_wet"


land = Land(w, ground, near=2.4, far=26.0)
land.lay(paint, reach=14, cell=lambda r, a, b: 20 if turning(r, a, b) < 90 else 40, mid_reach=40.0, far_cell=90.0, far_reach=210.0, skip=lambda x, y, z: z < -4.5)
w.style = 16
with zone(w, "east", show=[(0, YARD + 60)]):
    sea(w, 0.0, 575, -200, 900, 290, cell=110, tex="sea", cover=24)
with zone(w, "basin", show=[(YARD - 160, R1 + 60)]):
    sea(w, 0.0, 800, 350, 1100, 700, cell=100, tex="sea", cover=24)
with zone(w, "river", show=[(P1 - 90, I0 + 10)]):
    sea(w, 5.0, -104, 780, 60, 1080, cell=82, tex="river", cover=16)
with zone(w, "tide", show=[(SNOW1 - 100, SALT1 + 330)]):
    sea(w, .3, -1140, -160, -640, 340, cell=100, tex="sea_north", cover=24)
apart(w)

# --- the salt: flags, balloons, people ---
for a, b in ((30, SALT0 - 10), (SALT1 + 20, END - 4)):
    for k, s in enumerate(np.arange(a, b, 26.0)):
        for side in (-1, 1):
            banners(w, main, side, s, s, every=99, off=2.0, size=(3.0, 8.0), tex=(("feather_red", "feather_gold")[k % 2],))
            w.lamp(main.place(s, side * 15.4, 1.0), (255, 170, 90), .4, LAMP_ROW, 14, 30, tag_(s))
for x, y, z, size, tex in ((250, 130, 46, 30, "balloon_a"), (400, -120, 60, 34, "balloon_b"), (-120, -110, 40, 30, "balloon_c"), (-420, 90, 52, 32, "balloon_a"), (60, 170, 70, 26, "balloon_b")):
    for a in ((0, 1, 0), (1, 0, 0)):
        panel(w, (x, y, z), a, UP, size, size, tex, ("balloon", x), CLEAR | BOTH | GLOW, ALWAYS)
for side in (-1, 1):
    crowd(w, main, side, LINE - 40, LINE + 130, off=6, pictures=("crowd_night_a", "crowd_night_b"))
    crowd(w, main, side, END - 150, END - 10, off=6, pictures=("crowd_day", "crowd_night_a"))
for s in (LINE + 60, LINE + 130, END - 40, END - 130):
    pennants(w, main, s, over=8)

# --- the coast in the last light ---
taken = [(560, 250, 5)]
village(w, land, main, -1, SALT0 + 20, at(520, 60), rows=1, seed=4, taken=taken)
village(w, land, main, -1, at(560, 110), at(600, 322), rows=2, seed=5, taken=taken)
village(w, land, main, -1, at(660, 330), at(745, 330), rows=1, seed=6, taken=taken)
palms(w, main, 1, SALT0 + 24, at(540, 40), every=20)
palms(w, main, 1, at(560, 90), at(560, 260), every=24)
lanterns(w, main, at(560, 150))
lanterns(w, main, at(560, 210))
lanterns(w, main, at(690, 330))
for x, y, size in ((660, 60, 12), (700, 180, 14), (640, 230, 10), (760, 20, 13)):
    panel(w, (x, y, size * .7 - .8), unit([.3, 1, 0]), UP, size, size * 1.45, "sailboat", ("boat", x), CLEAR | BOTH, ALWAYS)
spots(w, main, SALT0 + 30, YARD, ((255, 176, 90), (255, 140, 80)), every=60, high=10, reach=20, power=120)


# --- the harbour: containers, a crane, and the quay that turns over ---
def stacks(side, a, b, high, seed, off=4.0):
    """Blocks of containers beside the road, two long and up to so many high."""
    rng = np.random.default_rng(seed)
    for s in np.arange(a, b - 24, 26.5):
        h = int(rng.integers(max(1, high - 2), high + 1))
        p, f, _, d = main.frame(s + 12.6, side * (8 + off))
        f, d = unit(f * [1, 1, 0]), unit(d * [1, 1, 0]) * side
        tag = ("stack", side, round(s))
        p = p - UP
        for j in range(h):
            panel(w, p + UP * (1.3 + 2.6 * j), -f * side, UP, 24.6, 2.6, "container_" + "abcdef"[int(rng.integers(6))], tag, 0, ALWAYS, (256, 128))
        panel(w, p - f * 12.3 + d * 2.5 + UP * 1.3 * h, np.cross(f, UP), UP, 5, 2.6 * h, "rust_plate", tag, 0, ALWAYS, (160, 83 * h))
        if side > 0:
            w.lamp(p + UP * (2.6 * h + 1), (255, 90, 60), .5, 0, 10, 0, tag)


stacks(-1, YARD - 6, at(850, 330), 4, 1)
stacks(1, YARD - 30, at(870, 330), 4, 2)
CRANE = at(815, 330)
p, f, _, d = main.frame(CRANE)
f, d = unit(f * [1, 1, 0]), unit(d * [1, 1, 0])
for x in (-11, 11):
    panel(w, p + d * x + UP * 11, d, UP, 3, 24, "crane_steel", ("crane", 0), CLEAR | BOTH, ALWAYS, (64, 512))
panel(w, p + UP * 23, d, UP, 56, 4, "crane_steel", ("crane", 0), CLEAR | BOTH, ALWAYS, (1024, 128))
for x in (-26, 26):
    w.lamp(p + d * x + UP * 26, (255, 60, 40), .9, LAMP_BLINKS, 10, 0, ("crane", 0))
for k, s in enumerate(np.arange(R0 - 16, R1 + 20, 24)):
    arch(w, main, s, ("orange", "cyan", "pink")[k % 3], high=7, thick=.5)
    w.lamp(main.place(s, 0, 7), ((255, 160, 80), (110, 210, 255), (255, 100, 170))[k % 3], 0, 0, 24, 90, tag_(s), glow=False)
for side in (-1, 1):
    tube(w, main, side, R0 - 24, R1 + 24, "orange" if side < 0 else "cyan", h=1.05, thick=.22)
spots(w, main, YARD, R0 - 20, ((255, 180, 100), (120, 210, 255)), every=52, high=10, reach=20, power=130)

# --- the town: canyons of houses, signs, a tram that crosses, light that runs ---
N = 13.0                                                         # half as wide is the gap for the trams
canyon(w, main, -1, CITY0 - 4, TRAM - N, floors=(5, 6, 7), seed=11, signs=.6, pitch=29)
canyon(w, main, 1, CITY0 - 4, TRAM - N, floors=(4, 5, 6), seed=12, signs=.6, pitch=29)
canyon(w, main, -1, TRAM + N, CITY1 + 4, floors=(5, 6, 8), seed=13, signs=.6, pitch=29)
canyon(w, main, 1, TRAM + N, CITY1 - 20, floors=(4, 5, 6), seed=14, signs=.6, pitch=29)
p, f, u, d = main.line.at(TRAM)
f, d = unit(f * [1, 1, 0]), unit(d * [1, 1, 0])
for side in (-1, 1):
    a, b = p + d * side * 8.2, p + d * side * 74
    for q in (a, b):
        q[2] = p[2]
    pave(w, sorted([tuple(q + f * n - UP * .03) for q in (a, b) for n in (-N, N)], key=lambda v: np.arctan2(v[1] - (a + b)[1] / 2, -(v[0] - (a + b)[0] / 2))), "wet_plain", 4, WET, ("lane", side))
    panel(w, b + UP * 9, -d * side if 0 else f * side * -1, UP, 28, 24, "block_e", ("lane", side), WINDOWS | BOTH, ALWAYS, (224, 256))
    for n in (-N, N):
        panel(w, (a + b) / 2 + f * n + UP * 9, d, UP, 60, 20, "block_b", ("lane", side), WINDOWS | BOTH, ALWAYS, (480, 213))
    w.lamp(p + d * side * 30 + UP * 7, (255, 170, 80), .5, 0, 26, 130, ("lane", side))
for x in (-10, 10):
    signal(w, main.place(TRAM - 14, x, 6.5), f, 5, (22, 21, 20), glow=1.2)
STEP = 20.0
for k, s in enumerate(np.arange(CITY0, CITY1 - 1, STEP)):        # sixteen styles, one for every twenty metres, over and over
    for side in (-1, 1):
        a, b = (main.place(q, side * 8.35, 1.15) for q in (s + 1, s + STEP - 1))
        v = TUBES["cyan" if side < 0 else "pink"] * 16
        w.face([a, a + UP * .55, b + UP * .55, b][::-side], [(8, v + 14), (8, v + 2), (120, v + 2), (120, v + 14)][::-side], "tubes", BOTH | GLOW, ALWAYS, ("run", k), 30 + k % 16)
spots(w, main, R1 + 40, ARENA, ((255, 70, 160), (60, 180, 255), (255, 170, 90)), every=46, high=11, reach=20, power=150, side=4)

# --- thunder over the arena ---
for side, a, b in ((1, at(420, 770), at(420, 860)), (-1, at(420, 790), at(395, 910)), (1, at(380, 930), P0 - FAN - 8)):
    crowd(w, main, side, a, b, pictures=("crowd_rain",))
    crowd(w, main, side, a, b, off=5, high=7, pictures=("crowd_rain",))
for x, y in ((490, 800), (340, 850), (480, 980)):
    g = float(land.height(x, y))
    look = unit(np.array([420.0 - x, 860.0 - y, 0]))
    right = np.cross(look, UP)
    for a in (right, look):
        panel(w, (x, y, g + 19), a, UP, 2.4, 38, "crane_steel", ("mast", x), CLEAR | BOTH, ALWAYS, (64, 1024))
    panel(w, np.array([x, y, g + 42.0]) + look * .4, -right, UP, 17, 11, "floodlight", ("mast", x), GLOW | BOTH, ALWAYS)
for k, s in enumerate(np.arange(ARENA + 10, P0 - FAN, 40)):
    w.lamp(main.place(s, (-3, 3)[k % 2]) + UP * 11, (214, 230, 255), 0, 0, 21, 330, tag_(s), glow=False)
for s in (P0 - FAN + 6, P1 + FAN - 6, LEAP + GAP + 8):
    arch(w, main, s, "amber" if s < LEAP else "cyan", high=9, thick=.6)
panel(w, (-16, 985, 10.0), unit([1.0, .2, 0]), UP, 60, 13, "hull", ("ship", 0), CLEAR | BOTH, ALWAYS, (384, 128))

# --- the glacier ---
RING = [(12.4, 5.6), (14.2, 12.0), (9.4, 18.2), (0.0, 20.0), (-9.4, 18.2), (-14.2, 12.0), (-12.4, 5.6)]


def put(s, x, h):
    p, f, u, d = main.line.at(s)
    return p + d * x + u * h


main.room("tunnel", I0, I1)
for lo, hi in pieces(main, I0, I1):
    for layer, long in ((NEAR, 16.0), (FAR, 48.0)):
        s = steps(lo, hi, long)
        for a, b in zip(s, s[1:]):
            for k, ((x0, h0), (x1, h1)) in enumerate(zip([(8, 2.2), *RING], [*RING, (-8, 2.2)])):
                day = int(a // 32) % 3 == 1 and k in (2, 3, 4, 5)
                w.face([put(a, x0, h0), put(a, x1, h1), put(b, x1, h1), put(b, x0, h0)], [(a * 10.7, k * 48), (a * 10.7, k * 48 + 48), (b * 10.7, k * 48 + 48), (b * 10.7, k * 48)], "ice_day" if day else "ice_deep", BOTH, layer, ("vault", round(lo)))
    for k, s in enumerate(np.arange(lo + 10, hi, 30)):
        w.lamp(put(s, 0, 9), ((190, 240, 255), (60, 150, 255), (170, 130, 255))[(k + int(lo)) % 3], 0, 0, 26, 90, tag_(s), glow=False)
for s, ahead in ((I0, 1), (I1, -1)):
    inner = [(9.0, -1.0), (9, 2.4), *RING, (-9, 2.4), (-9.0, -1.0)]
    outer = [(70, -14), (70, 4), (66, 20), (50, 34), (26, 42), (0, 44), (-26, 42), (-50, 34), (-66, 20), (-70, 4), (-70, -14)]
    for i in range(len(inner) - 1):
        q = [put(s, *inner[i]), put(s, *outer[i]), put(s, *outer[i + 1]), put(s, *inner[i + 1])]
        t_ = [(x * 10.7, -h * 10.7) for x, h in (inner[i], outer[i], outer[i + 1], inner[i + 1])]
        w.face(q[::ahead], t_[::ahead], "ice_day", BOTH, ALWAYS, ("mouth", round(s)))
for k in range(6):                                               # northern lights over the mountain
    a0, a1 = np.radians(200 + k * 24), np.radians(200 + (k + 1) * 24)
    p, q = (np.array([-250 + 330 * np.cos(a), 600 + 330 * np.sin(a), 0]) for a in (a0, a1))
    with zone(w, f"aurora_{k}", show=[(P1, H0 + 6), (H1 - 14, SNOW1 - 60)]):
        w.face([p + UP * 90, p + UP * 230, q + UP * 230, q + UP * 90], [(0, 128), (0, 0), (128, 0), (128, 128)], "aurora", CLEAR | BOTH | GLOW, ALWAYS, ("aurora", k))

# --- the hotel ---
underpass(w, main, H0, H1, tex="hall_wall", roof="marble", high=9.0, every=26, colour=(255, 206, 130), power=150)
overlay(w, main, H0 + .5, H1 - .5, "carpet", 6.0, x0=-3, x1=3, lift=.04, flags=0)
for s in np.arange(H0 + 14, H1, 26):
    p, f, u, d = main.line.at(s)
    for a in (d, f):
        panel(w, p + UP * 7.0, a, UP, 4.4, 4.0, "chandelier", tag_(s), CLEAR | BOTH | GLOW, ALWAYS)
for side in (-1, 1):
    crowd(w, main, side, H0 + 8, H1 - 8, off=.05, high=2.6, pictures=("guests",))
def front(s, way):
    """The face of the house that one sees looking along the race (1) or back at it (-1)."""
    p, f, u, d = main.line.at(s)
    f, d = unit(f * [1, 1, 0]), unit(d * [1, 1, 0])
    for x, wide in ((-24.0, 30), (24.0, 30)):
        panel(w, p + d * x + UP * 12 - f * way * .1, d * way, UP, wide, 26, "hotel_front", ("front", way), GLOW | BOTH, ALWAYS, (384, 256))
    panel(w, p + UP * 17 - f * way * .1, d * way, UP, 16.6, 16, "hotel_front", ("front", way), GLOW | BOTH, ALWAYS, (192, 128))


with zone(w, "front", show=[(I0 - 60, H0 + 4)]):
    front(H0, 1)
with zone(w, "back", show=[(H1 + 2, SNOW1)]):
    front(H1, -1)

# --- downhill: firs, boards with arrows, cabins over the road ---
snowy = lambda x, y, z: x < -60 and y > 215 and not (y > 560 and -200 < x < -110)
print("firs", plants(w, land, "fir_snow", (6, 11), snowy, density=20, near=34, seed=3, far=2))
for x, y, side in ((-412, 474, 1), (-412, 338, -1), (-318, 322, 1), (-318, 190, -1)):
    s = at(x, y)
    k = main.line.at(s + 12)[1] @ np.cross(UP, main.line.at(s - 12)[1])
    arrows(w, main, s, 1 if k > 0 else -1, many=3, gap=10)
for k, (x, y, z) in enumerate(((-360, 440, 46), (-370, 375, 41), (-352, 290, 36), (-240, 520, 50))):
    for a in ((1, 0, 0), (0, 1, 0)):
        panel(w, (x, y, z), a, UP, 6, 6, ("cabin_red", "cabin_yellow", "cabin_blue")[k % 3], ("cabin", k), BOTH | GLOW, ALWAYS)
    w.lamp((x, y, z + 4), (255, 220, 150), .6, 0, 8, 0, ("cabin", k))
spots(w, main, SNOW0 + 20, I0 - 20, ((190, 220, 255), (255, 200, 130)), every=50, high=9, reach=20, power=130)
spots(w, main, I1 + 20, H0, ((255, 200, 130),), every=44, high=9, reach=20, power=130)
spots(w, main, H1 + 10, SNOW1, ((255, 200, 130), (190, 220, 255)), every=44, high=9, reach=20, power=130)
for s in np.arange(H1 + 16, SNOW1, 40):
    for side in (-1, 1):
        if not (side > 0 and C0 - 84 < s < C0 + 40):
            w.lamp(main.place(s, side * 8.6, 1.6), (255, 190, 110), .4, LAMP_ROW, 10, 0, tag_(s))

for x, y in ((-376, 480), (-420, 405), (-365, 330), (-310, 250), (-400, 180)):
    lanterns(w, main, at(x, y), colours=((255, 170, 70), (255, 90, 70), (120, 220, 160)))
crowd(w, main, -1, at(-392, 480), at(-420, 380), pictures=("crowd_night_a", "crowd_night_b"))
crowd(w, main, 1, at(-330, 330), at(-310, 240), pictures=("crowd_night_b", "crowd_night_a"))
crowd(w, main, 1, at(-160, 590), at(-200, 480), pictures=("crowd_night_a", "guests"))

# --- the lighthouse, and the road that the sea has taken ---
HOUSE = np.array([-876.0, 92.0, 0])
for k in range(8):
    a, b = np.pi / 4 * k, np.pi / 4 * (k + 1)
    for z0, z1, r0, r1, tex in ((-4, 5, 13, 11, "rock"), (5, 36, 5.4, 3.8, "wall_white"), (36, 38, 5.2, 5.2, "rust_plate"), (43, 48, 4.2, .3, "roof_tile")):
        q = [HOUSE + [r_ * np.cos(t), r_ * np.sin(t), z] for r_, t, z in ((r0, a, z0), (r1, a, z1), (r1, b, z1), (r0, b, z0))]
        w.face(q[::-1], [(0, 256), (0, 0), (64, 0), (64, 256)][::-1], tex, BOTH | (GLOW if tex == "wall_white" else 0), ALWAYS, ("light", 0))
w.lamp(HOUSE + UP * 40.5, (255, 240, 190), 5.0, 0, 30, 0, ("light", 0))
for side in (-1, 1):
    for s in np.arange(SNOW1 + 20, SALT1 - 10, 34):
        w.lamp(main.place(s, side * 8.6, 1.5), (255, 200, 130), .45, LAMP_ROW, 12, 24, tag_(s))
for k, s in enumerate(np.arange(TIDE + 10, SALT1 - 20, 46)):     # what the sea has left of the old road's lamps
    arch(w, main, s, "green" if k % 2 else "cyan", high=6.6, thick=.35)
plants(w, land, "pine", (6, 8), lambda x, y, z: x < -60 and 40 < y < 215 and z > 2 and x > -700, density=7, near=40, seed=8)

for x, y, size, tex, a in ((-690, 60, 13, "sailboat", 20), (-740, 110, 9, "fisher", 70), (-860, 190, 12, "sailboat", 100), (-700, 130, 5, "buoys", 0), (-760, 40, 5, "buoys", 60), (-880, 30, 9, "fisher", 90), (-830, 250, 12, "sailboat", 45)):
    a = np.radians(a)
    high = size * {"sailboat": 1.45, "fisher": .8, "buoys": .6}[tex]
    panel(w, (x, y, high / 2 - .5), [np.cos(a), np.sin(a), 0], UP, size, high, tex, ("boat", x), CLEAR | BOTH, ALWAYS)
w.lamp((-740, 110, 6), (255, 190, 110), .6, 0, 12, 0, ("boat", -740))
w.lamp((-880, 30, 6), (255, 190, 110), .6, 0, 12, 0, ("boat", -880))

# --- at the line ---
q = np.array([LINE, LINE + 3])
strip(w, main, q, np.c_[np.full(2, -15), np.full(2, .03)], np.c_[np.full(2, 15), np.full(2, .03)], "start_line", ROAD, ALWAYS, ("line", 0), size=(4.0, 4.0))
gantry(w, main, LINE + 2, ["board_ads_c", "board_ads_a", "board_ads_d"], wide=8, high=3.4, bottom=6.4)

# --- what the race needs ---
lap(w, (main, None, None))
grid(w, main, LINE)
w.thing("start", main, LINE - 60, p=(0,))
cut(w, main, C0, chute, often=40)
way_sign(w, main, C0, chute, warn=0)                             # ninety metres before it one is still in the hotel
lip_marks(w, main, LEAP, half=8.0)
for s in (60, 200, 380, 520):
    pad(w, chute, s, 0, wide=4)
for k, s in enumerate((SALT0 + 60, YARD - 20, CITY0 - 20, ARENA - 10, P0 - 30, LEAP + 20, I0 + 60, H1 + 40, SNOW1 + 60, TIDE + 40, SALT1 + 120)):
    w.thing("area", main, s, name="hour_" + "abcdefghijk"[k])
w.thing("area", main, CRANE + 1, name="hook_0")
w.thing("area", main, CITY0, name="mile_begins")
w.thing("area", main, CITY1, name="mile_ends")
w.thing("area", main, TRAM, name="tram")
w.thing("area", main, P0 + 72, name="shutter_0")
w.thing("area", main, P0 + 150, name="shutter_1")
for k, (s, x) in enumerate(((at(420, 800), -3), (at(420, 850), 3), (at(330, 930), -3), (at(-690, 180), 3.4), (at(-680, 0, 2000), -3.4))):
    w.thing("area", main, s, x, name=f"puddle_{k}")
for k, s in enumerate((I0 + 50, I0 + 105, I0 + 160)):
    w.thing("area", main, s, (-3.5, 3.5, 0)[k], name=f"icicle_{k}")
w.thing("area", place=tuple(HOUSE + UP * 40.5), name="beacon")
for s, x in ((LINE + 170, 7), (at(560, 130), -4), (R0 - 14, 0), (at(740, 720), 4), (at(560, 720), -4), (P0 + 110, 24), (LEAP - 30, 0), (I0 + 20, 0), (H0 + 60, 0), (at(-560, 180), -4), (at(-520, 0, 2000), 6), (at(-240, 0, 2000), -6)):
    pad(w, main, s, x, wide=5)
tapes(w, main, at(470, 0), 0)
tapes(w, main, at(700, 330), 0)
tapes(w, main, R0 + 100, 0)
tapes(w, main, at(610, 720), 0)
tapes(w, main, P0 + 50, 18)
tapes(w, main, at(-160, 580), 0)
tapes(w, main, at(-460, 180), 0)
tapes(w, main, at(-400, 0, 2000), 0)
for s, x, y in ((LINE + 90, -6, 6), (at(535, 30), -4, -5), (at(560, 240), 4, -2), (at(890, 370), 5, 5.5), (at(780, 720), -3, 3), (at(424, 744), 5, 5.5), (P0 + 90, -4, -22), (at(-150, 860), -5, -5.5), (at(-400, 470), -5, -5.5), (at(-310, 230), 5, 5.5), (at(-795, 130), 5, 5.5), (at(-330, 0, 2000), 6, -6)):
    bulbs(w, main, s, x, y)
w.write("build/gp_night.raw")
