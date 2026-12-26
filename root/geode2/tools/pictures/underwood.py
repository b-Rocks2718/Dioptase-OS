"""Layered peat, looping grain and irregular tufts of moss. The caps
carry groups of broken cream rings, visible above the dark greens.
"""
import numpy as np
from .paint import grid,paint,over,beds,wrap,cells,wood,turf,rock

# Keep the same loam and rock visible through gaps in the covering plant.
def draw(name,n):
    x,y,u,v = grid(n)
    f = beds(u,v)
    a,b = cells(x+np.sin(v),y+np.sin(u))
    if name.startswith(("oldroot","deadwood")):
        return wood("bark" if name.startswith("old") else "taupe",x,y,u,v,name.endswith("end"))
    if name.startswith("cap_"):
        ramp = {"cap_red":"brick","cap_blue":"azure","cap_pale":"pearl"}[name]
        cap = paint(ramp,2+(f>1.28)-(f<-.95))
        for cx,cy,r in [(7,7,5),(23,17,4),(12,25,2.5),(29,2,2.5)]:
            d = np.hypot(wrap(x-cx),wrap(y-cy)*1.2)+.38*f
            cap = over(cap,d<r,"bone",np.where(d<r*.54,1,3))
        return cap
    if name=="gills":
        rib = (y+2*np.sin(u)+np.sin(u+v))%6.4
        return paint("pearl",np.select([rib<1.5,rib<3],[0,2],3))
    if name=="stem_top":
        return paint("bone",np.where(a<2,1,3-(a<3)))
    if name=="stem":
        return paint("sand",np.floor(3+.8*np.sin(4*u+np.sin(v))+.45*np.cos(7*u+2*v)))
    if name=="fern":
        t = wrap(x-8-3*np.sin(v),16)
        frond = (y+abs(t)*.78)%8
        face = paint("leaf",np.where(frond<4,2,0),np.where(frond<4,0,-1))
        return over(face,(abs(t)<1)|((frond<2)&(abs(t)<6)),"lime",np.where(abs(t)<1,3,1))
    if name in ("loam","humus","moss_side"):
        base = paint("earth",np.select([b-a<.72,f<.24,f>1.52],[0,1,3],2))
        if name=="loam":
            return base
        if name=="humus":
            return over(base,abs(wrap(y-x+3*np.sin(u)))<1.3,"bark",3)
    else:
        base = rock("ash",u,v,1)
        if name=="mudstone":
            return base
    # Flatten the large cushions and break up their centres with smaller tufts.
    tuft = np.cos(4*u+np.sin(v))+np.cos(5*v+np.sin(2*u))
    moss = paint("moss" if "rock" in name else "leaf",
                 np.select([(a<5)&(tuft>.58),(f<-.85)&(tuft<0)],[3,1],2))
    if name in ("moss_top","mossrock_top"):
        return moss
    if name in ("moss_side","mossrock"):
        return turf(base,moss,y,u,5 if name=="mossrock" else 9)
    raise ValueError(f"Unknown Underwood face {name}")
