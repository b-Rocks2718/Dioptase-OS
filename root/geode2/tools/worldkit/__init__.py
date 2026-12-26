"""Sculpt GEODE 2 worlds in block coordinates. Shapes and marks use x,y,z,
while the last axis in each volume is the contiguous vertical y column.
"""
from .canvas import World, block, SIZE, HEIGHT, SHAPE, X, Z, Y
from .marks import KINDS, WORLDS
from .fields import noise, worley, domain, heightmap, strata, surface_material
from .shapes import (Shape, ellipsoid, box, cylinder, cone, capsule, torus, tube,
                     slab, prism, wedge, union, smooth_union, subtract, intersect,
                     shell, warp, curve_distance, spline)
from .terrain import (top_faces, wall_faces, ceiling_faces, paint, scatter, smooth_floor,
                      erode, cavern, seal, cluster, dripstone, terrace, ledge, gallery,
                      chimney, rooms)
from .things import (brick, stamp, rubble, collapse, ruins, pillar, arch, bridge, stairs, ladder, wall,
                     colonnade, gateway, house, tower, root, tree, mushroom, vein, boulder)
from .water import lake, river, waterfall, settle
from .checks import routes
