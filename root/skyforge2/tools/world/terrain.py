"""Broad fields are composable arrays. Named forms paint small clipped windows in place.
A path brush uses nearest-segment distance and cumulative length, including at bends.
"""
from world import *


def noise(w, scale, seed=1):
    """Smooth, repeatable value noise at a wavelength in metres, aligned across windows."""
    n = math.ceil(SIZE/scale)+2
    grid = np.random.default_rng(seed).uniform(-1,1,(n,n)).astype('f')
    ix, iy = (w.x/scale).astype('i'), (w.y/scale).astype('i')
    tx = smooth(0,1,w.x/scale-ix.astype('f'))
    ty = smooth(0,1,w.y/scale-iy.astype('f'))
    # Interpolate along the short lattice dimension before expanding to the full map.
    rows = mix(grid[:,ix[0]], grid[:,ix[0]+1], tx)
    return mix(rows[iy[:,0]], rows[iy[:,0]+1], ty)


def fractal(w, scale, octaves=4, seed=1, decay=.5):
    """Stack successively finer noise without sampling below the grid spacing."""
    return sum(decay**k * noise(w,max(CELL,scale/2**k),seed+k) for k in range(octaves))


def ridges(w, scale, seed=1, octaves=4):
    """Connected crests along a folded noise field."""
    return np.maximum(0,1-np.abs(fractal(w,scale,octaves,seed)))**2


def dunes(w, spacing=360, wind=80, seed=1):
    """Long windward ramps with short slip faces in the direction the wind travels."""
    u,_ = local(w,0,0,wind)
    t = (u/spacing + .48*fractal(w,spacing*2,3,seed)) % 1
    return np.minimum(t/.74,(1-t)/.26)**1.45 * (.82+.28*noise(w,spacing,seed+4))


def terraces(z, step, strength=.85):
    """Quantise a slope into benches with softened lips."""
    t = z/step
    return mix(z,step*(np.floor(t)+smooth(.74,1,t%1)),strength)


def ripples(w, spacing=48, turn=90, seed=1):
    """Wind-combed corrugations, gently wandering across the map."""
    u,_ = local(w,0,0,turn)
    return np.sin((u/spacing + .43*fractal(w,spacing*5,3,seed))*math.tau)


def slide(w, slope=.66, passes=8):
    """Move excess height downhill in conservative pairs, leaving a talus apron."""
    for _ in range(passes):
        for a in (w.height,w.height.T):
            flow = np.diff(a, axis=1)
            flow = np.sign(flow)*np.maximum(0,np.abs(flow)-slope*CELL)*.25
            a[:,:-1] += flow
            a[:,1:] -= flow


def gullies(w, count=80, depth=2, seed=1):
    """Cut short rain trails, tracing each from a high point down its steepest slope."""
    rng = np.random.default_rng(seed)
    a,b,c,d = w.bounds
    cuts = np.zeros_like(w.height)
    for x,y in rng.uniform((a,b),(c,d),(count,2)):
        path = w.drain(x,y)
        if len(path) >= 6 and len(path)<70:
            for i,point in enumerate(path):
                cuts[w.at(*point)] += depth*min(i/6,1)
    cuts = np.minimum(cuts,depth*3)
    for a in (cuts,cuts.T):
        a[1:-1] = (a[:-2]+a[2:]+2*a[1:-1])*.25
    w.height -= cuts


def pathfield(w, points, reach):
    """Return a clipped view, distance to a polyline and progress from 0 to 1."""
    pts = np.asarray(points, dtype='f')
    p = w.window(*(pts.min(0)-reach), *(pts.max(0)+reach))
    lengths = np.linalg.norm(np.diff(pts,axis=0),axis=1)
    if not len(lengths) or min(lengths) <= 0:
        raise ValueError(f'path needs distinct successive points: {points}')
    best = np.full_like(p.height,np.inf)
    along = np.zeros_like(best)
    walked = 0
    for (x,y),(u,v),length in zip(pts, np.diff(pts,axis=0), lengths):
        t = np.clip(((p.x-x)*u+(p.y-y)*v)/(length*length),0,1)
        dist = (p.x-x-t*u)**2 + (p.y-y-t*v)**2
        np.copyto(along,walked+length*t,where=dist<best)
        np.minimum(dist,best,out=best)
        walked += length
    return p, np.sqrt(best), along/walked


def channel(w, points, start, end, width=32, bank=24, cut_only=False):
    """Grade a constant-fall bed with smooth banks. Width is the full flat bottom."""
    if start < end:
        raise ValueError(f'channel climbs from {start} to {end} m')
    p,d,t = pathfield(w,points,width/2+bank)
    z = mix(start,end,t)
    p.height[:] = mix(p.height,np.minimum(z,p.height) if cut_only else z,smooth(width/2+bank,width/2,d))


def dam(w, points, level, width=60, crest=.35, material=DAMP):
    """Raise an embankment to an absolute crest elevation."""
    p,d,t = pathfield(w,points,width/2)
    z = mix(p.height,level,smooth(width/2,width*crest/2,d))
    p.paint(z>p.height, material)
    np.maximum(p.height,z,out=p.height)


