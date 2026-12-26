"""Voxel sculpting, skeleton posing, and contact-sheet rendering for GEODE 2.

Every non-block object in the game (figures, creatures, plants, props) is built
from small voxels on a shared coordinate grid (+x model left, +y up with y=0 at
the ground, +z forward). Primitives are evaluated as vectorized numpy signed
distance fields so coats, hoods, and organic bodies blend with smooth unions,
then painted by height, bands, proximity, or exposed edges and touched up voxel
by voxel where a silhouette needs sharpening.
"""
import math
import numpy as np

GLOW_NONE = 0
GLOW_OWN = 1
CRYSTAL_HUES = ("green", "blue", "white", "yellow", "violet", "red", "opal", "black")


def glow_crystal(hue):
    """Return the glow kind byte for a named crystal hue (2..9)."""
    return 2 + CRYSTAL_HUES.index(hue)


def rgb12(r, g, b):
    """Convert 0..15 12-bit channel values into a normalized float32 RGB tuple."""
    return (r / 15.0, g / 15.0, b / 15.0)


def lerp_rgb(c0, c1, t):
    """Linearly blend two RGB triples by t clamped to [0, 1]."""
    t = max(0.0, min(1.0, float(t)))
    return (
        c0[0] + (c1[0] - c0[0]) * t,
        c0[1] + (c1[1] - c0[1]) * t,
        c0[2] + (c1[2] - c0[2]) * t,
    )


def scale_rgb(c, s):
    """Scale an RGB triple by s and clamp each channel to [0, 1]."""
    return (
        max(0.0, min(1.0, c[0] * s)),
        max(0.0, min(1.0, c[1] * s)),
        max(0.0, min(1.0, c[2] * s)),
    )


def rot_matrix(pitch=0.0, yaw=0.0, roll=0.0):
    """Return a 3x3 rotation matrix Ry(yaw) @ Rx(pitch) @ Rz(roll) from degrees.

    Pitch tilts +y toward +z (leaning forward); yaw turns +z toward +x (left);
    roll tilts +y toward -x (right).
    """
    px, py, pz = math.radians(pitch), math.radians(yaw), math.radians(roll)
    cx, sx = math.cos(px), math.sin(px)
    cy, sy = math.cos(py), math.sin(py)
    cz, sz = math.cos(pz), math.sin(pz)
    rx = np.array([[1.0, 0.0, 0.0], [0.0, cx, -sx], [0.0, sx, cx]], dtype=np.float32)
    ry = np.array([[cy, 0.0, sy], [0.0, 1.0, 0.0], [-sy, 0.0, cy]], dtype=np.float32)
    rz = np.array([[cz, -sz, 0.0], [sz, cz, 0.0], [0.0, 0.0, 1.0]], dtype=np.float32)
    return (ry @ rx @ rz).astype(np.float32)


def smin(a, b, k):
    """Polynomial smooth minimum for blending two signed distance fields."""
    if k <= 0.0:
        return np.minimum(a, b)
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0.0, 1.0)
    return b * (1.0 - h) + a * h - k * h * (1.0 - h)


def smax(a, b, k):
    """Polynomial smooth maximum (smooth intersection) of two distance fields."""
    if k <= 0.0:
        return np.maximum(a, b)
    return -smin(-a, -b, k)


def ssub(a, b, k=0.0):
    """Subtract distance field b from a, optionally rounding the carved edge."""
    return smax(a, -b, k)


def _local_coords(gx, gy, gz, center, rot=None):
    """Translate grid coordinates to center and apply inverse rotation if given."""
    dx = gx - np.float32(center[0])
    dy = gy - np.float32(center[1])
    dz = gz - np.float32(center[2])
    if rot is None:
        return dx, dy, dz
    r = np.asarray(rot, dtype=np.float32)
    # Apply R^T to bring world offset into local frame.
    lx = r[0, 0] * dx + r[1, 0] * dy + r[2, 0] * dz
    ly = r[0, 1] * dx + r[1, 1] * dy + r[2, 1] * dz
    lz = r[0, 2] * dx + r[1, 2] * dy + r[2, 2] * dz
    return lx, ly, lz


