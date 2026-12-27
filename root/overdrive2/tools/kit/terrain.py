"""Small road-aligned strips meet a coarse shared hillside. Trim a section
at the bisector with a competing road and before the centre of a turn.
Use the actual paving triangles to keep the final mesh below the tyres.
"""
import numpy as np

from .world import NEAR, ALWAYS, FAR, ROAD
from mkroad.clearance import UNIT, cells, overlap


def paving(world):
    """Index detailed road triangles on the same lattice as the mapped file."""
    grid = {}
    for group in world.faces.values():
        for _, flags, layer, corners, _ in group:
            if layer == FAR or not flags & ROAD:
                continue
            p = lattice(corners)
            for tri in triangles(p):
                for tile in cells(tri):
                    grid.setdefault(tile, []).append(tri)
    return grid


def lattice(corners):
    """Match raw millimetres followed by signed rounding to 1/256 m."""
    return [tuple(int(round(round(float(x), 3)*UNIT)) for x in p) for p in corners]


def triangles(p):
    """Quads always split along the first to third corner."""
    yield tuple(p[:3])
    if len(p) == 4:
        yield p[0], p[2], p[3]


class Ground:
    """The visible near mesh indexed for planting after the banks settle."""

    def __init__(self):
        """Keep a short list of triangles for each patch of hillside."""
        self.cells = {}
        self.step = 24

    def add(self, p):
        """Preserve the diagonal used by the road compiler on a twisted quad."""
        x0,y0 = np.floor(p[:,:2].min(0)/self.step).astype(int)
        x1,y1 = np.floor(p[:,:2].max(0)/self.step).astype(int)
        for a,b,c in triangles(p):
            u,v = b-a,c-a
            area = u[0]*v[1]-u[1]*v[0]
            if abs(area) < 1e-8:
                continue
            plane = (*a,*u,*v,1/area)
            for i in range(x0,x1+1):
                for j in range(y0,y1+1):
                    self.cells.setdefault((i,j),[]).append(plane)

    def at(self, x, y):
        """Return the uppermost overlapping bank or None in a gap or at sea."""
        z = None
        key = (x//self.step,y//self.step)
        for x0,y0,z0,ux,uy,uz,vx,vy,vz,inv in self.cells.get(key,()):
            a = ((x-x0)*vy-(y-y0)*vx)*inv
            b = ((y-y0)*ux-(x-x0)*uy)*inv
            if a >= -1e-8 and b >= -1e-8 and a+b <= 1+1e-8:
                h = z0+a*uz+b*vz
                if z is None or h > z:
                    z = h
        return z


def settle(faces, grid):
    """Lower vertices shared by offending patches, including at hairpins.
    A tunnel ceiling above the three-metre clearance envelope stays intact.
    Repeat for neighbours whose slope changed when their shared edge moved.
    """
    if not grid:
        return
    adjacent, candidates = {}, {}
    for i, (p, *_) in enumerate(faces):
        for v in p:
            adjacent.setdefault(tuple(v[:2]), []).append((i, v))
        nearby = dict.fromkeys(t for k in cells(lattice(p)) for t in grid.get(k, ()))
        if nearby:
            candidates[i] = list(nearby)
    pending = set(candidates)
    while pending:
        i = pending.pop()
        points = faces[i][0]
        p = lattice(points)
        low, high = min(v[2] for v in p), max(v[2] for v in p)
        for road in candidates[i]:
            floor = min(v[2] for v in road)
            if floor >= high or max(v[2] for v in road)+3*UNIT <= low:
                continue
            if not any(overlap(t,road) for t in triangles(p)):
                continue
            for v in points:
                limit = floor/UNIT - .25
                for j, q in adjacent[tuple(v[:2])]:
                    if q[2] > limit:
                        q[2] = limit
                        if j in candidates:
                            pending.add(j)
            break


def fit_verges(world, materials):
    """Lower hand-laid banks over nearby paving, including the far substitutes.

    The vertex arrays belong to the world. Only shoulder strips in road
    groups participate, leaving buildings and tunnel linings intact.
    """
    pictures = {world.tex.get(tex) for tex in materials}
    faces = []
    for (tag, *_), group in world.faces.items():
        if not isinstance(tag, tuple) or tag[0] != "road":
            continue
        for tex, flags, layer, corners, _ in group:
            if tex in pictures and not flags & ROAD:
                faces.append((corners, layer, tag))
    settle(faces, paving(world))


def reaches(land, r, s, side, edge, width, direction, max_reach):
    """Intersect each outward ray with the nearest competing road's bisector.
    Solve |p + td - q| = t + other_half for t. Exclude local samples along
    this road, but keep any returning leg. Constrain bends before smoothing.
    """
    ahead = r.line.at(s)[1]
    bend = (np.gradient(ahead, s, axis=0)*direction).sum(1)
    bound = np.minimum(max_reach, .8/np.maximum(1e-6, bend)-width)
    for i, p in enumerate(edge):
        cx, cy = np.floor(p[:2]/64).astype(int)
        ids = [k for x in range(cx-2,cx+3) for y in range(cy-2,cy+3)
               for k in land.cells.get((x,y), ())]
        others = land.roads[ids]
        delta = others[:,:2]-p[:2]
        along = delta @ direction[i,:2]
        half = np.where((delta*others[:,3:5]).sum(1) > 0, others[:,5], others[:,6])
        here = ((land.owner[ids] != r) | (np.abs(land.station[ids]-s[i]) > 48)) & (along > 0)
        if here.any():
            t = ((delta**2).sum(1)-half**2)/(2*np.maximum(.01, along+half))
            bound[i] = min(bound[i], t[here].min())
    bound = np.maximum(.3, bound)
    for _ in range(2):
        bound = np.minimum(bound, np.convolve(np.pad(bound,1,mode='edge'), [.25,.5,.25], 'valid'))
    return bound


def ribbons(land, faces, step, reach):
    """An independent near and poor run in each 36 m bin, including cut ends."""
    land.covered = np.zeros((len(land.roads),2))
    land.rims = []
    for r in land.world.roads:
        cuts = sorted(r.cuts | {x for a,b,_ in r.free for x in (a,b)})
        for a,b in zip(cuts,cuts[1:]):
            if b-a < .01 or any(l <= (a+b)/2 <= h for l,h,_ in r.free):
                continue
            spacing = step(r,a,b) if callable(step) else step
            n = max(1, int(np.ceil((b-a)/(3*spacing))))
            s = np.linspace(a,b,n*3+1)
            left,right = r.halves(s,(a,b))
            for side,width in ((-1,left),(1,right)):
                edge = r.place(s,side*width)
                direction = side*r.line.at(s)[3]
                length = reaches(land,r,s,side,edge,width,direction,reach)
                ids = (land.owner==r) & (land.station>=a) & (land.station<=b)
                land.covered[ids,int(side>0)] = np.interp(land.station[ids],s,length)
                # A small horizontal overlap hides the chord between road and
                # ribbon samples. Keep the innermost row below the paving.
                x = length[:,None]*np.array([0,.075,.225,.5,1])
                x[:,0] = -.5
                p = edge[:,None,:]+direction[:,None,:]*x[:,:,None]
                p[:,:,2] = land.height(p[:,:,0],p[:,:,1])
                p[:,0,2] = edge[:,2]-.18
                for i in range(len(s)-1):
                    land.rims.append((p[i,4],p[i+1,4],direction[i]+direction[i+1],('bank',r.name,side,a,i//3)))
                for end,i in ((a,0),(b,-1)):
                    if any(l-.01 <= end <= h+.01 for l,h,_ in r.free):
                        ahead = r.line.at(end)[1]*(1 if i else -1)
                        for u,v in zip(p[i],p[i][1:]):
                            land.rims.append((u,v,ahead,('bank',r.name,side,a,0 if i==0 else (len(s)-2)//3)))
                for stride, bands, layer in ((1,(0,1,2,3,4),NEAR),(3,(0,2,4),FAR)):
                    for i in range(0,len(s)-1,stride):
                        tag = ('bank', r.name, side, a, i//3)
                        for u,v in zip(bands,bands[1:]):
                            q = np.array([p[i,u],p[i+stride,u],p[i+stride,v],p[i,v]])
                            faces.append((q if side>0 else q[::-1], layer, tag, 1))


def gores(world, faces):
    """Span the narrow wedge between adjacent paving edges at each fork."""
    for r in world.roads:
        for joint,end,branch in r.joints:
            port = joint.port
            sign = -1 if port.turned else 1
            side = sign * (1 if joint.x>=0 else -1)
            delta = sign * (-1 if end else 1)
            length = min(60,branch.length,port.s if delta<0 else r.length-port.s)
            if length < .1:
                continue
            s = np.linspace(0,length,7)
            a = r.place(port.s+delta*s,side*(r.half-.15),-.12)
            b = branch.place(branch.length-s if end else s,-sign*side*(branch.half-.15),-.12)
            # The ends tuck under both roads. Give the lighting bake
            # two more rows outside the paving so the sky can reach
            # visible ground, even where both ends are fully in shadow.
            width = np.linalg.norm(a-b,axis=1)
            inset = (b-a)*np.minimum(.3, 1.65/np.maximum(.01,width))[:,None]
            for lo,hi in ((a,a+inset),(a+inset,b-inset),(b-inset,b)):
                for i in range(len(s)-1):
                    q = np.array([lo[i],lo[i+1],hi[i+1],hi[i]])
                    if np.linalg.norm(q[0]-q[3]) < .01:
                        q = q[:3]
                    faces.append((q,ALWAYS,('fork',branch.name,end),1))


def hills(land, faces, reach, middle, far_cell, far_reach, closed=False):
    """Batch shared grid heights. Only cells which reach outside the strip
    footprint are needed. A half-size transition row overlaps the ribbons.
    """
    xy = land.roads[:,:2]
    if not len(xy):
        return
    lo = np.floor((xy.min(0)-far_reach)/far_cell).astype(int)
    hi = np.ceil((xy.max(0)+far_reach)/far_cell).astype(int)
    grid, tiles = {}, []
    for i in range(lo[0],hi[0]):
        for j in range(lo[1],hi[1]):
            cx,cy = (i+.5)*far_cell,(j+.5)*far_cell
            d = np.sqrt(((xy[:,0]-cx)**2+(xy[:,1]-cy)**2).min())
            if d>far_reach:
                continue
            n = 2 if d < middle else 1
            tag = ('hill', i//2, j//2)
            size = far_cell/n
            for u in range(n):
                for v in range(n):
                    x,y = i*far_cell+u*size,j*far_cell+v*size
                    pts = ((x,y),(x,y+size),(x+size,y+size),(x+size,y))
                    tiles.append(([grid.setdefault(k,len(grid)) for k in pts],tag,4//n))
    if not tiles:
        return
    points = np.array(list(grid))
    z = land.height(*points.T)
    def beyond(points):
        """How far places are outside all banks, negative within one."""
        out = np.empty(len(points))
        for i in range(0,len(points),128):
            q = points[i:i+128]
            d2 = (q[:,None,0]-xy[:,0])**2+(q[:,None,1]-xy[:,1])**2
            across = (q[:,None,0]-xy[:,0])*land.roads[:,3]+(q[:,None,1]-xy[:,1])*land.roads[:,4]
            extent = np.where(across>0,land.covered[:,1]+land.roads[:,6],land.covered[:,0]+land.roads[:,5])
            # A bank lies beside its road, not before its end: samples stand every four metres, so whoever is
            # farther along than that from one of them is not beside it. Any road's bank covers.
            beside = d2-across**2 < 25
            out[i:i+len(q)] = np.where(beside,np.sqrt(d2)-extent,1000).min(1)
        return out
    outside = beyond(points)
    vertices = np.c_[points,z-1]
    kept = [t for t in tiles if outside[t[0]].max() >= -6]
    under = [t for t in tiles if outside[t[0]].max() < -6] if closed else []
    if under:
        # Four corners under the banks of different roads may still have daylight between them.
        probes = np.array([[points[i].mean(0),*((points[i]+points[i[1:]+i[:1]])/2)] for i,_,_ in under])
        kept += [t for t,o in zip(under,beyond(probes.reshape(-1,2)).reshape(-1,5).max(1)) if o > 0]
    # A piece that lies partly under a bank is quartered: a plane thirty metres wide would come out of the
    # hollow that the road lies in. Towards neighbours that stay whole its edges stay straight.
    split = [outside[t[0]].min() < 0 for t in kept]
    whole = {tuple(sorted(e)) for (i,_,_),s in zip(kept,split) if not s for e in zip(i,i[1:]+i[:1])}
    # At the outer edge of the fine grid two short sides meet one
    # coarse side. Seat their common corner on the long edge, then
    # constrain any quarter-points in exactly the same way.
    for (i,_,scale),s in zip(kept,split):
        if scale != 4:
            continue
        for a,b in zip(i,i[1:]+i[:1]):
            mid = grid.get(tuple((points[a]+points[b])*.5))
            if mid is None:
                continue
            if not s:
                vertices[mid] = (vertices[a]+vertices[b])*.5
            whole.update((tuple(sorted((a,mid))),tuple(sorted((mid,b)))))
    middles, wanted = {}, []
    for (i,_,_),s in zip(kept,split):
        if s:
            for e in [*zip(i,i[1:]+i[:1]),tuple(i)]:
                key = tuple(sorted(e))
                if key not in middles:
                    middles[key] = len(wanted)
                    wanted.append(points[list(e)].mean(0))
    if wanted:
        wanted = np.array(wanted)
        halfway = beyond(wanted) if closed else None
        between = np.c_[wanted,land.height(*wanted.T)-1]
        for key,k in middles.items():
            if key in whole:
                between[k] = vertices[list(key)].mean(0)
    first = len(faces)
    for (i,tag,scale),s in zip(kept,split):
        if not s:
            faces.append((vertices[i],ALWAYS,tag,scale))
            continue
        centre = middles[tuple(sorted(i))]
        edges = [middles[tuple(sorted(e))] for e in zip(i,i[1:]+i[:1])]
        for k in range(4):
            around = [halfway[m] for m in (centre,edges[k],edges[k-1])] if closed else [outside[i[k-1]],outside[i[(k+1)%4]]]
            if outside[i[k]] < -9 and max(around) < 0:
                continue
            faces.append((np.array([vertices[i[k]],between[edges[k]],between[centre],between[edges[k-1]]]),ALWAYS,tag,max(scale//2,1)))
    if not closed:
        return
    # Edges that belong to one piece only. Where a whole side meets two halves nothing is open, either.
    once = {}
    for p,_,tag,_ in faces[first:]:
        for u,v,w in zip(p,(*p[1:],p[0]),(*p[2:],p[0],p[1])):
            key = tuple(sorted((tuple(np.round(u[:2],2)),tuple(np.round(v[:2],2)))))
            once[key] = None if key in once else (u,v,w,tag)
    for edge in once.values():
        if edge:
            u,v,w,tag = edge
            out = np.array([v[1]-u[1],u[0]-v[0],0])
            land.rims.append((u,v,out if out @ (w-u) < 0 else -out,tag))


def curtains(land, paint, texels, cover, skip):
    """Hang a rock face wherever the land breaks off above lower land: at the
    seam between two roads at different heights, at the end of a bank beside
    a bridge, along a piece of hillside whose neighbour lies under a bank.
    Without it one looks in under the upper piece from the lower road. Over a
    road, bridges and tunnels included, it ends well above whoever drives there.
    """
    drives = []
    for r in land.world.roads:
        s = np.linspace(0,r.length,max(2,int(r.length/3)))
        p,ahead,_,right = r.line.at(s)
        left,half = r.halves(s)
        drives.append(np.c_[p,ahead[:,:2],right[:,:2],left+.6,half+.6])
    drives = np.vstack(drives)
    cells = {}
    for i,(cx,cy) in enumerate((drives[:,:2]//32).astype(int)):
        cells.setdefault((cx,cy),[]).append(i)

    def headroom(u, v, low):
        """The height above which a wall between two places leaves every road free."""
        for t in np.linspace(0,1,9):
            x,y,z = u+(v-u)*t
            cx,cy = int(x//32),int(y//32)
            near = drives[[i for a in (-1,0,1) for b in (-1,0,1) for i in cells.get((cx+a,cy+b),())]]
            if not len(near):
                continue
            d = np.array([x,y])-near[:,:2]
            along,across = (d*near[:,3:5]).sum(1),(d*near[:,5:7]).sum(1)
            over = near[(np.abs(along) < 2.2) & (across > -near[:,7]) & (across < near[:,8]) & (near[:,2] < z+.5) & (near[:,2]+9.5 > low)]
            if len(over):
                low = max(low,over[:,2].max()+9.5)
        return low

    for u,v,out,tag in land.rims:
        long = np.linalg.norm(u[:2]-v[:2])
        if long < .2 or skip and skip(*u) and skip(*v):
            continue
        out = out[:2]/max(.001,np.linalg.norm(out[:2]))
        foot = []
        for t in (.05,.5,.95):
            q = u+(v-u)*t
            x,y = q[:2]+out*.6
            g = land.ground.at(x,y)
            if g is None:
                g = float(land.base(np.array([x]),np.array([y]))[0])
            foot.append(g-q[2])
        if min(foot) > -1:
            continue
        low = [u[2]+min(foot[0],foot[1],0)-.4,v[2]+min(foot[1],foot[2],0)-.4]
        free = headroom(u,v,min(low))
        low = [min(max(low[0],free),u[2]),min(max(low[1],free),v[2])] if free > min(low) else low
        if max(u[2]-low[0],v[2]-low[1]) < .5:
            continue
        n = int(np.ceil(max(u[2]-low[0],v[2]-low[1])/12))
        for k in range(n):
            hi,lo = k/n,(k+1)/n
            q = np.array([(*u[:2],u[2]+(low[0]-u[2])*hi),(*v[:2],v[2]+(low[1]-v[2])*hi),
                          (*v[:2],v[2]+(low[1]-v[2])*lo),(*u[:2],u[2]+(low[0]-u[2])*lo)])
            normal = np.cross(q[2]-q[0],q[3]-q[1])
            if np.linalg.norm(normal) < .001:
                continue
            if normal[:2] @ out > 0:
                q = q[::-1]
            tex = paint(*q.mean(0),1.0)
            if tex:
                uv = q[:,[int(abs(normal[0]) > abs(normal[1])),2]]*[texels/cover,-texels/cover]
                land.world.face(q,uv,tex,0,ALWAYS,tag)


def lay(land, paint, step, reach, middle, big, far, texels, cover, skip, closed=False):
    """Paint strips and coarse grid in one pass. Use world projection for
    continuous texture phase, turning the image upright along rock cuts.
    """
    land.gather()
    faces = []
    ribbons(land,faces,step,reach)
    gores(land.world,faces)
    hills(land,faces,reach,middle,big,far,closed)
    settle(faces,paving(land.world))
    land.ground = Ground()
    for p,layer,tag,scale in faces:
        if skip and all(skip(*q) for q in p):
            continue
        normal = np.cross(p[2]-p[0],p[-1]-p[1])
        norm = np.linalg.norm(normal)
        if norm < .001:
            continue
        if normal[2] > 0:
            p = p[[0, *range(len(p)-1,0,-1)]]
        steep = 1-abs(normal[2])/norm
        tex = paint(*p.mean(0),steep)
        if not tex:
            continue
        axes = [int(abs(normal[0])>abs(normal[1])),2] if steep>.45 else [0,1]
        uv = p[:,axes]*[texels/(cover*scale),-texels/(cover*scale)]
        if layer != FAR:
            land.ground.add(p)
        land.world.face(p,uv,tex,0,layer,tag)
    if closed:
        curtains(land,paint,texels,cover,skip)
