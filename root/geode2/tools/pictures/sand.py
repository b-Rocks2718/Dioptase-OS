"""Pigments for the sandbox, on the same repeating cloth as the older lands.
Let broad patches carry the colour into the distance. A fallen leaf or a rim of
wet clay is for the last few steps. Only end grain and fittings have a centre
on every block.
"""
import numpy as np
from . import island
from .paint import beds, cells, courses, grid, octagon, over, paint, rock, turf, wrap


# Pairs of needles, heads of ripe grass and fallen blossom sit in the hollows.
def ground(kind, x, y, u, v):
    f = beds(u, v)
    if kind == "needles":
        face = paint("earth", np.where(f < -.72, 0, 1))
        face = over(face, f > .76, "bark", 1)
        for cx, cy, slope in [(4, 8, .5), (17, 3, -1), (25, 15, -.5), (11, 21, 1), (30, 29, .5)]:
            a, b = wrap(x-cx), wrap(y-cy)
            fork = (abs(b-slope*a) < .75) | ((abs(b+.35*a) < .8) & (a > 0))
            face = over(face, fork & (abs(a) < 3), "copper", 2)
        return face
    if kind == "ambergrass":
        face = paint("brass", np.where(f < -.58, 2, 3))
        for cx, cy in [(5, 7), (25, 4), (16, 18), (29, 25), (8, 29)]:
            a, b = wrap(x-cx), wrap(y-cy)
            ear = (abs(abs(a+.5*b)+.5*b-1) < .9) & (abs(b) < 2)
            face = over(face, ear, "honey", 4)
        return face
    face = paint("moss", np.where(f < -.52, 2, 3))
    for cx, cy, lean in [(4, 6, 1), (8, 8, -1), (23, 2, 1), (17, 17, -1),
                         (30, 14, 1), (6, 24, 1), (22, 26, -1), (26, 25, 1)]:
        a, b = wrap(x-cx), wrap(y-cy)
        petal = np.hypot(a+lean*b*.6, b*.8)
        face = over(face, petal < 1.75, "pink", np.where(b < 0, 4, 2))
    return face


# The cliffs share a bedding plane. Narrow ledges die away before the next joint.
def canyon(kind, x, y, u, v):
    bed = (y + 1.4*np.sin(u) + .65*np.sin(3*u+v)) % 32
    edge = (bed < 1.5) & (np.cos(u) > -.45)
    band = (bed < 6) | ((bed > 18) & (bed < 21+2*np.sin(u)))
    if kind == "sandstone":
        face = paint("bone", np.select([edge, band], [1, 3], 2))
        return over(face, (bed > 17) & (bed < 19) & (x > 14), "honey", 3)
    if kind == "ochre":
        return paint("honey", np.select([edge, band], [1, 3], 2))
    face = paint("brick", np.select([edge, band], [1, 3], 2))
    return over(face, (bed > 11) & (bed < 14) & (np.sin(u) < .4), "oak", 2)


# The ice splits on slanting planes. Only the lip of a split catches daylight.
def glacier(x, y, u, v):
    a, b = cells(x+y, y, [(3, 2), (21, 7), (10, 17), (28, 23)])
    plane = np.cos(2*u+2*v+.55*np.sin(v))
    face = paint("surf", np.where(b-a < 1.4, 2, 3))
    return over(face, ((b-a < 2.8) & (b-a >= 1.4) & (plane > -.1)) |
                (plane > .94), "surf", 4)


