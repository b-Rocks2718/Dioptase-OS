"""Carving places out of solid rock: a small builder that writes the text
format tools/mklevel.c reads. Coordinates are cells of 1 m, x east, y north,
z up; ranges are given as low corner and high corner, the high one exclusive.

What fills a cell or covers a wall is the name of a material in materials.py, or
one of the short names of NICK. Space is '.', glass '*', bars '|'.
"""
import json
import os

import font
import logbook
from materials import MATERIALS

HERE = os.path.dirname(os.path.abspath(__file__))

NICK = {"#": "plain", "+": "floor", "%": "basalt", "=": "steel", "L": "lamp", "A": "amber", "C": "crystal",
        "_": "void", "X": "hazard", ":": "grate", "P": "pipes"}
SPACES = {".": "..", "*": "**", "|": "||"}
MAX_MATS = 40                        # as in level_format.h, number 0 not used

SIDES = {"e": ("-x", 0, 1), "w": ("+x", 0, 0), "n": ("-y", 1, 1), "s": ("+y", 1, 0),
         "up": ("-z", 2, 1), "down": ("+z", 2, 0)}

# The way text runs on a wall seen while looking in each direction, and the
# side of the wall one sees.
READING = {"+x": (0, -1), "-x": (0, 1), "+y": (1, 0), "-y": (-1, 0)}
OPPOSITE = {"+x": "-x", "-x": "+x", "+y": "-y", "-y": "+y", "+z": "-z", "-z": "+z"}


def numbers(v):
    """Use the comma-separated vector notation shared by material directives."""
    return ",".join("%g" % x for x in v)


