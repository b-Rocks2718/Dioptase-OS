"""Water carries long broken ripples, stretched vertically on a fall.
Lava shows fissures through a drifting skin of cooler oxides.
"""
import numpy as np
from .paint import grid,paint,cells

# Hotter knots in a fissure burn yellow, cooler stretches orange.
def draw(name,n):
    x,y,u,v = grid(n)
    if name=="lava":
        a,b = cells(x+1.4*np.sin(v),y+np.cos(u))
        return paint("fire",np.select([b-a<1,b-a<2.5,a<4],[4,2,0],1),
                     np.select([b-a<1,b-a<2.5],[3,1],0))
    if name=="fall":
        strand = (x+.72*np.sin(v))%16
        return paint("surf",np.where(strand<7,3,2),np.where(strand<4,-1,0))
    if name=="water":
        wave = (y+1.6*np.cos(u)+.6*np.sin(2*u))%32
        crest = (wave<1)&(x>8)&(x<19)
        return paint("sea",np.select([crest,wave<10],[4,3],2))
    raise ValueError(f"Unknown fluid face {name}")
