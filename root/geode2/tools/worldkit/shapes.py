"""Implicit solids in block-index coordinates. Keep their expressions lazy so a
small carving samples only its bounding box. Distances on nonuniformly scaled
and tapered shapes are conservative approximations, exact at the surface.
"""
from dataclasses import dataclass
import numpy as np
from .canvas import SHAPE, HEIGHT, SIZE

MIN = np.zeros(3, np.float32)
MAX = np.array((SIZE-1, HEIGHT-1, SIZE-1), np.float32)


@dataclass
class Shape:
    """An implicit field, negative inside, with inclusive xyz limits."""
    lo: np.ndarray
    hi: np.ndarray
    fn: object

    @property
    def bounds(self):
        """Clip before slicing so negative coordinates cannot wrap."""
        return tuple(slice(max(0, int(np.ceil(self.lo[i]))), max(0, min(SHAPE[j], int(np.floor(self.hi[i]))+1)))
                     for j, i in enumerate((0, 2, 1)))

    def grid(self):
        """Sample the local volume in contiguous column order."""
        x, z, y = (np.arange(s.start, s.stop, dtype=np.float32) for s in self.bounds)
        return np.broadcast_to(self.fn(x[:, None, None], y[None, None, :], z[None, :, None]),
                               (x.size, z.size, y.size))

    def mask(self):
        """Materialize a full boolean mask for callers combining raw arrays."""
        result = np.zeros(SHAPE, bool)
        result[self.bounds] = self.grid() <= 0
        return result

    def warp(self, noise, strength):
        """Displace the zero surface with a scalar field bounded by one."""
        return warp(self, noise, strength)


def ellipsoid(center, radii):
    """A ball or scaled ball whose radii measure from the centre block."""
    c, r = np.float32(center), np.broadcast_to(np.float32(radii), 3)
    if np.any(r <= 0):
        raise ValueError(f"expected positive radii, got {radii}")

    def distance(*p):
        """Scale by the shortest axis to avoid overestimating distance."""
        return (np.sqrt(sum(((q-a)/b)**2 for q, a, b in zip(p, c, r)))-1)*r.min()
    return Shape(c-r, c+r, distance)


def _rect(*d):
    """Compose signed axial offsets at the nearest edge or corner."""
    return np.sqrt(sum(np.maximum(a, 0)**2 for a in d)) + np.minimum(0, np.maximum.reduce(np.broadcast_arrays(*d)))


def box(a, b):
    """An inclusive brick between two opposite corners in either order."""
    lo, hi = np.float32(np.minimum(a, b)), np.float32(np.maximum(a, b))

    def distance(*p):
        """Allow a one-block sheet with coincident bounds."""
        return _rect(*(np.maximum(l-q, q-h) for q, l, h in zip(p, lo, hi)))
    return Shape(lo, hi, distance)


def slab(y0, y1):
    """Horizontal band spanning the map."""
    return box((0, y0, 0), (SIZE-1, y1, SIZE-1))


def cone(a, b, r0, r1=0):
    """Flat-ended frustum between arbitrary centres, including a pointed tip."""
    a, b = np.float32(a), np.float32(b)
    length = np.linalg.norm(b-a)
    if length == 0 or min(r0, r1) < 0:
        raise ValueError(f"invalid cone {a} to {b} with radii {r0}, {r1}")
    axis = (b-a)/length

    def distance(*p):
        """Separate radial profile from planar end caps."""
        t = sum((q-o)*v for q, o, v in zip(p, a, axis))
        radial = np.sqrt(sum((q-o-t*v)**2 for q, o, v in zip(p, a, axis)))
        return _rect(radial-r0-(r1-r0)*(t/length).clip(0, 1), np.maximum(-t, t-length))
    return Shape(np.minimum(a-r0, b-r1), np.maximum(a+r0, b+r1), distance)


def cylinder(a, b, radius):
    """A flat-ended column on any axis."""
    return cone(a, b, radius, radius)


def torus(center, radius, thickness):
    """Horizontal hoop with a circular cross section of radius thickness."""
    c = np.float32(center)
    span = np.float32((radius+thickness, thickness, radius+thickness))

    def distance(x, y, z):
        """Measure to the ring centreline."""
        return np.hypot(np.hypot(x-c[0], z-c[2])-radius, y-c[1])-thickness
    return Shape(c-span, c+span, distance)


def prism(points, y0, y1):
    """Extrude a possibly concave, simple x,z polygon between two levels."""
    pts = np.float32(points)

    def distance(x, y, z):
        """Even-odd crossing gives the sign independently of vertex order."""
        inside, d = False, np.inf
        for (a, b), (u, v) in zip(pts, np.roll(pts, -1, axis=0)):
            dx, dz = u-a, v-b
            if dx == dz == 0:
                continue
            if dz:
                inside = inside ^ (((z > b) != (z > v)) & (x < a+(z-b)*dx/dz))
            t = (((x-a)*dx + (z-b)*dz)/(dx*dx+dz*dz)).clip(0, 1)
            d = np.minimum(d, np.hypot(x-a-t*dx, z-b-t*dz))
        return _rect(np.where(inside, -d, d), np.maximum(y0-y, y-y1))
    return Shape(np.array([pts[:, 0].min(), y0, pts[:, 1].min()]),
                 np.array([pts[:, 0].max(), y1, pts[:, 1].max()]), distance)