def sd_ellipsoid(gx, gy, gz, center, radii, rot=None):
    """Approximate signed distance to a rotated ellipsoid centered at center."""
    lx, ly, lz = _local_coords(gx, gy, gz, center, rot)
    rx, ry, rz = max(1e-4, float(radii[0])), max(1e-4, float(radii[1])), max(1e-4, float(radii[2]))
    k0 = np.sqrt((lx / rx) ** 2 + (ly / ry) ** 2 + (lz / rz) ** 2)
    k1 = np.sqrt((lx / (rx * rx)) ** 2 + (ly / (ry * ry)) ** 2 + (lz / (rz * rz)) ** 2)
    return np.where(k1 > 1e-6, k0 * (k0 - 1.0) / k1, -min(rx, ry, rz)).astype(np.float32)


def sd_capsule(gx, gy, gz, a, b, r0, r1=None):
    """Exact signed distance to a tapered capsule (round cone) from a to b."""
    if r1 is None:
        r1 = r0
    ax, ay, az = float(a[0]), float(a[1]), float(a[2])
    bx, by, bz = float(b[0]), float(b[1]), float(b[2])
    bax, bay, baz = bx - ax, by - ay, bz - az
    l2 = bax * bax + bay * bay + baz * baz
    px = gx - np.float32(ax)
    py = gy - np.float32(ay)
    pz = gz - np.float32(az)
    if l2 < 1e-8:
        return (np.sqrt(px * px + py * py + pz * pz) - max(r0, r1)).astype(np.float32)
    if abs(r0 - r1) < 1e-5:
        t = np.clip((px * bax + py * bay + pz * baz) / l2, 0.0, 1.0)
        dx = px - bax * t
        dy = py - bay * t
        dz = pz - baz * t
        return (np.sqrt(dx * dx + dy * dy + dz * dz) - r0).astype(np.float32)
    rr = r0 - r1
    a2 = l2 - rr * rr
    if a2 <= 1e-6:
        # One sphere completely encloses the other.
        if r0 >= r1:
            return (np.sqrt(px * px + py * py + pz * pz) - r0).astype(np.float32)
        qx, qy, qz = gx - np.float32(bx), gy - np.float32(by), gz - np.float32(bz)
        return (np.sqrt(qx * qx + qy * qy + qz * qz) - r1).astype(np.float32)
    il2 = 1.0 / l2
    y = px * bax + py * bay + pz * baz
    z = y - l2
    cx = px * l2 - bax * y
    cy = py * l2 - bay * y
    cz = pz * l2 - baz * y
    x2 = cx * cx + cy * cy + cz * cz
    y2 = y * y * l2
    z2 = z * z * l2
    k = math.copysign(1.0, rr) * rr * rr * x2
    d_end = np.sqrt(x2 + z2) * il2 - r1
    d_start = np.sqrt(x2 + y2) * il2 - r0
    d_mid = (np.sqrt(x2 * a2 * il2) + y * rr) * il2 - r0
    return np.where(
        np.sign(z) * a2 * z2 > k,
        d_end,
        np.where(np.sign(y) * a2 * y2 < k, d_start, d_mid),
    ).astype(np.float32)


def sd_round_box(gx, gy, gz, center, half_size, radius=0.0, rot=None):
    """Exact signed distance to a box with rounded edges and optional rotation."""
    lx, ly, lz = _local_coords(gx, gy, gz, center, rot)
    hx = max(0.0, float(half_size[0]) - radius)
    hy = max(0.0, float(half_size[1]) - radius)
    hz = max(0.0, float(half_size[2]) - radius)
    qx = np.abs(lx) - hx
    qy = np.abs(ly) - hy
    qz = np.abs(lz) - hz
    out = np.sqrt(np.maximum(qx, 0.0) ** 2 + np.maximum(qy, 0.0) ** 2 + np.maximum(qz, 0.0) ** 2)
    inside = np.minimum(np.maximum(qx, np.maximum(qy, qz)), 0.0)
    return (out + inside - radius).astype(np.float32)


