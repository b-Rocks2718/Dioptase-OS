"""Small reliefs for the Cinder Galleries, Rootwell, Cistern and common things.

Pigments are hex swatches in display space. A leading ! reserves a self-lit
colour. The height of a stroke is measured above the underlying volumes.
No incident light is baked into either the colour or the mask.
"""
from math import cos, sin
from pathlib import Path

from packfig import Figures
import numpy as np
from PIL import Image, ImageDraw
from paint import curve

# Coal, leather, metal, enamel and bone can all be shared by different creatures.
INK, CHAR, FLINT, IRON, TIN = '353348', '504d60', '69667b', '9293a0', 'c2c5c0'
BARK, WOOD, WHEAT, RUST, RED = '794d40', 'b8794a', 'e7b372', '9d4a3c', 'df5240'
COPPER, GOLD, CREAM = 'be8048', 'f0b34d', 'ffe1a2'
FIRE, COAL, HOT = '!ffa037', '!ef5232', '!ffe495'


def point(x, y, r, t):
    """Round a point on a rim once, so the spoke meets its rivet."""
    return round(x+r*cos(t)), round(y+r*sin(t))


def edge(mask, limit):
    """Bevel small forms using distance to air, including holes and page edges.
    Alternate axial and diagonal cuts so even a narrow ear gets a rounded lip.
    """
    inside = mask
    dist = np.zeros(mask.shape)
    for j in range(limit):
        if not inside.any():
            break
        dist += inside
        pad = np.pad(inside, 1)
        inside = (inside & pad[1:-1, :-2] & pad[1:-1, 2:] & pad[2:, 1:-1] & pad[:-2, 1:-1])
        if j%3 != 1:
            inside &= pad[2:, 2:] & pad[2:, :-2] & pad[:-2, :-2] & pad[:-2, 2:]
    return dist


class Part:
    """An indexed pigment drawing laid over a separate, continuous relief."""

    def __init__(self, spec, depth, weight, strength):
        """A blank page covers exactly the rectangle in the game manifest."""
        self.w, self.h, self.joint = spec
        self.img = Image.new('I', (self.w, self.h))
        self.draw = ImageDraw.Draw(self.img)
        self.paints = {}
        self.y, self.x = np.mgrid[:self.h, :self.w]
        self.height = np.zeros((self.h, self.w))
        self.depth, self.weight, self.strength = depth, weight, strength

    def ink(self, c, z):
        """None pierces the part, including its height field."""
        if c is None:
            return 0
        return self.paints.setdefault((c, z), len(self.paints)+1)

    def poly(self, pts, c, z=0):
        """Lay in a closed silhouette or an inset facet."""
        self.draw.polygon(pts, self.ink(c, z))

    def box(self, xy, c, z=0):
        """The lower and right edges of a plate are inclusive."""
        self.draw.rectangle(xy, self.ink(c, z))

    def oval(self, xy, c, z=0):
        """Fill the ellipse inscribed in a box."""
        self.draw.ellipse(xy, self.ink(c, z))

    def dot(self, x, y, r, c, z=0):
        """Set a round pin or a single stud."""
        if r > 0:
            self.oval((x-r, y-r, x+r, y+r), c, z)
        else:
            self.draw.point((x, y), self.ink(c, z))

    def ring(self, x, y, r, c, z=0, w=2):
        """Leave the inner material of a circular boss intact."""
        self.arc((x-r, y-r, x+r, y+r), 0, 360, c, z, w)

    def arc(self, xy, start, end, c, z=0, w=2):
        """Angles run clockwise from the horizontal."""
        self.draw.arc(xy, start, end, self.ink(c, z), w)

    def line(self, pts, c, z=0, w=2):
        """An articulated strip with rounded joins and stout bearing ends."""
        self.draw.line(pts, self.ink(c, z), w, joint='curve')
        if w >= 3:
            for x, y in (pts[0], pts[-1]):
                self.dot(x, y, (w-1)//2, c, z)

    def bow(self, pts, c, z=0, w=2):
        """Bend a strip along a quadratic or cubic spine."""
        self.line(curve(pts, 48 if self.w > 64 else 20), c, z, w)

    def diamond(self, x, y, rx, ry, c, z=0):
        """Set a pointed enamel or glass inlay."""
        self.poly([(x-rx, y), (x, y-ry), (x+rx, y), (x, y+ry)], c, z)

    def swell(self, x, y, rx, ry, h, slope=0):
        """Add a half ellipsoid, optionally sheared along the long axis."""
        u = self.x-x
        v = self.y-y-u*slope
        self.height += h*np.sqrt(np.maximum(0, 1-(u/rx)**2-(v/ry)**2))

    def mask(self):
        """Remember the current silhouette before applying a pattern."""
        return np.asarray(self.img) != 0

    def trim(self, outline):
        """Clip any excess ornament back to its unadorned silhouette."""
        self.img.paste(0, (0, 0, self.w, self.h), Image.fromarray(~outline))

    def cast(self, f, name):
        """Lay the height of each incision on the mass and roll the outer edge.
        Soften the normals by a fraction of a pixel without blurring the pigment.
        """
        index = np.asarray(self.img)
        # Slot zero belongs only to cutouts. Real ink at zero relief is opaque.
        colours, z = zip((INK, 0), *self.paints)
        table = np.array([list(bytes.fromhex(c.lstrip('!'))) for c in colours], float)
        glows = np.array([c.startswith('!') for c in colours])[index]
        mask = index != 0
        if not mask.any():
            raise ValueError(f'{name} has no painted cells')
        relief = self.height + np.asarray(z)[index]
        d = edge(mask, 6)
        z = np.where(mask, relief + self.depth*np.sqrt(d/6), 0)
        pad = np.pad(z, 1, mode='edge')
        h = .6*z + .1*(pad[1:-1, :-2]+pad[1:-1, 2:]+pad[2:, 1:-1]+pad[:-2, 1:-1])
        f.part(name, (table[index]/255)**2, h, mask, self.joint,
               strength=self.strength, glow=glows, weight=self.weight)


class Studio:
    """Build parts in drawing order, then emit them in the game's original order."""

    def __init__(self, name):
        """Read the game's pivot coordinates directly from the shared manifest."""
        self.name = str(name)
        self.spec = {}
        self.parts = {}
        source = Path(__file__).parent / 'parts' / (self.name+'.txt')
        for line in source.read_text().splitlines():
            if line.strip() and not line.lstrip().startswith('#'):
                n, w, h, x, y, _ = line.split(None, 5)
                self.spec[n] = int(w), int(h), (int(x), int(y))

    def part(self, name, depth=3, weight=1, strength=.48):
        """Depth controls the edge bevel. Faces receive extra palette weight."""
        if name in self.parts:
            raise ValueError(f'{self.name} paints {name} twice')
        a = Part(self.spec[name], depth, weight, strength)
        self.parts[name] = a
        return a

    def write(self):
        """A missing part would renumber later parts. Reject the entire draft."""
        missing = self.spec.keys()-self.parts.keys()
        if missing:
            raise ValueError(f'Incomplete figure set {self.name}, missing {sorted(missing)}')
        f = Figures(self.name)
        for name in self.spec:
            self.parts[name].cast(f, name)
        f.write()
