"""FIREDAMP's workshop. Colours written in hex describe pigments in white light.
Only a Panorama contains baked illumination. All casts carry a separate relief
and, for things in the foreground, the material of each stroke.
"""
from math import cos, sin, pi, tau
from pathlib import Path

import pack                     # Set the worker limit before importing numpy.
import numpy as np
from PIL import Image, ImageDraw

# A small common box of pigments. The low end stops at pack.DARKEST.
INK, SOOT, SLATE, IRON, SILVER = '404049', '504c50', '64616a', '83828a', 'b9bbba'
EARTH, BARK, OAK, PINE, CLOTH = '5b4841', '795342', 'a8754c', 'd79b5f', 'ddc192'
RUST, TIN, BRASS, HONEY, GOLD, BONE = '814b40', '9b7753', 'c08a46', 'efa844', 'ffcf77', 'ffe3b0'
STONE, ASH, CHALK = '746760', '978574', 'b6a48f'


def rgb(c):
    """Convert a pigment swatch to linear reflectance."""
    return pack.linear(list(bytes.fromhex(c)))


def clip(t):
    """Saturate a field before using it as coverage."""
    return np.clip(t, 0, 1)


def blend(a, b, t):
    """Interpolate two pigments or full-colour fields without changing the light."""
    a = rgb(a) if isinstance(a, str) else a
    b = rgb(b) if isinstance(b, str) else b
    return a + (b - a) * np.asarray(t)[..., None]


def tint(c, f):
    """Apply a scalar field, keeping very dark pigment channels in gamut."""
    return np.clip(c * np.asarray(f)[..., None], pack.DARKEST, 1)


Y, X = np.mgrid[:256, :256]


def noise(seed, nx, ny=None, octaves=3, x=X, y=Y, size=(256, 256)):
    """Periodic signed value noise. The lattice wraps even after a domain warp."""
    rng = np.random.default_rng(seed)
    ny = ny or nx
    a = 0
    for i in range(octaves):
        v = rng.uniform(-1, 1, (ny, nx))
        u, w = x * nx / size[0], y * ny / size[1]
        j, k = np.floor(u).astype(int), np.floor(w).astype(int)
        u, w = u-j, w-k
        u, w = u*u*(3-2*u), w*w*(3-2*w)
        lo = v[k % ny, j % nx] * (1-u) + v[k % ny, (j+1) % nx] * u
        hi = v[(k+1) % ny, j % nx] * (1-u) + v[(k+1) % ny, (j+1) % nx] * u
        a = a + (lo * (1-w) + hi * w) * .48**i
        nx, ny = nx*2, ny*2
    return a


