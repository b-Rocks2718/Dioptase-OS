#!/usr/bin/env python3
"""Pack a stratum's painted pictures into a .look file (see look.h).

A picture is an albedo (the colour the surface has in white light; no light or
shadow painted in), a height (larger is nearer to the viewer), from which the
lean of every pixel is taken, and for props also what the pixels are made of.
All pictures of a stratum share the 704 colours from COL_OWN on; a colour is a
tone and a lean, chosen by clustering both together. What a cell takes from the
light and gives to it goes by its colour, too: that is how ice lets light in."""
import os
import struct
for _lib in ('OPENBLAS', 'OMP', 'MKL'):   # leave the machine's other cores to others
    os.environ.setdefault(_lib + '_NUM_THREADS', '2')
import numpy as np

COLOURS, OWN, FLAME_AT = 1024, 320, 256
STEP = 4                     # a tone counts in 1/64 octaves; light and surface use whole 1/16
WHITE = 96 * STEP            # field of a surface that reflects everything, without relief
LIGHT_FULL = 96 * STEP       # field of light of strength 1
OPAQUE, WET = 0x80000000, 0x40000000
DARKEST = 1 / 16             # tints and relief can take off two octaves more
HOLE = 0xFFFF
CLEAR = 112                  # colours that a texture which lets light in has for itself

HUES = [(1.0, .42, .10), (.16, 1.0, .42), (1.0, .10, .16), (1.0, .80, .10),
        (.72, .26, 1.0), (1.0, .96, .92), (.45, .85, 1.0), (.16, .30, 1.0)]
HUE_NAMES = 'carbon copper strontium sodium potassium magnesium cryolite sulphur'.split()

MATERIALS = dict(air=0, smoke=1, steam=2, firedamp=3, blackdamp=4, miasma=5, flame=6,
                 water=8, oil=9, tar=10, acid=11, lava=12, glow=13, wax=14, gloom=15,
                 sand=16, rubble=17, ash=18, coaldust=19, snow=20, powder=21, salt=22, sodium=23, spore=24, cinder=25,
                 rock=28, hardrock=29, dirt=30, brick=31, wood=32, coal=33, ice=34, metal=35, crystal=36, glass=37,
                 moss=38, vine=39, fungus=40, web=41, tallow=42, obsidian=43, burning=44, coke=45, hotmetal=46,
                 bedrock=47, fuse=48, rope=49, bone=50, spike=51, ward=52)
TEXTURES = dict(rock=0, hardrock=1, dirt=2, brick=3, wood=4, ore=5, metal=6, growth=7, clear=8, other=9,
                wall=10, wall2=11, wall3=12, wall4=13, wall5=14, wall6=15)


def field(a, low=DARKEST):
    a = np.maximum(np.asarray(a, float), low)
    return np.rint(WHITE / STEP + 16 * np.log2(a)).astype(int) * STEP


def tone(rgb):
    """A surface of this colour."""
    r, g, b = (int(v) for v in field(rgb, 1 / 32))
    return r << 20 | g << 10 | b | OPAQUE


def tint(rgb, wet=False):
    """What a transparent cell does to the wall behind it: factors 1/2 .. 2."""
    r, g, b = (int(np.rint(16 * np.log2(np.clip(v, .5, 2)))) * STEP for v in rgb)
    return ((r << 20) + (g << 10) + b) & 0x3FFFFFFF | (WET if wet else 0)


def gives(solid, rgb=(0, 0, 0)):
    """What one cell adds to its block: solidity, and shine 0 .. 1."""
    r, g, b = (int(np.clip(round(v * 31), 0, 31)) for v in rgb)
    return (1 if solid else 0) << 27 | r << 18 | g << 9 | b


def leans(height, strength):
    """Slope of a height picture, -7 .. 7 each way."""
    dx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * strength
    dy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * strength
    n = np.sqrt(1 + dx * dx + dy * dy)
    # A surface that rises to the right faces left.
    return np.clip(-dx / n * 8, -7, 7), np.clip(-dy / n * 8, -7, 7)


def nearest(points, centres):
    out = np.empty(len(points), np.int32)
    norm = (centres ** 2).sum(1)
    for at in range(0, len(points), 16384):
        p = points[at:at + 16384]
        out[at:at + 16384] = np.argmin(norm - 2 * p @ centres.T, axis=1)
    return out


