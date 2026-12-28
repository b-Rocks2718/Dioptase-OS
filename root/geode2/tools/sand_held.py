"""Project the sandbox equipment around the knuckles. A depth buffer lets
the thumb close over the haft and the blade turn edge-on. ICN2 hot spots keep
the grip fixed when we cut away transparent margins. The game recolours only
the five blade inks, using the same ramps as the little pictures on the belt.
"""
from pathlib import Path
import math
import struct
import numpy as np
from PIL import Image
import gen_models
from held import HELD_MAGIC
from pictures.items import GRADES, MATERIAL

ROOT = Path(__file__).resolve().parents[1]
PAL, KIND, _ = gen_models.load_palette()
MAPPER = gen_models.PaletteMapper(PAL, KIND)
BLADE = (251, 252, 253, 254, 255)


def ramp(colours):
    """Use ordinary shaded palette entries, leaving the last five free."""
    row = tuple(MAPPER.lookup(*(int(ch, 16) for ch in rgb), 0) for rgb in colours.split())
    assert len(row) == 5 and max(row) < BLADE[0]
    return row


METALS = [ramp(MATERIAL[g]) for g in GRADES]
COAT = ramp("112 223 334 456 678")
CUFF = ramp("443 665 987 ccb eec")
SKIN = ramp("532 865 b97 dba edb")
GOLD = ramp("532 953 c83 fd7 fea")
OAK = ramp("321 532 743 a64 c86")
CORD = ramp("212 422 532 743 a64")
GEM = ramp("123 154 287 5cb bfe")
INK = COAT[0]


def turn(roll, yaw, pitch):
    """Tilt toward the cross, turn the blade and swing it away from the eye."""
    a, b, c = np.radians([roll, yaw, pitch])
    ca, cb, cc = np.cos([a, b, c])
    sa, sb, sc = np.sin([a, b, c])
    return (np.array([[ca, -sa, 0], [sa, ca, 0], [0, 0, 1]]) @
            np.array([[1, 0, 0], [0, cc, sc], [0, -sc, cc]]) @
            np.array([[cb, 0, sb], [0, 1, 0], [-sb, 0, cb]]))


class Picture:
    """Faceted solids under one upper-left light, with +z towards the eye."""

    def __init__(self, angles):
        """Leave room for the entire arc before trimming to the silhouette."""
        self.pixels = np.zeros((208, 208), 'u1')
        self.depth = np.full(self.pixels.shape, -1000.)
        self.rot = turn(*angles)

    def triangle(self, a, b, c, colour):
        """Interpolate depth at pixel centres inside one projected triangle."""
        u, v = b-a, c-a
        det = u[0]*v[1] - u[1]*v[0]
        if abs(det) < 1e-6:
            return
        x, y = np.floor(np.minimum(np.minimum(a, b), c)[:2]).astype(int)
        r, t = np.ceil(np.maximum(np.maximum(a, b), c)[:2]).astype(int)
        rect = np.s_[104-t:105-y, 104+x:105+r]
        X = np.arange(x, r+1) - a[0]
        Y = np.arange(t, y-1, -1)[:, None] - a[1]
        f = (X*v[1] - Y*v[0]) / det
        g = (Y*u[0] - X*u[1]) / det
        z = a[2] + f*u[2] + g*v[2]
        hit = (f >= -1e-7) & (g >= -1e-7) & (f+g <= 1.0000001) & (z >= self.depth[rect])
        self.depth[rect][hit] = z[hit]
        self.pixels[rect][hit] = colour

    def face(self, points, paint, bias=0):
        """Light a convex face once, with an extra glint on polished bevels."""
        pts = np.array(points) @ self.rot.T
        n = np.cross(pts[1]-pts[0], pts[2]-pts[0])
        if abs(n[2]) < 1e-6:
            return
        light = n @ [-.54, .76, .36] * np.sign(n[2]) / np.linalg.norm(n)
        shade = int(round(1.8 + 2.45*light + bias))
        for i in range(2, len(pts)):
            self.triangle(pts[0], pts[i-1], pts[i], paint[max(0, min(4, shade))])

    def shaft(self, a, b, r, s, paint, bias=0):
        """A tapered octagonal rod. Join short lengths for curved fingers or limbs."""
        a, b = np.array(a), np.array(b)
        d = (b-a) / np.linalg.norm(b-a)
        v = np.cross(d, [0, 0, 1] if abs(d[2]) < .95 else [0, 1, 0])
        v /= np.linalg.norm(v)
        w = np.cross(v, d)
        ring = np.array([v*math.cos(i*math.pi/4) + w*math.sin(i*math.pi/4) for i in range(8)])
        p, q = a + r*ring, b + s*ring
        for i in range(8):
            self.face([p[i-1], p[i], q[i], q[i-1]], paint, bias)
        self.face(p, paint, bias)
        self.face(q, paint, bias)

    def plate(self, xy, thickness, paint, bias=0, z=0):
        """Extrude a polygon along z. The sharp edge gets a separate facet."""
        p = [(x, y, z+thickness) for x, y in xy]
        q = [(x, y, z-thickness) for x, y in xy]
        for i in range(len(p)):
            self.face([p[i-1], p[i], q[i], q[i-1]], paint, bias)
        self.face(p, paint, bias)
        self.face(q, paint, bias)

    def finish(self):
        """Ink the silhouette and carry the grip through the tight crop."""
        p = self.pixels
        mask = p != 0
        rim = np.logical_or.reduce([np.roll(mask, i, axis=j) for i in (-1, 1) for j in (0, 1)])
        p[rim & ~mask] = INK
        y, x = np.where(p)
        left, top = x.min(), y.min()
        out = p[top:y.max()+1, left:x.max()+1]
        return out, 104-left, 104-top


