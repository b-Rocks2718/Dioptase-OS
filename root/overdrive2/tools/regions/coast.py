"""THE COAST: the last sun over the sea, a road in the cliff, an older one below it, a port.

South to north along the shore, the sea on the left hand. The Corniche runs along the edge of the
cliff at some fifty metres, cuts through the headlands in tunnels and crosses the gorge on a
viaduct beside the railway; the old road leaves it for the village at the water and comes back up
in bends; behind the last headland one turns inland into the long tunnel to the city, or goes down
the hairpins to the port. Behind the first bend, on the land side, a lane comes out of a yard.
"""
import numpy as np
from kit import *

w = World("coast", horizon="sea", dusk=(192, 6), dawn=(20, 6), rich=66)
bumps = noise(3, 260.0, 4)
fine = noise(8, 34.0, 2)

# --- the shore: headlands and coves ---
SHORE = np.array([(-40, -1500), (-70, -900), (-60, -500), (-95, -200), (-80, 150), (-190, 420), (-330, 700), (-270, 1010), (-120, 1260), (-20, 1480),
                  (-90, 1740), (-290, 1960), (-400, 2230), (-310, 2520), (-130, 2700), (-40, 2900), (-110, 3130), (-300, 3340), (-390, 3620), (-330, 3900),
                  (-300, 4150), (-360, 4420), (-520, 4700), (-560, 5200), (-540, 6000)], float)
LINE = np.array([(np.interp(t, SHORE[:, 1], SHORE[:, 0]), t) for t in np.arange(-1500, 6000, 12.0)])
for _ in range(40):                                              # corners off
    LINE[1:-1, 0] = (LINE[:-2, 0] + 2 * LINE[1:-1, 0] + LINE[2:, 0]) / 4


def from_shore(x, y):
    """How far inland a place is, metres; negative in the sea."""
    x, y = np.atleast_1d(np.asarray(x, float)), np.atleast_1d(np.asarray(y, float))
    out = np.empty(x.shape)
    fx, fy, fo = x.ravel(), y.ravel(), out.ravel()
    for k in range(0, len(fx), 4096):
        d2 = (fx[k:k + 4096, None] - LINE[:, 0]) ** 2 + (fy[k:k + 4096, None] - LINE[:, 1]) ** 2
        fo[k:k + 4096] = np.sqrt(d2.min(1)) * np.sign(fx[k:k + 4096] - np.interp(fy[k:k + 4096], LINE[:, 1], LINE[:, 0]))
    return out


def low(y):
    """0 where the cliff is high, 1 at the village's cove, the gorge and the port, where it is not."""
    y = np.asarray(y, float)
    bell = lambda c, s: np.exp(-((y - c) / s) ** 2)
    return np.clip(bell(1500, 150) + 0.95 * bell(2880, 120) + 1.0 * bell(4230, 230), 0, 1)


def base(x, y):
    """The land without roads: rocks, a cliff, a shelf, then uphill to the ridge in the east."""
    d = from_shore(x, y).reshape(np.shape(x)) if np.shape(x) else from_shore(x, y)[0]
    k = low(y)
    cliff = np.interp(d, [-60, -6, 0, 10, 44, 70], [-14, -5, -1, 5, 47, 50])
    beach = np.interp(d, [-60, -6, 0, 40, 160, 420], [-14, -3, 0.5, 3.5, 12, 62])
    h = cliff * (1 - k) + beach * k + np.clip(np.asarray(d) - 80, 0, 700) * 0.17 * (1 - 0.6 * k)
    return h + bumps(x, y) * np.clip(np.asarray(d) / 160 - 0.2, 0, 1) * 13 + fine(x, y) * np.clip(np.asarray(d) / 30, 0, 1) * 1.5


# --- roads ---
def along(y, off, z, *more):
    """A point `off` metres inland of the shore at y."""
    return (float(np.interp(y, LINE[:, 1], LINE[:, 0])) + off, y, z, *more)


def near(road, y):
    """Metres along a road where it first comes to this y."""
    return float(road.line.d[np.argmax(road.line.p[:, 1] >= y)])


corniche = w.road("Corniche", [
    along(-420, 66, 58), along(-80, 64, 57, 420), along(230, 66, 55, 300), along(520, 70, 53, 260), along(790, 62, 52, 230),
    along(1060, 66, 50, 230), along(1290, 80, 48, 240), (62, 1500, 46, 220), along(1770, 66, 46, 230), along(2030, 66, 48, 240),
    along(2280, 62, 50, 210), along(2520, 74, 52, 230), along(2690, 90, 53, 240), (52, 2890, 53, 220), along(3110, 80, 53, 230),
    along(3360, 74, 52, 240), along(3640, 106, 51, 230), along(3890, 84, 49, 260), (-140, 4080, 47, 170), (60, 4200, 46, 200),
    (420, 4260, 44, 400), (1500, 4300, 30)], width=12, lanes=3)

# The bridge over the village's cove is being mended: 26 metres of it are missing. The road rises before them.
b0, b1 = near(corniche, 1375), near(corniche, 1625)
g0 = near(corniche, 1492)
g1 = g0 + 26.0


corniche.lip(g0, 26.0, 1.9)

lane = w.road("Lane", [(430, -660, 92), (350, -560, 88, 60), (250, -500, 81, 60), (150, -470, 74, 60), (90, -390, 67, 50), corniche.at(170).into(4.0)],
              width=5, lanes=1, ground="gravel", sides=("soft", "soft"))

# Below the Corniche: to the village at the water, along the rocks, up again.
old = w.road("Old road", [corniche.at(1230).out(-9.0),
                          along(1010, 30, 43, 60), along(1130, 26, 34, 90), along(1240, 30, 24, 70), along(1330, 52, 15, 50),
                          (-6, 1440, 9, 80), (4, 1560, 7, 90), (-48, 1690, 8, 80), along(1800, 14, 10, 110), along(1950, 16, 11, 110),
                          along(2120, 18, 12, 130), along(2280, 20, 12, 120), along(2430, 20, 12, 120), along(2600, 26, 11, 110), (-90, 2740, 10, 90),
                          (-6, 2850, 10, 90), (10, 2960, 11, 90), along(3080, 34, 16, 70), along(3180, 30, 26, 70), along(3270, 34, 36, 80),
                          corniche.at(near(corniche, 3380)).into(-9.0)],
             width=8, lanes=2, sides=("rail", "wall"))

