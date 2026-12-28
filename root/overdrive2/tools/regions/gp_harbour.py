"""HARBOUR LIGHTS, the second track of the LAMP CUP: the last sun, sodium lamps, strings of coloured bulbs.

One starts along the side of a freighter, under two cranes that load it: a container swings over the road from the ship
to the yard and back. Round a gas holder on banked steel, through the canyon between the stacks, up a ramp and along on
top of the containers, a leap down from there, through a lit warehouse, and round the head of the dock home.

In the last lap the ship has sailed: where its black side stood there is the sunset. And a crane has taken the red
containers off the deck that leads over the canyon, so that one need not go through it. (gp_harbour.c)
"""
import numpy as np
from kit import *
from kit.street import _panel

w = World("gp_harbour", horizon=2, dusk=(186, 13), dawn=(40, 40), rich=80, visibility=460)
Z = np.array([0, 0, 1.0])

main = circuit(w, "Quay", [(400, 0), (160, 0, 180), (20, 24, 170), (-130, 0, 180), (-370, 0, 64), (-370, 230, 62), (-120, 230, 52), (-120, 440, 52),
                           (350, 440, 60), (350, 160, 54), (640, 160, 62), (640, 0, 60)],
               [(400, 0, 4), (-130, 0, 4), (-370, 110, 7), (-240, 230, 5), (-120, 340, 5), (40, 440, 5), (78, 440, 5), (166, 440, 15), (250, 440, 15.6), (350, 385, 15),
                (350, 300, 15), (350, 250, 6), (350, 215, 5), (480, 160, 5), (640, 80, 4)], width=16, lanes=3, ground="concrete", lean=.12)
B0, B1 = near(main, -300, 3), near(main, -300, 228)              # banked steel round the gas holder
main.ground("steel", B0, B1).bank(near(main, -340, 6), near(main, -340, 224), 16, 60)
LEAP = near(main, 350, 306)                                      # down from the top of the stacks
GAP = 24.0
leap(w, main, LEAP, gap=GAP, high=1.4, ramp=26)
GAP2 = near(main, 218, 440)                                      # and from one stack to the next
leap(w, main, GAP2, gap=15.0, high=.9, ramp=22)
LEAP = near(main, 350, 306)
U0, U1 = near(main, 80, 440), LEAP                               # up to the top of the stacks and along it
S0, S1 = near(main, 420, 160), near(main, 560, 160)              # the warehouse
LINE = near(main, 170, 0)
# Where the road bends into the canyon a deck goes on over it: shut until the last lap.
C0, C1 = near(main, -242, 230), near(main, 77, 440)             # over the canyon instead of through it, wide enough to stay on the gas
corner = way(w, "Corner", [main.at(C0).out(-12.5), (-175.5, 242.5, 8.6, 94), (-134.9, 263.1, 14.4, 94), (-30.0, 406.9, 6.6, 94), (10.5, 427.5, 5, 94), main.at(C1).into(12.5)], width=9, lanes=1, ground="concrete", sides=("wall", "wall"))

# --- ground: all made, level, with square edges to the water ---
QUAY = -13.0                                                     # the edge of the wharf
at = 0.0
for a, b, kind in ((0, B0, "wet"), (B0, B1, "steel_deck"), (B1, U0, "wet"), (U0, GAP2, "steel_deck"), (GAP2 + 15, LEAP, "steel_deck"), (LEAP + GAP, main.length, "wet")):
    paved(w, main, a, b, kind=kind)
paved(w, corner, kind="wet")


