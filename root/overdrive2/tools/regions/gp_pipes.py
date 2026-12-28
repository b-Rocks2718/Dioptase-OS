"""PIPE WORKS: the one where one drives inside the pipes, all the way round.

From the gate of a works at night through the yard and up into the great main: four hundred metres of pipe, sixteen metres
high, in which three shutters turn like the hands of a clock. Out of its end one leaps through the open air into the mouth
of the next one. That one bends, goes over the start, where its walls are only a grating, and dives back down into the yard.
A steel car with magnets holds everywhere, on the roof as well, and what lies on the roof is worth the way. In the yard steam
comes out of the ground and throws up whoever is over it. In the last lap there is too much pressure (gp_pipes.c).
"""
import numpy as np
from kit import *
from kit.town import apart, UP

w = World("gp_pipes", horizon=2, dusk=(300, 8), dawn=(90, 20), seed=7, rich=80, visibility=620)
bright(False)

# --- roads: against the clock, but at the end ---
main = circuit(w, "Works", [(0, 0), (420, 0, 62), (420, 230, 66), (690, 230, 84), (690, 400, 80), (-160, 400, 110), (-160, -240, 110), (-450, -240, 60), (-450, 0, 62)],
               [(0, 0, 3), (300, 0, 3), (420, 120, 3), (560, 230, 4), (690, 310, 13), (560, 400, 20), (300, 400, 21), (60, 400, 24), (-30, 400, 22), (-160, 260, 23), (-160, 40, 21), (-160, -60, 14), (-230, -238, 5), (-400, -240, 3), (-450, -120, 3), (-300, 0, 3)],
               width=16, lanes=1, sides=("wall", "wall"))
at = lambda x, y, a=0.0: near(main, x, y, a)
R = 8.0                                                          # of the pipes
HALF = np.pi * R
LEAP, GAP = at(44, 400), 42
leap(w, main, LEAP, gap=GAP, high=1.2, ramp=26)
P0, P1 = at(520, 400), at(118, 400)                              # the great main,
Q0, Q1 = at(-58, 398), at(-322, -240)                            # and the one that dives
RINGS = 10                                                       # styles of the rings of light, four (gp_pipes.c)
FAN = 60.0                                                       # so long is a pipe's way of opening into a road
PIPES = ((P0, P1), (Q0, Q1))
for a, b in PIPES:
    lo, hi = a - (FAN if a == P0 else 44), b + FAN
    main.cuts.update((a, b))
    main.pipes.append((a, b))
    main.ground("steel", lo, hi).room("tunnel", a, b)
    for side in (-1, 1):
        main.widen(side, lo, hi, HALF - main.half, 44 if a == Q0 else FAN)
    main.curl(a - 44, b + 50, R, 44)
    main.curl(a, b, R, 0)
    main.free.append((lo, hi, "pipe"))
C0, C1 = at(296, 0), at(602, 230)
by = w.road("Bypass", [main.at(C0).out(12), (411, -12, 3, 66), (502, 218, 4, 54), main.at(C1).into(12)], width=9, lanes=1, ground="steel", sides=("wall", "wall"))
LINE = at(110, 0)
print("lap", main.length, "main", P0, P1, "leap", LEAP, "drain", Q0, Q1, "line", LINE, "cut", C0, C1, by.length, "for", C1 - C0)


