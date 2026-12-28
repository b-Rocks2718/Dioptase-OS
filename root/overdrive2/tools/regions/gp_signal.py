"""SIGNAL STREET: one light rules the whole town. On green the rails belong to whoever races, on red to the trams.

The lap runs up Signal Street between its signs to a light as high as a house, over a crossing where trams come out
between the houses; left and right through the night market up Lantern Hill; over its top and down the avenue in leaps,
trams climbing towards one between the lanes; to the fork: the underpass is shorter and on green full of arrows that push,
on red trams come through it; the way over it is always free. Round a tower, along the canal, or straight over it.
"""
import numpy as np
from kit import *
from kit.town import apart, UP

w = World("gp_signal", horizon=1, dusk=(245, 7), dawn=(70, 6), seed=2, rich=110, visibility=700)

# --- roads ---
A, B, C, D = 70, 60, 66, 112
main = circuit(w, "Signal", [(0, -115), (0, 342, A), (172, 342, B), (172, 506, C), (712, 506, D), (712, 270, 140), (752, 170, 105), (694, 60, 105), (712, -30, 140), (712, -210, 66), (512, -210, 56), (432, -290, 56),
                             (290, -290, 56), (210, -210, 56), (0, -210, 50)],
               [(0, -115, 10), (0, 150, 10), (0, 300, 13), (60, 342, 16), (172, 440, 32), (262, 506, 44), (310, 506, 43), (345, 506, 37), (380, 506, 36.5), (440, 506, 27), (475, 506, 26.5), (560, 506, 13), (650, 500, 10),
                (712, 330, 10), (740, 190, 17), (712, 90, 18), (705, -40, 10), (600, -210, 9), (360, -290, 9), (60, -210, 10)],
               width=16, lanes=3, sides=("wall", "wall"))
at = lambda x, y, after=0.0: near(main, x, y, after)
hump(w, main, at(314, 506), high=1.3, down=30, ramp=26)          # over the top of the hill,
hump(w, main, at(410, 506), high=1.0, down=30, ramp=24)          # over the next terrace,
hump(w, main, at(374, -290, 1900), high=2.4, down=36, ramp=32)   # and over the bridge
FORK, BACK = at(712, 322), at(712, -44)
under = w.road("Under", [main.at(FORK).out(14), (698, 236, 3.4, 260), (716, 90, 2.8, 260), (725, 30, 3.6, 260), main.at(BACK).into(-14)], width=12, lanes=3, ground="concrete", sides=("wall", "wall"))
Q0, Q1 = at(585, -210, 1900), at(146, -210, 1900)
quay = w.road("Quay", [main.at(Q0).out(12), (500, -198, 9.6), (230, -198, 9.6), main.at(Q1).into(12)], width=8, lanes=1, ground="gravel", sides=("wall", "wall"))
CANAL = (320.0, 380.0)                                           # from where to where, east
leap(w, quay, near(quay, CANAL[1] + 4, -198), gap=CANAL[1] - CANAL[0] + 8, high=2.6, ramp=40)
q0, q1 = near(quay, CANAL[1] + 4, -198), near(quay, CANAL[0] - 4, -198)

# --- places along the lap ---
CROSS = at(0, 170)                                               # where the tram crosses
AV0, AV1 = at(300, 506), at(612, 506)                            # the avenue from side street to side street
OV0, OV1 = at(738, 215), at(698, 45)                             # the way over, on its bridge
CA0, CA1 = at(CANAL[1] + 6, -290, 1900), at(CANAL[0] - 6, -290, 1900)
RED, AMBER, GREEN, STOP = 10, 11, 12, 13                         # lamp styles that gp_signal.c switches
LINE = 104.0
N = 9                                                            # half a side street
main.free.append((OV0, OV1, "bridge"))
main.free.append((CA0, CA1, "bridge"))
print("fork", FORK, BACK, "quay", Q0, Q1, "cross", CROSS, "avenue", AV0, AV1, "over", OV0, OV1, "under", under.length, "of", BACK - FORK, "quay", quay.length, "of", Q1 - Q0)

# --- faces: the road ---
HILL0, HILL1 = at(40, 342), at(290, 506)
UN0, UN1 = near(under, 698, 262), near(under, 726, 8)            # the roof over the underpass
RAIL0, RAIL1 = AV0 + 20, AV1 - 20                                # tracks lie in the avenue
for a, b, kind in ((0, CROSS - N, "wet"), (CROSS + N, HILL0, "wet"), (HILL0, HILL1, "cobbles"), (HILL1, RAIL0, "wet"), (RAIL1, main.length, "wet")):
    surface(w, main, a, b, kind=kind, wet=True, step=12.0, far=24)
