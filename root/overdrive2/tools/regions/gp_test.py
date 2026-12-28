"""CAPE ROUND, the first track of the Grand Prix and the one its rules are tried on: along the sea, up through a
wood, through a hill, over a quarry, down a leaning bend and home over a bridge. Broad, two bends that ask for a
drift, three ramps, a sandy short cut.
"""
import numpy as np
from kit import *

w = World("gp_test", horizon="sea", dusk=(192, 6), dawn=(20, 6), rich=100, visibility=520)
bumps = noise(5, 210.0, 3)
fine = noise(9, 40.0, 2)

# --- roads: the lap runs clockwise ---
main = w.road("Shore", [(0, -120, 6), (0, 330, 6, 70), (62, 520, 8, 80), (230, 560, 11, 56), (285, 410, 15, 48), (420, 372, 19, 56),
                        (500, 520, 24, 74), (690, 560, 30, 88), (810, 400, 34, 120), (800, 160, 30, 96), (650, 40, 24, 60),
                        (560, -110, 18, 64), (400, -130, 14, 90), (300, -260, 10, 70), (230, -279, 9)], width=15, lanes=3, sides=("rail", "rail"))
near = lambda x, y: float(main.line.d[np.argmin(np.hypot(*(main.line.p[:, :2] - [x, y]).T))])
HUMP = near(0, 250)
LEAP = near(806, 300)
hump(w, main, HUMP, high=1.7, down=22, ramp=34)
near = lambda x, y: float(main.line.d[np.argmin(np.hypot(*(main.line.p[:, :2] - [x, y]).T))])
leap(w, main, LEAP, gap=26, high=2.6, ramp=40)
near = lambda x, y: float(main.line.d[np.argmin(np.hypot(*(main.line.p[:, :2] - [x, y]).T))])
home = w.road("Home", [main.end.out(0), (0, -340, 7, 72), main.at(0).into(0)], width=15, lanes=3)
C0, C1 = near(110, 542), near(330, 385)
dunes = w.road("Dunes", [main.at(C0).out(9.5), (240, 505, 12, 40), (300, 440, 14, 40), main.at(C1 + 58).into(-9.5)], width=7, lanes=1, ground="gravel", sides=("soft", "soft"))

# --- the land ---
T0, T1 = near(560, 540), near(735, 510)                          # through the hill
B0, B1 = near(420, -128), near(290, -265)                        # over the inlet
hill = main.line.at((T0 + T1) / 2)[0]
quarry = main.line.at(LEAP + 13)[0]
inlet = main.line.at((B0 + B1) / 2)[0]


def ground(x, y):
    """A beach in the west, meadows, a hill with a wood on it, a quarry, an inlet of the sea."""
    x, y = np.asarray(x, float), np.asarray(y, float)
    shore = x + 48 + bumps(y * .7, x * 0) * 16
    h = np.interp(shore, [-60, 0, 30, 160, 520, 900], [-9, -1.0, 3.5, 7, 21, 31]) + bumps(x, y) * 5 * np.clip(shore / 200, 0, 1) + fine(x, y) * .7
    h = h + 24 * np.clip(1.4 - np.hypot(x - hill[0], y - hill[1]) / 105, 0, 1)
    h = h - 26 * np.clip(1.5 - np.hypot((x - quarry[0]) / 2.6, y - quarry[1]) / 26, 0, 1)
    return h - 20 * np.clip(1.5 - np.hypot(x - inlet[0], (y - inlet[1]) * .8) / 66, 0, 1)


land = Land(w, ground, near=3.0, far=38.0)

# --- the road itself ---
main.free.append((B0, B1, "bridge"))
gaps = [(LEAP, LEAP + 26)]
at = 0.0
for a, b in gaps + [(main.length, main.length)]:
    surface(w, main, at, a, step=7.5, far=20)
    at = b
surface(w, home, step=7.5, far=20)
surface(w, dunes, kind="gravel", step=8.0)
tunnel(w, main, T0, T1, high=7.0, every=20.0, power=34.0)
bridge(w, main, B0, B1, ground=lambda x, y: float(ground(x, y)), piers=34.0, rails=False, span=12)


def clear(r, a, b, *holes):
    """What is left of a stretch without some others."""
    for lo, hi in sorted(holes):
        if lo > a:
            yield a, min(lo, b)
        a = max(a, hi)
    if b > a:
        yield a, b


for side in (-1, 1):
    mouths = [(C0 - 34, C0 + 6), (C1 + 50, C1 + 92)] if side == 1 else []
    mouths = [(C0 - 34, C0 + 6)] if side == 1 else [(C1 + 50, C1 + 92)]
    for a, b in clear(main, 0, main.length, (T0, T1), (LEAP, LEAP + 26), *mouths):
        if b - a > 6:
            rail(w, main, side, a, b, step=9.6, spacing=16, crossed=False)
            beside(w, main, side, [("verge", 2.2, -0.3, 4.0)], a, b, step=12, far=24)
    rail(w, home, side, step=9.6, spacing=16, crossed=False)
    beside(w, home, side, [("verge", 2.2, -0.3, 4.0)], step=12, far=24)
