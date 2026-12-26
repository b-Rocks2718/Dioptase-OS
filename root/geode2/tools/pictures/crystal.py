"""Interlocking prisms share long diagonal cleavages. A thin lit facet
survives at distance while the broad faces retain the cave's lighting.
"""
import numpy as np
from .paint import grid,paint,over,wrap,GEMS

# A pointed four-ray inclusion marks each quadrant of the star stone.
def draw(name,n):
    x,y,u,v = grid(n)
    if name.startswith("star"):
        a,b = abs(wrap(x-8,16)),abs(wrap(y-8,16))
        d = np.sqrt(a)+np.sqrt(b)
        face = paint("dusk",np.where(d<3.22,2,0))
        if name=="star_out":
            return over(face,d<2.95,"night",0)
        return over(face,d<3.05,"ice",np.where(d<2.5,4,2),np.where(d<2.5,3,1))
    hue = "green blue white yellow violet red opal black".split().index(name[8:])
    a = (x+y)%32
    b = (x-y)%32
    cut = (a+.5*b)%32
    tone = np.select([a<3,b<5,cut<6,a<15,b>27],[0,1,3,2,1],2)
    strength = np.select([(a<2)&(b<12),(cut<2)&(a>5), (b>30)&(a<12)],[3,2,1],0)
    return paint(GEMS[hue],tone,strength)