# Over it: gravel along the ridge, from behind the last headland back to the lane.
ridge = w.road("Ridge road", [corniche.at(5250).out(9.0), (330, 4215, 47, 60), (420, 4130, 56, 50), (400, 4010, 66, 50), (500, 3900, 80, 60), (430, 3720, 96, 70),
                              (520, 3500, 112, 90), (420, 3260, 124, 90), (330, 3060, 118, 80), (430, 2860, 122, 80), (520, 2640, 131, 90),
                              (380, 2420, 138, 90), (300, 2180, 130, 100), (420, 1960, 126, 90), (500, 1720, 118, 90), (400, 1500, 112, 80),
                              (460, 1260, 120, 80), (330, 1040, 124, 80), (240, 800, 116, 90), (330, 560, 110, 80), (430, 340, 106, 80),
                              (330, 120, 102, 70), (420, -90, 98, 70), (350, -300, 92, 60), (335, -400, 87, 40), (275, -458, 81, 40), lane.at(320).into(5.0)],
               width=7, lanes=1, ground="gravel", sides=("soft", "soft"))

# Down to the port in four hairpins, along the quay, and up again farther south: Odette's round.
port = w.road("Port road", [corniche.at(4980).out(-9.0), (30, 4290, 41, 45), (90, 4400, 36, 26), (-30, 4420, 31, 60), (-190, 4400, 26, 24), (-160, 4490, 23, 24),
                            (0, 4490, 18, 90), (110, 4540, 14, 26), (40, 4610, 11, 26), (-120, 4590, 7, 80), (-230, 4640, 4.5), (-300, 4760, 4),
                            (-395, 4700, 4), (-380, 4560, 4)],
              width=9, lanes=2, sides=("rail", "rail"))
quay = w.road("Quay", [port.end.out(0), along(4390, 34, 4, 90), along(4260, 34, 4, 110), along(4130, 30, 6, 110), along(4000, 24, 12, 90), along(3900, 22, 18, 60),
                       along(3800, 22, 25, 60), along(3700, 20, 32, 90), along(3602, 14, 37, 22), along(3580, 68, 39, 22), along(3655, 78, 42),
                       corniche.at(near(corniche, 3730)).into(-9.0)],
              width=9, lanes=2, sides=("rail", "wall"))
# A round before the white wall: one can go in circles there and never has to stop.
cinema = w.road("Drive-in", [quay.at(110).out(-7.0), (-262, 4386, 5, 40), (-196, 4362, 6, 26), (-176, 4290, 7, 34), (-222, 4236, 6, 40), quay.at(450).into(-7.0)],
                width=7, lanes=1, sides=("soft", "soft"))
# Out to sea: a causeway that is broken (whoever has a wing gets over), and beside it a lane that only posts in
# the water show: past the ship that lies out there, through its car deck, and back to the shore in the gorge.
cause = w.road("Causeway", [port.at(-96).out(8.5), (-404, 4552, 4, 34), (-560, 4584, 4, 120), (-760, 4720, 4, 220), (-1080, 4800, 4, 300), (-1560, 4830, 4)], width=8, lanes=2, sides=("rail", "rail"), bank=0)
cause.lip(330.0, 150.0, 2.8)
SHIP = np.array([-1130.0, 3900.0])
sea_lane = w.road("Sea lane", [cause.at(186).out(-8.0), (-640, 4540, 1.0, 90), (-840, 4330, 0.3, 200), (-1090, 4040, 0.3, 160), (-1130, 3962, 2.0), (-1130, 3838, 2.0),
                               (-1120, 3700, 0.3, 200), (-960, 3420, 0.3, 240), (-640, 3130, 0.3, 240), (-270, 2770, 1.0, 120), (-122, 2712, 9.9, 40), old.at(near(old, 2800)).into(-6.5)],
                  width=9, lanes=1, sides=("water", "water"), bank=0)
# The Corniche of long ago went round the second headland, not through it.
c3, c4 = near(corniche, 2170), near(corniche, 2330)
long_ago = w.road("Old Corniche", [corniche.at(c3 - 78).out(-9.0), along(2170, 22, 48.4, 50), along(2250, 12, 49, 60), along(2320, 20, 49.4, 50), corniche.at(c4 + 96).into(-9.0)],
                  width=9, lanes=2, sides=("rail", "rail"), flags=OLD_ROAD)
# The railway beside the viaduct: nobody drives there but the train.
v0, v1 = near(corniche, 2745), near(corniche, 3035)               # over the gorge
rails = w.road("Railway", [tuple(corniche.place(v0 - 150, 36, -3)), tuple(corniche.place(v0 - 40, 23, 1.0)), tuple(corniche.place((v0 + v1) / 2, 27, 1.4)) + (260,),
                           tuple(corniche.place(v1 + 40, 23, 1.0)), tuple(corniche.place(v1 + 150, 36, -3))], width=5, lanes=0, ground="gravel", sides=("drop", "drop"), flags=SECRET)
# --- faces ---
c1, c2 = near(corniche, 925), near(corniche, 1105)                # through the first headland
c5 = 5640.0                                                       # the long one to the city
corniche.widen(1, 5540, 5680, 5.2, 16.0)                          # a lane beside its closed mouth

cause.free.append((52, cause.length, "bridge"))
sea_lane.free.append((0, sea_lane.length - 90, "water"))
long_ago.free.append((64, long_ago.length - 64, "old"))
deck0 = float(sea_lane.line.d[np.argmin(np.hypot(*(sea_lane.line.p[:, :2] - [-1130, 3957]).T))])
deck1 = float(sea_lane.line.d[np.argmin(np.hypot(*(sea_lane.line.p[:, :2] - [-1130, 3843]).T))])
# On the far shore a mole comes out of the water.
mole = float(next(q for q, p in zip(sea_lane.line.d, sea_lane.line.p) if q > deck1 + 200 and p[2] > 1.15))
sea_lane.ground("water", 34, mole).ground("steel", deck0 - 8, deck1 + 8).side(0, "wall", deck0, deck1).room("hall", deck0, deck1)

