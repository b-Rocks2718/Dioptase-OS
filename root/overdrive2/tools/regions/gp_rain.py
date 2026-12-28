"""RAIN RING: an arena in a thunderstorm, and a knot in the lap.

An oval with banked ends under floodlights, and in it a loop that crosses its own way: whoever comes out of it leaps over
the heads of those who are only on their way in. Umbrellas by the thousand, puddles that grow from lap to lap. In the
last lap lightning strikes and the floodlights go out (gp_rain.c): then there are only headlamps, the light in the walls,
and now and then a flash in which everything is there again.
"""
import numpy as np
from kit import *
from kit.town import apart, UP

w = World("gp_rain", horizon=1, dusk=(245, 7), dawn=(70, 6), seed=2, rich=70, visibility=560)
bumps = noise(3, 90.0, 3)
FLOOD = 10                                                       # the style of everything that the floodlights light

# --- roads: against the clock ---
main = circuit(w, "Ring", [(-234, -190), (330, -190, 112), (330, 40, 108), (-160, 40, 78), (-160, -122, 76), (0, -122, 76), (0, 178, 60), (160, 178, 60), (160, 350, 84), (-380, 350, 124), (-380, -190, 112)],
               [(-234, -190, 2), (100, -190, 2), (320, -100, 5), (240, 40, 4), (0, 40, 2), (-150, -40, 2), (-20, -120, 2), (0, 40, 2), (10, 160, 3), (150, 190, 7), (150, 330, 13), (-100, 350, 13), (-370, 260, 9), (-380, 0, 4), (-330, -180, 2)],
               width=16, lanes=3, sides=("wall", "wall"))
X0 = near(main, 0, 40)                                           # where the ways cross: the first time westwards,
X1 = near(main, 0, 40, X0 + 200)                                 # the second time to the north
LIP, GAP = X1 - 15, 31.0
leap(w, main, LIP, gap=GAP, high=2.4, ramp=40)
X1 = LIP + 15
at = lambda x, y, a=0.0: near(main, x, y, a)
for a, b, d in ((at(230, -190), at(330, -60), -15), (at(-250, 350, X1), at(-380, 210, X1), -17), (at(-380, -60, X1), at(-260, -190, X1), -16)):
    main.bank(a, b, d, 40)
LINE = at(44, -190)
C0, C1 = at(-150, -190), at(196, -190)
tent = w.road("Boxes", [main.at(C0).out(-12), (-96, -178, 2.2, 60), (-54, -160, 2.2, 60), (104, -160, 2.2, 60), (146, -178, 2.2, 60), main.at(C1).into(-12)], width=8, lanes=1, ground="concrete", sides=("wall", "wall"))
print("cross", X0, X1, "tent", tent.length, "of", C1 - C0, "lap", main.length)

# --- faces ---
w.style = FLOOD
paved(w, main, 0, X0 - 9, kind="wet")
overlay(w, main, X0 - 9, X0 + 9, "wet_net", 8, lift=0, flags=WET, layer=ALWAYS, step=9)
paved(w, main, X0 + 9, LIP, kind="wet")
paved(w, main, LIP + GAP, None, kind="wet")
paved(w, tent, kind="concrete", lanes=1)
w.style = 0


def between(a, b, *holes):
    """What is left of a stretch without some others."""
    for lo, hi in sorted(holes):
        if a < lo < b:
            yield a, lo
        if lo < b:
            a = max(a, hi)
    if b > a + 2:
        yield a, b


CROSS = [(X0 - 9, X0 + 9), (LIP, LIP + GAP + 2)]
for side in (-1, 1):
    out = [(0, C0 + 36), (main.length - 60, main.length), (C1 - 36, C1 + 84)] if side < 0 else []
    for a, b in between(0, main.length, *CROSS, *out):
        border(w, main, side, a, b, "wall_storm")
    border(w, tent, side, 34, tent.length - 34, "wall_gold")
# The ramp's flanks, and its back that those see who pass before it.
for side in (-1, 1):
    beside(w, main, side, [("leap_lip", 0, -3.6, 3)], LIP - 38, LIP, step=19, far=38, flags=BOTH)
q = [main.place(LIP, x, h) for x, h in ((8, -3.5), (8, 0), (-8, 0), (-8, -3.5))]
w.face(q, [(0, 128), (0, 0), (640, 0), (640, 128)], "hazard", BOTH | GLOW, ALWAYS, ("lip",))

# --- the turf ---
w.style = 15
main.free.append((LIP - 6, LIP + GAP + 4, "leap"))
turf = rolling([main], skip=[(main, LIP - 60, LIP + GAP)], soft=40)
land = Land(w, lambda x, y: turf(x, y) + bumps(x, y) * .5 - .4, near=3.0, far=20.0)
w.style = FLOOD + 1                                              # goes out with it
land.lay(lambda x, y, z, steep: "turf_wet", reach=12, cell=lambda r, a, b: 24 if turning(r, a, b) < 90 else 46, mid_reach=30.0, far_cell=100.0, far_reach=110.0)
w.style = FLOOD