def grip(p, name, pose):
    """The wrist bends independently of the tool. A pale seam rims the slate cuff."""
    tool = p.rot
    open_hand = name in ('palm', 'throw')
    angle = (15, 10, 6, 23, 27, 24, 19)[pose] if name == 'fist' else 15
    p.rot = turn(23 if open_hand else angle, -12, 0)
    rod = p.shaft
    rod((5, -84, -5), (3, -14, -3), 17, 11, COAT)
    rod((3, -22, -3), (3, -16, -3), 13, 13, CUFF)
    rod((3, -17, -3), (3, -12, -3), 13, 12, COAT)
    rod((3, -14, -3), (3, -6, -3), 9, 9, SKIN, -1)
    rod((2, -9, -3), (2, 7, -3), 10, 11, SKIN)
    if open_hand:
        for i, x in enumerate((-8, -3, 2, 7)):
            length = (11, 14, 13, 9)[i] if name == "throw" else 5
            rod((x, 4, -5), (x-4, 6+length, -7), 3, 2, SKIN)
            rod((x-4, 6+length, -7), (x-5, 8+length, -4), 2.3, 2, SKIN)
        rod((8, -5, 1), (11, 5, 4), 4.5, 3.5, SKIN)
        rod((11, 4, 4), (7, 10, 6), 3.6, 2.8, SKIN)
    else:
        for i, y in enumerate((-7, -2, 3, 8)):
            rod((-7, y, -3), (-9, y, 6), 3, 3, SKIN)
            rod((-9, y, 6), (1-i%2, y+1, 7), 3.1, 2.3, SKIN, -.5)
        rod((9, -5, 1), (8, 3, 8), 5, 4, SKIN)
        rod((8, 3, 8), (-2, 7, 10), 4, 3, SKIN)
        rod((-2, 7, 10), (-4, 7, 10), 3, 2.4, SKIN)
    p.rot = tool


