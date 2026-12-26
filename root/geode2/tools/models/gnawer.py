"""The gnawer: a 1.8 m armoured burrowing grub (16 voxels per metre).

Built from six overlapping chitin plates over a pale segmented underbelly,
stubby crawling legs, and heavy curved bone-ivory digging mandibles. Includes
crawl, bite, curl (defensive pillbug ball), and dig poses.
"""
import math
import numpy as np
import vox

SHELL_DARK = (0.24, 0.20, 0.14)
SHELL_MID = (0.38, 0.32, 0.22)
SHELL_RIDGE = (0.54, 0.46, 0.30)
BELLY = (0.64, 0.56, 0.44)
MANDIBLE = (0.86, 0.80, 0.66)
EYE_COL = (1.00, 0.72, 0.24)
SOIL_CLOD = (0.26, 0.18, 0.12)


def _sculpt_body(seg_centers, seg_radii, seg_pitches, jaw_open=0.0, clods=None):
    """Assemble the segmented armoured grub from per-segment centers and radii."""
    c = vox.Canvas(22, 34, 22)
    n = len(seg_centers)

    # Fleshy underbelly linking all segments smoothly.
    belly = c.sdf()
    for i in range(n - 1):
        a = seg_centers[i] + np.array([0.0, -0.5, 0.0], dtype=np.float32)
        b = seg_centers[i + 1] + np.array([0.0, -0.5, 0.0], dtype=np.float32)
        belly.capsule(a, b, seg_radii[i] * 0.78, seg_radii[i + 1] * 0.78, k=0.9)
    c.fill_sdf(belly, BELLY)

    # Stubby digging legs along the middle segments.
    for i in range(1, n - 1):
        ctr = seg_centers[i]
        r = seg_radii[i]
        for sgn in (-1.0, 1.0):
            hip = ctr + np.array([sgn * r * 0.65, -r * 0.35, 0.0], dtype=np.float32)
            foot = ctr + np.array([sgn * (r * 0.95 + 0.9), -r * 0.95, 0.5], dtype=np.float32)
            c.capsule(hip, foot, 0.85, 0.65, SHELL_DARK)

    # Overlapping curved dorsal chitin plates with raised back ridges.
    for i in range(n):
        ctr = seg_centers[i]
        r = seg_radii[i]
        rot = vox.rot_matrix(pitch=seg_pitches[i])
        plate_ctr = ctr + rot @ np.array([0.0, r * 0.28, -0.2], dtype=np.float32)
        m = c.ellipsoid(plate_ctr, (r * 1.08, r * 0.88, r * 0.78), SHELL_MID, rot=rot)
        # Raised armour crest band along the upper dorsal edge of each plate.
        crest = ctr + rot @ np.array([0.0, r * 0.96, -0.35], dtype=np.float32)
        c.ellipsoid(crest, (r * 0.72, 0.95, 0.95), SHELL_RIDGE, rot=rot)
        c.paint_near_point(ctr + rot @ np.array([0.0, -r * 0.4, 0.0], dtype=np.float32),
                           r * 0.75, SHELL_DARK, mask=m)

    # Heavy curved digging mandibles projecting from the front head segment (index 0).
    h_ctr = seg_centers[0]
    h_r = seg_radii[0]
    h_rot = vox.rot_matrix(pitch=seg_pitches[0])
    for sgn in (-1.0, 1.0):
        j_rot = h_rot @ vox.rot_matrix(yaw=sgn * (14.0 + jaw_open))
        base = h_ctr + h_rot @ np.array([sgn * h_r * 0.52, -0.4, h_r * 0.55], dtype=np.float32)
        mid = base + j_rot @ np.array([sgn * 1.5, -0.2, 2.8], dtype=np.float32)
        tip = mid + j_rot @ np.array([-sgn * (1.2 - jaw_open * 0.02), 0.2, 2.3], dtype=np.float32)
        c.capsule(base, mid, 1.15, 0.85, MANDIBLE)
        c.capsule(mid, tip, 0.85, 0.48, MANDIBLE)
        # Small amber sensor-eyes tucked safely under the head armour brow.
        eye = h_ctr + h_rot @ np.array([sgn * h_r * 0.68, 0.75, h_r * 0.68], dtype=np.float32)
        c.ellipsoid(eye, (0.68, 0.68, 0.68), EYE_COL, glow=vox.GLOW_OWN)

    if clods:
        for cp, cr in clods:
            c.ellipsoid(cp, (cr, cr * 0.85, cr), SOIL_CLOD)

    c.fill_interior(BELLY)
    c.ground()
    return c


