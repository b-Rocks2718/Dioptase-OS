"""Wind bends the grass along the cloudstone. Long seams, braided ropes
and petal clusters stand out against the open sky.
"""
import numpy as np
from .paint import grid,paint,over,rock,wood,wrap,turf,beds

# Give each spray of blossom a handful of distinct five-lobed flowers.
def draw(name,n):
    x,y,u,v = grid(n)
    if name=="basalt":
        joint = (x+1.2*np.sin(v)+.8*np.cos(2*v+u))%32
        return paint("dusk",np.select([(joint<1.5)&(y<19),beds(v,u)>.8],[1,3],2))
    if name.startswith(("cloudstone","basalt")):
        ramp = "pearl" if name.startswith("cloud") else "dusk"
        return rock(ramp,v,u) if name=="cloudstone_top" else rock(ramp,u,v)
    if name.startswith("windgrass"):
        blade = wrap(y+1.6*np.sin(u)+np.sin(3*u+v),8)
        grass = paint("olive",np.select([blade<-2,blade<2],[2,3],4))
        if name.endswith("side"):
            return turf(draw("cloudstone",n),grass,y,u,6)
        return grass
    if name.startswith("palewood"):
        return wood("sand",x,y,u,v,name.endswith("top"))
    if name=="blossom":
        face = paint("pink",np.where(beds(u,v)>0,1,2))
        for cx,cy in [(7,9),(24,3),(17,23),(1,24)]:
            a,b = wrap(x-cx),wrap(y-cy)
            d = np.hypot(a,b)
            face = over(face,d<6+1.4*np.sin(5*np.arctan2(b,a)),"pink",np.where(d<2,0,4))
        return face
    if name=="ropework":
        # Two overlaid ropes with opposite lay and open diamonds between.
        warp = abs(wrap(x+y,16))<2
        weft = abs(wrap(x-y,16))<2
        return paint("copper",np.where(warp,3,2),np.where(warp|weft,0,-1))
    if name=="sailcloth":
        return paint("chalk",np.select([x<2,(x<4)&(y%8<4),y<2],[1,2,2],3))
    if name=="bone":
        return paint("bone",np.where(np.cos(2*u+.6*np.cos(v))>.7,2,3))
    raise ValueError(f"Unknown Drift face {name}")