def cluster(points, weights, k, rounds=16, seed=1):
    """k-means over a weighted sample; returns the centres."""
    rng = np.random.default_rng(seed)
    p = weights / weights.sum()
    sample = points[rng.choice(len(points), min(np.count_nonzero(p), 60000), replace=False, p=p)]
    centres = sample[rng.choice(len(sample), k, replace=len(sample) < k)].copy()
    for _ in range(rounds):
        near = nearest(sample, centres)
        count = np.bincount(near, minlength=k)
        for d in range(points.shape[1]):
            total = np.bincount(near, sample[:, d], minlength=k)
            centres[:, d] = np.where(count > 0, total / np.maximum(count, 1), centres[:, d])
        empty = np.flatnonzero(count == 0)
        centres[empty] = sample[rng.choice(len(sample), len(empty), replace=len(sample) < k)]
    return centres


def even(counts, target):
    """Which colours of a texture count: 0 or 1 for each, so that every block of 4 x 4 cells has about target of them. counts
    has a row for each block and says how many of its cells have which colour."""
    blocks, n = counts.shape
    chosen, sums = np.zeros(n, int), np.zeros(blocks)
    rng = np.random.default_rng(3)
    for _ in range(40):
        before = chosen.copy()
        for k in rng.permutation(n):
            step = (1 - 2 * chosen[k]) * counts[:, k]
            # What matters is the spread of the blocks, and their mean as much as all of that.
            worse = 2 * step @ (sums - target) + step @ step + ((sums + step).sum() / blocks - target) ** 2 * blocks \
                - (sums.mean() - target) ** 2 * blocks
            if worse < 0:
                chosen[k] = 1 - chosen[k]
                sums += step
        if (before == chosen).all():
            break
    return chosen


def curve(exposure, grade=(1, 1, 1), gamma=2.0):
    """Sum of fields to brightness 0..240, with a shoulder at the top."""
    out = []
    for t in grade:
        s = np.arange(256)
        x = 2.0 ** ((s - (WHITE + LIGHT_FULL) / STEP) / 16) * exposure * t
        v = (1 - np.exp(-x)) ** (1 / gamma)
        v = np.where(s < 40, v * np.maximum(s - 8, 0) / 32, v)
        out.append(np.clip(np.rint(v * 240), 0, 240).astype(np.uint8))
    return np.concatenate(out)