def sd_cone(gx, gy, gz, base, tip, r_base, r_tip=0.0):
    """Exact signed distance to a capped conical frustum from base to tip."""
    ax, ay, az = float(base[0]), float(base[1]), float(base[2])
    bx, by, bz = float(tip[0]), float(tip[1]), float(tip[2])
    bax, bay, baz = bx - ax, by - ay, bz - az
    l2 = bax * bax + bay * bay + baz * baz
    if l2 < 1e-8:
        return sd_ellipsoid(gx, gy, gz, base, (max(r_base, r_tip),) * 3)
    inv_l = 1.0 / math.sqrt(l2)
    px = gx - np.float32(ax)
    py = gy - np.float32(ay)
    pz = gz - np.float32(az)
    dot = px * bax + py * bay + pz * baz
    t = dot / l2
    # Radial distance from axis and axial distance along [0, L].
    rx = px - bax * t
    ry = py - bay * t
    rz = pz - baz * t
    q_x = np.sqrt(rx * rx + ry * ry + rz * rz)
    q_y = dot * inv_l
    L = math.sqrt(l2)
    rba = r_tip - r_base
    # Closest point on the slanted side segment (r_base, 0) -> (r_tip, L).
    slen2 = rba * rba + L * L
    s = np.clip(((q_x - r_base) * rba + q_y * L) / slen2, 0.0, 1.0)
    dx_s = q_x - (r_base + rba * s)
    dy_s = q_y - L * s
    dist_side = np.sqrt(dx_s * dx_s + dy_s * dy_s)
    # Closest point on top/bottom caps.
    dx_b = np.maximum(q_x - r_base, 0.0)
    dist_base = np.sqrt(dx_b * dx_b + q_y * q_y)
    dx_t = np.maximum(q_x - r_tip, 0.0)
    dy_t = q_y - L
    dist_tip = np.sqrt(dx_t * dx_t + dy_t * dy_t)
    d = np.minimum(dist_side, np.minimum(dist_base, dist_tip))
    # Inside test: within axial span and inside radius at that height.
    r_at = r_base + rba * np.clip(q_y / L, 0.0, 1.0)
    inside = (q_y >= 0.0) & (q_y <= L) & (q_x <= r_at)
    return np.where(inside, -d, d).astype(np.float32)


def sd_cylinder(gx, gy, gz, a, b, radius):
    """Exact signed distance to a capped cylinder from a to b."""
    return sd_cone(gx, gy, gz, a, b, radius, radius)


def sd_torus(gx, gy, gz, center, major_r, minor_r, rot=None):
    """Exact signed distance to a torus lying in the local XZ plane."""
    lx, ly, lz = _local_coords(gx, gy, gz, center, rot)
    q = np.sqrt(lx * lx + lz * lz) - np.float32(major_r)
    return (np.sqrt(q * q + ly * ly) - np.float32(minor_r)).astype(np.float32)


def sd_prism_xz(gx, gy, gz, pts_xz, y0, y1, radius=0.0):
    """Signed distance to a convex polygon prism in XZ extruded over [y0, y1].

    pts_xz must be ordered counter-clockwise in the (x, z) plane; if clockwise,
    orientation is corrected automatically.
    """
    pts = [(float(p[0]), float(p[1])) for p in pts_xz]
    area = 0.0
    for i in range(len(pts)):
        x0, z0 = pts[i]
        x1, z1 = pts[(i + 1) % len(pts)]
        area += x0 * z1 - x1 * z0
    if area < 0.0:
        pts.reverse()
    d2d = np.full(np.broadcast_shapes(gx.shape, gz.shape), -1e6, dtype=np.float32)
    for i in range(len(pts)):
        x0, z0 = pts[i]
        x1, z1 = pts[(i + 1) % len(pts)]
        ex, ez = x1 - x0, z1 - z0
        elen = math.hypot(ex, ez)
        if elen < 1e-6:
            continue
        # Outward normal for CCW polygon in (x, z).
        nx, nz = ez / elen, -ex / elen
        d_edge = (gx - x0) * nx + (gz - z0) * nz
        d2d = np.maximum(d2d, d_edge)
    cy = 0.5 * (y0 + y1)
    hy = 0.5 * abs(y1 - y0)
    dy = np.abs(gy - cy) - hy
    out = np.sqrt(np.maximum(d2d, 0.0) ** 2 + np.maximum(dy, 0.0) ** 2)
    inside = np.minimum(np.maximum(d2d, dy), 0.0)
    return (out + inside - radius).astype(np.float32)


