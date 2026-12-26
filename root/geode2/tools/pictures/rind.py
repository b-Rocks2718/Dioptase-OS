"""Slices of agate with nested contours that pinch into eyes. A narrow
mineral seam carries the colour of the local crystal into the darker shell.
"""
import numpy as np
from .paint import grid, paint, over

PIGMENTS = dict(green="jade",blue="sea",white="ice",yellow="honey",
                violet="purple",red="wine",opal="pink",black="night",sky="dusk")

# Trace thresholds on a continuous field so the strata turn through seams.
def draw(name,n):
    hue = name.removeprefix("rind_")
    x,y,u,v = grid(n)
    fold = np.exp(-((x-20)/4)**2)
    h = (y+.88*np.sin(u)+.48*np.cos(2*u)+3*fold*np.cos(v-2))%32
    tone = np.select([h<3,h<13,h<16,h<24],[1,0,1,0],1)
    base = paint(PIGMENTS[hue],tone)
    return over(base,(h>14)&(h<15.2)&(x>10)&(x<27),PIGMENTS[hue],2)