def pave_yard(x0, y0, x1, y1, z=3.8, cell=60.0, tex="yard", holes=()):
    """Slabs of the yard; none where a hole (x0, y0, x1, y1) is."""
    nx, ny = max(1, round((x1 - x0) / cell)), max(1, round((y1 - y0) / cell))
    xs, ys = np.linspace(x0, x1, nx + 1), np.linspace(y0, y1, ny + 1)
    for a, b in zip(xs, xs[1:]):
        for c, d in zip(ys, ys[1:]):
            if any(h[0] <= (a + b) / 2 <= h[2] and h[1] <= (c + d) / 2 <= h[3] for h in holes):
                continue
            q = [(a, c, z), (a, d, z), (b, d, z), (b, c, z)]
            w.face(q, [(p[0] * 10.67, -p[1] * 10.67) for p in q], tex, 0, ALWAYS, ("yard", int(a // 120), int(c // 120)))


BASIN = (420, 34, 590, 126)
pave_yard(-440, QUAY, 720, 34)
pave_yard(-440, 34, 420, 126)
pave_yard(590, 34, 720, 126, cell=46)
pave_yard(-440, 126, 720, 520)
for x in np.arange(-480, 720, 100.0):                            # the water, and the wharf's wall
    for y in (-113.0, -213.0, -313.0):
        q = [(x, y, 0), (x, y + 100, 0), (x + 100, y + 100, 0), (x + 100, y, 0)]
        w.face(q, [(p[0] * 6, -p[1] * 6) for p in q], "dusk_water", GLOW, ALWAYS, ("water", int(x // 200), int(y // 200)))
    q = [(x, QUAY, -1), (x, QUAY, 3.8), (x + 100, QUAY, 3.8), (x + 100, QUAY, -1)]
    w.face(q, [(0, 77), (0, 0), (1600, 0), (1600, 77)], "quay", 0, ALWAYS, ("wharf", int(x // 200)))
q = [(BASIN[0], BASIN[1], .4), (BASIN[0], BASIN[3], .4), (BASIN[2], BASIN[3], .4), (BASIN[2], BASIN[1], .4)]
w.face(q, [(p[0] * 6, -p[1] * 6) for p in q], "dusk_water", GLOW, ALWAYS, ("basin", 0))
for (x0, y0), (x1, y1) in zip([(420, 34), (590, 34), (590, 126), (420, 126)], [(590, 34), (590, 126), (420, 126), (420, 34)]):
    l = np.hypot(x1 - x0, y1 - y0) * 16
    w.face([(x0, y0, -.5), (x0, y0, 3.8), (x1, y1, 3.8), (x1, y1, -.5)], [(0, 70), (0, 0), (l, 0), (l, 70)], "quay", BOTH, ALWAYS, ("basin", 1))

# --- containers ---
STACKS = ("stack_a", "stack_b", "stack_c")


def stack(p, along, long=24.4, deep=2.6, tiers=4, tex=None, base=3.8, ends=True, back=False, tag=None, seed=0, top=True, flags=0):
    """5 / 5. A block of containers: `p` the middle of its foot at the side one drives past, `along` that side's direction, the block to
    the right of it."""
    f = unit(np.array([*along[:2], 0.0]))
    d = np.cross(f, Z)
    h = 2.62 * tiers
    tex = tex or STACKS[seed % 3]
    p = np.array([p[0], p[1], base])
    a, b = p - f * long / 2, p + f * long / 2
    u, v0 = 128 * long / 24.4, 128 - 32 * tiers
    tag = tag or ("stack", int(p[0] // 60), int(p[1] // 60))
    H = Z * h
    w.face([b, b + H, a + H, a], [(0, 128), (0, v0), (u, v0), (u, 128)], tex, flags, ALWAYS, tag)
    if back:
        w.face([a + d * deep, a + d * deep + H, b + d * deep + H, b + d * deep], [(0, 128), (0, v0), (u, v0), (u, 128)], tex, flags, ALWAYS, tag)
    if ends:
        for q, s in ((a, 1), (b, -1)):
            c = [q, q + H, q + d * deep + H, q + d * deep]
            w.face(c if s < 0 else c[::-1], [(66, 128), (66, v0), (66 + deep * 5, v0), (66 + deep * 5, 128)] if s < 0 else [(66 + deep * 5, 128), (66 + deep * 5, v0), (66, v0), (66, 128)], tex, flags, ALWAYS, tag)
    if top:
        w.face([b + H, b + d * deep + H, a + d * deep + H, a + H], [(0, 0), (0, deep * 20), (long * 20, deep * 20), (long * 20, 0)], "rust_plate", flags, ALWAYS, tag)


def stacks(r, side, s0, s1, off=1.6, tiers=(3, 5), gap=1.2, seed=1, deep=2.6, miss=.0, long=24.4):
    """A row of blocks along a road."""
    rng = np.random.default_rng(seed)
    s = s0
    k = seed
    while s + long <= s1 + 1:
        k += 1
        if rng.random() >= miss:
            m = s + long / 2
            x = side * (float(r.halves(np.array([m]))[int(side > 0)][0]) + off)
            p, f, u, d = r.frame(m, x)
            if free_of(w, *(p + d * side * (deep / 2 + 1))[:2], deep / 2 + 1.5, but=(r,)):
                stack(p, f * side, long, deep, int(rng.integers(tiers[0], tiers[1] + 1)), seed=k + int(rng.integers(3)))
        s += long + gap


E0 = near(main, -120, 262)                                       # the canyon: along both sides, high
for side in (-1, 1):
    stacks(main, side, near(main, -232, 230) if side < 0 else near(main, -64, 440), near(main, -170, 230) if side < 0 else U0 - 6, tiers=(4, 4), seed=3 + side)
    stacks(main, side, E0, near(main, -120, 405), tiers=(4, 4), seed=5 + side)
stacks(main, -1, near(main, -80, 440), U0 + 30, tiers=(4, 4), seed=8)
bridge(w, corner, 26, corner.length - 26, thick=1.2, side="rust_plate", under="under_deck", piers=0, ground=3.8, rails=False, span=14, wide=.4)
for s in np.arange(40, corner.length - 40, 22.0):                # it stands on containers, where it does not hang over the road
    q, f, u, d = corner.frame(s)
    if q[2] > 7.6 and np.hypot(*(main.line.p[:, :2] - q[:2]).T).min() > 16:
        stack(q - d * 4.0, f, 12.2, 8.0, int((q[2] - 5.2) // 2.62), base=q[2] - 1.25 - 2.62 * int((q[2] - 5.2) // 2.62), seed=int(s), top=False)
for x, y in ((-120, 272), (-120, 296)):                          # light under it, for those in the canyon
    w.lamp((x, y, 11.6), (255, 206, 140), .8, LAMP_ROW, 26, 330, ("under", "deck"))
for side in (-1, 1):
    edge(w, corner, side, 30, corner.length - 30, verge=0)
# Outside the bend into the canyon stand the red ones, until the last lap.
p, f, u, d = corner.frame(52)
for side in (-1, 1):                                             # what one drives on up there: more containers
    for s in np.arange(U0 + 62, U1 - 10, 24.6):
        m = s + 12.2
        if m + 12 > U1:
            break
        if GAP2 - 12 < m < GAP2 + 27:
            continue
        q, f, u, d = main.frame(m, side * 8.3)
        h = q[2] - 3.8
        if h < 2:
            continue
        n = int(np.clip(round(h / 2.62), 1, 4))
        a, b = q - f * 12.3, q + f * 12.3
        c = [np.array([*b[:2], 3.8]), b - Z * .1, a - Z * .1, np.array([*a[:2], 3.8])]
        if side < 0:
            c = [c[3], c[2], c[1], c[0]]
        w.face(c, [(0, 128), (0, 128 - 32 * n), (128, 128 - 32 * n), (128, 128)], STACKS[int(m // 24.6) % 3], 0, ALWAYS, ("under", side, int(m // 80)))

main.free.append((U0, U1, "stacks"))
for a, b in ((GAP2, -1), (GAP2 + 15, 1), (LEAP, -1)):              # the ends of the stacks at the gaps
    p, f, u, d = main.frame(a)
    n = max(1, round((p[2] - 3.8) / 2.62))
    c = [p - d * 8.3 * b + Z * (3.8 - p[2]), p - d * 8.3 * b - Z * .15, p + d * 8.3 * b - Z * .15, p + d * 8.3 * b + Z * (3.8 - p[2])]
    w.face(c[::-1], [(88, 128), (88, 128 - 32 * n), (0, 128 - 32 * n), (0, 128)], "stack_b", BOTH | GLOW, ALWAYS, ("under", 9))

for side in (-1, 1):
    main.side(side, "wall", 0, None)
    barrier_concrete(w, main, side, LINE + 20 if side < 0 else 0, B0)
    barrier_concrete(w, main, side, LEAP + GAP + 2, S0)
    edge(w, main, side, U0 + 20, GAP2, verge=0)
    edge(w, main, side, GAP2 + 15, LEAP, verge=0)
barrier_concrete(w, main, -1, S1, None)
barrier_concrete(w, main, 1, S1, None)

# --- the freighter: gone in the last lap ---
SHIP0, SHIP1 = -60.0, 252.0
SEA = QUAY - 3.0                                                 # its side
with zone(w, "ship_0", show=[(0, 9999)]):
    for x in np.arange(SHIP0, SHIP1 - 1, 24.0):
        w.face([(x + 24, SEA, -1.4), (x + 24, SEA, 10.6), (x, SEA, 10.6), (x, SEA, -1.4)], [(0, 128), (0, 0), (128, 0), (128, 128)], "hull", 0, ALWAYS)
    bow = SHIP0 - 34
    w.face([(SHIP0, SEA, -1.4), (SHIP0, SEA, 10.6), (bow - 8, SEA - 11, 13.5), (bow + 5, SEA - 11, -1.4)], [(0, 128), (0, 0), (170, 0), (150, 128)], "hull", 0, ALWAYS)
    stern = SHIP1
    w.face([(stern, SEA - 22, -1.4), (stern, SEA - 22, 10.6), (stern, SEA, 10.6), (stern, SEA, -1.4)], [(0, 128), (0, 0), (110, 0), (110, 128)], "hull", 0, ALWAYS)
with zone(w, "ship_1", show=[(0, 9999)]):
    for k, x in enumerate(np.arange(SHIP0 + 6, SHIP1 - 62, 25.0)):
        if k % 4 == 2:
            continue
        stack((x + 12, SEA - 4), (-1, 0), 24.4, 14, 2 + k % 2, base=10.2, seed=k, ends=True)
    x0, x1 = SHIP1 - 52, SHIP1 - 10                              # where they live on board
    for lift, inset, high in ((10.6, 0, 9.0), (19.6, 4, 6.0)):
        a, b, y = x0 + inset, x1 - inset, SEA - 1.5 - inset
        w.face([(b, y, lift), (b, y, lift + high), (a, y, lift + high), (a, y, lift)], [(0, high * 42), (0, 0), ((b - a) * 5.3, 0), ((b - a) * 5.3, high * 42)], "liner_ports", GLOW, ALWAYS)
        for x, way in ((a, 1), (b, -1)):
            c = [(x, y - 16, lift), (x, y - 16, lift + high), (x, y, lift + high), (x, y, lift)]
            w.face(c if way < 0 else c[::-1], [(0, high * 42), (0, 0), (85, 0), (85, high * 42)] if way < 0 else [(85, high * 42), (85, 0), (0, 0), (0, high * 42)], "liner_ports", GLOW, ALWAYS)
    box(w, (SHIP1 - 24, SEA - 9, 30), (9, 6, 10), (1, 0, 0), "station_edge", None, ALWAYS, metre=13, bottom=False)
    for x in (SHIP0 - 20, 60.0, SHIP1 - 40):                     # masts with bulbs from one to the next
        box(w, (x, SEA - 8, 26), (.5, .5, 34), (1, 0, 0), "pillar", None, ALWAYS, bottom=False, top=False)
    for a, b in ((SHIP0 - 20, 60.0), (60.0, SHIP1 - 40)):
        w.face([(b, SEA - 8, 32), (b, SEA - 8, 43), (a, SEA - 8, 43), (a, SEA - 8, 32)], [(0, 128), (0, 0), (640, 0), (640, 128)], "light_string", BOTH | CLEAR | GLOW, ALWAYS)

# --- what stands on the wharf ---
AMBER, WARM = (255, 170, 80), (255, 206, 140)


def crane(x, y0, y1, high, boom, tag):
    """A portal crane over the road: four legs, a girder that reaches out over the ship, a cabin with light in it."""
    for y in (y0, y1):
        for q in (x - 7, x + 7):
            _panel(w, (q, y, 3.8 + high / 2), (0, 1, 0), Z, 2.6, high, "crane_steel", tag, BOTH | CLEAR | GLOW, ALWAYS, (128, 128 * round(high / 4)))
            _panel(w, (q, y, 3.8 + high / 2), (1, 0, 0), Z, 2.6, high, "crane_steel", tag, BOTH | CLEAR | GLOW, NEAR, (128, 128 * round(high / 4)))
        _panel(w, (x, y, 3.8 + high), (1, 0, 0), Z, 17, 2.4, "crane_steel", tag, BOTH | CLEAR | GLOW, ALWAYS, (768, 128))
    for q in (x - 6, x + 6):
        _panel(w, (q, (y1 - boom) / 2 + y0 / 2, 6.6 + high), (0, 1, 0), Z, y1 - y0 + boom, 3.4, "crane_steel", tag, BOTH | CLEAR | GLOW, ALWAYS, (128 * round((y1 - y0 + boom) / 3.4), 128))
    box(w, (x, y1 - 8, high + 2.4), (5, 4, 3.4), (1, 0, 0), "station_window", tag, ALWAYS, GLOW)
    w.lamp((x, y1 - 8, high + 9.6), (255, 50, 40), .9, LAMP_BLINKS, 12, 6, tag)
    for q in (x - 7, x + 7):
        w.lamp((q, (y0 + y1) / 2, high + 3.6), WARM, .5, 0, 34, 420, tag)


CRANES = (96.0, -78.0)
for x in CRANES:
    y = float(main.line.at(near(main, x, 8))[0][1])
    crane(x, QUAY + 1.4, y + 17, 25, 34, ("crane", int(x)))
for s in np.arange(20, B0 - 20, 27.0):                    # bulbs over the road, all along the wharf
    pennants(w, main, s, high=6.6, tall=2.2, over=1.2, tex="light_string", poles=True)
for s in np.arange(near(main, 640, 60), main.length - 10, 36.0):
    pennants(w, main, s, high=6.6, tall=2.2, over=1.2, tex="light_string", poles=True)
lamps(w, main, side=1, s0=B1 + 4, s1=C0 - 56, colour=AMBER, power=110)
lamps(w, main, side=-1, s0=LEAP + GAP + 20, s1=S0 - 5, colour=AMBER, power=110)
lamps(w, main, side=-1, s0=S1 + 10, s1=near(main, 640, 60), colour=AMBER, power=110)
spots(w, main, near(main, 640, 60), None, ((255, 190, 110), (255, 150, 90)), every=40, high=8, reach=26, power=150)
spots(w, main, 0, B0, ((255, 190, 110), (255, 150, 90), (255, 210, 150)), every=40, high=8, reach=26, power=150)
spots(w, main, near(main, -150, 230), U0 + 20, ((255, 180, 90), (120, 200, 255), (255, 130, 110)), every=34, high=10, reach=26, power=230)
spots(w, main, U0 + 30, LEAP, ((255, 190, 110), (255, 150, 90)), every=46, high=8, reach=24, power=120)
for s in np.arange(near(main, -120, 270), U0, 30.0):
    if np.hypot(*(corner.line.p[:, :2] - main.line.at(s)[0][:2]).T).min() < 13:
        continue
    pennants(w, main, s, high=8.4, tall=2.2, over=1.0, tex="light_string", poles=False)
LAND = near(main, 330, 0)                                        # where the crowd stands: across from the ship
crowd(w, main, 1, LINE - 92, LINE + 14, off=1.4)
crowd(w, main, 1, near(main, 60, 16), near(main, -40, 14), off=1.4)
crowd(w, main, -1, near(main, -372, 60), near(main, -372, 170), off=1.6)
crowd(w, main, -1, near(main, 640, 120), near(main, 622, 14), off=1.6)
crowd(w, main, -1, near(main, 356, 214), near(main, 392, 162), off=1.6)
stacks(main, 1, near(main, 30, 22) + 0, near(main, -60, 12), off=14, tiers=(3, 5), seed=21, miss=.1)
stacks(main, 1, near(main, -110, 2), near(main, -250, 0), off=6, tiers=(2, 5), seed=22, miss=.15)
stacks(main, 1, near(main, 560, 0), near(main, 280, 0), off=7, tiers=(2, 4), seed=23, miss=.2) if 0 else None
stacks(main, -1, near(main, -340, 230), near(main, -240, 230), off=5, tiers=(2, 4), seed=24)
stacks(main, 1, LEAP + GAP + 10, near(main, 350, 200), off=5, tiers=(3, 5), seed=25)
stacks(main, -1, near(main, 120, 440), near(main, 300, 440), off=4, tiers=(5, 7), seed=26, miss=.35)
stacks(main, 1, near(main, 100, 440), near(main, 300, 440), off=9, tiers=(4, 6), seed=27, miss=.45)
for x, k in ((250, 0), (285, 1), (330, 2), (365, 3)):            # sheds across from the ship
    box(w, (x + 1, 24, 7.6), (32, 14, 7.6), (1, 0, 0), ("shutter_shop", "roof_tile"), ("shed", k), ALWAYS, bottom=False)
    w.lamp((x, 15.5, 9.4), WARM, .7, 0, 18, 70, ("shed", k))

# The gas holder inside the banked bend, with a crown of lamps.
HX, HY, HR = -296.0, 115.0, 44.0
for k in range(12):
    a, b = (np.array([HX + HR * np.cos(t), HY + HR * np.sin(t), 0]) for t in (np.pi / 6 * k, np.pi / 6 * (k + 1)))
    w.face([a + Z * 3.9, a + Z * 30, b + Z * 30, b + Z * 3.9], [(0, 384), (0, 0), (256, 0), (256, 384)], "tank", 0, ALWAYS, ("holder", 0))
    w.lamp((*(a * 1.003)[:2], 31), (255, 120, 60) if k % 2 else (120, 220, 255), .7, LAMP_ROW, 16, 30, ("holder", 1))
    if k % 2:
        _panel(w, a + Z * 17, unit(np.cross(np.array([np.cos(np.pi / 6 * k), np.sin(np.pi / 6 * k), 0]), Z)), Z, 2.2, 28, "crane_steel", ("holder", 1), BOTH | CLEAR, ALWAYS, (128, 1024))
w.face([(HX + HR * np.cos(t), HY + HR * np.sin(t), 30) for t in np.linspace(np.pi, -np.pi / 2, 4)], [(0, 0), (0, 128), (128, 128), (128, 0)], "rust_plate", 0, ALWAYS, ("holder", 0))
for t, tex in ((200, "sign_a"), (110, "sign_c"), (320, "sign_e")):  # what is written on it burns
    q = np.array([np.cos(np.radians(t)), np.sin(np.radians(t)), 0])
    _panel(w, (HX + (HR + .8) * q[0], HY + (HR + .8) * q[1], 21), np.cross(-q, Z), Z, 18, 10, tex, ("holder", 1), BOTH | CLEAR | GLOW)

# And outside it tanks, close to the road, the nearest with a name on it.
for k, (x, y, rad, high) in enumerate(((-404, 6, 15, 15), (-412, 58, 17, 19), (-414, 116, 15, 14), (-412, 176, 18, 21), (-398, 240, 15, 15), (-340, 272, 16, 18))):
    for j in range(8):
        a, b = (np.array([x + rad * np.cos(t), y + rad * np.sin(t), 3.8]) for t in (np.pi / 4 * j, np.pi / 4 * (j + 1)))
        if (a + b) @ np.array([1.0, 0, 0]) / 2 > x - 2 or k > 3 and (a + b)[1] / 2 < y + 2:
            w.face([a, a + Z * high, b + Z * high, b], [(0, high * 12), (0, 0), (rad * 24, 0), (rad * 24, high * 12)], "tank" if k % 2 else "rust_plate", 0, ALWAYS, ("tank", k))
    w.lamp((x, y, high + 5.5), (255, 60, 50), .8, LAMP_BLINKS, 10, 5, ("tank", k))
    w.lamp((x + rad + 5, y - 3, 11), (255, 170, 80) if k % 2 else (120, 210, 255), .5, 0, 30, 260, ("tank", k))
_panel(w, (-394, 58, 28), (0, 1, 0), Z, 22, 11, "sign_e", ("tank", 1), BOTH | CLEAR | GLOW)
_panel(w, (-392, 176, 30), unit(np.array([.4, 1, 0])), Z, 20, 10, "sign_c", ("tank", 3), BOTH | CLEAR | GLOW)

# The warehouse one drives through.
tunnel(w, main, S0, S1, wall="shutter_shop", roof="under_deck", high=8.0, every=16.0, colour=(255, 214, 160), face="shutter_shop", mouth=(13.0, 4.0), power=120.0)
for s, x in ((S0 + 24, -5.8), (S0 + 78, 5.6)):                   # what stands about in it
    q, f, u, d = main.frame(s, x)
    w.thing("figure", main, s, x=x * 1.18, name=f"crate.{int(s)}", p=(0, 160))
gantry(w, main, S0 - 6, ["board_ads_c", "board_ads_d"], wide=7, high=3, bottom=8.6)

# Along the top: towers of boxes on both sides, ropes of bulbs between them, somebody who watches from up there.
for s in np.arange(U0 + 60, U1 - 20, 32.0):
    if not GAP2 - 8 < s < GAP2 + 24:
        pennants(w, main, s, high=6.8, tall=2.2, over=.9, tex="light_string", poles=True)
crowd(w, main, -1, near(main, 322, 440), near(main, 350, 392), off=.9)
crowd(w, main, -1, U0 + 74, U0 + 74 + 40, off=.9)

# Round the head of the dock: sheds with names in light, lamps close by, a crane that rests.
def shed(x, y, along, long, deep, high, sign=None, k=0):
    """A warehouse with its long side to the road and a lamp over each gate."""
    f = unit(np.array([*along, 0.0]))
    d = np.cross(f, Z)
    c = np.array([x, y, 3.8]) + d * deep / 2
    box(w, c + Z * high / 2, (long, deep, high), f, ("shutter_shop", "roof_tile"), ("sheds", k), ALWAYS, bottom=False, metre=32 * 4 / high)
    for q in np.arange(-long / 2 + 6, long / 2, 14.0):
        w.lamp(np.array([x, y, 3.8 + high * .72]) + f * q - d * 1.2, WARM, .6, 0, 20, 90, ("sheds", k))
    if sign:
        _panel(w, np.array([x, y, 3.8 + high + 2.6]) + d * 1.0, f, Z, 12, 6, sign, ("sheds", k), BOTH | CLEAR | GLOW)


shed(668, 95, (0, -1), 70, 16, 9, "sign_d", 1)
shed(664, 10, (0, -1), 60, 16, 7, "sign_f", 2)
shed(600, 184, (1, 0), 40, 14, 10, "sign_b", 3)
shed(520, 14.5, (-1, 0), 70, 12, 7, "sign_a", 4)
shed(440, 14.5, (-1, 0), 60, 12, 8, None, 5)
shed(325, 236, (0, 1), 50, 14, 8, "sign_e", 6)
lamps(w, main, side=1, s0=near(main, 640, 120), s1=None, colour=AMBER, power=110)
crane(500.0, QUAY + 1.4, 17, 25, 34, ("crane", 9))
crane(-240.0, QUAY + 1.4, 17, 25, 34, ("crane", 8))

# Tugs in the basin, a light on each.
for x, y, k in ((455, 70, 0), (520, 96, 1), (560, 60, 2)):
    _panel(w, (x, y, 3.2), unit(np.array([1, .3 * (k - 1), 0])), Z, 9, 7, "fisher", ("tug", 0), BOTH | CLEAR)
    w.lamp((x, y, 7.4), WARM, .5, 0, 16, 40, ("tug", 0))

# --- the red containers in the corner of the canyon ---
w.style = 30
for s in np.arange(30, corner.length - 20, 18.0):                # green lamps that only burn when the way is open
    for side in (-1, 1):
        w.lamp(corner.place(s, side * 4.2, .5), (90, 255, 150), .5, LAMP_ROW, 12, 26, ("green", int(s // 90)))
w.style = 0
w.thing("lights", corner, 40, name="corner_lamps", p=(30, 2))
R = 46.0
p, f, u, d = corner.frame(R)
w.group = "red_wall"
stack(p + f * 1.0 - d * 0.0, d, 13.4, 2.6, 3, tex="container_a", base=p[2] - .1, back=True)
w.group = None
shut_mouth(w, main, C0, -1, "red_wall", high=1.3, before=56.0)
way_sign(w, main, C0, corner, gate="red_wall")
w.block(corner, R, 1.4, 0, 6.4, high=8, thing="red_wall")
w.thing("gate", corner, R, 0, name="red_wall", p=(0, 0))

# --- at the line ---
q = np.array([LINE, LINE + 3])
strip(w, main, q, np.c_[np.full(2, -8), np.full(2, .03)], np.c_[np.full(2, 8), np.full(2, .03)], "start_line", ROAD, ALWAYS, ("line", 0), size=(4.0, 4.0))
gantry(w, main, LINE + 2, ["board_ads_a", "board_ads_b"], wide=7, high=3, bottom=6.4)

# --- what the race needs ---
lap(w, (main, None, None))
grid(w, main, LINE)
w.thing("start", main, LINE - 60, p=(0,))
cut(w, main, C0, corner, often=1)
for x, name in zip(CRANES, ("swing_0", "swing_1")):
    w.thing("area", main, near(main, x, 8), name=name)
pad(w, main, near(main, -160, 2), -5)
pad(w, main, near(main, -372, 100), 0)
pad(w, main, near(main, -120, 380), 4)
pad(w, main, U0 + 30, 0, wide=5)
pad(w, main, LEAP - 26, -4)
pad(w, main, S0 + 50, 4.5)
for k in (.2, .48, .8):
    pad(w, corner, corner.length * k, 0, wide=3)
for k, x in enumerate((540, 470, 400, 330)):                     # the long way home: from side to side
    pad(w, main, near(main, x, 0), (-4.5, 4.5)[k % 2])
bulbs(w, main, near(main, 300, 0), 5, -5, many=6, step=7)
w.thing("area", main, near(main, 500, 0), name="ferries_over")
tapes(w, main, near(main, 40, 22), 0)
tapes(w, main, near(main, -286, 230), 0)
tapes(w, main, near(main, 180, 440), 0)
tapes(w, main, S1 - 24, 0)
bulbs(w, main, near(main, -10, 18), -5.5, -5.5)
bulbs(w, main, near(main, -330, 8), 4, 6)
bulbs(w, main, near(main, -352, 208), 5.5, 6)
bulbs(w, main, near(main, -150, 236), -4, -5.8)
bulbs(w, main, near(main, -112, 418), 4, 5.8)
bulbs(w, main, near(main, 96, 440), -5, 0)
bulbs(w, main, near(main, 330, 432), 4, 5.8)
bulbs(w, main, near(main, 356, 188), -4, -5.8)
bulbs(w, main, S0 + 14, 5, -5, many=6, step=8)
bulbs(w, main, near(main, 632, 130), 4, 5.8)
bulbs(w, corner, 90, 0, 0)
if __name__ == "__main__":
    w.write("build/gp_harbour.raw")
    print("lap", round(main.length), "corner", round(corner.length), "for", round(C1 - C0), "marks", [round(x) for x in (B0, B1, C0, U0, LEAP, S0, S1)])