def _ud_triangle(gx, gy, gz, a, b, c):
    """Unsigned Euclidean distance from every grid point to triangle (a, b, c)."""
    a = np.asarray(a, dtype=np.float32)
    b = np.asarray(b, dtype=np.float32)
    c = np.asarray(c, dtype=np.float32)
    ab, bc, ca = b - a, c - b, a - c
    nor = np.cross(ab, c - a)
    nor2 = float(np.dot(nor, nor))
    if nor2 < 1e-10:
        return np.full(np.broadcast_shapes(gx.shape, gy.shape, gz.shape), 1e6, dtype=np.float32)

    pax, pay, paz = gx - a[0], gy - a[1], gz - a[2]
    pbx, pby, pbz = gx - b[0], gy - b[1], gz - b[2]
    pcx, pcy, pcz = gx - c[0], gy - c[1], gz - c[2]

    # Inward edge normals in the triangle plane: all three dots >= 0 iff projection lies inside.
    n1 = np.cross(nor, ab)
    n2 = np.cross(nor, bc)
    n3 = np.cross(nor, ca)
    inside_prism = (
        ((n1[0] * pax + n1[1] * pay + n1[2] * paz) >= 0.0)
        & ((n2[0] * pbx + n2[1] * pby + n2[2] * pbz) >= 0.0)
        & ((n3[0] * pcx + n3[1] * pcy + n3[2] * pcz) >= 0.0)
    )

    def seg_d2(ex, ey, ez, px, py, pz):
        e2_len = max(1e-10, float(ex * ex + ey * ey + ez * ez))
        t = np.clip((px * ex + py * ey + pz * ez) / e2_len, 0.0, 1.0)
        dx, dy, dz = ex * t - px, ey * t - py, ez * t - pz
        return dx * dx + dy * dy + dz * dz

    d_edges = np.minimum(
        seg_d2(ab[0], ab[1], ab[2], pax, pay, paz),
        np.minimum(
            seg_d2(bc[0], bc[1], bc[2], pbx, pby, pbz),
            seg_d2(ca[0], ca[1], ca[2], pcx, pcy, pcz),
        ),
    )
    dot_n = nor[0] * pax + nor[1] * pay + nor[2] * paz
    d_plane = (dot_n * dot_n) / nor2
    return np.sqrt(np.where(inside_prism, d_plane, d_edges)).astype(np.float32)


def sd_sheet(gx, gy, gz, p00, p10, p01, p11, thickness=0.6, sag=0.0):
    """Signed distance to a draped sheet of cloth spanning four corner points.

    sag may be a float (vertical droop at the center) or a 3-tuple offset applied
    to the midpoint to create billowing sleeves, hems, kites, or cape folds.
    """
    p00 = np.asarray(p00, dtype=np.float32)
    p10 = np.asarray(p10, dtype=np.float32)
    p01 = np.asarray(p01, dtype=np.float32)
    p11 = np.asarray(p11, dtype=np.float32)
    if isinstance(sag, (int, float)):
        sag_v = np.array([0.0, float(sag), 0.0], dtype=np.float32)
    else:
        sag_v = np.asarray(sag, dtype=np.float32)
    if float(np.dot(sag_v, sag_v)) < 1e-6:
        d = np.minimum(
            _ud_triangle(gx, gy, gz, p00, p10, p11),
            _ud_triangle(gx, gy, gz, p00, p11, p01),
        )
    else:
        mid = 0.25 * (p00 + p10 + p01 + p11) + sag_v
        d = _ud_triangle(gx, gy, gz, p00, p10, mid)
        d = np.minimum(d, _ud_triangle(gx, gy, gz, p10, p11, mid))
        d = np.minimum(d, _ud_triangle(gx, gy, gz, p11, p01, mid))
        d = np.minimum(d, _ud_triangle(gx, gy, gz, p01, p00, mid))
    return (d - np.float32(thickness)).astype(np.float32)


