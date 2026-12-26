"""Foundry plates with punched fasteners. The same pitch carries through
the conduits and open pipe ends so banks of them read as machinery.
"""
import numpy as np
from .paint import grid,paint,over,rock,courses,wrap,beds,octagon,cells

# Place collars across the whole bank, but make the bores match each pipe.
def draw(name,n):
    x,y,u,v = grid(n)
    a,b = wrap(x-8,16),wrap(y-8,16)
    r = octagon(a,b)
    if name in ("iron","brass","rust"):
        face = paint("brass" if name=="brass" else "slate",
                     np.select([x<1,y<1,octagon(x-16,y-16)>20],[0,0,1],2))
        if name=="rust":
            face = over(face,beds(u,v)<.3,"brick",np.where(beds(u,v)<-.8,1,2))
        return over(face,(abs(wrap(x))<4)&(abs(wrap(y))<4)&(abs(wrap(x))>1)&(abs(wrap(y))>1),"flint",3)
    if name=="grating":
        bars = abs(wrap(x,8))<1
        cross = abs(wrap(y,8))<1
        return paint("slate",np.where(bars,2,1),np.where(bars|cross,0,-1))
    if name=="soot":
        return rock("night",u,v,2)
    if name=="sootbrick":
        depth,shift = courses(x,y,16,8)
        return paint("earth",np.where(depth<1,0,1+shift))
    if name=="cable":
        strand = (x+2*np.sin(v))%8
        return paint("earth",np.select([strand<2,strand<5],[0,2],1))
    if name=="pipes":
        face = paint("copper",np.select([abs(a)>6,abs(a)>4],[0,1],2))
        return over(face,abs(b)<2,"flint",np.where(abs(a)>6,1,3))
    if name=="pipes_end":
        return paint("copper",np.select([r<4,r<6,r<7],[0,3,1],0))
    if name=="gearwall":
        a,b = x-16,y-16
        d = np.hypot(a,b)
        gear = (d<12)|((d<15)&(np.cos(12*np.arctan2(b,a))>0))
        face = paint("night",np.where(d<15,0,2))
        return over(face,gear&((d>8)|(np.minimum(abs(a),abs(b))<2)),"brass",np.where(d<3,0,2))
    if name=="dial":
        face = paint("brass",np.select([r<5,r<6,r<7],[4,0,2],0))
        return over(face,(r<5)&(abs(a+b)<1.1)&(a>-1),"cap",1)
    if name=="concrete":
        return rock("taupe",u,v)
    if name in ("switch","switch_on"):
        # A long red crossbar sits at the bottom of a yellow plate.
        # Throw it up and a luminous edge catches the light.
        on = name=="switch_on"
        h = 4 if on else 12
        face = paint("night",np.full_like(x,1))
        face = over(face,(abs(a)<7)&(abs(b)<7),"gold",np.where(x+y<16,4,3))
        face = over(face,(abs(a)<2)&(abs(b)<6),"night",1)
        face = over(face,(abs(a)<1)&(abs(y-(8+h)/2)<3),"flint",4)
        face = over(face,(abs(a)<7)&(abs(y-h)<3),"night",0)
        face = over(face,(abs(a)<6)&(abs(y-h)<2),"cap",np.where(y<h,3,2),2 if on else 0)
        return over(face,(abs(a)<5)&(abs(y-h+.5)<.5),"fire",2,2 if on else 0)
    if name=="slag":
        d,e = cells(x,y)
        face = paint("night",np.where(d<5,2,3))
        return over(face,(e-d<1.4)&(beds(u,v)>0),"fire",1)
    raise ValueError(f"Unknown Works face {name}")
