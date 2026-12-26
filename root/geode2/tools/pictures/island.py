"""Warm low grasses, cream cliffs and blue-grey stone. Short pairs of
grass blades give scale to the broader washes of ground colour.
"""
import numpy as np
from .paint import grid,paint,over,beds,wrap,cells,wood,turf,rock,leaves

# Flowers occur in the open spaces of the ordinary grass pattern.
def draw(name,n):
    x,y,u,v = grid(n)
    f = beds(u,v)
    if name in ("grass_top","grass_side","meadow_top"):
        grass = paint("leaf",np.where(f<-.7,2,3))
        for cx,cy in [(4,5),(23,9),(14,22),(29,29)]:
            a,b = abs(wrap(x-cx)),wrap(y-cy)
            grass = over(grass,(abs(a+.54*b-1.5)<.8)&(abs(b)<2),"olive",3)
        if name=="meadow_top":
            for cx,cy,ramp in [(10,12,"bone"),(26,21,"gold"),(16,1,"pink")]:
                a,b = abs(wrap(x-cx)),abs(wrap(y-cy))
                grass = over(grass,(np.minimum(a,b)<1)&(a+b<4),ramp,4)
                grass = over(grass,a+b<2,"honey",2)
        if name=="grass_side":
            return turf(draw("dirt",n),grass,y,u,5)
        return grass
    if name in ("snow","snow_side"):
        snow = paint("ice",np.where(f<-.9,2,3))
        if name=="snow_side":
            return turf(draw("dirt",n),snow,y,u,7)
        return snow
    if name.startswith("log"):
        return wood("oak",x,y,u,v,name.endswith("top"))
    if name=="leaves":
        return leaves("leaf",x,y)
    if name=="pine":
        seam = (y-abs(wrap(x,16))*.8)%8
        return paint("moss",np.select([seam<2,seam<5],[2,1],0))
    if name=="stone":
        return rock("flint",u,v)
    if name=="cliff":
        return rock("sand",u,v,3)
    if name=="cliff_top":
        return rock("sand",v,u,3)
    if name=="clay":
        return rock("brick",u,v,3)
    if name in ("path","gravel"):
        a,b = cells(2*x+y,2*y) if name=="gravel" else cells(x+y,y)
        return paint("taupe" if name=="gravel" else "copper",
                     np.select([a<3,b-a<1.5],[3,1],2))
    if name=="sand":
        crest = np.sin(3*v+1.7*np.sin(u)+.6*np.cos(2*u))
        return paint("bone",np.where(crest>.74,3,2))
    if name=="dirt":
        a,b = cells(x,y)
        return paint("bark",np.select([(a<3.5)&(f>.4),f<-.7],[3,1],2))
    raise ValueError(f"Unknown island face {name}")