class SDFBuilder:
    """Accumulates primitives into one signed distance field with smooth unions."""

    def __init__(self, canvas):
        self.canvas = canvas
        self.d = np.full((canvas.w, canvas.h, canvas.d), 1e6, dtype=np.float32)

    def _merge(self, field, k=0.0, op="union"):
        if op == "union":
            self.d = smin(self.d, field, k)
        elif op == "sub":
            self.d = ssub(self.d, field, k)
        elif op == "inter":
            self.d = smax(self.d, field, k)
        return self

    def ellipsoid(self, center, radii, rot=None, k=0.0, op="union"):
        """Blend an ellipsoid into the field."""
        c = self.canvas
        return self._merge(sd_ellipsoid(c.gx, c.gy, c.gz, center, radii, rot), k, op)

    def capsule(self, a, b, r0, r1=None, k=0.0, op="union"):
        """Blend a tapered capsule between a and b into the field."""
        c = self.canvas
        return self._merge(sd_capsule(c.gx, c.gy, c.gz, a, b, r0, r1), k, op)

    def round_box(self, center, half_size, radius=0.0, rot=None, k=0.0, op="union"):
        """Blend a rounded box into the field."""
        c = self.canvas
        return self._merge(sd_round_box(c.gx, c.gy, c.gz, center, half_size, radius, rot), k, op)

    def cone(self, base, tip, r_base, r_tip=0.0, k=0.0, op="union"):
        """Blend a capped frustum from base to tip into the field."""
        c = self.canvas
        return self._merge(sd_cone(c.gx, c.gy, c.gz, base, tip, r_base, r_tip), k, op)

    def cylinder(self, a, b, radius, k=0.0, op="union"):
        """Blend a capped cylinder from a to b into the field."""
        c = self.canvas
        return self._merge(sd_cylinder(c.gx, c.gy, c.gz, a, b, radius), k, op)

    def torus(self, center, major_r, minor_r, rot=None, k=0.0, op="union"):
        """Blend a torus into the field."""
        c = self.canvas
        return self._merge(sd_torus(c.gx, c.gy, c.gz, center, major_r, minor_r, rot), k, op)

    def prism_xz(self, pts_xz, y0, y1, radius=0.0, k=0.0, op="union"):
        """Blend a convex polygon prism extruded in y into the field."""
        c = self.canvas
        return self._merge(sd_prism_xz(c.gx, c.gy, c.gz, pts_xz, y0, y1, radius), k, op)

    def sheet(self, p00, p10, p01, p11, thickness=0.6, sag=0.0, k=0.0, op="union"):
        """Blend a cloth sheet between four corner points into the field."""
        c = self.canvas
        return self._merge(sd_sheet(c.gx, c.gy, c.gz, p00, p10, p01, p11, thickness, sag), k, op)

    def combine(self, other, k=0.0, op="union"):
        """Blend another SDFBuilder or raw numpy field into this field."""
        field = other.d if isinstance(other, SDFBuilder) else other
        return self._merge(field, k, op)