# --- people: umbrellas behind the wall, stands behind them ---
def terrace(side, a, b, rows=3, off=2.0):
    """Rows of people under umbrellas, each a little higher than the one before, and a wall of light over the last."""
    n = max(1, round((b - a) / 24))
    s = np.linspace(a, b, n + 1)
    for i in range(n):
        tag = ("terrace", side, round(a), i // 2)
        for j in range(rows):
            p, q = (main.place(t, side * (verge_(t, side) + off + j * 3.4)) + UP * (j * 2.2 - .2) for t in s[i:i + 2])
            u = (0, 384) if (i + j) % 2 else (384, 0)
            w.face([p, p + UP * 3.7, q + UP * 3.7, q], [(u[0], 128), (u[0], 0), (u[1], 0), (u[1], 128)], "crowd_rain", CLEAR | BOTH | GLOW, ALWAYS if j < 2 else ALWAYS, tag)
        p, q = (main.place(t, side * (verge_(t, side) + off + rows * 3.4)) + UP * (rows * 2.2 + 1.5) for t in s[i:i + 2])
        c = [p - UP * 9, p + UP * 2.4, q + UP * 2.4, q - UP * 9]
        w.face(c if side > 0 else c[::-1], [(0, 340), (0, 0), (384, 0), (384, 340)] if side > 0 else [(384, 340), (384, 0), (0, 0), (0, 340)], "stand_seats", BOTH, ALWAYS, tag)


def verge_(s, side):
    return float(main.halves(np.array([float(s)]))[int(side > 0)][0])


terrace(1, at(-190, -190), at(230, -190), 3)
terrace(1, at(-160, -10), at(-60, -122, X0), 2)
terrace(1, at(290, -170), at(330, 0), 2)
terrace(1, at(200, 40), at(90, 40), 2)
terrace(-1, at(110, 350, X1), at(-240, 350, X1), 2)
terrace(1, at(150, 300, X1), at(-200, 350, X1), 2)
terrace(1, at(-380, 160, X1), at(-380, -40, X1), 3)
crowd(w, main, -1, at(-100, 40), at(-160, -60), pictures=("crowd_rain",))
crowd(w, main, 1, at(8, 170, X1), at(140, 182, X1), pictures=("crowd_rain",))

# --- the floodlights ---
MASTS = [(-90, -40, 48), (90, -100, 46), (90, 110, 46), (-120, 190, 50), (250, 220, 46), (-300, 40, 50), (-440, 400, 44), (420, -250, 44), (-250, -260, 46), (160, -262, 46)]
for x, y, h in MASTS:
    g = float(land.height(x, y))
    p = np.array([x, y, g])
    look = unit(np.array([-20.0 - x, 60.0 - y, 0]))
    right = np.cross(look, UP)
    tag = ("mast", round(x), round(y))
    for a in (right, look):
        panel(w, p + UP * h / 2, a, UP, 2.6, h, "crane_steel", tag, CLEAR | BOTH, ALWAYS, (64, 128 * round(h / 5)))
    for way in (1, -1):
        panel(w, p + UP * (h + 5.4) + look * way * .4, right * -way, UP, 19, 12, "floodlight", tag, GLOW, ALWAYS)
    for dx in (-5, 5):
        w.lamp(p + UP * (h + 5.4) + right * dx, (225, 238, 255), 7.0, 0, 10, 0, tag)
# What they do to the road: cold pools close to one another.
k = 0
for s in np.arange(14, main.length, 40):
    if LIP - 4 < s < LIP + GAP + 4:
        continue
    w.lamp(main.place(s, (-3, 3)[k % 2]) + UP * 11, ((214, 230, 255), (190, 214, 255), (235, 240, 255))[k % 3], 0, 0, 21, 330, ("road", main.name, round(np.floor(s / PIECE) * PIECE, 1)), glow=False)
    w.lamp(main.place(s, (-3, 3)[k % 2]) + UP * 11, ((214, 230, 255), (190, 214, 255), (235, 240, 255))[k % 3], 0, 0, 21, 330, ("road", main.name, round(np.floor(s / PIECE) * PIECE, 1)), style=FLOOD + 1, glow=False)
    k += 1
apart(w)
# In the walls: a small lamp every thirty metres that never goes out.
for s in np.arange(10, main.length, 30):
    for side in (-1, 1):
        if not (LIP < s < LIP + GAP or X0 - 9 < s < X0 + 9):
            w.lamp(main.place(s, side * (verge_(s, side) + .3), 1.15), ((120, 200, 255), (255, 190, 80))[side > 0], .26, LAMP_ROW, 8, 0, ("road", main.name, round(np.floor(s / PIECE) * PIECE, 1)))

# --- over the crossing and at the ramp ---
for s, c in ((X0 - 60, "amber"), (X0 - 34, "amber"), (LIP - 66, "pink"), (LIP - 38, "pink"), (LIP - 10, "pink"), (LIP + GAP + 14, "pink")):
    arch(w, main, s, c, high=7.4, thick=.5)
for s in np.arange(at(-250, 350, X1), at(-380, 200, X1), 34):
    arch(w, main, s, "cyan", high=8, thick=.45)
for s in np.arange(at(240, -190), at(330, -70), 34):
    arch(w, main, s, "violet", high=8, thick=.45)
for x, y, a in ((300, -170, 0), (-150, 40, 0), (-150, -112, X0), (0, 150, X1), (160, 200, X1), (-340, 340, X1), (-372, -150, X1)):
    s = at(x, y, a)
    k = .5 if (main.line.at(s + 8)[1] @ np.cross(UP, main.line.at(s - 8)[1])) > 0 else -.5
    arrows(w, main, s, 1 if k > 0 else -1, many=3, gap=12)

# --- the boxes: a hall with a lane through it, narrow, and with arrows that push ---
T0, T1 = near(tent, -44, -160), near(tent, 96, -160)
underpass(w, tent, T0, T1, tex="garage_wall", roof="under_deck", high=4.6, every=16, colour=(255, 214, 150), power=150)
for s in np.arange(T0 + 8, T1, 14):                              # its floor belongs to the floodlights' style, so it needs lamps of that
    w.lamp(tent.place(s, 0, 2.9), (255, 214, 150), 0, 0, 15, 95, ("road", tent.name, round(np.floor(s / PIECE) * PIECE, 1)), style=FLOOD, glow=False)
for s, way in ((T0, 1), (T1, -1)):
    p, f, u, d = tent.frame(s)
    panel(w, p + UP * 5.9, d * way, UP, 12, 2.6, "scoreboard", ("boxes", way), GLOW, ALWAYS)
    for x in (-5.1, 5.1):
        panel(w, p + d * x + UP * 2.3, d * way, UP, 2, 4.8, "leap_lip", ("boxes", way), 0, ALWAYS, (64, 160))
for s in np.arange(T0 + 12, T1, 24):
    arch(w, tent, s, "amber", high=4.4, off=-.3, thick=.3)
p, f, u, d = tent.frame((T0 + T1) / 2)
for side in (-1, 1):                                             # its walls from outside
    panel(w, p + d * side * 5.2 + UP * 2.2, -f * side, UP, T1 - T0, 5.2, "pit_wall", ("boxes", side), 0, ALWAYS, (128 * 20, 128))

# --- at the line ---
q = np.array([LINE, LINE + 3])
strip(w, main, q, np.c_[np.full(2, -8), np.full(2, .03)], np.c_[np.full(2, 8), np.full(2, .03)], "start_line", ROAD, ALWAYS, ("line", 0), size=(4.0, 4.0))
gantry(w, main, LINE + 2, ["board_ads_b", "board_ads_d"], wide=7, high=3, bottom=6.2)

# --- what the race needs ---
lap(w, (main, None, None))
grid(w, main, LINE)
w.thing("start", main, LINE - 60, p=(0,))
cut(w, main, C0, tent, often=35)
way_sign(w, main, C0, tent)
lip_marks(w, main, LIP, half=8.0)
end_face(w, main, LIP + GAP - .3, 2.2)
w.thing("area", main, X0, name="cross_low")
w.thing("area", main, X1, name="cross_high")
for k, (x, y, a, side) in enumerate(((150, 40, 0, -3), (-160, -60, 0, 3.5), (0, -40, X0, -3), (158, 260, X1, 3), (-60, 350, X1, -3), (-380, 60, X1, 3), (-250, -190, X1, -2.5), (326, -60, 0, 4))):
    w.thing("area", main, at(x, y, a), side, name=f"puddle_{k}")
pad(w, main, LIP - 52, 0, wide=6)
pad(w, main, at(60, 40), 4)
pad(w, main, at(-160, -20), -4)
pad(w, main, at(100, 350, X1), 4)
pad(w, main, at(-380, 120, X1), -4)
tapes(w, main, at(250, -190), 0)                                 # the first row within ten seconds of the start
tapes(w, main, at(-90, -122, X0), 0)
tapes(w, main, at(0, 350, X1), 0)
tapes(w, main, at(-380, 0, X1), 0)
bulbs(w, main, at(-100, -190), 4, -2)
bulbs(w, main, at(300, -160), -5.5, -6)
bulbs(w, main, at(180, 40), 3, -3)
bulbs(w, main, at(-130, 32), -5.5, -6)
bulbs(w, main, at(-30, -112, X0), -5.5, -6)
bulbs(w, main, at(12, 168, X1), 5.5, 6)
bulbs(w, main, at(152, 210, X1), -5.5, -6)
bulbs(w, main, at(-160, 350, X1), -3, 3)
bulbs(w, main, at(-366, 270, X1), -5.5, -6)
bulbs(w, main, at(-350, -170, X1), -5.5, -6)
bulbs(w, tent, T0 + 60, 0, 0)
for s in (T0 + 14, T0 + 100, T1 - 6):
    pad(w, tent, s, 0, wide=3)
w.write("build/gp_rain.raw")