def plateau(w,x,y,radius,height,edge=24):
    """Blend to a flat circular table at an absolute height."""
    p = w.around(x,y,radius+edge)
    p.height[:] = mix(p.height,height,smooth(radius+edge,radius,p.distance(x,y)))


def hollow(w,x,y,radius,depth):
    """Press a rounded bowl below the existing surface."""
    p = w.around(x,y,radius)
    p.height -= depth*p.bump(x,y,radius)


def cone(w,x,y,radius,height):
    """Pile a straight-sided cone above the existing ground."""
    p = w.around(x,y,radius)
    p.height += height*np.maximum(0,1-p.distance(x,y)/radius)


def funnel(w,x,y,radius,depth):
    """A pit with a loose rolled lip and a pointed floor."""
    p = w.around(x,y,1.3*radius)
    r = p.distance(x,y)/radius
    p.height += depth*(.1*np.maximum(0,1-((r-.96)/.3)**2)**2 - np.maximum(0,1-r))


def coil(w,x,y,radius,height,turns=3,width=12):
    """A tapered ridge turning outwards from a buried centre."""
    p = w.around(x,y,radius+width)
    r = p.distance(x,y)
    pitch = radius/turns
    phase = r/pitch - np.arctan2(p.y-y,p.x-x)/math.tau
    p.height += height*smooth(radius+width,radius-width,r)*np.maximum(0,1-((phase-np.rint(phase))*pitch/width)**2)


def drips(w,x,y,radius,height,seed=1,count=17):
    """Stack offset drops on spires that lean together towards the crown."""
    rng = np.random.default_rng(seed)
    p = w.around(x,y,1.6*radius)
    base = w.z(x,y)
    for i in range(count):
        angle = i*2.4
        t = math.sqrt(i/count)
        for k in range(12):
            f = k/12
            r = radius*(.26-.16*f)*rng.uniform(.76,1.24)
            cx,cy = (np.array([x,y])+t*radius*(1-.34*f)*np.array([math.cos(angle),math.sin(angle)])
                     + rng.uniform(-.22,.22,2)*r)
            d = p.distance(float(cx),float(cy))/r
            z = base+height*(1-.6*t)*f + r*np.sqrt(np.maximum(0,1-d*d))
            m = (d<1)&(z>p.height)
            p.height[m] = z[m]
            p.paint(m,DAMP)


def tower(w,x,y,radius,height,taper=.16,rim=14,teeth=10,base=None):
    """Cast a tapered tower, a raised seam at both joins and a crenellated rim."""
    p = w.around(x,y,radius+5)
    r = p.distance(x,y)
    a = np.arctan2(p.y-y,p.x-x)
    body = np.clip((radius-r+3*smooth(5,1,np.abs(p.y-y)))/(radius*taper),0,1)
    crown = (body>=.999)&(r>radius*(.83-taper))
    battlement = ((a*teeth/math.tau)%1 < .54)
    z = (w.z(x,y) if base is None else base)+height*body+rim*crown*(.24+.76*battlement)
    p.paint((body>0)&(z>p.height),DAMP)
    np.copyto(p.height,z,where=(body>0)&(z>p.height),casting='unsafe')


def wall(w,points,level,width=24,teeth=8):
    """Join towers with a battered curtain carrying regularly spaced merlons."""
    p,d,t = pathfield(w,points,width/2)
    length = sum(math.dist(a,b) for a,b in zip(points,points[1:]))
    top = level+teeth*((length*t%32)<16)*(d<width*.3)
    m = smooth(width*.5,width*.32,d)
    p.height[:] = np.maximum(p.height,mix(p.height,top,m))
    p.paint(m>0,DAMP)


def foot(w,x,y,length,turn,depth,left=False):
    """Heel, arch and ball with five separate round hollows. Zero points north."""
    p = w.around(x,y,length*.65)
    u,v = local(p,x,y,turn)
    u,v = u*(-1 if left else 1)/length,v/length
    f = np.zeros_like(p.height)
    for a,b,rx,ry in [(0,-.28,.165,.217),(.05,-.06,.128,.27),(0,.135,.218,.188)] + [
            (-.162+.087*i,.417-.011*i*i,.069-.008*i,.085-.01*i) for i in range(5)]:
        np.maximum(f,1-(((u-a)/rx)**2+((v-b)/ry)**2)**2,out=f)
    p.height -= depth*f


def holes(w,points,count,radius=18,depth=12):
    """Space a row of round wells equally along a route."""
    lengths = np.r_[0,np.cumsum([math.dist(a,b) for a,b in zip(points,points[1:])])]
    xy = np.asarray(points).T
    for s in np.linspace(0,lengths[-1],count):
        hollow(w,*(np.interp(s,lengths,c) for c in xy),radius,depth)