def gear(p, name):
    """Build up from the leather grip to the brass ferrule and cutting edge."""
    rod, plate = p.shaft, p.plate
    neck = dict(pick=48, axe=47, spade=39, sword=15, hammer=48, spear=51)[name]
    rod((0, -21, 0), (0, neck+4, 0), 3.6, 3, OAK)
    rod((0, -19, 0), (0, 12, 0), 4, 4, CORD)
    for y in (-21, 10, neck-5):
        rod((0, y, 0), (0, y+3, 0), 4.7, 4.7, GOLD)
    if name == 'pick':
        for sign, length in [(-1, 33), (1, 26)]:
            a = sign*17
            b = sign*length
            plate([(0, 58), (a, 54), (a, 46), (0, 47)], 4, BLADE, -1)
            plate([(a, 54), (b, 38), (a, 46)], 3, BLADE)
            plate([(0, 58), (a, 54), (a, 51), (0, 54)], 4.1, BLADE, 1)
            plate([(a, 54), (b, 38), (a, 51)], 3.1, BLADE, 1)
    if name == 'axe':
        plate([(-28, 66), (-9, 57), (10, 57), (10, 47), (-11, 45), (-25, 34), (-30, 46)], 4, BLADE, -1)
        plate([(-28, 66), (-24, 60), (-25, 47), (-21, 38), (-25, 34), (-30, 46)], 4.3, BLADE, 1)
        plate([(-22, 61), (-9, 57), (9, 57), (9, 54), (-17, 56)], 4.1, BLADE)
    if name == 'hammer':
        plate([(-20, 63), (17, 63), (17, 42), (-20, 42)], 9, BLADE, -1)
        for x in (-23, 15):
            plate([(x, 64), (x+7, 64), (x+7, 41), (x, 41)], 11, BLADE)
            plate([(x, 64), (x+7, 64), (x+7, 61), (x, 61)], 11.1, BLADE, 1)
        plate([(-14, 59), (11, 59), (11, 57), (-14, 57)], 9.1, GOLD)
    if name in ('pick', 'axe', 'hammer'):
        z = 10 if name == 'hammer' else 5
        plate([(-5, 60), (5, 60), (5, 45), (-5, 45)], z, CORD)
        rod((0, 52, z), (0, 52, z+2), 4, 3, GOLD)
        rod((0, 52, z+2), (0, 52, z+3), 2, 1.5, GEM)
    if name in ('sword', 'spade', 'spear'):
        w, y, h, tip = dict(sword=(7, 16, 71, 85), spade=(15, 39, 60, 69), spear=(9, 50, 61, 85))[name]
        for side in (-1, 1):
            x = side*w
            edge = y+5 if name != 'sword' else y
            p.face([(0, y, 4), (x, edge, 0), (x, h, 0), (0, tip, 0)], BLADE, -1)
            plate([(x, edge), (x, h), (0, tip), (x*.73, h-1), (x*.73, edge)], 1.6, BLADE, 1 if side < 0 else 0)
        rod((0, y-2, 4), (0, h-2, 1), 2.5, .6, BLADE, -1)
        if name == 'sword':
            for side in (-1, 1):
                rod((0, 15, 0), (16*side, 19, 0), 4, 2.2, GOLD)
            rod((0, 15, 3), (0, 15, 7), 5, 3.5, GEM)
        else:
            rod((0, y-3, 0), (0, y+6, 0), 5, 4, GOLD)


def bow(p, pose):
    """Flex both limbs towards the nock, then let the string overshoot."""
    bend = (0, 2, 5, 9, -2)[pose]
    nock = (23, 34, 45, 55, 18)[pose]
    rod = p.shaft
    rod((0, -14, 0), (0, 14, 0), 4, 4, CORD)
    for side in (-1, 1):
        rod((0, side*10, 0), (0, side*15, 0), 5, 5, GOLD)
        rod((0, side*14, 0), (5, side*33, 0), 4, 3, BLADE)
        rod((5, side*33, 0), (22+bend, side*(54-bend), 0), 3.4, 2, BLADE)
        tip = (23+bend, side*(57-bend), 0)
        rod((21+bend, side*(53-bend), 0), tip, 3, 2, GOLD)
        rod(tip, (nock, 0, 0), .9, .9, CUFF)
    if pose in (1, 2, 3):
        rod((nock, 0, 1), (nock-66, 0, 14), 1.5, 1.5, OAK)
        rod((nock-63, 0, 13), (nock-73, 0, 15), 4, .4, BLADE)
        for side in (-1, 1):
            p.plate([(nock, 0), (nock-4, 5*side), (nock-15, 5*side), (nock-11, 0)], 1, GEM, z=3)