# --- the pipes from within ---
def bore(a, b, tex, light, colour, window=()):
    """A pipe and the two fans in which it opens: twelve plates round it. `window`: a stretch of which all but the floor is
    a grating."""
    lo, hi = a - (44 if a == Q0 else FAN), b + FAN
    for s0, s1 in pieces(main, lo, hi):
        tag = ("road", main.name, round(s0, 1))
        opens = s0 < a - 1 or s1 > b + 1
        bends = turning(main, s0, s1) < 900
        for layer, long in ((NEAR, 6 if opens else 12 if bends else 24), (FAR, 15 if opens else 24 if bends else 60)):
            s = steps(s0, s1, long)
            left, right = main.halves(s, next(e for e in main.edges() if e[0] - 1e-6 <= (s0 + s1) / 2 <= e[1]))
            z = np.zeros(len(s))
            for j in range(12):
                x0, x1 = (-left + (left + right) * k / 12 for k in (j, j + 1))
                grate = any(p < (s0 + s1) / 2 < q for p, q in window) and j not in (4, 5, 6, 7)
                strip(w, main, s, np.c_[x0, z], np.c_[x1, z], "crane_steel" if grate else tex, ROAD | (CLEAR | BOTH if grate else 0), layer, tag, size=(4.19, 8.0))
    v = TUBES[light] * 16
    for k, s in enumerate(np.arange(a + 2, b + 1, 30)):          # a ring of light every thirty metres
        w.style = RINGS + k % 4
        x = np.linspace(-HALF, HALF, 13)
        p, q = main.place(np.full(13, s - .2), x, .08), main.place(np.full(13, s + .2), x, .08)
        for j in range(12):
            w.face([p[j], q[j], q[j + 1], p[j + 1]], [(0, v + 14), (0, v + 2), (120, v + 2), (120, v + 14)], "tubes", GLOW | BOTH, NEAR, ("ring", round(s)))
        w.lamp(main.place(s, 0, R), colour, 0, 0, 24, 88, ("ring", round(s)), glow=False)
    w.style = 0


WIN0, WIN1 = at(-160, 66), at(-160, -40)
bore(P0, P1, "pipe_warm", "amber", (255, 190, 104))
bore(Q0, Q1, "pipe_cold", "cyan", (120, 220, 255), [(WIN0, WIN1)])

# --- the road in the yard ---
EDGES = [0.0, P0 - FAN, P1 + FAN, LEAP, LEAP + GAP, Q0 - 44, Q1 + FAN, main.length]
paved(w, main, 0, P0 - FAN, kind="wet", lanes=4)
paved(w, main, P1 + FAN, LEAP, kind="steel_deck", lanes=1) if P1 + FAN < LEAP - 1 else None
paved(w, main, LEAP + GAP, Q0 - 44, kind="steel_deck", lanes=1) if LEAP + GAP < Q0 - 45 else None
paved(w, main, Q1 + FAN, None, kind="wet", lanes=4)
paved(w, by, kind="steel_deck", lanes=1)
for side in (-1, 1):
    for a, b in ((0, C0 - 84), (C0 + 6, C1 - 30), (C1 + 84, P0 - FAN)) if side > 0 else ((0, P0 - FAN),):
        border(w, main, side, a, b, "wall_gold")
    border(w, main, side, Q1 + FAN, main.length, "wall_gold")
    border(w, by, side, 26, by.length - 26, "leap_lip", cover=2)


# --- and from without ---
def shell(a, b, skip=()):
    """Tin round a pipe, eight plates, on two legs every forty-eight metres."""
    big = R + .55
    c = [(big * np.sin(t), R - big * np.cos(t)) for t in np.linspace(-np.pi, np.pi, 9)]
    for lo, hi in pieces(main, a, b, 96):
        q = steps(lo, hi, 32 if turning(main, lo, hi) > 900 else 14)
        for s0, s1 in zip(q, q[1:]):
            if any(p < (s0 + s1) / 2 < q for p, q in skip):
                continue
            f = [main.line.at(s) for s in (s0, s1)]
            for (x0, h0), (x1, h1) in zip(c, c[1:]):
                q = [f[0][0] + f[0][3] * x0 + f[0][2] * h0, f[0][0] + f[0][3] * x1 + f[0][2] * h1, f[1][0] + f[1][3] * x1 + f[1][2] * h1, f[1][0] + f[1][3] * x0 + f[1][2] * h0]
                w.face(q[::-1], [(0, s1 * 16), (107, s1 * 16), (107, s0 * 16), (0, s0 * 16)], "pipe_shell", 0, ALWAYS, ("shell", round(lo)))
    for s in np.arange(a + 20, b - 10, 48):
        p, f, u, d = main.line.at(s)
        under = (np.hypot(main.line.p[:, 0] - p[0], main.line.p[:, 1] - p[1]) < 20) & (main.line.p[:, 2] < p[2] - 8)
        if p[2] < 9 or under.any() or not free_of(w, p[0], p[1], 12, but=(main,)):
            continue
        for side in (-1, 1):
            foot = p + d * side * 6.6
            box(w, (foot[0], foot[1], (p[2] + 1) / 2), (1.6, 1.6, p[2] + 1), f, "crane_steel", ("leg", round(s)), metre=16, bottom=False, top=False, flags=CLEAR)