overlay(w, main, CROSS - N, CROSS + N, "wet_net", 8, lift=0, flags=WET, layer=ALWAYS, step=9)
for x0, x1, tex in ((-8, -4.6, "wet_plain"), (-4.6, -.6, "wet_track"), (-.6, .6, "wet_plain"), (.6, 4.6, "wet_track"), (4.6, 8, "wet_plain")):
    overlay(w, main, RAIL0, RAIL1, tex, 4, x0, x1, lift=0, flags=WET, step=12)
overlay(w, main, RAIL0, RAIL1, "wet_far", 16, lift=0, flags=WET, layer=FAR, step=24)
surface(w, under, kind="concrete", step=12.0, far=24)
surface(w, quay, 0, q0 - 120, kind="cobbles", step=12.0, far=24, wet=True)
surface(w, quay, q0 - 120, q0 - 22, kind="cobbles", step=12.0, far=24, wet=True)
surface(w, quay, q0 - 22, q0, kind="wood_deck", step=12.0, far=24)
surface(w, quay, q1, None, kind="cobbles", step=12.0, far=24, wet=True)
quay.ground("cobbles", 0, q0 - 120).ground("cobbles", q0 - 120, q0 - 22).ground("wood", q0 - 22, q0).ground("cobbles", q1 + 2, quay.length)

# --- the town ---
town = rolling([main], skip=[(main, FORK + 20, BACK - 20)])
land = Land(w, town, near=4.0, far=15.0)
# Behind the houses of a street nobody sees the ground, and it would cost a third of all that is painted: there is only a
# strip of pavement there. Land lies round the fork and on the quay.
STREETS = [(0, AV1 + 40), (BACK + 90, Q0 - 90), (Q1 + 90, main.length)]
for a, b in STREETS:
    main.free.append((a, b, "street"))
    for side in (-1, 1):
        beside(w, main, side, [("concrete_plain", 4.6, .02, 4)], a, b, step=24, far=48)
large = lambda x, y: abs(x % 25) < .01 and abs(y % 25) < .01      # a corner of the large pieces between the roads: on the quay
hole = lambda x, y, z: (CANAL[0] - 1 < x < CANAL[1] + 1 and -281 < y < 81    # they would lie under everything and be painted first
                        or not (580 < x < 820 and -60 < y < 430 or 130 < x < 590 and y < -180 and not large(x, y)))
P, C_, G_ = "wall_pink", "wall_cyan", "wall_gold"
HIGH, LOW, MIDDLE = (5, 6, 7, 8), (3, 4, 4, 5), (4, 5, 6)

canyon(w, main, -1, 0, CROSS - N, floors=HIGH, seed=11, signs=.8)
canyon(w, main, 1, 0, CROSS - N, floors=HIGH, seed=12, signs=.8)
canyon(w, main, -1, CROSS + N, at(30, 350), floors=HIGH, seed=13, signs=.8)
canyon(w, main, 1, CROSS + N, at(2, 262), floors=HIGH, seed=14, signs=.8)
# The night market and the hill.
canyon(w, main, -1, at(30, 350), at(176, 430), floors=LOW, seed=15, signs=.5, pitch=16)
canyon(w, main, 1, at(66, 342), at(150, 335), floors=(3, 4), seed=16, signs=.5, pitch=16)
canyon(w, main, 1, at(172, 392), at(196, 480), floors=(3, 4), seed=17, signs=.4, pitch=16)
canyon(w, main, -1, at(172, 430), at(250, 506), floors=(3, 4), seed=18, signs=.4, pitch=16)
# Down the avenue.
for side, k in ((-1, 19), (1, 20)):
    canyon(w, main, side, AV0 + 18, AV1 - 18, floors=MIDDLE, seed=k, signs=.45)