class Shore(Land):
    """Cut a notch into the shelf where the high road crosses the village approach."""

    def height(self, x, y):
        """Take the projecting spur back into the bank behind the road."""
        z = super().height(x, y)
        limit = 21 + 11 * np.hypot(np.asarray(x) + 58.5, np.asarray(y) - 1267.5)
        return np.minimum(z, limit)


land = Shore(w, None, near=2.0, far=34.0)
HILLS = []                                                        # (x, y, radius, height): what the tunnels go through
for a, b, high in ((c1, c2, 30), (c3, c4, 34)):
    q = corniche.line.at((a + b) / 2)[0]
    HILLS.append((q[0] + 10, q[1], (b - a) * 0.62, high))
for s in np.arange(c5 + 215, corniche.length + 300, 120):
    q = corniche.line.at(min(s, corniche.length))[0]
    HILLS.append((q[0] + max(s - corniche.length, 0), q[1], 210, 46))
for s in (20.0, rails.length - 20.0):                             # the railway's tunnels
    q = rails.line.at(s)[0]
    HILLS.append((q[0] + 6, q[1], 46, 13))


YARD0, YARD1 = lane.line.at(0.0)[0], lane.line.at(0.0)[1]         # the lane's beginning, and where it goes


def ground(x, y):
    h = base(x, y)
    flat = np.clip(1.5 - np.hypot(np.asarray(x) - YARD0[0], np.asarray(y) - YARD0[1]) / 44, 0, 1)
    h = h * (1 - flat) + (YARD0[2] - 0.4) * flat
    # Where the causeway leaves the shore the ground stays under it.
    low_ = np.interp(np.asarray(x), [-425, -330, -240], [2.6, 3.4, 60.0]) + np.interp(np.asarray(y), [4380, 4470, 4720, 4820], [60.0, 0.0, 0.0, 60.0])
    h = np.minimum(h, low_)
    top = np.zeros(np.shape(x))
    for hx, hy, radius, high in HILLS:
        top = np.maximum(top, high * np.clip(1.25 - np.hypot(np.asarray(x) - hx, np.asarray(y) - hy) / radius, 0, 1) ** 0.7)
    return h + top


land.base = ground


def open_stretches(road, *closed):
    """What is left of a road without some stretches."""
    out, at = [], 0.0
    for a, b in sorted(closed):
        out.append((at, a))
        at = b
    out.append((at, road.length))
    return [(a, b) for a, b in out if b - a > 1]


# The Corniche. Its first lamps come on one after the other as one drives up to them.
LIT = [(170 + 90 * k, 260 + 90 * k) for k in range(11)]
for a, b in open_stretches(corniche, *LIT, (g0, g1)):
    surface(w, corniche, a, b, step=9.6, far=24)
for a, b in ((c1, c2), (c3, c4)):
    tunnel(w, corniche, a, b)
w.style = 20                                                      # its lamps can go out by themselves
tunnel(w, corniche, c5, corniche.length)
w.style = 0
w.thing("lights", corniche, c5 + 200, name="tunnel_lamps", p=(20, 2))
p, f, u, d = corniche.frame(corniche.length - .5)                 # one does not see its other end from here
w.face([p - d * 9 - u, p - d * 9 + u * 9, p + d * 9 + u * 9, p + d * 9 - u], [(0, 320), (0, 0), (576, 0), (576, 320)], "tunnel_roof", BOTH, ALWAYS, ("mouth", 200), style=20)
# The long viaduct has a straight deck. Let one girder carry two
# lengths of rail, with flat supports seen chiefly from the carriageway.
bridge(w, corniche, v0, v1, ground=lambda x, y: float(ground(x, y)), piers=48.0, rails=False, span=24)
for side in (-1,1):
    rail(w, corniche, side, v0, v1, step=12, spacing=16, crossed=False)
for a,b in ((b0,g0),(g1,b1)):
    bridge(w, corniche, a, b, ground=lambda x, y: float(ground(x, y)), piers=38.0, rails=False, span=16)
    for side in (-1,1):
        rail(w, corniche, side, a, b, step=9.6, spacing=16, crossed=False)
corniche.free.append((g0 - 1, g1 + 1, "bridge"))
for k, (a, b) in enumerate(LIT + open_stretches(corniche, *LIT, (c1, c2), (c3, c4), (v0, v1), (b0, b1), (c5, corniche.length))):
    w.style = k + 1 if k < len(LIT) else 0
    if w.style:
        surface(w, corniche, a, b, step=9.6, far=24)
        w.thing("lights", corniche, (a + b) / 2, name=f"lamps_{k + 1}", p=(k + 1, 4))
    beside(w, corniche, 1, [("verge", 2.4, -0.3, 4.0)], a, b, step=12.0, far=24)
    beside(w, corniche, -1, [("verge", 2.0, -0.4, 4.0)], a, b, step=12.0, far=24)
    # At each Y the two drivers share a strip of paving until the
    # branches are far enough apart for the guard rail between them.
    branches = ((1230, 1260), (c3 - 80, c3 - 49), (c4 + 66, c4 + 98),
                (near(corniche, 3380) - 30, near(corniche, 3380) + 2),
                (near(corniche, 3730) - 30, near(corniche, 3730) + 2), (4980, 5008))
    for lo,hi in open_stretches(corniche,*branches):
        if min(b,hi) > max(a,lo) + 1:
            rail(w, corniche, -1, max(a,lo), min(b,hi), step=12, spacing=16, crossed=False)
    for lo,hi in open_stretches(corniche,(137,170),(5250,5280)):
        if min(b,hi) > max(a,lo) + 1:
            rail(w, corniche, 1, max(a,lo), min(b,hi), step=12, spacing=16, crossed=False)
            lamps(w, corniche, side=1, s0=max(a,lo), s1=min(b,hi) - 0.02)
w.style = 0
lamps(w, corniche, side=1, s0=b0, s1=g0 - 20)
lamps(w, corniche, side=1, s0=g1 + 20, s1=b1)

# What the ordinary cars go over: two pairs of planks. And what stands at a place where a bridge is mended.
for x in (-4.0, 4.0):
    for off in (-0.8, 0.8):
        q0, q1 = corniche.place(g0 - 1.0, x + off, 0.06), corniche.place(g1 + 1.0, x + off, 0.06)
        box(w, (q0 + q1) / 2, (float(np.linalg.norm(q1 - q0)), 0.55, 0.14), q1 - q0, "wood_deck", ("planks", 0))
