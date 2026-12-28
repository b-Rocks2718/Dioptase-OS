"""Metres throughout. A window shares its parent's arrays and object lists.
A region begins with a private copy so its edge can be blended back at the end.
"""
import copy
import os
import math
import re
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw

GAME = Path(__file__).resolve().parents[2]
# Keep the survey layers usable on their own, without the colony dressing.
SIZE = 8192
CELL = 4
# Read the game's numeric vocabulary directly, exposing SAND and THING_FLAG etc.
for header in ('cover.h', 'thing.h', 'land_format.h'):
    for symbol, value in re.findall(r'^#define ((?:COVER|THING|REGION|GIANT|STAMP|WALL)_\w+) (\d+)',
                                    (GAME/header).read_text(), re.M):
        globals()[symbol.removeprefix('COVER_')] = int(value)


def smooth(a, b, value):
    """A soft step from zero at a to one at b, in either direction."""
    t = np.clip((value-a)/(b-a), 0, 1)
    return t*t*(3-2*t)


def mix(a, b, fraction):
    """Interpolate between scalars or maps."""
    return a + (b-a)*fraction


def local(w, x, y, turn=0):
    """Rotate coordinates about a point. Angles in the kit are degrees left from east."""
    c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    return (w.x-x)*c + (w.y-y)*s, (w.y-y)*c - (w.x-x)*s


class World:
    """South-first arrays and the objects standing on them, in global coordinates."""

    def __init__(self, bounds=(0, 0, SIZE, SIZE)):
        """Allocate an aligned, half-open rectangle, initially dry and sandy."""
        x0, y0, x1, y1 = bounds
        if not (0 <= x0 < x1 <= SIZE and 0 <= y0 < y1 <= SIZE and all(v%CELL == 0 for v in bounds)):
            raise ValueError(f'expected aligned land bounds inside 0..{SIZE}, got {bounds}')
        self.bounds = bounds
        self.x = np.arange(x0+2, x1, CELL, dtype='f')[None, :]
        self.y = np.arange(y0+2, y1, CELL, dtype='f')[:, None]
        self.height = np.zeros((self.y.size, self.x.size), 'f')
        self.cover = np.zeros_like(self.height, 'u1')
        self.water = np.zeros_like(self.height)
        self.stamps, self.things, self.places, self.names = [], [], [], []

    def window(self, x0, y0, x1, y1):
        """Clip a working rectangle out of the map, retaining write-through views."""
        a, b, c, d = self.bounds
        left, bottom = max(a, math.floor(x0/CELL)*CELL), max(b, math.floor(y0/CELL)*CELL)
        right, top = min(c, math.ceil(x1/CELL)*CELL), min(d, math.ceil(y1/CELL)*CELL)
        if left >= right or bottom >= top:
            raise ValueError(f'empty window {(x0,y0,x1,y1)} in {self.bounds}')
        region = copy.copy(self)
        region.bounds = left, bottom, right, top
        xs, ys = slice((left-a)//CELL, (right-a)//CELL), slice((bottom-b)//CELL, (top-b)//CELL)
        region.x, region.y = self.x[:, xs], self.y[ys]
        region.height, region.water, region.cover = self.height[ys,xs], self.water[ys,xs], self.cover[ys,xs]
        return region

    def around(self, x, y, radius):
        """A small work surface keeps repeated brush strokes inexpensive."""
        return self.window(x-radius, y-radius, x+radius, y+radius)

    def at(self, x, y):
        """Resolve a world point to a local (row, column), rejecting out-of-bounds edits."""
        a, b, c, d = self.bounds
        if not (a <= x < c and b <= y < d):
            raise ValueError(f'point {(x,y)} outside region {self.bounds}')
        return int((y-b)//CELL), int((x-a)//CELL)

    def z(self, x, y):
        """Read ground height at a point in metres."""
        return float(self.height[self.at(x, y)])

    def distance(self, x, y):
        """Circular brush coordinates, zero at the centre."""
        return np.hypot(self.x-x, self.y-y)

    def bump(self, x, y, radius):
        """A dome tangent to the surrounding land at its edge."""
        return np.maximum(0, 1-((self.x-x)/radius)**2-((self.y-y)/radius)**2)**2

    def paint(self, mask, material):
        """Change the cover alone. A soft mask changes material at half strength."""
        np.copyto(self.cover, material, where=np.asarray(mask) >= .5, casting='unsafe')

    def flat(self, points, height):
        """Set every cell inside a polygon to one elevation and return its mask."""
        img = Image.new('1', self.height.shape[::-1])
        a, b = self.bounds[:2]
        ImageDraw.Draw(img).polygon([((x-a)/CELL, (y-b)/CELL) for x,y in points], fill=1)
        mask = np.asarray(img)
        self.height[mask] = height
        return mask

    def lake(self, x, y, level):
        """Fill exactly the edge-connected depression, using the game's four neighbours."""
        origin = self.at(x, y)
        under = np.rint(self.height*32) < round(level*32)
        if not under[origin]:
            raise ValueError(f'lake at {(x,y)} level {level} below bed {self.z(x,y):.2f}')
        img = Image.fromarray(under.astype('u1')).copy()
        ImageDraw.floodfill(img, origin[::-1], 2)
        mask = np.asarray(img) == 2
        self.water[mask] = level-self.height[mask]
        return mask

    def falls(self, points, surface=False):
        """List each sill (x,y,rise) above the lowest earlier point, rounded as in play."""
        path = []
        for a,b in zip(points, points[1:]):
            for x,y in np.linspace(a,b, math.ceil(math.dist(a,b))+1):
                at = self.at(x,y)
                if not path or at != path[-1][0]:
                    z = self.height[at] + (self.water[at] if surface else 0)
                    path.append((at, round(float(x)), round(float(y)), round(float(z)*32)/32))
        low, peak, sills = math.inf, None, []
        for at,x,y,z in path:
            if z <= low:
                if peak:
                    sills.append(peak)
                low, peak = z, None
            elif not peak or z-low > peak[2]:
                peak = (x,y,z-low)
        return sills + ([peak] if peak else [])

    def drain(self, x, y):
        """Trace the steepest downhill edge until a local low or the window boundary."""
        i,j = self.at(x,y)
        line = []
        while True:
            line.append((float(self.x[0,j]), float(self.y[i,0])))
            if i*j == 0 or i == self.y.size-1 or j == self.x.size-1:
                return line
            a,b = min(((i-1,j),(i,j-1),(i+1,j),(i,j+1)), key=self.height.__getitem__)
            if self.height[a,b] >= self.height[i,j]:
                return line
            i,j = a,b

    def thing(self, kind, x, y, *p, name='', z=0, yaw=0, flags=0):
        """Add a thing.h record."""
        self.at(x,y)
        if len(p) > 6 or not 1 <= kind < THING_KINDS:
            raise ValueError(f'invalid kind or parameters for thing at {(x,y)}: {kind} {p}')
        self.things.append((kind, name, x, y, z, yaw, flags, *p, *([0]*(6-len(p)))))
        return len(self.things)-1

    def place(self, name, region, x, y, reach=250, size=1):
        """Name a landmark or a whole region on the map."""
        self.at(x,y)
        self.places.append((name, region, x, y, reach, size))


def cover(w, mask, material):
    """Paint selected cells without modifying the elevation plane."""
    w.paint(mask, material)
