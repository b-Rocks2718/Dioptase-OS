"""Find land poking through the detailed road mesh. Work on file coordinates,
including chunk scale, so the check sees exactly the vertices that will draw.
A plan grid finds candidate pairs. Clip each land triangle to the road triangle
under it, then to the open interval between road height and three metres up.
"""
from collections import defaultdict
from struct import unpack_from

UNIT = 256
SAMPLE = 4
CELL = 16 * UNIT
FACE_ROAD = 16
LAND = {'rock', 'rock_wet', 'grass', 'grass_dry', 'sand'}
HEIGHT = 3 * UNIT


def clip(poly, distances):
    """Keep the positive half-plane of a linear function sampled at the vertices."""
    out = []
    a, u = poly[-1], distances[-1]
    for b, v in zip(poly, distances):
        if (u > 0) != (v > 0):
            t = u / (u-v)
            out.append(tuple(x+(y-x)*t for x, y in zip(a,b)))
        if v > 0:
            out.append(b)
        a, u = b, v
    return out


def overlap(land, road):
    """Return an interior point and its vertical gap. Ignore zero-area contacts."""
    a, b, c = road
    dx, dy, dz = (v-u for u,v in zip(a,b))
    ex, ey, ez = (v-u for u,v in zip(a,c))
    det = dx*ey-dy*ex
    if not det:
        return
    for p, q in ((a,b), (b,c), (c,a)):
        left, up = q[0]-p[0], q[1]-p[1]
        land = clip(land, [det*(left*(y-p[1])-up*(x-p[0])) for x,y,z in land])
        if len(land) < 3:
            return
    zx, zy = (dz*ey-dy*ez)/det, (dx*ez-dz*ex)/det
    poly = [(x,y,z-a[2]-zx*(x-a[0])-zy*(y-a[1])) for x,y,z in land]
    poly = clip(poly, [gap for x,y,gap in poly])
    if len(poly) < 3:
        return
    poly = clip(poly, [HEIGHT-gap for x,y,gap in poly])
    if len(poly) < 3:
        return
    area = sum(p[0]*q[1]-p[1]*q[0] for p,q in zip(poly,poly[1:]+poly[:1]))
    if abs(area) < 1:  # less than half a square file unit
        return
    x,y,gap = (sum(column)/len(poly) for column in zip(*poly))
    return x,y,a[2]+zx*(x-a[0])+zy*(y-a[1]),gap


def cells(points):
    """Cover the XY bounding box, including tiles west and south of zero."""
    x, y, _ = zip(*points)
    for i in range(min(x)//CELL, max(x)//CELL+1):
        for j in range(min(y)//CELL, max(y)//CELL+1):
            yield i,j


def closest(point, segments, local=None):
    """Locate the closest road in 3D so bridges use the correct edge."""
    if local is not None:
        ix,iy = int(point[0]//CELL),int(point[1]//CELL)
        candidates = (s for u in range(ix-1,ix+2) for v in range(iy-1,iy+2)
                      for s in local.get((u,v), ()))
    else:
        candidates = segments
    best = float('inf')
    for edge, name, metres, a, d, length2 in candidates:
        x,y,z = (v-u for u,v in zip(a,point))
        u,v,w = d
        t = min(1,max(0,(u*x+v*y+w*z)/length2)) if length2 else 0
        dist = (x-u*t)**2+(y-v*t)**2+(z-w*t)**2
        if dist < best:
            best = dist
            place = edge,name,metres+t*SAMPLE
    # A very wide edge can lie outside all nine neighbouring grid cells.
    if local is not None and best >= CELL**2:
        return closest(point, segments)
    return place


def inspect(path, extra=()):
    """Report each offending file face once per edge, with a point inside the overlap."""
    data = path.read_bytes()
    h = unpack_from('<41i',data)

    def name(off):
        """Resolve a name relative to the string pool, allowing unnamed edges."""
        return data[h[25]+off:data.index(b'\0',h[25]+off)].decode() if off >= 0 else '-'

    textures = [name(i) for i in unpack_from(f'<{h[14]}i',data,h[26])]
    ground = LAND.union(extra)
    segments, local = [], defaultdict(list)
    for edge in range(h[3]):
        first, count, off = unpack_from('<3i',data,h[15]+edge*96)
        label = name(off)
        for i in range(count):
            p = unpack_from('<3i',data,h[16]+(first+i)*40)
            if i:
                d = tuple(v-u for u,v in zip(prev,p))
                segments.append((edge,label,(i-1)*SAMPLE,prev,d,sum(k*k for k in d)))
                for tile in cells((prev,p)):
                    local[tile].append(segments[-1])
            prev = p
    grid, terrain = defaultdict(list), []
    for chunk in range(h[5]):
        c = unpack_from('<8i8h',data,h[17]+48*chunk)
        points = []
        for i in range(c[8]):
            offsets = unpack_from('<3h',data,h[18]+12*(c[4]+i))
            points.append(tuple(o+(v << c[14]) for o,v in zip(c,offsets)))
        for face in range(c[5],c[5]+c[10]):
            a,b,e,f,tex,flags = unpack_from('<4Bhh',data,h[19]+24*face)
            road = flags & FACE_ROAD
            if not road and textures[tex] not in ground:
                continue
            for indices in ([(a,b,e)] if e == f else [(a,b,e),(a,e,f)]):
                tri = tuple(points[i] for i in indices)
                if road:
                    for k in cells(tri):
                        grid[k].append(tri)
                else:
                    terrain.append((chunk,face,textures[tex],tri))
    hits = {}
    for chunk,face,tex,triangle in terrain:
        if all(k not in grid for k in cells(triangle)):
            continue
        x,y,z = zip(*triangle)
        lo,hi = (min(x),min(y),min(z)-HEIGHT), (max(x),max(y),max(z))
        for road in dict.fromkeys(t for k in cells(triangle) for t in grid.get(k,())):
            if any(max(axis)<=u or min(axis)>=v for axis,u,v in zip(zip(*road),lo,hi)):
                continue
            hit = overlap(triangle,road)
            if hit is None:
                continue
            px,py,pz,gap = hit
            edge,label,m = closest((px,py,pz),segments,local)
            key = edge,face
            if key not in hits or gap > hits[key][-1]:
                hits[key] = edge,m,label,chunk,face,tex,px,py,gap
    for edge,m,label,chunk,face,tex,x,y,gap in sorted(hits.values()):
        yield (f'{path}: error: edge {edge} {label} at {m:.1f} m: chunk {chunk} face {face} '
               f'{tex} lies {gap/UNIT:.3f} m above the road at ({x/UNIT:.2f}, {y/UNIT:.2f})')
