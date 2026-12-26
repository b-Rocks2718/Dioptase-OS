"""A cool limestone shore. Coral cuts show hollow tubes, in contrast with
the warm-edged shells and undulating ribbons of kelp.
"""
import numpy as np
from .paint import grid,paint,over,rock,beds,cells,wrap

# Keep the pale seabed quieter than the tube colonies on it.
def draw(name,n):
    x,y,u,v = grid(n)
    if name=="chalk":
        return rock("chalk",u,v,2)
    if name.startswith(("slate","tidestone")):
        ramp = "slate" if name.startswith("slate") else "surf"
        return rock(ramp,v,u) if name.endswith("top") else rock(ramp,u,v,2)
    if name=="seabed":
        return paint("sand",np.where(beds(u,v)>.97,2,3))
    if name=="kelp":
        strand = wrap(x+2*np.cos(v)+1.4*np.sin(2*v+u),8)
        return paint("jade",np.select([strand<0,strand<1.5],[0,3],2),np.where(strand<0,-1,0))
    if name=="salt":
        d = np.maximum(abs(wrap(x+y,16)),abs(wrap(x-y,16)))
        return paint("fog",np.where(d<5,4,3))
    a,b = cells(x,y)
    if name=="barnacle":
        face = rock("teal",u,v,1)
        return over(face,a<4.6,"sand",np.select([a<2,a<3],[0,2],3))
    if name.startswith("coral_"):
        ramp = {"red":"cap","gold":"gold","dead":"ash"}[name[6:]]
        return paint(ramp,np.select([a<2.4,a<4,b-a<1.2],[0,3,1],2))
    raise ValueError(f"Unknown sea face {name}")