# Rounded lenses of coal, paired copper seams, iron cubes, droplets of lumen
# and a split star. Each quarter must be legible even as a solitary ore block.
def ore(kind, x, y, u, v):
    if kind == "star":
        face = hollowrock(x, y, u, v)
    elif kind == "lumen":
        face = rock("slate", u, v, 1)
    else:
        face = rock("flint", u, v)
    for cx, cy, lean in [(7, 9, 1), (24, 6, -1), (10, 23, -1), (24, 25, 1)]:
        a, b = wrap(x-cx)*lean, wrap(y-cy)
        if kind == "coal":
            for dx, dy, r in [(-2, -1, 4), (3, 2, 3), (4, -4, 1.8)]:
                d = octagon(a-dx, b-dy)
                face = over(face, d < r, "night", np.where((d > r-1) & (b < dy-1), 3, 0))
        if kind == "copper":
            for offset, length in [(-2, 6), (3, 4)]:
                p = b + .68*a - offset
                seam = (abs(p) < 2.2) & (abs(a-.3*b) < length)
                face = over(face, seam, "fire", np.select([p < -.65, p > 1], [4, 0], 2))
        if kind == "iron":
            for dx, dy, r in [(-2, 1, 4), (4, -3, 2)]:
                p, q = a-dx, b-dy
                d = np.maximum(abs(p), abs(q))
                face = over(face, d < r, "earth", 0)
                face = over(face, d < r-1, "bone", np.select([q < 1-r/2, p > 0], [4, 1], 2))
        if kind == "lumen":
            for dx, dy, r in [(-2, 2, 3.5), (4, -1, 2.5)]:
                d = np.hypot(a-dx, b-dy)
                face = over(face, d < r+1, "sea", 1)
                face = over(face, d < r, "surf", np.where(d < r-1.3, 4, 2), 2)
        if kind == "star":
            ray = abs(a) + abs(b) + 1.65*np.minimum(abs(a), abs(b))
            face = over(face, ray < 8, "iris", 2)
            face = over(face, ray < 6.8, "ice", np.where(ray < 4, 4, 2), 3)
    return face


# Submerged-looking basalt with the occasional slant of a green face.
def hollowrock(x, y, u, v):
    a, b = cells(x, y-x)
    return paint("teal", np.select([(b-a < 1.3) & (np.sin(u-v) > -.5),
                                     beds(v, u) > .92], [0, 2], 1))


TIMBER = {"pine_log": "bark", "bog_log": "taupe", "amber_log": "copper",
          "charwood": "night", "glow_log": "teal"}
BOARDS = {"pine": "oak", "pale": "bone", "cap": "iris", "bog": "taupe",
          "amber": "honey", "glow": "teal"}


# Split bark into long strips round the scar of a branch. A glowing tree
# carries its sap in the inner bark and in the newest ring of the cut end.
def timber(kind, end, x, y, u, v):
    ramp = TIMBER[kind]
    if end:
        r = np.hypot(x-7, y-8) + .4*beds(u, v)
        tone = np.select([r > 6.5, r < 1.6, r % 3 < 1], [0, 1, 1], 3)
        face = paint(ramp, tone)
        crack = (r > 5) & (r < 6.5)
    else:
        knot = np.hypot(wrap(x-11), wrap(y-19)*.65)
        bark = x + 1.3*np.sin(v) + .74*np.cos(2*v-u) + 2*np.exp(-knot*knot/23)
        gap = bark % 8
        tone = np.select([knot < 1.7, knot < 3, gap < 1.5, gap < 4,
                          np.cos(3*u+v) > .72], [0, 3, 0, 1, 3], 2)
        face = paint(ramp, tone - (kind in ("charwood", "bog_log", "pine_log")))
        crack = (gap < 1.6) & (beds(u, v) > .25)
    return over(face, crack, "aqua", 2, 1) if kind == "glow_log" else face


# A planed edge and a latewood streak broken at the end of the board.
def boards(kind, x, y, u, v):
    joint = (x+np.floor(y/8)*8) % 32
    grain = (y + .85*np.sin(u+v) + .4*np.sin(2*u-v)) % 8
    tone = np.select([(y % 8 < 1) | (joint < 1), y % 8 < 2, (grain < 4) & (beds(u, v) > .7)],
                     [1, 3, 3], 2)
    return paint(BOARDS[kind], tone + (kind == "pale") - (kind == "bog"))


# The willow hangs in long sprays. Autumn leaves lie in overlapping fans,
# while the undersides of the Hollow's leaves hold drops of light.
def crown(name, x, y, u, v):
    if name == "willow":
        a = wrap(x+1.6*np.sin(v)+.6*np.cos(2*v+u), 8)
        tip = (y+4*np.floor((x+4)/8)+1.7*abs(a)) % 16
        return paint("olive", np.select([abs(a) > 3, tip > 13, a < 0], [0, 1, 3], 2))
    lit = name in ("rose_leaves", "glow_leaves")
    ramp = {"amber_leaves": "gold", "red_leaves": "cap", "glow_leaves": "aqua",
            "rose_leaves": "pink"}[name]
    a = wrap(x+4*np.floor(y/8)+np.sin(v), 8)
    edge = y % 8 + abs(a)*1.38 + .95*np.sin(3*u+v)
    tone = np.select([edge < 3.4, edge < 5.2, a < 0], [0, 3, 2], 2 if lit else 1)
    face = paint(ramp, tone)
    if lit:
        return over(face, (edge > 3.4) & (edge < 6) & (abs(a) < 2.5), ramp, 3, 2)
    return over(face, (edge > 6) & (edge < 9) & (beds(u*2, v*2) > .2), "fire", 3 if name == "amber_leaves" else 2)