class Canvas:
    """3D voxel sculpting canvas storing occupancy, continuous RGB, and glow kind."""

    def __init__(self, w, d, h, cx=None, cz=None):
        self.w = int(w)
        self.d = int(d)
        self.h = int(h)
        self.cx = float(w / 2.0 if cx is None else cx)
        self.cz = float(d / 2.0 if cz is None else cz)
        self.gx = (np.arange(self.w, dtype=np.float32) + 0.5 - self.cx)[:, None, None]
        self.gy = (np.arange(self.h, dtype=np.float32) + 0.5)[None, :, None]
        self.gz = (np.arange(self.d, dtype=np.float32) + 0.5 - self.cz)[None, None, :]
        self.filled = np.zeros((self.w, self.h, self.d), dtype=bool)
        self.rgb = np.zeros((self.w, self.h, self.d, 3), dtype=np.float32)
        self.glow = np.zeros((self.w, self.h, self.d), dtype=np.uint8)

    def sdf(self):
        """Return an empty SDFBuilder tied to this canvas's coordinate grids."""
        return SDFBuilder(self)

    def fill_mask(self, mask, color, glow=GLOW_NONE, overwrite=True):
        """Fill all voxels selected by boolean mask with color and glow kind."""
        m = mask if overwrite else (mask & ~self.filled)
        self.filled[m] = True
        self.rgb[m] = np.asarray(color, dtype=np.float32)
        self.glow[m] = np.uint8(glow)
        return m

    def fill_sdf(self, field, color, glow=GLOW_NONE, overwrite=True):
        """Stamp all voxels inside a signed distance field (d <= 0)."""
        f = field.d if isinstance(field, SDFBuilder) else field
        return self.fill_mask(f <= 0.0, color, glow, overwrite)

    def carve_sdf(self, field):
        """Clear all voxels inside a signed distance field (d <= 0)."""
        f = field.d if isinstance(field, SDFBuilder) else field
        m = f <= 0.0
        self.filled[m] = False
        self.glow[m] = 0

    def ellipsoid(self, center, radii, color, glow=GLOW_NONE, rot=None, overwrite=True):
        """Draw a solid ellipsoid directly onto the canvas."""
        return self.fill_sdf(sd_ellipsoid(self.gx, self.gy, self.gz, center, radii, rot), color, glow, overwrite)

    def capsule(self, a, b, r0, r1, color, glow=GLOW_NONE, overwrite=True):
        """Draw a solid tapered capsule between points a and b."""
        return self.fill_sdf(sd_capsule(self.gx, self.gy, self.gz, a, b, r0, r1), color, glow, overwrite)

    def round_box(self, center, half_size, radius, color, glow=GLOW_NONE, rot=None, overwrite=True):
        """Draw a solid box with rounded edges."""
        return self.fill_sdf(sd_round_box(self.gx, self.gy, self.gz, center, half_size, radius, rot), color, glow, overwrite)

    def cone(self, base, tip, r_base, r_tip, color, glow=GLOW_NONE, overwrite=True):
        """Draw a solid capped frustum from base to tip."""
        return self.fill_sdf(sd_cone(self.gx, self.gy, self.gz, base, tip, r_base, r_tip), color, glow, overwrite)

    def cylinder(self, a, b, radius, color, glow=GLOW_NONE, overwrite=True):
        """Draw a solid capped cylinder from a to b."""
        return self.fill_sdf(sd_cylinder(self.gx, self.gy, self.gz, a, b, radius), color, glow, overwrite)

    def torus(self, center, major_r, minor_r, color, glow=GLOW_NONE, rot=None, overwrite=True):
        """Draw a solid torus in the local XZ plane."""
        return self.fill_sdf(sd_torus(self.gx, self.gy, self.gz, center, major_r, minor_r, rot), color, glow, overwrite)

    def prism_xz(self, pts_xz, y0, y1, color, glow=GLOW_NONE, radius=0.0, overwrite=True):
        """Draw a solid convex polygon prism extruded in y."""
        return self.fill_sdf(sd_prism_xz(self.gx, self.gy, self.gz, pts_xz, y0, y1, radius), color, glow, overwrite)

    def sheet(self, p00, p10, p01, p11, thickness, color, glow=GLOW_NONE, sag=0.0, overwrite=True):
        """Draw a cloth sheet spanning four 3D corner points."""
        return self.fill_sdf(sd_sheet(self.gx, self.gy, self.gz, p00, p10, p01, p11, thickness, sag), color, glow, overwrite)

    def put(self, x, y, z, color, glow=GLOW_NONE):
        """Set one voxel by model-space coordinates for fine silhouette touch-up."""
        ix = int(math.floor(x + self.cx))
        iy = int(math.floor(y))
        iz = int(math.floor(z + self.cz))
        if 0 <= ix < self.w and 0 <= iy < self.h and 0 <= iz < self.d:
            self.filled[ix, iy, iz] = True
            self.rgb[ix, iy, iz] = color
            self.glow[ix, iy, iz] = glow

    def clear(self, x, y, z):
        """Remove one voxel by model-space coordinates."""
        ix = int(math.floor(x + self.cx))
        iy = int(math.floor(y))
        iz = int(math.floor(z + self.cz))
        if 0 <= ix < self.w and 0 <= iy < self.h and 0 <= iz < self.d:
            self.filled[ix, iy, iz] = False
            self.glow[ix, iy, iz] = 0

    def mirror_x(self, src="neg"):
        """Mirror voxels across x=0 from src ('neg' or 'pos') onto the other half."""
        for ix in range(self.w):
            x_val = ix + 0.5 - self.cx
            if (src == "neg" and x_val < 0.0) or (src == "pos" and x_val > 0.0):
                mx = int(round(2.0 * self.cx - 1.0 - ix))
                if 0 <= mx < self.w and mx != ix:
                    m = self.filled[ix]
                    self.filled[mx, m] = True
                    self.rgb[mx, m] = self.rgb[ix, m]
                    self.glow[mx, m] = self.glow[ix, m]

    def paint_mask(self, mask, color, glow=None):
        """Repaint existing filled voxels selected by mask."""
        m = self.filled & mask
        self.rgb[m] = np.asarray(color, dtype=np.float32)
        if glow is not None:
            self.glow[m] = np.uint8(glow)

    def paint_height(self, y0, y1, color, glow=None, mask=None):
        """Repaint filled voxels whose height falls in [y0, y1)."""
        m = (self.gy >= y0) & (self.gy < y1)
        if mask is not None:
            m = m & mask
        self.paint_mask(m, color, glow)

    def paint_gradient_y(self, y0, y1, c0, c1, mask=None):
        """Smoothly blend filled voxels from c0 at y0 to c1 at y1."""
        m = self.filled & (self.gy >= y0) & (self.gy <= y1)
        if mask is not None:
            m = m & mask
        t = np.clip((self.gy - y0) / max(1e-5, y1 - y0), 0.0, 1.0)
        c0a = np.asarray(c0, dtype=np.float32)
        c1a = np.asarray(c1, dtype=np.float32)
        blended = c0a + (c1a - c0a) * t[..., None]
        blended = np.broadcast_to(blended, self.rgb.shape)
        self.rgb[m] = blended[m]

    def paint_band(self, axis, v0, v1, color, glow=None, mask=None):
        """Repaint filled voxels inside [v0, v1) along axis 'x', 'y', or 'z'."""
        g = {"x": self.gx, "y": self.gy, "z": self.gz}[axis]
        m = (g >= v0) & (g < v1)
        if mask is not None:
            m = m & mask
        self.paint_mask(m, color, glow)

    def paint_near_line(self, a, b, radius, color, glow=None, mask=None):
        """Repaint filled voxels within radius of the 3D segment from a to b."""
        m = sd_capsule(self.gx, self.gy, self.gz, a, b, radius) <= 0.0
        if mask is not None:
            m = m & mask
        self.paint_mask(m, color, glow)

    def paint_near_point(self, p, radius, color, glow=None, mask=None):
        """Repaint filled voxels within radius of point p."""
        dx = self.gx - np.float32(p[0])
        dy = self.gy - np.float32(p[1])
        dz = self.gz - np.float32(p[2])
        m = (dx * dx + dy * dy + dz * dz) <= (radius * radius)
        if mask is not None:
            m = m & mask
        self.paint_mask(m, color, glow)

    def surface_exposure(self):
        """Return the number of empty 6-neighbors (0..6) for every voxel."""
        f = self.filled
        occ = np.zeros_like(f, dtype=np.uint8)
        occ[1:, :, :] += f[:-1, :, :]
        occ[:-1, :, :] += f[1:, :, :]
        occ[:, 1:, :] += f[:, :-1, :]
        occ[:, :-1, :] += f[:, 1:, :]
        occ[:, :, 1:] += f[:, :, :-1]
        occ[:, :, :-1] += f[:, :, 1:]
        return 6 - occ

    def paint_rim(self, color, glow=None, min_exposed=3, mask=None):
        """Paint sharp edges and outer rim voxels that have at least min_exposed empty sides."""
        m = self.filled & (self.surface_exposure() >= min_exposed)
        if mask is not None:
            m = m & mask
        self.paint_mask(m, color, glow)

    def fill_interior(self, color=None):
        """Fill completely enclosed air pockets so column run-length lists stay short."""
        f = self.filled
        # An air voxel surrounded along X, Y, and Z by filled voxels in the same row/col is interior.
        left = np.logical_or.accumulate(f, axis=0)
        right = np.logical_or.accumulate(f[::-1, :, :], axis=0)[::-1, :, :]
        down = np.logical_or.accumulate(f, axis=1)
        up = np.logical_or.accumulate(f[:, ::-1, :], axis=1)[:, ::-1, :]
        back = np.logical_or.accumulate(f, axis=2)
        front = np.logical_or.accumulate(f[:, :, ::-1], axis=2)[:, :, ::-1]
        interior = (~f) & left & right & down & up & back & front
        if not np.any(interior):
            return
        if color is None:
            # Copy nearest below-voxel colour so interior stays consistent.
            rgb_copy = self.rgb.copy()
            for iy in range(1, self.h):
                m = interior[:, iy, :]
                if np.any(m):
                    rgb_copy[:, iy, :][m] = rgb_copy[:, iy - 1, :][m]
            self.rgb[interior] = rgb_copy[interior]
        else:
            self.rgb[interior] = np.asarray(color, dtype=np.float32)
        self.filled[interior] = True
        self.glow[interior] = GLOW_NONE

    def ground(self):
        """Shift voxels vertically so the lowest filled voxel rests at y = 0."""
        ys = np.where(self.filled)[1]
        if len(ys) == 0:
            return
        min_y = int(ys.min())
        if min_y == 0:
            return
        self.filled = np.roll(self.filled, -min_y, axis=1)
        self.rgb = np.roll(self.rgb, -min_y, axis=1)
        self.glow = np.roll(self.glow, -min_y, axis=1)
        self.filled[:, -min_y:, :] = False
        self.rgb[:, -min_y:, :] = 0.0
        self.glow[:, -min_y:, :] = 0


