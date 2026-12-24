"""Draws maps of strata (land.h explains the characters and thing.h the things).

A map is built from big strokes to small ones: caves and tunnels carved out of
the ground, seams of coal and earth, rooms drawn as text, then things and props.
Everything is counted in characters of 16 x 16 cells from the upper left; a
picture on the screen shows 20 x 14.7 of them. tools/map1.py is an example.

  m = Map('The Cinder Galleries', 128, 96)
  m.cave(20, 12, 9, 5)                          an ellipse of space
  m.tunnel([(20, 12), (34, 15), (40, 15)], 2)   a way of that radius along points
  m.seam([(5, 30), (60, 34)], 1.5, 'c')         turns ground into other ground
  m.box(44, 8, 18, 10, ',')                     a rectangle
  m.draw(44, 8, '''...''', A=('altar', 1))      a room as text
  m.thing('foe', 30, 14, 'drip')
  m.dress(7, floors='clutter-a clutter-c', ceilings='hang-a', walls='decor-a decor-b')
  m.save(1)

In drawings '?' leaves what is there and ' (an apostrophe) stands for space that
is open to the far view, which is a blank in the map itself. A capital or small
letter given as a keyword is replaced by the space around it, and its thing is
placed there; a list of tuples places several. Characters that already mean a
material can be used as names, too, but only where the drawing means the thing.
"""
import math
import os
import random

GROUND = set('#Hdcis%')
NATURAL = GROUND | set('nqbzpy')
BUILT = set('BWMX=-r|GCTIO12345678^vxh')
SPACE = set('.,; ')
FILLED = set('~otalgwfkmu')
TILE = 16
STATIC = ('stamp', 'stampm', 'hang', 'wall', 'light', 'spot')
THINGS, LIVE = 512, 320
SAYS, SAY_LINES = 8192, 128
# What may stand in a wall, besides the eye behind iron of stratum 5.
INSIDE = ('vent', 'arena', 'door', 'brawl', 'bars', 'drain', 'zone', 'frame', 'sign', 'pipe', 'plug', 'pool', 'meadow', 'mirror', 'warm', 'chord',
          'beads')

here = os.path.dirname(os.path.abspath(__file__))


