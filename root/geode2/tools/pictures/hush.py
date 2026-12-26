"""Muted plum and charcoal planes break against narrow hollow reeds and
pale ivory. Even the darkest panes keep a violet edge under coloured light.
"""
import numpy as np
from .paint import grid,paint,rock,octagon,beds

# Use different grain directions for the soft felt and the hard glass.
def draw(name,n):
    x,y,u,v = grid(n)
    if name=="nightglass":
        return paint("dusk",np.select([(x+y)%32<4,(x-y)%32<9],[2,1],0))
    if name=="ivory":
        return paint("bone",np.select([x<2,x<4,x>28],[1,2,2],3))
    if name=="reed_top":
        r = octagon(x-8,y-8)
        return paint("pearl",np.select([r<4,r<6,r<7],[0,4,2],1))
    if name=="reed":
        return paint("pearl",np.select([y<3,x%16<2,x%16<5],[1,0,2],3))
    if name=="felt":
        return paint("plum",np.where(np.sin(u+.5*np.sin(v))>.54,2,1))
    if name=="violetrock":
        return rock("iris",u,v)
    if name=="ash":
        return paint("ash",np.where(beds(u,v)<-.5,2,3))
    raise ValueError(f"Unknown Hush face {name}")