class PoseState:
    """World positions and 3x3 orientations of all joints in a posed skeleton."""

    def __init__(self, pos, rot):
        self.pos = pos
        self.rot = rot

    def __getitem__(self, name):
        return self.pos[name]

    def world(self, name, offset):
        """Transform a local offset vector from joint space into model coordinates."""
        return self.pos[name] + self.rot[name] @ np.asarray(offset, dtype=np.float32)


class Skeleton:
    """Hierarchical joint tree evaluated from per-joint (pitch, yaw, roll) angles."""

    def __init__(self, joints):
        # joints: sequence of (name, parent_name_or_None, (ox, oy, oz))
        self.joints = [(n, p, np.asarray(o, dtype=np.float32)) for n, p, o in joints]

    def pose(self, angles=None, root=(0.0, 0.0, 0.0)):
        """Evaluate world positions and orientations for every joint."""
        angles = angles or {}
        r0 = np.asarray(angles.get("root", root), dtype=np.float32)
        pos, rot = {}, {}
        for name, parent, offset in self.joints:
            ang = angles.get(name, (0.0, 0.0, 0.0))
            local_r = rot_matrix(ang[0], ang[1], ang[2])
            if parent is None:
                pos[name] = r0 + offset
                rot[name] = local_r
            else:
                pos[name] = pos[parent] + rot[parent] @ offset
                rot[name] = rot[parent] @ local_r
        return PoseState(pos, rot)