w.style = 15
# Whoever is inside a pipe sees nothing of what is outside, but for the grating and the light at its end.
with zone(w, "main", hide=[(P0 + 4, P1 + 40), (Q0 + 4, Q1)]):
    shell(P0, P1)
with zone(w, "drain", hide=[(P0 + 4, P1 - 150), (Q0 + 4, Q1 + 30)]):
    shell(Q0, Q1, [(WIN0, WIN1)])

# The yard: concrete everywhere, and walls of pipes at its ends.
for name, hide in (("yard", [(P0 + 4, P1 - 60), (Q0 + 10, Q1 - 130)]), ("below", [(P0 + 4, P1 - 60), (Q0 + 10, WIN0 - 90)])):
    with zone(w, name, hide=hide):
        for i in range(12):
            for j in range(8):
                x, y = -640 + i * 128, -440 + j * 128
                if (abs(x + 160 + 64) < 200 and abs(y + 64) < 280) == (name == "below"):
                    pave(w, [(x, y, 0), (x, y + 128, 0), (x + 128, y + 128, 0), (x + 128, y, 0)], "concrete_plain", 16, 0, ("yard", i, j))
apart(w)


def works(x0, y0, x1, y1, high=36.0, z=0.0):
    """A wall of pipes with its lamps, seen from its left as one goes along it."""
    p, q = np.array([x0, y0, z]), np.array([x1, y1, z])
    n = max(1, round(np.linalg.norm(q - p) / 48))
    for i in range(n):
        a, b = p + (q - p) * i / n, p + (q - p) * (i + 1) / n
        w.face([a, a + UP * high, b + UP * high, b], [(i * 256, 0), (i * 256, -high * 5.33), (i * 256 + 256, -high * 5.33), (i * 256 + 256, 0)], "works", BOTH, ALWAYS, ("works", round(x0), round(y0), i))


def tank(x, y, radius, high, lamp=(255, 170, 80)):
    """A round tank with a lid and a ring of lamps."""
    c = [np.array([x + radius * np.cos(t), y + radius * np.sin(t), 0]) for t in np.linspace(0, 2 * np.pi, 11)]
    for i in range(10):
        w.face([c[i], c[i] + UP * high, c[i + 1] + UP * high, c[i + 1]][::-1], [(i * 64, 128), (i * 64, 0), (i * 64 + 64, 0), (i * 64 + 64, 128)][::-1], "tank", 0, ALWAYS, ("tank", round(x), round(y)))
    top = [p + UP * high for p in c[:10]]
    for i in range(4):
        w.face([top[i], top[i + 1], top[8 - i], top[9 - i]], [(8, 20), (60, 20), (60, 90), (8, 90)], "tank", BOTH, ALWAYS, ("tank", round(x), round(y)))
    for k in range(0, 10, 3):
        w.lamp(c[k] * [1, 1, 0] + UP * (high + 1), (255, 60, 40), .7, 0, 1, 0, ("tank", round(x), round(y)))


works(-560, -330, -560, 90)
works(-560, 90, -240, 90)
works(-80, 60, 320, 60, 30)
works(560, 150, 640, 150, 30)
works(800, 160, 800, 480, 48)
works(640, 480, 60, 480, 30)
works(-280, 480, -280, 130, 48)
works(480, -110, 60, -110, 40)
works(-60, -110, -60, -340, 40)
works(-60, -330, -560, -330, 30)
for x, y, r_, h in ((-370, -120, 34, 26), (-280, -130, 26, 34), (300, 160, 40, 30), (190, 170, 34, 22), (560, 320, 36, 30), (480, 310, 30, 22), (90, 250, 44, 34), (-60, 200, 40, 28), (560, 60, 40, 26), (760, 60, 36, 40), (-340, 260, 40, 40)):
    if free_of(w, x, y, r_ + 5):
        tank(x, y, r_, h)
    else:
        print("no room for a tank", x, y, r_)