def print_ridges(w,x,y,radius,turn=0,kind='whorl',step=20,depth=3):
    """Press nested whorls or bent open loops into a hill without flattening it."""
    p = w.around(x,y,radius)
    u,v = local(p,x,y,turn)
    d = np.hypot(u,v)
    if kind == 'loop':
        phase = np.hypot(u+.2*v,np.maximum(v,0)+.06*v)/step
    else:
        phase = np.hypot(u+.14*v,v*.78)/step + np.arctan2(v,u)/math.tau
    p.height -= depth*smooth(radius,radius*.78,d)*smooth(.2,.42,np.abs(phase-np.rint(phase)))


def cloth(w,turn=0,stripe=94,fold=9,seed=1):
    """Lay alternating stripes across broad folds and shallow woven ribs."""
    u,v = local(w,0,0,turn)
    u += 15*noise(w,380,seed)
    w.cover[:] = CLOTH_A+(np.floor(u/stripe).astype(int)%4)
    w.height += fold*np.sin(u/62+noise(w,220,seed+1))**6 + .45*(np.cos(u/3)+np.sin(v/3))


def block(w,x,y,width,depth,height,corner=8,turn=0,material=OLD):
    """A level rectangular block, with circular corners and a bevel at its edge."""
    p = w.around(x,y,math.hypot(width,depth)/2+4)
    u,v = local(p,x,y,turn)
    r = min(corner,width/2,depth/2)
    a,b = np.abs(u)-width/2+r,np.abs(v)-depth/2+r
    d = np.hypot(np.maximum(0,a),np.maximum(0,b))+np.minimum(0,np.maximum(a,b))-r
    z = w.z(x,y)+height
    p.height[:] = mix(p.height,z,smooth(2,-2,d))
    p.paint(d<=0,material)


def round_block(w,x,y,radius,height,material=OLD):
    """A cylinder standing on end."""
    block(w,x,y,2*radius,2*radius,height,radius,material=material)


def cylinder(w,a,b,radius,material=METAL,offset=0):
    """Lay half a cylinder along a segment, following the axis between its endpoints."""
    p,d,t = pathfield(w,[a,b],radius)
    z = mix(w.z(*a),w.z(*b),t)+offset+np.sqrt(np.maximum(0,radius**2-d*d))
    m = (d<radius)&(t>0)&(t<1)&(z>p.height)
    p.height[m] = z[m]
    p.paint(m,material)


def trunk(w,a,b,diameter=230,seed=1,base=None):
    """A fallen wall with long furrows, knots, holes and a splintered end."""
    radius = diameter/2
    p,d,t = pathfield(w,[a,b],diameter)
    length = math.dist(a,b)
    u,v = local(p,*a,math.degrees(math.atan2(b[1]-a[1],b[0]-a[0])))
    grain = v+12*np.sin(u/103)+6*noise(p,48,seed)
    r = radius*(1+.09*noise(p,270,seed+1)) + 4*np.sin(grain/4)
    z = (w.z(*a) if base is None else base)+radius+np.sqrt(np.maximum(0,r*r-v*v))
    z += 6*np.cos(grain/7)+3*noise(p,12,seed+2)
    for f in (.18,.57,.83):
        q = np.hypot((u-length*f)*.7,v-radius*.37)
        z += 9*np.sin(q/3)*smooth(52,32,q)-diameter*.63*smooth(28,15,q)
    mask = (np.abs(v)<r)&(u>0)&(u<length+45*np.sin(v/9)+22*np.cos(v/3))&(z>p.height)
    p.height[mask] = z[mask]
    p.paint(mask,WOOD)


def stones(w,x,y,radius,count,seed=1,size=10,material=PEBBLES,avoid=None):
    """Scatter boulders, optionally leaving a blade-width gap along a polyline.
    If the path covers the whole bank a bounded search can return fewer stones.
    """
    rng = np.random.default_rng(seed)
    if avoid is not None:
        if len(avoid)<2:
            raise ValueError('stones needs at least two points to keep a channel open')
        path = np.asarray(avoid,dtype=float)
        start,delta = path[:-1],np.diff(path,axis=0)
        length2 = np.maximum(1e-8,(delta*delta).sum(1))
    for a,t,s in rng.random((count if avoid is None else 10*count,3)):
        if not count:
            break
        r = radius*math.sqrt(t)
        cx,cy = x+r*math.cos(a*math.tau),y+r*math.sin(a*math.tau)
        if not (w.bounds[0]<=cx<w.bounds[2] and w.bounds[1]<=cy<w.bounds[3]):
            continue
        b = size*(.5+s)
        if avoid is not None:
            offset = (cx,cy)-start
            along = np.clip((offset*delta).sum(1)/length2,0,1)
            if np.linalg.norm(offset-delta*along[:,None],axis=1).min() < b+9:
                continue
        count -= 1
        p = w.around(cx,cy,b)
        d = p.distance(cx,cy)/b
        p.height += b*.54*np.sqrt(np.maximum(0,1-d*d))
        p.paint(d<1,material)