for s, x in ((g0 - 30, -5.4), (g0 - 30, 5.4), (g0 - 12, -5.4), (g0 - 12, 5.4), (g1 + 10, -5.4), (g1 + 10, 5.4)):
    w.lamp(corniche.place(s, x, 1.25), (255, 150, 40), 0.55, LAMP_BLINKS, 9.0, 12.0)
    w.thing("figure", corniche, s, x=x, name=f"barrier.{int(s)}{int(x > 0)}")
for s in (g0 - 46, g0 - 60, g0 - 74):
    for x in (-5.5, 5.5):
        w.thing("figure", corniche, s, x=x, name=f"cone.{int(s)}{int(x > 0)}")

# Two seams in the sediment run up and down the cutting. Keep the toe
# on the verge and pull the brow away from the road as the cliff rises.
def weathered(s, point):
    """Vary the exposed beds continuously across adjacent road chunks."""
    if point == 0:
        return 0,0
    rise = .8*np.sin(s*.119) + .65*np.sin(s*.27+.42)
    return 1 + rise*.36, rise + max(0, 6 - abs(s - 2810) * .062)


# The upper verge has a narrow shelf cut into bedrock. Turn it down
# past the crease where the steep bank above meets the gentler slope
# below, so a view from the lower road sees no daylight at the joint.
for a,b,depth in ((0,36,10), (1730,1950,32), (2100,2300,34), (2970,3040,52),
                  (3730,3800,14), (4426,4452,6)):
    beside(w, corniche, -1, [(None, -.4, -.4, 1), ("grass_dry", 7.5, -1.6, 12),
                             ("rock", 2.2, -depth, 14)], a, b, step=11, far=22)
    # And across its two ends, where one would otherwise look in behind it.
    for at, ahead in ((a, -1), (b, 1)):
        x = -float(corniche.halves(np.array([float(at)]))[0][0])
        shut(w, corniche, float(at), [(x, 0.0), (x - .4, -.4), (x - 7.9, -2.0), (x - 10.1, -2.0 - depth)], -2.0 - depth, ahead)


# The lower road approaches within seven metres at the join.
beside(w, corniche, -1, [(None, -.4, -.4, 1), ("grass_dry", 6.6, -1.8, 12),
                         ("rock", .08, -7, 12)], 4066, 4108, step=7, far=14)

surface(w, old, step=10.0, far=22.0)
beside(w, old, 1, [("verge", 0.65, -0.3, 4.0), ("rock", 0.8, 2.6, 12.0)], 96, 520, step=8.0, rough=weathered)
beside(w, old, 1, [("verge", 0.65, -0.3, 4.0), ("rock", 0.8, 2.6, 12.0)], 860, old.length - 96, step=8.0, rough=weathered)
beside(w, old, -1, [("verge", 1.2, -0.3, 4.0)], step=12.0, far=24)
for a,b in open_stretches(old, (near(old, 2800) - 105, near(old, 2800))):
    rail(w, old, -1, a, b, step=9.6, spacing=16, crossed=False)
    lamps(w, old, side=-1, s0=a, s1=b, height=6.0, arm=1.6, reach=22.0, power=40.0)

surface(w, lane, kind="gravel", step=8.0)
surface(w, ridge, kind="gravel", step=12.0, far=24.0)
for r in (lane, ridge):
    beside(w, r, 1, [("verge", 1.6, -0.3, 4.0)], step=12.0, far=24)
    beside(w, r, -1, [("verge", 1.6, -0.3, 4.0)], step=12.0, far=24)