canyon(w, main, -1, AV1 + 2, at(722, 262), floors=HIGH, seed=21, signs=.6, pitch=24)
# Round the south bend, along the canal, home.
canyon(w, main, -1, at(712, -90), at(470, -250, 1900), floors=MIDDLE, seed=22, signs=.5)
canyon(w, main, -1, at(470, -250, 1900), CA0 - 6, floors=(4, 5), seed=23, signs=.5, back=True)
canyon(w, main, -1, CA1 + 6, main.length, floors=(5, 6, 7, 8), seed=24, signs=.6)
canyon(w, main, 1, Q1 + 40, main.length, floors=MIDDLE, seed=25, signs=.6)
canyon(w, main, 1, at(712, -80), at(712, -140), floors=MIDDLE, seed=26, signs=.5)
canyon(w, main, 1, at(660, -210, 1900), Q0 - 4, floors=(4, 5), seed=27, signs=.4)
canyon(w, main, 1, at(440, -270, 1900), CA0 - 8, floors=(3, 3, 4), seed=28, signs=.4, depth=22, back=True)
canyon(w, main, 1, CA1 + 8, at(262, -270, 1900), floors=(3, 3, 4), seed=29, signs=.4, depth=22, back=True)
# Sheds and stacks on the quay.
for side in (-1, 1):
    for a, b in ((near(quay, 572 if side > 0 else 478, -198), q0 - 2), (q1 + 4, near(quay, 160 if side > 0 else 246, -198))):
        n = int((b - a) / 14)
        for k in range(n):
            s = a + (k + .5) * (b - a) / n
            p, f, u, d = quay.frame(s, side * (4 + 2.6))
            h = 2 if (k * 7 + side) % 3 else 3
            for j in range(h):
                tex, tag = "container_" + "abcdef"[(k * 5 + j * 3 + side) % 6], ("stack", side, k // 2)
                q = p + UP * (1.3 + 2.6 * j)
                panel(w, q, -f * side, UP, 12.2, 2.6, tex, tag, 0)
                if side < 0:                                     # the detour passes behind these
                    panel(w, q - d * 2.5, -f, UP, 12.2, 2.6, tex, tag, 0)
                if j == 2 or k == 0:
                    panel(w, q - f * 6.1 + d * side * 1.25, d, UP, 2.5, 2.6, "rust_plate", tag, 0, uv=(64, 64))
# Towers round the square and beside the way over, where one is as high as their fifth floor.
for x, y, a, b, h, tex, crown in ((770, 250, 20, 20, 44, "block_a", "pink"), (790, 180, 22, 18, 58, "block_c", "cyan"), (776, 110, 18, 20, 38, "block_e", "amber"), (668, 190, 18, 20, 46, "block_b", "violet"),
                                  (646, 120, 20, 20, 60, "block_d", "cyan"), (652, 40, 18, 18, 36, "block_f", "pink"), (760, 30, 20, 20, 50, "block_b", "green"), (640, 300, 26, 22, 52, "block_c", "amber"),
                                  (620, 400, 22, 22, 40, "block_a", None), (570, 440, 20, 20, 34, "block_e", None), (90, 260, 22, 22, 40, "block_d", None), (250, 440, 20, 20, 30, "block_f", None),
                                  (440, 60, 30, 30, 90, "block_c", "red"), (260, 100, 26, 26, 70, "block_a", "cyan"), (420, 300, 26, 26, 66, "block_b", "pink")):
    tower(w, x, y, 8, a, b, h, tex, crown=crown)

GAPS = {-1: [(CROSS - N, CROSS + N), (AV0 - 2, AV0 + 16), (AV1 - 16, AV1 + 2)], 1: [(CROSS - N, CROSS + N), (AV0 - 2, AV0 + 16), (AV1 - 16, AV1 + 2)]}


def between(a, b, holes):
    """What is left of a stretch without some others."""
    for lo, hi in sorted(holes):
        if a < lo < b:
            yield a, lo
        if lo < b:
            a = max(a, hi)
    if b > a + 2:
        yield a, b


for side, tex in ((-1, P), (1, C_)):
    for a, b, t in ((0, HILL0, tex), (HILL0, HILL1, G_), (HILL1, FORK - (90 if side > 0 else 0), tex), (FORK, BACK - (90 if side < 0 else 0), tex), (BACK + (60 if side < 0 else 0), Q0 - (84 if side > 0 else 0), tex), (Q0, Q1 - (0), tex), (Q1 + (84 if side > 0 else 0), main.length, tex)):
        for c, d in between(a, b, GAPS[side]):
            border(w, main, side, c, d, t)
    for a, b in ((10, UN0), (UN1, under.length - 10)):
        border(w, under, side, a, b, "tiles_under", high=1.0)
    border(w, quay, side, 20, q0, "leap_lip", cover=2)
    border(w, quay, side, q1, quay.length - 20, "leap_lip", cover=2)

bridge(w, main, OV0, OV1, ground=lambda x, y: 9.0, piers=0, rails=False, span=12)
bridge(w, main, CA0, CA1, ground=lambda x, y: 3.0, piers=0, rails=False, span=12)
underpass(w, under, UN0, UN1)
for k, s in enumerate(np.arange(UN0 + .5, UN1 - 18, 30)):         # gates of light: green, or red with the trams
    arch(w, under, s, "green", high=5.2, off=-.35, thick=.35, style=GREEN)
    arch(w, under, s + 15, "red", high=5.2, off=-.35, thick=.35, style=RED)
p, f, u, d = under.frame(UN0)
for x, wide in ((-7.4, 2.4), (11.2, 10)):                        # the front of it
    panel(w, p + d * x + u * 3.5, d, u, wide, 9, "concrete", ("front",), 0, ALWAYS, (32 * wide, 288))
panel(w, p + d * 3.8 + u * 6.8, d, u, 24.8, 2.4, "leap_lip", ("front",), GLOW, ALWAYS, (768, 128))
for side in (-1, 1):
    tube(w, under, side, 24, UN0, "green", h=1.05, thick=.2)
    tube(w, under, side, UN1, under.length - 24, "green", h=1.05, thick=.2)

w.style = 15                                                     # the ground keeps apart from the road, which is painted first
land.lay(lambda x, y, z, steep: "concrete" if steep > .3 else "concrete_plain", reach=10, cell=60.0, mid_reach=20.0, far_cell=100.0, far_reach=150.0, skip=hole)
sea(w, 4.6, CANAL[0], -400, CANAL[1], 81, cell=60, tex="river")
apart(w)
for x, way in ((CANAL[0], 1), (CANAL[1], -1)):
    for y in range(-280, 81, 40):
        q = [(x, y + 40 * (way < 0), 3), (x, y + 40 * (way < 0), 9.3), (x, y + 40 * (way > 0), 9.3), (x, y + 40 * (way > 0), 3)]
        w.face(q, [(0, 100), (0, 0), (640, 0), (640, 100)], "quay", BOTH, ALWAYS, ("quay", x, y // 80))
        w.lamp((x - way * 1.5, y + 10, 14), (255, 200, 120), .5, LAMP_ROW, 14, 40, ("quay", x, y // 80))

# --- side streets of the trams ---
Z = main.line.at(CROSS)[0][2]
for side in (-1, 1):
    x0, x1 = sorted((side * 7.5, side * 92))
    pave(w, [(x0, 170 - N, Z - .03), (x0, 170 + N, Z - .03), (x1, 170 + N, Z - .03), (x1, 170 - N, Z - .03)], "wet_plain", 4, WET, ("lane", side))
    u = (x1 - x0) * 32
    w.face([(x0, 167.6 - 2, Z + .02), (x0, 167.6 + 2, Z + .02), (x1, 167.6 + 2, Z + .02), (x1, 167.6 - 2, Z + .02)], [(0, 0), (128, 0), (128, u), (0, u)], "road_rails", CLEAR, NEAR, ("lane", side))
    w.face([(x0, 172.4 - 2, Z + .02), (x0, 172.4 + 2, Z + .02), (x1, 172.4 + 2, Z + .02), (x1, 172.4 - 2, Z + .02)], [(0, 0), (128, 0), (128, u), (0, u)], "road_rails", CLEAR, NEAR, ("lane", side))
    for y, k in ((170 - N, 1), (170 + N, -1)):                   # its houses beyond the corner ones
        panel(w, (side * 60, y, Z + 9), (k, 0, 0), (0, 0, 1), 66, 20, "block_b", ("lane", side), WINDOWS, ALWAYS, (528, 213))
    panel(w, (side * 92, 170, Z + 9), (0, -side, 0), (0, 0, 1), 20, 22, "block_e", ("lane", side), WINDOWS, ALWAYS, (160, 235))
    w.lamp((side * 50, 170, Z + 7), (255, 170, 80), .5, 0, 26, 120, ("lane", side))
    w.lamp((side * 14, 170 - N + .8, Z + 6), (255, 170, 80), .4, 0, 18, 60, ("lane", side))

# --- the light ---
S3 = (RED, AMBER, GREEN)
for x, y, dx, dy, side, h in ((0, 0, 0, 1, -1, 21), (400, 506, 1, 0, -1, 21), (712, 60, 0, -1, -1, 18), (172, 380, 0, 1, -1, 15)):
    s, p = facing(main, x, y, dx, dy, side)
    signal(w, p + np.array([0, 0, 3 + h / 2]), (dx, dy, 0), h, S3, glow=1.4)
for s in (CROSS - 12, FORK - 100, AV0 + 4, AV1 - 40, at(712, -128)):
    p, f, u, d = main.frame(s)
    signal(w, p + u * 7.6, f, 5.4, S3, across=True)
    for x in (-9, 9):
        panel(w, p + d * x + u * 3.6, d, u, .4, 7.6, "pillar", ("sig", round(s)), BOTH, NEAR, (12, 240))
    panel(w, p + u * 6.55, d, u, 18, .3, "pillar", ("sig", round(s)), BOTH, ALWAYS, (512, 8))
# Over the fork: the way over is always free, the underpass only on green.
for s in (FORK - 44, FORK - 2):
    left, right = (float(q[0]) for q in main.halves(np.array([s]), (0, FORK)))
    p, f, u, d = main.frame(s)
    tag = ("fork", round(s))
    panel(w, p + d * (right - left) / 2 + u * 6.3, d, u, left + right + 1.5, .5, "pillar", tag, BOTH, ALWAYS, (512, 14))
    for x in (-left - .5, right + .5):
        panel(w, p + d * x + u * 3, d, u, .5, 7.2, "pillar", tag, BOTH, ALWAYS, (14, 220))
    for x in (-4, 3):
        panel(w, p + d * x + u * 8.5, d, u, 3.6, 3.6, "led_go", tag, GLOW, ALWAYS)
    x = (8 + right) / 2 if right > 9 else 9
    panel(w, p + d * x + u * 8.8 - f * .1, d, u, 4.4, 4.4, "led_stop", (*tag, 1), GLOW | CLEAR, ALWAYS, style=STOP)
    panel(w, p + d * x + u * 8.8, d, u, 4.4, 4.4, "led_go", (*tag, 2), GLOW, ALWAYS, style=GREEN)
    w.lamp(p + d * x + u * 8.8 - f * .5, (255, 50, 40), 1.6, 0, 16, 60, (*tag, 1), style=STOP)
    w.lamp(p + d * x + u * 8.8 - f * .5, (50, 255, 130), 1.6, 0, 16, 60, (*tag, 2), style=GREEN)

HOT, COLD, WARM, WHITE = (255, 60, 150), (40, 190, 255), (255, 160, 70), (180, 200, 255)
spots(w, main, 0, HILL0, (HOT, COLD, WARM, COLD))
spots(w, main, HILL0, HILL1, (WARM, (255, 120, 50)), power=80, high=8)
spots(w, main, HILL1, FORK, (WHITE, COLD, HOT))
spots(w, main, BACK, main.length, (WARM, (70, 230, 200), HOT, COLD))
washes(w, main, 0, HILL0, (HOT, COLD, (140, 80, 255), COLD, HOT, (60, 230, 190)), power=1100)
washes(w, main, HILL0, HILL1 - 30, (WARM, (255, 90, 60)), high=17, power=300)
washes(w, main, AV0, FORK - 30, (COLD, WHITE, (110, 110, 255)))
for a, b in ((0, q0), (q1, quay.length)):
    spots(w, quay, a, b, (WARM, COLD), every=40, high=16, reach=26, power=420, side=1.5)
washes(w, main, BACK, CA0, (HOT, WARM, (140, 80, 255)), power=700)
washes(w, main, CA1, main.length, ((60, 230, 190), COLD, HOT), power=800)
for s in np.arange(20, HILL0, 30):
    lanterns(w, main, s, ((255, 70, 150), (60, 200, 255)), many=4, size=.4)
for s in np.arange(HILL0 + 10, HILL1 - 8, 18):
    lanterns(w, main, s, ((255, 150, 60), (255, 200, 90), (255, 110, 50)), many=4, high=6.0, size=.42)
for s in np.arange(HILL1 + 20, FORK - 60, 30):
    lanterns(w, main, s, ((190, 220, 255),), many=2, high=8.5, size=.45)
for s in np.arange(BACK + 10, main.length, 30):
    lanterns(w, main, s, ((255, 190, 90), (90, 230, 210)), many=3, size=.42)
for k, s in enumerate(np.arange(OV0 - 60, OV1 + 60, 26)):
    if FORK + 14 < s < BACK - 14:
        arch(w, main, s, ("pink", "violet", "cyan", "violet")[k % 4], high=6.6)
        w.lamp(main.place(s, 0, 6), (210, 130, 255), 0, 0, 20, 70, ("arch", main.name, round(s // 40)), glow=False)
# Which way it goes round.
for x, y, dx, dy in ((0, 0, 0, 1), (172, 380, 0, 1), (400, 506, 1, 0), (712, 0, 0, -1), (200, -210, -1, 0)):
    s, p = facing(main, x, y, dx, dy, -1)
    arrows(w, main, s, -1, many=4, gap=9)
s, p = facing(main, 100, 342, 1, 0, 1)
arrows(w, main, s, 1, many=4, gap=9)

# --- at the line ---
q = np.array([LINE, LINE + 3])
strip(w, main, q, np.c_[np.full(2, -8), np.full(2, .03)], np.c_[np.full(2, 8), np.full(2, .03)], "start_line", ROAD, ALWAYS, ("line", 0), size=(4.0, 4.0))
gantry(w, main, LINE + 2, ["board_ads_a", "board_ads_b"], wide=7, high=3, bottom=6.2)
for a, b in ((30, 140), (at(712, 440), at(712, 370)), (at(712, -60), at(712, -120)), (at(60, -205, 1900), main.length)):
    crowd(w, main, 1, a, b)
    crowd(w, main, -1, a, b)
crowd(w, main, 1, at(620, 506), at(700, 450))
for a, b in ((at(80, 342), at(120, 342)), (at(172, 400), at(172, 440))):
    for side in (-1, 1):                                         # the stalls of the night market
        n = int((b - a) / 5)
        for k in range(n):
            s = a + (k + .5) * (b - a) / n
            p, f, u, d = main.frame(s, side * 10.4)
            panel(w, p + UP * 1.7, f * -side, UP, 4.6, 3.6, "stall_" + "ab"[k % 2], ("stall", side, round(s // 32)), 0, ALWAYS)

# --- what the race needs ---
lap(w, (main, None, None))
grid(w, main, LINE)
w.thing("start", main, LINE - 60, p=(0,))
cut(w, main, FORK, under, often=45)
w.style = GREEN                                                  # on red the trams come through here: the arrow goes out with the green light,
way_sign(w, main, FORK, under)
p, f, u, d = under.line.at(5.7)                                  # and a red cross comes on in the same place
f, d = unit(f * [1, 1, 0]), unit(d * [1, 1, 0])
panel(w, p + UP * 6.5 - f * .15, d, UP, 4.6, 4.6, "sign_shut", ("shut",), CLEAR | GLOW, ALWAYS, style=STOP)
w.lamp(p + UP * 6.5 - f * .5, (255, 60, 44), 2.0, 0, 40, 0, ("shut",), style=STOP)
w.style = 18
cut(w, main, Q0, quay, often=30)
way_sign(w, main, Q0, quay)
lip_marks(w, quay, q0, half=4.0)
for s in (q0 + .3, q1 - .3):
    end_face(w, quay, s, 1.6, "concrete")
w.thing("area", main, CROSS, name="tram_cross")
w.thing("area", main, AV0, name="tram_top")
w.thing("area", main, AV1, name="tram_foot")
for s in (40, 110, 180, 250):
    pad(w, under, s, 0)
pad(w, main, at(284, 506), 4)
pad(w, main, at(712, -100), -4)
pad(w, main, CA0 - 34, 0)
tapes(w, main, at(0, 230), 0)
tapes(w, main, at(690, 500), 0)
tapes(w, main, at(640, -210, 1900), 0)
bulbs(w, main, at(0, 40), 5, 2)
bulbs(w, main, at(20, 325), 5, 6)
bulbs(w, main, at(150, 350), -5, -6)
bulbs(w, main, at(190, 490), 5, 6)
bulbs(w, main, at(420, 506), 0, 0)
bulbs(w, main, at(742, 190), 5, 5)
bulbs(w, main, at(710, 90), -5, -5)
bulbs(w, main, at(695, -195, 1900), 5, 6)
bulbs(w, main, at(300, -290, 1900), 0, -4)
bulbs(w, main, at(12, -195, 1900), 5, 6)
bulbs(w, quay, near(quay, 470, -198), 0, 0)
pad(w, quay, q0 - 64, 0, wide=5)                                 # over the canal with it, by everybody
w.write("build/gp_signal.raw")