def pose_lerp(a, b, t):
    """Interpolate two pose angle dictionaries (including optional 'root' offset)."""
    keys = set(a.keys()) | set(b.keys())
    out = {}
    for k in keys:
        va = a.get(k, (0.0, 0.0, 0.0))
        vb = b.get(k, (0.0, 0.0, 0.0))
        out[k] = (
            va[0] + (vb[0] - va[0]) * t,
            va[1] + (vb[1] - va[1]) * t,
            va[2] + (vb[2] - va[2]) * t,
        )
    return out


def pose_cycle(keyframes, n_frames, closed=True, ease=False):
    """Sample n_frames across a list of pose dictionaries, looped or open."""
    if n_frames <= 1:
        return [dict(keyframes[0])]
    m = len(keyframes)
    out = []
    for i in range(n_frames):
        u = (i / n_frames) * m if closed else (i / (n_frames - 1)) * (m - 1)
        idx = int(math.floor(u)) % m
        nxt = (idx + 1) % m if closed else min(idx + 1, m - 1)
        frac = u - math.floor(u)
        if ease:
            frac = 0.5 - 0.5 * math.cos(math.pi * frac)
        out.append(pose_lerp(keyframes[idx], keyframes[nxt], frac))
    return out


class ModelDef:
    """Complete sculpted model ready for quantization, export, and sheet rendering."""

    def __init__(self, name, vpm, groups, keep_ground=True):
        # groups: list of (pose_group_name, [Canvas, ...])
        self.name = name
        self.vpm = int(vpm)
        self.groups = [(g, list(poses)) for g, poses in groups]
        self.keep_ground = bool(keep_ground)

    def all_poses(self):
        """Return a flat list of (group_name, frame_idx, Canvas) for every pose."""
        out = []
        for gname, poses in self.groups:
            for i, c in enumerate(poses):
                out.append((gname, i, c))
        return out


def trim_model(model_def):
    """Compute a shared tight bounding box across all poses of model_def.

    Returns (w, d, h, anchor_x_16, anchor_z_16, trimmed_canvases) with dimensions
    verified to fit within 48 x 48 x 48.
    """
    poses = [c for _, _, c in model_def.all_poses()]
    assert poses, "model %s has no poses" % model_def.name
    ref = poses[0]
    for c in poses:
        assert (c.w, c.d, c.h, c.cx, c.cz) == (ref.w, ref.d, ref.h, ref.cx, ref.cz), (
            "all poses of %s must share canvas dimensions and origin" % model_def.name
        )
    union = np.zeros_like(ref.filled)
    for c in poses:
        union |= c.filled
    xs, ys, zs = np.where(union)
    assert len(xs) > 0, "model %s is completely empty" % model_def.name
    x0, x1 = int(xs.min()), int(xs.max()) + 1
    y0 = 0 if model_def.keep_ground else int(ys.min())
    y1 = int(ys.max()) + 1
    z0, z1 = int(zs.min()), int(zs.max()) + 1
    w, d, h = x1 - x0, z1 - z0, y1 - y0
    assert w <= 48 and d <= 48 and h <= 48, (
        "model %s exceeds 48^3 bounds: (%d, %d, %d)" % (model_def.name, w, d, h)
    )
    anchor_x = int(round((ref.cx - x0) * 16.0))
    anchor_z = int(round((ref.cz - z0) * 16.0))
    trimmed = []
    for c in poses:
        tc = Canvas(w, d, h, cx=ref.cx - x0, cz=ref.cz - z0)
        tc.filled = c.filled[x0:x1, y0:y1, z0:z1].copy()
        tc.rgb = c.rgb[x0:x1, y0:y1, z0:z1].copy()
        tc.glow = c.glow[x0:x1, y0:y1, z0:z1].copy()
        trimmed.append(tc)
    return w, d, h, anchor_x, anchor_z, trimmed