class Place:
    """A region: a block of rock, `n` cells large, to be hollowed out.

    plumb is the direction that is up for everybody, or "own". detail is the
    density of ordinary walls: -1 halves their texels, for huge halls."""

    building = None                      # name of the region being built; regions.py sets it

    def __init__(self, title, nx, ny, nz, rock="basalt", exposure=1.0, ambient=(0.010, 0.012, 0.014), plumb="+z", detail=0):
        """Begin with solid rock so every uncarved cell seals the region."""
        self.title = title
        self.region = Place.building
        self.n = (nx, ny, nz)
        self.cell = [[[NICK.get(rock, rock)] * nx for _ in range(ny)] for _ in range(nz)]
        self.lines = []
        self.head = ["title " + title, "size %d %d %d" % self.n, "exposure %g" % exposure,
                     "ambient %g %g %g" % tuple(ambient), "detail %d" % detail, "plumb " + plumb]
        self.used = {}

    # ---- stone and space

    def number(self, name):
        """The number a material has in this region."""
        name = NICK.get(name, name)
        if name not in MATERIALS:
            raise ValueError("%s: there is no material \"%s\" in materials.py" % (self.title, name))
        if name not in self.used:
            if len(self.used) == MAX_MATS - 1:
                raise ValueError("%s: more than %d materials" % (self.title, MAX_MATS - 1))
            self.used[name] = len(self.used) + 1
        return self.used[name]

    def fill(self, x0, y0, z0, x1, y1, z1, what):
        """Set a box of cells to a material or to space."""
        if what not in SPACES:
            self.number(what)
            what = NICK.get(what, what)
        for z in range(z0, z1):
            for y in range(y0, y1):
                for x in range(x0, x1):
                    if not (0 <= x < self.n[0] and 0 <= y < self.n[1] and 0 <= z < self.n[2]):
                        raise ValueError("%s: cell %d,%d,%d is outside" % (self.title, x, y, z))
                    self.cell[z][y][x] = what

    def paint(self, x0, y0, z0, x1, y1, z1, face, mat):
        """Cover the sides of solid cells that show in direction `face`."""
        self.lines.append("paint %d %d %d %d %d %d %s %d" % (x0, y0, z0, x1, y1, z1, face, self.number(mat)))

    def side(self, x0, y0, z0, x1, y1, z1, side, mat):
        """Cover one side of a box of space (n e s w up down) with a material."""
        face, a, high = SIDES[side]
        lo, hi = [x0, y0, z0], [x1, y1, z1]
        if high:
            lo[a], hi[a] = hi[a], hi[a] + 1
        else:
            lo[a], hi[a] = lo[a] - 1, lo[a]
        self.paint(*lo, *hi, face, mat)

    def room(self, x0, y0, z0, x1, y1, z1, floor="%", ceil="%", walls="%", **sides):
        """Hollow out a box and cover its sides."""
        self.fill(x0, y0, z0, x1, y1, z1, ".")
        for s in SIDES:
            mat = sides.get(s, floor if s == "down" else ceil if s == "up" else walls)
            self.side(x0, y0, z0, x1, y1, z1, s, mat)

    def pane(self, x0, y0, z0, x1, y1, z1, frame="=", what="*"):
        """A glass wall one cell thick, set in a frame of another material."""
        self.fill(x0, y0, z0, x1, y1, z1, what)
        for s in SIDES:
            self.side(x0, y0, z0, x1, y1, z1, s, frame)

    def lamps(self, x0, y0, x1, y1, z, mat="L", face="down"):
        """Light tiles in the ceiling at height z (or in the floor)."""
        if face == "down":
            self.paint(x0, y0, z, x1, y1, z + 1, "-z", mat)
        else:
            self.paint(x0, y0, z - 1, x1, y1, z, "+z", mat)

    # ---- writing

    def write(self, look, x, y, z, text, scale=1, ink="", sig="", face=""):
        """Write from the lower left as seen looking along look. A signal adds
        to the letter index. The larger wall faces are twice the old cap height."""
        dx, dy = READING[look]
        middle, baseline, advance = font.metrics(face, ink)
        for ch in text if face else text.upper():
            if ch != " ":
                along = middle / 32 * scale
                self.lines.append("decal %s %d %g %g %g scale=%g%s%s" % (
                    look, font.decal(ch, face), x + dx * along, y + dy * along, z + baseline / 32 * scale, scale,
                    " ink=" + ink if ink else "", " sig=" + sig if sig else ""))
            x += dx * advance / 32 * scale
            y += dy * advance / 32 * scale

    def write_floor(self, look, x, y, z, text, scale=1, ink="", face=""):
        """Use the same spacing as a wall for a reader walking along look."""
        dx, dy = READING[look]
        ux, uy = {"+x": (1, 0), "-x": (-1, 0), "+y": (0, 1), "-y": (0, -1)}[look]
        middle, baseline, advance = font.metrics(face, ink)
        for ch in text if face else text.upper():
            if ch != " ":
                a, b = middle / 32 * scale, baseline / 32 * scale
                self.lines.append("decal -z %d %g %g %g rot=%d scale=%g%s" % (
                    font.decal(ch, face), x + dx * a + ux * b, y + dy * a + uy * b, z,
                    {"+y": 0, "-x": 1, "-y": 2, "+x": 3}[look], scale, " ink=" + ink if ink else ""))
            x += dx * advance / 32 * scale
            y += dy * advance / 32 * scale

    def sign(self, look, x, y, z, number, title, icons=(), ink=None, count="", face=""):
        """A lit 2 m square number panel, title and two rows of three icons.
        Place its lower left corner in whole cells. The signal count advances
        the units digit. Face can be hotel, station, kernel or the original "".
        Omit ink to use the face's own colours."""
        dx, dy = READING[look]
        a = 0 if dx == 0 else 1
        lo, hi = [min(x, x + 2 * dx), min(y, y + 2 * dy), z], [max(x, x + 2 * dx), max(y, y + 2 * dy), z + 2]
        if look[0] == "+":
            hi[a] = lo[a] + 1
        else:
            hi[a] = lo[a]
            lo[a] -= 1
        self.paint(*lo, *hi, OPPOSITE[look], "lamp")
        number_ink = "" if face in ("hotel", "station") else "111"
        for i, digit in enumerate("%02d" % number):
            along = (0 if face else 0.0625) + i
            self.write(look, x + dx * along, y + dy * along, z + 0.375, digit, 2 if face else 4,
                       number_ink, count if i else "", face)
        if ink is None:
            ink = "" if face else "CCC"
        self.write(look, x + dx * 0.0625, y + dy * 0.0625, z - 0.4375, title, .5 if face else 1, ink, face=face)
        for i, pic in enumerate(icons):
            along = 2.75 + (i % 3) * 1.1
            self.lines.append("decal %s %d %g %g %g" % (look, pic, x + dx * along, y + dy * along, z + 1.5 - (i // 3) * 1.1))

    # ---- the story

    def known(self, signal, region, bit=1):
        """A signal that is on once something has happened in a region: 1 its end was
        reached, 2 its line of the log found, 3 its keepsake taken (MEMORY_* of
        world.h, as numbers of bits from 1)."""
        self.lines.append("logic at=1,1,1 p0=7 p4=%d p5=@%s+1 id=%s" % (bit, region, signal))

    def log(self, look, x, y, z, reach=3.5):
        """The line of the machine's log that belongs to this region (logbook.py) on
        a piece of wall 3 m wide and 1 m high; x, y, z is its lower left corner as
        seen looking along look. Whoever comes within `reach` metres has read it."""
        if any(v != int(v) for v in (x, y, z)):
            raise ValueError("%s: a line of the log needs whole metres, not %g,%g,%g" % (self.title, x, y, z))
        (time, text), = logbook.at(self.region)
        dx, dy = READING[look]
        a = 0 if dx == 0 else 1
        lo, hi = [min(x, x + 3 * dx), min(y, y + 3 * dy), z], [max(x, x + 3 * dx), max(y, y + 3 * dy), z + 1]
        if look[0] == "+":
            hi[a] = lo[a] + 1
        else:
            hi[a] = lo[a]
            lo[a] -= 1
        self.paint(*lo, *hi, OPPOSITE[look], "log_slate")
        for i, row in enumerate(logbook.rows(time, text, 22)):
            self.write(look, x + dx * .15, y + dy * .15, z + .74 - i * .19, row, .5, "5A6" if i == 0 else "BFC")
        ahead = {"+x": (-1, 0), "-x": (1, 0), "+y": (0, -1), "-y": (0, 1)}[look]
        size = (reach, 3) if dx == 0 else (3, reach)
        at = (x + dx * 1.5 + ahead[0] * reach / 2, y + dy * 1.5 + ahead[1] * reach / 2)
        self.add("""
logic at=1,1,1 p0=7 p4=2 p5=@%s+1 id=logged
trigger at=%g,%g,%g size=%g,%g,3 in=!logged ev=40 id=before
logic at=1,1,1 in=before p0=1 p4=2
""" % (self.region, *at, max(z - 1.5, 0), *size))

    def keep(self, name, x, y, z, yaw=0, more=""):
        """A small thing somebody can take along: a model of props.py by its name."""
        self.lines.append(("keep at=%g,%g,%g p0=%d p1=%g size=.5,.5,.5 ev=41 %s" % (x, y, z, self.model(name) + 1, yaw, more)).strip())

    # ---- everything else

    def model(self, name):
        """The number of a model of props.py."""
        with open(os.path.join(HERE, "props.json")) as f:
            known = json.load(f)
        if name not in known:
            raise ValueError("%s: there is no prop \"%s\"; run tools/props.py" % (self.title, name))
        return known[name]["number"]

    def prop(self, name, x, y, z, yaw=0, more=""):
        """A model of props.py that stands at a place and looks along yaw."""
        self.lines.append(("prop at=%g,%g,%g p0=%d p1=%g %s" % (x, y, z, self.model(name) + 1, yaw, more)).strip())

    def sky(self, number, zenith, horizon, sun=None):
        """What is behind windows of the material `sky`: painted sky `number`, and
        its light. sun: (way to it, colour, radius in degrees)."""
        self.head.append("sky %d %s %s" % (number, " ".join("%g" % v for v in zenith), " ".join("%g" % v for v in horizon)))
        if sun:
            self.head.append("sun %s %s %g" % (" ".join("%g" % v for v in sun[0]), " ".join("%g" % v for v in sun[1]), sun[2]))

    def sky_turns(self, axis, speed):
        """The painted sky turns about an axis (+x .. -z), degrees a second."""
        self.head.append("turn %s %g" % (axis, speed))

    def lit_by(self, signal):
        """The signal that switches to the second set of lamps."""
        self.head.append("lit " + signal)

    def add(self, text):
        """Objects, decals and other directives, one a line, as mklevel reads them."""
        self.lines += [s.strip() for s in text.strip().split("\n") if s.strip()]

    def materials(self):
        """The lines that describe the materials used."""
        with open(os.path.join(HERE, "walls.json")) as f:
            pictures = json.load(f)
        out = []
        for name, i in self.used.items():
            m = MATERIALS[name]
            if m.tex not in pictures:
                raise ValueError("material %s: no texture %s; run tools/gentex.py" % (name, m.tex))
            p = pictures[m.tex]
            refl = m.refl or [c ** 1.7 for c in p["mean"]]
            out.append("mat %d tex=%d dens=%d kind=%d cut=%d self=%d refl=%s emit=%s%s" % (
                i, p["number"], m.dens, m.kind, m.cut, m.self, numbers(refl), numbers(m.emit),
                " emit2=" + numbers(m.emit2) if m.emit2 is not None else ""))
        return out

    def text(self):
        """Number materials before emitting the map, north row first on each layer."""
        nx, ny, nz = self.n
        rows = []
        for z in range(nz):
            rows += ["", "layer %d" % z]
            for y in reversed(range(ny)):
                rows.append("".join(SPACES[c] if c in SPACES else "%02X" % self.number(c) for c in self.cell[z][y]))
        return "\n".join(self.head + [""] + self.materials() + rows + [""] + self.lines) + "\n"