def shards(seed, nx, ny, x=X, y=Y, rise=0, run=0):
    """Find the nearest jittered quarry block, offsets from its heart and
    clearance to its clefts. Neighbours across either seam share the same ID.
    """
    rng = np.random.default_rng(seed)
    px, py, value = rng.uniform(.09, .91, (3, ny, nx))
    u, v = x * (nx/256), y * (ny/256)
    j, k = np.floor(u).astype(int), np.floor(v).astype(int)
    first, second, who, dx, dy = 10., 10., 0., 0., 0.
    for a in (-1, 0, 1):
        for b in (-1, 0, 1):
            # A pitched bed crossing the tile emerges the requested number
            # of rows higher. Undo that shift when looking up the seed.
            ij = ((k+b - rise*((j+a)//nx)) % ny, (j+a - run*((k+b)//ny)) % nx)
            sx, sy = u-(j+a)-px[ij], v-(k+b)-py[ij]
            d = sx*sx + sy*sy
            win = d < first
            second = np.where(win, first, np.minimum(second, d))
            first = np.minimum(first, d)
            who = np.where(win, value[ij], who)
            dx, dy = np.where(win, sx, dx), np.where(win, sy, dy)
    return who, dx, dy, (np.sqrt(second)-np.sqrt(first)) * (128 / np.sqrt(nx*ny))


def flow(seed, low, high, beds=5, dip=1, *, cross=False, depth=1., wet=.25, coal=False):
    """Long uninterrupted layers behind the playfield. Integer dip and bed
    counts wind all the way round the tile, even where a fold crosses a corner.
    """
    u, v = (Y, X) if cross else (X, Y)
    swell = noise(seed, 3, 3, x=u, y=v)
    silt = noise(seed+1, 4, 16, x=u, y=v)
    courses = (v*beds+u*dip)/256 + depth*(.29*swell+.067*silt)
    shoulder = np.sin(tau*courses)
    crease = np.abs(np.sin(pi*courses))
    plane = np.sin(tau*(swell*.23+silt*.04))
    lip = clip(1-crease*6)*clip(.72+.42*plane)
    wash = noise(seed+2, 30, 3)
    streak = clip((wash-.32)*1.35)*wet
    face = clip(.46+.145*shoulder+.15*plane+.075*silt+.28*streak-.25*lip)
    c = blend(low, high, face)
    h = 2.8*shoulder + 1.35*silt - 1.5*lip + .64*streak
    if coal:
        # Sporadic pick scallops interrupt a narrow slick of carbon.
        pick = noise(seed+3, 7, 32, 2, x=u, y=v)
        scar = clip((pick-.57)*1.9)
        line = np.abs(np.sin(pi*(courses+.072*pick)))
        vein = clip((.137-line)*12) * clip(.32+1.3*swell)
        c = blend(c, INK, vein*.88)
        c = blend(c, high, .14*scar)
        h -= .92*scar+1.4*vein
    return c, h, .36



def bedrock(seed, low, high, nx, ny, *, wall=False, hard=False, warp=1., pitch=0):
    """Cut tilted beds, with a broad fractured face, broken arrises and a finer
    grain. The cross cuts on undiggable stone polish to a pale mineral vein.
    """
    fold = noise(seed, 4, 6)
    chips = noise(seed+1, 26, 28)
    u = X + warp * (6*noise(seed+2, 5, 5) + 1.5*chips)
    v = Y + X*pitch/ny + warp * (5*fold + 1.3*chips)
    t, dx, dy, edge = shards(seed+3, nx, ny, u, v, rise=pitch)
    grain = noise(seed+4, 14, 36, x=u, y=v, size=(256, 256)) if not pitch else noise(seed+4, 14, 36)
    bevel = clip(edge / (4.5 if wall else 2.3))
    # One large plane, with a flake knocked off one end.
    flake = clip((np.abs(dx + dy*.62) - .42 + .07*grain) * 6)
    tone = clip(.10 + .75*t + .11*fold + .065*grain - .18*flake)
    colour = blend(low, high, tone)
    h = 1.7*t + dx*(t-.6)*3 - dy*1.3 + 2.9*np.sqrt(bevel) - .82*flake + .56*grain + .25*chips
    seam = clip(edge * .95 + .06*chips)
    colour = tint(colour, (.73 if wall else .50) + (.27 if wall else .50)*seam)
    if not wall:
        # Most of the mass is held in plates a quarter to a fifth of a tile
        # across. Crush the stone in the intervening faults at two finer scales.
        large, a, b, gap = shards(seed+8, 5, 6, u, Y + warp*(4*fold + chips))
        ridge = 3.6+2.1*noise(seed+9, 6)
        intact = clip((gap-ridge)*.85 + .32*chips)
        plate = blend(low, high, clip(.08+.82*large+.12*fold+.06*grain-.09*flake))
        face = 2.5*large + 1.9*a - 2.8*b + .57*grain + .32*chips
        rubble, rx, ry, cracks = shards(seed+10, 31, 38, u+chips, Y+chips)
        debris = clip((1.8-gap)*1.6)*clip(.48+noise(seed+11, 8))
        grit = blend(low, high, clip(.1+.7*rubble+.12*rx-.17*ry))
        colour = blend(colour, tint(grit, .56+.44*clip(cracks)), debris)
        h += debris*(rubble+clip(cracks)*1.7-2.8)
        colour = blend(colour, plate, intact)
        h = h*(1-intact) + (face+4.3)*intact
    if hard:
        # A pair of closely spaced faults, only one of which carries quartz.
        vein = np.abs(np.sin((Y*4 + X*2 + 9*fold + 1.4*chips)*pi/256))
        vein = clip((.092-vein)*22) * clip(.76+.56*noise(seed+5, 6))
        colour = blend(colour, SILVER, .68*vein)
        h += .66*vein
    return colour, h, .31 if wall else .56


def scree(seed, low, high, stones):
    """Crumbly clay banks with occasional pebbles breaking the surface."""
    grit = noise(seed, 46, 52)
    clump = noise(seed+1, 12, 18)
    t, dx, dy, edge = shards(seed+2, 26, 38, X+grit, Y+grit*.8)
    pebble = clip((.42 - np.hypot(dx, dy) - .24*t)*11)*clip(edge*2)*clip(3*clump+.8)
    c = blend(low, high, clip(.45 + clump*.29 + grit*.19))
    return blend(c, stones, pebble*(.36+.5*t)), 1.25*clump + .8*grit + 1.9*pebble, .54


def courses(seed, low, high, *, wall=False, glazed=False):
    """Hand-laid bonds, chipped at the joints. Glazed courses have inset lozenges."""
    rows = 28 if glazed else 32
    rng = np.random.default_rng(seed)
    rough = noise(seed, 33, 40)
    bloom = noise(seed+1, 7, 11)
    joints = noise(seed+2, 11, 21)
    v = (Y + .5 + .44*joints + .21*rough)*rows/256
    row = np.floor(v).astype(int) % rows
    count = rng.integers(12, 18, size=rows)[row]
    u = (X + .34*rough + .44*joints) * count/256 + rng.random(rows)[row]
    tile = rng.random((rows, 18))[row, np.floor(u).astype(int) % count]
    dx, dy = np.abs(u % 1 - .5), np.abs(v % 1 - .5)
    d = np.minimum((.5-dx)*256/count, (.5-dy)*256/rows) - .18*rough
    dark = clip((d-.32) * 1.42)
    bevel = clip((d-.35) / 1.55)
    c = blend(low, high, clip(tile*.77+.12+bloom*.17+rough*.045))
    c = tint(c, (.69+.31*dark) if wall else (.46+.54*dark))
    h = 2.5*bevel + .65*tile + .33*joints + .27*rough
    if glazed:
        band = ((row % 7 == 2) | (tile > .85)) & (d > .6)
        inset = clip(1.18 - np.abs(dx+dy-.37)*10) * band
        c = blend(c, high, inset*.78)
        h += .8*inset
    return c, h, .30 if wall else .58


def planks(seed, low, high, *, wall=False, upright=False, rails=False):
    """Grain flows around a dark knot in each cut. Pegs pin the planks at joints."""
    x, y = (Y, X) if upright else (X, Y)
    rng = np.random.default_rng(seed)
    n = 16 if wall or rails else 24
    v = (y+.5) * n/256
    row = v.astype(int)
    knot = rng.random(n)[row] * 256
    dx = (x-knot+128) % 256 - 128
    dy = v % 1 - .5
    r = np.hypot(dx/12, dy*4)
    burl = np.exp(-r*r)
    weave = noise(seed, 4, 32, x=x, y=y)
    grain = np.sin((v + .055*weave + .19*burl*np.sign(dy))*tau*3)
    grain = clip((grain-.43)*2.3) + burl
    cut = np.minimum(v%1, 1-v%1)*256/n
    seam = clip((cut-.25)/1.1)
    board = rng.random(n)[row]
    c = blend(low, high, clip(.18+.7*board+.11*weave-.28*grain))
    c = tint(c, .57+.43*seam)
    h = 2.2*seam + .55*board - .55*grain + .43*weave
    if rails or wall:
        cross = np.abs((x+32) % 64-32)
        nail = (cross-3)**2 + (dy*16)**2 < 2.1
        strap = cross <= (5 if rails else 6)
        c = blend(c, IRON if rails else low, strap)
        c = blend(c, SILVER if rails else high, nail | (cross == 5))
        h = np.where(strap, 3 + np.minimum(2, 6-cross)+nail, h)
        if rails:
            face = np.abs(y%32-15.5)
            c = blend(c, IRON, face < 4)
            c = blend(c, SILVER, face < 2)
            h = np.where(face < 4, 6+np.minimum(4-face, 2), h)
    return c, h, .32 if wall else .56


def plating(seed, low, high, rim, *, wall=False):
    """Rolled iron sheets with lapped edges, bolt heads and vertical wash marks."""
    t = noise(seed, 22, 3)
    dx = (X+(Y//32%2)*32) % 64
    dy = Y % 32
    x, y = np.minimum(dx, 63-dx), np.minimum(dy, 31-dy)
    edge = np.minimum(x, y)
    joint = (edge <= 6) & (edge > 0)
    stud = np.minimum(np.hypot(x-3, y-3), np.hypot(np.abs(dx-32), y-3))
    c = blend(low, high, clip(.43+.11*t+.15*noise(seed+6, 4, 5)+.31*joint))
    c = blend(c, rim, clip(1.75-stud)*.97)
    c = tint(c, .63+.37*((edge != 0) & (edge != 7)))
    h = .28*t + 1.5*joint + 1.7*clip(edge/2) + 2*clip(2.3-stud) - .7*(edge == 7)
    return c, h, .34 if wall else .64


def mineral(seed, low, high, glint, *, glass=False):
    """Small cleavage planes. A few facets catch a seam of mica or a glass rind."""
    n = 14 if glass else 29
    x = X + Y*(6/n) + noise(seed, 13)*1.4
    t, dx, dy, edge = shards(seed+1, n, 12 if glass else 36, x, Y+noise(seed+2, 17), run=6)
    plane = np.maximum(np.abs(dx+dy*.5), np.abs(dy-dx*.4))
    tinting = clip(.74*t + .2*(dx > dy*.45) - .24*plane)
    c = blend(low, high, tinting)
    glints = (edge < .72) & (dy < -.12) & (t > (.47 if glass else .7))
    c = blend(c, glint, glints*(.42+.4*t))
    return c, 2.3*clip(edge*.83) + 2*t - plane*2, .66


def fleece(seed, low, high, tip):
    """Cushions of growth, stippled with tiny rounded fruiting bodies."""
    bank = noise(seed, 13, 22)
    fleck = noise(seed+1, 55, 46, 2)
    t, dx, dy, edge = shards(seed+2, 41, 36, X+fleck, Y+fleck)
    bud = clip(1.7 - np.hypot(dx, dy)*4.6) * clip(bank+.7)
    c = blend(low, high, clip(.45+.26*bank+.21*fleck+.24*t))
    return blend(c, tip, bud*.76), 1.3*bank + .72*fleck + .9*clip(edge) + 1.7*bud, .57


# Cut with a square punch, with the middle bar shortened on the bowl side.
# Each digit is one row, high bit on the left. A narrow I lets the old brass
# plates fit between bolts without shrinking the lettering.
TYPE = dict(zip("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789- /", """
699f99 e9e99e 788887 e9999e f8e88f f8e888 788b97 99f999 e4444e 711196
9aca99 88888f 9ff999 9ddb99 699996 e99e88 6999b7 e99ea9 78611e f44444
999996 999966 999ff9 996699 996444 f1248f 69bd96 4c444e 69168f e1611e
299f11 f8e11e 688e96 f11244 696996 699717 000f00 000000 112488
""".split(), strict=True))


# Give the double stems a full five columns. At four pixels a W fills
# in across the middle and is indistinguishable from an H at game scale.
TYPE['W'] = [17, 17, 21, 21, 21, 10]
TYPE['M'] = [17, 27, 21, 17, 17, 17]


def advance(char):
    """Allow one pixel between punch impressions."""
    return 6 if char in 'WM' else 4 if char in 'I1 ' else 5


def width(text):
    """Measure a run of the punched capitals, excluding the last letter space."""
    return sum(advance(c) for c in text)-1


def curve(points, steps=30):
    """Flatten a quadratic or cubic into integer pixel centres."""
    a = np.array(points, float)[None, ...]
    t = np.linspace(0, 1, steps+1)[:, None, None]
    while a.shape[1] > 1:
        a = (1-t)*a[:, :-1] + t*a[:, 1:]
    return [tuple(x) for x in np.rint(a[:, 0]).astype(int)]


class Relief:
    """One carved layer. A draw operation replaces pigment, depth and material
    together. Integer pigments are explicit palette indices for moving matter
    or luminous strokes. A cut behind opens the vista, one in front clears air.
    """

    def __init__(self, w, h, mat='rock'):
        """Leave unpainted pixels untouched when the stamp is fitted."""
        self.w, self.h, self.mat = w, h, mat
        self.ids = Image.new('I', (w, h))
        self.d = ImageDraw.Draw(self.ids)
        self.paints = {(INK, 0, -1, 0): 0}

    def ink(self, c, z, mat):
        """Intern distinct combinations, keeping cuts separate from blank pixels."""
        if c is None:
            key = (INK, 0, 0, 0)
        else:
            key = (c if isinstance(c, str) else INK, z, pack.MATERIALS[mat or self.mat],
                   0 if isinstance(c, str) else c)
        return self.paints.setdefault(key, len(self.paints))

    def box(self, xy, c, z=2, mat=None):
        """Fill an inclusive rectangular cut."""
        self.d.rectangle(xy, self.ink(c, z, mat))

    def oval(self, xy, c, z=2, mat=None):
        """Fit an ellipse inside the given bounds."""
        self.d.ellipse(xy, self.ink(c, z, mat))

    def disc(self, x, y, r, c, z=2, mat=None):
        """Seat a round insert around a centre pixel."""
        if r == 0:
            # Pillow can omit a degenerate ellipse, losing single grains.
            self.d.point((x, y), self.ink(c, z, mat))
        else:
            self.oval((x-r, y-r, x+r, y+r), c, z, mat)

    def poly(self, pts, c, z=2, mat=None):
        """Cut a closed silhouette."""
        self.d.polygon(pts, self.ink(c, z, mat))

    def line(self, pts, c, z=2, w=1, mat=None):
        """Lay a continuous stroke along a polyline."""
        self.d.line(pts, self.ink(c, z, mat), w, joint='curve')

    def arc(self, xy, a, b, c, z=2, w=1, mat=None):
        """Scribe a clockwise arc in degrees."""
        self.d.arc(xy, a, b, self.ink(c, z, mat), w)

    def boss(self, x, y, r=1, c=GOLD, z=5, mat=None):
        """Cap a dark rivet socket."""
        self.disc(x, y, r+1, INK, z-1, mat)
        self.disc(x, y, r, c, z, mat)

    def text(self, x, y, s, c, z=3, mat=None):
        """Stamp out the brass plate alphabet, without anti-aliasing."""
        for char in s:
            bits = max(4, advance(char)-1)
            for j, digit in enumerate(TYPE[char]):
                row = int(digit, 16) if isinstance(digit, str) else digit
                for i in range(bits):
                    if row & (1 << (bits-1-i)):
                        self.d.point((x+i, y+j), self.ink(c, z, mat))
            x += advance(char)

    def cast(self):
        """Soften steps in the relief, keeping fine chisel lines and pigment crisp.
        The repeat along a column passes through the same operation at both ends.
        """
        colours, z, mat, glow = zip(*self.paints)
        a = np.asarray(self.ids)
        c = np.array([rgb(i) for i in colours])[a]
        h = np.array(z, float)[a]
        h = .64*h + .09*sum(np.roll(h, d, axis) for axis in (0, 1) for d in (-1, 1))
        return c, h, np.array(mat)[a], np.array(glow)[a]


def stamp(p, name, back=None, front=None):
    """Keep foreground collision and painted wall independent, even at cutouts."""
    args = {}
    if back:
        c, z, m, g = back.cast()
        args.update(wall=c, wall_height=z, wall_mask=m > 0, holes=m == 0, wall_glows=g)
    if front:
        if back and (back.w, back.h) != (front.w, front.h):
            raise ValueError(f'{name} needs matching cell and wall dimensions')
        c, z, m, g = front.cast()
        args.update(albedo=c, height=z, material=m, glows=g)
    p.stamp(name, **args)


def save(p, number):
    """Check the shared kit contract before replacing the game's data."""
    names = [s[0] for s in p.stamps]
    required = 'hearth lamp gate tube tablet cache altar arch window slit breach'.split()
    for family in ('pillar', 'post'):
        required.extend(f'{family}-{part}' for part in ('top', 'mid', 'foot'))
    for family, n in [('clutter', 8), ('hang', 4), ('decor', 12), ('feature', 3)]:
        required.extend(f'{family}-{chr(97+i)}' for i in range(n))
    if len(set(names)) != len(names) or not set(required) <= set(names):
        raise ValueError(f'Check duplicate stamp names and missing stamps {set(required)-set(names)}')
    if len(p.textures) != len(pack.TEXTURES) or p.vista is None:
        raise ValueError(f'Stratum {number} needs all sixteen textures and a vista')
    target = Path(__file__).resolve().parents[1] / 'data' / f'{number}.look'
    print(target, p.write(target), 'bytes,', len(names), 'stamps')


class Panorama:
    """Distant scenery in display colours. Work across the horizontal join,
    wrapping both silhouettes and their penumbrae, then undo the game's curve.
    """

    def __init__(self, sky):
        """Keep the sky in floating point through all the layers of haze."""
        self.sky = np.array(sky, float)
        self.y, self.x = np.mgrid[:384, :512]
        self.mask = Image.new('L', (512, 384))
        self.d = ImageDraw.Draw(self.mask)

    def draw(self, fn, pts, *args):
        """Duplicate strokes only where the picture wraps."""
        lo, hi = min(x for x, y in pts), max(x for x, y in pts)
        for k in range(-((hi+8)//512), 1-(lo-8)//512):
            fn([(x+512*k, y) for x, y in pts], 255, *args)

    def line(self, pts, w=1):
        """Trace a rope, beam or tendril."""
        self.draw(self.d.line, pts, w)

    def poly(self, pts):
        """Fill a silhouette on this plane of depth."""
        self.draw(self.d.polygon, pts)

    def box(self, x0, y0, x1, y1):
        """Stand a rectangular structural member."""
        self.draw(self.d.rectangle, [(x0, y0), (x1, y1)])

    def oval(self, x0, y0, x1, y1):
        """Fill an oval spot."""
        self.draw(self.d.ellipse, [(x0, y0), (x1, y1)])

    def ring(self, x, y, r, w=1):
        """Leave the centre open between wheel spokes."""
        for d in (-512, 0, 512):
            self.d.ellipse((x+d-r, y-r, x+d+r, y+r), outline=255, width=w)

    def wash(self, colour, opacity=1):
        """Veil the silhouette in atmosphere, then clear the plane."""
        t = np.asarray(self.mask, float) / 255 * opacity
        self.sky += (np.asarray(colour)-self.sky)*t[..., None]
        self.mask.paste(0, (0, 0, 512, 384))

    def haze(self, x, y, w, h):
        """Elliptical falloff with no discontinuity at the horizontal join."""
        return np.exp(-(((self.x-x+256)%512-256)/w)**2 - ((self.y-y)/h)**2)

    def spark(self, x, y, colour, r=5, core=1):
        """Paint a tiny pool of light over both sides of the join."""
        a = np.arange(-3*r, 3*r+1)
        xx, yy = x+a, y+a
        yy = yy[(yy >= 0) & (yy < 384)]
        d = np.hypot(xx[None, :]-x, yy[:, None]-y)
        light = .5*np.exp(-d*2/r)+.88*np.exp(-d*d/(core*core))
        self.sky[yy[:, None], xx[None, :] % 512] += light[..., None]*colour

    def finish(self, p):
        """Bake the panorama for its own stratum's exposure and white point."""
        return clip(-np.log1p(-np.minimum(clip(self.sky/255), .997)**2) /
                    (p.exposure*np.asarray(p.grade)))


def rim(a, box, c, z, w=1, mat=None):
    """Bind the edges of a plate with a continuous strip."""
    a.d.rectangle(box, outline=a.ink(c, z, mat), width=w)


def spoke(x, y, angle, radius):
    """Round a point on a pitch circle once so adjacent parts meet."""
    return (round(x+cos(angle)*radius), round(y+sin(angle)*radius))


def sheave(a, x, y, r, teeth=0, metal=IRON, trim=BRASS, z=3):
    """Cast an open six-spoked wheel with an optional toothed rim."""
    if teeth:
        for i in range(teeth):
            a.line([spoke(x, y, tau*i/teeth, r-1), spoke(x, y, tau*i/teeth, r+2)],
                   metal, z, max(2, round(2.8*r/teeth)))
    for i in range(6):
        angle = i*pi/3+pi/6
        a.line([(x, y), spoke(x, y, angle, r-1)], INK, z-1, max(3, r//6))
        a.line([(x, y), spoke(x, y, angle, r-1)], metal, z, max(1, r//6-2))
    for dr, col, w in [(1, INK, 5), (0, metal, 3), (-1, trim, 1)]:
        j = r+dr
        a.arc((x-j, y-j, x+j, y+j), 0, 360, col, z+1, w)
    a.boss(x, y, max(2, r//4), trim, z+2)
    a.disc(x, y, max(1, r//8), SOOT, z+3)


def pipe(a, pts, r=3, c=BRASS, z=3, mat=None):
    """Rounded run of tubing. The core is proud of the surrounding metal."""
    for off, tone in [(1, INK), (0, c), (-2, GOLD if c == BRASS else SILVER)]:
        w = r+off
        if w < 0:
            continue
        a.line(pts, tone, z-off, w*2+1, mat)
        for x, y in pts:
            a.disc(x, y, w, tone, z-off, mat)


def chain(a, x, start, end, c=IRON, mat=None):
    """Alternate broad and edge-on links at four-pixel intervals."""
    for y in range(start, end, 4):
        r = 2 if (y-start)%8 == 0 else 1
        a.arc((x-r, y, x+r, y+5), 0, 360, INK, 2, 2, mat)
        a.arc((x-r, y, x+r, y+5), 0, 360, c, 3, 1, mat)


def archivolt(a, cx, cy, inner, outer, n, tones, z=3, rise=1.):
    """Lay a fan of wedge-shaped voussoirs. The underside stays open."""
    for i in range(n):
        start, end = pi+pi*i/n, pi+pi*(i+1)/n
        cap = i == n//2
        r = outer + (2 if cap else 0)
        pts = [(round(cx+rad*cos(t)), round(cy+rad*rise*sin(t)))
               for t, rad in [(start, inner), (start, r), ((start+end)/2, r),
                              (end, r), (end, inner), ((start+end)/2, inner)]]
        a.poly(pts, tones[(i*5+i//3) % len(tones)], z+.5*(i%2))
        a.line(pts[:2], EARTH, z-1)
        a.line(pts[1:4], tones[-1], z+.75)


def hearth_base(p, a, top, stone, metal):
    """A pair of reachable coping ledges and a continuous six-pixel hearthstone.
    Erase only the opening so a map builder can safely set the fire in masonry.
    """
    f = Relief(120, 100, 'brick')
    f.box((38, 60, 81, 93), None)
    f.box((0, 94, 119, 99), stone, 3)
    for x in range(0, 120, 15):
        f.box((x+1, 94, x+14, 98), top, 4)
        f.box((x+1, 94, x+14, 94), metal, 5, 'metal')
    for x in (1, 94):
        f.box((x, 56, x+24, 59), stone, 4)
        f.box((x, 56, x+24, 57), top, 5)
        f.box((x+3, 58, x+21, 58), metal, 5, 'metal')
    stamp(p, 'hearth', a, f)


def sockets(a, metal, lip):
    """Inlay the gate's three dark, four-pixel-radius receptacles."""
    for y in (20, 41, 62):
        for r, c, z in [(9, INK, 3), (8, metal, 5), (6, lip, 6), (5, SOOT, 3), (4, INK, 1)]:
            a.disc(22, y, r, c, z, 'metal')
        for angle in (0, pi/2, pi, pi*1.5):
            x, j = spoke(22, y, angle, 7)
            a.disc(x, j, 0, lip, 7, 'metal')


def speaking_tube(p, body, edge, trim):
    """The brass mouth flares to the right. Its throat and the pipe are wall art."""
    a = Relief(22, 40)
    a.oval((0, 27, 15, 39), INK)
    a.oval((1, 28, 14, 38), body, 3)
    a.boss(7, 33, 3, trim)
    pipe(a, [(7, 33), (7, 15), (10, 10)], 3, body)
    for y in (20, 26):
        a.box((2, y, 12, y+2), trim, 5)
        a.box((3, y, 11, y), edge, 6)
    a.poly([(4, 15), (6, 8), (16, 0), (18, 19), (9, 16)], body, 5)
    a.oval((11, 0, 21, 19), edge, 6)
    a.oval((13, 2, 20, 17), INK, 2)
    a.arc((15, 4, 20, 16), 105, 244, trim, 4)
    stamp(p, 'tube', a)


def coffer(p, wood, binding, inset):
    """Leave the brass-bound body passable. Only its hinged lid is matter."""
    a, f = Relief(26, 18), Relief(26, 18, 'wood')
    a.box((1, 4, 24, 17), INK)
    a.box((2, 5, 23, 15), wood, 3)
    a.box((3, 9, 22, 13), inset, 2)
    f.poly([(0, 5), (0, 2), (3, 0), (22, 0), (25, 2), (25, 5)], wood, 3)
    for x in (3, 20):
        a.box((x, 6, x+2, 16), binding, 4)
        f.box((x, 0, x+2, 5), binding, 4)
        a.boss(x+1, 13, 0, GOLD)
    f.box((0, 4, 25, 5), binding, 4)
    a.boss(12, 8, 2, GOLD, 5)
    a.box((12, 8, 12, 10), INK, 3)
    stamp(p, 'cache', a, f)


def notice(p, edge, plate, stratum):
    """A pinned, dog-eared page is always readable. Its surround is local work."""
    a = Relief(28, 22)
    a.poly([(0, 19), (0, 5), (4, 1), (23, 1), (27, 5), (27, 19),
            (25, 21), (2, 21)], INK)
    if stratum == 1:
        for y in (2, 9, 16):
            a.box((1, y, 26, y+5), BARK, 3)
            a.line([(1, y), (26, y)], OAK, 4)
        a.box((0, 0, 27, 3), plate, 4)
    elif stratum == 2:
        a.oval((0, 0, 27, 21), plate, 3)
        for x, d in ((0, 1), (27, -1)):
            a.poly([(x, 0), (x+6*d, 5), (x+5*d, 12), (x+d, 6)], '91c85f', 4)
            a.line([(x, 19), (x+3*d, 15), (x+4*d, 5)], 'c99664', 5, 2)
            a.disc(x+2*d, 13, 1, 'ff9f97', 5)
    elif stratum == 3:
        a.oval((2, 0, 25, 11), plate, 3)
        for x in (0, 23):
            a.box((x, 6, x+4, 20), '528b88', 3)
            for y in (7, 13, 19):
                a.disc(x+2, y, 1, edge, 4)
        a.box((1, 20, 26, 21), plate, 4)
    elif stratum == 4:
        a.box((1, 3, 26, 20), '666791', 3)
        for x in (2, 24):
            a.box((x, 3, x+1, 20), plate, 4)
        a.poly([(0, 5), (3, 1), (11, 2), (19, 0), (26, 2), (27, 6),
                (25, 10), (23, 4), (4, 4), (2, 8)], edge, 5)
    elif stratum == 5:
        a.box((0, 2, 27, 20), SOOT, 3)
        for x in (0, 23):
            a.box((x, 0, x+4, 21), plate, 4)
            for y in (3, 10, 18):
                a.boss(x+2, y, 1, edge, 6)
    elif stratum == 6:
        for x in (3, 24):
            a.poly([(x, 0), (x+3, 10), (x, 21), (x-3, 10)], 'edabb1', 4)
            a.line([(x, 2), (x, 18)], edge, 5)
        a.box((1, 19, 26, 21), plate, 4)
        a.line([(2, 19), (25, 19)], GOLD, 5)
    else:
        for x, d in ((0, 1), (27, -1)):
            a.line(curve([(x+8*d, 1), (x, 2), (x+5*d, 14), (x+d, 20)]), plate, 4, 3)
            a.line([(x+2*d, 8), (x+4*d, 11), (x+2*d, 16)], edge, 5)
            a.disc(x+2*d, 16, 1, edge, 6)
    # The pin and the turned corner can be seen farther away than the ink.
    a.poly([(5, 4), (21, 3), (22, 15), (18, 19), (6, 19)], 'fff2cf', 5)
    a.poly([(18, 19), (18, 15), (22, 15)], 'cc8959', 6)
    a.line([(18, 18), (18, 15), (21, 15)], BONE, 7)
    a.boss(13, 4, 1, HONEY, 7)
    # Short, broken runs of pen strokes. Never typeset a navigational label.
    for y, runs in [(8, [(8, 11), (13, 18)]), (11, [(8, 14), (16, 19)]),
                    (14, [(9, 11), (13, 15)]), (16, [(9, 12)])]:
        for x, end in runs:
            a.line([(x, y), (end, y)], '645357', 5)
            a.disc(x+(stratum+y)%(end-x), y-1, 0, '786260', 5)
    stamp(p, 'tablet', a)


def offering(p, stone, facet, edge, trim, leaf=False):
    """Three individual crystal points rise out of a shallow offering bowl."""
    a = Relief(44, 36)
    for x, y, dx in [(13, 6, -6), (30, 6, 5), (22, 0, 0)]:
        a.poly([(x-3, 22), (x+3, 22), (x+dx+4, y+5), (x+dx, y), (x+dx-4, y+5)], facet, 3)
        a.poly([(x-2, 20), (x+dx-4, y+5), (x+dx, y), (x+dx, y+6)], edge, 5)
        a.line([(x+dx, y+6), (x, 19)], edge, 4)
    a.poly([(1, 15), (8, 18), (35, 18), (42, 15), (36, 24), (27, 26),
            (27, 30), (37, 32), (39, 35), (4, 35), (6, 32), (16, 30), (16, 26), (7, 24)], stone, 4)
    a.box((3, 18, 40, 19), trim, 5)
    a.box((6, 32, 37, 33), trim, 5)
    a.boss(22, 24, 3, trim, 6)
    a.disc(22, 24, 1, facet, 7)
    if leaf:
        for x, s in ((1, 1), (42, -1)):
            a.poly([(x, 11), (x+s, 22), (x+14*s, 27), (x+8*s, 19)], trim, 5)
            a.line([(x+s, 15), (x+4*s, 21), (x+13*s, 26)], stone, 6)
    stamp(p, 'altar', a)


def fracture(seed, dark, face, dust):
    """Expose a rough inner lip and a few detached wedges around a breach."""
    a = Relief(90, 70)
    rng = np.random.default_rng(seed)
    radii = rng.uniform(.78, 1, 39)
    for inset, c, depth in [(0, dark, 2), (2, face, 3), (6, dust, 4), (9, None, 0)]:
        pts = [(44+round((44*r-inset)*cos(t)), 34+round((34*r-inset)*sin(t)))
               for r, t in zip(radii, np.arange(39)*tau/39)]
        a.poly(pts, c, depth)
        if inset == 2:
            for x, y in pts[::2]:
                a.line([(x, y), (44+(x-44)*2//3, 34+(y-34)*2//3)], dark, 1)
    return a


# sim_fresh reserves sixteen oil states (including flow direction), and four
# powder shades. Stamp these indices directly so moving grains stay in range.
OIL_START, POWDER_START = 80, 220


def stores(p, stave, band, peg, *, garden=False):
    """Build sealed, destructible vessels. The mine uses barrel staves, while
    the well's keepers bind their jars with willow. Keep the fuse in direct
    contact with the powder. Solid wax is TALLOW until it melts into WAX.
    """
    for suffix, filling in [('a', 'oil'), ('c', 'powder'), ('h', 'tallow')]:
        keg = filling == 'powder'
        w, top = (18, 5) if keg else (20, 1)
        f = Relief(w, 25, 'wood')
        for y in range(top, 25):
            long = (y-top)/(24-top)
            taper = 1 - sin(pi*long)
            cut = round((3 if garden else 2)*taper + (2 if garden and long < .14 else 0))
            f.box((cut, y, w-1-cut, y), stave, 3)
            for x in (cut+1, w-2-cut):
                f.disc(x, y, 0, peg, 4)
            if top+4 <= y <= 20:
                for x in range(cut+3, w-cut-3):
                    if keg:
                        pigment = POWDER_START + (x*x+13*y+x*y)%4
                    elif filling == 'oil':
                        pigment = OIL_START + (x+3*y)%7 + (x%2)*8
                    else:
                        pigment = CLOTH if (x+y)%7 < 4 else BONE
                    f.disc(x, y, 0, pigment, 3, filling)
        for y in (top+1, 21):
            cut = 2 if garden else 1
            f.box((cut, y, w-1-cut, y+2), band, 4, 'vine' if garden else 'metal')
            f.line([(cut+1, y), (w-2-cut, y)], peg, 5, mat='vine' if garden else 'metal')
        # Leave a passage under the hoops between the two halves.
        for x, d in ((0, 1), (w-1, -1)):
            f.line([(x, 12), (x+5*d, 12)], peg, 5, 2, 'vine' if garden else 'metal')
        if keg:
            f.line([(5, 1), (8, 0), (10, 3), (9, 10)], GOLD, 4, 2, 'fuse')
            for x in (1, 15):
                f.box((x, 10, x+1, 19), 'dc5840', 5)
        elif filling == 'tallow':
            f.oval((3, 0, 16, 3), CLOTH, 5, 'tallow')
            f.line([(4, 2), (4, 9)], BONE, 6, 2, 'tallow')
            f.line([(14, 1), (14, 6)], BONE, 6, 3, 'tallow')
        else:
            f.box((6, 0, 10, 1), peg, 5)
        _, _, mat, _ = f.cast()
        content = mat == pack.MATERIALS[filling]
        if not content.any():
            raise ValueError(f'clutter-{suffix} contains no {filling}')
        if filling != 'tallow':
            full = np.pad(mat > 0, 1)
            for dy in range(3):
                for dx in range(3):
                    if (content & ~full[dy:dy+f.h, dx:dx+w]).any():
                        raise ValueError(f'clutter-{suffix} has an open {filling} seam')
        stamp(p, 'clutter-'+suffix, front=f)


def coal_load(f, w, y):
    """Pile angular, burnable coal behind the lip of a tub."""
    f.poly([(4, y+3), (8, y-2), (w//2, 1), (w-8, y-3), (w-4, y+4),
            (w-6, y+9), (6, y+9)], INK, 2, 'coal')
    rng = np.random.default_rng(w)
    for i in range(w//2):
        x = int(rng.integers(7, w-6))
        j = int(rng.integers(2, y+5)) + abs(x-w//2)//4
        f.poly([(x-3, j+1), (x-1, j-2), (x+2, j-1), (x+2, j+1)],
               (INK, SOOT, SLATE)[i%3], 3, 'coal')
        if i%3 == 0:
            f.line([(x-2, j), (x, j-1)], IRON, 4, mat='coal')


def skips(p, frame, rim_colour, hub, *, garden=False):
    """A stationary hopper and a flanged two-axle truck with a timber chassis."""
    for cart in (False, True):
        w, h = (44, 26) if cart else (32, 20)
        f = Relief(w, h, 'wood')
        if cart:
            for x in (10, w-11):
                f.disc(x, 21, 4, INK, 3, 'metal')
                f.arc((x-4, 17, x+4, 25), 0, 360, rim_colour, 4, 1, 'metal')
                f.boss(x, 21, 1, hub, 5, 'metal')
        f.poly([(1, 7), (w-2, 7), (w-6, 18), (6, 18)], frame, 2)
        coal_load(f, w, 7)
        f.box((3, 16, w-4, 18 if cart else 19), frame, 3)
        f.box((0, 7, w-1, 9), rim_colour, 4, 'metal' if cart else 'wood')
        f.line([(1, 7), (w-2, 7)], hub, 5)
        for x, s in ((2, 1), (w-3, -1)):
            f.line([(x, 9), (x+s*4, 17)], frame, 4, 4)
            f.boss(x+s*3, 16, 1, hub, 5, 'metal' if cart else 'wood')
            if garden:
                f.line([(x, 4), (x+s*3, 11), (x+s*10, 16)], hub, 5, 2, 'vine')
        if cart:
            f.box((3, 13, w-4, 14), rim_colour, 5, 'metal')
            f.boss(w//2, 13, 3, hub, 6, 'metal')
            f.disc(w//2, 13, 1, INK, 7, 'metal')
        stamp(p, 'clutter-e' if cart else 'clutter-d', front=f)


def ladder(a, x, top, h, width, c, rung):
    """Join the two continuous rails with inset rungs."""
    for i in (x, x+width-3):
        a.box((i, top, i+2, top+h-1), c, 3)
    for j in range(top+3, top+h-1, 7):
        a.box((x, j, x+width-1, j+1), rung, 4)
        for i in (x+1, x+width-2):
            a.disc(i, j, 0, SOOT, 4)


def taper(pts, root, tip=0, steps=40):
    """Sweep a taper along a Bezier spine. Construct both banks from the
    tangent before rounding to pixels, so even hairline tips join the stem.
    """
    t = np.linspace(0, 1, steps+1)[:, None, None]
    a = np.array(pts, float)[None, ...]
    while a.shape[1] > 1:
        a = (1-t)*a[:, :-1] + t*a[:, 1:]
    spine = a[:, 0]
    dx, dy = np.gradient(spine, axis=0).T
    scale = np.linspace(root, tip, steps+1)/np.maximum(.001, np.hypot(dx, dy))
    offset = np.stack([-dy*scale, dx*scale], axis=1)
    return [tuple(p) for p in np.rint(np.vstack([spine+offset, (spine-offset)[::-1]])).astype(int)]


def blade(x, y, u, v, breadth):
    """A pointed leaf with its widest part a third of the way from the stalk."""
    dx, dy = u-x, v-y
    r = breadth/max(.01, np.hypot(dx, dy))
    return [(x, y), (round(x+.34*dx-r*dy), round(y+.34*dy+r*dx)),
            (round(x+.68*dx-.68*r*dy), round(y+.68*dy+.68*r*dx)),
            (u, v), (round(x+.38*dx+r*dy), round(y+.38*dy-r*dx))]


def twig(a, path, r, colours, z=3, tip=0, mat=None):
    """Carve a twisted rib with raised heartwood and two bark margins."""
    for i, c in enumerate(colours):
        scale = (len(colours)-i)/len(colours)
        a.poly(taper(path, r*scale, tip*scale), c, z+i, mat)


def leaf(a, x, y, u, v, breadth, c, rib, z=4, mat=None):
    """Incise the midrib only partway to the tip."""
    a.poly(blade(x, y, u, v, breadth), c, z, mat)
    a.line([(x, y), ((x+2*u)//3, (y+2*v)//3)], rib, z+1, mat=mat)


def band(a, y, x, u, tones, z=4, mat=None):
    """Lay horizontal strata of enamel or metal, one row per pigment."""
    for i, c in enumerate(tones):
        a.box((x, y+i, u, y+i), c, z+i%2, mat)


def lozenge(a, x, y, rx, ry, c, z=4, mat=None):
    """Seat a four-pointed insert across the grain."""
    a.poly([(x-rx, y), (x, y-ry), (x+rx, y), (x, y+ry)], c, z, mat)


def profile(a, x, sections, body, ridge, z=3, mat=None):
    """Turn a vessel or column from (height, half-width) pairs. Vary
    the width of its proud central flute with the diameter of the shaft.
    """
    for k, c in [(1, body), (.45, ridge)]:
        left = [(x-round(w*k), y) for y, w in sections]
        right = [(x+round(w*k), y) for y, w in reversed(sections)]
        a.poly(left+right, c, z if k == 1 else z+1, mat)


def medal(a, x, y, r, colours, z=3, mat=None):
    """Nest concentric inlays with a broad centre."""
    for i, c in enumerate(colours):
        a.disc(x, y, r-i, c, z+i, mat)


def placard(p, name, text, face, edge, letters):
    """Fasten a short enamel sign to the wall with a diamond at either end."""
    a = Relief(78, 18)
    a.poly([(0, 9), (7, 2), (70, 2), (77, 9), (70, 16), (7, 16)], edge, 3)
    a.box((8, 3, 69, 15), face, 4)
    a.text((78-width(text))//2, 6, text, letters, 5)
    for x in (5, 72):
        lozenge(a, x, 9, 2, 3, face, 4)
    stamp(p, name, a)


def cold_bowl(p, f, body, trim, edge):
    """Fit the same empty fire trough inside each brazier's unique lobes.
    Its pale continuous rim must remain visible before the first fire.
    """
    f.box((9, 6, 26, 12), None)
    for x in (6, 27):
        f.box((x, 7, x+2, 14), trim, 4, 'metal')
        f.box((x, 7, x+2, 8), edge, 5, 'metal')
    band(f, 13, 4, 31, (edge, trim, body), 6, 'metal')
    stamp(p, 'lamp', front=f)


def lock(p, a, trim, light, shine):
    """Just the annuli carry a dim mineral line. Leave each centre unlit."""
    sockets(a, trim, p.glow(light, shine, True))
    stamp(p, 'gate', front=a)


def provisions(p, body, trim, edge, wood, salt, stratum):
    """Travelling stoker's equipment and the containers that retain the same
    contents throughout the descent. The lamp post belongs to the local trade.
    """
    speaking_tube(p, BRASS, edge, trim)
    notice(p, edge, trim, stratum)
    coffer(p, wood, trim, body)
    offering(p, body, salt, edge, trim)
    stores(p, wood, trim, edge)
    skips(p, wood, trim, edge)
    f = Relief(24, 22, 'wood')
    f.box((0, 0, 23, 21), wood, 3)
    for j in (5, 10, 15):
        f.box((1, j, 22, j), EARTH, 2)
    for x in (1, 19):
        f.box((x, 0, x+3, 21), trim, 4)
        for y in (2, 19):
            f.boss(x+1, y, 0, edge, 5, 'metal')
    lozenge(f, 12, 10, 6, 7, body, 4)
    lozenge(f, 12, 10, 3, 4, edge, 5)
    stamp(p, 'clutter-b', front=f)
    f = Relief(40, 14, 'wood')
    for j in range(3):
        i = (3, 0, 4)[j]
        f.box((i, j*5, i+35, j*5+3), wood, 2)
        f.box((i, j*5, i+35, j*5), edge, 3)
        f.box((i+1, j*5+1, i+3, j*5+2), body, 2)
    for i in (9, 30):
        f.box((i, 0, i+2, 13), trim, 4, 'rope')
        f.line([(i+1, 0), (i+1, 13)], edge, 5, mat='rope')
    stamp(p, 'clutter-g', front=f)


def sections(p, build, width=28, post=24):
    """Keep the three modular heights interchangeable for every room builder."""
    for part, h in [('top', 16), ('mid', 32), ('foot', 12)]:
        back, front = Relief(width, h), Relief(post, h, 'wood')
        build(back, front, part, h)
        stamp(p, 'pillar-'+part, back)
        stamp(p, 'post-'+part, front=front)


def centres(w):
    """Return the two outer pixel coordinates and their inward directions."""
    return ((0, 1), (w-1, -1))


def portal(a, name, inner, skins):
    """Clad a masonry opening in nested polygonal profiles and cut clear to sky.
    Each skin supplies its own points so corners and broken edges can differ.
    """
    for i, (path, c) in enumerate(skins):
        a.poly(path, c, 2+i)
    a.poly(inner, None)
    if not np.any(np.asarray(a.ids) == a.ink(None, 0, None)):
        raise ValueError(f'{name} has no visible opening')


def bracket(a, x, y, w, h, tones, z=4):
    """Inset field bounded by two gradually narrower steps of moulding."""
    for j, col in enumerate(tones):
        a.box((x+j, y+j, x+w-1-j, y+h-1-j), col, z+j)