def common():
    """Tones and gives of the colours every stratum shares."""
    t, g = [0] * COLOURS, [0] * COLOURS

    def put(at, value, give=0):
        t[at], g[at] = value, give

    # Firedamp: a haze with a very faint blue glimmer, which shade_shimmer moves.
    for i in range(2):
        put(2 + i, tint((1.0, 1.22 + .12 * i, 1.45 + .15 * i)), gives(0, (0, 0, .03 * i)))
    for i in range(4):
        put(4 + i, tone((.56 + .1 * i, .44 + .08 * i, .66)))
        put(208 + i, tone(np.array((.26, .25, .27)) * (1 + .22 * i)), gives(1))
        put(212 + i, tone(np.array((.05, .05, .058)) * (1 + .35 * i)), gives(1))
        put(216 + i, tone(np.array((.70, .77, .88)) * (1 + .05 * i)), gives(1))
        put(220 + i, tone(np.array((.10, .10, .12)) * (1 + .4 * i)), gives(1))
        put(224 + i, tone(np.array((.76, .74, .78)) * (1 + .08 * i)), gives(1))
        put(228 + i, tone(np.array((.74, .74, .60)) * (1 + .1 * i)), gives(1))
    for i in range(8):
        k = 1 - i / 8
        put(8 + i, tint((1 + .7 * k, 1 + .66 * k, 1 + .68 * k)))
        put(16 + i, tint((1 + .9 * k, 1 + .95 * k, 1 + 1.0 * k)))
        put(24 + i, tone(np.array((.06, .05, .048)) * (1 + .14 * i)), gives(1))
        put(192 + i, tone(np.array((.50, .39, .22)) * (1 + .07 * i)), gives(1))
        put(200 + i, tone(np.array((.24, .22, .23)) * (1 + .11 * i)), gives(1))
        put(232 + i, tone(np.array((.07, .05, .10)) * (1 + .2 * i)), gives(1))
        put(240 + i, tone(np.array(HUES[i]) * .055 + .022), gives(1, np.array(HUES[i]) * .015))
        put(248 + i, tone((.03, .03, .04)), gives(1))
    liquids = [((.50, .80, 1.0), .02), ((.5, .5, .5), 0), ((.5, .5, .5), 0), ((.75, 1.9, .5), 0),
               ((1, 1, 1), 0), ((.6, 1.6, 1.8), 0), ((1, 1, 1), 0), ((.5, .5, .5), 0)]
    for i in range(16):
        s = i & 7
        k = 1 + .035 * (s - 3)
        thick = 1 + .09 * (s - 3)
        murk = 1 + .13 * (s - 3)
        put(32 + i, tint((.50 * murk, .60 * murk, .34 * murk)))
        put(48 + i, tint((.95 * k, 1.35 * k, .55 * k)))
        top = s == 7
        put(64 + i, tone((.52, .78, .84)) if top else tint(np.array((.50, .80, .98)) * k, True), gives(s in (1, 4)))
        put(80 + i, tone(np.array((.115, .078, .046)) * (2.6 if top else k * k)), gives(1))
        put(96 + i, tone(np.array((.045, .038, .036)) * (3 if top else k * k)), gives(1))
        put(112 + i, tone((.65, 1.0, .25)) if top else tint(np.array((.75, 1.8, .5)) * k, True), gives(0, (.02, .10, .01)))
        # Molten metal: from the crust to a vein; shade_shimmer goes back and forth between the first and the seventh.
        hot = np.array((.17, .020, .010)) ** (1 - s / 6) * np.array((1, .80, .30)) ** (s / 6) if not top else (1, .92, .55)
        put(128 + i, tone(hot), gives(0, (.74, .23, .02)))
        put(144 + i, tone((.7, 1.0, 1.0)) if top else tint(np.array((.6, 1.55, 1.8)) * k, True), gives(0, (.02, .24 + .02 * s, .28)))
        put(160 + i, tone(np.array((.74, .66, .47)) * (1.2 if top else k)), gives(1))
        put(176 + i, tone(np.array((.034, .032, .045)) * (2.2 if top else 1)), gives(1))
    for h, hue in enumerate(HUES):
        for life in range(8):
            k = (.10, .20, .34, .50, .68, .84, .95, 1.0)[life]
            w = (0, 0, .02, .05, .10, .17, .27, .40)[life]
            c = tuple((v * (1 - w) + w) * k for v in hue)
            put(FLAME_AT + h * 8 + life, tone(c), gives(0, tuple(v * min(1, k * 1.1) for v in hue)))
    return t, g


