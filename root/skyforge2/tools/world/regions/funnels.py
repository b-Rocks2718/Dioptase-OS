"""THE FUNNELS. Dry pale dunes with a dozen perfect pits in them, warm air over the pits, houses in the walls of the dead
ones. The river from the north falls into the largest and is gone: at its bottom lives the Mouth.
"""
from stamps import *

BOUNDS = (4220, 5880, 7020, 7340)
FEATHER = 100
MOUTH_AT = (5300, 6500)


def pit(w):
    """The Mouth's own funnel: 230 m from rim to rim either way, its sides as steep as sand can stand. The river comes in from the
    north over the rim in a long slope; the two ways out begin twenty metres over the bottom."""
    x, y = MOUTH_AT
    p = w.around(x, y, 330)
    r = p.distance(x, y)*(1+.05*noise(p, 210, 501))
    cone_ = 350+np.maximum(0, r-10)*.34
    rim = 402+5*noise(p, 90, 502)
    inside = np.minimum(cone_, rim)
    m = smooth(262, 206, r)
    # Leave the three valleys open: the river's bed in the north, both saddles in the south.
    p.height[:] = np.where(p.height < inside, mix(p.height, inside, smooth(190, 120, r)), mix(p.height, inside, m))
    # Rings: the sand has run down in steps, one sees that it moves.
    p.height += .7*np.sin(r/5.2+.6*noise(p, 60, 503))*smooth(12, 40, r)*smooth(200, 150, r)
    p.paint(r < 200, SAND)
    p.paint(r < 13, DAMP)
    # Where the river falls in.
    channel(w, [(5390, 6780), (5330, 6680), (5312, 6600), (5303, 6530)], 381, 352, 26, 34, cut_only=True)
    # The river's old ways out, twenty metres over the bottom; it has not used them for long.
    channel(w, [(5262, 6446), (5216, 6393), (5190, 6360), (5120, 6290)], 372, 361, 34, 40, cut_only=True)
    channel(w, [(5352, 6446), (5401, 6412), (5460, 6360), (5500, 6290)], 374, 364, 30, 40, cut_only=True)


def bed(w):
    """The river's old way down from the lake in the north, dark and dry, and what shuts it: a saddle of loose sand."""
    line = [(5560, 7250), (5430, 7070), (5460, 6880), (5330, 6680), (5305, 6600)]
    p, d, t = pathfield(w, line, 34)
    p.paint(d < 13+4*noise(p, 40, 504), MUD)
    stones(w, 5450, 6960, 70, 12, 505, 8, PEBBLES, avoid=line)


def pits(w):
    """The other pits, each with something: two dead ones with houses in their walls, one deep, one with a pool of warm air."""
    for i, (x, y, r, d) in enumerate([(4640, 6640, 96, 44), (6640, 6900, 118, 52), (6700, 6420, 84, 36), (4380, 6960, 90, 40), (5010, 7120, 74, 34)]):
        funnel(w, x, y, r, d)
        stones(w, x, y, r, 8, 510+i, 7, PEBBLES)
    for x, y, r, top in [(5900, 6650, 225, 520), (6360, 6210, 194, 460), (4540, 6270, 164, 420), (4780, 6850, 129, 340), (6640, 6900, 118, 330), (4640, 6640, 96, 280)]:
        # Hot from late in the morning till the afternoon: the wider the pit, the higher it carries.
        w.thing(THING_COLUMN, x, y, 60+r//3, r*2//3, top, 0x1E)


def rim_town(w):
    """The people of the Funnels live where the shade is: in rings along the wall of a dead pit, a lamp to each door, lines of
    washing from side to side, and a mill on the edge that has never had enough wind."""
    x, y, r = 5900, 6650, 225
    rng = np.random.default_rng(520)
    p = w.around(x, y, r+60)
    d = p.distance(x, y)
    for ring_r in (168, 122, 78):
        m = smooth(16, 9, np.abs(d-ring_r))
        p.height[:] = mix(p.height, w.z(x+ring_r, y), m*.92)
        p.paint(np.abs(d-ring_r) < 9, ROAD)
        n = ring_r//13
        for i in range(n):
            if i % 5 == 4:
                continue
            a = i*360/n+rng.uniform(-6, 6)
            hx, hy = x+math.cos(math.radians(a))*(ring_r+1), y+math.sin(math.radians(a))*(ring_r+1)
            put(w, house(5+int(rng.integers(0, 3)), int(rng.integers(0, 3))), round(hx), round(hy), round((a+90)/90) % 4)
            if i % 3 == 0:
                w.thing(THING_LAMP, round(hx), round(hy), 0x5AF, 260, z=7)
    put(w, well(), x, y)
    w.thing(THING_VILLAGE, x, y, 5, 210, -1, name='THE FUNNELS')
    w.thing(THING_FLAG, 6120, 6782, 13, 5, name='THE FUNNELS', yaw=200)
    # What they know: what lives in the great pit. On the slope one crosses on the way there.
    f = w.around(5640, 6640, 100)
    f.paint(f.distance(5640, 6640) < 86+6*noise(f, 40, 521), DAMP)


def build(w):
    """Pits first, then the river's way through them, then people."""
    pits(w)
    rim_town(w)
    pit(w)
    bed(w)
    w.thing(THING_GIANT, *MOUTH_AT, 0)
    w.thing(THING_FLAG, 5085, 6905, 20, 5, name='', yaw=-60)
    # The same with wings, in shallow relief, on the high back of a dune: only a low sun shows it.
    q = w.around(4470, 7180, 130)