# Along the gravel, stones that somebody has limewashed: nobody else would find the edge in the rain.
for k, s in enumerate(np.arange(30, ridge.length - 20, 15.0)):
    x = (4.3, -4.3)[k % 2]
    cross(w, ridge.place(s, x, -.12), .5, .5, "wall_low", ("stone", int(s // 48)), NEAR, flags=GLOW)

for r in (port, quay):
    surface(w, r, step=8.0)
    beside(w, r, 1, [("verge", 1.4, -0.3, 4.0)], step=12.0, far=24)
    beside(w, r, -1, [("verge", 1.4, -0.3, 4.0)], step=12.0, far=24)
    breaks = ((110, 133), (427, 450)) if r == quay else ()
    for a,b in open_stretches(r, *breaks):
        rail(w, r, -1, a, b, step=9.6, spacing=16, crossed=False)
    rail(w, r, 1, 24 if r == port else 0, r.length - 25 if r == quay else None,
         step=9.6, spacing=16, crossed=False)
    lamps(w, r, side=0, height=6.5, arm=1.8, reach=24.0, power=46.0)
surface(w, cinema, step=5.0)
for a, b in pieces(rails, 0, None):
    for layer, long in ((NEAR, 8.0), (FAR, 24.0)):
        at = steps(a, b, long)
        side = np.c_[np.full(len(at), 2.5), np.zeros(len(at))]
        strip(w, rails, at, side * [-1, 1], side, "tram_rail", 0, layer, ("road", "Railway", round(a, 1)), size=(None, 4.0))
bridge(w, rails, 100, rails.length - 100, ground=lambda x, y: float(ground(x, y)), piers=24.0, pier=(1.8, 4.0), thick=2.4, side="wall_low", under="wall_low", rails=False)


# Settle the hillside against the old road as well as today's paving.
at = np.append(np.arange(0, long_ago.length - 3, 6.0), long_ago.length)
n = len(at)
for k in range(2):
    strip(w, long_ago, at, np.c_[np.full(n, -4.5 + 4.5 * k), np.zeros(n)], np.c_[np.full(n, 4.5 * k), np.zeros(n)], "old_edge" if k else "old_lane", OLD | ROAD, NEAR, ("long ago", k), size=(None, 4.0))
strip(w, long_ago, at, np.c_[np.full(n, -4.5), np.zeros(n)], np.c_[np.full(n, 4.5), np.zeros(n)], "old_far", OLD, FAR, ("long ago", 0), size=(None, 16.0))
for k in (-1, 1):
    run = at[4:-4] if k > 0 else at
    strip(w, long_ago, run, np.c_[np.full(len(run), k * 4.7), np.full(len(run), .4)], np.c_[np.full(len(run), k * 4.7), np.full(len(run), .95)], "old_rail", OLD | BOTH, ALWAYS, ("long ago", 2), size=(0.55, 4.0))
    for s in np.arange(6, long_ago.length, 15.0):
        w.lamp(long_ago.place(s, k * 4.7, .9), (150, 255, 210), 0.2, LAMP_ROW, 5.0, 2.0)


def paint(x, y, z, steep):
    if z < 1.8:
        return "sand"
    if steep > 0.3:
        return "rock"
    return "grass_dry" if bumps(x + 900, y) > 0.05 else "grass"


def bank_step(road, a, b):
    """Follow the tight switchbacks and the drive-in at the spacing of the paving."""
    if road == cinema or (road == port and a < 400) or road == lane:
        return 7
    if road == corniche and a >= 5200:
        return 24
    if road == quay:
        return 10
    if road == ridge:
        return 18
    return 18 if (road == old and b > 2600) or (road == corniche and a < 4400 and b > 3300) else 30


land.lay(paint, reach=36.0, cell=bank_step, mid_reach=111.0, far_cell=78.0, far_reach=620.0, skip=lambda x, y, z: z < -4, closed=True)
sea(w, 0.0, -2700, -1500, 300, 6300, cell=300, skip=lambda x, y: x > np.interp(y, LINE[:, 1], LINE[:, 0]) + 320)

# --- the yard, and the lane between hedges ---
ahead0 = YARD1


def yard(s, x=0.0, h=0.0):
    """A place in the yard: metres before (or, negative, behind) the beginning of the lane."""
    return YARD0 + ahead0 * s + np.cross(ahead0, [0, 0, 1.0]) * x + [0, 0, h]


def upright(middle, wide, high, tex, ahead, flags=0, uv=(128, 128), tag="yard"):
    """A picture that stands on the ground and is seen by whoever looks along `ahead`."""
    a = unit(np.asarray(ahead, float) * [1, 1, 0])
    d = np.cross(a, [0, 0, 1.0]) * wide / 2
    m, z = np.asarray(middle, float), np.array([0, 0, high])
    w.face([m - d, m - d + z, m + d + z, m + d], [(0, uv[1]), (0, 0), (uv[0], 0), (uv[0], uv[1])], tex, flags, ALWAYS, (tag, 0))


box(w, yard(-7.5, 0, 2.1), (7, 9, 4.4), ahead0, ("wall_white", "roof_tile"), ("yard", 1))
upright(yard(-3.9), 4.4, 3.2, "garage_door", -ahead0)
upright(yard(-3.92, -3.4), 1.7, 3.0, "garage_wall", -ahead0)
house(w, tuple(yard(-6, 13, -0.4)), (12, 8), float(np.degrees(np.arctan2(ahead0[1], ahead0[0]))), floors=2, tag=("yard", 3))
w.lamp(yard(-3.2, 0, 3.9), (255, 196, 120), 0.7, 0, 16.0, 50.0)
for i in range(-3, 2):                                            # the ground of the yard itself
    for j in range(-3, 4):
        c = [yard(12 * i, 12 * j - 6, -0.55), yard(12 * i + 12, 12 * j - 6, -0.55), yard(12 * i + 12, 12 * j + 6, -0.55), yard(12 * i, 12 * j + 6, -0.55)]
        w.face(c, [(0, 384), (0, 0), (384, 0), (384, 384)], "gravel_plain", 0, ALWAYS, ("yard", 4 + (i > -1)))
for s in np.arange(24, 170, 4.0):
    for side in (-1, 1):
        p0, p1 = lane.place(s, side * 4.3, -0.4), lane.place(s + 4, side * 4.3, -0.4)
        z = np.array([0, 0, 2.0])
        w.face([p0, p0 + z, p1 + z, p1], [(0, 64), (0, 0), (128, 0), (128, 64)], "hedge", CLEAR | BOTH, ALWAYS, ("hedge", int(s // 48)))
for side in (-1, 1):                                              # the gate stands open
    p0 = lane.place(60, side * 3.4, 0)
    p1 = p0 + unit(lane.line.at(60)[1] + 0.35 * side * lane.line.at(60)[3]) * 2.4
    z = np.array([0, 0, 1.5])
    w.face([p0, p0 + z, p1 + z, p1], [(0, 128), (0, 0), (128, 0), (128, 128)], "gate_wood", CLEAR | BOTH, ALWAYS, ("yard", 2))
w.thing("figure", lane, 56, x=-3.9, name="attendant", yaw=-60)

# --- the village at the water ---
rng = np.random.default_rng(5)
o0, o1 = float(old.line.d[np.argmax(old.line.p[:, 1] >= 1395)]), float(old.line.d[np.argmax(old.line.p[:, 1] >= 1672)])
# The lit window walls are subdivided near lamps. Preserve their
# silhouettes in distant chunks without duplicating those light pools.
def terrace(w, middle, size, yaw, floors, base, pitch, tag):
    """Use the original four walls and roof at distance, before near-lamp subdivision."""
    key = (tag,w.style)
    first = len(w.faces.get(key,()))
    house(w, middle, size, yaw, floors=floors, base=base, pitch=pitch, tag=tag)
    faces = w.faces[key]
    for i in range(first,len(faces)):
        tex,flags,_,corners,uv = faces[i]
        faces[i] = tex,flags,NEAR,corners,uv
        faces.append((tex,flags,FAR,corners,uv))


for side in (-1, 1):
    s = o0
    while s < o1:
        wide, deep, floors = rng.uniform(13, 18), rng.uniform(6, 8), int(rng.integers(2, 4))
        q = old.place(s + wide / 2, side * (old.half + 1.7 + deep / 2))
        ahead = old.line.at(s + wide / 2)[1]
        z = min(float(land.height(q[0], q[1])), q[2])
        terrace(w, (q[0], q[1], z), (wide, deep), float(np.degrees(np.arctan2(ahead[1], ahead[0]))), floors=floors, base=-3.0, pitch=.33 if int(s//17)%3 else 0, tag=("village", int(s // 48)))
        s += wide + rng.uniform(1.2, 4.5)
for k in range(6):                                                # and behind them, up the slope and towards the water
    x, y = rng.uniform(-60, 120), rng.uniform(1400, 1660)
    if min(np.hypot(*(old.line.p[:, :2] - [x, y]).T).min(), np.hypot(*(corniche.line.p[:, :2] - [x, y]).T).min()) < 17:
        continue
    house(w, (x, y, float(land.height(x, y))), (rng.uniform(7, 10), rng.uniform(6, 8)), rng.uniform(0, 90), floors=2, base=-3.0, tag=("village", 90 + k // 3))
kx, ky = 34.0, 1662.0                                             # the church, with a lit clock face of its own
kz = float(land.height(kx, ky))
box(w, (kx, ky, kz + 9), (5, 5, 20), (0, 1, 0), ("wall_white", "roof_tile"), ("village", 80))
house(w, (kx + 10, ky, kz), (16, 9), 0.0, floors=2, pitch=0.5, base=-3.0, windows="wall_white", tag=("village", 80))
w.lamp((kx - 2.9, ky - 2.9, kz + 16), (255, 214, 140), 1.0, 0, 12.0, 10.0)

# --- petrol stations, boards ---
station(w, corniche, 1035, 1, side=1)
station(w, quay, 560, 2, side=-1)
station(w, ridge, 2475, 3, side=1, dark=True)
gantry(w, corniche, 1116, "board_village", wide=17, high=5)
board(w, corniche, near(corniche, 2660), 1, "board_viaduct")
gantry(w, corniche, 4780, "board_city")
gantry(w, corniche, 4866, "board_port", wide=15, high=5)

# Ways that are on no signpost: the ridge, the lane of posts, the Corniche of long ago.
seven(w, corniche, 5196, 1)
seven(w, cause, 150, -1)
seven(w, corniche, c3 - 120, -1)

# --- the closed mouth of the tunnel to the city ---
# From afar: lamps that blink on both sides, faster together the nearer, and a sign over the road. The boards stand
# across all three lanes. Beside them, behind mesh and lit by two work lamps, runs the lane that led the traffic past
# the works: the old arrows on the road still point there, and so does her board.
MESH0, MESH1 = 5550.0, 5598.0
gantry(w, corniche, 5304, ["paint_closed_2", "paint_closed_3"], wide=6, high=3)
for s in np.arange(5320, 5595, 25.0):
    for x in (-6.9, 6.9):
        if x < 0 or s < MESH0:
            w.lamp(corniche.place(s, x, 1.3), (255, 110, 40), 0.55, LAMP_BLINKS, 7.0, 6.0)
w.group = "city_boards"                                           # whoever comes back finds them put aside
for x in (-4, 0, 4):
    box(w, corniche.place(5600, x, .7), (.9, 3.7, 1.5), corniche.line.at(5600)[1], "barrier_concrete", ("mouth", 100))
    upright(corniche.place(5599, x, 1.6), 3.4, 1.9, ("barrier_board", "paint_closed_2", "paint_closed_3")[int(x // 4 + 1)], corniche.line.at(5600)[1], tag="mouth")
    w.lamp(corniche.place(5599, x, 3.7), (255, 60, 40), 0.7, LAMP_BLINKS, 6.0, 3.0)
    w.lamp(corniche.place(5594, x, 4.6), (255, 226, 180), 0.2, 0, 12.0, 60.0, glow=False)
w.group = None
w.block(corniche, 5600, .8, 0, 6.2, high=2.2, thing="city_boards")
w.thing("gate", corniche, 5600, 0, name="city_boards", p=(0, 0))
for a, b in ((MESH0 - 6, MESH0), (MESH1, MESH1 + 6)):             # stout posts at both ends of the fence
    box(w, (corniche.place(a, 6.2, .8) + corniche.place(b, 6.2, .8)) / 2, (b - a, .6, 1.6), corniche.place(b, 6.2) - corniche.place(a, 6.2), "barrier_concrete", ("mouth", int(a)))
    w.block(corniche, (a + b) / 2, (b - a) / 2, 6.2, .3, high=1.6)
seven(w, corniche, MESH0 - 14, 1, size=2.0)
for s in (5508, 5526, 5544):
    p, f, u, d = corniche.frame(s, 4.1)
    w.face([p - d * 1.5 - f * 2.4 + u * .03, p - d * 1.5 + f * 2.4 + u * .03, p + d * 1.5 + f * 2.4 + u * .03, p + d * 1.5 - f * 2.4 + u * .03],
           [(0, 128), (0, 0), (128, 0), (128, 128)], "road_marks_right", ROAD | CLEAR, NEAR, ("mouth", 200))
for s in (MESH0 + 12, MESH1 - 10):                                # behind it: the lamps of the works
    box(w, corniche.place(s, 11.6, 2.4), (.16, .16, 4.8), corniche.line.at(s)[1], "post", ("mouth", 102), layer=NEAR)
    w.lamp(corniche.place(s, 11.2, 4.6), (255, 236, 190), .5, 0, 15.0, 120.0)
for s in (5604, 5616, 5628):                                      # and the lamps of the tunnel, or none
    w.lamp(corniche.place(s, 4.4, 3.2), (255, 190, 100), .35, 0, 11.0, 34.0)
w.group = "city_mesh"
for a in np.arange(MESH0, MESH1, 8.0):
    p0, p1 = corniche.place(a, 6.15, 0), corniche.place(a + 8, 6.15, 0)
    z = np.array([0, 0, 2.6])
    w.face([p0, p0 + z, p1 + z, p1], [(0, 166), (0, 0), (512, 0), (512, 166)], "fence_mesh", CLEAR | BOTH)
w.group = None
w.block(corniche, (MESH0 + MESH1) / 2, (MESH1 - MESH0) / 2, 6.15, .15, high=2.6, kind="mesh", thing="city_mesh")
w.thing("gate", corniche, (MESH0 + MESH1) / 2, 6.15, name="city_mesh", p=(4, 2, 260, 3))
w.lamp(corniche.place(MESH1 + 14, 10.9, 3.4), (150, 255, 190), 0.5, 0, 12.0, 26.0)
w.thing("sign", corniche, 5600, 6.0, target="city_mesh", p=(1,))

# --- the white wall ---
film_at = np.array([-132.0, 4316.0, float(land.height(-132, 4316)) + 9.0])
box(w, film_at + [.6, 0, 0], (.6, 27, 15.4), (1, 0, 0), ("screen_white", "concrete"), ("cinema", 0), bottom=False)
w.group = "film_1"
film_wall(w, film_at, (1, 0, 0), 25.6, 14.4)
w.group = None
w.thing("film", place=tuple(film_at), name="film_1", p=(1, 260))
for k in range(5):
    q = np.array([-226 + 7 * k, 4290 + 14 * (k % 3)])
    w.thing("figure", place=(q[0], q[1], float(land.height(*q))), name=("estate", "hatch", "saloon", "van", "pickup")[k] + ".cinema", yaw=6 * k - 10)

q = np.array([-199.0, 4322.0])                                    # she comes here when she has been beaten
w.thing("figure", place=(q[0], q[1], float(land.height(*q)) + .05), name="odette.cinema", yaw=2, p=(0, 0, 2, 0, 1))

# --- the port ---
w.thing("figure", place=(-452, 4212, 0.0), name="ferry", yaw=97, p=(0, 600))
for k, y in enumerate((4492, 4530)):                              # sheds along the quay, their gates to the road
    s = float(quay.line.d[np.argmin(np.abs(quay.line.p[:, 1] - y))])
    left, right = (float(v) for v in quay.halves(s))
    p, f, u, d = quay.frame(s)
    inland = 1.0 if d[0] > 0 else -1.0                            # which side is away from the water
    x, y, _ = p + d * inland * ((right if inland > 0 else left) + 12.5)
    row_z = min(float(land.height(x + i, y + j)) for i in (-9, 9) for j in (-15, 15))
    box(w, (x, y, row_z + 3.0), (30, 18, 9.4), f * [1, 1, 0], ("shutter_shop", "roof_tile"), ("port", k))
    q = p + d * inland * ((right if inland > 0 else left) + 2.9)
    w.lamp((q[0], q[1], row_z + 6.4), (255, 170, 90), 0.8, 0, 22.0, 50.0)

# --- the causeway and its break ---
barrier(w, cause, 26, "cause_boards", "boards", tex="paint_closed_4")     # it is taken away when one can use it
b = list(w.blocks[-1])
b[7] = 0                                                                  # hard: nothing breaks it
w.blocks[-1] = tuple(b)
w.things[-1] = w.things[-1][:9] + ((4, 0, 170, 3, 0, 0, 0, 0),)
for x in (-3.4, 3.4):
    w.lamp(cause.place(24.5, x, 2.9), (255, 60, 40), 0.7, LAMP_BLINKS, 7.0, 5.0)
surface(w, cause, 0, 330, step=8.0)
surface(w, cause, 480, None, step=8.0)
bridge(w, cause, 52, 326, ground=lambda x, y: -7.0, piers=36.0, side="concrete", rails=False)
rail(w, cause, 1, 52, 326)
rail(w, cause, -1, 52, 185)
rail(w, cause, -1, 206, 326)
bridge(w, cause, 484, None, ground=lambda x, y: -7.0, piers=36.0, side="concrete")
lamps(w, cause, side=1, s0=20, s1=320, height=6.5, arm=1.8, reach=24.0, power=46.0)
lamps(w, cause, side=1, s0=484, height=6.5, arm=1.8, reach=24.0, power=46.0)
for s, x in ((352, -2.0), (387, 2.6), (422, -1.2), (456, 1.4)):    # what is left of it
    box(w, cause.place(s, x, -3.4), (3.0, 3.4, 6.0), cause.line.at(s)[1] * [1, 1, 0] + [.1 * x, 0, 0], "rock_wet", ("causeway", 1))
for s, colour in ((329, (255, 90, 50)), (481, (120, 255, 160))):
    for x in (-4.1, 4.1):
        w.lamp(cause.place(s, x, 1.2), colour, 0.8, LAMP_BLINKS, 14.0, 20.0)
w.thing("sign", cause, 314, target="", p=(4,))
w.thing("sign", cause, 18, target="cause_boards", p=(4,))

# --- the lane of posts, and the ship ---
surface(w, sea_lane, 0, 40, kind="concrete", step=5.0)
surface(w, sea_lane, mole - 6, None, kind="concrete", step=5.0)
bridge(w, sea_lane, mole + 6, sea_lane.length - 84, ground=lambda x, y: min(float(ground(x, y)), -3.0), piers=22.0, side="concrete", rails=False)
rail(w, sea_lane, 1, mole + 6, sea_lane.length - 112)
rail(w, sea_lane, -1, mole + 6, sea_lane.length - 112)
for side in (-1, 1):
    poles(w, sea_lane, side, 44, deck0 - 14, every=30, off=0.3, tex="snow_pole", size=(1, 2.5))
    poles(w, sea_lane, side, deck1 + 14, mole - 4, every=30, off=0.3, tex="snow_pole", size=(1, 2.5))
# Every third on the land side bears a small green light: which way one has come.
for s in np.arange(90, mole - 10, 90.0):
    if not deck0 - 14 < s < deck1 + 14:
        w.lamp(sea_lane.place(s, -4.85, 2.75), (90, 255, 150), 0.5, 0, 9.0, 8.0)
w.thing("sign", sea_lane, 26, p=(3,))
at = np.arange(deck0 - 8, deck1 + 9, 6.0)
strip(w, sea_lane, at, np.c_[np.full(len(at), -4.6), np.zeros(len(at))], np.c_[np.full(len(at), 4.6), np.zeros(len(at))], "steel_deck", ROAD | WET, ALWAYS, ("ship", 0))
S0 = np.array([SHIP[0], SHIP[1], 0.0])
hull = lambda y0, y1, x, z0, z1, tex, n, m, flags=0, k=1: w.face(
    [S0 + [x, y0, z0], S0 + [x, y0, z1], S0 + [x, y1, z1], S0 + [x, y1, z0]], [(0, m), (0, 0), (n, 0), (n, m)], tex, BOTH | flags, ALWAYS, ("ship", k))
for x in (-9.5, 9.5):                                             # its sides, inside and outside
    hull(-57, 57, x, -1.0, 8.4, "tank", 1824, 150)
    hull(-46, 40, x * 0.9, 8.4, 11.6, "hotel_wall", 1835, 128, WINDOWS)
    hull(-40, 26, x * 0.78, 11.6, 14.8, "hotel_wall", 1408, 128, WINDOWS)
for x in (-5.6, 5.6):
    hull(-44, 44, x, 1.9, 6.8, "container_e", 1109, 120, 0, 2)
w.face([S0 + [-9.5, -57, 8.4], S0 + [-9.5, 57, 8.4], S0 + [9.5, 57, 8.4], S0 + [9.5, -57, 8.4]], [(0, 0), (0, 912), (152, 912), (152, 0)], "wood_deck", BOTH, ALWAYS, ("ship", 1))
w.face([S0 + [-5.6, -52, 6.8], S0 + [-5.6, 52, 6.8], S0 + [5.6, 52, 6.8], S0 + [5.6, -52, 6.8]], [(0, 0), (0, 832), (75, 832), (75, 0)], "station_roof", BOTH, ALWAYS, ("ship", 2))
box(w, S0 + [0, 4, 13.2], (66, 14.8, 3.2), (0, 1, 0), "wall_white", ("ship", 3), bottom=False)
box(w, S0 + [0, 20, 17.4], (12, 12, 5.2), (0, 1, 0), ("hotel_wall", "wall_white"), ("ship", 3), flags=WINDOWS, bottom=False)
box(w, S0 + [0, -14, 19.0], (6, 5, 9.0), (0, 1, 0), "container_a", ("ship", 3), bottom=False)
for y in np.arange(-48, 49, 16.0):
    w.lamp(S0 + [0, y, 6.4], (255, 230, 190), 0.4, 0, 13.0, 26.0, ("ship", 2))
    for x in (-9.7, 9.7):
        w.lamp(S0 + [x, y, 9.4], (255, 214, 150), 0.7, 0, 20.0, 24.0, ("ship", 1))
w.lamp(S0 + [0, 20, 22.0], (255, 60, 50), 1.0, LAMP_BLINKS, 10.0, 4.0, ("ship", 3))
for y, name in ((30, "estate"), (-34, "van")):
    w.thing("figure", place=(SHIP[0] - 3.2, SHIP[1] + y, 2.0), name=name + ".ship", yaw=-90)
w.thing("figure", place=(SHIP[0] + 3.4, SHIP[1] + 6, 2.0), name="attendant.ship", yaw=180)
w.thing("pick", sea_lane, (deck0 + deck1) / 2 + 20, name="card_coast", p=(4, 1))

# --- the old Corniche round the headland, in the light of the old lamps ---
w.thing("sign", long_ago, 8, p=(5,))
w.thing("pick", long_ago, long_ago.length / 2, name="valve_old", p=(2, 1))

# --- trees ---
def quiet(x, y, z):
    """Trees stand above the spray, and not on the faces of the rock."""
    # Leave the narrow crest above the north cutting clear at both detail levels.
    if -260 < x < -90 and 3170 < y < 3370:
        return False
    h = [land.ground.at(x+dx, y+dy) for dx,dy in ((-4,0),(4,0),(0,-4),(0,4),(0,0))]
    return None not in h and h[4] > 4 and np.hypot(h[1] - h[0], h[3] - h[2]) < 8 * 0.62


scatter(w, land, "cypress", (3, 11), quiet, 4, 36, 11)
scatter(w, land, "pine", (6, 7), quiet, 4, 46, 12)
scatter(w, land, "agave", (2, 1.5), quiet, 5, 14, 13)

# --- what happens where ---
w.thing("start", lane, 9, name="yard", p=(0,))
w.thing("start", corniche, corniche.length - 90, name="from_city", yaw=180, p=(1,))
w.thing("start", lane, 560, name="home", yaw=180, p=(9,))
w.thing("exit", corniche, corniche.length - 20, name="to_city", p=(1, 1))
# Whoever comes back from the sea has the gap behind him: on that side no ramp leads up to it.
w.thing("start", cause, 312, name="from_tide", yaw=180, p=(2,))
w.thing("exit", cause, cause.length - 12, name="to_tide", p=(5, 1))
w.thing("area", corniche, v0 - 238, name="train_comes", p=(300, 3000))
for r, s, name in ((corniche, 430, "coast_lamps"), (corniche, g1 + 70, "coast_jump"), (corniche, v0 - 120, "coast_train"), (old, o0 - 30, "coast_village"), (ridge, 2620, "coast_ridge")):
    w.thing("area", r, s, name="near_" + name, target="say_" + name, p=(600, 1500))
w.thing("area", corniche, 5560, name="near_tunnel", target="say_coast_tunnel", p=(2600, 620))
w.thing("traffic", corniche, 400, p=(0, 0, 0, 0, 0, 6))
# On the scaffold beside the mended bridge: the car in the air before the sun and the sea.
SCAFFOLD = 12.6
box(w, corniche.place(g0 + 15, SCAFFOLD, -.25), (3.4, 2.8, .3), corniche.line.at(g0 + 15)[1], "wood_deck", ("scaffold", 0))
for ds in (-1.5, 1.5):
    for dx in (-1.2, 1.2):
        q = corniche.place(g0 + 15 + ds, SCAFFOLD + dx, -.2)
        z = float(land.height(q[0], q[1]))
        box(w, (q[0], q[1], (q[2] + z) / 2 + .5), (.16, .16, q[2] - z + 1.4), corniche.line.at(g0 + 15)[1], "wood_deck", ("scaffold", 0))
w.thing("photo", corniche, g0 + 15, x=SCAFFOLD, h=-.1, name="photo_coast", p=(0, 1, 0, 2000))
w.thing("title", corniche, 260, p=(0,))
w.thing("figure", corniche, 372, x=9.4, h=-.3, name="moped.coast", yaw=160, p=(0, 0, 2))
w.thing("area", lane, 60, name="gate_out", target="say_yard", p=(600, 1000, 1))
round_ = near(corniche, 3730)
w.thing("rival", corniche, round_ + 330, x=3.6, name="odette", p=(1, 0))
w.thing("area", corniche, round_ + 110, name="odette_seen", target="say_odette", p=(800, 1000, 1))
for i, (r, s) in enumerate(((corniche, round_ + 300), (port, 200), (quay, 60), (quay, 260), (quay, 740))):
    w.thing("follow", r, s, p=(i + 1,))
w.thing("pick", old, (o0 + o1) / 2, name="tape_coast", p=(0, 1))
w.thing("pick", quay, 800, name="tape_port", p=(0, 3))
w.thing("pick", cinema, 120, name="paint", p=(3, 1))

from kit.stretch import stretch
stretch(w, 1, (corniche, 350, 5090))
stretch(w, 2, (ridge, 155, 4335))
w.write("build/coast.raw")
