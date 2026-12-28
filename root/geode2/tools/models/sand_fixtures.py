"""Small things in the sandbox. Each column costs a ray step, so paint the
plants a blade at a time. Front is +z, the soil is just below y=0.
"""
import vox
from vox import rgb12 as rgb

ROOT = rgb(2, 5, 3)
STEM = rgb(4, 8, 3)
LEAF = rgb(7, 11, 3)
TIP = rgb(11, 13, 5)
SEED = rgb(15, 11, 2)
WAX = rgb(15, 15, 11)
BARK = rgb(5, 3, 2)
WOOD = rgb(9, 5, 2)
HONEY = rgb(13, 8, 4)
IRON = rgb(4, 4, 5)
BRASS = rgb(14, 10, 4)
EMBER = rgb(15, 5, 1)
FLAME = rgb(15, 11, 3)
AXES = ((1, 0), (0, 1), (-1, 0), (0, -1))


def blade(c, x, z, dx, dz, height, colours):
    """Curve the leaf away from its root and catch sunlight at its end."""
    for y in range(height):
        t = y / (height - 1)
        c.put(x + round(dx * t*t), y, z + round(dz * t*t),
              colours[round(t * (len(colours) - 1))])


def tuft(kind):
    """Low groundcover, tall bent grass, seed heads and a dry ochre tussock."""
    c = vox.Canvas(15, 15, 10)
    tones = [(ROOT, STEM, LEAF), (STEM, LEAF, TIP), (ROOT, STEM, LEAF, TIP),
             (WOOD, HONEY, rgb(14, 12, 6))][kind]
    for i, (x, z, dx, dz, h) in enumerate([
            (-2, 0, -2, 1, 4), (0, 1, 0, 2, 3), (1, -1, 1, -2, 5),
            (2, 0, 2, 0, 4), (-1, -1, -1, -2, 3), (0, 0, -1, 0, 6),
            (3, 2, 1, 1, 3), (-3, -2, -1, -1, 3)]):
        height = h + (-1, 1, 0, 0)[kind]
        blade(c, x, z, dx, dz, height, tones)
        if kind == 2 and i in (2, 5):
            for y in (height, height + 1):
                c.put(x + dx, y, z + dz, rgb(14, 13, 7))
    return c