def wedge(a, b, axis="x"):
    """A ramp from the lower to the higher corner, along x or z."""
    i = {"x": 0, "z": 2}[axis]
    base = box(a, b)
    slope = (b[1]-a[1])/(b[i]-a[i])

    def distance(*p):
        """Clip a brick by the inclined plane."""
        return np.maximum(base.fn(*p), (p[1]-a[1]-(p[i]-a[i])*slope)/np.hypot(1., slope))
    return Shape(base.lo, base.hi, distance)


def spline(points, samples=6):
    """Interpolate Catmull-Rom spans with endpoint duplication."""
    p = np.asarray(points, np.float32)
    if len(p) < 2:
        raise ValueError("a spline needs at least two points")
    if len(p) == 2:
        return p
    a, b, c, d = (np.pad(p, ((1, 1), (0, 0)), mode="edge")[i:i+len(p)-1, None] for i in range(4))
    t = np.arange(samples, dtype=np.float32)[None, :, None]/samples
    q = b + .5*t*((c-a)+t*((2*a-5*b+4*c-d)+t*(3*(b-c)+d-a)))
    return np.vstack((q.reshape(-1, p.shape[1]), p[-1]))


def _tube(points, radii):
    """Join tapered segments using distances to clamped projections."""
    low, high = points-radii[:, None], points+radii[:, None]

    def distance(*p):
        """Skip repeated knots without dividing by zero."""
        d = np.inf
        for a, b, r, s in zip(points, points[1:], radii, radii[1:]):
            v = b-a
            t = np.clip(sum((q-o)*u for q, o, u in zip(p, a, v))/max(np.dot(v, v), 1e-12), 0, 1)
            d = np.minimum(d, np.sqrt(sum((q-o-t*u)**2 for q, o, u in zip(p, a, v)))-r-t*(s-r))
        return d
    return Shape(low.min(0), high.max(0), distance)


def capsule(a, b, radius):
    """Round-ended rod."""
    return _tube(np.float32([a, b]), np.float32([radius, radius]))


def tube(points, radius, end=None, samples=6):
    """Sweep a radius per knot, a constant, or a start/end taper along a spline."""
    knots = spline(points, samples)
    r = np.broadcast_to(np.float32(radius), len(points)) if end is None else np.linspace(radius, end, len(points))
    return _tube(knots, np.interp(np.linspace(0, 1, len(knots)), np.linspace(0, 1, len(r)), r).astype(np.float32))


def curve_distance(points, *coords):
    """Sample unsigned distance to a 2D or 3D interpolating curve."""
    p = spline(points)
    return _tube(p, np.zeros(len(p), np.float32)).fn(*coords)


def union(a, b, *rest):
    """Combine solids without rounding their seam."""
    result = Shape(np.minimum(a.lo, b.lo), np.maximum(a.hi, b.hi),
                   lambda *p: np.minimum(a.fn(*p), b.fn(*p)))
    return union(result, *rest) if rest else result


def smooth_union(a, b, k=3):
    """Round a junction over a band of width k."""
    if k <= 0:
        return union(a, b)

    def distance(*p):
        """Polynomial smooth minimum agrees with the nearer field away from the seam."""
        u, v = a.fn(*p), b.fn(*p)
        return np.minimum(u, v)-np.maximum(k-np.abs(u-v), 0)**2/(4*k)
    return Shape(np.minimum(a.lo, b.lo)-k, np.maximum(a.hi, b.hi)+k, distance)


def intersect(a, b):
    """Keep only the overlap."""
    return Shape(np.maximum(a.lo, b.lo), np.minimum(a.hi, b.hi),
                 lambda *p: np.maximum(a.fn(*p), b.fn(*p)))


def subtract(a, b):
    """Cut away b, including samples exactly on its boundary."""
    return Shape(a.lo, a.hi, lambda *p: np.maximum(a.fn(*p), 1e-6-b.fn(*p)))


def shell(a, thickness=1):
    """Keep the inner skin, excluding the first layer at full depth."""
    def distance(*p):
        """An epsilon keeps integer thickness exact on planar faces."""
        d = a.fn(*p)
        return np.maximum(d, 1e-6-thickness-d)
    return Shape(a.lo, a.hi, distance)


def warp(a, noise, strength):
    """Push the surface in or out by at most strength blocks."""
    return Shape(a.lo-abs(strength), a.hi+abs(strength),
                 lambda *p: a.fn(*p)+strength*np.clip(noise(*p), -1, 1))
