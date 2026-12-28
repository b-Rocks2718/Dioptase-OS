"""MORNING DOWNS. One begins on a hill and sees a lake on another one, and under its rim, along a dry bed, a village
with its boats on the sand. The bed is only shut in two places: a slide at the rim, and one below the village.
"""
from stamps import *

BOUNDS = (560, 2900, 3100, 4960)
FEATHER = 90

BED = [(1812, 4062, 371), (1905, 4036, 365), (2020, 3985, 353), (2160, 3992, 344), (2300, 4012, 334), (2360, 4006, 329)]
POND = (2402, 4000)


def old_bed(w):
    """The dark dry line that leads the eye from the lake to the boats. It once carried water, one sees that."""
    for (x, y, z), (xx, yy, zz) in zip(BED, BED[1:]):
        channel(w, [(x, y), (xx, yy)], z, zz, 20, 22, cut_only=True)
    # An old bank on the south side, where the valley has a second way out.
    dam(w, [(1950, 3958), (2030, 3930), (2110, 3938), (2210, 3950)], 366, 64, .3, SAND)
    dam(w, [(2110, 3938), (2210, 3950)], 360, 64, .3, SAND)
    p, d, t = pathfield(w, [(x, y) for x, y, z in BED], 30)
    p.paint(d < 12 + 3*noise(p, 40, 311), MUD)
    stones(w, 2100, 3992, 60, 9, 312, 7, PEBBLES, avoid=[p[:2] for p in BED])


def rim(w):
    """What shuts the lake: a slide of pale loose sand, not long ago, seven metres higher than the water."""
    p = w.around(1802, 4062, 90)
    u, v = local(p, 1802, 4062, 0)
    slide_ = np.maximum(0, 1-(u/34)**2)*smooth(78, 40, np.abs(v))
    p.height[:] = np.maximum(p.height, mix(p.height, 380.5+2*noise(p, 30, 313), slide_))
    p.paint(slide_ > .25, SAND)


def pond(w):
    """The village's own water, gone. Its boats lie on the bed; the lower end is shut by a second slide."""
    x, y = POND
    p = w.around(x, y, 210)
    d = p.distance(x, y)
    p.height[:] = np.minimum(p.height, mix(p.height, 324.5+(d/64)**2*3, smooth(112, 64, d)))
    p.paint((d < 74+5*noise(p, 50, 314)), MUD)
    # No deep hole between it and the slide: that would drink for minutes.
    q = w.window(2430, 3900, 2560, 4040)
    q.height[:] = np.maximum(q.height, 323.5)
    # Terraces on both sides, above whatever the water may do.
    for ty, h in ((4134, 349), (4186, 357), (3868, 350), (3816, 360)):
        q = w.window(2270, ty-30, 2530, ty+30)
        m = smooth(134, 104, np.abs(q.x-2400))*smooth(29, 21, np.abs(q.y-ty))
        q.height[:] = mix(q.height, h, m)
        q.paint(m > .8, ROAD)
    # The slide at the lower end: across the whole valley, ten metres over the pond when that is full.
    q = w.window(2470, 3780, 2640, 4120)
    m = smooth(38, 12, np.abs(q.x-2560-.2*(q.y-3930)))
    q.height[:] = np.maximum(q.height, mix(q.height, 336.5+2*noise(q, 44, 315), m))
    q.paint(m > .3, SAND)


def first_light(w):
    """Whitewashed cubes on four terraces, a mill on the shoulder, the flag where one comes from."""
    rng = np.random.default_rng(316)
    for ty, turn in ((4138, 2), (4190, 2), (3864, 0), (3812, 0)):
        for i in range(5):
            x = 2316+i*42+int(rng.integers(-5, 6))
            put(w, house(int(rng.integers(0, 3)), int(rng.integers(0, 3))), x, ty, turn)
            if i % 2 == 0:
                w.thing(THING_LAMP, x, ty+(-14 if turn == 2 else 14), 0x6BF, 240, z=6)
    x, y = 2196, 4164
    plateau(w, x, y, 20, w.z(x, y), 14)
    w.thing(THING_VILLAGE, *POND, 0, 150, -1, name='FIRST LIGHT')
    w.thing(THING_FLAG, 2262, 3862, 2, 0, name='FIRST LIGHT', yaw=20)
    # What they want, laid on the open slope south of them where one comes over the hill.
    f = w.around(2378, 3690, 110)
    f.paint(f.distance(2378, 3690) < 92+6*noise(f, 40, 317), DAMP)
    # And where it is to go on to, when they have their water.
    f = w.around(2760, 4020, 130)
    f.height[:] = mix(f.height, f.height*.4+.6*300, .0)


def build(w):
    """Lake, bed, village; then what lies about for whoever looks round."""
    old_bed(w)
    rim(w)
    pond(w)
    first_light(w)
    hollow(w, 1500, 3310, 60, 14)
    stones(w, 1500, 3310, 40, 9, 318, 9, PEBBLES)
    # Two pictures: one beside what it shows, on a slope one sees only from the west; one as shallow relief.
    f = w.around(1420, 3700, 90)
    # Warm air over the dark stones at noon, and a first gentle column beside the hill where one begins.
    w.thing(THING_COLUMN, 1180, 3540, 60, 70, 260, 0x3F)
    # Race 0: round from First Light over the northern crest, low across Lake W1, down the south hollow, and back.
    race_gates = [
        (2360, 4010, 16, 135),
        (2160, 4210, 18, 148),
        (1890, 4240, 16, 205),
        (1700, 4110, 10, 225),
        (1625, 3995,  4, 240),
        (1760, 3780, 14, 335),
        (2140, 3810, 16,  32),
        (2390, 3970, 14,  40),
    ]