# A bank of lobed moss spills partway down the rock, its tips still shining.
def bank(kind, part, x, y, u, v):
    ramp = "jade" if kind == "hollowmoss" else "plum"
    tuft = np.sin(3*u+np.cos(v)) + np.cos(4*v+np.sin(2*u))
    face = paint(ramp, np.where(beds(u, v) < -.54, 1, 2))
    face = over(face, tuft > 1.15, "aqua" if ramp == "jade" else "pink", 2, 1)
    return turf(hollowrock(x, y, u, v), face, y, u, 7) if part == "side" else face


MASONRY = {"sandbrick": "bone", "redrock_brick": "brick", "deep_brick": "night",
           "mossbrick": "taupe", "hollowbrick": "teal"}
PANES = {"green": "jade", "blue": "azure", "yellow": "gold", "violet": "purple",
         "red": "cap", "white": "ice", "opal": "pink", "black": "dusk"}


# Chamfer only the upper lip, so a wall has a warm edge and a thin joint.
def masonry(name, x, y, u, v):
    depth, shift = courses(x, y, 16, 8)
    seam = (x + 8*np.floor(y/8)) % 16
    joint = (y % 8 < 1) | (seam < 1)
    tone = np.select([joint, (depth < 2) & (y % 8 < 2), (depth < 1) | (shift > 0)], [0, 3, 1], 2)
    if name in ("sandbrick", "deep_brick"):
        tone = tone+1
    face = paint(MASONRY[name], tone)
    if name == "mossbrick":
        spread = beds(u, v) + .48*np.sin(4*u+v)
        return over(face, spread > .17*depth, "leaf", np.where(joint, 1, 2+(spread > 1.4)))
    return face


# A raised lozenge, pressed from the back. Verdigris advances along the fold.
def metal(name, x, y, u, v):
    a, b = wrap(x-8, 16), wrap(y-8, 16)
    edge = np.maximum(abs(a), abs(b))
    d = abs(a)+abs(b)
    tone = np.select([edge > 7, (edge > 6) & (a+b < 0), d < 4, d < 6, a+b < -6],
                     [0, 4, 2, np.where(a+b < 0, 4, 1), 3], 2)
    if name == "star_block":
        return paint("ice", tone, np.where(d < 4, 3, 0))
    face = paint("oak", tone)
    if name == "verdigris":
        return over(face, (beds(u, v) > -.9) | (edge > 6), "jade", tone)
    return face


# A petal-shaped shingle with a raised rib, or tied bundles of straw.
def roof(name, x, y, u, v):
    if name == "thatch":
        straw = (x+.6*np.sin(v*2+u)) % 4
        edge = (y + 1.15*np.sin(4*u) + .45*np.cos(7*u)) % 8
        return paint("brass", np.select([edge < 1, edge > 6, straw < 1.3], [1, 3, 2], 3))
    a = abs(wrap(x+8*np.floor(y/8), 16))
    lip = y % 8 + .55*a
    face = paint("cap" if name == "roof_red" else "sea",
                 np.select([lip < 3, lip < 4.5, a > 6, a < 1], [0, 3, 1, 3], 2))
    return face


# Octagonal brass bezels hold the lamp panes. The glass alone has no setting,
# only two glints on a clear pane and a darker band down its shaded edges.
def pane(kind, colour, x, y):
    a, b = x-8, y-8
    edge = np.maximum(abs(a), abs(b))
    ramp = PANES[colour]
    if kind == "glass":
        glint = ((x+y == 11) | (x+y == 14)) & (x > 2) & (x < 9)
        tone = np.select([edge > 7, glint], [np.where(a+b < 0, 3, 2), 4], 3)
        return paint(ramp, tone, np.where((edge > 7) | (abs(a)+abs(b) > 12) | glint, 0, -1))
    r = octagon(a, b)
    frame = paint("brass", np.select([r > 7, r > 6], [0, np.where(a+b < 0, 3, 1)], 0))
    core = abs(a)+abs(b) < 4
    if colour == "black":
        face = over(frame, r < 5.8, "night", 0)
        return over(face, (r < 5.5) & (r > 3.8), "iris", 3, 2)
    face = over(frame, r < 5.8, ramp, np.where(r < 4, 3, 2), 1)
    return over(face, core, ramp, 4, 3)