# Roll across the view and pitch away at the hit. The spear thrusts straight out.
ARC = [(18, -23, 7), (3, -33, -9), (-14, -38, -21), (46, -19, 27),
       (67, -14, 45), (51, -24, 38), (32, -26, 21)]
THRUST = [(32, -24, 20), (22, -26, 24), (13, -31, 31), (48, -18, 54),
          (51, -12, 62), (44, -15, 48), (36, -20, 32)]
DRAW = [(-17, -18, 0), (-12, -20, 0), (-9, -22, 0), (-6, -25, 0), (-19, -18, 0)]


def build():
    """Cut each sprite to its own silhouette. Store the grip in the ICN2 hot spot."""
    frames = []
    lines = [f"/* Generated by tools/sand_held.py. Only indices {BLADE[0]}..{BLADE[-1]} change with",
             " * the material. Rows go from shadow to edge highlight. */",
             "#ifndef GEODE2_S_HELD_H", "#define GEODE2_S_HELD_H", "",
             f"#define HEAD_INK {BLADE[0]}", f"#define HEAD_TONES {len(BLADE)}",
             f"#define HEAD_GRADES {len(GRADES)}"]
    for grade, row in zip(GRADES, METALS):
        lines.append("#define INKS_%s {%s}" % (grade.upper(), ", ".join(map(str, row))))
    for name in ('pick', 'axe', 'spade', 'sword', 'hammer', 'spear', 'bow', 'fist', 'palm', 'throw'):
        lines.append("#define SH_%s %d" % (name.upper(), len(frames)))
        poses = DRAW if name == 'bow' else THRUST if name == 'spear' else ARC
        if name in ('palm', 'throw'):
            poses = [ARC[0]]
        for i, angles in enumerate(poses):
            p = Picture(angles)
            grip(p, name, i)
            if name == 'bow':
                bow(p, i)
            elif name not in ('palm', 'throw', 'fist'):
                gear(p, name)
            arr, x, y = p.finish()
            frames.append((name, i, arr, x, y))
    lines.extend(["#define SH_COUNT %d" % len(frames), "#endif", ""])
    head = bytearray(struct.pack("<II", HELD_MAGIC, len(frames)))
    body = bytearray()
    for name, i, arr, x, y in frames:
        h, w = arr.shape
        assert w <= 320//3, (name, i, w)
        assert 0 <= x < w and 0 <= y < h and arr[y, x], (name, i, "missing grip")
        graded = name not in ('palm', 'throw', 'fist')
        assert np.any(arr >= BLADE[0]) == graded, (name, i, "wrong material inks")
        head.extend(struct.pack("<HHIHH", w, h, 8+12*len(frames)+len(body), x, y))
        body.extend(arr.tobytes())
    raw = head + body
    assert len(raw) < 700000, len(raw)
    for j, (name, i, arr, x, y) in enumerate(frames):
        w, h, offset, hx, hy = struct.unpack_from("<HHIHH", raw, 8+12*j)
        assert (h, w, hx, hy) == (*arr.shape, x, y) and raw[offset:offset+w*h] == arr.tobytes()
    (ROOT/'data/sandheld.dat').write_bytes(raw)
    (ROOT/'s_held.h').write_text('\n'.join(lines))
    print(len(frames), 'pictures in', len(raw), 'bytes')
    return frames


def sheet(frames, path):
    """Show the swing and the five grades side by side for inspection."""
    out = Image.new('RGB', (7*144, 10*184), '#797679')
    row = -1
    for name, i, arr, x, y in frames:
        row += i == 0
        pal = PAL.copy()
        pal[list(BLADE)] = PAL[list(METALS[i % len(GRADES)])]
        img = Image.fromarray(np.uint8(pal[arr]*255))
        out.paste(img, (144*i+85-x, 184*row+90-y), Image.fromarray(np.uint8(arr>0)*255))
    out.save(path)


if __name__ == '__main__':
    import sys
    pictures = build()
    if len(sys.argv) > 1:
        sheet(pictures, sys.argv[1])