# Red and white inside the bends.
for x, y, side, half in ((40, 440, 1, 60), (245, 520, 1, 55), (300, 405, -1, 60), (470, 440, -1, 45), (780, 470, 1, 60), (640, 60, 1, 50), (555, -90, 1, 55), (400, -140, -1, 40)):
    s = near(x, y)
    kerb(w, main, side, s - half, s + half, width=.9, height=.08)
lamps(w, main, side=1, s0=0, s1=C0 - 40)
lamps(w, main, side=1, s0=B0, s1=main.length)

land.lay(lambda x, y, z, steep: "sand" if z < 4.2 else "rock" if steep > .5 else "grass_dry" if bumps(x + 700, y) > .1 else "grass",
         reach=30.0, cell=24, mid_reach=110.0, far_cell=84.0, far_reach=560.0, skip=lambda x, y, z: z < -5, closed=True)
sea(w, 0.0, -1500, -900, 480, 1100, cell=240, skip=lambda x, y: x > 0 and not (np.hypot(x - inlet[0], y - inlet[1]) < 260))

scatter(w, land, "pine", (8, 11), lambda x, y, z: z > 8 and bumps(x, y) > -.15, 9, 70, 3)
scatter(w, land, "cypress", (3, 11), lambda x, y, z: 5 < z < 16, 3, 60, 4)
scatter(w, land, "agave", (2.6, 2.2), lambda x, y, z: 3 < z < 8, 8, 40, 5)

# --- at the line ---
LINE = 210.0
q = np.array([LINE, LINE + 3])
strip(w, main, q, np.c_[np.full(2, -7.5), np.full(2, .03)], np.c_[np.full(2, 7.5), np.full(2, .03)], "start_line", ROAD, ALWAYS, ("line", 0), size=(4.0, 4.0))
gantry(w, main, LINE + 2, ["board_ads_a", "board_ads_b"], wide=7, high=3, bottom=6.2)
for k, s in enumerate((60, 84, 108, 132, 156, 180)):              # the stand on the land side
    p, f, u, d = main.frame(s, 13.5)
    f, d = f * [1, 1, 0], d * [1, 1, 0]
    z = np.array([0, 0, 1.0])
    base = p - z * 1.0
    w.face([base - f * 11.5, base - f * 11.5 + d * 9 + z * 7, base + f * 11.5 + d * 9 + z * 7, base + f * 11.5][::-1],
           [(0, 128), (0, 0), (256, 0), (256, 128)], "old_crowd" if k % 2 else "stand_seats", BOTH, ALWAYS, ("stand", k // 2))
    w.face([base - f * 11.5 + z * 2.2 - d * .4, base + f * 11.5 + z * 2.2 - d * .4, base + f * 11.5 - d * .4, base - f * 11.5 - d * .4][::-1],
           [(0, 0), (0, 0), (0, 0), (0, 0)] if 0 else [(256, 64), (256, 0), (0, 0), (0, 64)], f"board_ads_{'abcd'[k % 4]}", BOTH, ALWAYS, ("stand", k // 2))
for x, y, yaw in ((-26, 40, 90), (-30, 120, 80), (60, 80, 0), (64, 0, 0), (52, -80, 20), (58, 250, 0)):
    house(w, (x, y, float(land.height(x, y))), (11, 8), yaw, floors=2, base=-3.0, tag=("house", int(x > 0), y // 100))

# --- what the race needs ---
lap(w, (main, None, None), (home, None, None))
grid(w, main, LINE)
w.thing("start", main, LINE - 60, p=(0,))
cut(w, main, C0, dunes, often=30, push=True)
pad(w, main, near(0, 175) + 40, 0)
pad(w, main, HUMP - 26, 4.5)
pad(w, main, LEAP - 30, 0, wide=5)
pad(w, main, T0 + 14, -4)
pad(w, main, B0 + 20, 4)
pad(w, home, 120, 0)
tapes(w, main, near(0, 330), 0)
tapes(w, main, T1 + 10, 0)
tapes(w, main, near(480, -128), 0)
bulbs(w, main, near(40, 445), 5, 5.5)
bulbs(w, main, near(250, 510), 5.5, 4)
bulbs(w, main, near(330, 385), -5.5, -5)
bulbs(w, main, near(490, 480), -4, 2)
bulbs(w, main, near(690, 555), 3, 5.5)
bulbs(w, main, LEAP + 40, -3, 3)
bulbs(w, main, near(720, 85), 5, 5)
bulbs(w, main, near(560, -70), 5.5, 4)
bulbs(w, main, near(240, -276) - 10, -3, 3)
bulbs(w, dunes, 40, 0, 0)
w.write("build/gp_test.raw")
print("lap", round(main.length + home.length), "m; dunes", round(dunes.length), "for", round(C1 + 58 - C0), "; bends", [round(b, 1) for b in (C0, C1, T0, T1, B0, B1, LEAP)])