def flower(kind):
    """A high bloom with a lower companion, or a raceme of little bells."""
    c = vox.Canvas(15, 15, 15)
    shade, sun, eye = [
        (rgb(12, 2, 2), rgb(15, 5, 3), SEED),
        (rgb(12, 11, 9), WAX, SEED),
        (rgb(14, 7, 1), rgb(15, 13, 2), WOOD),
        (rgb(3, 5, 13), rgb(7, 11, 15), WAX),
        (rgb(9, 3, 11), rgb(13, 8, 15), WAX),
        (rgb(13, 3, 7), rgb(15, 9, 10), SEED),
        (rgb(13, 4, 1), rgb(15, 9, 2), BARK),
        (rgb(2, 8, 8), rgb(5, 14, 13), WAX)][kind]
    for dx, dz in AXES:
        blade(c, dx, dz, 2*dx, 2*dz, 4 + dx, (ROOT, LEAF, TIP))
    for x, z, h in [(-1, 0, (7, 6, 8, 8, 10, 7, 9, 6)[kind]), (3, -2, 5)]:
        blade(c, x//2, z//2, x-x//2, z-z//2, h, (ROOT, STEM, LEAF))
        if kind in (3, 4):
            for i, (dx, dz) in enumerate(AXES):
                c.put(x, h-2+i, z, STEM)
                c.put(x+dx, h-2+i, z+dz, shade)
                c.put(x+2*dx, h-2+i, z+2*dz, sun)
                c.put(x+dx, h-1+i, z+dz, sun)
            c.put(x, h+2, z, eye)
        else:
            for dx, dz in AXES:
                c.put(x+dx, h, z+dz, sun)
                c.put(x+dx, h-1, z+dz, shade)
                if x < 0:
                    if kind in (0, 5, 7):
                        c.put(x+dx-dz, h, z+dz+dx, shade)
                        c.put(x+dx, h+1, z+dz, sun)
                    else:
                        c.put(x+2*dx, h, z+2*dz, sun)
            c.put(x, h, z, eye)
    return c


def torch(wind, wall=False):
    """Copper bindings around a split shaft with a two-tone flickering flame."""
    c = vox.Canvas(8, 8, 14)
    for x in (-1, 0):
        for z in (-1, 0):
            for y in range(7):
                c.put(x, y, z, BRASS if y in (1, 5) else BARK if x else WOOD)
            for y in range(7, 11):
                c.put(x, y, z, (EMBER, FLAME, WAX, FLAME)[y-7], vox.GLOW_OWN)
    for dx, dz in AXES:
        c.put(dx*2 if dx < 0 else dx, 6, dz*2 if dz < 0 else dz, IRON)
        c.put(dx*2 if dx < 0 else dx, 7, dz*2 if dz < 0 else dz, BRASS)
    if wall:
        box(c, -1, 0, -3, 2, 2, 3, IRON)
        box(c, -1, 2, -3, 2, 2, 1, BRASS)
    c.put(wind, 11, 0, FLAME, vox.GLOW_OWN)
    c.put(wind, 12, 0, EMBER, vox.GLOW_OWN)
    c.put(-2, 9 + wind, -1, EMBER, vox.GLOW_OWN)
    return c



def box(c, x, y, z, w, h, d, colour, glow=0):
    """Lay a rectangular run of voxels from the lower back corner."""
    for i in range(x, x+w):
        for j in range(y, y+h):
            for k in range(z, z+d):
                c.put(i, j, k, colour, glow)


def bench():
    """Pegged worktop with a little vise and a square laid out on the boards."""
    c = vox.Canvas(8, 8, 8)
    for x in (-3, 2):
        for z in (-3, 2):
            box(c, x, 0, z, 1, 6, 1, WOOD)
            c.put(x, 0, z, IRON)
        box(c, x, 1, -2, 1, 1, 4, BARK)
    box(c, -2, 2, -1, 4, 1, 1, WOOD)
    box(c, -4, 5, -4, 8, 1, 8, BARK)
    for z in range(-4, 4):
        box(c, -4, 6, z, 8, 1, 1, HONEY if z % 3 else WOOD)
    for x in (-3, 2):
        c.put(x, 6, 3, BRASS)
    box(c, -3, 7, -2, 4, 1, 1, IRON)
    box(c, -3, 7, -1, 1, 1, 3, IRON)
    box(c, 1, 7, 2, 2, 1, 2, IRON)
    box(c, 1, 4, 3, 2, 3, 1, IRON)
    c.put(2, 5, 3, BRASS)
    return c


def kiln(lit):
    """A brick arch with a banded flue and recessed coals."""
    c = vox.Canvas(8, 8, 8)
    soot = rgb(2, 2, 3)
    for y in range(6):
        for x in range(-4, 4):
            for z in range(-4, 4):
                if max(abs(x+.5), abs(z+.5)) < 3 and y not in (0, 5):
                    continue
                if abs(x+.5) < 2 and z == 3 and (y in (1, 2, 3) or (y == 4 and x in (-1, 0))):
                    continue
                c.put(x, y, z, (rgb(8, 5, 4), rgb(11, 6, 4), rgb(7, 4, 4))[(x//2 + y + z//2) % 3] if y else IRON)
    box(c, -2, 1, 2, 4, 4, 1, soot)
    box(c, -3, 6, -3, 6, 1, 6, IRON)
    box(c, -2, 7, -2, 4, 1, 4, rgb(9, 7, 6))
    box(c, -1, 7, -1, 2, 1, 2, soot)
    for x in range(-2, 2):
        c.put(x, 1, 3, EMBER if lit else BARK, vox.GLOW_OWN if lit else vox.GLOW_NONE)
        if lit:
            c.put(x, 2, 2, FLAME, vox.GLOW_OWN)
            c.put(x, 3+(x == 0), 2, EMBER, vox.GLOW_OWN)
            c.put(x, 7, 0, EMBER, vox.GLOW_OWN)
    return c


def chest():
    """Arched lid, iron straps and a bright brass hasp on the front."""
    c = vox.Canvas(8, 8, 8)
    for x in range(-4, 4):
        for z in range(-3, 3):
            h = 6 + (abs(z+.5) < 2)
            for y in range(h):
                if y not in (0, h-1) and abs(z+.5) < 2 and abs(x+.5) < 3:
                    continue
                c.put(x, y, z, IRON if x in (-3, 2) else BARK if y in (0, 3) else HONEY if y >= 4 else WOOD)
    box(c, -1, 3, 3, 2, 2, 1, BRASS)
    c.put(-1, 3, 3, BARK)
    return c


def door():
    """Two framed panels below an open transom, with a latch on either side."""
    c = vox.Canvas(8, 4, 16)
    for x in range(-4, 4):
        for y in range(16):
            frame = x in (-4, 3) or y in (0, 7, 9, 14, 15)
            if not frame and y >= 10 and x not in (-1, 0):
                continue
            c.put(x, y, 0, BARK if frame else WOOD if x%2 else HONEY)
    for z in (-1, 1):
        for y in (1, 13):
            box(c, -4, y, z, 3, 1, 1, IRON)
            c.put(-3, y, z, BRASS)
        c.put(2, 7, z, BRASS)
        c.put(2, 8, z, BRASS)
    return c


def bed():
    """Anchor at the foot cell. The pillow lies one block ahead along +z."""
    c = vox.Canvas(8, 16, 7, cz=4)
    for x in (-4, 3):
        for z in (-4, 11):
            box(c, x, 0, z, 1, 5 if z<0 else 7, 1, WOOD)
        box(c, x, 2, -4, 1, 1, 16, BARK)
    box(c, -4, 3, -4, 8, 1, 16, rgb(12, 11, 9))
    box(c, -4, 4, -4, 8, 1, 11, rgb(2, 8, 8))
    for z in (-3, 4, 6):
        box(c, -4, 4, z, 8, 1, 1, BRASS if z==4 else rgb(6, 12, 11))
    box(c, -3, 4, 8, 6, 1, 3, WAX)
    box(c, -4, 4, 11, 8, 2, 1, WOOD)
    return c


def urn(kind):
    """Two styles of earthenware with a hollow lip and a band of slip."""
    c = vox.Canvas(11, 11, 15)
    for y, r in enumerate(([2, 2, 3, 4, 4, 4, 3, 2, 2, 3], [2, 3, 3, 3, 3, 3, 3, 2, 2, 1, 1, 2])[kind]):
        for x in range(-r, r+1):
            for z in range(-r, r+1):
                if not (r-.65)**2 <= x*x+z*z <= (r+.55)**2 and not (y == 0 and x*x+z*z < r*r):
                    continue
                tone = (rgb(12, 5, 3), rgb(3, 7, 8))[kind]
                c.put(x, y, z, WAX if y==5+(x&1) else BRASS if y in (2, 7) else tone)
    return c


def nest(breath):
    """A hot core strains against a black cage of hooked ribs."""
    c = vox.Canvas(9, 9, 11)
    shell = rgb(3, 2, 4)
    horn = rgb(7, 4, 6)
    for x in range(-3, 4):
        for z in range(-3, 4):
            if x*x+z*z <= 11:
                c.put(x, 0, z, horn if (x+z)%2 else shell)
    for y in range(1, 6+breath):
        r = 1 if y == 5+breath else 2
        for x in range(-r, r+1):
            for z in range(-r, r+1):
                if r*r-1 <= x*x+z*z <= r*r+1:
                    c.put(x, y, z, EMBER if (y+z)%3 else FLAME, vox.GLOW_OWN)
    for dx, dz in AXES:
        for i in (-1, 1):
            for y in range(1, 8+breath):
                r = 3 if y<5+breath else 2
                b = i*(2 if y<4 else 1)
                c.put(dx*r-dz*b, y, dz*r+dx*b, horn if y>5+breath else shell)
        c.put(dx*3, 3, dz*3, EMBER, vox.GLOW_OWN)
        for y in (1, 2, 4, 5):
            c.put(dx*3, y, dz*3, shell)
        c.put(dx, 8+breath, dz, rgb(12, 8, 7))
    return c


def bones():
    """Broken rib cage and a skull left beside the light of a lost pack."""
    c = vox.Canvas(15, 15, 6)
    bone = rgb(13, 12, 9)
    box(c, 0, 0, -5, 1, 1, 9, bone)
    for z in (-4, -2, 0):
        for i in (-1, 1):
            for y in range(4):
                c.put(i*(3 if y<3 else 2), y, z, bone)
            c.put(i, 0, z, bone)
            c.put(i*2, 0, z, bone)
    box(c, -2, 0, 2, 5, 4, 4, bone)
    box(c, -1, 0, 6, 3, 1, 1, WAX)
    for x in (-1, 1):
        c.put(x, 2, 5, IRON)
    c.put(0, 1, 5, BARK)
    return c


def bush(full):
    """Scatter the fruit on the outside of the same five sprays of leaves."""
    c = vox.Canvas(15, 15, 15)
    for x, z, h in [(-3, -2, 7), (2, -3, 8), (3, 2, 6), (-2, 3, 7), (0, 0, 10)]:
        for y in range(h):
            c.put(round(x*y/h), y, round(z*y/h), BARK)
        for dx in range(-2, 3):
            for dz in range(-2, 3):
                if dx*dx+dz*dz > 5:
                    continue
                r = int(abs(dx)+abs(dz) > 1)
                c.put(x+dx, h-r, z+dz, STEM if r else LEAF)
                if r:
                    c.put(x+dx, h-2, z+dz, ROOT)
        if full:
            for dx, dz in AXES:
                c.put(x+2*dx, h, z+2*dz, rgb(15, 4, 5))
                c.put(x+2*dx, h-1, z+2*dz, rgb(10, 1, 3))
    return c


def reeds():
    """A few jointed stems with brown velvet ears."""
    c = vox.Canvas(15, 15, 21)
    for x, z, h in [(-3, 1, 13), (1, -2, 16), (3, 2, 10), (-2, -2, 8), (0, 3, 7)]:
        for y in range(h):
            c.put(x, y, z, LEAF if y%4 else STEM)
        blade(c, x, z, 3 if x>=0 else -3, 2, h//2+2, (ROOT, LEAF, TIP))
        if h>=10:
            for y in range(h, h+4):
                c.put(x, y, z, WOOD if y<h+3 else HONEY)
    return c


def lily():
    """Notched pad with radiating veins and a little white blossom."""
    c = vox.Canvas(15, 15, 4)
    for x in range(-6, 7):
        for z in range(-6, 7):
            if x*x+z*z <= 38 and not (z>abs(x)*2):
                c.put(x, 0, z, LEAF if x*z==0 or abs(x)==abs(z) else STEM)
    for dx, dz in AXES:
        c.put(dx-2, 1, dz-2, WAX)
    c.put(-2, 2, -2, SEED)
    return c


def cap(kind):
    """A pair of caps, spotted red, honey yellow or glowing blue underneath."""
    c = vox.Canvas(15, 15, 12)
    shade, top = [(rgb(9, 2, 2), rgb(14, 4, 3)), (WOOD, SEED), (rgb(2, 4, 8), rgb(4, 10, 12))][kind]
    for x, z, h, r in [(-1, 0, 5+kind, 3), (3, 3, 3, 2)]:
        for y in range(h):
            c.put(x, y, z, WAX, vox.GLOW_OWN if kind==2 else 0)
        for dx in range(-r, r+1):
            for dz in range(-r, r+1):
                dist = dx*dx+dz*dz
                if dist > r*r:
                    continue
                y = h + (dist <= (r-1)**2)
                c.put(x+dx, y-1, z+dz, shade)
                c.put(x+dx, y, z+dz, WAX if (dx+2*dz)%7==1 else top)
    return c


def grain(ripe, kind):
    """Two sowing patterns, so the rows of a field do not repeat in lockstep."""
    c = vox.Canvas(15, 15, 16)
    for x, z, h in [(-4, 2, 8), (-2, -3, 10), (1, 3, 9), (4, -1, 7), (0, 0, 11)]:
        x *= 1-2*kind
        tones = (STEM, HONEY, SEED) if ripe else (ROOT, LEAF, TIP)
        blade(c, x, z, 2, -2, 5, tones)
        blade(c, x, z, -2, 0, 4, tones)
        if ripe:
            for y in range(h):
                c.put(x, y, z, tones[1])
            for i in range(4):
                c.put(x, h+i, z, SEED)
                c.put(x+(-1 if i%2 else 1), h+i, z, rgb(15, 13, 6))
    return c


def sapling(kind):
    """The crown already shows the habit and colour of the adult tree."""
    c = vox.Canvas(15, 15, 16)
    shade, top = [(STEM, LEAF), (rgb(1, 4, 3), rgb(3, 8, 6)), (rgb(13, 6, 8), rgb(15, 11, 12)),
                 (rgb(13, 5, 1), SEED), (rgb(8, 2, 3), rgb(14, 4, 4))][kind]
    h = [10, 13, 9, 11, 8][kind]
    for y in range(h):
        c.put(0, y, 0, WAX if kind in (2, 4) else WOOD)
    if kind == 4:
        for x in range(-4, 5):
            for z in range(-4, 5):
                r = x*x+z*z
                if r<=17:
                    c.put(x, h+(r<10), z, WAX if (x+z*3)%9==0 else top)
                    c.put(x, h-1+(r<10), z, shade)
        return c
    for i, (dx, dz) in enumerate(AXES):
        for y in (4+i%2, h-2):
            n = 4 if y<6 else 2
            for k in range(1, n+1):
                t = y + (k//2 if kind!=1 else -k//3)
                c.put(dx*k, t, dz*k, shade)
                c.put(dx*k, t+1, dz*k, top)
                if k<n:
                    c.put(dx*k-dz, t, dz*k+dx, shade)
    box(c, 0, h, 0, 1, 2, 1, top)
    return c


def dewstone():
    """A drop of blue light balanced on a dark mineral rosette."""
    c = vox.Canvas(13, 13, 15)
    for dx, dz in AXES:
        for r in range(1, 5):
            c.put(r*dx, 0, r*dz, IRON)
            c.put(r*dx, 1, r*dz, rgb(4, 6, 9))
    for y, r in enumerate((1, 2, 3, 3, 3, 2, 2, 1, 1, 0)):
        for x in range(-r, r+1):
            for z in range(-r, r+1):
                if (r-1)*r <= x*x+z*z <= r*r+1:
                    c.put(x, y+1, z, rgb(5, 13, 15) if x<1 else rgb(3, 7, 14), vox.GLOW_OWN)
    for y in (4, 5, 6):
        c.put(-2, y, 2, WAX, vox.GLOW_OWN)
    return c


def build():
    """Keep the variants together so a fixture can select its pose by place."""
    return [
        vox.ModelDef("rushlight", 16, [("burn", [torch(i) for i in (-1, 0, 1)]),
                                     ("wall", [torch(i, True) for i in (-1, 0, 1)])]),
        vox.ModelDef("wildflowers", 16, [("kind", [flower(i) for i in range(8)])]),
        vox.ModelDef("tussock", 16, [("kind", [tuft(i) for i in range(4)])]),
        vox.ModelDef("workbench", 8, [("ready", [bench()])]),
        vox.ModelDef("brick_kiln", 8, [("dark", [kiln(False)]), ("lit", [kiln(True)])]),
        vox.ModelDef("strongbox", 8, [("shut", [chest()])]),
        vox.ModelDef("panel_door", 8, [("shut", [door()])]),
        vox.ModelDef("cot", 8, [("made", [bed()])]),
        vox.ModelDef("clay_urn", 16, [("kind", [urn(i) for i in range(2)])]),
        vox.ModelDef("brood", 8, [("breathe", [nest(i) for i in range(3)])]),
        vox.ModelDef("bones", 16, [("still", [bones()])]),
        vox.ModelDef("bramble", 16, [("full", [bush(True)]), ("bare", [bush(False)])]),
        vox.ModelDef("rushes", 16, [("green", [reeds()])]),
        vox.ModelDef("pond_lily", 16, [("bloom", [lily()])]),
        vox.ModelDef("toadstools", 16, [("kind", [cap(i) for i in range(3)])]),
        vox.ModelDef("grain", 16, [("young", [grain(False, i) for i in range(2)]),
                                    ("ripe", [grain(True, i) for i in range(2)])]),
        vox.ModelDef("saplings", 16, [(name, [sapling(i)]) for i, name in enumerate(
            ("broad", "pine", "pale", "amber", "cap"))]),
        vox.ModelDef("dewstone", 16, [("drop", [dewstone()])]),
    ]