class Map:
    def __init__(self, name, w, h, fill='#', seed=1):
        self.name, self.w, self.h = name, w, h
        self.grid = [[fill] * w for _ in range(h)]
        self.things = []
        self.says = []
        self.advised = []
        self.random = random.Random(seed)

    # ---- Characters ----

    def at(self, x, y):
        x, y = int(x), int(y)
        return self.grid[y][x] if 0 <= x < self.w and 0 <= y < self.h else 'H'

    def put(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.grid[y][x] = c

    def box(self, x, y, w, h, c):
        """Fill a rectangle, whatever is there."""
        for j in range(y, y + h):
            for i in range(x, x + w):
                self.put(i, j, c)

    def cave(self, x, y, rx, ry, c='.', only=None):
        """An ellipse around (x, y)."""
        for j in range(int(y - ry) - 1, int(y + ry) + 2):
            for i in range(int(x - rx) - 1, int(x + rx) + 2):
                if ((i + .5 - x) / rx) ** 2 + ((j + .5 - y) / ry) ** 2 <= 1 and (only is None or self.at(i, j) in only):
                    self.put(i, j, c)

    def tunnel(self, points, r, c='.', only=None):
        """Space along a line through the points; r may change from one to the
        next: (x, y, r)."""
        for a, b in zip(points, points[1:]):
            n = max(1, int(math.dist(a[:2], b[:2]) * 3))
            for k in range(n + 1):
                t = k / n
                ra, rb = (a[2] if len(a) > 2 else r), (b[2] if len(b) > 2 else r)
                rr = ra + (rb - ra) * t
                self.cave(a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, rr, rr, c, only)

    def seam(self, points, r, c):
        """The same, but only where there is ground: a vein of something."""
        self.tunnel(points, r, c, GROUND)

    def under(self, x, y):
        """What kind of space surrounds a place."""
        for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1), (-1, -1), (1, -1), (-2, 0), (2, 0), (0, -2)):
            c = self.at(x + dx, y + dy)
            if c in SPACE or c in FILLED:
                return c
        return '.'

    def draw(self, x, y, art, **names):
        """A room as text; its upper left corner is at (x, y)."""
        rows = art.strip('\n').split('\n')
        marks = []
        for j, row in enumerate(rows):
            for i, c in enumerate(row):
                if c == '?':
                    continue
                if c in names:
                    marks.append((x + i, y + j, names[c]))
                    c = '.'
                    self.put(x + i, y + j, None)
                    continue
                if c == "'":
                    c = ' '
                elif c not in NATURAL and c not in BUILT and c not in SPACE and c not in FILLED:
                    raise ValueError(f'{self.name}: "{c}" in a drawing at {x + i}, {y + j} means nothing')
                self.put(x + i, y + j, c)
        for mx, my, what in marks:
            around = [self.at(mx + dx, my + dy) for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1), (-1, -1), (1, -1), (-2, 0), (2, 0), (0, -2))]
            self.put(mx, my, next((c for c in around if c and (c in SPACE or c in FILLED)), '.'))
            for t in what if isinstance(what, list) else [what]:
                self.thing(t[0], mx + .5, my + .5, *t[1:])

    # ---- Things ----

    def thing(self, kind, x, y, *args):
        """At (x, y): the ground below it, or the ceiling above, is found by the
        game."""
        self.things.append((kind, x, y, args))

    def say(self, name, *lines):
        """What Wick is told when he looks at something: at a stamp or a creature of that
        name, at a thing of that kind, or at a place to which 'spot' has given it (sight.h).
        Of several lines one place after the other has the next. At most 120 letters each:
        two rows on the screen."""
        for text in lines:
            if len(text) > 120:
                raise ValueError(f'{self.name}: more than two rows about {name}: {text}')
            self.says.append((name, text))

    def advice(self, *lines):
        """What Marl answers to whoever asks on the map (draught_advice), for each goal, in their order. The first
        sentence says what comes next and where; the others, how it is done, are kept for whoever asks again. Things are
        named as they look, and keys only where nobody would think of them; how a great one is beaten is never told; and
        it must be true for somebody who has not been there yet. Several for one goal, in brackets: the stratum itself
        knows when each but the first is true (land_says, draught_stays)."""
        self.advised = [[text] if isinstance(text, str) else list(text) for text in lines]
        for text in sum(self.advised, []):
            if len(text) > 120:
                raise ValueError(f'{self.name}: more than two rows of advice, {len(text)} letters: {text}')

    def pillar(self, x, top, floor, kind='pillar'):
        """A column of three kinds of pieces from the first open row to the first
        solid one, against the wall. x is its middle."""
        y0, y1 = top * TILE, floor * TILE
        self.thing('wall', x, (y0 + 8) / TILE, kind + '-top')
        self.thing('wall', x, (y1 - 6) / TILE, kind + '-foot')
        y = y1 - 12 - 16
        while y - 16 > y0 + 8:
            self.thing('wall', x, y / TILE, kind + '-mid')
            y -= 32

    def row(self, y, xs, name, kind='wall'):
        """The same prop several times beside each other."""
        for x in xs:
            self.thing(kind, x, y, name)

    def busy(self, x, y, r):
        return any(abs(t[1] - x) < r and abs(t[2] - y) < 3.2 for t in self.things)

    def is_open(self, x, y):
        return self.at(x, y) in SPACE

    def rarest(self, rnd, x, y, names):
        """Which of these to hang here: one that has been used least so far, and is not
        in sight of its like. `name*2` hangs at most twice in the whole map. None if
        there is none."""
        best, least = None, 0
        for name in rnd.sample(names, len(names)):
            name, _, most = name.partition('*')
            same = [t for t in self.things if t[3] and t[3][-1] == name]
            if most and len(same) >= int(most):
                continue
            near = min((abs(t[1] - x) + 1.4 * abs(t[2] - y) for t in same), default=99)
            cost = len(same) * 10 + max(0, 30 - near)
            if best is None or cost < least:
                best, least = name, cost
        return best

    def free(self, x, y):
        """A place that the dressing leaves free although nothing is there."""
        self.thing('free', x, y)

    def dress(self, seed, floors='', ceilings='', walls='', density=.5, area=None, kinds=SPACE, even=False):
        """Scatter props where there is room: names separated by blanks. area is
        (x0, y0, x1, y1). Nothing comes close to what is there already. `even`: what
        hangs on the walls is chosen by rarest() instead of blindly."""
        rnd = random.Random(seed)
        x0, y0, x1, y1 = area or (1, 1, self.w - 1, self.h - 1)
        floors, ceilings, walls = floors.split(), ceilings.split(), walls.split()
        places = [(x, y) for y in range(y0, y1) for x in range(x0, x1) if self.at(x, y) in kinds]
        rnd.shuffle(places)
        for x, y in places:
            if rnd.random() > density or self.busy(x + .5, y + .5, 3.4):
                continue
            if floors and all(self.at(x + i, y + 1) in GROUND | set('BWMX=-') and self.is_open(x + i, y) for i in (-1, 0, 1)) and self.is_open(x, y - 1):
                self.thing('stamp' if rnd.random() < .5 else 'stampm', x + .5, y + .5, rnd.choice(floors))
            elif ceilings and all(self.at(x + i, y - 1) in GROUND | set('BWMX') and self.is_open(x + i, y) for i in (-1, 0, 1)) and all(self.is_open(x, y + k) for k in range(1, 7)):
                self.thing('hang', x + .5, y + .5, rnd.choice(ceilings))
            elif walls and all(self.is_open(x + i, y + j) and self.at(x + i, y + j) != ' ' for i in (-2, -1, 0, 1, 2) for j in (-1, 0, 1)) and rnd.random() < .3:
                name = self.rarest(rnd, x, y, walls) if even else rnd.choice(walls)
                if name:
                    self.thing('wall', x + .5, y + .5, name)

    # ---- At the end ----

    def check(self):
        live = [t for t in self.things if t[0] not in STATIC]
        if len(live) > LIVE:
            raise ValueError(f'{self.name}: {len(live)} things that do something, {LIVE} at most')
        if len(self.things) > THINGS:
            raise ValueError(f'{self.name}: {len(self.things)} things, {THINGS} at most')
        # A goal at the corner of a brawl is about that (draught.h), and rooms have round corners.
        corners = {(t[1], t[2]) for t in self.things if t[0] == 'brawl'}
        for kind, x, y, args in live:
            if self.at(x, y) in GROUND | set('BWMX') and kind not in INSIDE and args[:1] != ('white',) and not (kind == 'goal' and (x, y) in corners):
                print(f'{self.name}: {kind} {args} at {x}, {y} stands inside "{self.at(x, y)}"')
        there = [args[-1] if kind in ('wall', 'hang', 'stamp', 'stampm') else args[0] if kind in ('foe', 'spot') else kind
                 for kind, _, _, args in self.things]
        # Doors of a stratum's own can have lines, too, by the first signal that they wait for: slab-28.
        there += [f'{kind}-{[a for a in args if isinstance(a, int)][0]}' for kind, _, _, args in live if any(isinstance(a, int) for a in args)]
        for name in {s for s, _ in self.says}:
            lines = sum(s == name for s, _ in self.says)
            if there.count(name) < lines:
                print(f'{self.name}: {lines} lines about {name}, which is there {there.count(name)} times')
        goals = sum(t[0] == 'goal' for t in self.things)
        if self.advised and len(self.advised) != goals:
            raise ValueError(f'{self.name}: advice for {len(self.advised)} goals, and there are {goals}')
        if len(self.lines()) >= SAYS or len(self.says) + sum(map(len, self.advised)) > SAY_LINES:
            raise ValueError(f'{self.name}: more than {SAYS} letters or {SAY_LINES} lines about things and goals')

    def lines(self):
        """All that is told, as text."""
        about = self.says + [(f'goal-{n}', text) for n, texts in enumerate(self.advised) for text in texts]
        return ''.join(f'say {what} {text}\n' for what, text in about)

    def text(self):
        rows = [''.join(r) for r in self.grid]
        live = [t for t in self.things if t[0] not in STATIC]
        rest = [t for t in self.things if t[0] in STATIC]
        out = [f'name {self.name}', f'size {self.w} {self.h}', 'grid', *rows, 'things']
        for kind, x, y, args in live + rest:
            out.append(' '.join([kind, f'{x:.1f}', f'{y:.1f}', *map(str, args)]))
        return '\n'.join(out) + '\n' + self.lines()

    def save(self, n):
        self.things = [t for t in self.things if t[0] != 'free']
        self.check()
        path = os.path.join(here, '..', 'data', f'{n}.map')
        open(path, 'w').write(self.text())
        print(f'{os.path.relpath(path)}: {self.w} x {self.h}, {len(self.things)} things')