# The sockets repeat the inlaid diagonal cuts of the surrounding stone.
def gateway(name, x, y, u, v):
    if name == "veil":
        fold = np.sin(2*u + .62*np.cos(v)) + .36*np.cos(4*u+v)
        face = paint("iris", np.where(fold > 0, 3, 2), np.where(fold < -.78, 1, 0))
        return over(face, fold > .87, "pink", np.where(fold > 1.23, 4, 3), 2)
    a, b = wrap(x-8, 16), wrap(y-8, 16)
    d = abs(a)+abs(b)
    r = octagon(a, b)
    frame = paint("flint", np.select([r > 7, d == 7, d == 6, d == 8], [0, 3, 0, 1], 2))
    if name == "gatestone":
        return over(frame, d < 5, "iris", np.where(d < 3, 1, 2))
    face = over(frame, r < 6, "brass", np.where(r > 5, 3, 0))
    face = over(face, r < 4.8, "night", np.where(d < 4, 0, 2))
    if name == "socket_lit":
        return over(face, d < 5, "pink", np.where(d < 3, 4, 2), 3)
    return face


# Leave sky between climbing tendrils, and between the sagging threads of web.
def strands(name, x, y, u, v):
    if name == "web":
        a, b = wrap(x-10), wrap(y-13)
        radius = np.maximum(abs(a), abs(b))+.28*np.minimum(abs(a), abs(b))
        spoke = np.minimum.reduce([abs(a), abs(b), abs(abs(a)-abs(b))*.71])
        thread = (spoke < .6) | (abs(wrap(radius, 5)) < .58)
        return paint("ice", np.where(spoke < .6, 4, 2), np.where(thread, 0, -1))
    lit = name == "glowvine"
    a = wrap(x-5+2.8*np.sin(v)+np.sin(2*v+u), 16)
    tip = (y+.85*abs(a)+np.sin(u)) % 8
    blade = (tip < 4) & (abs(a) < 6) & (tip > .42*abs(a))
    face = paint("jade" if lit else "leaf", np.where(abs(a) < 1, 1, 3),
                 np.where((abs(a) < 1.35) | blade, 0, -1))
    if lit:
        return over(face, blade & (abs(a) > 2), "aqua", 3, 2)
    return face