for x, y, h in ((380, 330, 120), (-420, 180, 96)):               # two chimneys; from the first the flame comes
    c = [(np.cos(t), np.sin(t)) for t in np.linspace(0, 2 * np.pi, 7)]
    for (a, b), (e, g) in zip(c, c[1:]):
        for z0, z1, r0, r1 in ((0, h * .5, 7, 5.6), (h * .5, h, 5.6, 4.2)):
            w.face([np.array([x + a * r0, y + b * r0, z0]), np.array([x + e * r0, y + g * r0, z0]), np.array([x + e * r1, y + g * r1, z1]), np.array([x + a * r1, y + b * r1, z1])], [(0, 256), (64, 256), (64, 0), (0, 0)], "pipe_shell", BOTH, ALWAYS, ("chimney", x))
    for z in (h * .5, h - 2):
        w.lamp((x, y, z), (255, 50, 40), 1.6, 0, 1, 0, ("chimney", x))
w.thing("area", place=(380, 330, 121), name="flame")

def line_(r, a, b, side, off, high, thick, tex="pipe_shell"):
    """A small pipe that runs beside a road: the two faces of it that one sees."""
    for lo, hi in pieces(r, a, b):
        s = steps(lo, hi, 20 if turning(r, lo, hi) > 600 else 10)
        left, right = r.halves(s)
        x = side * ((left if side < 0 else right) + off)
        n = np.ones(len(s))
        p, q, t = np.c_[x, high * n], np.c_[x + side * thick * .3, (high + thick) * n], np.c_[x + side * thick, (high + thick) * n]
        for c, d in ((p, q), (q, t)):
            strip(w, r, s, *((c, d) if side > 0 else (d, c)), tex, 0, ALWAYS, ("road", r.name, round(lo, 1)), size=(4, 8))


def crossing(r, s, high=7.4, tex="pipe_shell"):
    """Two pipes over a road on two posts, with a lamp under them."""
    p, f, u, d = r.line.at(s)
    left, right = (float(v[0]) for v in r.halves(np.array([s])))
    f, d = unit(f * [1, 1, 0]), unit(d * [1, 1, 0])
    m = p + d * (right - left) / 2
    wide = left + right + 6
    tag = ("over", r.name, round(s))
    box(w, m + UP * (high + .7), (1.6, wide, 1.4), f, tex, tag, metre=16)
    box(w, m + UP * (high + 2.6) + f * .8, (1.0, wide, .9), f, "rust_plate", tag, metre=16)
    for side in (-1, 1):
        box(w, m + d * side * (wide / 2 - .8) + UP * (high / 2 - .5), (1.0, 1.0, high + 1), f, "hazard", tag, metre=32, bottom=False, top=False)
        w.lamp(m + d * side * 3 + UP * (high - .3) - f * .9, (255, 210, 130), .55, 0, 1, 0, tag)


line_(main, at(330, 0), at(412, 40), -1, 3.0, 1.2, 1.4)
line_(main, at(420, 70), at(420, 180), -1, 2.5, .8, 1.6, "rust_plate")
line_(main, at(424, 196), P0 - FAN - 60, -1, 2.5, 1.0, 1.5)
line_(main, at(-446, -190), at(-450, -20), -1, 2.5, .8, 1.6)
line_(main, at(-420, 0), at(-210, 0), -1, 3.0, 1.2, 1.4, "rust_plate")
line_(main, at(-420, 0), at(-210, 0), 1, 2.6, .8, 1.4)
line_(by, 50, by.length - 50, 1, 2.0, .8, 1.5)
for x, y in ((286, 0), (420, 90), (420, 150), (470, 230), (640, 236), (-450, -150), (-450, -70), (-370, 0), (-300, 0), (-230, 0)):
    crossing(main, at(x, y))
for k in (.3, .75):
    crossing(by, by.length * k)

# --- lamps in the yard, the gate, people ---
SODIUM, COLD, RUST = (255, 176, 84), (120, 210, 255), (255, 120, 60)
spots(w, main, 10, P0 - FAN - 10, (SODIUM, SODIUM, COLD), every=40, power=120, reach=19)
spots(w, main, Q1 + FAN + 10, main.length, (SODIUM, RUST), every=40, power=120, reach=19)
spots(w, main, LEAP - 20, LEAP + GAP + 30, (SODIUM, COLD), every=70, high=12, reach=26)
spots(w, by, 20, by.length, (COLD, SODIUM), every=50)
for side in (-1, 1):
    crowd(w, main, side, at(40, 0), at(200, 0), pictures=("crowd_night_a", "crowd_night_b"))
