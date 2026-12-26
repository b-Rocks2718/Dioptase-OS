"""The rock, terraces and earth slide. Elevations here name the top occupied
block. A quarter of the shell has slid into the east, damming the stream.
"""
import numpy as np
import worldkit as k

X, Z = np.ogrid[:k.SIZE, :k.SIZE]
Y = k.Y


def pad(w, a, b, top, material="loam", base=12, clear=72):
    """Make a level bench with solid foundations, removing any projecting rock."""
    k.brick(w, (a[0], base, a[1]), (b[0], top, b[1]), "mudstone")
    k.brick(w, (a[0], top-2, a[1]), (b[0], top, b[1]), material)
    k.brick(w, (a[0], top+1, a[1]), (b[0], clear, b[1]), "air")


def walk(w, points, width=4, surface="path", clearance=5):
    """Grade a road through the slide. Going uphill, the next landing wins."""
    for a, b in zip(points, points[1:]):
        n = max(abs(a[0]-b[0]), abs(a[2]-b[2]))
        if n < abs(a[1]-b[1]):
            raise ValueError(f"too steep for a walk from {a} to {b}")
        for x, y, z in np.rint(np.linspace(a, b, n+1)).astype(int):
            r = width//2
            k.brick(w, (x-r, y+1, z-r), (x+r, y+clearance, z+r), "air")
            k.brick(w, (x-r, y-3, z-r), (x+r, y-1, z+r), "mudstone")
            k.brick(w, (x-r, y, z-r), (x+r, y, z+r), surface)


def basin(w):
    """Cut the hollow, giving each wall a different profile of ribs and ledges."""
    grain = k.noise(X, Z, scale=29, octaves=2, seed=3)
    floor = k.smooth_floor(27+3*grain + 2*np.sin((X+Z)/31))
    k.cavern(w, floor=floor, radii=(114, 58, 113), center=(119, 64, 119),
             material=k.surface_material(floor, "humus", "loam", "mudstone"),
             bands=[("green", 4), ("opal", 1), ("green", 7), ("black", 3)])
    # Ridges wrap around the dome in three interrupted bands, leaving the
    # middle quiet against the silhouette of the crown.
    u, v = k.domain(X, Z, scale=42, strength=14, seed=15)
    radius = np.hypot(u-117, v-120)
    rim = radius[..., None]+.19*(Y-72)+1.8*np.sin(Y/6)
    exposed = k.wall_faces(w) | k.ceiling_faces(w)
    w.fill(exposed & (w.type == k.block("rind_green")) &
           ((abs(rim-105) < 1.3) | (abs(rim-110) < .7) | (abs(rim-95) < .5)), "rind_opal")
    for x, z, depth, top in [(12,85,9,75),(39,37,10,69),(86,20,14,82),
                              (138,19,13,70),(216,84,17,86),(210,177,18,72),
                              (173,207,16,69),(118,220,14,82),(93,211,10,63)]:
        kx, kz = (120-x)/105, (120-z)/105
        for i in range(3):
            dx, dz = depth*(1-.28*i)*kx, depth*(1-.28*i)*kz
            w.fill(k.cone((x+dx, 21, z+dz), (x+dx-6*kx, top+i*6, z+dz-6*kz),
                          depth+3-i*2, depth-6-i), "mudstone" if i < 2 else "rind_green")
        k.cluster(w, (x+dx-5*kx, top+7, z+dz-5*kz), height=13, count=4)
    # The raw edge of the slide is a broken arc with a shelf under its brow.
    d = np.hypot((u-185)*1.22, (v-123)*.77)
    h = np.clip(66-.18*d+grain*6 - np.maximum(d-45, 0)*1.32, 24, 61)
    mound = (X > 134) & (d < 70)
    w.fill(mound[..., None] & (Y >= 23) & (Y <= h[..., None]), "mudstone")
    w.fill(mound[..., None] & (Y > h[..., None]-16) & (Y <= h[..., None]), "loam")
    for i, z in enumerate((68, 95, 110, 153, 169)):
        x = (149, 144, 148, 146, 159)[i]
        w.fill(k.ellipsoid((x, 36, z), (11, 12+i, 12)), "mudstone")
        k.ledge(w, [(x+3, 40, z-8), (x-10, 40, z), (x+1, 40, z+9)], 6, 3, "loam")
    w.region[:] = np.where(X >= 137+4*grain, 3, np.where(Z < 122+5*grain, 2, 1))
    w.region[np.hypot(X-120, Z-120) < 24+3*grain] = 0


def terraces(w):
    """Five garden levels. A separate low landing catches a missed crossing."""
    pad(w, (35, 181), (54, 200), 57)
    pad(w, (55, 181), (63, 200), 49)
    pad(w, (64, 177), (88, 202), 57)
    pad(w, (52, 150), (98, 176), 49)
    pad(w, (49, 138), (101, 149), 39)
    pad(w, (50, 123), (103, 137), 29)
    # A seam of old retaining stone ties the steps to the fall of the land.
    for z, top, base, left, right in ((177,57,49,64,88), (150,49,39,52,98), (138,39,29,49,101)):
        k.brick(w, (left, base, z), (right, top-1, z), "old_brick")
        k.brick(w, (left, top, z), (right, top, z), "old_carved")
    k.stairs(w, [(69, 49, 150), (69, 39, 140)], 4)
    # The dry race winds to the garden gate, the other road to the tree hall.
    walk(w, [(89,29,129),(69,29,129),(52,27,112),(42,26,80)], 4)
    walk(w, [(88,29,129),(102,28,136),(120,27,139),(134,28,137)], 4)
    walk(w, [(91,27,92),(115,27,85),(137,29,83)], 4)
    k.stairs(w, [(83, 39, 138), (83, 29, 128)], 4)


def build(w):
    """Reserve the central hall and the tree's mass before composing each view."""
    basin(w)
    terraces(w)
    # The wash behind the retaining wall drains through a natural conduit.
    gallery = [(74,32,206),(82,31,208),(94,30,208),(103,30,207),(111,29,196)]
    k.gallery(w,gallery,5,6)
    walk(w,[(x,y-1,z) for x,y,z in gallery],3,"clay",4)
    pad(w, (106, 106), (134, 141), 27, "humus")
