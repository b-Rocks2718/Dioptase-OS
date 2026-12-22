"""Carving chambers out of solid rock: a small builder that writes the text
format tools/mklevel.c reads. Coordinates are cells of 1 m, x east, y north,
z up; ranges are given as low corner and high corner, the high one exclusive.

Materials: # ceramic (takes clefts), + light floor (takes clefts), % basalt,
= steel, L lamp, A amber lamp, C crystal, _ unmapped memory, X hazard stripes,
: grate, P pipes. Space is '.', glass '*'.
"""

SIDES = {"e": ("-x", 0, 1), "w": ("+x", 0, 0), "n": ("-y", 1, 1), "s": ("+y", 1, 0),
         "up": ("-z", 2, 1), "down": ("+z", 2, 0)}


# The way text runs on a wall seen while looking in each direction, and the
# side of the wall one sees.
READING = {"+x": (0, -1), "-x": (0, 1), "+y": (1, 0), "-y": (-1, 0)}
OPPOSITE = {"+x": "-x", "-x": "+x", "+y": "-y", "-y": "+y"}


class Chamber:
    def __init__(self, title, nx, ny, nz, rock="%", exposure=1.0, ambient=(0.010, 0.012, 0.014)):
        self.title = title
        self.n = (nx, ny, nz)
        self.cell = [[[rock] * nx for _ in range(ny)] for _ in range(nz)]
        self.lines = []
        self.head = ["title " + title, "exposure %g" % exposure, "ambient %g %g %g" % ambient]

    def fill(self, x0, y0, z0, x1, y1, z1, ch):
        """Set a box of cells to a material or to space."""
        for z in range(z0, z1):
            for y in range(y0, y1):
                for x in range(x0, x1):
                    if not (0 <= x < self.n[0] and 0 <= y < self.n[1] and 0 <= z < self.n[2]):
                        raise ValueError("%s: cell %d,%d,%d is outside" % (self.title, x, y, z))
                    self.cell[z][y][x] = ch

    def side(self, x0, y0, z0, x1, y1, z1, side, mat):
        """Cover one side of a box of space (n e s w up down) with a material."""
        face, a, high = SIDES[side]
        lo, hi = [x0, y0, z0], [x1, y1, z1]
        if high:
            lo[a], hi[a] = hi[a], hi[a] + 1
        else:
            lo[a], hi[a] = lo[a] - 1, lo[a]
        self.lines.append("paint %d %d %d %d %d %d %s %s" % (*lo, *hi, face, mat))

    def room(self, x0, y0, z0, x1, y1, z1, floor="%", ceil="%", walls="%", **sides):
        """Hollow out a box and cover its sides."""
        self.fill(x0, y0, z0, x1, y1, z1, ".")
        for s in SIDES:
            mat = sides.get(s, floor if s == "down" else ceil if s == "up" else walls)
            self.side(x0, y0, z0, x1, y1, z1, s, mat)

    def pane(self, x0, y0, z0, x1, y1, z1, frame="="):
        """A glass wall one cell thick, set in a frame of another material."""
        self.fill(x0, y0, z0, x1, y1, z1, "*")
        for s in SIDES:
            self.side(x0, y0, z0, x1, y1, z1, s, frame)

    def lamps(self, x0, y0, x1, y1, z, mat="L", face="down"):
        """Light tiles in the ceiling at height z (or in the floor)."""
        if face == "down":
            self.lines.append("paint %d %d %d %d %d %d -z %s" % (x0, y0, z, x1, y1, z + 1, mat))
        else:
            self.lines.append("paint %d %d %d %d %d %d +z %s" % (x0, y0, z - 1, x1, y1, z, mat))

    def steps(self, x0, y0, x1, y1, z0, z1, ch):
        """Raise the floor: fill a block from z0 up to z1."""
        self.fill(x0, y0, z0, x1, y1, z1, ch)

    def write(self, look, x, y, z, text, scale=1, ink="", sig=""):
        """Letters on the wall one sees when looking along `look`; x, y, z is
        the lower left corner of the first one, as the reader sees it. The
        value of signal `sig` is added to every letter."""
        dx, dy = READING[look]
        for ch in text.upper():
            if ch != " ":
                # Pictures are placed by their middle, where a letter 7 texels
                # wide and 10 high has its own.
                a = 3.5 / 32 * scale
                self.lines.append("decal %s %d %g %g %g scale=%d%s%s" % (
                    look, ord(ch), x + dx * a, y + dy * a, z + 5 / 32 * scale, scale,
                    " ink=" + ink if ink else "", " sig=" + sig if sig else ""))
            x += dx * 0.25 * scale
            y += dy * 0.25 * scale

    def write_floor(self, look, x, y, z, text, scale=1, ink=""):
        """Letters on the floor for somebody who walks along `look`."""
        dx, dy = READING[look]
        ux, uy = {"+x": (1, 0), "-x": (-1, 0), "+y": (0, 1), "-y": (0, -1)}[look]
        for ch in text.upper():
            if ch != " ":
                a, b = 3.5 / 32 * scale, 5 / 32 * scale
                self.lines.append("decal -z %d %g %g %g rot=%d scale=%d%s" % (
                    ord(ch), x + dx * a + ux * b, y + dy * a + uy * b, z,
                    {"+y": 0, "-x": 1, "-y": 2, "+x": 3}[look], scale, " ink=" + ink if ink else ""))
            x += dx * 0.25 * scale
            y += dy * 0.25 * scale

    def sign(self, look, x, y, z, number, title, icons=(), ink="CCC", count=""):
        """A lit panel, 2 m square, with the chamber's number, its title below,
        and up to two rows of three pictures beside it. x, y, z is the lower
        left corner of the panel as the reader sees it, in whole cells. The
        value of signal `count` is added to the number."""
        dx, dy = READING[look]
        face = OPPOSITE[look]
        a = 0 if dx == 0 else 1
        lo, hi = [min(x, x + 2 * dx), min(y, y + 2 * dy), z], [max(x, x + 2 * dx), max(y, y + 2 * dy), z + 2]
        if look[0] == "+":
            hi[a] = lo[a] + 1
        else:
            hi[a] = lo[a]
            lo[a] -= 1
        self.lines.append("paint %d %d %d %d %d %d %s L" % (*lo, *hi, face))
        for i, digit in enumerate("%02d" % number):
            along = 0.0625 + i
            self.write(look, x + dx * along, y + dy * along, z + 0.375, digit, 4, "111", count if i else "")
        self.write(look, x + dx * 0.0625, y + dy * 0.0625, z - 0.4375, title, 1, ink)
        for i, pic in enumerate(icons):
            along = 2.75 + (i % 3) * 1.1
            self.lines.append("decal %s %d %g %g %g" % (look, pic, x + dx * along, y + dy * along, z + 1.5 - (i // 3) * 1.1))

    def add(self, text):
        """Objects, decals and other directives, one a line, as mklevel reads them."""
        self.lines += [s.strip() for s in text.strip().split("\n") if s.strip()]

    def text(self):
        out = list(self.head)
        nx, ny, nz = self.n
        for z in range(nz):
            out += ["", "layer %d" % z]
            for y in reversed(range(ny)):
                out.append("".join(self.cell[z][y]))
        return "\n".join(out + [""] + self.lines) + "\n"