def _make_crawl(phase):
    """Peristaltic crawling wave rippling from tail to head."""
    # 6 segments from head (index 0, +z) to tail (index 5, -z).
    radii = [3.6, 4.4, 4.7, 4.6, 4.1, 3.2]
    base_z = [10.8, 6.2, 1.4, -3.4, -8.0, -12.0]
    centers, pitches = [], []
    for i in range(6):
        w = math.sin(phase - i * 1.05)
        arch = max(0.0, w) * 2.2
        z_shift = 0.9 * math.cos(phase - i * 1.05)
        centers.append(np.array([0.0, radii[i] + arch, base_z[i] + z_shift], dtype=np.float32))
        pitches.append(-12.0 * math.cos(phase - i * 1.05))
    return _sculpt_body(centers, radii, pitches, jaw_open=4.0 + 6.0 * math.sin(phase))


def _make_bite(step):
    """Rear head slightly upward and snap mandibles wide open then shut."""
    radii = [3.7, 4.4, 4.7, 4.6, 4.1, 3.2]
    lift = (1.6, 3.4, 1.2)[step]
    jaw = (22.0, 38.0, -10.0)[step]
    z_fwd = (0.0, 1.2, 2.2)[step]
    base_z = [10.8 + z_fwd, 6.2 + z_fwd * 0.6, 1.4, -3.4, -8.0, -12.0]
    ys = [3.8 + lift, 4.5 + lift * 0.55, 4.7, 4.6, 4.1, 3.2]
    pitches = [-14.0 - lift * 4.0, -8.0, 0.0, 4.0, 6.0, 8.0]
    centers = [np.array([0.0, ys[i], base_z[i]], dtype=np.float32) for i in range(6)]
    return _sculpt_body(centers, radii, pitches, jaw_open=jaw)


def _make_curl(step):
    """Roll smoothly from an arched hunch into a tight armoured sphere."""
    radii = [3.6, 4.4, 4.7, 4.6, 4.1, 3.2]
    t = (step + 1) / 3.0
    centers, pitches = [], []
    # Trace an arc that closes into a circle of radius ~4.6 at t=1.
    arc_span = math.radians(70.0 + 235.0 * t)
    ring_r = 12.0 - 7.4 * t
    cy = 4.6 + 2.4 * t
    for i in range(6):
        u = (i / 5.0 - 0.5) * arc_span
        z = math.sin(-u) * ring_r
        y = cy + math.cos(u) * ring_r - (ring_r - 3.6) * (1.0 - t)
        centers.append(np.array([0.0, y, z], dtype=np.float32))
        pitches.append(math.degrees(-u))
    return _sculpt_body(centers, radii, pitches, jaw_open=-6.0)


def _make_dig(step):
    """Head pitched downward churning soil, rear arched high, clods flying back."""
    radii = [3.7, 4.4, 4.7, 4.6, 4.1, 3.2]
    sway = math.sin(step * math.tau / 4.0)
    centers = [
        np.array([sway * 1.1, 3.2, 10.6], dtype=np.float32),
        np.array([sway * 0.5, 5.4, 6.4], dtype=np.float32),
        np.array([0.0, 7.6, 1.8], dtype=np.float32),
        np.array([0.0, 7.4, -3.0], dtype=np.float32),
        np.array([0.0, 5.6, -7.4], dtype=np.float32),
        np.array([0.0, 3.6, -11.2], dtype=np.float32),
    ]
    pitches = [36.0, 26.0, 8.0, -14.0, -24.0, -20.0]
    # Clods kicked backward in an arc above the burrowing head.
    clods = [
        ((-4.2 - step * 0.4, 3.2 + (step % 2) * 2.2, 6.5 - step * 2.4), 1.05),
        ((4.4 + step * 0.3, 4.4 + ((step + 1) % 2) * 2.0, 5.0 - step * 2.6), 0.95),
    ]
    return _sculpt_body(centers, radii, pitches, jaw_open=12.0 + 18.0 * abs(sway), clods=clods)


def build():
    """Construct the gnawer ModelDef with crawl, bite, curl, and dig poses."""
    crawl = [_make_crawl(i * math.tau / 6.0) for i in range(6)]
    bite = [_make_bite(i) for i in range(3)]
    curl = [_make_curl(i) for i in range(3)]
    dig = [_make_dig(i) for i in range(4)]
    return vox.ModelDef(
        "gnawer",
        16,
        [("crawl", crawl), ("bite", bite), ("curl", curl), ("dig", dig)],
    )
