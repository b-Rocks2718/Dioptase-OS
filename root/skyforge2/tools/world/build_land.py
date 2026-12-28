"""Resolve object links after assembly. Composite stamps once at one metre, then
include their mean rise in collision, distant relief and the water simulation.
"""
from stamps import *
from pack import blocks, encode


def compose(w):
    """Deduplicate images, rotating around their centres exactly as stamp_row does."""
    images, stamps, lookup = [], [], {}
    ground = np.rint(w.height*32).astype('i')
    top = np.zeros((SIZE,SIZE),'<u2')
    for x,y,img,turn,flags in w.stamps:
        key = img.shape,img.tobytes()
        if key not in lookup:
            lookup[key] = len(images)
            images.append(img)
        stamps.append((x,y,lookup[key],turn,flags))
        # South is row zero, so increasing a quarter turn sends east towards higher rows.
        rise = np.rot90(img[0],-turn)
        h,b = rise.shape
        local = ground[(y+np.arange(h))[:,None]//CELL,(x+np.arange(b))//CELL]
        base = ground[(y+h//2)//CELL,(x+b//2)//CELL] if flags & STAMP_LEVEL else local
        actual = np.where(rise==255,0,np.maximum(0,base+rise.astype('i')*8-local))
        dst = top[y:y+h,x:x+b]
        np.maximum(dst,actual,out=dst,casting='unsafe')
    lift = ((top.reshape(SIZE//CELL,CELL,SIZE//CELL,CELL).sum((1,3),dtype='u4')+8)//16).astype('<u2')
    return images,stamps,lift


def cooked(w):
    """Keep lake surfaces level through rounding, even beside a stamped step."""
    if not (np.isfinite(w.height).all() and np.isfinite(w.water).all() and
            w.height.min()>0 and w.water.min()>=0 and w.cover.max()<32):
        raise ValueError('land needs finite positive heights, nonnegative depths and valid cover IDs')
    images,stamps,lift = compose(w)
    ground = np.rint(w.height*32).astype('i')+lift
    depth = np.maximum(0,np.rint((w.height+w.water)*32).astype('i')-ground)
    if (ground+depth).max() > 65535:
        raise ValueError('land surface exceeds the 16-bit height range')
    cover_map = np.where(lift>=32,BUILT,w.cover).astype('u1')
    arrays = (blocks(ground.astype('<u2')),blocks(depth.astype('<u2')),blocks(cover_map))
    names = list(w.names)

    def name_id(name):
        """Use a single string for all references to the same place."""
        if not name:
            return -1
        if name not in names:
            names.append(name)
        return names.index(name)

    places = [(name_id(name),*rest) for name,*rest in w.places]
    things = []
    seen = set()
    for kind,name,x,y,z,yaw,flags,*p in w.things:
        if kind in (THING_VILLAGE,THING_FLAG,THING_SPRING):
            if (kind,p[0]) in seen:
                raise ValueError(f'duplicate thing kind {kind}, number {p[0]} near {x},{y}')
            seen.add((kind,p[0]))
        angle = (round(yaw*65536/360)+32768)%65536-32768
        things.append((kind,name_id(name),*(round(float(c)*65536) for c in (x,y,z)),angle,flags,*p))
    blob = encode(*arrays,blocks(lift),images,stamps,PALETTE,things,names,places)
    return blob,arrays,lift