# A face is either a single fitting or four adjacent tiles in reading order.
def draw(name, n):
    x, y, u, v = grid(n)
    f = beds(u, v)
    kind, _, part = name.rpartition("_")
    if kind in ("needles", "ambergrass", "petalgrass") and part in ("top", "side"):
        face = ground(kind, x, y, u, v)
        return turf(island.draw("dirt", n), face, y, u, 6) if part == "side" else face
    if name == "mud":
        pool = f + .42*np.cos(3*v+u)
        face = paint("earth", np.where(pool < -.7, 0, 1))
        return over(face, (pool > 1.2) | ((pool < -.85) & (pool > -1.15) & (np.cos(v) > 0)), "taupe", 1)
    if name == "dune":
        crest = np.sin(2*v + 1.05*np.sin(u) + .32*np.cos(2*u-v))
        face = paint("honey", np.where((crest > .74) & (f > -.64), 4, 3))
        return over(face, (crest < -.8) & (f < -.35), "bone", 2)
    if name == "sandstone_top":
        return paint("bone", np.where(f > .72, 3, 2))
    if name in ("sandstone", "ochre", "redrock"):
        return canyon(name, x, y, u, v)
    if name == "deepstone":
        a, b = cells(x+y, y)
        return paint("night", np.select([(b-a < 1.4) & (f < .1), f > .84], [1, 3], 2))
    if name == "dripstone_top":
        a, b = cells(x, y)
        return paint("sand", np.select([a < 2, a < 4, b-a < 1], [0, 2, 0], 1))
    if name == "dripstone":
        flute = np.cos(4*u+.6*np.sin(v)) + .47*np.sin(7*u+v)
        return paint("sand", np.select([flute < -.86, flute > .6, flute > .05], [0, 3, 2], 1))
    if name == "blue_ice":
        return glacier(x, y, u, v)
    if name == "cloud":
        return paint("ice", np.where(f < -.54, 3, 4))
    if name == "glowmoss":
        tuft = np.cos(4*u+np.sin(v)) + np.cos(5*v+np.sin(2*u))
        face = paint("leaf", np.where(beds(2*u, 2*v) < -.5, 1, 2))
        return over(face, tuft + .6*beds(2*u, 2*v) > 1.05, "lime", np.where(tuft > 1.83, 4, 3), 1)
    if name in ("coral_blue", "coral_violet"):
        a, b = cells(x, y)
        return paint("azure" if name == "coral_blue" else "purple",
                     np.select([a < 2.4, a < 4, b-a < 1.2], [0, 3, 1], 2))
    if part == "ore" and kind in ("coal", "copper", "iron", "lumen", "star"):
        return ore(kind, x, y, u, v)
    trunk = name.removesuffix("_top")
    if trunk in TIMBER:
        return timber(trunk, part == "top", x, y, u, v)
    if kind == "planks" and part in BOARDS:
        return boards(part, x, y, u, v)
    if name in ("willow", "amber_leaves", "red_leaves", "glow_leaves", "rose_leaves"):
        return crown(name, x, y, u, v)
    if name == "hollowrock":
        return hollowrock(x, y, u, v)
    if kind in ("hollowmoss", "rosemoss") and part in ("top", "side"):
        return bank(kind, part, x, y, u, v)
    if name == "embercrust":
        a, b = cells(x+np.sin(v), y+np.sin(u))
        face = paint("earth", np.where(a < 4, 0, 1))
        return over(face, b-a < 1.6, "fire", np.where(f > .97, 3, 1), 1)
    if name == "bellstone":
        flute = np.cos(2*u + .5*np.sin(v)) + .42*np.cos(5*u+v)
        return paint("iris", np.select([flute < -.95, flute > .44], [1, 3], 2))
    if name == "voidstone":
        return paint("night", np.where(f < -.6, 1, 0))
    if name == "stardust":
        face = paint("iris", np.where(np.sin(2*v+.6*np.sin(u)) > .6, 4, 3))
        for cx, cy in [(6, 8), (22, 3), (14, 21), (29, 26)]:
            a, b = abs(wrap(x-cx)), abs(wrap(y-cy))
            face = over(face, (a+b < 4) & (np.minimum(a, b) < 1), "ice", 4, 3)
        return face
    if name in MASONRY:
        return masonry(name, x, y, u, v)
    if name == "marble":
        vein = np.sin(u+v+.5*f) + .22*np.cos(3*u+v)
        return paint("chalk", np.select([abs(vein) < .13, vein > .78], [1, 2], 3))
    if name in ("copper_block", "verdigris", "star_block"):
        return metal(name, x, y, u, v)
    if name in ("thatch", "roof_red", "roof_blue"):
        return roof(name, x, y, u, v)
    if name == "checker":
        dark = (np.floor(x/8) + np.floor(y/8)) % 2 == 0
        edge = (x % 8 < 1) | (y % 8 < 1)
        return over(paint("bone", 3-edge), dark, "slate", 1+edge)
    if name == "mat":
        fold = (x + abs(wrap(y, 16))) % 8
        face = paint("honey", np.where(fold < 3, 2, 3))
        return over(face, abs(wrap(y)) < 3, "brick", np.where(fold < 3, 1, 2))
    if name == "hedge":
        tip = (y+abs(wrap(x+4*np.floor(y/8), 8))) % 8
        return paint("leaf", np.select([tip < 2, (tip > 6) & (f > -.4)], [1, 3], 2))
    if name == "lattice":
        rail, post = abs(x-8) > 7, abs(y-8) > 7
        slat = np.minimum(abs(x-y), abs(x+y-16))
        return paint("bark", np.where(rail | post, 1, np.where(x < y, 3, 2)),
                     np.where(rail | post | (slat < 2), 0, -1))
    if (kind == "lamp" and part in PANES) or (kind == "glass" and part in ("green", "blue", "yellow", "violet", "red")):
        return pane(kind, part, x, y)
    if name == "spikepillar_top":
        r = octagon(x-8, y-8)
        return paint("olive", np.select([r > 7, r > 5, r < 2], [1, 2, 4], 3))
    if name == "spikepillar":
        face = paint("leaf", np.where(x % 4 < 2, 1, 2))
        thorn = (y+4*np.floor(x/4)) % 8
        return over(face, (thorn < 3) & (abs(x % 4-2) < .7*thorn), "bone", 3)
    if name in ("vine", "glowvine", "web"):
        return strands(name, x, y, u, v)
    if name in ("gatestone", "socket", "socket_lit", "veil"):
        return gateway(name, x, y, u, v)
    return None