class Pack:
    """Collects a stratum's pictures; write() clusters the colours and saves."""

    def __init__(self, ambient=(.012, .015, .028), exposure=1.9, grade=(1, 1, 1)):
        self.ambient, self.exposure, self.grade = ambient, exposure, grade
        self.pictures = []          # albedo, lean x, lean y, use mask, weight
        self.textures, self.stamps, self.fixed, self.clear = {}, [], [], None
        self.vista = None
        self.wall_repaints = {}

    def repaint_wall(self, name, wall, height, mask, glows):
        """Replace a wall relief after fitting the palette, keeping other pictures byte-identical."""
        for i, (key, cells, back) in enumerate(self.stamps):
            if key != name:
                continue
            if back is None:
                raise ValueError(f"Cannot repaint {name} because it has no wall relief")
            n, _, holes, _, shape = back
            if n is None or mask.shape != shape or wall.shape != (*shape, 3) or height.shape != shape or (holes is not None and np.any(holes & mask)):
                raise ValueError(f'{name} needs a painted wall of size {shape} with its openings clear')
            self.wall_repaints[n] = (wall, *leans(height, .5))
            self.stamps[i] = (key, cells, (n, mask, holes, glows, shape))
            return
        raise ValueError(f'Cannot repaint missing wall stamp {name}')

    def _add(self, albedo, height, strength, mask=None, weight=1.0):
        albedo = np.asarray(albedo, float)
        if height is None:
            height = np.zeros(albedo.shape[:2])
        lx, ly = leans(np.asarray(height, float), strength)
        if mask is None:
            mask = np.ones(albedo.shape[:2], bool)
        self.pictures.append((albedo, lx, ly, mask, weight))
        return len(self.pictures) - 1

    def texture(self, name, albedo, height, strength=.5, clear=None):
        """A 256 x 256 texture that repeats; name is a key of TEXTURES. One of them may be of something that light gets into,
        like ice: clear says for how many solid cells a block of 4 x 4 of it counts, and how many of them shine a little by
        themselves in red, green and blue. That goes by a cell's colour, so it has colours that nothing else has."""
        assert np.shape(albedo) == (256, 256, 3), name
        self.textures[TEXTURES[name]] = self._add(albedo, height, strength)
        if clear:
            assert not self.clear, name
            self.clear = (self.textures[TEXTURES[name]], clear)

    def glow(self, rgb, shine, solid=False):
        """Reserve a colour that shines by itself; returns its number."""
        self.fixed.append((tone(rgb), gives(solid, shine)))
        return COLOURS - len(self.fixed)

    def stamp(self, name, albedo=None, height=None, material=None, wall=None, wall_height=None, wall_mask=None,
              holes=None, glows=None, wall_glows=None, strength=.5):
        """A prop. albedo/height/material (HxW numbers of MATERIALS, -1 to leave,
        0 for air) make its cells; wall/wall_height/wall_mask what it paints on
        the wall; holes (HxW) open the wall. glows: HxW colour numbers from
        glow(), 0 for none, which replace the painted colour."""
        assert len(name) < 16
        cells = back = None
        if material is not None:
            material = np.asarray(material)
            cells = (self._add(albedo, height, strength, material > 0, 6.0), material, glows)
        if wall is not None or holes is not None:
            shape = np.shape(wall)[:2] if wall is not None else np.shape(holes)
            pic = self._add(wall, wall_height, strength, wall_mask, 3.0) if wall is not None else None
            back = (pic, wall_mask, holes, wall_glows, shape)
        self.stamps.append((name, cells, back))

    def write(self, path):
        t, g = common()
        k = COLOURS - OWN - len(self.fixed)
        relief = 2.2
        points, weights, spans = [], [], []
        at = 0
        for albedo, lx, ly, mask, weight in self.pictures:
            logs = np.log2(np.clip(albedo, DARKEST, 1)) * 16
            p = np.concatenate([logs, np.stack([lx, ly], -1) * relief], -1).reshape(-1, 5)
            points.append(p)
            weights.append(np.where(mask.reshape(-1), weight, 0))
            spans.append((at, albedo.shape[:2]))
            at += len(p)
        points = np.concatenate(points).astype(np.float32)
        weights = np.concatenate(weights).astype(np.float64)
        def colours(points, weights, k):
            centres = cluster(points, weights, k)
            # Neighbouring numbers should look alike, for whoever looks at a dump.
            return centres[np.argsort(centres[:, :3].sum(1))]

        own = [gives(1)] * k
        if self.clear:
            n, (solid, *shine) = self.clear
            inside = np.arange(spans[n][0], spans[n][0] + 65536)
            rest = np.delete(np.arange(at), inside)
            centres = colours(points[rest], weights[rest], k - CLEAR)
            clear = colours(points[inside], weights[inside], CLEAR)
            index = nearest(points, centres) + OWN
            which = nearest(points[inside], clear)
            index[inside] = which + OWN + k - CLEAR
            centres = np.concatenate([centres, clear])
            blocks = which.reshape(64, 4, 64, 4).transpose(0, 2, 1, 3).reshape(4096, 16)
            counts = np.stack([(blocks == i).sum(1) for i in range(CLEAR)], 1).astype(float)
            parts = [even(counts, v) for v in (solid, *shine)]
            own[k - CLEAR:] = [gives(s, (r / 31, g / 31, b / 31)) for s, r, g, b in zip(*parts)]
        else:
            centres = colours(points, weights, k)
            index = nearest(points, centres) + OWN
        lx, ly = np.zeros(COLOURS, np.int8), np.zeros(COLOURS, np.int8)
        for i in range(k):
            r, gr, b = (int(np.rint(WHITE / STEP + v)) * STEP for v in centres[i, :3])
            t[OWN + i] = r << 20 | gr << 10 | b | OPAQUE
            g[OWN + i] = own[i]
            lx[OWN + i], ly[OWN + i] = np.clip(np.rint(centres[i, 3:] / relief), -7, 7)
        for n, (tone_, gives_) in enumerate(self.fixed):
            t[COLOURS - 1 - n], g[COLOURS - 1 - n] = tone_, gives_

        # Match the new relief to ordinary pigments only. Clear colours carry
        # physical properties of their own and belong to the glass texture.
        for n, (wall, dx, dy) in self.wall_repaints.items():
            start, shape = spans[n]
            logs = np.log2(np.clip(wall, DARKEST, 1)) * 16
            paint = np.concatenate([logs, np.stack([dx, dy], -1) * relief], -1).reshape(-1, 5)
            ordinary = centres[:-CLEAR] if self.clear else centres
            index[start:start + len(paint)] = nearest(paint.astype(np.float32), ordinary) + OWN

        def picture(n):
            start, shape = spans[n]
            return index[start:start + shape[0] * shape[1]].reshape(shape)

        body = b''
        fixed = 4 * COLOURS * 2 + COLOURS * 2 + 1024 + 8 + 768 + 4 + 64 + 8

        def place(data):
            nonlocal body
            here = fixed + len(body)
            body += data + b'\0' * (-len(data) % 4)
            return here

        vista_at, vista_tones = 0, [0] * 256
        if self.vista is not None:
            pic, colours = vista_palette(self.vista)
            vista_tones = colours
            vista_at = place(pic.astype(np.uint8).tobytes())
        where = [0] * 16
        for slot, n in self.textures.items():
            # A byte per pixel, and the 256 colours it stands for. A texture that
            # uses more has its rarest ones replaced by the most similar of the rest.
            pic = picture(n)
            used, count = np.unique(pic, return_counts=True)
            keep = np.sort(used[np.argsort(-count, kind='stable')][:256])
            stand_in = np.arange(COLOURS)
            stand_in[used] = keep[nearest(centres[used - OWN], centres[keep - OWN])]
            stand_in[keep] = keep
            table = np.zeros(256, '<u2')
            table[:len(keep)] = keep
            where[slot] = place(table.tobytes() + np.searchsorted(keep, stand_in[pic]).astype(np.uint8).tobytes())
        records = b''
        for name, cells, back in self.stamps:
            cells_at = wall_at = 0
            shape = None
            if cells:
                n, material, glows = cells
                col = picture(n)
                if glows is not None:
                    col = np.where(np.asarray(glows) > 0, glows, col)
                cell = np.where(material > 0, material | col << 6, 0)
                cell = np.where(material == 0, HOLE, cell)
                shape = cell.shape
                cells_at = place(cell.astype('<u2').tobytes())
            if back:
                n, mask, holes, glows, shape2 = back
                col = np.zeros(shape2, int)
                if n is not None:
                    col = picture(n)
                    if glows is not None:
                        col = np.where(np.asarray(glows) > 0, glows, col)
                    if mask is not None:
                        col = np.where(mask, col, 0)
                if holes is not None:
                    col = np.where(holes, HOLE, col)
                assert shape in (None, shape2), name
                shape = shape2
                wall_at = place(col.astype('<u2').tobytes())
            records += struct.pack('<16s2h2i', name.encode(), shape[1], shape[0], cells_at, wall_at)
        list_at = place(records)
        head = b''.join(struct.pack('<I', v & 0xFFFFFFFF) for v in t)
        head += b''.join(struct.pack('<I', v & 0xFFFFFFFF) for v in g)
        head += lx.tobytes() + ly.tobytes()
        head += b''.join(struct.pack('<I', v) for v in vista_tones)
        head += struct.pack('<4H', *(int(round(v * 1024)) for v in self.ambient), 0)
        head += curve(self.exposure, self.grade).tobytes()
        head += struct.pack('<i16iii', vista_at, *where, len(self.stamps), list_at)
        assert len(head) == fixed, (len(head), fixed)
        open(path, 'wb').write(head + body)
        return len(head + body)


def vista_palette(rgb):
    """384 x 512 x 3 picture of light (0..1, as it should appear at exposure 1)
    to 256 tones and an index picture."""
    rgb = np.asarray(rgb, float)
    assert rgb.shape == (384, 512, 3)
    logs = (np.log2(np.clip(rgb, 1 / 256, 1)) * 16).reshape(-1, 3).astype(np.float32)
    centres = cluster(logs, np.ones(len(logs)), 256, 14)
    index = nearest(logs, centres).reshape(384, 512)
    full = (WHITE + LIGHT_FULL) // STEP
    tones = []
    for c in centres:
        r, g, b = (int(np.clip(np.rint(full + v), 0, 250)) * STEP for v in c)
        tones.append(r << 20 | g << 10 | b)
    return index, tones


def linear(srgb8):
    """8-bit picture values as painted on a screen to linear 0..1."""
    return (np.asarray(srgb8, float) / 255) ** 2.0
