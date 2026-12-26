"""The same eight cuts reappear in lintels, mullions and fluted columns.
Warm limestone surrounds blue-green inlay and aged brass.
"""
import numpy as np
from .paint import grid, paint, over, wrap, octagon, beds, courses

# Work in local coordinates so single-block fragments still carry a whole motif.
def draw(name,n):
    x,y,u,v = grid(n)
    a,b = wrap(x-8,16),wrap(y-8,16)
    r = octagon(a,b)
    ray = np.minimum(np.minimum(abs(a),abs(b)),abs(abs(a)-abs(b))*.71)
    if name=="old_plaster":
        return paint("sand",2+(beds(u,v)>1.15)-(beds(u,v)<-1.1))
    if name=="old_roof":
        q = wrap(x+8*np.floor(y/8)-8,16)
        hem = (y-.48*np.abs(q))%8
        return paint("teal",np.select([hem<1,abs(q)>7,hem<2,abs(q)<3],[0,1,3,2],1))
    if name in ("old_brick","old_slab"):
        h = 8 if name=="old_brick" else 16
        d,shift = courses(x,y,2*h,h)
        corner = abs(wrap(x+h*np.floor(y/h),2*h))+abs(wrap(y,h))
        return paint("taupe",np.select([corner<3,d<1,d<2],[0,1,3],2+shift))
    if name=="old_slab_top":
        # Stagger shallow joints so a plaza reads as paving, not round stones.
        d,_ = courses(x,y,16,8)
        return paint("taupe",np.where((d<1)&((x%8<1)|(y%8<1)),2,3))
    if name=="old_pillar":
        flute = abs(wrap(x-2,4))
        face = paint("sand",np.where(abs(a)>6,1,2+(flute<1)))
        return over(face,abs(b)>6,"teal",np.where(abs(b)>7,1,3))
    if name=="old_tile":
        face = paint("teal",np.select([r>7,r>6,abs(a)+abs(b)<5],[0,3,1],2))
        return over(face,abs(a)+abs(b)<3,"brass",3)
    if name=="old_pillar_top":
        return paint("sand",np.select([r>7,r>6,r>5,r<2],[0,3,1,1],2))
    if name=="old_seal":
        # A round stone in a square one: eight dots on a ring, the middle shut.
        d = np.hypot(a,b)
        near = np.minimum.reduce([np.hypot(a-5.2*np.cos(k*np.pi/4),b-5.2*np.sin(k*np.pi/4)) for k in range(8)])
        face = paint("slate",np.select([r>7,d>7.4,d>6.7],[0,1,3],2))
        face = over(face,near<1.3,"brass",np.where(near<.9,4,2))
        return over(face,d<2.6,"teal",np.where(d<1.6,1,3))
    frame = paint("sand",np.where(r>7,2,4))
    frame = over(frame,r<6.8,"teal",np.where(r>5.5,2,0))
    if name=="old_window":
        return over(frame,(r<6)&(ray>.51),"gold",np.where(r<4,4,2),2)
    if name=="old_carved":
        frame = over(frame,(r<6)&(ray<1),"brass",np.where(r<4,3,2))
        return over(frame,r<2.5,"teal",np.where(r<1,4,0))
    raise ValueError(f"Unknown old stone face {name}")
