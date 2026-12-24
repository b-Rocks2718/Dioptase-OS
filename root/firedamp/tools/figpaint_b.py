"""Small painted reliefs for the four deep strata.

The silhouette and the low relief on its surface are drawn together. Broad
volumes are independent of pigment, so e.g. the pattern on a jersey follows
the belly under it. Hex pigments are in the same space as the room painter's
swatches. A leading * marks enamel that emits its own light.
"""
from math import cos, radians, sin

import numpy as np
from PIL import Image, ImageDraw

from packfig import Figures
from paint import Relief, rgb
from stubfig import spec


def polar(x, y, angle, length):
    """Pixel at the end of a radial stroke, with clockwise angles in degrees."""
    t = radians(angle)
    return round(x + length*cos(t)), round(y + length*sin(t))


def reflect(pts, axis):
    """Reflect a polyline across a vertical axis, including half-pixel centres."""
    return [(round(axis*2-x), y) for x, y in pts]


class Part(Relief):
    """A labelled drawing with an underlying field of sculpted forms."""

    def __init__(self, w, h, weight, strength):
        """Reserve label zero for holes through which other parts may show."""
        self.w, self.h = w, h
        self.weight, self.strength = weight, strength
        self.ids = Image.new('I', (w, h))
        self.d = ImageDraw.Draw(self.ids)
        self.paints = {('000000', 0): 0}
        self.y, self.x = np.mgrid[:h, :w]
        self.volume = np.zeros((h, w))

    def ink(self, c, z, mat=None):
        """Keep luminous and ordinary paint separate even at equal albedo."""
        if c is None:
            return 0
        return self.paints.setdefault((c, z), len(self.paints))

    def rect(self, xy, r, c, z=2):
        """Round the four corners of a plate, buckle or cushion."""
        self.d.rounded_rectangle(xy, r, self.ink(c, z))

    def dome(self, x, y, rx, ry, depth, a=0, power=2):
        """Build a convex volume or press in a hollow, tapering to a soft rim.

        Higher powers square off the sides. Use long radii for cylinders.
        The final half-pixel of height feathers into the surrounding surface.
        """
        t = radians(a)
        u, v = self.x-x, self.y-y
        p = abs((u*cos(t)+v*sin(t))/rx)**power
        q = abs((v*cos(t)-u*sin(t))/ry)**power
        self.volume += depth*np.maximum(0, 1-p-q)**.65

    def studs(self, pts, r, c, z=4, seat=None):
        """Set a row of round bosses, each with a slightly raised centre."""
        for x, y in pts:
            if seat:
                self.disc(x, y, r+1, seat, z-1)
            self.disc(x, y, r, c, z)
            self.dome(x, y, r+1, r+1, r*.57)

    def send(self, f, name, joint):
        """Feather the sculpted slopes without softening the edges of the paint."""
        labels = np.asarray(self.ids)
        pigments, heights = zip(*self.paints)
        colours = np.array([rgb(c.lstrip('*')) for c in pigments])[labels]
        glow = np.array([c.startswith('*') for c in pigments])[labels]
        z = self.volume + np.array(heights)[labels]
        # Chamfer one pixel at steps and at the silhouette. Samples outside
        # the canvas belong to the air, never to the opposite end of the limb.
        z = np.pad(np.where(labels, z, 0), 1)
        z = (.56*z[1:-1, 1:-1] + .11*(z[1:-1, :-2]+z[1:-1, 2:]+z[:-2, 1:-1]+z[2:, 1:-1]))
        f.part(name, colours, z, labels > 0, joint, self.strength, glow, self.weight)


class Cast:
    """Keep dimensions, pivots and even the order of parts in the artist's list."""

    def __init__(self, kit):
        """Use the game's own list of parts as the cutting pattern."""
        self.kit = str(kit)
        self.pattern = {n: (w, h, (x, y)) for n, w, h, x, y, _ in spec(self.kit)}
        self.pieces = {}

    def part(self, name, weight=1., strength=.56):
        """Start a fresh drawing at its actual resolution."""
        if name in self.pieces:
            raise ValueError(f'{self.kit}.fig has two drawings for {name}')
        w, h, _ = self.pattern[name]
        a = self.pieces[name] = Part(w, h, weight, strength)
        return a

    def write(self):
        """Require a painting for every listed part before replacing the file."""
        f = Figures(self.kit)
        for name, (_, _, joint) in self.pattern.items():
            if name not in self.pieces or not self.pieces[name].ids.getbbox():
                raise ValueError(f'{self.kit}.fig needs a painting for {name}')
            self.pieces[name].send(f, name, joint)
        f.write()
