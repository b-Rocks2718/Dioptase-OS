"""A small drawing board for the painted parts of the interface: shapes with flowing colours and
light that shines out of them, painted eight times as large and brought down to the pixels of
the game at the end. Coordinates are pixels of the finished picture."""
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

FINE = 8


def rgb(c):
    """'#rrggbb' or three numbers 0..255 as floats."""
    if isinstance(c, str):
        return np.array([int(c[i:i+2], 16) for i in (1, 3, 5)], float)
    return np.array(c, float)


class Art:
    def __init__(self, w, h, ground=None):
        self.w, self.h = w, h
        self.p = np.zeros((h*FINE, w*FINE, 3))
        self.a = np.zeros((h*FINE, w*FINE))
        y, x = np.mgrid[0:h*FINE, 0:w*FINE]
        self.x, self.y = (x+.5)/FINE, (y+.5)/FINE
        if ground is not None:
            self.p[:] = rgb(ground)
            self.a[:] = 1

    def mask(self, shape):
        """Coverage of a polygon [(x, y) ...], an ellipse (x0, y0, x1, y1), or a mask as it is."""
        if isinstance(shape, np.ndarray):
            return shape
        im = Image.new('L', (self.w*FINE, self.h*FINE))
        d = ImageDraw.Draw(im)
        if isinstance(shape, tuple):
            d.ellipse([v*FINE for v in shape], fill=255)
        else:
            d.polygon([(x*FINE, y*FINE) for x, y in shape], fill=255)
        return np.asarray(im, float)/255

    def stroke(self, points, width):
        """The mask of a line with round joints."""
        im = Image.new('L', (self.w*FINE, self.h*FINE))
        d = ImageDraw.Draw(im)
        q = [(x*FINE, y*FINE) for x, y in points]
        d.line(q, fill=255, width=max(1, round(width*FINE)), joint='curve')
        r = width*FINE/2
        for x, y in q:
            d.ellipse((x-r, y-r, x+r, y+r), fill=255)
        return np.asarray(im, float)/255

    def soft(self, m, radius):
        im = Image.fromarray((np.clip(m, 0, 1)*255).astype('B'))
        return np.asarray(im.filter(ImageFilter.GaussianBlur(radius*FINE)), float)/255

    def flow(self, a, b, colours):
        """Colours that change evenly along the way from point a to point b."""
        dx, dy = b[0]-a[0], b[1]-a[1]
        t = np.clip(((self.x-a[0])*dx+(self.y-a[1])*dy)/(dx*dx+dy*dy), 0, 1)
        k = np.linspace(0, 1, len(colours))
        c = np.array([rgb(v) for v in colours])
        return np.stack([np.interp(t, k, c[:, i]) for i in range(3)], axis=2)

    def round(self, at, r, colours):
        """Colours that change with the distance from a point."""
        t = np.clip(np.hypot(self.x-at[0], self.y-at[1])/r, 0, 1)
        k = np.linspace(0, 1, len(colours))
        c = np.array([rgb(v) for v in colours])
        return np.stack([np.interp(t, k, c[:, i]) for i in range(3)], axis=2)

    def fill(self, shape, colour, much=1.):
        m = self.mask(shape)*much
        c = colour if isinstance(colour, np.ndarray) and colour.ndim == 3 else rgb(colour)
        self.p += (c-self.p)*m[..., None]
        self.a = np.maximum(self.a, m)
        return self

    def line(self, points, width, colour, much=1.):
        return self.fill(self.stroke(points, width), colour, much)

    def shine(self, shape, colour, radius, much=1.):
        """Light that comes out of a shape and falls on what is round it."""
        m = self.mask(shape) if not isinstance(shape, np.ndarray) else shape
        self.p += rgb(colour)*(self.soft(m, radius)*much)[..., None]
        return self

    def add(self, shape, colour, much=1.):
        c = colour if isinstance(colour, np.ndarray) and colour.ndim == 3 else rgb(colour)
        self.p += c*(self.mask(shape)*much)[..., None]
        return self

    def done(self, cut=.5):
        """The finished picture, with hard edges where nothing has been painted."""
        box = lambda v: v.reshape(self.h, FINE, self.w, FINE, -1).mean(axis=(1, 3))
        a = box(self.a)[..., 0]
        c = box(np.clip(self.p, 0, 255)*self.a[..., None])/np.maximum(a, .02)[..., None]
        out = np.zeros((self.h, self.w, 4), 'B')
        out[..., :3] = np.clip(c, 0, 255)
        out[..., 3] = np.where(a >= cut, 255, 0)
        return Image.fromarray(out)