for x in (-120, 250):
    s = at(x, 0)
    arch(w, main, s, "amber", high=8, thick=.6)
p, f, u, d = main.line.at(LINE - 34)
panel(w, p + UP * 15.5, d, UP, 14, 14, "sign_pipes", ("gate",), GLOW)
panel(w, main.place(LINE + 120, 0) + UP * 16 + d * 17, d, UP, 17, 17, "gauge", ("gauge",), GLOW | CLEAR)
for s, side in ((at(420, 20), 1), (at(430, 226), -1)):
    arrows(w, main, s + 6, side)
arrows(w, main, at(-446, -200), -1)
arrows(w, main, at(-440, -6), -1)
for a in (LEAP + GAP + 8, P0 - FAN + 8):                         # what one aims at: the mouths of the pipes
    arch(w, main, a, "cyan" if a > LEAP else "amber", high=9, thick=.6)

# --- at the line ---
q = np.array([LINE, LINE + 3])
strip(w, main, q, np.c_[np.full(2, -8), np.full(2, .03)], np.c_[np.full(2, 8), np.full(2, .03)], "start_line", ROAD, ALWAYS, ("line", 0), size=(4.0, 4.0))
gantry(w, main, LINE + 2, ["board_ads_c", "board_ads_a"], wide=7, high=3, bottom=6.2)

# --- what the race needs ---
lap(w, (main, None, None))
grid(w, main, LINE)
cut(w, main, C0, by, often=35)
way_sign(w, main, C0, by)
lip_marks(w, main, LEAP, half=8.0)
end_face(w, main, LEAP + .3, 2.6, "rust_plate")
end_face(w, main, LEAP + GAP - .3, 2.6, "leap_lip", flags=GLOW)  # the far edge shines: there one has to get to
for side in (-1, 1):                                             # what one flies towards is a deck, not a sheet
    for a, b in ((P1 + FAN, LEAP), (LEAP + GAP, Q0 - 44)):
        if b - a > 2:
            beside(w, main, side, [("rust_plate", .1, -2.6, 4)], a, b, step=16, far=32, flags=BOTH)
w.thing("start", main, LINE - 60, p=(0,))
for k in range(3):
    w.thing("area", main, P0 + (P1 - P0) * (.3 + .27 * k), 0, name=f"shutter_{k}")
for k, (x, y, side) in enumerate(((430, 130, -3.6), (520, 230, 3.6), (-452, -110, 3.6), (-330, 0, -3.6))):
    w.thing("area", main, at(x, y), side, name=f"geyser_{k}")
w.thing("area", by, by.length * .55, 0, name="blast")
w.thing("area", main, LINE + 120, 0, name="gauge")
Q = Q1 - Q0
for s, x in ((at(250, 0), 4), (P0 + 40, 0), (P0 + 190, HALF - 1), (P0 + 330, -13), (LEAP - 30, 0), (Q0 + 150, HALF - 1), (Q0 + Q * .62, 12), (at(-452, -60), -4)):
    pad(w, main, s, x, wide=4)
for k in (.12, .3, .46, .66, .84):
    pad(w, by, by.length * k, 0, wide=4)
tapes(w, main, at(270, 0), 0)
tapes(w, main, P0 + 230, HALF - 2)
tapes(w, main, Q0 + Q * .45, 0)
tapes(w, main, at(-448, -150), 0)
# Ten strings of bulbs, some of them wound round the pipes from the floor over the roof.
bulbs(w, main, at(380, 6), -5, -5.5)
bulbs(w, main, at(428, 206), 5, 5.5)
bulbs(w, main, at(660, 236), -5, -5.5)
bulbs(w, main, P0 + 70, 3, 18)
bulbs(w, main, P0 + 150, 20, 24.5)
bulbs(w, main, P0 + 300, -3, -20)
bulbs(w, main, Q0 + 60, -2, -18)
bulbs(w, main, Q0 + 200, 4, 22)
bulbs(w, main, Q0 + Q * .7, 0, -20)
bulbs(w, main, at(-448, -210), 4, 4.5)
w.write("build/gp_pipes.raw")
